// install/recompress_meta.hpp: the content meta of a recompressed program.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "install/recompress_meta.hpp"

#include <algorithm>
#include <cstring>

#include "install/aes.hpp"
#include "install/pfs.hpp"
#include "util/klog.hpp"
#include "util/sha256.hpp"

namespace install
{

namespace
{
// A rejection, said once where it is made.
std::unexpected<std::string> bad(std::string why)
{
    klog::debug("compress", "rejected: {}", why);
    return fail(std::move(why));
}

constexpr size_t   HEADER = 0x20, INFO = 0x38;
constexpr size_t   RECORD_HEADER = 8, RECORD_INFO = 0x18;
constexpr uint64_t MAX_META_SECTION = 4u << 20;

std::array<uint8_t, 32> sha(std::span<const uint8_t> b)
{
    Sha256 h;
    h.update(b);
    return h.digest();
}

// A PFS0 of one file, its string table padded to 0x20 as the packing tools do.
std::vector<uint8_t> pfs_archive_of(const std::string& name, std::span<const uint8_t> data)
{
    std::string names = name;
    names += '\0';
    while (names.size() % 0x20) names += '\0';
    std::vector<uint8_t> out(PFS_BASE_HEADER + 0x18 + names.size() + data.size());
    put_le32(out.data(), 0x30534650);
    put_le32(out.data() + 4, 1);
    put_le32(out.data() + 8, (uint32_t)names.size());
    put_le64(out.data() + PFS_BASE_HEADER, 0);
    put_le64(out.data() + PFS_BASE_HEADER + 8, data.size());
    std::memcpy(out.data() + PFS_BASE_HEADER + 0x18, names.data(), names.size());
    std::memcpy(out.data() + PFS_BASE_HEADER + 0x18 + names.size(), data.data(), data.size());
    return out;
}
}   // namespace

ContentId content_id_of(const std::array<uint8_t, 32>& h)
{
    ContentId id;
    std::memcpy(id.data(), h.data(), 16);
    return id;
}

Parsed<std::vector<uint8_t>> cnmt_with_program(std::span<const uint8_t> cnmt, const ContentId& old_id, const ContentInfo& now)
{
    klog::debug("compress", "content meta: swapping program {} for {} ({} bytes)", content_id_hex(old_id),
                content_id_hex(now.id), now.size);
    if (cnmt.size() < HEADER) return bad("a content meta cut short");
    const auto meta = cnmt_parse(cnmt);
    if (!meta) return fail(meta.error());
    const size_t ext = le16(cnmt.data() + 0xe), count = le16(cnmt.data() + 0x10);
    if (HEADER + ext + count * INFO > cnmt.size()) return bad("a content meta cut short");

    std::vector<uint8_t> out(cnmt.begin(), cnmt.end());
    bool                 found = false;
    for (size_t i = 0; i < count; i++) {
        uint8_t* e = out.data() + HEADER + ext + i * INFO;
        if (std::memcmp(e + 32, old_id.data(), 16) != 0) continue;
        if (e[54] != (uint8_t)ContentType::Program) return bad("the content to replace is not a program");
        if (found) return bad("a program content listed twice");
        found = true;
        std::memcpy(e, now.hash.data(), 32);
        std::memcpy(e + 32, now.id.data(), 16);
        put_le32(e + 48, (uint32_t)now.size);
        e[52] = (uint8_t)(now.size >> 32);
    }
    if (!found) return bad("the program is not in the content meta");

    // The system version an application or patch requires: its extended
    // header's second field.
    if ((meta->type == MetaType::Application || meta->type == MetaType::Patch) && ext >= 12) {
        uint8_t* v = out.data() + HEADER + 8;
        if (le32(v) < SYSTEM_VERSION_12_0_0) {
            klog::debug("compress", "content meta: required system version raised to 12.0.0");
            put_le32(v, SYSTEM_VERSION_12_0_0);
        }
    }
    return out;
}

Parsed<std::vector<uint8_t>> meta_nca_with_cnmt(std::span<const uint8_t> nca, std::span<const uint8_t> cnmt, const NcaKeys& keys)
{
    using Bytes = std::vector<uint8_t>;
    klog::debug("compress", "content meta NCA: putting a {} byte content meta in a {} byte NCA", cnmt.size(),
                nca.size());
    if (nca.size() < NCA_FULL_HEADER) return bad("content meta NCA cut short");
    Bytes out(nca.begin(), nca.end());
    uint8_t* head = out.data();
    nca_header_crypt(head, keys.header_key.data(), false);
    const auto h = nca_parse_header(head, out.size());
    if (!h) return fail(h.error());
    if (h->content_type != 1) return bad("not a content meta NCA");
    if (h->has_rights_id()) return bad("a content meta NCA with a rights id");
    const NcaSection& s = h->sections[0];
    if (!s.present || s.fs_type != 1 || s.hash_type != 2) return bad("no SHA-256 partition section");
    if (s.encryption != NcaEncryption::Ctr && s.encryption != NcaEncryption::None) return bad("section encryption other than CTR");
    if (s.end - s.start > MAX_META_SECTION) return bad("a content meta section too big");

    std::array<uint8_t, 0x200> fs = s.fs_header;
    const uint32_t block = le32(fs.data() + 0x28);
    const uint64_t table_at = le64(fs.data() + 0x30), table_size = le64(fs.data() + 0x38);
    const uint64_t pfs_at = le64(fs.data() + 0x40), pfs_size = le64(fs.data() + 0x48);
    const uint64_t section_len = s.end - s.start;
    uint64_t       e1, e2;
    if (block == 0 || !add_ok(table_at, table_size, &e1) || !add_ok(pfs_at, pfs_size, &e2) || e1 > section_len || e2 > section_len ||
        table_size != (pfs_size + block - 1) / block * 32 || (table_at < pfs_at + pfs_size && pfs_at < table_at + table_size))
        return bad("the partition and its hash table are not where the header says");

    Bytes plain(out.begin() + (long)s.start, out.begin() + (long)s.end);
    std::optional<Aes128Ctr> ctr;
    if (s.encryption == NcaEncryption::Ctr) {
        const auto key = nca_ctr_key(*h, keys);
        if (!key) return bad("no key for the section (key generation newer than the console)");
        const auto iv = nca_section_iv(s);
        ctr.emplace(key->data(), iv.data());
        ctr->crypt(plain, s.start);
    }

    const auto p = pfs_parse({plain.data() + pfs_at, (size_t)pfs_size}, pfs_size);
    if (!p) return fail(p.error());
    const auto files = p->ending_with(".cnmt");
    if (files.size() != 1) return bad("not exactly one .cnmt in the partition");
    if (files[0]->size != cnmt.size()) {
        // Another length: the partition, its hash table and the section made again, the NCA with them.
        klog::debug("compress", "content meta NCA: the content meta changed size ({} -> {}), rebuilding the section",
                    files[0]->size, cnmt.size());
        if (p->entries.size() != 1) return bad("a partition with other files than the content meta");
        for (int i = 1; i < 4; i++)
            if (h->sections[i].present) return bad("a content meta NCA with more than one section");
        Bytes arch = pfs_archive_of(files[0]->name, cnmt);
        const uint64_t new_table = (arch.size() + block - 1) / block * 32, new_pfs_at = (new_table + 0x1ff) / 0x200 * 0x200;
        const uint64_t new_len = (new_pfs_at + arch.size() + 0x1ff) / 0x200 * 0x200;
        Bytes          body(new_len, 0);
        std::memcpy(body.data() + new_pfs_at, arch.data(), arch.size());
        for (uint64_t i = 0; i < new_table / 32; i++) {
            const auto d = sha({body.data() + new_pfs_at + i * block, (size_t)std::min<uint64_t>(block, arch.size() - i * block)});
            std::memcpy(body.data() + i * 32, d.data(), 32);
        }
        const auto new_master = sha({body.data(), (size_t)new_table});
        std::memcpy(fs.data() + 0x08, new_master.data(), 32);
        put_le64(fs.data() + 0x30, 0);
        put_le64(fs.data() + 0x38, new_table);
        put_le64(fs.data() + 0x40, new_pfs_at);
        put_le64(fs.data() + 0x48, arch.size());
        if (ctr) ctr->crypt(body, s.start);
        Bytes grown(s.start + new_len, 0);
        std::memcpy(grown.data(), out.data(), s.start);   // the header (decrypted, below) and its padding
        std::memcpy(grown.data() + s.start, body.data(), body.size());
        uint8_t* gh = grown.data();
        put_le64(gh + 0x208, grown.size());
        put_le32(gh + 0x244, (uint32_t)(grown.size() / NCA_MEDIA));
        const auto new_fs_hash = sha(fs);
        std::memcpy(gh + 0x280, new_fs_hash.data(), 32);
        std::memcpy(gh + 0x400, fs.data(), 0x200);
        nca_header_crypt(gh, keys.header_key.data(), true);
        klog::debug("compress", "content meta NCA rebuilt: {} bytes", grown.size());
        return grown;
    }
    std::memcpy(plain.data() + pfs_at + files[0]->offset, cnmt.data(), cnmt.size());

    // The partition's hash table, over blocks of `block` bytes (the last one
    // as short as it is), and the master hash over the table.
    for (uint64_t i = 0, n = table_size / 32; i < n; i++) {
        const uint64_t from = i * block, len = std::min<uint64_t>(block, pfs_size - from);
        const auto     d = sha({plain.data() + pfs_at + from, (size_t)len});
        std::memcpy(plain.data() + table_at + i * 32, d.data(), 32);
    }
    const auto master = sha({plain.data() + table_at, (size_t)table_size});
    std::memcpy(fs.data() + 0x08, master.data(), 32);

    if (ctr) ctr->crypt(plain, s.start);
    std::memcpy(out.data() + s.start, plain.data(), plain.size());

    const auto fs_hash = sha(fs);
    std::memcpy(head + 0x280, fs_hash.data(), 32);
    std::memcpy(head + 0x400, fs.data(), 0x200);
    nca_header_crypt(head, keys.header_key.data(), true);
    klog::debug("compress", "content meta NCA patched in place: {} bytes", out.size());
    return out;
}

Parsed<std::vector<ContentInfo>> record_contents(std::span<const uint8_t> r)
{
    if (r.size() < RECORD_HEADER) return bad("a content meta record cut short");
    const size_t ext = le16(r.data()), count = le16(r.data() + 2);
    if (r.size() - RECORD_HEADER < ext || (r.size() - RECORD_HEADER - ext) / RECORD_INFO < count)
        return bad("a content meta record cut short");
    std::vector<ContentInfo> out;
    for (size_t i = 0; i < count; i++) {
        const uint8_t* p = r.data() + RECORD_HEADER + ext + i * RECORD_INFO;
        ContentInfo    c;
        std::memcpy(c.id.data(), p, 16);
        c.size = (uint64_t)le32(p + 16) | (uint64_t)p[20] << 32;
        c.attributes = p[21];
        c.type = (ContentType)p[22];
        c.id_offset = p[23];
        out.push_back(c);
    }
    klog::verbose("compress", "content meta record: {} contents in {} bytes", out.size(), r.size());
    return out;
}

Parsed<std::vector<uint8_t>> record_with_contents(std::span<const uint8_t> r, MetaType type,
                                                  const std::vector<ContentReplacement>& replacements)
{
    klog::debug("compress", "content meta record: replacing {} contents", replacements.size());
    if (!record_contents(r)) return bad("a content meta record cut short");
    const size_t ext = le16(r.data()), count = le16(r.data() + 2);
    std::vector<uint8_t> out(r.begin(), r.end());
    for (const ContentReplacement& rep : replacements) {
        bool found = false;
        for (size_t i = 0; i < count; i++) {
            uint8_t* p = out.data() + RECORD_HEADER + ext + i * RECORD_INFO;
            if (std::memcmp(p, rep.old_id.data(), 16) != 0) continue;
            if (found) return bad("a content listed twice in the record");
            found = true;
            std::memcpy(p, rep.new_id.data(), 16);
            put_le32(p + 16, (uint32_t)rep.new_size);
            p[20] = (uint8_t)(rep.new_size >> 32);
        }
        if (!found) return bad("a content to replace is not in the record");
    }
    if ((type == MetaType::Application || type == MetaType::Patch) && ext >= 12) {
        uint8_t* v = out.data() + RECORD_HEADER + 8;
        if (le32(v) < SYSTEM_VERSION_12_0_0) {
            klog::debug("compress", "content meta record: required system version raised to 12.0.0");
            put_le32(v, SYSTEM_VERSION_12_0_0);
        }
    }
    return out;
}

uint32_t recorded_system_version(std::span<const uint8_t> record)
{
    // The record: its extended header's size (u16), then the header (8 bytes), then the extended header.
    if (record.size() < 8) {
        klog::verbose("compress", "recorded system version: record of only {} bytes", record.size());
        return UINT32_MAX;
    }
    const size_t ext = (size_t)record[0] | (size_t)record[1] << 8;
    if (ext < 12 || record.size() < 8 + ext) {
        klog::verbose("compress", "recorded system version: no room in an extended header of {} bytes", ext);
        return UINT32_MAX;
    }
    return le32(record.data() + 8 + 8);
}

ContentMeta merged_cnmt(const ContentMeta& base, const ContentMeta& patch, const ContentInfo& program, const RecordedSystem& recorded)
{
    klog::debug("compress", "merging content metas: base v{}, patch v{}", base.version, patch.version);
    ContentMeta m = base;
    m.version = patch.version;
    m.attributes &= (uint8_t)~CNMT_ATTRIBUTE_COMPACTED;
    m.required_download_system_version = std::max(base.required_download_system_version, patch.required_download_system_version);
    if (m.extended_header.size() >= 12) {
        const uint32_t asks = std::max(le32(m.extended_header.data() + 8), patch.required_system_version());
        const uint32_t seen = std::max(recorded.base, recorded.patch);   // UINT32_MAX when either is not known
        put_le32(m.extended_header.data() + 8, std::max(std::min(asks, seen), SYSTEM_VERSION_12_0_0));
    }
    if (m.extended_header.size() >= 16) put_le32(m.extended_header.data() + 12, 0);   // no required application version
    m.extended_data.clear();
    m.contents.clear();
    m.contents.push_back(program);
    for (const ContentType t : {ContentType::Data, ContentType::Control, ContentType::HtmlDocument, ContentType::LegalInformation}) {
        std::vector<ContentInfo> from_patch, from_base;
        for (const ContentInfo& i : patch.contents)
            if (i.type == t) from_patch.push_back(i);
        for (const ContentInfo& i : base.contents)
            if (i.type == t) from_base.push_back(i);
        const auto& chosen = from_patch.empty() ? from_base : from_patch;
        m.contents.insert(m.contents.end(), chosen.begin(), chosen.end());
    }
    klog::debug("compress", "merged content meta v{}: {} contents", m.version, m.contents.size());
    return m;
}

}   // namespace install
