// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/help_tab.hpp"

#include <aurore/cadran/ui/cadran_list.hpp>

#include "util/klog.hpp"

HelpTab::HelpTab()
    : TabBase("xml/tab/help.xml", false)
{
    klog::debug("help", "help tab built");
    // Getting started, then Diagnostics (boreale-kit).
    help_rows::add_start(column, rows);
    help_rows::add_diagnostics(column, rows, this->refresher());

    // A report as a tile, an icon per line (the screen's skin would dress it without).
    cadran::List list(this, true);
    list.tiles({ { help_rows::ID_UPLOAD, "upload" } }, false);
    std::vector<std::pair<const char*, const char*>> icons;
    for (const auto& i : help_rows::ICONS) icons.emplace_back(i.id, i.icon);
    list.apply(icons);
}

void HelpTab::refresh()
{
    // Signing out takes the account off the console: the line is there once signed in.
    help_rows::refresh(rows, false);
}
