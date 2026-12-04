// agent_conf — PlayShelf's share of the agent's own settings
// (sd:/config/boreale/agent.conf, boreale-link's bl_agent_conf): the time
// server the agent compares the clock against. The file is shared with the
// other Boréale homebrews and the agent: one key is changed, the others are
// kept as they were, and a file written by a newer version is left alone.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

namespace agent_conf
{
// sd:/config/boreale/agent.conf.
std::string file();

// The agent's time server made `host` (ui::app_hooks::save_agent_ntp): written
// only when the file says something else. False, with `error`, when the name
// is not valid, the settings do not fit, a newer version wrote the file or it
// could not be written; `changed` tells whether the file was rewritten.
bool save_ntp(const std::string& host, bool* changed = nullptr, std::string* error = nullptr);
}   // namespace agent_conf
