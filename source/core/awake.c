// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "core/awake.h"

#include <switch.h>

#include "bl_trace.h"

static bool s_on;
static bool s_saved_valid;
static bool s_saved;

void core_keep_awake(bool on)
{
    if (on == s_on) {
        BL_TRACE(BL_LOG_VERBOSE, "core", "keep-awake already %s", on ? "on" : "off");
        return;
    }
    if (on) {
        const Result rq = appletIsAutoSleepDisabled(&s_saved);
        s_saved_valid = R_SUCCEEDED(rq);
        const Result rs = appletSetAutoSleepDisabled(true);
        BL_TRACE(BL_LOG_DEBUG, "core", "keep-awake on: query rc=0x%08X saved=%d, set rc=0x%08X", (unsigned)rq,
                 (int)s_saved, (unsigned)rs);
        if (R_FAILED(rs)) BL_TRACE(BL_LOG_WARN, "core", "auto-sleep disable failed: 0x%08X", (unsigned)rs);
    } else {
        const Result rs = appletSetAutoSleepDisabled(s_saved_valid ? s_saved : false);
        BL_TRACE(BL_LOG_DEBUG, "core", "keep-awake off: restored=%d rc=0x%08X", (int)(s_saved_valid ? s_saved : false),
                 (unsigned)rs);
        if (R_FAILED(rs)) BL_TRACE(BL_LOG_WARN, "core", "auto-sleep restore failed: 0x%08X", (unsigned)rs);
    }
    s_on = on;
    BL_TRACE(BL_LOG_INFO, "core", "keep-awake %s", on ? "enabled" : "released");
}
