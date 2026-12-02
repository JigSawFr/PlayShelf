// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/install_flow.hpp"
#include "kit_text.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <format>
#include <aurore.hpp>
#include <map>
#include <memory>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>

#include "action/rebuilt.hpp"
#include "install/console_core.hpp"
#include "install/http_source.hpp"
#include "install/installer.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/cpu_boost.hpp"
#include "util/klog.hpp"
#include "util/title_id.hpp"

using namespace aurore::literals;

namespace install_flow
{
namespace
{
std::string s_last_url = "https://";

std::string mb_text(uint64_t bytes)
{
    std::string text = std::format("{:.1f}", (double)bytes / (1024.0 * 1024.0));
    const size_t dot = text.find('.');
    if (dot != std::string::npos) text.replace(dot, 1, kit_text::str("games/decimal_mark"));
    return text;
}

// The dialog of an install: what is under way, the package, a bar and
// "3,2 of 4,7 MB", and Cancel (B too), updated from the install's thread
// at most once a percent (through aurore::sync). Cancel sets the flag the
// install checks between pieces and closes the dialog at once; nothing
// touches it after it closed.
class Progress
{
  public:
    explicit Progress(const std::string& name)
    {
        this->body = cadran::progress_body("playshelf/install/preparing"_i18n, name);
        this->button = new aurore::Button();
        this->button->setText("hints/cancel"_i18n);
        cadran::style_button(this->button);
        this->button->setWidth(260);
        this->button->setMarginTop(28);
        this->button->setAlignSelf(aurore::AlignSelf::CENTER);
        this->button->registerClickAction([this](aurore::View*) {
            this->cancel();
            return true;
        });
        this->body.box->addView(this->button);
        this->dialog = new aurore::Dialog(this->body.box);
        this->dialog->setCancelable(false);
        this->dialog->getAppletFrame()->registerAction(
            "hints/cancel"_i18n, aurore::BUTTON_B, [this](aurore::View*) {
                this->cancel();
                return true;
            },
            false, false, aurore::SOUND_BACK);
        this->body.show(0.0f, "");
        this->dialog->open();
    }

    // From the install's thread.
    void written(uint64_t done, uint64_t total)
    {
        const int now = total ? (int)std::min<uint64_t>(100, done * 100 / total) : 0;
        if (now == this->percent.exchange(now)) return;
        klog::verbose("install", "progress {}% ({} / {} byte(s))", now, done, total);
        aurore::sync([this, done, total]() { this->show(done, total); });
    }

    // The next package: its name, and "2 of 3" before it (empty: one only).
    void package(const std::string& name, const std::string& count)
    {
        if (!this->dialog) return;
        this->step = count;
        this->body.heading->setText(this->with_step("playshelf/install/preparing"_i18n));
        this->body.title->setText(name);
        this->body.show(0.0f, "");
    }
    // From the install's thread, before each package: its percent from 0.
    void restart() { this->percent = -1; }

    const std::atomic<bool>* cancel_flag() const { return &this->cancelled; }
    bool                     was_cancelled() const { return this->cancelled.load(); }

    void close()
    {
        if (this->dialog) this->dialog->close();
        this->dialog = nullptr;
    }

  private:
    std::atomic<int>  percent{-1};
    std::atomic<bool> cancelled{false};
    aurore::Dialog*     dialog = nullptr;
    aurore::Button*     button = nullptr;
    cadran::Progress  body;
    std::string       step;

    std::string with_step(const std::string& heading) const
    {
        return this->step.empty() ? heading : heading + " · " + this->step;
    }

    void cancel()
    {
        if (!this->dialog) return;
        klog::info("install", "cancel asked from the dialog");
        this->cancelled = true;
        this->close();
    }

    void show(uint64_t done, uint64_t total)
    {
        if (!this->dialog) return;
        this->body.heading->setText(this->with_step("playshelf/install/installing"_i18n));
        const float part = total ? std::min(1.0f, (float)done / (float)total) : 1.0f;
        this->body.show(part, kit_text::str("dev_build/downloaded_mb", mb_text(done), mb_text(total)));
    }
};

// The package's name, from its address: what follows the last "/".
std::string name_of(const std::string& url)
{
    const size_t slash = url.find_last_of('/');
    std::string  name = slash == std::string::npos ? url : url.substr(slash + 1);
    const size_t query = name.find('?');
    if (query != std::string::npos) name.resize(query);
    return name.empty() ? url : name;
}

struct Outcome
{
    bool        ok = false;
    bool        unsigned_content = false;   // stopped by SignaturePolicy::Require
    bool        compressed_content = false; // ... at a content stored compressed (a rebuilt game)
    std::map<uint64_t, bool> programs;      // the program NCAs written, by base game: true for a rebuilt one
    std::string why;
    std::string titles;    // "0100…0000, 0100…0800"
    uint64_t    written = 0;
};

Outcome install_one(const Package& p, install::SignaturePolicy policy, Progress& progress)
{
    using namespace install;
    Outcome    out;
    const auto t_start = std::chrono::steady_clock::now();
    klog::debug("install", "install_one: {}, {} header(s), pinned {}, policy {}", klog::url_label(p.url),
                p.headers.size(),
                !p.pin.empty(), policy == SignaturePolicy::Require ? "require" : "off");
    HttpSource src(p.url, p.headers, progress.cancel_flag(), p.pin);
    if (const Done opened = src.open(); !opened) {
        klog::warn("install", "source not opened: {}", opened.error());
        out.why = opened.error();
        return out;
    }
    klog::debug("install", "source opened: {} byte(s)", src.size());
    const auto pkg = package_open(src);
    if (!pkg) {
        klog::warn("install", "package not opened: {}", pkg.error());
        out.why = pkg.error();
        return out;
    }
    CoreConsole console(CoreStorage_Sd);
    if (!console.ok()) {
        klog::warn("install", "console storage not available: {}", console.error());
        out.why = console.error();
        return out;
    }
    const auto keys = core_keys();
    if (!keys) {
        klog::warn("install", "keys not available: {}", keys.error());
        out.why = keys.error();
        return out;
    }
    InstallCallbacks cb;
    cb.cancel = progress.cancel_flag();
    cb.progress = [&progress](uint64_t done, uint64_t total, const std::string&) { progress.written(done, total); };
    Installer inst(src, *pkg, console, *keys, InstallOptions{policy, false}, cb);
    if (const Done prepared = inst.prepare(); !prepared) {
        klog::warn("install", "install not prepared: {}", prepared.error());
        out.why = prepared.error();
        return out;
    }
    for (const TitlePlan& t : inst.plan())
        out.titles += (out.titles.empty() ? "" : ", ") + title_id::text(t.meta.title_id);
    klog::debug("install", "plan: {} title(s) [{}], {} byte(s) to write", inst.plan().size(), out.titles,
                inst.bytes_to_write());
    progress.written(0, inst.bytes_to_write());
    cpu_boost::Guard boost(config::get().cpu_boost);
    const Done ran = inst.run();
    out.ok = ran.has_value();
    if (!ran) out.why = ran.error();
    out.unsigned_content = !out.ok && out.why.contains("not signed by Nintendo");
    out.compressed_content = out.unsigned_content && inst.stopped_at_compressed();
    if (out.ok) out.programs = inst.programs();
    out.written = inst.bytes_to_write();
    klog::debug("install", "install_one {}: {} byte(s), {} ms", out.ok ? "ok" : out.why, out.written,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
    if (out.unsigned_content) klog::info("install", "stopped at content not signed by Nintendo (compressed {})",
                                         out.compressed_content);
    return out;
}

// packages[first…] in one dialog, `policy` for each.
void run(const std::vector<Package>& packages, size_t first, install::SignaturePolicy policy, const std::function<void()>& after)
{
    if (first >= packages.size()) {
        klog::debug("install", "run: nothing to install (first {} of {})", first, packages.size());
        return;
    }
    const size_t count = packages.size();
    klog::info("install", "installing {} package(s), from {}, policy {}", count - first, first + 1,
               policy == install::SignaturePolicy::Require ? "require" : "off");
    auto         progress = std::make_shared<Progress>(packages[first].name);
    ui::in_background("install", [packages, first, count, policy, progress, after]() {
        size_t   i = first;
        Outcome  o;
        uint64_t written = 0;
        std::map<uint64_t, bool> programs;
        for (; i < count; i++) {
            const std::string name = packages[i].name;
            klog::info("install", "package {}/{} starts", i + 1, count);
            const std::string step = count > 1 ? aurore::getStr("playshelf/install/step", i + 1, count) : "";
            aurore::sync([progress, name, step]() { progress->package(name, step); });
            progress->restart();
            o = install_one(packages[i], policy, *progress);
            if (!o.ok) break;
            written += o.written;
            klog::debug("install", "package {}/{} done: {} byte(s), {} program(s)", i + 1, count, o.written,
                        o.programs.size());
            programs.insert(o.programs.begin(), o.programs.end());
            aurore::Logger::info("install: {} installed ({} bytes)", name, o.written);
        }
        aurore::sync([packages, first, i, count, o, written, programs, progress, after]() {
            const bool cancelled = progress->was_cancelled();
            progress->close();
            klog::debug("install", "batch ended at {}/{}: cancelled {}, ok {}", i, count, cancelled, o.ok);
            if (i >= count) {
                klog::info("install", "all {} package(s) installed, {} byte(s)", count - first, written);
                rebuilt::note(programs);
                if (count == 1) ui::info(aurore::getStr("playshelf/install/done", packages[0].name, o.titles, mb_text(written)));
                else ui::info(aurore::getStr("playshelf/install/done_many", count, mb_text(written)));
            } else if (cancelled) {
                klog::info("install", "install cancelled at package {}/{}", i + 1, count);
                ui::notify("playshelf/install/cancelled"_i18n);
            } else if (o.unsigned_content) {
                klog::info("install", "package {}/{}: asking to go on without a Nintendo signature", i + 1, count);
                // A content stored compressed and not signed by Nintendo is a game rebuilt
                // for the console's own compression: the body says what that costs.
                ui::confirm(o.compressed_content ? aurore::getStr("playshelf/install/rebuilt_body", o.why)
                                                 : aurore::getStr("playshelf/install/unsigned_body", o.why),
                            "playshelf/install/unsigned_confirm"_i18n,
                            [packages, i, after]() { run(packages, i, install::SignaturePolicy::Off, after); });
            } else {
                klog::error("install", "package {}/{} failed: {}", i + 1, count, o.why);
                aurore::Logger::warning("install: {} failed: {}", packages[i].name, o.why);
                ui::error(aurore::getStr("playshelf/install/failed", packages[i].name), o.why);
            }
            if (i > first && after) after();   // one installed at least
        });
    });
}
}   // namespace

void from_url()
{
    klog::debug("install", "from_url asked");
    if (ui::refuse_read_only()) {
        klog::info("install", "from_url refused: read-only mode");
        return;
    }
    ui::prompt_text("playshelf/install/url_header"_i18n, s_last_url, 1024, [](const std::string& url) {
        if (!url.starts_with("https://") || url.size() <= 8) {
            klog::warn("install", "address refused: not https ({} char(s))", url.size());
            ui::error("playshelf/install/https_only"_i18n);
            return;
        }
        s_last_url = url;
        klog::info("install", "install from an address: {}", klog::url_label(url));
        run({ Package{ name_of(url), url, {}, "" } }, 0, install::SignaturePolicy::Require, nullptr);
    });
}

void install(const std::vector<Package>& packages, const std::function<void()>& after)
{
    klog::debug("install", "install asked: {} package(s)", packages.size());
    if (ui::refuse_read_only()) {
        klog::info("install", "install refused: read-only mode");
        return;
    }
    run(packages, 0, install::SignaturePolicy::Require, after);
}

}   // namespace install_flow
