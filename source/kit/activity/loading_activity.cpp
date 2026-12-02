// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/loading_activity.hpp"

#include "util/klog.hpp"

using namespace aurore::literals;

LoadingActivity::~LoadingActivity()
{
    if (this->themed) aurore::Application::getThemeChangedEvent()->unsubscribe(this->theme_changed);
}

void LoadingActivity::onContentAvailable()
{
    klog::debug("ui", "loading screen opened, mode {}", this->mode == Mode::Closing ? "closing" : "starting");
    this->follow_theme();
    this->theme_changed = aurore::Application::getThemeChangedEvent()->subscribe([this](aurore::ThemeVariant) {
        this->follow_theme();
    });
    this->themed = true;
    if (this->mode == Mode::Closing) {
        this->step_text->setText("playshelf/loading/step_closing"_i18n);
        this->bar->setProgress(1.0f);
        return;
    }
    this->show(Step::Console);
}

void LoadingActivity::show(Step step)
{
    // How far the bar is while the step runs: the first screen showing is the
    // end. Its build (Today's first reading) is the longest part.
    float share = 0.0f;
    klog::debug("ui", "loading step {}", (int)step);
    switch (step) {
        case Step::Console:
            this->step_text->setText("playshelf/loading/step_console"_i18n);
            share = 0.15f;
            break;
        case Step::Settings:
            this->step_text->setText("playshelf/loading/step_settings"_i18n);
            share = 0.45f;
            break;
        case Step::Screen:
            this->step_text->setText("playshelf/loading/step_screen"_i18n);
            share = 0.8f;
            break;
    }
    if (!this->introStart) this->bar->setProgress(share);
}

void LoadingActivity::startIntro()
{
    klog::debug("ui", "loading intro started");
    this->introStart = aurore::getCPUTimeUsec();
    this->bar->fillOver(1.0f, INTRO_US);
    // The anchor holds the focus while this screen is the top one.
    for (aurore::ControllerButton button : { aurore::BUTTON_A, aurore::BUTTON_B })
        this->anchor->registerAction("", button, [this](aurore::View*) {
            klog::info("ui", "loading intro skipped");
            this->skipped = true;
            return true;
        }, true);
}

void LoadingActivity::follow_theme()
{
    // On a light background (the light theme's cool white), the wordmark and
    // the bar in its inks, so the screen does not flash navy before the
    // first one (the icon keeps its tile); else the brand's, as the store
    // banner. The background and the texts are the theme's (XML); with a
    // theme's background picture the screen has no fill of its own, so that
    // the picture shows behind it as behind the other screens.
    if (aurore::Theme::getBackground(aurore::Application::getThemeVariant()).hasImage())
        this->root->setBackgroundColor(nvgRGBA(0, 0, 0, 0));
    else
        this->root->setThemeColor("backgroundColor", "aurore/background");
    const NVGcolor bg = aurore::Application::getTheme()["aurore/background"];
    klog::verbose("ui", "loading screen follows the theme");
    const bool light = 0.2126f * bg.r + 0.7152f * bg.g + 0.0722f * bg.b > 0.5f;
    this->bar->setBrand(!light);
    if (this->light_wordmark == light) return;
    this->light_wordmark = light;
    this->wordmark->setImageFromRes(light ? "img/wordmark-light.png" : "img/wordmark.png");
}

bool LoadingActivity::inIntro() const
{
    return this->introStart && !this->skipped && aurore::getCPUTimeUsec() - this->introStart < INTRO_US;
}
