// JournalActivity — this run's journal (util/session_log), read as a terminal
// shows a log: one line per record, the time, the level (a colour and a
// letter), the module, the text, as compact as the screen allows, the newest
// at the bottom, scrolled with the stick or the D-pad. Y chooses the level
// shown (Debug and Verbose with developer mode, as Preferences › Logs does),
// X the module. Opened from Preferences › Logs.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <string>
#include <vector>

#include "action/journal_logic.hpp"

class JournalActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/journal.xml");

    void onContentAvailable() override;

    // The lines this run's file holds now (the newest of it).
    static std::vector<journal_logic::Line> read_session();

  private:
    std::vector<journal_logic::Line> lines;
    int          level = 2;      // journal_logic::rank of the weakest level shown
    std::string  module;         // "" for every module
    aurore::Box* content = nullptr;

    void rebuild();
    void pick_level();
    void pick_module();

    AURORE_BIND(aurore::Box, root, "jr_root");
};
