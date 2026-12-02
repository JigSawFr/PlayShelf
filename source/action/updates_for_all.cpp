// The update check made for all the Boréale homebrews (see updates_for_all.hpp).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/updates_for_all.hpp"

#include <aurore.hpp>
#include <chrono>
#include <ctime>
#include <utility>
#include <vector>

#include "action/boreale_apps_logic.hpp"
#include "action/shared_bell_logic.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace updates_for_all
{

// The update check made for all the Boréale homebrews installed (their
// registry's repositories, config/boreale/updates.conf: boreale-link's
// bl_updates), at most once a day whoever made the last one: the bells show
// another homebrew's update without the network. PlayShelf's own newest
// release, from the check just made. On the update check's thread.
void check(const update::Result& own)
{
    const std::string file = boreale_apps_logic::updates_file(paths::sd_root());
    std::string text;
    paths::read_file(file, text);
    const int64_t now = (int64_t)std::time(nullptr);
    const auto    t0 = std::chrono::steady_clock::now();
    if (!boreale_apps_logic::updates_due(text, now)) {
        klog::debug("updates", "all-apps check not due ({} bytes in {})", text.size(), file);
        return;
    }
    klog::info("updates", "checking the newest releases of the installed Boreale apps");
    std::vector<std::pair<std::string, std::string>> latest;
    if (own.verdict != update::Verdict::Unknown && own.verdict != update::Verdict::NoRelease)
        latest.emplace_back(shared_bell_logic::MODULE, own.latest.version);
    else
        klog::debug("updates", "own release unknown (verdict {})", (int)own.verdict);
    for (const boreale_apps_logic::App& app : boreale_apps_logic::installed(paths::sd_root())) {
        if (app.self || app.repo.empty()) {
            klog::verbose("updates", "app {}: skipped ({})", app.module, app.self ? "self" : "no repository");
            continue;
        }
        const std::string version = update::latest_of(app.repo);
        klog::debug("updates", "app {}: latest '{}'", app.module, version.empty() ? "unknown" : version);
        if (!version.empty()) latest.emplace_back(app.module, version);
    }
    const std::string out = boreale_apps_logic::updates_text(text, latest, now);
    std::string why;
    if (out.empty()) {
        klog::debug("updates", "all-apps check: nothing new to write ({} release(s) found)", latest.size());
        return;
    }
    if (!paths::ensure_dir(file.substr(0, file.rfind('/'))) || !paths::atomic_write(file, out, &why)) {
        aurore::Logger::warning("update: {} not written: {}", file, why);
        klog::warn("updates", "{} not written: {}", file, why);
    } else {
        aurore::Logger::info("update: newest releases of {} homebrew(s) kept for all", latest.size());
        klog::debug("updates", "all-apps check done: {} bytes written in {} ms", out.size(),
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    }
}

}   // namespace updates_for_all
