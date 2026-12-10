// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/download_flow.hpp"

#include <algorithm>
#include <atomic>
#include <aurore.hpp>
#include <aurore/cadran/ui/cadran_frame.hpp>
#include <chrono>
#include <dirent.h>
#include <map>
#include <set>
#include <memory>
#include <sys/stat.h>
#include <sys/statvfs.h>

#include "action/download_job.hpp"
#include "action/library_flow.hpp"
#include "action/local_saves_flow.hpp"
#include "action/rebuilt.hpp"
#include "action/safety_logic.hpp"
#include "action/safety_probe.hpp"
#include "action/screen_flow.hpp"
#include "core/awake.h"
#include "core/sim_env.h"
#include "download/recovery.hpp"
#include "install/console_core.hpp"
#include "install/installer.hpp"
#include "install/prefix_source.hpp"
#include "lantern_app/package.hpp"
#include "lantern_app/range_source.hpp"
#include "library/catalog.hpp"
#include "library/servers.hpp"
#include "library/services.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/cpu_boost.hpp"
#include "util/crypto_backend.hpp"
#include "util/http.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"
#include "util/patches.hpp"

using namespace aurore::literals;

namespace download_flow
{
namespace
{
using download_job::Control;
using download_job::Outcome;

// The UI thread's only.
std::vector<download::Job>     s_jobs;
Listeners                      s_listeners;
bool                           s_loaded = false;
bool                           s_patches_checked = false, s_safety_checked = false, s_asking = false;
std::set<uint64_t>             s_cheats_told;   // the games whose cheats were spoken of this run
std::set<uint64_t>             s_saves_kept;    // the games whose saves were backed up before an update this run
std::string                    s_running;   // the running job's id
std::shared_ptr<Control>       s_control;
Live                           s_live;
download::Rate                 s_rate;
double                         s_last_byte = 0;   // when the running job's count last went on
bool                           s_ticking = false;

// A package fetched ahead (config prefetch) into ahead_path(): how much of
// it is there, while a worker fetches more.
struct Ahead
{
    std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
    bool                               running = false;
    bool                               drop = false;   // its job removed: the file goes once the worker ends
    bool                               failed = false; // could not (no room, the server refused): not tried again this run
    uint64_t                           have = 0, total = 0;
};
std::map<std::string, Ahead> s_ahead;    // by job id
std::string                  s_starting; // a job about to run, waiting for its fetch ahead to stop

std::string ahead_dir()
{
    return paths::cache_dir() + "/prefetch";
}

std::string ahead_path(const std::string& id)
{
    return ahead_dir() + "/" + id + ".part";
}

// The room where the files fetched ahead go: the SD card, the installs'.
uint64_t sd_free()
{
    paths::ensure_dir(ahead_dir());
    struct statvfs fs;
    const bool     ok = statvfs(ahead_dir().c_str(), &fs) == 0;
    const uint64_t free_bytes = ok ? (uint64_t)fs.f_bavail * fs.f_frsize : 0;
    klog::verbose("download", "SD free space: {} byte(s) (statvfs {})", free_bytes, ok ? "ok" : "failed");
    return free_bytes;
}

double now_seconds()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

download::Job* find(const std::string& id)
{
    for (download::Job& j : s_jobs)
        if (j.id == id) return &j;
    return nullptr;
}

void changed()
{
    show_pill();
    s_listeners.notify();
}

void save()
{
    const std::vector<download::Job> copy = s_jobs;
    klog::verbose("download", "queue save asked: {} job(s)", copy.size());
    ui::write_later("queue", [copy]() {
        std::string why;
        if (!download::save_queue(copy, &why)) {
            klog::warn("download", "queue not saved ({} job(s)): {}", copy.size(), why);
            aurore::Logger::warning("downloads: the queue could not be saved: {}", why);
        } else {
            klog::debug("download", "queue saved: {} job(s)", copy.size());
        }
    }, download::queue_file());
}

void awake(bool on)
{
    klog::debug("download", "awake {} (keep_awake setting {})", on, config::get().keep_awake);
    core_keep_awake(on && config::get().keep_awake);
    screen_flow::active(on && config::get().keep_awake);
}

// The job's server, when it is still there.
std::optional<library::Server> server_for(const download::Job& job)
{
    if (job.server_id.empty()) {
        klog::verbose("download", "job {}: no server id", job.id);
        return std::nullopt;
    }
    const std::vector<library::Server> servers = library::load_servers();
    const library::Server*             s = library::find_server(servers, job.server_id);
    if (!s) klog::warn("download", "job {}: its server is gone ({} server(s) known)", job.id, servers.size());
    return s ? std::optional<library::Server>(*s) : std::nullopt;
}

void start_next();
void tick();

// The jobs whose time to be tried again came: waiting again.
void retry_due()
{
    const double now = now_seconds();
    bool         any = false;
    for (download::Job& j : s_jobs)
        if (j.state == download::State::Failed && j.retry_at > 0 && j.retry_at <= now) {
            aurore::Logger::info("downloads: {} tried again ({} of {})", j.name, j.attempts, download::RETRIES);
            klog::info("download", "job {} tried again ({} of {})", j.id, j.attempts, download::RETRIES);
            j.retry_at = 0;
            j.state = download::State::Waiting;
            any = true;
        }
    if (!any) return;
    save();
    changed();
    start_next();
}

// Every second while a job runs or waits to be tried again: the screens
// told (a job standing still, the time before a try), the tries due made.
void tick()
{
    const bool waiting_retry = std::any_of(s_jobs.begin(), s_jobs.end(), [](const download::Job& j) { return j.retry_at > 0; });
    if (s_running.empty() && !waiting_retry) {
        s_ticking = false;
        return;
    }
    s_ticking = true;
    klog::verbose("download", "tick: running {}, waiting for a retry {}", !s_running.empty(), waiting_retry);
    retry_due();
    const bool quiet = !s_running.empty() && now_seconds() - s_last_byte >= download::QUIET_SHOWN;
    if (quiet || waiting_retry) changed();
    aurore::delay(1000, []() { tick(); });
}

void start_ticking()
{
    if (!s_ticking) tick();
}

// What was fetched ahead of a job, forgotten and its file deleted (the
// worker's end does it when one still runs).
void drop_ahead(const std::string& id)
{
    const auto it = s_ahead.find(id);
    if (it != s_ahead.end() && it->second.running) {
        klog::debug("download", "fetch ahead of {}: dropped when its worker ends", id);
        it->second.drop = true;
        *it->second.stop = true;
        return;
    }
    klog::debug("download", "fetch ahead of {}: dropped now", id);
    s_ahead.erase(id);
    std::remove(ahead_path(id).c_str());
}

void fetch_ahead();

// A worker's end, on the UI thread.
void ahead_ended(const std::string& id, uint64_t have, uint64_t total, const std::string& why)
{
    Ahead& a = s_ahead[id];
    a.running = false;
    a.have = have;
    if (total) a.total = total;
    klog::debug("download", "fetch ahead of {} ended: {} of {} byte(s), {}", id, have, a.total,
                why.empty() ? "ok" : why);
    if (a.drop || !find(id)) {
        drop_ahead(id);
    } else if (!why.empty() && why != "cancelled") {
        aurore::Logger::warning("downloads: fetching ahead of {} stopped: {}", find(id)->name, why);
        a.failed = true;
    }
    changed();
    if (s_starting == id) {
        s_starting.clear();
        start_next();
    } else {
        fetch_ahead();
    }
}

// While a job runs: the next waiting ones (config prefetch) fetched into
// files of the cache, each by a worker of its own, while the SD card has
// room for them and for their install.
void fetch_ahead()
{
    const int count = config::get().prefetch;
    if (count <= 0 || s_running.empty()) {
        klog::verbose("download", "fetch ahead: nothing to do (prefetch {}, running {})", count, !s_running.empty());
        return;
    }
    const uint64_t reserve = s_live.total > s_live.done ? s_live.total - s_live.done : 0;
    for (size_t i : download::ahead_jobs(s_jobs, s_running, count)) {
        const download::Job& job = s_jobs[i];
        Ahead&               a = s_ahead[job.id];
        if (a.running || a.failed || (a.total && a.have >= a.total)) {
            klog::verbose("download", "fetch ahead of {}: skipped (running {}, failed {}, {} of {} byte(s))", job.id,
                          a.running,
                          a.failed, a.have, a.total);
            continue;
        }
        a.running = true;
        a.stop = std::make_shared<std::atomic<bool>>(false);
        const auto server = server_for(job);
        if (!server || job.size == 0 || job.sha256.empty()) {
            klog::warn("download", "fetch ahead of {}: not possible (server {}, size {}, checksum {})", job.id,
                       server.has_value(),
                       job.size, job.sha256.empty() ? "missing" : "present");
            a.running = false;
            a.failed = true;
            continue;
        }
        const std::string id = job.id, path = ahead_path(job.id);
        const lantern_app::PackageRequest request{job.url, job.size, job.sha256, {}};
        const auto        stop = a.stop;
        aurore::Logger::info("downloads: fetching {} ahead", job.name);
        klog::info("download", "fetching job {} ahead ({} byte(s), reserve {})", job.id, job.size, reserve);
        ui::in_background("fetch ahead", [id, server = *server, request, path, stop, reserve]() {
            const uint64_t total = request.size;
            uint64_t       have = download_job::file_size(path);
            klog::debug("download", "fetch ahead of {}: {} of {} byte(s) already on the SD card", id, have, total);
            if (have > total) {   // another package's: started over
                klog::warn("download", "fetch ahead of {}: file larger than the package, started over", id);
                std::remove(path.c_str());
                have = 0;
            }
            if (have < total && !download::room_ahead(sd_free(), total - have, total, reserve)) {
                klog::warn("download", "fetch ahead of {}: no room on the SD card", id);
                aurore::sync([id, have, total]() { ahead_ended(id, have, total, "no room on the SD card"); });
                return;
            }
            std::string why;
            if (have < total) {
                lantern_app::Platform platform;
                auto                  last = std::chrono::steady_clock::now();
                const auto            got = lantern_app::fetch_package(platform, server, request, path, stop.get(), [&](uint64_t n) {
                    const auto t = std::chrono::steady_clock::now();
                    if (t - last < std::chrono::milliseconds(500)) return;
                    last = t;
                    klog::verbose("download", "fetch ahead of {}: {} / {} byte(s)", id, n, total);
                    aurore::sync([id, n, total]() {
                        Ahead& now = s_ahead[id];
                        now.have = n;
                        now.total = total;
                        changed();
                    });
                });
                if (!got.ok) why = got.stopped ? "cancelled" : got.why;
                klog::debug("download", "fetch ahead of {}: transfer {}", id, got.ok ? "ok" : why);
            }
            have = download_job::file_size(path);
            if (have >= total) why.clear();
            aurore::sync([id, have, total, why]() { ahead_ended(id, have, total, why); });
        });
    }
}

void finished(const std::string& id, const Outcome& o)
{
    klog::debug("download", "job {} finished: ok {}, cancelled {}, paused {}, undone {}", id, o.ok, o.cancelled,
                o.paused, o.undone);
    s_running.clear();
    s_control.reset();
    s_live = Live{};
    s_rate.reset();
    download::Job* j = find(id);
    // What was fetched ahead of it: of no use once it is installed or given
    // up (a content that failed may be the file's fault); kept while it may
    // take up again.
    if (o.ok || o.cancelled || o.undone) drop_ahead(id);
    if (j && o.cancelled) {
        klog::info("download", "job {} cancelled and removed", id);
        std::erase_if(s_jobs, [&](const download::Job& x) { return x.id == id; });
    } else if (j && o.ok) {
        if (j->place) aurore::Logger::info("downloads: {} placed in Games", j->name);
        else aurore::Logger::info("downloads: {} installed", j->name);
        klog::info("download", "job {} {}: {} byte(s)", id, j->place ? "placed" : "installed", o.total);
        rebuilt::note(o.programs);
        j->state = download::State::Done;
        j->journal.reset();
        j->done = j->total;
        j->attempts = 0;
        ui::notify(aurore::getStr(j->place ? "playshelf/downloads/placed_toast" : "playshelf/downloads/done_toast", j->name),
                   ui::Toast::Done);
    } else if (j && o.paused) {
        klog::info("download", "job {} paused", id);
        j->state = download::State::Paused;
    } else if (j) {
        aurore::Logger::warning("downloads: {} failed: {}", j->name, o.why);
        klog::error("download", "job {} failed: {} (unsigned {}, attempt {})", id, o.why, o.unsigned_content,
                    j->attempts);
        j->state = download::State::Failed;
        j->error = o.why;
        j->unsigned_content = o.unsigned_content;
        j->compressed_content = o.compressed_content;
        // The install undid what its runs did: nothing left to take up.
        if (o.undone) j->journal.reset();
        const auto delay = download::retry_delay(download::cause_of(o.why, o.unsigned_content), j->attempts);
        if (delay) {
            j->attempts++;
            j->retry_at = now_seconds() + *delay;
            aurore::Logger::info("downloads: {} tried again in {} s", j->name, *delay);
            klog::info("download", "job {} will be tried again in {} s", id, *delay);
        } else {
            klog::warn("download", "job {} given up: no retry", id);
            ui::notify(aurore::getStr("playshelf/downloads/failed_toast", j->name), ui::Toast::Refused);
        }
        start_ticking();
    }
    save();
    changed();
    // What the console has: read again for the Library and Catalogue tabs' covers.
    library_flow::reread_installed([]() { changed(); });
    start_next();
}

void run(download::Job& job)
{
    job.state = download::State::Running;
    job.error.clear();
    job.unsigned_content = false;
    job.compressed_content = false;
    s_running = job.id;
    s_control = std::make_shared<Control>();
    s_live = Live{};
    s_live.id = job.id;
    s_live.done = job.done;
    s_live.total = job.total;
    s_rate.reset();
    s_last_byte = now_seconds();
    awake(true);
    start_ticking();
    klog::info("download", "job {} starts: {} byte(s), done {}, attempt {}, internal {}", job.id, job.size, job.done,
               job.attempts,
               job.internal);

    const auto server = server_for(job);
    const download::Job              copy = job;
    const std::vector<download::Job> snapshot = s_jobs;
    const auto                       ctl = s_control;
    aurore::Logger::info("downloads: {} started", job.name);
    ui::in_background("download", [copy, server, snapshot, ctl]() {
        Outcome o;
        if (server && copy.place) {
            // A `nup`: written under /Games/ for a launcher, nothing installed.
            download_job::Hooks hooks;
            hooks.progress = [id = copy.id](uint64_t done, uint64_t total) {
                if (s_running != id) return;
                if (done > s_live.done) s_last_byte = now_seconds();
                s_live.done = done;
                s_live.total = total;
                s_rate.add(done, now_seconds());
                if (download::Job* j = find(id)) {
                    j->done = done;
                    j->total = total;
                }
                changed();
            };
            o = download_job::run_place(copy, *server, ctl, hooks);
        } else if (server) {
            download_job::Hooks hooks;
            // On the UI thread, from the worker: how far, and what to keep.
            hooks.progress = [id = copy.id](uint64_t done, uint64_t total) {
                if (s_running != id) return;
                klog::verbose("download", "job {}: {} / {} byte(s)", id, done, total);
                if (done > s_live.done) s_last_byte = now_seconds();
                s_live.done = done;
                s_live.total = total;
                s_rate.add(done, now_seconds());
                if (download::Job* j = find(id)) {
                    j->done = s_live.done;
                    j->total = s_live.total;
                }
                changed();
            };
            hooks.journal = [id = copy.id](const install::Journal& jn) {
                if (download::Job* j = find(id)) {
                    klog::verbose("download", "job {}: journal kept", id);
                    j->journal = jn;
                    save();
                }
            };
            o = download_job::run(copy, *server, snapshot, ctl, ahead_path(copy.id), hooks);
        }
        else {
            klog::warn("download", "job {}: server gone, not run", copy.id);
            o.why = download::SERVER_GONE;
        }
        aurore::sync([id = copy.id, o]() { finished(id, o); });
    });
    save();
    changed();
    fetch_ahead();
}

void start_next()
{
    if (!s_running.empty() || s_asking) {
        klog::verbose("download", "start_next: busy (running {}, asking {})", !s_running.empty(), s_asking);
        return;
    }
    const long i = download::next_job(s_jobs);
    if (i < 0) {
        klog::debug("download", "start_next: nothing to run, {} job(s) in the queue", s_jobs.size());
        awake(false);
        return;
    }
    const bool placing = s_jobs[(size_t)i].place;   // a `nup` is written to /Games/: the console's patches and its safety are of no concern
    // Once a run: the console patches signature checks, or the user goes on.
    if (!placing && !s_patches_checked) {
        s_patches_checked = true;
        const auto patched = patches::status(ui::patch_report());
        klog::debug("download", "signature patches status {}", (int)patched);
        if (patched == patches::Status::None) {
            klog::warn("download", "no signature patches: asking the user");
            s_asking = true;
            ui::confirm(
                "playshelf/downloads/no_patches_body"_i18n, "playshelf/downloads/no_patches_go"_i18n,
                []() {
                    klog::info("download", "no signature patches: the user goes on");
                    s_asking = false;
                    start_next();
                },
                []() {
                    klog::info("download", "no signature patches: the user pauses the queue");
                    s_asking = false;
                    pause_all();
                });
            return;
        }
    }
    // Once a run, before the first install: the console is looked at (emuMMC, the names of Nintendo's servers),
    // and the user told when it is at risk. What is not known says nothing.
    if (!placing && !s_safety_checked) {
        s_safety_checked = true;
        s_asking = true;
        ui::in_background("safety", []() {
            const safety_logic::Probe probe = safety_probe::run();
            klog::debug("download", "safety probe: emuMMC {}, Nintendo blocked {}", (int)probe.emummc,
                        (int)probe.nintendo_blocked);
            aurore::sync([probe]() {
                if (!safety_logic::risky(probe)) {
                    klog::debug("download", "safety probe: no risk");
                    s_asking = false;
                    start_next();
                    return;
                }
                klog::warn("download", "safety probe: console at risk, asking the user");
                std::string reasons;
                if (probe.emummc == safety_logic::Answer::No) reasons += "playshelf/downloads/risk_sysmmc"_i18n;
                if (probe.nintendo_blocked == safety_logic::Answer::No) {
                    if (!reasons.empty()) reasons += "\n";
                    reasons += "playshelf/downloads/risk_online"_i18n;
                }
                ui::confirm(
                    aurore::getStr("playshelf/downloads/risk_body", reasons), "playshelf/downloads/no_patches_go"_i18n,
                    []() {
                        klog::info("download", "console risk: the user goes on");
                        s_asking = false;
                        start_next();
                    },
                    []() {
                        klog::info("download", "console risk: the user pauses the queue");
                        s_asking = false;
                        pause_all();
                    });
            });
        });
        return;
    }
    download::Job& job = s_jobs[(size_t)i];
    // What can no longer be done as it stands: its server removed, its
    // package on the console by now (another installer, an earlier job).
    if (!job.server_id.empty()) {
        const std::vector<library::Server> servers = library::load_servers();
        if (!library::find_server(servers, job.server_id)) {
            klog::warn("download", "job {}: its server is no longer there", job.id);
            aurore::Logger::warning("downloads: {}: its server is no longer there", job.name);
            job.state = download::State::Failed;
            job.error = download::SERVER_GONE;
            save();
            changed();
            start_next();
            return;
        }
    }
    if (download::installed_already(job, *library_flow::installed())) {
        aurore::Logger::info("downloads: {} is on the console already", job.name);
        klog::info("download", "job {} is on the console already", job.id);
        job.state = download::State::Done;
        job.journal.reset();
        job.done = job.total;
        ui::notify(aurore::getStr("playshelf/downloads/already_toast", job.name), ui::Toast::Done);
        save();
        changed();
        start_next();
        return;
    }
    // An update changes the game's version, and the cheats installed for it (Atmosphere keeps them by build id)
    // stop matching: once a run per game, the user is told before the update installs, and can leave it.
    if (!job.place && library::kind_of(job.title_id) == library::Kind::Update) {
        const uint64_t game = library::base_of(job.title_id);
        if (!s_cheats_told.contains(game) && !library::installed_cheats(paths::sd_root(), game).empty()) {
            s_cheats_told.insert(game);
            klog::info("download", "cheats installed for {:016X}: asking before its update", game);
            s_asking = true;
            const std::string id = job.id;
            ui::confirm(
                aurore::getStr("playshelf/downloads/cheats_body", job.game.empty() ? job.name : job.game),
                "playshelf/downloads/no_patches_go"_i18n,
                []() {
                    klog::info("download", "cheats: the user goes on with the update");
                    s_asking = false;
                    start_next();
                },
                [id]() {
                    klog::info("download", "cheats: the user leaves the update, job {} paused", id);
                    s_asking = false;
                    pause(id);
                    start_next();
                });
            return;
        }
    }
    // An update can go wrong, and a save is not made again: once a run per game, the saves of its users are
    // copied to the SD card before the update installs (the last few of each user are kept). What cannot be
    // copied is no reason to hold the update back. Preferences can turn it off.
    if (!job.place && config::get().saves_before_update && library::kind_of(job.title_id) == library::Kind::Update) {
        const uint64_t game = library::base_of(job.title_id);
        if (!s_saves_kept.contains(game)) {
            s_saves_kept.insert(game);
            klog::info("download", "saves of {:016X} copied before its update", game);
            s_asking = true;
            const std::string name = job.game.empty() ? job.name : job.game;
            ui::in_background("saves before update", [game, name]() {
                const local_saves_flow::Outcome o = local_saves_flow::back_up_game(game);
                aurore::sync([o, name]() {
                    if (o.copies > 0) ui::notify(aurore::getStr("playshelf/saves_local/auto_done", name, o.copies));
                    if (!o.error.empty()) klog::warn("download", "saves before an update: {}", o.error);
                    klog::debug("download", "saves before an update: {} cop(ies) made", o.copies);
                    if (!o.error.empty()) aurore::Logger::warning("saves before an update: {}: {}", name, o.error);
                    s_asking = false;
                    start_next();
                });
            });
            return;
        }
    }
    // Its fetch ahead stopped first: the install reads its file.
    if (const auto a = s_ahead.find(job.id); a != s_ahead.end() && a->second.running) {
        klog::debug("download", "job {}: waiting for its fetch ahead to stop", job.id);
        s_starting = job.id;
        *a->second.stop = true;
        return;
    }
    run(job);
}

// A job that is not running, removed: what its runs registered deleted.
void undo_stopped(const download::Job& job)
{
    if (job.place) {
        // A `nup` given up: the parts it began are of no use.
        klog::info("download", "undoing a placed job: its .part files are deleted");
        lantern_app::drop_parts(download_job::place_plan(job), paths::sd_root());
        return;
    }
    if (!job.journal) return;
    const install::Journal jn = *job.journal;
    const bool internal = job.internal;
    klog::info("download", "undoing a stopped job: {} content(s) registered, writing {}", jn.registered.size(),
               jn.writing.has_value());
    ui::in_background("download undo", [jn, internal]() {
        install::CoreConsole console(internal ? CoreStorage_Nand : CoreStorage_Sd);
        if (!console.ok()) {
            klog::warn("download", "undo: console storage not available: {}", console.error());
            return;
        }
        for (const auto& id : jn.registered) console.delete_content(id);
        if (jn.writing) console.delete_placeholder(*jn.writing);
        klog::debug("download", "undo done");
        aurore::sync([]() { library_flow::reread_installed([]() { changed(); }); });
    });
}
}   // namespace

void init()
{
    if (s_loaded) return;
    s_loaded = true;
    s_jobs = download::load_queue();
    klog::debug("download", "init: queue read, {} job(s)", s_jobs.size());
    // The files fetched ahead: those of jobs still there taken up, the
    // others deleted.
    if (DIR* d = ::opendir(ahead_dir().c_str())) {
        while (const dirent* e = ::readdir(d)) {
            const std::string name = e->d_name;
            if (name.size() < 6 || name.compare(name.size() - 5, 5, ".part") != 0) continue;
            const std::string id = name.substr(0, name.size() - 5);
            if (find(id)) {
                s_ahead[id].have = download_job::file_size(ahead_path(id));
                klog::debug("download", "init: fetch ahead of {} taken up, {} byte(s)", id, s_ahead[id].have);
            } else {
                klog::debug("download", "init: stale fetch ahead {} deleted", id);
                std::remove(ahead_path(id).c_str());
            }
        }
        ::closedir(d);
    }
    if (!s_jobs.empty()) klog::info("download", "init: {} in the queue, {} not finished", s_jobs.size(),
                                    download::pending(s_jobs));
    if (!s_jobs.empty()) aurore::Logger::info("downloads: {} in the queue, {} not finished", s_jobs.size(), download::pending(s_jobs));
}

const std::vector<download::Job>& jobs()
{
    return s_jobs;
}

Live live()
{
    Live l = s_live;
    if (l.id.empty()) return l;
    l.speed = s_rate.bytes_per_second();
    l.quiet = now_seconds() - s_last_byte;
    l.eta = l.total > l.done ? s_rate.eta(l.total - l.done) : std::nullopt;
    return l;
}

size_t add(std::vector<download::Job> more)
{
    size_t added = 0;
    for (download::Job& j : more) {
        if (s_jobs.size() >= download::MAX_JOBS || download::queued(s_jobs, j.url)) {
            klog::debug("download", "add: {} refused ({})", j.id.empty() ? "a job" : j.id,
                        s_jobs.size() >= download::MAX_JOBS ? "queue full" : "already queued");
            continue;
        }
        if (j.id.empty()) j.id = download::new_job_id();
        j.state = download::State::Waiting;
        klog::verbose("download", "add: job {} ({} byte(s))", j.id, j.size);
        s_jobs.push_back(std::move(j));
        added++;
    }
    klog::info("download", "add: {} of {} job(s) queued, {} in the queue", added, more.size(), s_jobs.size());
    if (!added) return 0;
    save();
    changed();
    start_next();
    return added;
}

void pause(const std::string& id)
{
    download::Job* j = find(id);
    if (!j) {
        klog::debug("download", "pause: job {} not found", id);
        return;
    }
    klog::info("download", "pause asked: job {} ({})", id, id == s_running ? "running" : "not running");
    if (id == s_running && s_control) {
        s_control->pause = true;
        s_control->stop = true;
    } else if (j->state == download::State::Waiting) {
        j->state = download::State::Paused;
        save();
        changed();
    }
}

void resume(const std::string& id)
{
    download::Job* j = find(id);
    if (!j || (j->state != download::State::Paused && j->state != download::State::Failed)) {
        klog::debug("download", "resume: job {} not paused or failed", id);
        return;
    }
    klog::info("download", "resume: job {}", id);
    j->state = download::State::Waiting;
    j->error.clear();
    j->attempts = 0;
    j->retry_at = 0;
    save();
    changed();
    start_next();
}

void install_internal(const std::string& id)
{
    if (download::Job* j = find(id)) {
        klog::info("download", "job {}: install on the internal memory", id);
        j->internal = true;
        resume(id);
    }
}

void accept_unsigned(const std::string& id)
{
    if (download::Job* j = find(id)) {
        klog::info("download", "job {}: accepted without a Nintendo signature", id);
        j->accept_unsigned = true;
        resume(id);
    }
}

void cancel(const std::string& id)
{
    klog::info("download", "cancel asked: job {} ({})", id, id == s_running ? "running" : "not running");
    if (id == s_running && s_control) {
        s_control->cancel = true;
        s_control->stop = true;
        return;
    }
    const auto it = std::find_if(s_jobs.begin(), s_jobs.end(), [&](const download::Job& j) { return j.id == id; });
    if (it == s_jobs.end()) {
        klog::debug("download", "cancel: job {} not found", id);
        return;
    }
    if (it->state != download::State::Done) undo_stopped(*it);
    drop_ahead(id);
    s_jobs.erase(it);
    save();
    changed();
}

void pause_all()
{
    klog::info("download", "pause all: {} job(s)", s_jobs.size());
    for (download::Job& j : s_jobs)
        if (j.state == download::State::Waiting || j.retry_at > 0) {
            j.state = download::State::Paused;
            j.retry_at = 0;
        }
    if (!s_running.empty()) pause(s_running);
    for (auto& kv : s_ahead)
        if (kv.second.running) *kv.second.stop = true;
    save();
    changed();
}

void resume_all()
{
    klog::info("download", "resume all: {} job(s)", s_jobs.size());
    for (download::Job& j : s_jobs)
        if (j.state == download::State::Paused) j.state = download::State::Waiting;
    save();
    changed();
    start_next();
}

void clear_finished()
{
    klog::info("download", "clear finished: {} job(s) before", s_jobs.size());
    std::erase_if(s_jobs, [](const download::Job& j) { return j.state == download::State::Done; });
    save();
    changed();
}

double retry_in(const download::Job& job)
{
    return job.retry_at > 0 ? std::max(0.0, job.retry_at - now_seconds()) : -1;
}

std::optional<library::Server> server_of(const download::Job& job)
{
    if (job.server_id.empty()) return std::nullopt;
    const std::vector<library::Server> servers = library::load_servers();
    const library::Server*             s = library::find_server(servers, job.server_id);
    return s ? std::optional<library::Server>(*s) : std::nullopt;
}

namespace
{
// The job's address on its server's other address (LAN ↔ WAN); "" for none.
std::string other_url(const download::Job& job, const library::Server& s)
{
    if (s.lan_url.empty() || s.wan_url.empty()) return "";
    if (library::same_origin(job.url, s.lan_url)) return download::rebase(job.url, s.lan_url, s.wan_url);
    if (library::same_origin(job.url, s.wan_url)) return download::rebase(job.url, s.wan_url, s.lan_url);
    return "";
}
}   // namespace

std::vector<download::Remedy> remedies(const download::Job& job)
{
    download::Situation at;
    at.on_sd = !job.internal;
    if (const auto s = server_of(job)) {
        at.server_known = true;
        at.other_address = !other_url(job, *s).empty();
    }
    return download::remedies(download::cause_of(job.error, job.unsigned_content), at);
}

void use_other_address(const std::string& id)
{
    download::Job* j = find(id);
    if (!j) return;
    const auto        s = server_of(*j);
    const std::string url = s ? other_url(*j, *s) : "";
    if (url.empty()) {
        klog::debug("download", "job {}: no other address on its server", id);
        return;
    }
    klog::info("download", "job {}: switched to its server's other address", id);
    aurore::Logger::info("downloads: {} from the server's other address", j->name);
    j->url = url;
    resume(id);
}

void find_again(const std::string& id)
{
    const download::Job* j = find(id);
    const auto           s = j ? server_of(*j) : std::nullopt;
    if (!s) {
        klog::debug("download", "find again: job {} or its server not found", id);
        return;
    }
    klog::info("download", "find again: job {} looked up in its server's catalogue", id);
    if (library_flow::loading()) {
        klog::debug("download", "find again: a server read is under way");
        ui::notify("playshelf/downloads/find_busy"_i18n, ui::Toast::Refused);
        return;
    }
    library_flow::forget(s->id);
    library_flow::load(*s, [id](const std::shared_ptr<const library_flow::Loaded>& l, const std::string& why) {
        download::Job* job = find(id);
        if (!job) return;
        if (!l) {
            klog::warn("download", "find again: job {}: catalogue not read ({})", id, why.empty() ? "no reason" : why);
            if (!why.empty()) ui::notify(aurore::getStr("playshelf/downloads/find_failed", why), ui::Toast::Refused);
            return;
        }
        const long at = download::find_again(*job, l->fetch.catalog.items);
        if (at < 0) {
            klog::warn("download", "find again: job {} not in the catalogue ({} item(s))", id,
                       l->fetch.catalog.items.size());
            ui::notify(aurore::getStr("playshelf/downloads/find_none", job->name), ui::Toast::Refused);
            return;
        }
        const library::Item& it = l->fetch.catalog.items[(size_t)at];
        aurore::Logger::info("downloads: {} found again in the catalogue", job->name);
        const bool moved = it.url != job->url;
        klog::info("download", "find again: job {} found, moved {}, size {} -> {}", id, moved, job->size, it.size);
        // Another file, maybe: what an earlier run kept is of no use.
        if (moved) {
            undo_stopped(*job);
            job->journal.reset();
            job->done = 0;
        }
        job->url = it.url;
        if (it.size) job->size = it.size;
        ui::notify(aurore::getStr(moved ? "playshelf/downloads/found_toast" : "playshelf/downloads/found_same", job->name),
                   moved ? ui::Toast::Done : ui::Toast::Info);
        resume(id);
    });
}

std::optional<std::pair<uint64_t, uint64_t>> ahead_of(const std::string& id)
{
    const auto it = s_ahead.find(id);
    if (it == s_ahead.end() || !it->second.total || !it->second.have) return std::nullopt;
    return std::make_pair(std::min(it->second.have, it->second.total), it->second.total);
}

void prefetch_changed()
{
    // Off: the fetches under way stopped, what they have kept for their
    // jobs; on: started.
    klog::info("download", "prefetch setting changed: {}", config::get().prefetch);
    if (config::get().prefetch <= 0) {
        for (auto& kv : s_ahead)
            if (kv.second.running) *kv.second.stop = true;
        return;
    }
    for (auto& kv : s_ahead) kv.second.failed = false;
    fetch_ahead();
}

void keep_awake_changed()
{
    klog::info("download", "keep awake setting changed: {}", config::get().keep_awake);
    awake(!s_running.empty());
}

int listen(std::function<void()> on_change)
{
    return s_listeners.listen(std::move(on_change));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

std::string summary()
{
    const size_t left = download::pending(s_jobs);
    if (!left) {
        const auto failed = std::count_if(s_jobs.begin(), s_jobs.end(), [](const download::Job& j) { return j.state == download::State::Failed; });
        return failed ? aurore::getStr("playshelf/downloads/summary_failed", failed) : "";
    }
    if (!s_running.empty()) {
        const Live l = live();
        const int  percent = l.total ? (int)std::min<uint64_t>(100, l.done * 100 / l.total) : 0;
        return aurore::getStr("playshelf/downloads/summary_running", left, percent);
    }
    const bool waiting = std::any_of(s_jobs.begin(), s_jobs.end(), [](const download::Job& j) { return j.state == download::State::Waiting; });
    return aurore::getStr(waiting ? "playshelf/downloads/summary_waiting" : "playshelf/downloads/summary_paused", left);
}

void show_pill()
{
    const bool stuck = std::any_of(s_jobs.begin(), s_jobs.end(), [](const download::Job& j) {
        return j.state == download::State::Failed || j.state == download::State::Paused;
    });
    // A job standing still is amber too.
    const bool quiet = !s_running.empty() && now_seconds() - s_last_byte >= download::QUIET_SHOWN;
    klog::verbose("download", "pill: {} job(s), stuck {}, quiet {}", s_jobs.size(), stuck, quiet);
    cadran::set_pill(summary(), "download", (stuck && s_running.empty()) || quiet ? cadran::Tone::WARN : cadran::Tone::OK);
}

}   // namespace download_flow
