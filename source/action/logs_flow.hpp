// logs_flow — puts the journal's settings (Preferences › Logs) into effect for
// everything that writes to it: the kit's lines (klog), Aurore's Logger and
// boreale-link's transport (bl_trace), all into this run's session file
// (util/session_log). Cheap: a few atomics; call it when the settings load,
// when one changes and when developer mode goes on or off.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

namespace logs_flow
{

void apply();

}   // namespace logs_flow
