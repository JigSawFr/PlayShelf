// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/journal_activity.hpp"

#include <fstream>
#include <iterator>

#include <aurore/cadran/ui/cadran_kit.hpp>

#include "action/log_settings_flow.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/log_config.hpp"
#include "util/paths.hpp"
#include "util/session_log.hpp"

using namespace aurore::literals;
namespace kit = cadran::kit;

namespace
{
// The most lines drawn at once, and how much of the file's end is read.
constexpr size_t MAX_SHOWN = 300;
constexpr size_t MAX_READ = 128 * 1024;

std::string level_text(int rank)
{
    return aurore::getStr(std::string("playshelf/logs/level_values/") + config::LOG_LEVELS[rank]);
}

// A level's colour: red for an error, amber for a warning, the text's own for
// Info, quieter for Debug and Verbose.
const char* level_color(char level)
{
    switch (level) {
    case 'E': return "cadran/coral";
    case 'W': return "cadran/amber";
    case 'I': return "cadran/text";
    default: return "cadran/text3";
    }
}
}   // namespace

std::vector<journal_logic::Line> JournalActivity::read_session()
{
    session_log::flush();
    const std::string name = session_log::current_name();
    if (name.empty()) return {};
    std::ifstream in(paths::sessions_dir() + "/" + name, std::ios::binary | std::ios::ate);
    if (!in) return {};
    const std::streamoff size = in.tellg();
    const std::streamoff from = size > (std::streamoff)MAX_READ ? size - (std::streamoff)MAX_READ : 0;
    in.seekg(from);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    // The end of a file: its first line is cut.
    if (from > 0) {
        const size_t nl = text.find('\n');
        text = nl == std::string::npos ? "" : text.substr(nl + 1);
    }
    return journal_logic::read(text);
}

void JournalActivity::onContentAvailable()
{
    // A screen's margins, narrower than the other screens': the lines are long.
    root->setPadding(6, 40, 16, 40);
    this->lines = read_session();
    aurore::Logger::debug("journal: opened with {} line(s) of this run", this->lines.size());
    // Debug lines and below are there only while the journal keeps them.
    const std::string saved = log_settings_flow::level();
    this->level = saved == "verbose" ? 4 : saved == "debug" ? 3 : saved == "warn" ? 1 : saved == "error" ? 0 : 2;
    this->getContentView()->registerAction("playshelf/journal/level"_i18n, aurore::BUTTON_Y, [this](aurore::View*) {
        this->pick_level();
        return true;
    });
    this->getContentView()->registerAction("playshelf/journal/module"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
        this->pick_module();
        return true;
    });
    this->getContentView()->registerAction("hints/refresh"_i18n, aurore::BUTTON_RB, [this](aurore::View*) {
        this->lines = read_session();
        this->rebuild();
        return true;
    });
    this->rebuild();
}

void JournalActivity::pick_level()
{
    // Only the levels the journal can hold now: those Preferences offers.
    const auto offered = log_settings_flow::levels();
    std::vector<std::string> names;
    for (size_t i = 0; i < offered.size() && i < 5; i++) names.push_back(level_text((int)i));
    ui::pick("playshelf/journal/level"_i18n, names, std::min(this->level, (int)names.size() - 1), [this](int i) {
        this->level = i;
        this->rebuild();
    });
}

void JournalActivity::pick_module()
{
    std::vector<std::string> names{ "playshelf/journal/all_modules"_i18n };
    int selected = 0;
    for (const std::string& m : journal_logic::modules(this->lines)) {
        if (m == this->module) selected = (int)names.size();
        names.push_back(m);
    }
    ui::pick("playshelf/journal/module"_i18n, names, selected, [this, names](int i) {
        this->module = i == 0 ? "" : names[i];
        this->rebuild();
    });
}

// The lines of the level and module chosen, in a new box (the focus on its
// last line, which scrolls the list to the end), then the old box removed.
void JournalActivity::rebuild()
{
    const auto shown = journal_logic::filter(this->lines, this->level, this->module, MAX_SHOWN);
    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setAlignItems(aurore::AlignItems::STRETCH);
    aurore::View* last = nullptr;
    // The filter, over the lines: the level, the module and how many lines.
    std::string filter = level_text(this->level);
    if (!this->module.empty()) filter += " · " + this->module;
    filter += " · " + aurore::getStr("playshelf/journal/count", shown.size());
    auto* head = kit::label(filter, 16, "cadran/text2");
    head->setMarginBottom(6);
    box->addView(head);
    if (shown.empty()) {
        auto* none = kit::label("playshelf/journal/empty"_i18n, 20, "cadran/text3");
        none->setMarginTop(24);
        none->setSingleLine(false);
        none->setFocusable(true);
        none->setHideHighlight(true);
        box->addView(none);
        last = none;
    }
    for (const journal_logic::Line& l : shown) {
        auto* row = new aurore::Box(aurore::Axis::ROW);
        row->setAlignItems(aurore::AlignItems::FLEX_START);
        row->setMarginBottom(2);
        auto* time = kit::label(l.time + " " + l.level, 15, level_color(l.level));
        time->setWidth(150);
        time->setShrink(0.0f);
        time->setSingleLine(true);
        auto* module = kit::label(l.module, 15, "cadran/teal");
        module->setWidth(96);
        module->setShrink(0.0f);
        module->setSingleLine(true);
        auto* text = kit::label(l.text, 15, level_color(l.level));
        text->setSingleLine(false);
        text->setGrow(1.0f);
        row->addView(time);
        row->addView(module);
        row->addView(text);
        row->setFocusable(true);
        row->setHideHighlight(true);
        box->addView(row);
        last = row;
    }
    root->addView(box);
    if (last) aurore::Application::giveFocus(last);
    if (this->content) root->removeView(this->content);
    this->content = box;
}
