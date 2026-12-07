// dev_hooks — what PlayShelf shows in Aurore's developer tools: counters in
// the Profiler (the download queue, the bell) and a "PlayShelf" panel at the
// foot of the Inspector (boreale-labs/Aurore hooks, lot 8). Both cost nothing
// while the tools are off: the counters are read once per measured frame, the
// panel is drawn only while the inspector is open.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

namespace dev_hooks
{

// Plugs the counters and the panel in. Once, after the queue and the bell are
// started (main thread); install() twice replaces the first.
void install();

// Unplugs them (at shut-down, before the queue is gone).
void remove();

}   // namespace dev_hooks
