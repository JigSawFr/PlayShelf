// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/library_flow.hpp"
#include "kit_text.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <format>
#include <aurore.hpp>
#include <map>

#include "action/download_flow.hpp"
#include "action/download_job.hpp"
#include "action/nlib_flow.hpp"
#include "action/pairing_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/rebuilt.hpp"
#include "action/titledb_flow.hpp"
#include "activity/server_activity.hpp"
#include "install/console_core.hpp"
#include "lantern_app/discovery.hpp"
#include "lantern_app/platform.hpp"
#include "lantern_app/system.hpp"
#include "library/digits.hpp"
#include "library/installed.hpp"
#include "library/servers.hpp"
#include "util/config.hpp"
#include "util/paths.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace library_flow
{
namespace
{
// The UI thread's only.
std::map<std::string, std::shared_ptr<const Loaded>> s_loaded;
std::map<std::string, double>                        s_speed;   // bytes a second, by server: what its downloads ran at
bool                                                 s_loading = false;
std::vector<std::function<void(std::shared_ptr<const Loaded>, std::string)>> s_waiting;   // the fetch's `done`s
std::shared_ptr<const Installed>                     s_installed = std::make_shared<Installed>();

// On a worker thread: what is installed, read now.
std::shared_ptr<const Installed> read_installed()
{
    const auto t_start = std::chrono::steady_clock::now();
    auto       got = install::installed_versions();
    if (!got) {
        klog::warn("library", "installed versions not read: {}", got.error());
        aurore::Logger::warning("library: what is installed could not be read: {}", got.error());
        return std::make_shared<Installed>();
    }
    klog::debug("library", "installed versions read: {} title(s) in {} ms", got->size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
    return std::make_shared<Installed>(std::move(*got));
}

using Done = std::function<void(std::shared_ptr<const Loaded>, std::string)>;

void fetched(const library::Server& server, const std::shared_ptr<Loaded>& l, std::shared_ptr<const Installed> now, const Done& done)
{
    s_loading = false;
    s_installed = std::move(now);
    rebuilt::prune(*s_installed);
    const lantern_app::Fetched& f = l->fetch;
    klog::debug("library", "fetched: status {}, {} item(s), {} title(s), on LAN {}", (int)f.status,
                f.catalog.items.size(),
                l->titles.size(), f.on_lan);
    if (f.status == lantern_app::Status::Ok) {
        klog::info("library", "server read: {} item(s), {} game(s), {}", f.catalog.items.size(), l->titles.size(),
                   f.on_lan ? "on this network" : "remote");
        // The server's own sheets, for the games Nlib API has no facts for.
        for (const lantern_app::ServerTitle& t : f.titles) nlib_flow::offer(t.base, t.facts);
        nlib_flow::offered();
        s_loaded[server.id] = l;
        done(l, "");
        return;
    }
    if (f.status == lantern_app::Status::NotPaired) {
        // The server was added, or its credentials were forgotten: pair
        // again, then read it.
        klog::info("library", "server not paired: asking to pair");
        library::Server copy = server;
        if (!f.uid.empty() && copy.uid.empty()) copy.uid = f.uid;
        ui::confirm(
            aurore::getStr("playshelf/pairing/needed_body", server.name), "playshelf/pairing/needed"_i18n,
            [copy, done]() {
                pairing_flow::start(copy, [copy, done](bool paired) {
                    klog::info("library", "pairing {}", paired ? "done, reading the server again" : "not done");
                    if (!paired) {
                        done(nullptr, "");
                        return;
                    }
                    for (const library::Server& s : library::load_servers())
                        if (s.id == copy.id) {
                            load(s, done);
                            return;
                        }
                    done(nullptr, "");
                });
            },
            [done]() {
                klog::info("library", "pairing declined");
                done(nullptr, "");
            });
        return;
    }
    klog::warn("library", "server not read: {}", f.why);
    aurore::Logger::warning("library: {} could not be read: {}", server.name, f.why);
    done(nullptr, f.why);
}

void open_editor(const library::Server& server, bool is_new, const std::function<void(const std::string&)>& saved)
{
    klog::info("library", "server editor opened ({})", is_new ? "new server" : "existing server");
    aurore::Application::pushActivity(new ServerActivity(server, is_new, [saved](const std::string& id) {
        klog::info("library", "server saved");
        forget(id);
        if (saved) saved(id);
    }));
}
}   // namespace

std::vector<Source> sources(uint64_t title_id)
{
    std::vector<Source> out;
    if (!title_id) {
        klog::verbose("library", "sources: no title id");
        return out;
    }
    for (const library::Server& s : library::load_servers()) {
        const auto l = loaded(s.id);
        if (!l) {
            klog::verbose("library", "sources {:016X}: a server is not read yet", title_id);
            continue;
        }
        const long at = library::title_of(l->titles, title_id);
        if (at < 0) continue;
        const library::Title& t = l->titles[(size_t)at];
        Source src;
        src.server_id = s.id;
        src.server = s.name;
        src.base = t.base >= 0;
        src.updates = t.updates.size();
        src.dlcs = t.dlcs.size();
        if (!t.updates.empty()) src.newest = l->fetch.catalog.items[t.updates.front()].version;
        std::vector<std::string> parts;
        if (src.base) parts.push_back("playshelf/game/source_base"_i18n);
        if (src.updates == 1) parts.push_back(aurore::getStr("playshelf/game/source_update_one", src.newest));
        else if (src.updates) parts.push_back(aurore::getStr("playshelf/game/source_update", src.updates, src.newest));
        if (src.dlcs == 1) parts.push_back("playshelf/game/source_dlc_one"_i18n);
        else if (src.dlcs) parts.push_back(aurore::getStr("playshelf/game/source_dlc", src.dlcs));
        for (size_t i = 0; i < parts.size(); i++) src.what += (i ? " · " : "") + parts[i];
        klog::verbose("library", "sources {:016X}: base {}, {} update(s), {} add-on(s)", title_id, src.base,
                      src.updates, src.dlcs);
        out.push_back(std::move(src));
    }
    klog::debug("library", "sources {:016X}: {} server(s) have it", title_id, out.size());
    return out;
}

std::string size_text(uint64_t bytes)
{
    const double mb = (double)bytes / (1024.0 * 1024.0);
    // A decimal while the figure is small: "0,1 MB", "4,2 GB", "734 MB".
    std::string text = mb >= 1024.0 ? std::format("{:.1f}", mb / 1024.0) : mb < 10.0 ? std::format("{:.1f}", mb) : std::format("{:.0f}", mb);
    const size_t dot = text.find('.');
    if (dot != std::string::npos) text.replace(dot, 1, kit_text::str("games/decimal_mark"));
    return aurore::getStr(mb >= 1024.0 ? "playshelf/library/size_gb" : "playshelf/library/size_mb", text);
}

std::string count_text(uint64_t n)
{
    // The group separator is the one the decimal mark is not: a comma beside a point, a no-break space beside a comma.
    return library::group_digits(n, kit_text::str("games/decimal_mark") == "," ? "\xC2\xA0" : ",");
}

std::shared_ptr<const Installed> installed()
{
    return s_installed;
}

std::shared_ptr<const Loaded> loaded(const std::string& server_id)
{
    const auto it = s_loaded.find(server_id);
    return it == s_loaded.end() ? nullptr : it->second;
}

void forget(const std::string& server_id)
{
    klog::debug("library", "server forgotten ({} read before)", s_loaded.size());
    s_loaded.erase(server_id);
}

bool loading()
{
    return s_loading;
}

void load(const library::Server& server, const Done& done)
{
    s_waiting.push_back(done);
    if (s_loading) {
        klog::debug("library", "load: a read is under way, {} waiting", s_waiting.size());
        return;
    }
    s_loading = true;
    klog::info("library", "reading a server");
    // Each one asked meanwhile told too.
    const Done all = [](const std::shared_ptr<const Loaded>& l, const std::string& why) {
        auto waiting = std::move(s_waiting);
        s_waiting.clear();
        for (const Done& d : waiting) d(l, why);
    };
    const auto        atlas = popular_flow::signals();
    ui::in_background("library", [server, all, atlas]() {
        const auto            t_start = std::chrono::steady_clock::now();
        lantern_app::Platform platform;
        auto                  l = std::make_shared<Loaded>();
        l->server = server;
        l->fetch = lantern_app::fetch(server, platform.env(), platform.store());
        if (l->fetch.status == lantern_app::Status::Ok) {
            l->titles = library::group_titles(l->fetch.catalog);
            klog::debug("library", "{} item(s) grouped in {} title(s)", l->fetch.catalog.items.size(),
                        l->titles.size());
            size_t renamed = 0;
            // A game's name: the title database's when it has one, else
            // titledb's as Atlas tells it (games.json), else the server's.
            for (library::Title& t : l->titles) {
                if (!t.id) continue;
                if (const auto local = titledb_flow::title(t.id); local && !local->name.empty()) {
                    t.name = local->name;
                    renamed++;
                } else if (const library::GameSignals* g = atlas->find(t.id); g && !g->name.empty()) {
                    t.name = g->name;
                    renamed++;
                }
            }
            klog::debug("library", "{} of {} title(s) named by the title database or Atlas", renamed, l->titles.size());
        } else {
            klog::debug("library", "fetch status {}: {}", (int)l->fetch.status, l->fetch.why);
        }
        klog::debug("library", "server read in {} ms",
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
        const auto now = read_installed();
        aurore::sync([server, l, now, all]() { fetched(server, l, now, all); });
    });
}

void add(const std::function<void(const std::string&)>& saved)
{
    if (ui::refuse_read_only()) {
        klog::info("library", "add server refused: read-only mode");
        return;
    }
    library::Server s;
    s.id = library::new_server_id();
    open_editor(s, true, saved);
}

void edit(const library::Server& server, const std::function<void(const std::string&)>& saved)
{
    open_editor(server, false, saved);
}

void discover(const std::function<void(const std::string&)>& saved)
{
    if (ui::refuse_read_only()) {
        klog::info("library", "discovery refused: read-only mode");
        return;
    }
    klog::info("library", "discovery of servers on the network starts");
    auto          cancel = std::make_shared<std::atomic<bool>>(false);
    aurore::Dialog* dialog = ui::dialog("playshelf/library/discovering"_i18n);
    ui::add_cancel(dialog, [cancel]() { *cancel = true; });
    dialog->open();
    ui::in_background("discovery", [cancel, dialog, saved]() {
        std::string why;
        std::vector<lantern_app::Found> found;
        if (auto socket = lantern_app::BroadcastSocket::open()) found = lantern_app::discover(*socket, lantern_app::directed_broadcast().value_or(""));
        else why = lantern_app::describe(socket.error());
        klog::debug("library", "discovery: {} server(s) found{}", found.size(),
                    why.empty() ? "" : ", socket failed: " + why);
        aurore::sync([cancel, dialog, saved, found, why]() {
            if (*cancel) {
                klog::info("library", "discovery cancelled");
                return;   // the dialog is closed already
            }
            dialog->close();
            if (found.empty()) {
                if (!why.empty()) klog::warn("library", "discovery failed: {}", why);
                else klog::info("library", "discovery: no server found");
                if (!why.empty()) ui::error("playshelf/library/discover_failed"_i18n, why);
                else ui::info("playshelf/library/discover_none"_i18n);
                return;
            }
            klog::info("library", "discovery: {} server(s) found", found.size());
            std::vector<std::string> names, details;
            for (const lantern_app::Found& d : found) {
                names.push_back(d.name.empty() ? d.url : d.name);
                details.push_back(d.url);
            }
            ui::pick("playshelf/library/discover_pick"_i18n, names, 0, [found, saved](int i) {
                const lantern_app::Found& d = found[(size_t)i];
                klog::info("library", "discovered server {} of {} picked", i + 1, found.size());
                library::Server           s;
                s.id = library::new_server_id();
                s.name = d.name;
                s.lan_url = d.url;
                open_editor(s, true, saved);
            }, false, details);
        });
    });
}

void reread_installed(const std::function<void()>& after)
{
    klog::debug("library", "installed titles read again");
    ui::in_background("installed", [after]() {
        const auto now = read_installed();
        aurore::sync([now, after]() {
            klog::debug("library", "installed: {} -> {} title(s)", s_installed->size(), now->size());
            s_installed = now;
            rebuilt::prune(*now);
            if (after) after();
        });
    });
}

void note_speed(const std::string& server_id, double bytes_per_second)
{
    if (server_id.empty() || bytes_per_second <= 0) {
        klog::verbose("library", "speed ignored: {:.0f} B/s", bytes_per_second);
        return;
    }
    double& known = s_speed[server_id];
    const double before = known;
    known = known > 0 ? known * 0.8 + bytes_per_second * 0.2 : bytes_per_second;
    klog::debug("library", "server speed {:.1f} -> {:.1f} MB/s (last {:.1f} MB/s)", before / 1e6, known / 1e6,
                bytes_per_second / 1e6);
}

namespace
{
// How good a server is to get a package from: one on this network first,
// then the fastest its downloads ran (an unknown one as a slow one).
double rank_of(const Loaded& l)
{
    const auto it = s_speed.find(l.server.id);
    return (l.fetch.on_lan ? 1e12 : 0) + (it == s_speed.end() ? 0 : it->second);
}

// The catalogue to get `l`'s item `i` from: another server with the same
// package (title id, version, kind) when it ranks better, else `l`.
std::pair<const Loaded*, size_t> best_source(const Loaded& l, size_t i)
{
    const library::Item&             it = l.fetch.catalog.items[i];
    std::pair<const Loaded*, size_t> best{ &l, i };
    double                           best_rank = rank_of(l);
    if (!it.title_id || !it.has_version) return best;
    for (const auto& [id, other] : s_loaded) {
        if (!other || id == l.server.id) continue;
        const double rank = rank_of(*other);
        if (rank <= best_rank) {
            klog::verbose("library", "source: another server ranks {:.0f}, not above {:.0f}", rank, best_rank);
            continue;
        }
        const auto& items = other->fetch.catalog.items;
        for (size_t k = 0; k < items.size(); k++)
            if (items[k].title_id == it.title_id && items[k].has_version && items[k].version == it.version &&
                items[k].kind == it.kind) {
                best = { other.get(), k };
                best_rank = rank;
                klog::debug("library", "source: item {} found on a better server (rank {:.0f})", i, rank);
                break;
            }
    }
    return best;
}
}   // namespace

size_t install(const Loaded& from, const std::vector<size_t>& items, bool repair)
{
    klog::info("library", "install asked: {} item(s){}", items.size(), repair ? ", repair" : "");
    if (ui::refuse_read_only()) {
        klog::info("library", "install refused: read-only mode");
        return 0;
    }
    std::vector<download::Job> jobs;
    for (size_t asked : items) {
        if (asked >= from.fetch.catalog.items.size()) {
            klog::warn("library", "install: item {} out of the catalogue ({} item(s))", asked,
                       from.fetch.catalog.items.size());
            continue;
        }
        // From the best server that has it (on this network, the fastest).
        const auto [source, i] = best_source(from, asked);
        const Loaded& l = *source;
        if (&l != &from)
            aurore::Logger::info("library: {} from {} rather than {}", l.fetch.catalog.items[i].name, l.server.name, from.server.name);
        const library::Item& it = l.fetch.catalog.items[i];
        if (it.placed() && !config::get().sd_launcher) {
            klog::info("library", "install: item {} is a nup and no launcher is declared in Preferences: left out", i);
            continue;
        }
        klog::verbose("library", "install: item {} {:016X} v{} {} byte(s), {}", i, it.title_id, it.version, it.size,
                      &l != &from ? "from another server" : "from the same server");
        download::Job        j;
        // Its game's name, and which item of it ("Update v131072", an
        // add-on's own name).
        j.name = library::clean_name(it.name);
        j.label = j.name;
        for (const library::Title& t : l.titles) {
            const bool update = std::ranges::contains(t.updates, i);
            const bool dlc = std::ranges::contains(t.dlcs, i);
            if (!update && !dlc && (long)i != t.base) continue;
            j.game = t.name;
            j.game_id = t.id;
            j.label = update ? aurore::getStr("playshelf/library/update", it.version)
                    : dlc    ? library::clean_name(it.name)
                             : "playshelf/library/base"_i18n;
            j.name = update || dlc ? t.name + " · " + j.label : t.name;
        }
        j.url = it.url;
        j.server_id = l.server.id;
        j.title_id = it.title_id;
        if (it.has_version) j.version = it.version;
        j.size = it.size;
        j.sha256 = it.sha256;
        j.icon_url = it.icon_url;
        j.force = repair;
        // A `nup` is placed under /Games/ for the user's launcher, never installed (SPEC.md Annex A.1).
        j.place = it.placed();
        j.place_split = config::get().nup_split;
        jobs.push_back(std::move(j));
    }
    const size_t queued = jobs.size();
    const size_t added = download_flow::add(std::move(jobs));
    klog::info("library", "install: {} job(s) made, {} added to the queue", queued, added);
    return added;
}

Installed placed()
{
    lantern_app::PlacedBook book;
    Installed               out;
    if (!book.load(download_job::placed_book_file()) || book.newer) return out;
    for (const auto& [id, rec] : book.all()) {
        if (id.size() != 16) continue;
        const uint64_t title = std::strtoull(id.c_str(), nullptr, 16);
        if (title) out[title] = (uint32_t)std::clamp<int64_t>(rec.version_code, 0, UINT32_MAX);
    }
    klog::verbose("library", "placed: {} game(s) in Games", out.size());
    return out;
}

std::string remove_placed(uint64_t title_id)
{
    char id[17];
    std::snprintf(id, sizeof id, "%016llX", (unsigned long long)title_id);
    std::string why;
    const auto  left = lantern_app::remove_placed(download_job::placed_book_file(), paths::sd_root(), id, &why);
    klog::info("library", "placed game {} removed: {} file(s) left, {}", id, left.size(), why.empty() ? "ok" : why);
    if (why.empty() && !left.empty()) why = "some files could not be removed";
    return why;
}

GameLines game_lines(const std::shared_ptr<const Loaded>& data, size_t index, const std::vector<ui::Choice>& more)
{
    GameLines out;
    if (!data || index >= data->titles.size()) {
        klog::warn("library", "game_lines: no such title (index {})", index);
        return out;
    }
    const library::Title&             t = data->titles[index];
    const std::vector<library::Item>& items = data->fetch.catalog.items;
    using Choice = ui::Choice;
    // What the console has, and what was placed under /Games/ for a launcher: both count as "there".
    auto merged = std::make_shared<Installed>(*installed());
    for (const auto& [id, version] : placed()) {
        auto& v = (*merged)[id];
        v = std::max(v, version);
    }
    const std::shared_ptr<const Installed> have = merged;
    const bool launcher = config::get().sd_launcher;
    auto       add = [data, launcher](const std::vector<size_t>& chosen) {
        return [data, chosen, launcher]() {
            klog::info("library", "action chosen: install {} item(s)", chosen.size());
            const size_t nups = std::ranges::count_if(chosen, [&](size_t i) { return data->fetch.catalog.items[i].placed(); });
            const size_t added = install(*data, chosen);
            if (added) ui::notify(aurore::getStr("playshelf/downloads/added", added));
            else if (nups && !launcher) ui::notify("playshelf/library/nup_needs_launcher"_i18n);
            else if (!chosen.empty()) ui::notify("playshelf/downloads/already"_i18n);
        };
    };
    const library::TitleState st = library::state_of(t, data->fetch.catalog, *have);
    // Its line's end: its size, or that the console has it.
    auto line = [&](std::vector<Choice>& to, size_t i, const char* icon, const std::string& label) {
        const bool has = library::is_installed(items[i], *have);
        // A `nup`: placed in Games, or waiting for the user to say a launcher runs it.
        const std::string end = has                                   ? (items[i].placed() ? "playshelf/library/placed"_i18n : "playshelf/library/installed"_i18n)
                                : items[i].placed() && !launcher ? "playshelf/library/needs_launcher"_i18n
                                                                  : size_text(items[i].size);
        to.emplace_back(label, add({ i }), items[i].placed() ? "folder" : icon, end, "", has ? Choice::Tone::ON : Choice::Tone::PLAIN);
        return has;
    };

    // Everything at once, what the console does not have of it: the base
    // game, its newest update (when newer than the one installed), its
    // add-ons.
    std::vector<size_t> missing, dlcs_missing;
    if (t.base >= 0 && !st.base) missing.push_back((size_t)t.base);
    const long latest = library::latest_update(t);
    const bool latest_missing = latest >= 0 && !library::is_installed(items[(size_t)latest], *have) &&
                                (!st.base || st.update_available);
    if (latest_missing) missing.push_back((size_t)latest);
    for (size_t i : t.dlcs)
        if (!library::is_installed(items[i], *have)) dlcs_missing.push_back(i);
    missing.insert(missing.end(), dlcs_missing.begin(), dlcs_missing.end());
    auto size_of = [&](const std::vector<size_t>& chosen) {
        uint64_t n = 0;
        for (size_t i : chosen) n += items[i].size;
        return n;
    };
    if (missing.size() > 1 || (st.base && !missing.empty()))
        out.main.emplace_back(st.base ? "playshelf/library/install_missing"_i18n : "playshelf/library/install_all"_i18n,
                              add(missing), "download", size_text(size_of(missing)));
    if (t.base >= 0) {
        line(out.main, (size_t)t.base, "gamepad", "playshelf/library/base"_i18n);
        out.base_size = items[(size_t)t.base].size;
    }

    // Its updates: the newest at once when the console has an older one.
    if (latest_missing && st.base)
        out.updates.emplace_back("playshelf/game/install_latest"_i18n, add({ (size_t)latest }), "download",
                                 size_text(items[(size_t)latest].size));
    for (size_t i : t.updates) {
        // Its number (the version's high half) before the version itself.
        line(out.updates, i, "refresh", aurore::getStr("playshelf/game/update_line", items[i].version >> 16, items[i].version));
        out.updates_size += items[i].size;
    }
    out.update_count = t.updates.size();
    if (latest >= 0) out.latest_version = items[(size_t)latest].version;

    // Its add-ons: the missing ones at once, when there are several.
    if (dlcs_missing.size() > 1)
        out.dlcs.emplace_back("playshelf/game/install_missing_dlcs"_i18n, add(dlcs_missing), "download",
                              size_text(size_of(dlcs_missing)));
    for (size_t i : t.dlcs) {
        if (line(out.dlcs, i, "plus", library::clean_name(items[i].name))) out.dlcs_installed++;
        out.dlcs_size += items[i].size;
    }
    out.dlc_count = t.dlcs.size();

    out.more = more;
    // What was placed in Games for a launcher can be taken out again (the launcher's own saves stay).
    if (const auto done = placed(); done.contains(t.id)) {
        const uint64_t id = t.id;
        const std::string name = t.name;
        out.more.emplace_back("playshelf/library/remove_placed"_i18n, [id, name]() {
            if (ui::refuse_read_only()) return;
            ui::confirm_danger(aurore::getStr("playshelf/library/remove_placed_body", name), "playshelf/library/remove_placed_yes"_i18n,
                        [id]() {
                            const std::string why = remove_placed(id);
                            if (!why.empty()) ui::error("playshelf/library/remove_placed_failed"_i18n, why);
                            else ui::notify("playshelf/library/remove_placed_done"_i18n);
                        });
        }, "trash", "", "", Choice::Tone::DANGER);
    }
    out.installed = st.base;
    out.installed_version = st.base ? st.version : 0;
    // Where it stands: installed (and a newer update to get), then its size. Its id is in Details.
    if (st.base && !installed()->contains(t.id) && placed().contains(t.id)) {
        // Only placed in Games for a launcher: not on the console.
        out.facts = "playshelf/library/placed"_i18n + " · " + size_text(t.size);
    } else if (st.base) {
        out.facts = aurore::getStr("playshelf/library/installed_version", st.version);
        if (out.latest_version > st.version) out.facts += " · " + "playshelf/library/update_available"_i18n;
        out.facts += " · " + size_text(t.size);
    } else {
        out.facts = size_text(t.size);
    }
    // Installed from a package rebuilt for the console's own compression: Nintendo's updates do not go over it.
    if (st.rebuilt) out.facts += " · " + aurore::getStr("playshelf/game/rebuilt");
    klog::debug("library",
                "game_lines {:016X}: installed {}, {} missing, {} update(s), {} add-on(s) ({} installed), rebuilt {}", t.id,
                st.base, missing.size(), out.update_count, out.dlc_count, out.dlcs_installed, st.rebuilt);
    return out;
}

}   // namespace library_flow
