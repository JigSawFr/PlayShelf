// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/download_job.hpp"

#include <algorithm>
#include <aurore.hpp>
#include <chrono>
#include <sys/stat.h>
#include <sys/statvfs.h>

#include "core/sim_env.h"
#include "download/recovery.hpp"
#include "install/console_core.hpp"
#include "install/prefix_source.hpp"
#include "lantern_app/nup_place.hpp"
#include "lantern_app/package.hpp"
#include "library/titles.hpp"
#include "util/paths.hpp"
#include "lantern_app/range_source.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/cpu_boost.hpp"
#include "util/crypto_backend.hpp"
#include "util/klog.hpp"

namespace download_job
{
uint64_t file_size(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 ? (uint64_t)st.st_size : 0;
}

namespace
{
// A package's source whose transfer, cut short (the network, a busy
// server), pauses the install instead of failing it: its journal kept, it
// is tried again from there. On the worker thread.
class CutSource : public install::Source
{
  public:
    CutSource(install::Source& src, Control& ctl, std::string* why) : inner(src), control(ctl), reason(why) {}
    uint64_t      size() const override { return inner.size(); }
    install::Done read(uint64_t offset, uint8_t* out, size_t n) override { return watch(inner.read(offset, out, n)); }
    install::Done stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
    {
        return watch(inner.stream(offset, length, sink));
    }

  private:
    install::Done watch(install::Done done)
    {
        if (done || control.stop) return done;
        const download::Cause c = download::cause_of(done.error());
        klog::debug("download", "package read failed ({}): {}",
                    c == download::Cause::Network ? "network" : c == download::Cause::Server ? "server" : "other", done.error());
        if (c == download::Cause::Network || c == download::Cause::Server) {
            klog::warn("download", "transfer cut, job paused to be tried again");
            *reason = done.error();
            control.cut = true;
            control.pause = true;
        }
        return done;
    }
    install::Source& inner;
    Control&         control;
    std::string*     reason;
};

// A package that is not on the SD card: the install reads its file only.
class LocalOnly : public install::Source
{
  public:
    explicit LocalOnly(uint64_t size) : total(size) {}
    uint64_t size() const override { return total; }
    install::Done read(uint64_t, uint8_t*, size_t) override { return std::unexpected("the package is not on the SD card"); }
    install::Done stream(uint64_t, uint64_t, const std::function<bool(const uint8_t*, size_t)>&) override
    {
        return std::unexpected("the package is not on the SD card");
    }

  private:
    uint64_t total;
};
}   // namespace

// On the worker thread.
Outcome run(const download::Job& job, const library::Server& server, const std::vector<download::Job>& snapshot,
            const std::shared_ptr<Control>& ctl, const std::string& fetched, const Hooks& hooks)
{
    using namespace install;
    Outcome o;
    const auto t_start = std::chrono::steady_clock::now();
    klog::debug("download", "run: {} byte(s), internal {}, journal {}, {} job(s) in the snapshot", job.size,
                job.internal,
                job.journal.has_value(), snapshot.size());
    auto    stopped = [&]() {
        o.paused = ctl->pause.load() && !ctl->cancel.load();
        o.cancelled = ctl->cancel.load();
        klog::info("download", "run stopped: {}", o.cancelled ? "cancelled" : o.paused ? "paused" : "stopped");
        return o;
    };
    std::string cut_why;
    // What a fetch ahead left on the SD card (checked by the Lantern client as
    // it was written) is read from the file; the rest of the package is read
    // from the server where the installer asks, a signed range at a time.
    const std::string& path = fetched;
    if (job.size == 0 || job.sha256.empty()) {
        klog::warn("download", "no size or checksum from the catalogue (size {}, checksum {})", job.size,
                   job.sha256.empty() ? "missing" : "present");
        o.why = "the catalogue gave no size or checksum for this package: read the server again";
        return o;
    }
    const uint64_t        have = std::min(file_size(path), job.size);
    lantern_app::Platform platform;
    std::unique_ptr<lantern_app::RangeSource> remote;
    klog::debug("download", "on the SD card: {} of {} byte(s), {} to read from the server", have, job.size,
                job.size - have);
    if (have < job.size) {
        std::string why;
        auto        client = lantern_app::open_client(platform, server, job.url, &why);
        if (!client) {
            klog::warn("download", "server client not opened for {}: {}", klog::url_label(job.url), why);
            o.why = why;
            return ctl->stop ? stopped() : o;
        }
        klog::verbose("download", "range source ready for {}", klog::url_label(job.url));
        remote = std::make_unique<lantern_app::RangeSource>(std::move(client), lantern_app::PackageRequest{job.url, job.size, job.sha256, {}});
    }
    LocalOnly    local(job.size);
    PrefixSource prefixed(path, have, remote ? static_cast<install::Source&>(*remote) : local);
    CutSource    src(prefixed, *ctl, &cut_why);
    const auto pkg = package_open(src);
    if (!pkg) {
        klog::warn("download", "package not opened: {}", pkg.error());
        o.why = pkg.error();
        return ctl->stop ? stopped() : o;
    }
    klog::debug("download", "package opened, storage {}", job.internal ? "NAND" : "SD");
    CoreConsole console(job.internal ? CoreStorage_Nand : CoreStorage_Sd);
    if (!console.ok()) {
        klog::warn("download", "console storage not available: {}", console.error());
        o.why = console.error();
        return o;
    }
    // What an install cut short and given up (or another installer) left.
    size_t orphaned = 0;
    for (const ContentId& id : download::orphans(console.placeholders(), snapshot)) {
        orphaned++;
        aurore::Logger::info("downloads: an orphan placeholder deleted ({})", content_id_hex(id));
        console.delete_placeholder(id);
    }
    klog::debug("download", "{} orphan placeholder(s) deleted", orphaned);
    const auto keys = core_keys();
    if (!keys) {
        klog::warn("download", "keys not available: {}", keys.error());
        o.why = keys.error();
        return o;
    }

    auto              last = std::chrono::steady_clock::now();
    InstallCallbacks  cb;
    cb.cancel = &ctl->cancel;
    cb.pause = &ctl->pause;
    cb.progress = [&](uint64_t done, uint64_t total, const std::string&) {
        // PlayShelf quitting: the job pauses, to go on at the next start.
        if (ui::quitting()) {
            ctl->pause = true;
            ctl->stop = true;
            klog::info("download", "app quitting: job pauses");
        }
        const auto t = std::chrono::steady_clock::now();
        if (t - last < std::chrono::milliseconds(500) && done < total) return;
        last = t;
        klog::verbose("download", "progress {} / {} byte(s)", done, total);
        aurore::sync([hooks, done, total]() { hooks.progress(done, total); });
    };
    cb.journal = [hooks](const Journal& jn) {
        klog::verbose("download", "journal saved");
        aurore::sync([hooks, jn]() { hooks.journal(jn); });
    };
    // The simulators' packages are signed with the host tests' key: with
    // PLAYSHELF_SIM_SIGNED (the web simulator's demo server), taken as
    // Nintendo's. Never set on the console.
    const bool unsigned_ok = job.accept_unsigned || sim_env_flag("PLAYSHELF_SIM_SIGNED");
    Installer  inst(src, *pkg, console, *keys,
                    InstallOptions{unsigned_ok ? SignaturePolicy::Off : SignaturePolicy::Require, false}, cb);
    klog::debug("download", "signature policy: {}", unsigned_ok ? "off" : "required");
    if (job.journal) {
        klog::info("download", "resuming from a saved journal");
        inst.resume_from(*job.journal);
    }
    if (const Done prepared = inst.prepare(); !prepared) {
        klog::warn("download", "install not prepared: {}", prepared.error());
        o.why = prepared.error();
        return ctl->stop ? stopped() : o;
    }
    o.total = inst.bytes_to_write();
    klog::info("download", "install starts: {} byte(s) to write", o.total);
    const auto  began = std::chrono::steady_clock::now();
    cpu_boost::Guard boost(config::get().cpu_boost);
    const Done ran = inst.run();
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    // The pace of the install, with what it ran on (Developer › Encryption), to compare settings.
    if (ran.has_value() && seconds > 0.5)
        aurore::Logger::info("downloads: {} written: {} bytes in {:.1f} s, {:.1f} MB/s; {}", job.name, o.total, seconds,
                             (double)o.total / seconds / 1e6, crypto::status());
    o.ok = ran.has_value();
    if (!ran) o.why = ran.error();
    if (o.ok) o.programs = inst.programs();
    klog::debug("download", "install ran for {:.1f} s: {}, paused {}, cut {}", seconds, o.ok ? "ok" : o.why,
                inst.paused(),
                ctl->cut.load());
    klog::debug("download", "run took {} ms",
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
    // The transfer cut, the user not pausing: a failure to try again, the
    // journal kept.
    if (!o.ok && inst.paused() && ctl->cut && !ctl->stop) {
        klog::warn("download", "transfer cut, to try again: {}", cut_why);
        o.why = cut_why;
        return o;
    }
    if (!o.ok && (inst.paused() || ctl->cancel)) return stopped();
    o.undone = !o.ok;
    if (!o.ok) klog::warn("download", "install failed and undone: {}", o.why);
    o.unsigned_content = !o.ok && o.why.contains("not signed by Nintendo");
    o.compressed_content = o.unsigned_content && inst.stopped_at_compressed();
    return o;
}

std::string placed_book_file()
{
    return paths::data_dir() + "/placed.json";
}

std::vector<lantern_app::PlaceFile> place_plan(const download::Job& job)
{
    char id[17];
    std::snprintf(id, sizeof id, "%016llX", (unsigned long long)job.title_id);
    const std::string title = job.game.empty() ? library::clean_name(job.name) : job.game;
    return lantern_app::nup_plan(title, id, (int64_t)job.version.value_or(0), job.size, job.place_split);
}

// On the worker thread.
Outcome run_place(const download::Job& job, const library::Server& server, const std::shared_ptr<Control>& ctl,
                  const Hooks& hooks)
{
    Outcome o;
    const auto t_start = std::chrono::steady_clock::now();
    klog::info("place", "job: {} byte(s), parts {}", job.size, job.place_split ? "over 4 GiB" : "never");
    if (job.size == 0 || job.sha256.empty()) {
        klog::warn("place", "no size or checksum from the catalogue (size {}, checksum {})", job.size,
                   job.sha256.empty() ? "missing" : "present");
        o.why = "the catalogue gave no size or checksum for this package: read the server again";
        return o;
    }
    const std::vector<lantern_app::PlaceFile> plan = place_plan(job);
    const std::string                         root = paths::sd_root();
    // Room for what is still to write (a resume keeps what is there), with 64 MiB to spare.
    uint64_t have = 0;
    for (const auto& p : plan) have += std::min(file_size(root + p.path + ".part"), p.size);
    struct statvfs fs;
    if (::statvfs(root.c_str(), &fs) == 0) {
        const uint64_t room = (uint64_t)fs.f_bavail * fs.f_frsize, need = job.size - std::min(have, job.size);
        klog::debug("place", "SD card: {} byte(s) free, {} to write", room, need);
        if (room < need + (64ull << 20)) {
            klog::warn("place", "no room: {} free, {} needed", room, need);
            o.why = "the SD card has no room for this package: " + std::to_string((need + (64ull << 20) - room) >> 20) +
                    " MiB more are needed";
            return o;
        }
    }
    lantern_app::Platform platform;
    lantern_app::PackageRequest request{ job.url, job.size, job.sha256, {} };
    auto last = std::chrono::steady_clock::now();
    const auto got = lantern_app::place_package(platform, server, request, plan, root, &ctl->stop, [&](uint64_t n) {
        const auto t = std::chrono::steady_clock::now();
        if (t - last < std::chrono::milliseconds(500) && n < job.size) return;
        last = t;
        klog::verbose("place", "progress {} / {} byte(s)", n, job.size);
        aurore::sync([hooks, n, total = job.size]() { hooks.progress(n, total); });
    });
    o.total = job.size;
    if (got.stopped) {
        o.paused = ctl->pause.load() && !ctl->cancel.load();
        o.cancelled = ctl->cancel.load();
        klog::info("place", "stopped: {}", o.cancelled ? "cancelled" : "paused");
        if (o.cancelled) lantern_app::drop_parts(plan, root);
        return o;
    }
    if (!got.ok) {
        o.why = got.why;
        klog::warn("place", "job failed: {}", o.why);
        return o;
    }
    // Placed and checked: the book, then the older version of the game goes (L-A.1-5).
    lantern_app::PlacedRecord rec;
    char id[17];
    std::snprintf(id, sizeof id, "%016llX", (unsigned long long)job.title_id);
    rec.app_id = id;
    rec.version_code = (int64_t)job.version.value_or(0);
    rec.name = job.game.empty() ? library::clean_name(job.name) : job.game;
    rec.server_uid = server.uid;
    rec.size = job.size;
    for (const auto& f : got.files) rec.files.push_back(f.path);
    if (const std::string why = lantern_app::commit_placed(placed_book_file(), root, rec); !why.empty()) {
        // The files are in place: the game is there, only the list is not.
        klog::warn("place", "placed, but not listed: {}", why);
        aurore::Logger::warning("downloads: {} placed, but placed.json says nothing of it: {}", job.name, why);
    }
    o.ok = true;
    klog::info("place", "job done in {} ms: {} file(s)",
               std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count(),
               got.files.size());
    return o;
}

}   // namespace download_job
