// HelpTab — About › Help & diagnostics, a screen of its own: boreale-kit's
// lines (send a report online, export a diagnostic report, the GitHub account
// it is sent with, shown once signed in). The tools of a developer are on
// About › Developer (DevTab).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include "tab/tab_base.hpp"
#include "view/help_rows.hpp"

class HelpTab : public TabBase
{
  public:
    HelpTab();

  protected:
    void refresh() override;

  private:
    AURORE_BIND(aurore::Box, column, "hp_column");
    help_rows::Rows rows;   // boreale-kit's lines
};
