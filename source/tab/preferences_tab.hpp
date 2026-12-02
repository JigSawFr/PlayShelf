// PreferencesTab — PlayShelf itself: language, theme, text size and start
// tab as tiles, the palette (a preset or a theme file), visual effects and
// the intro; the monthly "Support PlayShelf" reminder; how PlayShelf
// updates; the title database (action/titledb_flow: fetched, its sources in
// their order; the icons it lacks asked of Nlib API or not); Home's
// suggestions put away (action/not_interested), to show again. Every
// setting is here; checking for updates now and Help & diagnostics are in
// About.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore/cadran/ui/cadran_list.hpp>

#include "tab/tab_base.hpp"

class PreferencesTab : public TabBase
{
  public:
    PreferencesTab();
    ~PreferencesTab() override;
    static aurore::View* create();

  protected:
    void refresh() override;

  private:
    void titledb_sheet();
    void sources_sheet();
    void source_sheet(size_t index);
    void show_titledb();
    void show_share();
    void show_agent();
    void show_link_conf();   // the broker's settings on their row   // the Boréale agent's state on its row

    cadran::List list;
    int          titledb_listener = 0;
    int          atlas_listener = 0;
    void         show_atlas();
    AURORE_BIND(aurore::DetailCell,  language,      "pf_language");
    AURORE_BIND(aurore::DetailCell,  theme,         "pf_theme");
    AURORE_BIND(aurore::DetailCell,  palette,       "pf_palette");
    AURORE_BIND(aurore::DetailCell,  start_tab,     "pf_start_tab");
    AURORE_BIND(aurore::DetailCell,  text_size,     "pf_text_size");
    AURORE_BIND(aurore::DetailCell,  effects,       "pf_effects");
    AURORE_BIND(aurore::BooleanCell, intro,         "pf_intro");
    AURORE_BIND(aurore::BooleanCell, festive,       "pf_festive");
    AURORE_BIND(aurore::BooleanCell, support_reminder, "pf_support_reminder");
    AURORE_BIND(aurore::BooleanCell, notices_others, "pf_notices_others");
    AURORE_BIND(aurore::BooleanCell, look_shared, "pf_look_shared");
    AURORE_BIND(aurore::BooleanCell, keep_awake,     "pf_keep_awake");
    AURORE_BIND(aurore::BooleanCell, saves_before_update, "pf_saves_before_update");
    AURORE_BIND(aurore::BooleanCell, compression,    "pf_compression");
    AURORE_BIND(aurore::BooleanCell, link_publish,   "pf_link_publish");
    AURORE_BIND(aurore::DetailCell,  agent,          "pf_agent");
    AURORE_BIND(aurore::DetailCell,  link_conf,      "pf_link_conf");
    AURORE_BIND(aurore::BooleanCell, share_files,    "pf_share_files");
    AURORE_BIND(aurore::DetailCell,  connections,    "pf_connections");
    AURORE_BIND(aurore::DetailCell,  prefetch,       "pf_prefetch");
    AURORE_BIND(aurore::DetailCell,  screen_off,     "pf_screen_off");
    AURORE_BIND(aurore::BooleanCell, update_daily,   "pf_update_daily");
    AURORE_BIND(aurore::DetailCell,  update_via,     "pf_update_via");
    AURORE_BIND(aurore::BooleanCell, sphaira_entry,  "pf_sphaira_entry");
    AURORE_BIND(aurore::DetailCell,  titledb,        "pf_titledb");
    AURORE_BIND(aurore::DetailCell,  title_sources,  "pf_title_sources");
    AURORE_BIND(aurore::BooleanCell, nlib_api,       "pf_nlib_api");
    AURORE_BIND(aurore::BooleanCell, popular_online, "pf_popular_online");
    AURORE_BIND(aurore::BooleanCell, atlas_pictures, "pf_atlas_pictures");
    AURORE_BIND(aurore::DetailCell,  atlas_data, "pf_atlas_data");
    AURORE_BIND(aurore::DetailCell,  not_interested, "pf_not_interested");
    AURORE_BIND(aurore::DetailCell,  log_level,      "pf_log_level");
    AURORE_BIND(aurore::DetailCell,  log_max_kb,     "pf_log_max_kb");
    AURORE_BIND(aurore::DetailCell,  log_keep_files, "pf_log_keep_files");
    AURORE_BIND(aurore::DetailCell,  logs_keep,      "pf_logs_keep");
    AURORE_BIND(aurore::DetailCell,  logs_keep_days, "pf_logs_keep_days");
    AURORE_BIND(aurore::DetailCell,  logs_keep_mb,   "pf_logs_keep_mb");
    AURORE_BIND(aurore::DetailCell,  journal,        "pf_journal");
    AURORE_BIND(aurore::Label,       logs_note,      "pf_logs_note");
};
