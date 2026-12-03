// DevTab — About › Developer, a screen of its own (shown once enabled by seven
// presses on About's header), in sections: the build, how PlayShelf was launched and its
// data folder; boreale-kit's lines (the two modes; the reports: the
// diagnostic report, clearing the cache and the log files; the measures:
// frame statistics, glow, encryption; another build to install); then what
// only PlayShelf has: the CPU boost, installing from a URL, compressing an
// installed game.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include "activity/dev_rows.hpp"
#include "tab/tab_base.hpp"

class DevTab : public TabBase
{
  public:
    DevTab();

  protected:
    void refresh() override;

  private:
    dev_rows::Rows rows;   // boreale-kit's lines (modes, reports, measures, build)

    AURORE_BIND(aurore::Box, column, "dv_column");
    aurore::DetailCell*  build_id  = nullptr;
    aurore::DetailCell*  launch    = nullptr;
    aurore::DetailCell*  data      = nullptr;
    aurore::BooleanCell* cpu_boost = nullptr;
};
