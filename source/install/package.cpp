// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "install/package.hpp"

#include <algorithm>
#include <chrono>

#include "install/bytes.hpp"
#include "install/pfs.hpp"
#include "util/klog.hpp"

namespace install
{
namespace
{
long long took_ms(std::chrono::steady_clock::time_point since)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - since).count();
}

// The archive at `offset` of `src`: its base header, then all of it.
Parsed<Pfs> read_pfs(Source& src, uint64_t offset, uint64_t limit)
{
    uint8_t base[PFS_BASE_HEADER];
    if (const Done r = src.read(offset, base, sizeof base); !r) {
        klog::warn("pfs", "archive header at {} unreadable: {}", offset, r.error());
        return fail(r.error());
    }
    const auto hs = pfs_header_size(base);
    if (!hs) {
        klog::warn("pfs", "no PFS0/HFS0 archive at {} (or a header too big)", offset);
        return fail("not a PFS0 or HFS0 archive, or a header too big");
    }
    klog::verbose("pfs", "archive at {}: header of {} bytes", offset, hs->size);
    std::vector<uint8_t> header((size_t)hs->size);
    if (const Done r = src.read(offset, header.data(), header.size()); !r) {
        klog::warn("pfs", "archive header at {} cut short: {}", offset, r.error());
        return fail(r.error());
    }
    return pfs_parse(header, limit);
}
}   // namespace

Done MemorySource::read(uint64_t offset, uint8_t* out, size_t n)
{
    if (offset > data.size() || n > data.size() - offset) {
        klog::debug("pfs", "memory read of {} at {} past the end ({} bytes)", n, offset, data.size());
        return fail("read past the package's end");
    }
    std::copy(data.begin() + (long)offset, data.begin() + (long)(offset + n), out);
    return {};
}

Done MemorySource::stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink)
{
    if (offset > data.size() || length > data.size() - offset) {
        klog::debug("pfs", "memory stream of {} at {} past the end ({} bytes)", length, offset, data.size());
        return fail("read past the package's end");
    }
    for (uint64_t at = 0; at < length;) {
        const size_t n = (size_t)std::min<uint64_t>(piece ? piece : length, length - at);
        if (!sink(data.data() + offset + at, n)) {
            klog::verbose("pfs", "memory stream stopped by its sink after {} of {} bytes", at, length);
            return fail("stopped");
        }
        at += n;
    }
    return {};
}

const PackageFile* Package::find(const std::string& name) const
{
    for (const PackageFile& f : files)
        if (f.name == name) return &f;
    return nullptr;
}

const PackageFile* Package::content(const ContentId& id) const
{
    const std::string hex = content_id_hex(id);
    for (const char* ext : {".nca", ".ncz", ".cnmt.nca", ".cnmt.ncz"})
        if (const PackageFile* f = find(hex + ext)) {
            klog::verbose("pfs", "content {} found as {}", hex, f->name);
            return f;
        }
    klog::debug("pfs", "content {} not in the package", hex);
    return nullptr;
}

std::vector<const PackageFile*> Package::metas() const
{
    std::vector<const PackageFile*> out;
    for (const PackageFile& f : files)
        if (f.name.ends_with(".cnmt.nca") || f.name.ends_with(".cnmt.ncz")) out.push_back(&f);
    return out;
}

std::vector<const PackageFile*> Package::tickets() const
{
    std::vector<const PackageFile*> out;
    for (const PackageFile& f : files)
        if (f.name.ends_with(".tik")) out.push_back(&f);
    return out;
}

Parsed<Package> package_open(Source& src)
{
    const uint64_t size = src.size();
    uint8_t        head[XCI_HEADER];
    const bool     long_enough = !size || size >= XCI_HEADER;
    Package        pkg;
    const auto     started = std::chrono::steady_clock::now();
    klog::debug("pfs", "opening a package of {} bytes", size);
    if (long_enough && src.read(0, head, sizeof head) && le32(head + 0x100) == 0x44414548) {
        // A game card image: the root HFS0, then its secure partition.
        const auto root = xci_root(head, size);
        if (!root) {
            klog::warn("pfs", "game card image rejected: {}", root.error());
            return fail(root.error());
        }
        klog::debug("pfs", "game card image: root partition at {}", root->offset);
        const auto rp = read_pfs(src, root->offset, size ? size - root->offset : 0);
        if (!rp) return fail(rp.error());
        if (rp->kind != PfsKind::Hfs0) {
            klog::warn("pfs", "game card image whose root is not an HFS0");
            return fail("a game card image whose root is not an HFS0");
        }
        const PfsEntry* secure = nullptr;
        for (const PfsEntry& e : rp->entries)
            if (e.name == "secure") secure = &e;
        if (!secure) {
            klog::warn("pfs", "game card image without a secure partition ({} root entries)", rp->entries.size());
            return fail("a game card image without a secure partition");
        }
        const uint64_t at = root->offset + secure->offset;
        const auto     sp = read_pfs(src, at, secure->size);
        if (!sp) return fail(sp.error());
        pkg.kind = PackageKind::Xci;
        for (const PfsEntry& e : sp->entries)
            pkg.files.push_back(PackageFile{e.name, at + e.offset, e.size});
        klog::info("pfs", "opened a game card image: {} files", pkg.files.size());
        klog::debug("pfs", "game card image opened in {} ms", took_ms(started));
        return pkg;
    }
    const auto p = read_pfs(src, 0, size);
    if (!p) return fail(p.error());
    if (p->kind != PfsKind::Pfs0) {
        klog::warn("pfs", "an HFS0 where an NSP's PFS0 was expected");
        return fail("an HFS0 where an NSP's PFS0 was expected");
    }
    pkg.kind = PackageKind::Nsp;
    for (const PfsEntry& e : p->entries)
        pkg.files.push_back(PackageFile{e.name, e.offset, e.size});
    klog::info("pfs", "opened an NSP: {} files", pkg.files.size());
    klog::debug("pfs", "NSP opened in {} ms", took_ms(started));
    return pkg;
}

}   // namespace install
