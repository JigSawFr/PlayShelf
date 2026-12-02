// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/logs_flow.hpp"

#include <chrono>
#include <ctime>

#include "action/log_settings_flow.hpp"
#include "bl_trace.h"
#include "util/log_config.hpp"
#include "util/session_log.hpp"

namespace logs_flow
{

namespace
{
// boreale-link's lines (net, tls, link, http, ntp, cache…) go to the journal
// as the app's own do.
void trace_to_journal(BlLogLevel level, const char* module, const char* text)
{
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now().time_since_epoch())
                        .count();
    session_log::add((std::time_t)(ms / 1000), (int)(ms % 1000), bl_log_level_char(level), module ? module : "app",
                     text ? text : "");
}
}   // namespace

void apply()
{
    log_settings_flow::apply();
    // The same threshold as the kit's lines: Info at least, so a crash report
    // keeps its context, Debug or Verbose when the file wants them.
    bl_trace_set(trace_to_journal);
    bl_trace_level_set((BlLogLevel)log_config::logger_level(session_log::config()));
}

}   // namespace logs_flow
