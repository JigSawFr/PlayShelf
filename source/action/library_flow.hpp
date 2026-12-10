// library_flow — what the Catalogue tab does with its servers, on the
// network in the background: a server's catalogue fetched (library/client)
// and gathered by game (library/titles), kept for this run so the tab shows
// it again at once; a LAN server's own certificate shown to be trusted
// (its key's fingerprint, to compare with the server's: pin on first use)
// and the fetch made again once it is; the servers of this network found
// (library/http_transport's discovery) to add one; and a game's items
// added to the downloads (action/download_flow), which send the
// credentials and the pin only to the server they are for.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "lantern_app/session.hpp"
#include "library/servers.hpp"
#include "library/titles.hpp"
#include "ui/ui.hpp"

namespace library_flow
{

struct Loaded
{
    library::Server              server;   // as it was fetched with
    lantern_app::Fetched         fetch;
    std::vector<library::Title>  titles;
};

// The catalogue last fetched for `server_id` in this run; nullptr when none.
std::shared_ptr<const Loaded> loaded(const std::string& server_id);
// Forgets it (the server changed or went).
void forget(const std::string& server_id);

// Fetches `server`'s catalogue; `done` on the UI thread with it, or nullptr
// and why not. A LAN certificate not trusted yet asks first: trusted, the
// pin is saved with the server and the fetch made again; refused, `done`
// gets nullptr and "" (nothing to show). Only one fetch at a time: another
// one asked meanwhile waits for it, its `done` given that fetch's result
// (a tab made again while its catalogue is read: the one shown is told).
void load(const library::Server& server, const std::function<void(std::shared_ptr<const Loaded>, std::string)>& done);
bool loading();

// The servers that answer on this network, in a list to add one from
// (activity/server_activity, its address filled); `saved` as the editor's.
void discover(const std::function<void(const std::string& id)>& saved);
// The editor, for a new server or `server`.
void add(const std::function<void(const std::string& id)>& saved);
void edit(const library::Server& server, const std::function<void(const std::string& id)>& saved);

// What the console has installed (install::installed_versions), read with
// each catalogue and again after an install; empty until then.
using Installed = std::map<uint64_t, uint32_t>;
std::shared_ptr<const Installed> installed();

// What PlayShelf placed under /Games/ for a launcher (a `nup`, placed.json): title id -> version.
Installed placed();
// Deletes a placed game's files and forgets it (a launcher's saves are never touched); "" or why not.
std::string remove_placed(uint64_t title_id);

// What the console has installed, read again (an install ended); `after`
// then, on the UI thread.
void reread_installed(const std::function<void()>& after);

// These items of `l`'s catalogue (indexes in fetch.catalog.items) added to
// the downloads (action/download_flow); how many were (one already
// waiting or running is not added twice). Each from the best server read
// in this run that has the same package: one on this network first, then
// the one its downloads ran fastest from (note_speed), else `l`'s.
// `repair`: the packages are installed though the console lists them (their damaged files were deleted).
size_t install(const Loaded& l, const std::vector<size_t>& items, bool repair = false);
// What a download from `server_id` runs at (bytes a second), kept for
// install() to choose its server: an average of what it was told.
void note_speed(const std::string& server_id, double bytes_per_second);

// What a game of a catalogue (`index` in data->titles) offers, for its
// page (activity/game_activity), by the page's tabs: everything the console
// does not have of it at once (the base game, its newest update when newer
// than the one installed, its add-ons) and the base game; its updates,
// newest first, and its newest at once when the console has an older one;
// its add-ons, and the missing ones at once. Each line: its size, or that
// the console has it; A on one adds it to the downloads. `more`: lines of
// the caller's (the Library's: delete the game). `facts`: its title id,
// its size, the version installed.
struct GameLines
{
    std::vector<ui::Choice> main;      // everything missing, then the base game
    std::vector<ui::Choice> updates;   // the newest at once (when to get), then each
    std::vector<ui::Choice> dlcs;      // the missing ones at once (two or more), then each
    std::vector<ui::Choice> more;
    std::string             facts;
    size_t                  update_count = 0, dlc_count = 0, dlcs_installed = 0;
    uint64_t                base_size = 0, updates_size = 0, dlcs_size = 0;
    uint32_t                installed_version = 0, latest_version = 0;   // 0: none
    bool                    installed = false;   // the base game is on the console
    uint32_t                first_seen = 0;      // the day (YYYYMMDD) its server first listed it; 0: unknown
};
GameLines game_lines(const std::shared_ptr<const Loaded>& data, size_t index, const std::vector<ui::Choice>& more = {});

// "734 MB", "4,2 GB" (the language's decimal mark): a package's size.
std::string size_text(uint64_t bytes);

// "214,200" or "214 200": a count (of reviews, of ratings) grouped by thousands, the other way round of the language's
// decimal mark.
std::string count_text(uint64_t n);

// Where a game is to be had: each server whose catalogue was read in this
// run and has it, in servers.json's order, with what it has of it ("Base
// game · 2 updates, the newest v65536 · 1 add-on").
struct Source
{
    std::string server_id;
    std::string server;   // its name
    std::string what;
    bool        base = false;
    size_t      updates = 0, dlcs = 0;
    uint32_t    newest = 0;   // its newest update's version, 0: none
};
std::vector<Source> sources(uint64_t title_id);

}   // namespace library_flow
