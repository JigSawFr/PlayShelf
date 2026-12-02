// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "activity/init_error_activity.hpp"

#include <format>

#include "app.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

void InitErrorActivity::onContentAvailable()
{
    // No Help & diagnostics here to send a report from.
    this->error_code->setText(ui::rc_text(app::init_result(), false));
    klog::error("ui", "init error screen shown: result 0x{:08X}", (unsigned)app::init_result());

    SysInfo si;
    sysinfo_get(&si);
    const std::string fw = ui::hos_text(si.hos_version);
    std::string ams = si.ams_valid ? std::format("{}.{}.{}", si.ams_major, si.ams_minor, si.ams_micro)
                                   : "playshelf/common/unavailable"_i18n;
    this->error_fw->setText(aurore::getStr("playshelf/init_error/firmware", fw, ams, ui::storage_short(si)));
    klog::debug("ui", "init error: firmware {}, atmosphere valid {}", fw, si.ams_valid);

    this->getContentView()->registerAction("hints/exit"_i18n, aurore::BUTTON_B, [](aurore::View*) {
        klog::info("ui", "B: quitting from the init error screen");
        aurore::Application::quit();
        return true;
    });
}
