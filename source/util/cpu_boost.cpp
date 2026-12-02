// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/cpu_boost.hpp"

#include <mutex>

#include "core/boost.h"
#include "util/klog.hpp"

namespace cpu_boost
{
namespace
{
std::mutex s_mutex;
int        s_count = 0;
}   // namespace

void acquire()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_count++ == 0) {
        core_cpu_boost(true);
        klog::debug("boost", "cpu boost on (1 holder)");
    } else {
        klog::verbose("boost", "cpu boost held by {}", s_count);
    }
}

void release()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_count == 0) {   // more releases than acquires: ignored
        klog::warn("boost", "release without a holder, ignored");
        return;
    }
    if (--s_count == 0) {
        core_cpu_boost(false);
        klog::debug("boost", "cpu boost off (no holder left)");
    } else {
        klog::verbose("boost", "cpu boost still held by {}", s_count);
    }
}

void release_all()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_count == 0) return;
    klog::debug("boost", "cpu boost off, {} holders dropped", s_count);
    s_count = 0;
    core_cpu_boost(false);
}

int holders()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_count;
}
}   // namespace cpu_boost
