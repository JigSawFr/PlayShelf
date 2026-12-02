// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "install/console_core.hpp"

#include <cstring>
#include <format>
#include <utility>
#include <vector>

#include "util/klog.hpp"

namespace install
{
namespace
{
CoreMetaKey core_key(const MetaKey& k)
{
    CoreMetaKey c{};
    c.id = k.id;
    c.version = k.version;
    c.type = std::to_underlying(k.type);
    return c;
}

Done check(Result rc, const char* what)
{
    if (R_SUCCEEDED(rc)) return {};
    klog::warn("install", "console refused: {} (0x{:08X})", what, (unsigned)rc);
    return fail(result_text(rc, what));
}
}   // namespace

std::string result_text(Result rc, const char* what)
{
    return std::format("{}: {:04}-{:04}", what, 2000 + (unsigned)(rc & 0x1ff), (unsigned)((rc >> 9) & 0x1fff));
}

CoreConsole::CoreConsole(CoreStorage storage)
{
    const Done opening = check(core_install_open(storage), "the console's install services");
    opened = opening.has_value();
    if (!opening) open_error = opening.error();
    klog::debug("install", "console install services on storage {}: {}", (int)storage,
                opened ? "open" : "not available");
}

CoreConsole::~CoreConsole()
{
    if (opened) core_install_close();
    klog::debug("install", "console install services released");
}

bool CoreConsole::has_content(const ContentId& id)
{
    bool         has = false;
    const Result rc = core_content_has(id.data(), &has);
    klog::verbose("install", "console has content {}: rc=0x{:08X} {}", content_id_hex(id), (unsigned)rc, has);
    return R_SUCCEEDED(rc) && has;
}

Done CoreConsole::create_placeholder(const ContentId& id, uint64_t size)
{
    klog::debug("install", "console: placeholder {} of {} bytes", content_id_hex(id), size);
    return check(core_placeholder_create(id.data(), size), "creating a placeholder");
}

Done CoreConsole::write_placeholder(const ContentId& id, uint64_t offset, const uint8_t* data, size_t size)
{
    return check(core_placeholder_write(id.data(), offset, data, size), "writing a placeholder");
}

Done CoreConsole::flush_placeholders()
{
    klog::verbose("install", "console: flushing the placeholders");
    return check(core_placeholder_flush(), "flushing the placeholders");
}

Done CoreConsole::register_placeholder(const ContentId& id)
{
    klog::debug("install", "console: registering content {}", content_id_hex(id));
    return check(core_placeholder_register(id.data()), "registering a content");
}

Done CoreConsole::register_placeholder_as(const ContentId& placeholder, const ContentId& content)
{
    klog::debug("install", "console: registering placeholder {} as content {}", content_id_hex(placeholder),
                content_id_hex(content));
    return check(core_placeholder_register_as(placeholder.data(), content.data()), "registering a content");
}

std::optional<uint64_t> CoreConsole::content_size(const ContentId& id)
{
    u64          size = 0;
    const Result rc = core_content_size(id.data(), &size);
    if (R_FAILED(rc)) {
        klog::verbose("install", "console: size of content {} unknown: 0x{:08X}", content_id_hex(id), (unsigned)rc);
        return std::nullopt;
    }
    klog::verbose("install", "console: content {} is {} bytes", content_id_hex(id), size);
    return size;
}

Done CoreConsole::read_content(const ContentId& id, uint64_t offset, std::span<uint8_t> out)
{
    return check(core_content_read(id.data(), offset, out.data(), out.size()), "reading a content");
}

bool CoreConsole::has_placeholder(const ContentId& id)
{
    bool         has = false;
    const Result rc = core_placeholder_has(id.data(), &has);
    klog::verbose("install", "console has placeholder {}: rc=0x{:08X} {}", content_id_hex(id), (unsigned)rc, has);
    return R_SUCCEEDED(rc) && has;
}

std::vector<ContentId> CoreConsole::placeholders()
{
    // An install leaves one at most; a few others' installers may have too.
    constexpr int              MAX = 256;
    std::vector<uint8_t>       raw(16 * MAX);
    int                        count = 0;
    std::vector<ContentId>     out;
    const Result               rc = core_placeholder_list(reinterpret_cast<u8(*)[16]>(raw.data()), MAX, &count);
    if (R_FAILED(rc)) {
        klog::warn("install", "console: placeholders not listed: 0x{:08X}", (unsigned)rc);
        return out;
    }
    klog::debug("install", "console: {} placeholders left on the storage", count);
    for (int i = 0; i < count; i++) {
        ContentId id;
        std::memcpy(id.data(), raw.data() + 16 * i, 16);
        out.push_back(id);
    }
    return out;
}

void CoreConsole::delete_placeholder(const ContentId& id)
{
    klog::verbose("install", "console: deleting placeholder {}", content_id_hex(id));
    core_placeholder_delete(id.data());
}

void CoreConsole::delete_content(const ContentId& id)
{
    klog::debug("install", "console: deleting content {}", content_id_hex(id));
    core_content_delete(id.data());
}

uint64_t CoreConsole::free_space()
{
    u64          free_bytes = 0;
    const Result rc = core_free_space(&free_bytes);
    klog::debug("install", "console: {} bytes free on the storage (rc=0x{:08X})", free_bytes, (unsigned)rc);
    return R_SUCCEEDED(rc) ? free_bytes : 0;
}

std::optional<std::vector<uint8_t>> CoreConsole::get_meta(const MetaKey& key)
{
    const CoreMetaKey k = core_key(key);
    u64               size = 0;
    bool              found = false;
    const Result      rc = core_meta_get(&k, nullptr, 0, &size, &found);
    if (R_FAILED(rc) || !found) {
        klog::debug("install", "console: no content meta {:016X} v{} (rc=0x{:08X})", key.id, key.version,
                    (unsigned)rc);
        return std::nullopt;
    }
    std::vector<uint8_t> rec((size_t)size);
    if (R_FAILED(core_meta_get(&k, rec.data(), rec.size(), &size, &found)) || !found) {
        klog::warn("install", "console: content meta {:016X} v{} could not be read", key.id, key.version);
        return std::nullopt;
    }
    klog::debug("install", "console: content meta {:016X} v{}: {} bytes", key.id, key.version, size);
    return rec;
}

Done CoreConsole::set_meta(const MetaKey& key, const std::vector<uint8_t>& record)
{
    const CoreMetaKey k = core_key(key);
    klog::debug("install", "console: setting content meta {:016X} v{} ({} bytes)", key.id, key.version,
                record.size());
    return check(core_meta_set(&k, record.data(), record.size()), "setting a content meta record");
}

Done CoreConsole::remove_meta(const MetaKey& key)
{
    const CoreMetaKey k = core_key(key);
    klog::debug("install", "console: removing content meta {:016X} v{}", key.id, key.version);
    return check(core_meta_remove(&k), "removing a content meta record");
}

Done CoreConsole::commit_meta()
{
    klog::debug("install", "console: committing the content meta records");
    return check(core_meta_commit(), "committing the content meta records");
}

Done CoreConsole::push_application_record(uint64_t application_id, const MetaKey& key)
{
    const CoreMetaKey k = core_key(key);
    klog::debug("install", "console: pushing the application record of {:016X}", application_id);
    return check(core_push_application_record(application_id, &k), "pushing the application record");
}

void CoreConsole::application_changed(uint64_t application_id, uint32_t launch_version)
{
    const Result rc = core_application_changed(application_id, launch_version);
    klog::debug("install", "console: application {:016X} changed (launch version {}): rc=0x{:08X}", application_id,
                launch_version, (unsigned)rc);
}

Parsed<bool> CoreConsole::read_through_system(uint64_t application_id, const std::function<bool()>& stop,
                                              const std::function<void(uint64_t, uint64_t)>& progress)
{
    struct Ctx
    {
        const std::function<bool()>&                       stop;
        const std::function<void(uint64_t, uint64_t)>&     progress;
    } ctx{stop, progress};
    bool         reached = false;
    klog::debug("install", "console: reading title {:016X} through the system", application_id);
    const Result rc = core_romfs_read_all(
        application_id,
        [](void* user, u64 done, u64 total) {
            const Ctx& c = *static_cast<const Ctx*>(user);
            if (c.progress) c.progress(done, total);
            return !(c.stop && c.stop());
        },
        &ctx, &reached);
    if (!reached) {
        klog::debug("install", "console: title {:016X} has no data storage to read", application_id);
        return false;
    }
    if (R_FAILED(rc)) {
        if (stop && stop()) {
            klog::info("install", "console: read of title {:016X} cancelled", application_id);
            return fail("cancelled");
        }
        klog::warn("install", "console: read of title {:016X} failed: 0x{:08X}", application_id, (unsigned)rc);
        return fail(result_text(rc, "reading the title as the game reads it"));
    }
    klog::debug("install", "console: title {:016X} read through the system", application_id);
    return true;
}

Done CoreConsole::replace_application_record(uint64_t application_id, const std::vector<MetaKey>& keys)
{
    std::vector<CoreMetaKey> k;
    for (const MetaKey& m : keys) k.push_back(core_key(m));
    klog::debug("install", "console: replacing the application record of {:016X} with {} keys", application_id,
                keys.size());
    return check(core_replace_application_record(application_id, k.data(), k.size()), "replacing the application record");
}

Done CoreConsole::import_ticket(const std::vector<uint8_t>& ticket, const std::vector<uint8_t>& certificate)
{
    klog::debug("install", "console: importing a ticket ({} bytes, certificate {} bytes)", ticket.size(),
                certificate.size());
    return check(core_import_ticket(ticket.data(), ticket.size(), certificate.data(), certificate.size()),
                 "importing a ticket");
}

uint32_t CoreConsole::system_version() { return core_system_version(); }

Parsed<NcaKeys> core_keys()
{
    NcaKeys k;
    if (const Done r = check(core_header_key(k.header_key.data()), "deriving the header key"); !r) return fail(r.error());
    klog::debug("install", "console: header key derived");
    k.unwrap = [](uint8_t generation, uint8_t index, const uint8_t in[16], uint8_t out[16]) {
        return R_SUCCEEDED(core_unwrap_key(generation, index, in, out));
    };
    return k;
}

Parsed<std::map<uint64_t, uint32_t>> installed_versions()
{
    // A console holds a few thousand at most: games, their updates, their
    // add-ons.
    constexpr int            MAX = 8192;
    std::vector<CoreMetaKey> keys(MAX);
    int                      count = 0;
    std::map<uint64_t, uint32_t> out;
    const Result             rc = core_installed_list(keys.data(), MAX, &count);
    if (R_FAILED(rc)) {
        klog::warn("install", "installed titles not listed: 0x{:08X}", (unsigned)rc);
        return fail(result_text(rc, "ncm"));
    }
    klog::debug("install", "installed list: {} records", count);
    for (int i = 0; i < count; i++) {
        auto it = out.find(keys[(size_t)i].id);
        if (it == out.end()) out[keys[(size_t)i].id] = keys[(size_t)i].version;
        else if (it->second < keys[(size_t)i].version) it->second = keys[(size_t)i].version;
    }
    klog::debug("install", "installed versions: {} applications", out.size());
    return out;
}

}   // namespace install
