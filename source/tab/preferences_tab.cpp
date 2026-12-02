// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/preferences_tab.hpp"

#include <algorithm>
#include <format>
#include <vector>

#include <aurore/cadran/ui/cadran_frame.hpp>

#include "action/changes_flow.hpp"
#include "activity/agent_activity.hpp"
#include "activity/journal_activity.hpp"
#include "activity/link_conf_activity.hpp"
#include "action/download_flow.hpp"
#include "action/log_prune_flow.hpp"
#include "action/log_settings_flow.hpp"
#include "action/logs_flow.hpp"
#include "action/not_interested.hpp"
#include "action/notices.hpp"
#include "action/titledb_flow.hpp"
#include "action/peer_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/screen_flow.hpp"
#include "action/update_flow.hpp"
#include "install/split_stream.hpp"
#include "ui/festive_overlay.hpp"
#include "ui/ui.hpp"
#include "kit_text.hpp"
#include "util/klog.hpp"
#include "util/config.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace
{
template <size_t N>
int index_of(const char* const (&list)[N], const std::string& value)
{
    for (size_t i = 0; i < N; i++)
        if (value == list[i]) return (int)i;
    return 0;
}

std::string prefetch_text(int n)
{
    return n <= 0 ? "playshelf/downloads/prefetch_off"_i18n
         : n == 1 ? "playshelf/downloads/prefetch_one"_i18n
                  : aurore::getStr("playshelf/downloads/prefetch_many", n);
}

std::string screen_off_text(int n)
{
    return n <= 0 ? "playshelf/downloads/screen_off_never"_i18n : aurore::getStr("playshelf/downloads/screen_off_minutes", n);
}

constexpr int SCREEN_OFF_MINUTES[] = { 0, 2, 5, 10, 15, 30 };

std::string log_level_text(const std::string& level)
{
    return aurore::getStr("playshelf/logs/level_values/" + level);
}
std::string log_kb_text(int kb)
{
    return kb >= 1024 ? aurore::getStr("playshelf/logs/size_mb", kb / 1024) : aurore::getStr("playshelf/logs/size_kb", kb);
}
std::string log_files_text(int n)
{
    return aurore::getStr("playshelf/logs/files_n", n);
}

// The limits of the reports and crash files kept (config logs_keep*).
std::string logs_keep_text(int n)
{
    return n == 0 ? "playshelf/tools/logs_keep_all"_i18n : aurore::getStr("playshelf/tools/logs_keep_n", n);
}
std::string logs_days_text(int n)
{
    return n == 0 ? "playshelf/tools/logs_days_never"_i18n : aurore::getStr("playshelf/tools/logs_days_n", n);
}
std::string logs_mb_text(int n)
{
    return n == 0 ? "playshelf/common/no_limit"_i18n : kit_text::str("dev/size_mb", n);
}

// A picker over `values` for `field`: the limit applies at once, and the
// files past the limits of the reports are removed.
template <size_t N>
void pick_limit(const std::string& title, const int (&values)[N], int& field, std::string (*text)(int),
                std::function<void()> done, bool prune)
{
    std::vector<std::string> labels;
    int selected = 0;
    for (size_t i = 0; i < N; i++) {
        labels.push_back(text(values[i]));
        if (values[i] == field) selected = (int)i;
    }
    ui::pick(title, labels, selected, [&values, &field, done, prune](int i) {
        klog::info("logs", "{} {} -> {}", prune ? "reports kept" : "rotation", field, values[i]);
        field = values[i];
        ui::save_config();
        if (prune) log_prune_flow::run();
        else logs_flow::apply();
        done();
    });
}

std::string tab_name(const std::string& tab)
{
    return aurore::getStr("playshelf/tabs/" + tab);
}

// A source as the list names it: CyberFoil-DB, else its host and path.
std::string source_name(const std::string& url)
{
    if (url == config::CYBERFOIL_TITLE_SOURCE) return "playshelf/titledb/cyberfoil"_i18n;
    if (url == config::NXMETA_TITLE_SOURCE) return "playshelf/titledb/nxmeta"_i18n;
    if (url == config::GHOSTLAND_TITLE_SOURCE) return "playshelf/titledb/ghostland"_i18n;
    std::string s = url.substr(url.find("://") + 3);
    const size_t last = s.rfind('/');
    if (last != std::string::npos && last > 0) s = s.substr(0, last);
    return s;
}

// "63,880 titles · 20261013" for the sources open, in the config's order.
std::string state_line(const titledb::State& st)
{
    // A title list has no version of its own, and no SHA-256 to check.
    if (st.list) return aurore::getStr("playshelf/titledb/source_line_list", source_name(st.url), st.count);
    return aurore::getStr("playshelf/titledb/source_line", source_name(st.url), st.version, st.count);
}

size_t titles_known()
{
    size_t n = 0;
    for (const titledb::State& st : titledb_flow::status().sources) n = std::max(n, st.count);
    return n;
}

void save_sources()
{
    ui::save_config();
    titledb_flow::sources_changed();
}
}   // namespace

PreferencesTab::PreferencesTab()
    : TabBase("xml/tab/preferences.xml", false), list(this)
{
    language->registerClickAction([this](aurore::View*) {
        ui::pick_language(this->refresher());
        return true;
    });

    theme->registerClickAction([this](aurore::View*) {
        ui::pick_theme(this->refresher());
        return true;
    });
    // The theme's colours: PlayShelf's own, Aurore's presets or the user's
    // files (sd:/config/playshelf/themes, docs/themes.md), switched at once.
    palette->registerClickAction([this](aurore::View*) {
        ui::pick_palette(this->refresher());
        return true;
    });
    text_size->registerClickAction([this](aurore::View*) {
        ui::pick_text_size(this->refresher());
        return true;
    });
    effects->registerClickAction([this](aurore::View*) {
        std::vector<std::string> labels;
        for (const char* e : config::EFFECTS) labels.push_back(aurore::getStr(std::string("playshelf/prefs/effects_values/") + e));
        ui::pick("playshelf/prefs/effects"_i18n, labels, index_of(config::EFFECTS, config::get().look.effects), [this](int i) {
            config::get().look.effects = config::EFFECTS[i];   // the next frame draws by it
            ui::save_config();
            this->refresh();
        });
        return true;
    });

    start_tab->registerClickAction([this](aurore::View*) {
        std::vector<std::string> labels;
        for (const char* t : config::START_TABS) labels.push_back(tab_name(t));
        // Each tab's icon, as the sidebar draws it (ui/cadran_frame.cpp).
        const std::vector<std::string> icons = { "home", "shelf", "server", "settings", "info" };
        static_assert(sizeof(config::START_TABS) / sizeof(config::START_TABS[0]) == 5, "an icon for each tab");
        ui::pick_grid("playshelf/tools/start_tab"_i18n, labels, icons, index_of(config::START_TABS, config::get().start_tab), [this](int i) {
            klog::info("prefs", "start_tab: {} -> {}", config::get().start_tab, config::START_TABS[i]);
            config::get().start_tab = config::START_TABS[i];
            ui::save_config();
            this->refresh();
        });
        return true;
    });

    intro->init("playshelf/prefs/intro"_i18n, config::get().intro, [](bool on) {
        klog::info("prefs", "intro: {} -> {}", config::get().intro, on);
        config::get().intro = on;
        ui::save_config();
    });
    // The seasonal decor of the kit (garland, snow, sleigh...): ui/festive_overlay.
    festive->init(ui::festive_setting_label(), config::get().festive, [](bool on) {
        klog::info("prefs", "festive: {} -> {}", config::get().festive, on);
        config::get().festive = on;
        ui::save_config();
    });
    // Support PlayShelf once a month at start-up (action/support_flow).
    support_reminder->init("playshelf/prefs/support_reminder"_i18n, config::get().support_reminder, [](bool on) {
        klog::info("prefs", "support_reminder: {} -> {}", config::get().support_reminder, on);
        config::get().support_reminder = on;
        ui::save_config();
    });
    // The other Boréale homebrews' notices in the bell (action/notices).
    notices_others->init("playshelf/prefs/notices_others"_i18n, config::get().notices_others, [](bool on) {
        klog::info("prefs", "notices_others: {} -> {}", config::get().notices_others, on);
        config::get().notices_others = on;
        ui::save_config();
        notices::count_others();
    });
    // PlayShelf's state through the Boréale agent (action/link_flow) and the
    // registry file that says so (action/notices).
    link_publish->init("playshelf/prefs/link_publish"_i18n, config::get().link_publish, [](bool on) {
        klog::info("prefs", "link_publish: {} -> {}", config::get().link_publish, on);
        config::get().link_publish = on;
        ui::save_config();
        notices::write_registry();
    });
    // The Boréale agent: boreale-kit's screen (install, update, start, stop, remove).
    agent->registerClickAction([](aurore::View*) {
        aurore::Application::pushActivity(new AgentActivity());
        return true;
    });
    // The broker's settings every Boréale homebrew shares (link.conf): boreale-kit's screen.
    link_conf->registerClickAction([](aurore::View*) {
        aurore::Application::pushActivity(new LinkConfActivity());
        return true;
    });
    // The language, theme, text size and effects shared with the other
    // Boréale homebrews (action/shared_look): turned on, PlayShelf's become
    // theirs at their next start.
    look_shared->init("playshelf/prefs/look_shared"_i18n, config::get().look_shared, [](bool on) {
        klog::info("prefs", "look_shared: {} -> {}", config::get().look_shared, on);
        config::get().look_shared = on;
        ui::save_prefs();
    });

    // How downloads run: the console stays awake, the connections of one,
    // the packages fetched ahead, the screen turned off.
    keep_awake->init("playshelf/downloads/keep_awake"_i18n, config::get().keep_awake, [](bool on) {
        klog::info("prefs", "keep_awake: {} -> {}", config::get().keep_awake, on);
        config::get().keep_awake = on;
        ui::save_config();
        download_flow::keep_awake_changed();
    });
    // On: an update's saves are copied to the SD card first (action/download_flow).
    saves_before_update->init("playshelf/downloads/saves_before_update"_i18n, config::get().saves_before_update, [](bool on) {
        klog::info("prefs", "saves_before_update: {} -> {}", config::get().saves_before_update, on);
        config::get().saves_before_update = on;
        ui::save_config();
    });
    // Off until turned on: this console then gives the homebrew files it
    // holds to the other consoles of the network (SPEC.md 19.4).
    share_files->init("playshelf/downloads/share_files"_i18n, config::get().share_files, [this](bool on) {
        klog::info("prefs", "share_files: {} -> {}", config::get().share_files, on);
        config::get().share_files = on;
        ui::save_config();
        peer_flow::apply();
        this->show_share();
    });
    // Off until turned on: the storage screen's game menu then offers to
    // compress a game (action/compress_flow).
    compression->init("playshelf/compress/pref"_i18n, config::get().compression, [](bool on) {
        klog::info("prefs", "compression: {} -> {}", config::get().compression, on);
        config::get().compression = on;
        ui::save_config();
    });
    connections->registerClickAction([this](aurore::View*) {
        std::vector<std::string> values, details;
        for (int n = 1; n <= install::MAX_CONNECTIONS; n++) {
            values.push_back(std::to_string(n));
            details.push_back(n == 1   ? "playshelf/downloads/connections_one"_i18n
                              : n == 4 ? "playshelf/downloads/connections_default"_i18n
                              : n == install::MAX_CONNECTIONS ? "playshelf/downloads/connections_most"_i18n
                                                              : "");
        }
        ui::pick("playshelf/downloads/connections"_i18n, values, config::get().connections - 1,
                 ui::guarded(this->alive, [this](int i) {
                     klog::info("prefs", "connections: {} -> {}", config::get().connections, i + 1);
                     config::get().connections = i + 1;
                     ui::save_config();
                     this->refresh();
                 }),
                 true, details);
        return true;
    });
    prefetch->registerClickAction([this](aurore::View*) {
        const std::vector<std::string> values = { prefetch_text(0), prefetch_text(1), prefetch_text(2) };
        ui::pick("playshelf/downloads/prefetch"_i18n, values, config::get().prefetch,
                 ui::guarded(this->alive, [this](int i) {
                     klog::info("prefs", "prefetch: {} -> {}", config::get().prefetch, i);
                     config::get().prefetch = i;
                     ui::save_config();
                     download_flow::prefetch_changed();
                     this->refresh();
                 }),
                 true, { "", "playshelf/downloads/prefetch_note"_i18n, "playshelf/downloads/prefetch_note"_i18n });
        return true;
    });
    screen_off->registerClickAction([this](aurore::View*) {
        std::vector<std::string> values;
        int selected = 2;
        for (size_t k = 0; k < std::size(SCREEN_OFF_MINUTES); k++) {
            values.push_back(screen_off_text(SCREEN_OFF_MINUTES[k]));
            if (SCREEN_OFF_MINUTES[k] == config::get().screen_off_minutes) selected = (int)k;
        }
        ui::pick("playshelf/downloads/screen_off"_i18n, values, selected,
                 ui::guarded(this->alive, [this](int i) {
                     klog::info("prefs", "screen_off_minutes: {} -> {}", config::get().screen_off_minutes, SCREEN_OFF_MINUTES[i]);
                     config::get().screen_off_minutes = SCREEN_OFF_MINUTES[i];
                     ui::save_config();
                     screen_flow::changed();
                     this->refresh();
                 }),
                 true, { "playshelf/downloads/screen_off_note"_i18n, "", "", "", "", "" });
        return true;
    });

    // How PlayShelf updates (checking now is in About, by the version).
    update_daily->init("playshelf/tools/update_daily"_i18n, config::get().update_daily, [](bool on) {
        klog::info("prefs", "update_daily: {} -> {}", config::get().update_daily, on);
        config::get().update_daily = on;
        ui::save_config();
    });
    update_via->registerClickAction([this](aurore::View*) {
        update_flow::choose_method(this->refresher());
        return true;
    });
    // PlayShelf's own entry in sphaira's GitHub menu (written when sphaira is
    // there, removed when off).
    sphaira_entry->init("playshelf/tools/sphaira_entry"_i18n, config::get().sphaira_entry, [](bool on) {
        klog::info("prefs", "sphaira_entry: {} -> {}", config::get().sphaira_entry, on);
        config::get().sphaira_entry = on;
        ui::save_config();
        update_flow::sync_sphaira_entry();
    });

    // The title database: fetched, its sources.
    titledb->registerClickAction([this](aurore::View*) {
        this->titledb_sheet();
        return true;
    });
    title_sources->registerClickAction([this](aurore::View*) {
        this->sources_sheet();
        return true;
    });
    // The icons none of them has and the games' pages, from Nlib API.
    nlib_api->init("playshelf/titledb/nlib_api"_i18n, config::get().nlib_api, [](bool on) {
        klog::info("prefs", "nlib_api: {} -> {}", config::get().nlib_api, on);
        config::get().nlib_api = on;
        ui::save_config();
    });
    // Home's popular games, from Wikipedia's readers (action/popular_flow).
    popular_online->init("playshelf/titledb/popular_online"_i18n, config::get().popular_online, [](bool on) {
        klog::info("prefs", "popular_online: {} -> {}", config::get().popular_online, on);
        config::get().popular_online = on;
        ui::save_config();
        if (on) popular_flow::refresh();
        changes_flow::start();
    });
    // A game's wide picture from IGDB, asked of wsrv.nl (action: game page); needs the Atlas data too.
    atlas_pictures->init("playshelf/titledb/atlas_pictures"_i18n, config::get().atlas_pictures, [](bool on) {
        klog::info("prefs", "atlas_pictures: {} -> {}", config::get().atlas_pictures, on);
        config::get().atlas_pictures = on;
        ui::save_config();
    });
    // The day of Atlas' files, and each one's, with a new read (action/popular_flow).
    atlas_data->registerClickAction([this](aurore::View*) {
        std::string about = "playshelf/titledb/atlas_about"_i18n + "\n";
        for (const auto& [file, day] : popular_flow::status()) about += "\n" + file + ": " + (day.empty() ? "playshelf/titledb/atlas_unread"_i18n : day);
        std::vector<ui::Choice> lines;
        if (config::get().popular_online && !popular_flow::fetching())
            lines.emplace_back("playshelf/titledb/atlas_refresh"_i18n, ui::guarded(this->alive, [this]() {
                popular_flow::refresh();
                this->show_atlas();
            }), "refresh");
        ui::pick_actions("playshelf/titledb/atlas_status"_i18n, lines, about);
        return true;
    });
    this->atlas_listener = popular_flow::listen(ui::guarded(this->alive, [this]() { this->show_atlas(); }));
    // Home's suggestions put away (X on one): all of them suggested again.
    not_interested->registerClickAction([this](aurore::View*) {
        const size_t n = not_interested::games().size();
        std::vector<ui::Choice> lines;
        if (n) lines.emplace_back("playshelf/not_interested/clear"_i18n, ui::guarded(this->alive, [this]() {
            not_interested::clear();
            this->refresh();
        }), "refresh");
        ui::pick_actions("playshelf/not_interested/row"_i18n, lines, "playshelf/not_interested/about"_i18n);
        return true;
    });
    this->titledb_listener = titledb_flow::listen(ui::guarded(this->alive, [this]() { this->show_titledb(); }));

    // Preferences › Logs: the journal's level and rotation (action/logs_flow),
    // what is kept of the reports, and the journal of this run.
    log_level->registerClickAction([this](aurore::View*) {
        // Debug and Verbose are developer levels: offered with developer mode only.
        const auto offered = log_settings_flow::levels();
        std::vector<std::string> labels, details;
        int selected = 0;
        for (size_t i = 0; i < offered.size(); i++) {
            labels.push_back(log_level_text(offered[i]));
            details.push_back(aurore::getStr("playshelf/logs/detail_values/" + offered[i]));
            if (offered[i] == log_settings_flow::level()) selected = (int)i;
        }
        ui::pick("playshelf/logs/level"_i18n, labels, selected, [this, offered](int i) {
            klog::info("prefs", "log_level: {} -> {}", config::get().log_level, offered[i]);
            config::get().log_level = offered[i];
            logs_flow::apply();
            ui::save_config();
            this->refresh();
        }, true, details);
        return true;
    });
    log_max_kb->registerClickAction([this](aurore::View*) {
        pick_limit("playshelf/logs/max_kb"_i18n, config::LOG_MAX_KB, config::get().log_max_kb, log_kb_text,
                   this->refresher(), false);
        return true;
    });
    log_keep_files->registerClickAction([this](aurore::View*) {
        pick_limit("playshelf/logs/keep_files"_i18n, config::LOG_KEEP_FILES, config::get().log_keep_files, log_files_text,
                   this->refresher(), false);
        return true;
    });
    logs_keep->registerClickAction([this](aurore::View*) {
        pick_limit("playshelf/tools/logs_keep"_i18n, config::LOGS_KEEP, config::get().logs_keep, logs_keep_text,
                   this->refresher(), true);
        return true;
    });
    logs_keep_days->registerClickAction([this](aurore::View*) {
        pick_limit("playshelf/tools/logs_keep_days"_i18n, config::LOGS_KEEP_DAYS, config::get().logs_keep_days,
                   logs_days_text, this->refresher(), true);
        return true;
    });
    logs_keep_mb->registerClickAction([this](aurore::View*) {
        pick_limit("playshelf/tools/logs_keep_mb"_i18n, config::LOGS_KEEP_MB, config::get().logs_keep_mb, logs_mb_text,
                   this->refresher(), true);
        return true;
    });
    journal->registerClickAction([](aurore::View*) {
        aurore::Application::pushActivity(new JournalActivity());
        return true;
    });
    logs_note->setSingleLine(false);
    logs_note->setText(aurore::getStr("playshelf/tools/logs_note", paths::logs_dir()));

    this->list.tiles({ { "pf_language", "language" }, { "pf_theme", "contrast" }, { "pf_text_size", "eye" },
                       { "pf_start_tab", "home" } }, false);
    this->list.apply({ { "pf_palette", "pencil" }, { "pf_effects", "sparkle" }, { "pf_look_shared", "palette" }, { "pf_intro", "bolt" }, { "pf_festive", "sparkle" },
                       { "pf_support_reminder", "heart" }, { "pf_notices_others", "bell" }, { "pf_link_publish", "upload" }, { "pf_agent", "server" }, { "pf_link_conf", "globe" },
                       { "pf_keep_awake", "bolt" }, { "pf_saves_before_update", "save" }, { "pf_share_files", "upload" }, { "pf_compression", "save" }, { "pf_connections", "server" },
                       { "pf_prefetch", "folder" }, { "pf_screen_off", "eye" },
                       { "pf_update_daily", "calendar" }, { "pf_update_via", "server" }, { "pf_sphaira_entry", "download" },
                       { "pf_titledb", "shelf" }, { "pf_title_sources", "list" }, { "pf_nlib_api", "globe" },
                       { "pf_popular_online", "bolt" }, { "pf_atlas_pictures", "globe" }, { "pf_atlas_data", "calendar" }, { "pf_not_interested", "eye" },
                       { "pf_log_level", "activity" }, { "pf_log_max_kb", "save" }, { "pf_log_keep_files", "folder" },
                       { "pf_logs_keep", "folder" }, { "pf_logs_keep_days", "calendar" }, { "pf_logs_keep_mb", "save" },
                       { "pf_journal", "file" } });
}

PreferencesTab::~PreferencesTab()
{
    titledb_flow::unlisten(this->titledb_listener);
    popular_flow::unlisten(this->atlas_listener);
}

// The day Atlas' newest popular.json was made, or that a fetch is going on.
void PreferencesTab::show_atlas()
{
    const auto status = popular_flow::status();
    atlas_data->setDetailText(popular_flow::fetching() ? "playshelf/titledb/atlas_updating"_i18n
                              : status.front().second.empty() ? "playshelf/titledb/atlas_unread"_i18n : status.front().second);
}

void PreferencesTab::show_titledb()
{
    const titledb_flow::Status& st = titledb_flow::status();
    std::string                 line;
    if (st.running)
        line = st.total ? aurore::getStr("playshelf/titledb/fetching", (int)(100 * st.done / st.total)) : "playshelf/titledb/checking"_i18n;
    else if (!st.open) line = "playshelf/titledb/reading"_i18n;
    else if (st.sources.empty()) line = "playshelf/titledb/none"_i18n;
    else line = aurore::getStr("playshelf/titledb/count", titles_known());
    titledb->setDetailText(line);
    const auto& sources = config::get().title_sources;
    title_sources->setDetailText(sources.empty()       ? "playshelf/titledb/no_sources"_i18n
                                 : sources.size() == 1 ? source_name(sources.front())
                                                       : aurore::getStr("playshelf/titledb/sources_count", sources.size()));
}

void PreferencesTab::titledb_sheet()
{
    using Choice = ui::Choice;
    const titledb_flow::Status& st = titledb_flow::status();
    std::vector<Choice>         lines;
    if (st.running)
        lines.emplace_back("playshelf/titledb/stop"_i18n, []() { titledb_flow::stop(); }, "stop");
    else if (!config::get().title_sources.empty())
        lines.emplace_back(st.sources.empty() ? "playshelf/titledb/download"_i18n : "playshelf/titledb/update"_i18n, []() {
            if (ui::refuse_read_only()) return;
            titledb_flow::update();
        }, "download");
    lines.emplace_back("playshelf/titledb/sources"_i18n, ui::guarded(this->alive, [this]() { this->sources_sheet(); }), "list");
    std::string text = "playshelf/titledb/info"_i18n;
    for (const titledb::State& s : st.sources) text += "\n" + state_line(s);
    if (!st.error.empty()) text += "\n" + aurore::getStr("playshelf/titledb/failed", st.error);
    ui::pick_actions("playshelf/titledb/row"_i18n, lines, text);
}

void PreferencesTab::sources_sheet()
{
    using Choice = ui::Choice;
    const auto&         sources = config::get().title_sources;
    std::vector<Choice> lines;
    for (size_t i = 0; i < sources.size(); i++)
        lines.emplace_back(source_name(sources[i]), ui::guarded(this->alive, [this, i]() { this->source_sheet(i); }), "server",
                           std::format("{}", i + 1));
    if (sources.size() < config::MAX_TITLE_SOURCES)
        lines.emplace_back("playshelf/titledb/add"_i18n, ui::guarded(this->alive, [this]() {
            if (ui::refuse_read_only()) return;
            ui::prompt_text("playshelf/titledb/add_header"_i18n, "https://", 512, ui::guarded(this->alive, [this](const std::string& url) {
                auto& urls = config::get().title_sources;
                if (!url.starts_with("https://") || url.size() <= 8) return ui::refuse("playshelf/titledb/not_https"_i18n);
                if (std::ranges::contains(urls, url)) return ui::refuse("playshelf/titledb/duplicate"_i18n);
                if (urls.size() >= config::MAX_TITLE_SOURCES) return;
                urls.push_back(url);
                save_sources();
                this->show_titledb();
                ui::notify("playshelf/titledb/added"_i18n, ui::Toast::Done);
            }));
        }), "plus");
    // A default source removed: offered back.
    for (const char* d : config::DEFAULT_TITLE_SOURCES)
        if (!std::ranges::contains(sources, d) && sources.size() < config::MAX_TITLE_SOURCES)
            lines.emplace_back(aurore::getStr("playshelf/titledb/restore", source_name(d)), ui::guarded(this->alive, [this, d]() {
                if (ui::refuse_read_only()) return;
                auto& urls = config::get().title_sources;
                if (std::ranges::contains(urls, d) || urls.size() >= config::MAX_TITLE_SOURCES) return;
                urls.emplace_back(d);
                save_sources();
                this->show_titledb();
            }), "restore");
    ui::pick_actions("playshelf/titledb/sources"_i18n, lines, "playshelf/titledb/sources_info"_i18n);
}

void PreferencesTab::source_sheet(size_t index)
{
    using Choice = ui::Choice;
    const auto& sources = config::get().title_sources;
    if (index >= sources.size()) return;
    const std::string   url = sources[index];
    // After a change: the list again, as it now stands.
    auto moved = [this](std::vector<std::string> next) {
        klog::info("prefs", "title sources: {} -> {} address(es)", config::get().title_sources.size(), next.size());
        config::get().title_sources = std::move(next);
        save_sources();
        this->show_titledb();
    };
    std::vector<Choice> lines;
    if (index > 0)
        lines.emplace_back("playshelf/titledb/up"_i18n, ui::guarded(this->alive, [url, moved]() {
            if (ui::refuse_read_only()) return;
            auto       urls = config::get().title_sources;
            const auto it = std::find(urls.begin(), urls.end(), url);
            if (it == urls.end() || it == urls.begin()) return;
            std::iter_swap(it, it - 1);
            moved(urls);
        }), "caret-up");
    if (index + 1 < sources.size())
        lines.emplace_back("playshelf/titledb/down"_i18n, ui::guarded(this->alive, [url, moved]() {
            if (ui::refuse_read_only()) return;
            auto       urls = config::get().title_sources;
            const auto it = std::find(urls.begin(), urls.end(), url);
            if (it == urls.end() || it + 1 == urls.end()) return;
            std::iter_swap(it, it + 1);
            moved(urls);
        }), "caret-down");
    // Asked first: its packs go from the SD card.
    lines.emplace_back("playshelf/titledb/remove"_i18n, ui::guarded(this->alive, [this, url, moved]() {
        if (ui::refuse_read_only()) return;
        ui::confirm_danger(aurore::getStr("playshelf/titledb/remove_body", source_name(url)), "playshelf/titledb/remove"_i18n,
                           ui::guarded(this->alive, [url, moved]() {
                               auto urls = config::get().title_sources;
                               std::erase(urls, url);
                               moved(urls);
                           }));
    }), "trash", "", "", Choice::Tone::DANGER);
    std::string text = url;
    for (const titledb::State& s : titledb_flow::status().sources)
        if (s.url == url) text += "\n" + state_line(s);
    ui::pick_actions(source_name(url), lines, text);
}

// What the sharing line says: what this console holds for the others, while
// it shares.
void PreferencesTab::show_agent()
{
    const char* color = "cadran/text2";
    agent->setDetailText(AgentActivity::summary(&color));
    agent->detail->setThemeColor("textColor", color);
}

void PreferencesTab::show_link_conf()
{
    const char* color = "cadran/text2";
    link_conf->setDetailText(LinkConfActivity::summary(&color));
    link_conf->detail->setThemeColor("textColor", color);
}

void PreferencesTab::show_share()
{
    if (!config::get().share_files) {
        share_files->setDetailText("");
        return;
    }
    const size_t held = peer_flow::held_count();
    const std::string text = held == 0 ? "playshelf/downloads/share_none"_i18n : aurore::getStr("playshelf/downloads/share_held", held);
    share_files->setDetailText(text);
    // Who answers on the network: added when somebody does.
    peer_flow::count_nearby(ui::guarded(this->alive, [this, text](size_t n) {
        if (n > 0 && config::get().share_files)
            share_files->setDetailText(text + " · " + aurore::getStr("playshelf/downloads/share_peers", n));
    }));
}

void PreferencesTab::refresh()
{
    const auto& cfg = config::get();
    language->setDetailText(ui::language_name(true));
    theme->setDetailText(ui::theme_name(true));
    palette->setDetailText(ui::palette_name());
    text_size->setDetailText(ui::text_size_name(true));
    effects->setDetailText(aurore::getStr("playshelf/prefs/effects_values/" + std::string(config::EFFECTS[index_of(config::EFFECTS, cfg.look.effects)])));
    start_tab->setDetailText(tab_name(config::START_TABS[index_of(config::START_TABS, cfg.start_tab)]));
    intro->setOn(cfg.intro, false);
    festive->setOn(cfg.festive, false);
    support_reminder->setOn(cfg.support_reminder, false);
    notices_others->setOn(cfg.notices_others, false);
    link_publish->setOn(cfg.link_publish, false);
    this->show_agent();
    this->show_link_conf();
    look_shared->setOn(cfg.look_shared, false);
    keep_awake->setOn(cfg.keep_awake, false);
    saves_before_update->setOn(cfg.saves_before_update, false);
    share_files->setOn(cfg.share_files, false);
    compression->setOn(cfg.compression, false);
    this->show_share();
    connections->setDetailText(std::to_string(cfg.connections));
    prefetch->setDetailText(prefetch_text(cfg.prefetch));
    screen_off->setDetailText(screen_off_text(cfg.screen_off_minutes));
    log_level->setDetailText(log_level_text(log_settings_flow::level()));
    log_max_kb->setDetailText(log_kb_text(cfg.log_max_kb));
    log_keep_files->setDetailText(log_files_text(cfg.log_keep_files));
    logs_keep->setDetailText(logs_keep_text(cfg.logs_keep));
    logs_keep_days->setDetailText(logs_days_text(cfg.logs_keep_days));
    logs_keep_mb->setDetailText(logs_mb_text(cfg.logs_keep_mb));
    update_daily->setOn(cfg.update_daily, false);
    sphaira_entry->setOn(cfg.sphaira_entry, false);
    nlib_api->setOn(cfg.nlib_api, false);
    popular_online->setOn(cfg.popular_online, false);
    atlas_pictures->setOn(cfg.atlas_pictures, false);
    const size_t put_away = not_interested::games().size();
    not_interested->setDetailText(!put_away      ? "playshelf/not_interested/none"_i18n
                                  : put_away == 1 ? "playshelf/installed/count_one"_i18n
                                                  : aurore::getStr("playshelf/installed/count", put_away));
    update_via->setDetailText(update_flow::method_text());
    this->show_titledb();
    this->show_atlas();
    this->list.sync();
    download_flow::show_pill();
}

aurore::View* PreferencesTab::create()
{
    return new PreferencesTab();
}
