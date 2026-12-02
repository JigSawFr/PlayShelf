// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/wishlist.hpp"

#include <algorithm>
#include <memory>

#include <aurore.hpp>

#include "library/catalog.hpp"
#include "library/seen.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"

namespace wishlist
{

namespace
{
std::vector<uint64_t>                s_games;   // the latest first
bool                                 s_newer = false;   // the file is a newer build's: never written over
Listeners                            s_listeners;

std::string file()
{
    return paths::data_dir() + "/wishlist.txt";
}

void save()
{
    if (s_newer) {
        klog::warn("wishlist", "save skipped: the file is from a newer build");
        return;
    }
    klog::debug("wishlist", "save: {} games queued", s_games.size());
    ui::save_later("wishlist", file(), library::ids_text(s_games));
}
}   // namespace

void start()
{
    std::string text;
    if (!paths::read_file(file(), text)) {
        klog::debug("wishlist", "start: no file ({})", file());
        return;
    }
    s_newer = library::ids_newer(text);
    if (s_newer) aurore::Logger::warning("wishlist: {} is from a newer PlayShelf, left as it is", file());
    s_games = library::ids_of(text, MAX_GAMES);
    klog::info("wishlist", "loaded {} games from {} bytes (newer build: {})", s_games.size(), text.size(), s_newer);
    if (klog::enabled(session_log::VERBOSE)) {
        for (const uint64_t id : s_games) klog::verbose("wishlist", "  {:016X}", id);
    }
}

bool has(uint64_t title_id)
{
    const uint64_t base = library::base_of(title_id);
    return std::ranges::contains(s_games, base);   // hot (per tile): no log
}

void toggle(uint64_t title_id, const std::string& name)
{
    using namespace aurore::literals;
    const uint64_t base = library::base_of(title_id);
    if (!base) {
        klog::debug("wishlist", "toggle {:016X}: no base id, ignored", title_id);
        return;
    }
    const auto it = std::find(s_games.begin(), s_games.end(), base);
    if (it != s_games.end()) {
        s_games.erase(it);
        klog::info("wishlist", "removed {:016X} ({} left)", base, s_games.size());
        ui::notify(aurore::getStr("playshelf/wishlist/removed", name));
    } else {
        if (s_games.size() >= MAX_GAMES) {
            klog::warn("wishlist", "add {:016X} refused: list full ({} games)", base, MAX_GAMES);
            ui::notify("playshelf/wishlist/full"_i18n, ui::Toast::Refused);
            return;
        }
        s_games.insert(s_games.begin(), base);
        klog::info("wishlist", "added {:016X} ({} games)", base, s_games.size());
        ui::notify(aurore::getStr("playshelf/wishlist/added", name), ui::Toast::Done);
    }
    save();
    s_listeners.notify();
}

std::vector<uint64_t> games()
{
    return s_games;
}

int listen(std::function<void()> changed)
{
    return s_listeners.listen(std::move(changed));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

}   // namespace wishlist
