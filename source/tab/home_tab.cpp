// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/home_tab.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <format>
#include <map>
#include <utility>

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_list.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>

#include "action/dev_build_flow.hpp"
#include "action/download_flow.hpp"
#include "action/game_page.hpp"
#include "action/homebrew_flow.hpp"
#include "action/library_icons.hpp"
#include "action/nlib_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/not_interested.hpp"
#include "action/wishlist.hpp"
#include "activity/search_activity.hpp"
#include "activity/storage_activity.hpp"
#include "activity/tabs.hpp"
#include "library/rows.hpp"
#include "library/seen.hpp"
#include "library/servers.hpp"
#include "tab/library_tab.hpp"
#include "titledb/nlib.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/banner_card.hpp"
#include "view/game_tile.hpp"
#include "view/tool_chip.hpp"

using namespace aurore::literals;
namespace kit = cadran::kit;

namespace
{
constexpr size_t BANNERS = 8;    // games in a row of banners
constexpr float  CARD_W = 440, CARD_H = 220;

bool inside(aurore::View* view, aurore::View* parent)
{
    for (aurore::View* v = view; v; v = v->getParent())
        if (v == parent) return true;
    return false;
}

// Today as YYYYMMDD, `days` from it.
uint32_t day(long days = 0)
{
    const std::time_t t = (std::time_t)dev_build_flow::now() + days * 86400;
    std::tm           local{};
    localtime_r(&t, &local);
    return (uint32_t)((local.tm_year + 1900) * 10000 + (local.tm_mon + 1) * 100 + local.tm_mday);
}

// The greeting of the hour.
std::string greeting()
{
    const std::time_t now = (std::time_t)dev_build_flow::now();
    std::tm           local{};
    localtime_r(&now, &local);
    if (local.tm_hour >= 5 && local.tm_hour < 12) return "playshelf/home/hello_morning"_i18n;
    if (local.tm_hour >= 12 && local.tm_hour < 18) return "playshelf/home/hello_afternoon"_i18n;
    return "playshelf/home/hello_evening"_i18n;
}

uint32_t date_of(const library::Title& t)
{
    return nlib_flow::facts(t.id).release_date;
}

// "12 November 2026": a day, in the language's words.
std::string day_text(uint32_t date)
{
    const unsigned d = date % 100, m = date / 100 % 100, y = date / 10000;
    if (m < 1 || m > 12) return std::to_string(y);
    return aurore::getStr("playshelf/game/date", d, aurore::getStr(std::format("cadran/months/{}", m)), y, m);
}

// A game's first genre, in the language's words ("" when none known).
std::string genre_of(uint64_t id)
{
    for (const std::string& g : nlib_flow::facts(id).categories)
        if (g != "Other") return nlib_flow::genre_name(g);
    return "";
}

// X on a suggestion's cover or banner: not for me (no longer suggested, nor
// much like it, and out of the rows that pick for the player).
void put_away(aurore::View* view, const insights::Pick& p)
{
    const uint64_t    game_id = p.title().id;
    const std::string name = p.title().name;
    view->registerAction("playshelf/not_interested/action"_i18n, aurore::BUTTON_X, [game_id, name](aurore::View*) {
        klog::info("home", "X: {:016X} put away (not interested)", game_id);
        not_interested::add(game_id, name);
        return true;
    });
}

constexpr int      COVER_SIZE = 256;    // IGDB's cover asked for a tile without an icon, a square this size
constexpr uint32_t PLAYED_HOURS = 10;   // from which a suggestion says the hours played of the game it is like

// Why a game is suggested, under its cover.
std::pair<std::string, const char*> reason_text(const library::Reason& r)
{
    using Kind = library::Reason::Kind;
    switch (r.kind) {
        // Much played: its hours first, so a cut line keeps them.
        case Kind::Like:
            if (r.hours >= PLAYED_HOURS)
                return { aurore::getStr("playshelf/home/because_played", insights::name_of(r.because), r.hours), "cadran/teal" };
            if (!r.traits.empty())
                return { aurore::getStr("playshelf/home/because_like_traits", insights::name_of(r.because), r.traits), "cadran/teal" };
            return { aurore::getStr("playshelf/home/because_like", insights::name_of(r.because)), "cadran/teal" };
        case Kind::Series: return { aurore::getStr("playshelf/home/because_series", r.label), "cadran/teal" };
        case Kind::Developer: return { aurore::getStr("playshelf/home/because_developer", r.label), "cadran/teal" };
        case Kind::Genre: return { nlib_flow::genre_name(r.label), "cadran/text3" };
        default: return { "playshelf/home/because_popular"_i18n, "cadran/text3" };
    }
}

// What the rows show, to build them again only when it changed (the focus
// may be on one of them).
std::string key_of(const insights::Snapshot& s)
{
    std::string key = std::format("{} {} {} {} {} {} {} {} {} {}|", s.console_games, s.server_games, s.updates, s.dlcs,
                                  s.downloads, s.space.free / 100000000, s.loading, library::load_servers().size(),
                                  popular_flow::size(), config::get().nlib_api) +
                      std::to_string(homebrew_flow::updates_count()) + "|";
    for (const auto* list : { &s.to_get, &s.added, &s.popular, &s.trending, &s.local, &s.month, &s.newest }) {
        for (const insights::Pick& p : *list) key += std::format("{:x},", p.title().id);
        key += '|';
    }
    for (const insights::Suggested& l : s.like) key += std::format("{:x}.{}.{:x}.{},", l.pick.title().id, std::to_underlying(l.reason.kind), l.reason.because, l.reason.hours);
    for (const insights::InSeries& l : s.series) key += std::format("{:x},", l.pick.title().id);
    for (const insights::Played& p : s.recent) key += std::format("{:x}.{},", p.game.game.id, p.game.last_played);
    for (const insights::Played& p : s.together) key += std::format("{:x}.{},", p.game.game.id, p.figure);
    for (const insights::Played& p : s.tonight) key += std::format("{:x}.{},", p.game.game.id, p.figure);
    for (const insights::Wished& w : s.wished) key += std::format("{:x}.{}{},", w.id, w.found.data != nullptr, w.installed);
    for (const insights::Coming& c : s.coming) key += std::format("{:x},", c.id);
    for (const insights::SeriesGap& g : s.gaps) key += std::format("{:x},", g.id);
    return key;
}
}   // namespace

HomeTab::HomeTab()
    : TabBase("xml/tab/home.xml")
{
    const cadran::List margins(this);
    (void)margins;
    klog::debug("home", "home tab built");
    // What insights made again: the rows, unless the focus is on one of
    // them and only facts came (build() keeps the focus otherwise).
    this->insights_listener = insights::listen(ui::guarded(this->alive, [this]() {
        klog::verbose("home", "insights changed, tab shown {}", this->shown());
        if (this->shown()) this->build(false);
    }));
}

HomeTab::~HomeTab()
{
    klog::debug("home", "home tab deleted");
    insights::unlisten(this->insights_listener);
}

void HomeTab::refresh()
{
    perf::Timed timed("Home refresh");   // the diagnostic report's timings
    klog::debug("home", "refresh asked");
    download_flow::show_pill();
    this->build(false);
    installed_flow::read(ui::guarded(this->alive, [](const std::shared_ptr<const std::vector<installed_flow::Game>>&) {
        insights::refresh();
    }));
}

void HomeTab::build(bool force)
{
    perf::Timed timed("Home build");   // the diagnostic report's timings
    const auto             snap = insights::now();
    const insights::Snapshot& s = *snap;
    const std::string      key = key_of(s);
    if (!force && key == this->built_key) {
        klog::verbose("home", "build skipped: nothing changed");
        return;
    }
    const auto started = std::chrono::steady_clock::now();
    klog::debug("home", "building: {} console game(s), {} on servers, {} update(s), {} DLC(s), loading {}, forced {}", s.console_games,
                s.server_games, s.updates, s.dlcs, s.loading, force);
    this->built_key = key;

    aurore::View* focus = aurore::Application::getCurrentFocus();
    const bool    had_focus = inside(focus, content);
    // The row and the place in it the focus is on, if one.
    std::string at_row;
    size_t      at = 0;
    for (const auto& [title, row] : this->rows)
        for (size_t i = 0; i < row->getChildren().size(); i++)
            if (inside(focus, row->getChildren()[i])) at_row = title, at = i;
    if (had_focus) aurore::Application::giveFocus(this);
    content->clearViews(true);
    this->cards.clear();
    this->tiles.clear();
    this->rows.clear();
    this->generation++;

    if (!s.console_games && library::load_servers().empty()) {
        klog::debug("home", "no game and no server: welcome shown");
        return this->add_welcome();
    }
    this->add_hero(s);
    this->add_tiles(s);
    this->add_played("playshelf/home/recent"_i18n, "playshelf/home/recent_line"_i18n, s.recent,
                     [](const insights::Played& p) { return installed_flow::play_text(p.game.play_s); });
    this->add_played("playshelf/home/tonight"_i18n, "playshelf/home/tonight_line"_i18n, s.tonight,
                     [](const insights::Played& p) { return aurore::getStr("playshelf/game/critics_score", p.figure); });
    this->add_played("playshelf/home/together"_i18n, "playshelf/home/together_line"_i18n, s.together, [](const insights::Played& p) {
        return p.figure == (int)std::to_underlying(library::Together::SameScreen) ? "playshelf/filters/mode_same_screen"_i18n
                                                                                  : "playshelf/filters/mode_coop"_i18n;
    });
    const bool online = config::get().nlib_api;
    if (online) this->add_banners("playshelf/installed/featured"_i18n, s.to_get, true);
    // For the player, each with the reason that weighed most; then the
    // games of their series.
    {
        std::vector<Pick>                  picks;
        std::map<uint64_t, library::Reason> why;
        for (const insights::Suggested& l : s.like) {
            picks.push_back(l.pick);
            why[l.pick.title().id] = l.reason;
        }
        this->add_covers("playshelf/home/for_you"_i18n, "playshelf/home/for_you_line"_i18n, picks, [why](const Pick& p) {
            const auto it = why.find(p.title().id);
            if (it == why.end()) return Detail{};
            const auto [text, ink] = reason_text(it->second);
            return Detail{ text, ink };
        }, [](GameTile* tile, const Pick& p) {
            put_away(tile, p);
        });
        std::vector<Pick>                  in_series;
        std::map<uint64_t, std::string>    series_of;
        for (const insights::InSeries& l : s.series) {
            in_series.push_back(l.pick);
            series_of[l.pick.title().id] = l.series;
        }
        this->add_covers("playshelf/home/series"_i18n, "playshelf/home/series_line"_i18n, in_series, [series_of](const Pick& p) {
            const auto it = series_of.find(p.title().id);
            return Detail{ it == series_of.end() ? "" : it->second, "cadran/teal" };
        }, [](GameTile* tile, const Pick& p) { put_away(tile, p); });
    }
    this->add_gaps(s.gaps);
    this->add_wished(s.wished);
    const uint32_t today = day();
    this->add_covers("playshelf/home/added"_i18n, "playshelf/home/added_line"_i18n, s.added, [today](const Pick& p) {
        const long days = std::max(0L, library::days_between(insights::first_seen(p), today));
        return Detail{ days == 0 ? "playshelf/home/added_today"_i18n
                       : days == 1 ? "playshelf/home/added_yesterday"_i18n
                                   : aurore::getStr("playshelf/home/added_days", days),
                       "cadran/teal" };
    }, [](GameTile* tile, const Pick& p) { put_away(tile, p); });
    if (online) this->add_banners("playshelf/home/popular"_i18n, s.popular, false, true);
    this->add_covers("playshelf/home/trending"_i18n, "playshelf/home/trending_line"_i18n, s.trending, [](const Pick& p) {
        return Detail{ aurore::getStr("playshelf/home/trend", popular_flow::of(p.title().id).trend), "cadran/teal" };
    }, [](GameTile* tile, const Pick& p) { put_away(tile, p); });
    this->add_covers("playshelf/home/local"_i18n, "playshelf/home/local_line"_i18n, s.local, [](const Pick& p) {
        return Detail{ aurore::getStr("playshelf/home/local_share", popular_flow::reach()->share(library::base_of(p.title().id),
                                      library::language_of(aurore::Application::getLocale()))),
                       "cadran/teal" };
    }, [](GameTile* tile, const Pick& p) { put_away(tile, p); });
    if (online) {
        if (s.month.size() >= 3) this->add_banners("playshelf/home/month"_i18n, s.month, false);
        else this->add_banners("playshelf/home/newest"_i18n, s.newest, false);
    }
    this->add_coming(s.coming);
    klog::debug("home", "built: {} row(s), {} cover(s), {} banner(s), {} ms", this->rows.size(), this->tiles.size(), this->cards.size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
    if (!had_focus) return;
    // Back where it was (a game put away: the next one), else the first.
    for (const auto& [title, row] : this->rows)
        if (title == at_row && !row->getChildren().empty()) {
            aurore::View* item = row->getChildren()[std::min(at, row->getChildren().size() - 1)];
            if (aurore::View* to = item->getDefaultFocus()) {
                aurore::Application::giveFocus(to);
                return;
            }
        }
    if (aurore::View* first = content->getDefaultFocus()) aurore::Application::giveFocus(first);
}

void HomeTab::add_welcome()
{
    kit::Empty empty = kit::empty("home");
    empty.title->setText("playshelf/home/welcome_title"_i18n);
    empty.text->setText("playshelf/home/welcome_text"_i18n);
    auto* row = new aurore::Box(aurore::Axis::ROW);
    row->setMarginTop(20);
    row->setJustifyContent(aurore::JustifyContent::CENTER);
    auto button = [row](const std::string& text, const std::function<void()>& run) {
        auto* b = new aurore::Button();
        b->setText(text);
        cadran::style_button(b);
        b->setMarginLeft(8);
        b->setMarginRight(8);
        b->registerClickAction([run](aurore::View*) {
            klog::info("home", "A: welcome button pressed");
            run();
            return true;
        });
        row->addView(b);
        kit::fit_button(b);
    };
    // Saved: the Catalogue, on its catalogue.
    auto saved = [](const std::string&) { ui::open_tab(tabs::catalogue); };
    button("playshelf/library/add_server"_i18n, [saved]() { library_flow::add(saved); });
    button("playshelf/library/discover"_i18n, [saved]() { library_flow::discover(saved); });
    kit::wrap(row);
    empty.box->addView(row);
    empty.box->setMarginTop(40);
    content->addView(empty.box);
}

void HomeTab::add_hero(const insights::Snapshot& s)
{
    // The greeting and its line at the left, the search at the right.
    auto* hero = new aurore::Box(aurore::Axis::ROW);
    hero->setAlignItems(aurore::AlignItems::CENTER);
    auto* words = new aurore::Box(aurore::Axis::COLUMN);
    words->setGrow(1);
    words->addView(kit::display(greeting(), 34));
    std::string line = s.console_games == 1 ? "playshelf/installed/count_one"_i18n
                                            : aurore::getStr("playshelf/installed/count", s.console_games);
    if (s.server_games) line += " · " + aurore::getStr("playshelf/home/server_games", s.server_games);
    if (s.loading) line += " · " + "playshelf/library/loading"_i18n;
    aurore::Label* under = kit::label(line, 18, "cadran/text2");
    under->setMarginTop(4);
    words->addView(under);
    hero->addView(words);
    auto* search = new ToolChip("eye", "playshelf/home/search"_i18n);
    search->set_value("playshelf/home/search_where"_i18n);
    search->registerClickAction([](aurore::View*) {
        klog::info("home", "A: search");
        aurore::sync([]() { SearchActivity::ask(); });
        return true;
    });
    hero->addView(search);
    content->addView(hero);
}

void HomeTab::add_tiles(const insights::Snapshot& s)
{
    auto* row = new aurore::Box(aurore::Axis::ROW);
    row->setMargins(20, -6, 4, -6);
    // A number in the display face, its words under it; A runs `run` once
    // the click is over.
    auto tile = [row](const std::string& n, const std::string& tile_words, const char* icon_name, const char* ink,
                      std::function<void()> run) {
        auto* box = new aurore::Box(aurore::Axis::COLUMN);
        box->setGrow(1);
        box->setWidth(0);
        box->setPadding(16, 18, 16, 18);
        box->setMargins(0, 6, 0, 6);
        box->setCornerRadius(16);
        box->setHighlightCornerRadius(18);
        box->setThemeColor("backgroundColor", "cadran/surf");
        box->setThemeColor("borderColor", "cadran/line");
        box->setBorderThickness(1);
        box->setFocusable(true);
        auto* top = new aurore::Box(aurore::Axis::ROW);
        top->setAlignItems(aurore::AlignItems::CENTER);
        top->addView(kit::display(n, 34, ink));
        auto* mark = kit::icon(icon_name, 20, ink);
        mark->setMarginLeft(10);
        top->addView(mark);
        box->addView(top);
        aurore::Label* l = kit::label(tile_words, 15, "cadran/text3");
        l->setSingleLine(true);
        l->setMarginTop(2);
        box->addView(l);
        box->registerClickAction([run, words = tile_words](aurore::View*) {
            klog::info("home", "A: stat tile \"{}\"", words);
            aurore::sync(run);
            return true;
        });
        row->addView(box);
    };
    auto library_with = [](library::Filter::State state) {
        return [state]() {
            LibraryTab::preset(state);
            ui::open_tab(tabs::library);
        };
    };
    tile(std::to_string(s.console_games), "playshelf/home/stat_games"_i18n, "gamepad", "cadran/teal",
         library_with(library::Filter::State::Any));
    // The updates: all at once, or the Library with those games.
    const auto see_updates = library_with(library::Filter::State::ToUpdate);
    tile(std::to_string(s.updates), "playshelf/installed/stat_updates"_i18n, "download", s.updates ? "cadran/amber" : "cadran/text2",
         [see_updates, n = s.updates]() {
             klog::debug("home", "updates tile: {} update(s)", n);
             if (!n) return see_updates();
             ui::pick_actions("playshelf/installed/stat_updates"_i18n,
                              { ui::Choice("playshelf/home/update_all"_i18n, []() {
                                    klog::info("home", "action: update all");
                                    insights::update_all();
                                }, "download"),
                                ui::Choice("playshelf/home/see_list"_i18n, see_updates, "list") });
         });
    tile(std::to_string(s.dlcs), "playshelf/installed/stat_dlcs"_i18n, "plus", s.dlcs ? "cadran/amber" : "cadran/text2",
         library_with(library::Filter::State::DlcsMissing));
    // The server's homebrew with an update: only while there is one.
    if (const size_t updates = homebrew_flow::updates_count())
        tile(std::to_string(updates), "playshelf/home/stat_homebrew"_i18n, "download", "cadran/amber", []() {
            klog::info("home", "homebrew updates tile opened");
            LibraryTab::preset_homebrew();
            ui::open_tab(tabs::library);
        });
    tile(std::to_string(s.downloads), "playshelf/home/stat_downloads"_i18n, "history", s.downloads ? "cadran/teal" : "cadran/text2",
         []() { ui::open_tab(tabs::downloads); });
    if (s.space.known)
        tile(library_flow::size_text(s.space.free), "playshelf/home/stat_free"_i18n, "folder",
             insights::nearly_full(s.space) ? "cadran/amber" : "cadran/text2", []() { StorageActivity::open(); });
    content->addView(row);
}

aurore::Box* HomeTab::add_row(const std::string& title, const std::string& line, float height)
{
    auto* head = new aurore::Box(aurore::Axis::ROW);
    head->setAlignItems(aurore::AlignItems::FLEX_END);
    head->setMarginTop(26);
    head->setMarginLeft(8);
    klog::verbose("home", "row \"{}\"", title);
    head->addView(kit::display(title, 24));
    if (!line.empty()) {
        aurore::Label* under = kit::label(line, 15, "cadran/text3");
        under->setMarginLeft(14);
        under->setMarginBottom(3);
        head->addView(under);
    }
    content->addView(head);
    auto* frame = new aurore::HScrollingFrame();
    frame->setWidth(GameTile::room());
    frame->setHeight(height);
    auto* row = new aurore::Box(aurore::Axis::ROW);
    frame->addView(row);
    content->addView(frame);
    this->rows.push_back({ title, row });
    return row;
}

void HomeTab::add_banners(const std::string& title, const std::vector<Pick>& picks, bool to_get, bool suggested)
{
    if (picks.empty()) return;
    klog::debug("home", "banners \"{}\": {} pick(s), showing at most {}", title, picks.size(), BANNERS);
    aurore::Box*     row = this->add_row(title, "", CARD_H + 16);
    const auto     installed = library_flow::installed();
    const uint32_t recent = day(-365);
    const int      gen = this->generation;
    size_t         shown = 0;
    for (const Pick& p : picks) {
        if (shown++ >= BANNERS) break;
        const library::Title&     t = p.title();
        const library::Facts      f = nlib_flow::facts(t.id);
        const library::TitleState st = library::state_of(t, p.data->fetch.catalog, *installed);
        auto*                     card = new BannerCard(CARD_W, CARD_H);
        card->set_title(t.name);
        std::string line = f.publisher;
        if (date_of(t)) line += (line.empty() ? "" : " · ") + std::to_string(date_of(t) / 10000);
        const std::string genre = genre_of(t.id);
        if (!genre.empty()) line += (line.empty() ? "" : " · ") + genre;
        card->set_line(line);
        if (to_get)
            card->set_kicker(st.update_available ? "playshelf/library/update_available"_i18n
                             : st.dlcs_missing == 1 ? "playshelf/installed/dlcs_missing_one"_i18n
                                                    : aurore::getStr("playshelf/installed/dlcs_missing", st.dlcs_missing),
                             "cadran/amber");
        else if (date_of(t) >= recent)
            card->set_kicker("playshelf/library/new"_i18n, "cadran/teal");
        const auto   data = p.data;
        const size_t index = p.index;
        card->registerClickAction([data, index](aurore::View*) {
            klog::info("home", "A: banner {} opened", index);
            game_page::open(data, index);
            return true;
        });
        if (suggested) put_away(card, p);
        row->addView(card);
        this->cards.push_back(card);
        const size_t at = this->cards.size() - 1;
        library_icons::picture(titledb::nlib_banner_url(t.id), 854, 480,
                               [weak = ui::Weak(this->alive), this, at, gen](const library_icons::Picture& pic) {
                                   const ui::Alive held = weak.lock();
                                   if (pic && held && *held && gen == this->generation && at < this->cards.size())
                                       this->cards[at]->set_picture(pic->rgba.data(), pic->width, pic->height);
                               });
    }
}

void HomeTab::show_icon(uint64_t game_id)
{
    const int    gen = this->generation;
    const size_t at = this->tiles.size() - 1;
    auto shown = [weak = ui::Weak(this->alive), this, at, gen](const library_icons::Picture& pic) {
        const ui::Alive held = weak.lock();
        if (pic && held && *held && gen == this->generation && at < this->tiles.size())
            this->tiles[at]->set_icon(pic->rgba.data(), pic->width, pic->height);
    };
    library_icons::local(game_id, [shown, game_id, gen, weak = ui::Weak(this->alive), this](const library_icons::Picture& pic) {
        if (pic) {
            shown(pic);
            return;
        }
        // Neither the title database nor Nlib API has an icon: IGDB's cover, by Atlas' name for it, asked of
        // wsrv.nl (see the game page's banner: it gets the console's address and the picture's, IGDB
        // never does). Only with config popular_online (the Atlas data) and atlas_pictures, and for a row
        // still on screen.
        const ui::Alive held = weak.lock();
        if (!held || !*held || gen != this->generation) return;
        if (!config::get().popular_online || !config::get().atlas_pictures) {
            klog::verbose("home", "no icon for {:016X}: Atlas pictures off", game_id);
            return;
        }
        const library::GameSignals* sig = popular_flow::signals()->find(library::base_of(game_id));
        const std::string           url = sig ? library::cover_url(*sig, COVER_SIZE) : "";
        if (!url.empty()) library_icons::picture(url, COVER_SIZE, COVER_SIZE, shown);
    });
}

void HomeTab::add_covers(const std::string& title, const std::string& line, const std::vector<Pick>& picks,
                         const std::function<Detail(const Pick&)>& detail,
                         const std::function<void(GameTile*, const Pick&)>& each)
{
    if (picks.empty()) return;
    klog::debug("home", "covers \"{}\": {} pick(s)", title, picks.size());
    aurore::Box* row = this->add_row(title, line, GameTile::WIDTH + 64);
    for (const Pick& p : picks) {
        const library::Title& t = p.title();
        auto*                 tile = new GameTile();
        tile->set_name(t.name);
        const Detail d = detail(p);
        tile->set_detail(d.text);
        tile->set_detail_color(d.ink);
        const auto   data = p.data;
        const size_t index = p.index;
        tile->registerClickAction([data, index](aurore::View*) {
            klog::info("home", "A: cover {} opened", index);
            game_page::open(data, index);
            return true;
        });
        if (each) each(tile, p);
        row->addView(tile);
        this->tiles.push_back(tile);
        this->show_icon(t.id);
    }
}

GameTile* HomeTab::lone_tile(uint64_t game_id, const std::string& name, const Detail& detail)
{
    auto* tile = new GameTile();
    tile->set_name(name);
    tile->set_detail(detail.text);
    tile->set_detail_color(detail.ink);
    this->tiles.push_back(tile);
    this->show_icon(game_id);
    return tile;
}

void HomeTab::add_played(const std::string& title, const std::string& line, const std::vector<insights::Played>& games,
                         const std::function<std::string(const insights::Played&)>& detail)
{
    if (games.empty()) return;
    klog::debug("home", "played \"{}\": {} game(s)", title, games.size());
    aurore::Box* row = this->add_row(title, line, GameTile::WIDTH + 64);
    const int  gen = this->generation;
    for (const insights::Played& p : games) {
        auto* tile = new GameTile();
        tile->set_name(p.name);
        tile->set_detail(detail(p));
        tile->set_detail_color("cadran/teal");
        // Its page from a catalogue that has it, else the Library.
        const Pick found = p.found;
        tile->registerClickAction([found](aurore::View*) {
            klog::info("home", "A: played game opened, on a server {}", found.data != nullptr);
            if (found.data) game_page::open(found.data, found.index);
            else ui::open_tab(tabs::library);
            return true;
        });
        row->addView(tile);
        this->tiles.push_back(tile);
        const size_t at = this->tiles.size() - 1;
        auto shown = [weak = ui::Weak(this->alive), this, at, gen](const library_icons::Picture& pic) {
            const ui::Alive held = weak.lock();
            if (pic && held && *held && gen == this->generation && at < this->tiles.size())
                this->tiles[at]->set_icon(pic->rgba.data(), pic->width, pic->height);
        };
        // The console's own icon, else the title database's or Nlib API's.
        const uint64_t game_id = p.game.game.id;
        if (!p.game.icon) library_icons::local(game_id, shown);
        else
            library_icons::decode(p.game.icon, [shown, game_id](const library_icons::Picture& pic) {
                if (pic) shown(pic);
                else library_icons::local(game_id, shown);
            });
    }
}

void HomeTab::add_wished(const std::vector<insights::Wished>& wished)
{
    if (wished.empty()) return;
    klog::debug("home", "wishlist row: {} game(s)", wished.size());
    aurore::Box* row = this->add_row("playshelf/home/wishlist"_i18n, "playshelf/home/wishlist_line"_i18n, GameTile::WIDTH + 64);
    for (const insights::Wished& w : wished) {
        GameTile* tile = nullptr;
        if (w.found.data) {
            tile = new GameTile();
            tile->set_name(w.name);
            tile->set_detail(w.installed ? "playshelf/library/installed"_i18n : w.found.data->server.name);
            tile->set_detail_color(w.installed ? "cadran/text3" : "cadran/teal");
            const auto   data = w.found.data;
            const size_t index = w.found.index;
            tile->registerClickAction([data, index](aurore::View*) {
                klog::info("home", "A: wished game opened");
                game_page::open(data, index);
                return true;
            });
            this->tiles.push_back(tile);
            this->show_icon(w.id);
        } else {
            // On no server yet: A takes it off the list.
            tile = this->lone_tile(w.id, w.name, { "playshelf/home/wish_waiting"_i18n, "cadran/text3" });
            const uint64_t    game_id = w.id;
            const std::string name = w.name;
            tile->registerClickAction([game_id, name](aurore::View*) {
                klog::info("home", "A: wished game {:016X} not on a server yet", game_id);
                ui::pick_actions(name, { ui::Choice("playshelf/wishlist/remove"_i18n, [game_id, name]() {
                                             klog::info("home", "action: {:016X} off the wishlist", game_id);
                                             wishlist::toggle(game_id, name);
                                         }, "trash") },
                                 "playshelf/home/wish_waiting_long"_i18n);
                return true;
            });
        }
        row->addView(tile);
    }
}

void HomeTab::add_coming(const std::vector<insights::Coming>& coming)
{
    if (coming.empty()) return;
    klog::debug("home", "coming row: {} game(s)", coming.size());
    aurore::Box* row = this->add_row("playshelf/home/coming"_i18n, "playshelf/home/coming_line"_i18n, GameTile::WIDTH + 64);
    for (const insights::Coming& c : coming) {
        GameTile* tile = this->lone_tile(c.id, c.name, { day_text(c.date), "cadran/teal" });
        if (wishlist::has(c.id)) tile->set_badge("heart", "cadran/pink");
        // A: on the wishlist (the bell says when a server has it), or off.
        const uint64_t    game_id = c.id;
        const std::string name = c.name;
        const std::string about = c.publisher.empty() ? day_text(c.date) : c.publisher + " · " + day_text(c.date);
        tile->registerClickAction([game_id, name, about](aurore::View*) {
            const bool on = wishlist::has(game_id);
            klog::info("home", "A: {:016X} chosen, on the wishlist {}", game_id, on);
            ui::pick_actions(name,
                             { ui::Choice(on ? "playshelf/wishlist/remove"_i18n : "playshelf/wishlist/add"_i18n,
                                          [game_id, name]() {
                                              klog::info("home", "action: wishlist toggled for {:016X}", game_id);
                                              wishlist::toggle(game_id, name);
                                          }, "heart") },
                             about);
            return true;
        });
        row->addView(tile);
    }
}

void HomeTab::add_gaps(const std::vector<insights::SeriesGap>& gaps)
{
    if (gaps.empty()) return;
    klog::debug("home", "series gaps row: {} game(s)", gaps.size());
    aurore::Box* row = this->add_row("playshelf/home/series_gap"_i18n, "playshelf/home/series_gap_line"_i18n, GameTile::WIDTH + 64);
    for (const insights::SeriesGap& g : gaps) {
        GameTile* tile = this->lone_tile(g.id, g.name, { g.series, "cadran/teal" });
        if (wishlist::has(g.id)) tile->set_badge("heart", "cadran/pink");
        // A: on the wishlist (the bell says when a server has it), or off.
        const uint64_t    game_id = g.id;
        const std::string name = g.name, about = g.series;
        tile->registerClickAction([game_id, name, about](aurore::View*) {
            const bool on = wishlist::has(game_id);
            klog::info("home", "A: {:016X} chosen, on the wishlist {}", game_id, on);
            ui::pick_actions(name,
                             { ui::Choice(on ? "playshelf/wishlist/remove"_i18n : "playshelf/wishlist/add"_i18n,
                                          [game_id, name]() {
                                              klog::info("home", "action: wishlist toggled for {:016X}", game_id);
                                              wishlist::toggle(game_id, name);
                                          }, "heart") },
                             about);
            return true;
        });
        row->addView(tile);
    }
}

aurore::View* HomeTab::create()
{
    return new HomeTab();
}
