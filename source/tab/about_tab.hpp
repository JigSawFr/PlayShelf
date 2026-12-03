// AboutTab — the installed PlayShelf and help with it, in boreale-kit's order:
// its card (the mark, the name, the version; Ⓐ opens every version's release
// notes, seven presses of Ⓨ turn the developer tools on), the updates (check
// now, every day, and how), Help (Help & diagnostics, HelpTab; Developer,
// DevTab, once on), the Boréale family, the credits, how to support it (the
// funding links as QR codes, to scan with a phone) and "Made in France".
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore/cadran/ui/cadran_list.hpp>

#include "tab/tab_base.hpp"
#include "view/about_rows.hpp"
#include "view/updates_rows.hpp"

class AboutTab : public TabBase
{
  public:
    AboutTab();
    static aurore::View* create();

  protected:
    void refresh() override;

  private:
    cadran::List list;
    AURORE_BIND(aurore::Box, column, "ab_column");
    about_rows::Rows    about;     // boreale-kit's card, Help, credits and Support
    updates_rows::Rows  updates;   // boreale-kit's Updates lines
    aurore::DetailCell* boreale = nullptr;
};
