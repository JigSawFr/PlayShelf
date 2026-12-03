// splice — moves what boreale-kit's `add_*` rows put into a placeholder box
// (an empty Box in a tab's XML, where the rows belong) to the placeholder's own
// place in its parent, then drops the placeholder. cadran::List dresses (cards,
// tiles, icons) the lines that are direct children of a screen's column only,
// so rows left in a nested box would stay as plain cells.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <algorithm>
#include <aurore.hpp>
#include <vector>

namespace splice
{

inline void into_parent(aurore::Box* box)
{
    aurore::Box* parent = box ? box->getParent() : nullptr;
    if (!parent) return;
    const auto& siblings = parent->getChildren();
    const auto  found    = std::find(siblings.begin(), siblings.end(), box);
    if (found == siblings.end()) return;
    int at = (int)(found - siblings.begin());
    const std::vector<aurore::View*> moved = box->getChildren();
    for (aurore::View* view : moved) {
        box->removeView(view, false);
        parent->addView(view, ++at);
    }
    parent->removeView(box);
}

}   // namespace splice
