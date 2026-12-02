// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/screen_flow.hpp"

#include <atomic>

#include <aurore.hpp>

#include "app.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace
{
std::atomic<bool> s_active{ false };   // downloads running

void apply()
{
    aurore::ScreenRestOptions options;
    options.idleSeconds = config::get().screen_off_minutes * 60;
    options.warnSeconds = 10;
    klog::debug("screen", "rest policy: idle {} s, warning {} s, downloads active {}", options.idleSeconds,
                options.warnSeconds,
                s_active.load());
    // Never dark while the app is in the background (HOME pressed).
    options.allowed = []() { return s_active.load() && app::in_focus(); };
    options.onWarning = []() {
        klog::info("screen", "panel about to go dark");
        ui::notify("playshelf/downloads/screen_off_warning"_i18n);
    };
    aurore::Application::setScreenRest(std::move(options));
}
}   // namespace

namespace screen_flow
{
void active(bool on)
{
    // Setting the options turns the panel back on and restarts the idle clock: only when this changes.
    const bool was = s_active.exchange(on);
    klog::debug("screen", "downloads active {} -> {}", was, on);
    if (was != on) apply();
}

void changed()
{
    klog::debug("screen", "settings changed: idle {} min", config::get().screen_off_minutes);
    apply();
}

void stop()
{
    klog::info("screen", "rest policy removed, panel back on");
    s_active = false;
    aurore::Application::setScreenRest({});   // the panel back on
}
}   // namespace screen_flow
