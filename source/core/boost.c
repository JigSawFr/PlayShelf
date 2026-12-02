// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "core/boost.h"

#include <switch.h>

#include "bl_trace.h"

void core_cpu_boost(bool on)
{
    const Result rc = appletSetCpuBoostMode(on ? ApmCpuBoostMode_FastLoad : ApmCpuBoostMode_Normal);
    BL_TRACE(BL_LOG_DEBUG, "core", "cpu boost %s rc=0x%08X", on ? "fast-load" : "normal", (unsigned)rc);
    if (R_FAILED(rc)) BL_TRACE(BL_LOG_WARN, "core", "cpu boost change refused: 0x%08X", (unsigned)rc);
}
