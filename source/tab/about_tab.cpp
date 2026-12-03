// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/about_tab.hpp"

#include <aurore/cadran/ui/cadran_list.hpp>

#include "action/download_flow.hpp"
#include "activity/changelog_activity.hpp"
#include "app.hpp"
#include "kit_text.hpp"
#include "tab/boreale_tab.hpp"
#include "tab/dev_tab.hpp"
#include "tab/help_tab.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "util/update.hpp"
#include "view/made_in_france.hpp"

using namespace aurore::literals;

namespace
{
// What PlayShelf does its own way in boreale-kit's About lines.
about_rows::Hooks about_hooks()
{
    about_rows::Hooks h;
    h.tagline = "playshelf/cadran/about/tagline"_i18n;
    // The changes of the running version (the bundled CHANGELOG.md).
    h.open_notes = []() { aurore::Application::pushActivity(new ChangelogActivity()); };
    // With the newer release the last update check found, in amber.
    h.newer_status = [](bool* newer) {
        const auto& cfg = config::get();
        *newer = !cfg.update_latest.empty() && update::compare_versions(cfg.update_latest, app::version()) > 0;
        if (!*newer) return std::string();
        klog::verbose("about", "newer release known: {}", cfg.update_latest);
        return kit_text::str("about/version", aurore::getStr("playshelf/about/version_newer", app::version(), cfg.update_latest));
    };
    // A build of the release pull request says "RC #n" on the version line.
    h.release_pr = []() { return app::release_pr(); };
    h.turn_dev_mode_on = []() {
        app::set_dev_mode(true, true, "playshelf/dev/enabled"_i18n,
                          "playshelf/dev/enabled"_i18n + " " + kit_text::str("toast/config_err"));
    };
    h.open_help = []() { ui::open_screen(new HelpTab(), kit_text::str("prefs/help")); };
    h.open_dev = []() { ui::open_screen(new DevTab(), kit_text::str("dev/section")); };
    // Besides the kit's lines: what PlayShelf is built on.
    h.credits = { { "playshelf/about/credit_base"_i18n, "PlayGuard" } };
    return h;
}
}   // namespace

AboutTab::AboutTab()
    : TabBase("xml/tab/about.xml", false), list(this), about(about_hooks())
{
    klog::debug("about", "about tab built");
    // The card first, then the updates, Help, the family, the credits and Support.
    about.add_hero(column);
    updates = updates_rows::add(column, this->refresher());
    about.add_help(column);
    boreale = new aurore::DetailCell();
    boreale->setId("ab_boreale");
    boreale->setText("playshelf/about/boreale"_i18n);
    boreale->setMarginTop(24);
    boreale->registerClickAction([](aurore::View*) {
        klog::info("about", "A: Boreale family opened");
        ui::open_screen(new BorealeTab(), "playshelf/about/boreale"_i18n);
        return true;
    });
    column->addView(boreale);
    about.add_credits(column);
    about.add_support(column);
    auto* france = new MadeInFrance();
    france->setMarginTop(32);
    france->setMarginBottom(8);
    column->addView(france);

    std::vector<std::pair<const char*, const char*>> icons = { { "ab_boreale", "list" } };
    for (const auto& i : about_rows::ICONS) icons.emplace_back(i.id, i.icon);
    for (const auto& i : updates_rows::ICONS) icons.emplace_back(i.id, i.icon);
    this->list.apply(icons);
}

void AboutTab::refresh()
{
    perf::Timed timed("About refresh");   // the diagnostic report's timings
    klog::debug("about", "refresh: version {}, latest known \"{}\", last check \"{}\"", app::version(),
                config::get().update_latest, config::get().update_checked);
    boreale->setDetailText(ui::opens(BorealeTab::names()));
    about.refresh();
    updates_rows::refresh(updates);
    this->list.sync();
    download_flow::show_pill();
}

aurore::View* AboutTab::create()
{
    return new AboutTab();
}
