// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/notices.hpp"

#include <ctime>
#include <map>
#include <memory>

#include <aurore.hpp>
#include <aurore/core/timer.hpp>

#include "action/shared_bell_logic.hpp"
#include "app.hpp"
#include "ui/app_hooks.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"

namespace notices
{

namespace
{
notice_logic::Store                          s_store;
std::map<std::string, Entry>                 s_actions;   // each entry's button, by id
Listeners                                    s_listeners;
bool                                         s_newer = false;   // notices_read.txt is a newer build's: never written over

std::string read_file_path()
{
    return paths::data_dir() + "/notices_read.txt";
}

bool s_published = false;   // publish() ran: the bell is written at each change from then on
int  s_others = 0;           // the other homebrews' notices to do or failed, as last read
std::unique_ptr<aurore::RepeatingTimer> s_others_timer;   // their count read again every minute

// `text` to `file` off the UI thread, made there from what is on the SD
// card (`make`: "" when nothing changed).
void write_shared(const char* what, const std::string& file, std::function<std::string(const std::string&)> make)
{
    ui::write_later(what, [file, make]() {
        std::string before;
        paths::read_file(file, before);
        const std::string text = make(before);
        if (text.empty()) {
            klog::verbose("notices", "shared file {}: unchanged ({} bytes before)", file, before.size());
            return;
        }
        std::string why = "cannot make its folder";
        if (!paths::ensure_dir(file.substr(0, file.rfind('/'))) || !paths::atomic_write(file, text, &why)) {
            aurore::Logger::warning("{} not saved: {}", file, why);
            klog::warn("notices", "shared file {} not saved: {}", file, why);
        } else {
            klog::debug("notices", "shared file {} written: {} -> {} bytes", file, before.size(), text.size());
        }
    }, file);
}

// The bell as the other Boréale homebrews read it (action/shared_bell_logic).
void write_shared_bell()
{
    std::vector<shared_bell_logic::Entry> entries;
    for (const notice_logic::Item& i : s_store.visible())
        entries.push_back({ i.id, i.level == Level::Action, i.title, i.detail, notice_logic::route_of(i.id) });
    const std::string lang = aurore::Application::getLocale(), nro = app::self_path();
    klog::debug("notices", "shared bell: {} visible notice(s), locale {}", entries.size(), lang);
    write_shared("shared bell", shared_bell_logic::file(paths::sd_root()), [entries, lang, nro](const std::string& before) {
        return shared_bell_logic::text(entries, lang, nro, before, (int64_t)std::time(nullptr));
    });
}

void tell()
{
    klog::verbose("notices", "changed: {} action, {} info, published={}", s_store.action_count(), s_store.info_count(),
                  s_published);
    if (s_published) write_shared_bell();
    s_listeners.notify();
}

// What was put away, written off the UI thread.
void save_read()
{
    if (s_newer) {
        klog::warn("notices", "read keys not saved: the file is from a newer build");
        return;
    }
    klog::debug("notices", "save: read keys queued");
    ui::save_later("notices", read_file_path(), notice_logic::keys_text(s_store.read_keys()));
}
}   // namespace

void start()
{
    std::string text;
    if (paths::read_file(read_file_path(), text)) {
        s_newer = notice_logic::keys_newer(text);
        if (s_newer) aurore::Logger::warning("notices: {} is from a newer PlayShelf, left as it is", read_file_path());
        s_store.set_read(notice_logic::keys_of(text));
        klog::debug("notices", "start: read keys loaded from {} bytes (newer build: {})", text.size(), s_newer);
    } else {
        klog::debug("notices", "start: no read keys file");
    }

    ui::app_hooks::Hooks& a = ui::app_hooks::get();
    a.notice_set = [](const std::string& id, const std::string& title, const std::string& body, const std::string& button,
                      std::function<void()> action, bool action_needed) {
        set("kit." + id, action_needed ? Level::Action : Level::Info, title, body, action ? button : "", std::move(action));
    };
    a.notice_clear = [](const std::string& id) { clear("kit." + id); };
}

void set(const std::string& id, Level level, const std::string& title, const std::string& detail,
         const std::string& action_label, std::function<void()> action)
{
    s_actions[id] = Entry{ {}, action_label, std::move(action) };
    const bool changed = s_store.set(id, level, title, detail);
    klog::debug("notices", "set '{}': {}, {}", id, level == Level::Action ? "action" : "info",
                changed ? "new or changed" : "unchanged");
    if (changed) tell();
}

void clear(const std::string& id)
{
    s_actions.erase(id);
    const bool changed = s_store.clear(id);
    klog::debug("notices", "clear '{}': {}", id, changed ? "removed" : "was not there");
    if (changed) tell();
}

void dismiss(const std::string& id)
{
    if (!s_store.dismiss(id)) {
        klog::debug("notices", "dismiss '{}': nothing to dismiss", id);
        return;
    }
    klog::info("notices", "dismissed '{}'", id);
    save_read();
    tell();
}

void dismiss_all()
{
    bool any = false;
    for (const notice_logic::Item& i : s_store.visible())
        if (i.level == Level::Info) any |= s_store.dismiss(i.id);
    klog::info("notices", "dismiss all info notices: {}", any ? "done" : "none to dismiss");
    if (!any) return;
    save_read();
    tell();
}

std::vector<Entry> list()
{
    std::vector<Entry> out;
    for (const notice_logic::Item& i : s_store.visible()) {
        Entry e;
        e.item = i;
        auto it = s_actions.find(i.id);
        if (it != s_actions.end()) {
            e.action_label = it->second.action_label;
            e.action = it->second.action;
        }
        out.push_back(std::move(e));
    }
    return out;
}

int action_count()
{
    return s_store.action_count();
}

int info_count()
{
    return s_store.info_count();
}

int others_count()
{
    return s_others;
}

void count_others()
{
    int count = 0;
    if (config::get().notices_others)
        for (const auto& other : shared_bell_logic::others(paths::sd_root(), aurore::Application::getLocale(),
                                                           (int64_t)std::time(nullptr)))
            for (const auto& n : other.notices) count += n.attention;
    klog::verbose("notices", "others: {} needing attention (was {}, enabled={})", count, s_others,
                  config::get().notices_others);
    if (count == s_others) return;
    klog::debug("notices", "others: attention count {} -> {}", s_others, count);
    s_others = count;
    s_listeners.notify();   // the bell's number: PlayShelf's own file is not written again
}

void publish()
{
    s_published = true;
    klog::info("notices", "publishing the bell and registry for the other Boreale apps (others polled every 60 s)");
    count_others();
    s_others_timer = std::make_unique<aurore::RepeatingTimer>();
    s_others_timer->setPeriod(60 * 1000);
    s_others_timer->setCallback([]() {
        if (app::in_focus()) count_others();
    });
    s_others_timer->start();
    write_registry();
    write_shared_bell();
}

void write_registry()
{
    if (!s_published) return;
    const std::string version = app::version(), nro = app::self_path();
    const int         publish = config::get().link_publish ? 1 : 0;
    klog::debug("notices", "registry: version {}, link_publish {}", version, publish);
    write_shared("Boréale registry", shared_bell_logic::app_file(paths::sd_root()),
                 [version, nro, publish](const std::string& before) {
                     return shared_bell_logic::app_text(version, nro, before, publish);
                 });
}

int listen(std::function<void()> fn)
{
    return s_listeners.listen(std::move(fn));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

}   // namespace notices
