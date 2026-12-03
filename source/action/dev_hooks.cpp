// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/dev_hooks.hpp"

#include <aurore.hpp>
#include <aurore/core/inspector.hpp>
#include <aurore/core/profiler.hpp>
#include <format>
#include <string>

#include "action/download_flow.hpp"
#include "action/notices.hpp"
#include "download/queue.hpp"

namespace dev_hooks
{

namespace
{
aurore::HookToken s_queue, s_running, s_bell, s_panel;

size_t count_of(download::State state)
{
    size_t n = 0;
    for (const download::Job& job : download_flow::jobs())
        if (job.state == state) ++n;
    return n;
}

// The panel's text, one line each (the panel asks for 4).
std::string line(int index)
{
    const auto live = download_flow::live();
    switch (index) {
        case 0:
            return std::format("queue: {} to do, {} waiting, {} paused, {} failed", download::pending(download_flow::jobs()),
                               count_of(download::State::Waiting), count_of(download::State::Paused),
                               count_of(download::State::Failed));
        case 1:
            return live.id.empty() ? std::string("running: none")
                                   : std::format("running: {} of {} bytes, {:.0f} B/s", live.done, live.total, live.speed);
        case 2:
            return std::format("bell: {} to do, {} to read, {} on the other homebrews", notices::action_count(),
                               notices::info_count(), notices::others_count());
        default:
            return std::string();
    }
}
}   // namespace

void install()
{
    s_queue = aurore::Profiler::addCounter("downloads to do",
                                          [] { return (double)download::pending(download_flow::jobs()); });
    s_running = aurore::Profiler::addCounter("download speed", [] { return download_flow::live().speed / 1048576.0; }, "MB/s");
    s_bell = aurore::Profiler::addCounter("bell entries", [] { return (double)notices::action_count(); });
    s_panel = aurore::Inspector::addPanel("PlayShelf", { 3 }, [](const aurore::Inspector::PanelContext& c) {
        nvgFillColor(c.vg, nvgRGB(226, 229, 236));
        for (int i = 0; i < 3; ++i) nvgText(c.vg, c.x, c.y + 15.0f * (float)i, line(i).c_str(), nullptr);
    });
    aurore::Logger::debug("dev tools: 3 counters and the PlayShelf panel plugged in");
}

void remove()
{
    s_panel.reset();
    s_bell.reset();
    s_running.reset();
    s_queue.reset();
    aurore::Logger::debug("dev tools: counters and panel unplugged");
}

}   // namespace dev_hooks
