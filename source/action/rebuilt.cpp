// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/rebuilt.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include <aurore.hpp>

#include "library/seen.hpp"
#include "library/titles.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace rebuilt
{

namespace
{
constexpr size_t MAX_GAMES = 2000;

std::set<uint64_t> s_games;
std::set<uint64_t> s_noted;   // noted since this start: never pruned by an older read
bool               s_newer = false;   // the file is a newer build's: never written over

std::string file()
{
    return paths::data_dir() + "/rebuilt.txt";
}

void keep()
{
    library::set_rebuilt(s_games);
    if (s_newer) {
        klog::warn("library", "rebuilt.txt not saved: the file is from a newer build");
        return;
    }
    klog::debug("library", "rebuilt: save {} games queued", s_games.size());
    ui::save_later("rebuilt", file(), library::ids_text(std::vector<uint64_t>(s_games.begin(), s_games.end())));
}
}   // namespace

void start()
{
    std::string text;
    if (!paths::read_file(file(), text)) {
        klog::debug("library", "rebuilt: no file ({})", file());
        return;
    }
    s_newer = library::ids_newer(text);
    if (s_newer) aurore::Logger::warning("rebuilt: {} is from a newer PlayShelf, left as it is", file());
    const std::vector<uint64_t> ids = library::ids_of(text, MAX_GAMES);
    s_games.insert(ids.begin(), ids.end());
    library::set_rebuilt(s_games);
    klog::debug("library", "rebuilt: {} games loaded from {} bytes (newer build: {})", s_games.size(), text.size(), s_newer);
}

void note(const std::map<uint64_t, bool>& programs)
{
    bool changed = false;
    for (const auto& [base, is_rebuilt] : programs) {
        s_noted.insert(base);
        klog::verbose("library", "rebuilt note {:016X}: {}", base, is_rebuilt ? "rebuilt" : "original");
        if (is_rebuilt) changed |= s_games.size() < MAX_GAMES && s_games.insert(base).second;
        else changed |= s_games.erase(base) > 0;
    }
    klog::debug("library", "rebuilt note: {} programs, {}, {} games rebuilt", programs.size(),
                changed ? "changed" : "no change", s_games.size());
    if (changed) keep();
}

void prune(const std::map<uint64_t, uint32_t>& installed)
{
    const size_t before = s_games.size();
    const bool   pruned = library::prune_rebuilt(s_games, installed, s_noted);
    klog::debug("library", "rebuilt prune: {} installed, {} -> {} games rebuilt", installed.size(), before, s_games.size());
    if (pruned) keep();
}

}   // namespace rebuilt
