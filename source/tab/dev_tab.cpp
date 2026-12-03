// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/dev_tab.hpp"

#include <aurore/cadran/ui/cadran_list.hpp>

#include "action/compress_flow.hpp"
#include "action/install_flow.hpp"
#include "app.hpp"
#include "core/sysinfo.h"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/perf.hpp"

using namespace aurore::literals;

namespace
{
// What PlayShelf does its own way in boreale-kit's developer lines.
dev_rows::Hooks dev_hooks()
{
    dev_rows::Hooks h;
    h.set_dev_mode = [](bool on) { app::set_dev_mode(on, true); };
    h.set_read_only = [](bool on) { app::set_read_only(on); };
    // The screen is only for developer mode: back to About.
    h.dev_mode_off = []() { aurore::sync([]() { aurore::Application::popActivity(); }); };
    return h;
}
}   // namespace

DevTab::DevTab()
    : TabBase("xml/tab/dev.xml", false), rows(dev_hooks())
{
    klog::debug("dev", "developer tab built");
    // System: how PlayShelf was launched and where it keeps its files (readings, not switches).
    auto* system = new aurore::Header();
    system->setTitle("playshelf/tools/section_system"_i18n);
    system->setMarginBottom(8);
    column->addView(system);
    const auto reading = [this](const std::string& title) {
        auto* cell = new aurore::DetailCell();
        cell->setText(title);
        cell->setFocusable(false);
        column->addView(cell);
        return cell;
    };
    build_id = reading("playshelf/tools/build"_i18n);
    build_id->setId("dv_build_id");
    launch = reading("playshelf/tools/mode"_i18n);
    launch->setId("dv_launch");
    data   = reading("playshelf/tools/data"_i18n);
    data->setId("dv_data");
    // boreale-kit's lines: the modes, the reports, the measures, the build; the first line of
    // the modes and of the build open a block of their own.
    const auto apart = [this](const std::function<void()>& add) {
        const size_t first = column->getChildren().size();
        add();
        if (first < column->getChildren().size()) column->getChildren()[first]->setMarginTop(24);
    };
    apart([this]() { rows.add_modes(column); });
    rows.add_reports(column);
    rows.add_measures(column);
    apart([this]() { rows.add_build(column); });

    // What only PlayShelf has.
    auto* installing = new aurore::Header();
    installing->setTitle("playshelf/dev/section_install"_i18n);
    installing->setMarginTop(24);
    installing->setMarginBottom(8);
    column->addView(installing);
    // Raised while an install or a compression runs.
    cpu_boost = new aurore::BooleanCell();
    cpu_boost->setId("dv_cpu_boost");
    cpu_boost->init("playshelf/dev/cpu_boost"_i18n, config::get().cpu_boost, [](bool on) {
        klog::info("dev", "cpu_boost: {} -> {}", config::get().cpu_boost, on);
        config::get().cpu_boost = on;
        ui::save_config();
    });
    column->addView(cpu_boost);
    auto* install = new aurore::DetailCell();
    install->setId("dv_install");
    install->setText("playshelf/install/from_url"_i18n);
    install->registerClickAction([](aurore::View*) {
        klog::info("dev", "A: install from a URL");
        install_flow::from_url();
        return true;
    });
    column->addView(install);
    auto* compress = new aurore::DetailCell();
    compress->setId("dv_compress");
    compress->setText("playshelf/compress/title"_i18n);
    compress->registerClickAction([](aurore::View*) {
        klog::info("dev", "A: compress an installed game");
        compress_flow::open();
        return true;
    });
    column->addView(compress);

    cadran::List list(this, true);
    // What the console runs and where PlayShelf keeps its files, as readings
    // (tiles like the Console screen's) rather than right-aligned values.
    if (aurore::Box* tiles = list.tiles({ { "dv_build_id", "info" }, { "dv_launch", "gamepad" }, { "dv_data", "folder" } }, false))
        tiles->setMarginBottom(20);
    std::vector<std::pair<const char*, const char*>> icons = { { "dv_cpu_boost", "bolt" }, { "dv_install", "save" },
                                                                { "dv_compress", "save" } };
    for (const auto& i : dev_rows::ICONS) icons.emplace_back(i.id, i.icon);
    list.apply(icons);
}

void DevTab::refresh()
{
    perf::Timed timed("Developer refresh");   // the diagnostic report's timings
    // How PlayShelf was opened and where it keeps its files.
    SysInfo si;
    sysinfo_get(&si);
    launch->setDetailText(si.applet_mode ? "playshelf/tools/mode_applet"_i18n : "playshelf/tools/mode_app"_i18n);
    data->setDetailText(paths::data_dir());
    std::string build_text = app::commit().empty() ? app::version() : app::version() + " · " + app::commit();
    if (app::release_pr() > 0)   // a build of the release pull request is not the release
        build_text += " · " + aurore::getStr("playshelf/tools/release_candidate", std::to_string(app::release_pr()));
    build_id->setDetailText(build_text);
    cpu_boost->setOn(config::get().cpu_boost, false);
    rows.refresh();
}
