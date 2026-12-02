// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/game_page.hpp"

#include <algorithm>

#include "action/library_icons.hpp"
#include "action/insights.hpp"
#include "action/nlib_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/services_flow.hpp"
#include "activity/game_activity.hpp"
#include "library/servers.hpp"
#include "util/klog.hpp"

namespace game_page
{

void open(const std::shared_ptr<const library_flow::Loaded>& data, size_t index)
{
    if (!data || index >= data->titles.size()) {
        klog::warn("library", "game page: no such title (index {}, {} loaded)", index, data ? data->titles.size() : 0);
        return;
    }
    const library::Title& t = data->titles[index];
    klog::info("library", "game page opened: {:016X}", t.id);
    klog::debug("library", "game page: index {} of {}", index, data->titles.size());
    GameActivity::Page    page;
    page.name = t.name;
    page.title_id = t.id;
    // An AeroFoil server's own for this game: its cheats, its save backups.
    page.lines = library_flow::game_lines(data, index, services_flow::game_choices(data, t.id));
    page.lines.first_seen = insights::first_seen(insights::Pick{ data, index });
    auto icon_of = [data](size_t i) -> GameActivity::IconAsk {
        const uint64_t game_id = data->titles[i].id;
        return [game_id](library_icons::Done shown) { library_icons::local(game_id, std::move(shown)); };
    };
    page.icon = icon_of(index);
    auto others = [data, index, icon_of](const std::function<bool(const library::Facts&)>& like) {
        std::vector<GameActivity::Other> out;
        for (size_t i = 0; i < data->titles.size(); i++) {
            if (i == index || !data->titles[i].id || !like(nlib_flow::facts(data->titles[i].id))) continue;
            out.push_back({ data->titles[i].name, icon_of(i), [data, i]() { open(data, i); } });
        }
        klog::debug("library", "game page: {} other title(s) by the same filter", out.size());
        return out;
    };
    page.by_publisher = [others](const std::string& publisher) {
        return others([&](const library::Facts& f) { return f.publisher == publisher; });
    };
    page.by_genre = [others](const std::string& genre) {
        return others([&](const library::Facts& f) {
            return std::ranges::contains(f.categories, genre);
        });
    };
    // A game of Atlas' on any server read, as one of the page's rows.
    auto other_of = [](uint64_t other, std::vector<GameActivity::Other>& out) {
        const insights::Pick p = insights::found_of(other);
        if (!p.data) {
            klog::verbose("library", "game page: {:016X} not on any server read", other);
            return;
        }
        const auto        found = p.data;
        const size_t      i = p.index;
        out.push_back({ p.title().name,
                        [other](library_icons::Done shown) { library_icons::local(other, std::move(shown)); },
                        [found, i]() { open(found, i); } });
    };
    // Its other editions (Atlas), the game first when this is one.
    page.editions = [id = t.id, other_of]() {
        std::vector<GameActivity::Other> out;
        const auto     editions = popular_flow::editions();
        const uint64_t game = editions->game_of(id);
        if (game != id) other_of(game, out);
        for (uint64_t e : editions->editions_of(game))
            if (e != id) other_of(e, out);
        klog::debug("library", "game page: {:016X} has {} other edition(s)", id, out.size());
        return out;
    };
    // The other games of its series (Atlas' Wikidata id) this server has.
    page.series = [data, index, icon_of]() {
        std::vector<GameActivity::Other> out;
        const library::GameSignals* mine = popular_flow::signals()->find(data->titles[index].id);
        if (!mine) {
            klog::verbose("library", "game page: no series signals for {:016X}", data->titles[index].id);
            return out;
        }
        for (size_t i = 0; i < data->titles.size(); i++) {
            const library::GameSignals* g = i == index || !data->titles[i].id ? nullptr : popular_flow::signals()->find(data->titles[i].id);
            if (g && library::same_series(*mine, *g)) out.push_back({ data->titles[i].name, icon_of(i), [data, i]() { open(data, i); } });
        }
        klog::debug("library", "game page: {} title(s) in the same series", out.size());
        return out;
    };
    // The games most like it (Atlas), on any server read, the most
    // alike first; its own editions are in the row above.
    page.similar = [id = t.id, other_of]() {
        std::vector<GameActivity::Other> out;
        const library::SimilarBook::Row* row = popular_flow::similar()->find(id);
        if (!row) {
            klog::verbose("library", "game page: no similar row for {:016X}", id);
            return out;
        }
        const auto editions = popular_flow::editions();
        for (const auto& [other, score] : *row)
            if (editions->game_of(other) != editions->game_of(id)) other_of(other, out);
        klog::debug("library", "game page: {} similar title(s) for {:016X}", out.size(), id);
        return out;
    };
    GameActivity::show(std::move(page));
}

}   // namespace game_page
