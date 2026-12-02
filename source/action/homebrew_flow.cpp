// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/homebrew_flow.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <vector>

#include <aurore.hpp>

#include "action/library_flow.hpp"
#include "action/peer_flow.hpp"
#include "lantern_app/delta.hpp"
#include "lantern_app/package.hpp"
#include "lantern_app/platform.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace homebrew_flow
{

namespace
{
std::shared_ptr<const Loaded> s_loaded;
homebrew::Book                s_book;
bool                          s_book_read = false;
bool                          s_loading = false, s_busy = false;
std::string                   s_origin;   // where the last install's package came from

std::function<void()>         s_changed;
// Asked while a read ran: told with that read's answer, one server or another.
std::vector<std::function<void(std::shared_ptr<const Loaded>, std::string)>> s_waiting;

void changed()
{
    if (s_changed) s_changed();
}

std::string book_file() { return paths::data_dir() + "/homebrew.json"; }
std::string package_file() { return paths::data_dir() + "/homebrew.pkg"; }
std::string staging_dir() { return paths::data_dir() + "/homebrew-staging"; }

void read_book()
{
    if (s_book_read) return;
    s_book_read = true;
    const bool ok = s_book.load(book_file());
    klog::debug("homebrew", "book read from {}: {}", book_file(), ok ? "ok" : "absent or unreadable");
}
}   // namespace

std::shared_ptr<const Loaded> loaded() { return s_loaded; }

const homebrew::Book& book()
{
    read_book();
    return s_book;
}

bool busy() { return s_busy; }

void on_change(std::function<void()> fn) { s_changed = std::move(fn); }

size_t updates_count()
{
    if (!s_loaded) return 0;
    size_t n = 0;
    for (const auto& item : s_loaded->list.items) n += standing(item) == Standing::Update;
    return n;
}

void preload()
{
    // Startup, nothing installing: clear what a cut install left behind.
    static bool swept = false;
    if (!swept && !s_busy) {
        swept = true;
        klog::debug("homebrew", "startup sweep of leftovers");
        homebrew::sweep_leftovers(book(), paths::sd_root(), staging_dir(), package_file());
    }
    if (s_loaded) {
        klog::verbose("homebrew", "preload: already loaded");
        return;
    }
    for (const library::Server& s : library::load_servers())
        if (!s.uid.empty()) {
            klog::debug("homebrew", "preload: reading the catalogue of a paired server");
            load(s, [](std::shared_ptr<const Loaded>, std::string) {});
            return;
        }
}

Standing standing(const lantern_app::HomebrewItem& item)
{
    const homebrew::Record* r = book().find(std::string(item.entry.id));
    if (!r) return Standing::New;
    return r->pending || item.entry.build > r->build ? Standing::Update : Standing::Installed;
}

void load(const library::Server& server, const std::function<void(std::shared_ptr<const Loaded>, std::string)>& done)
{
    if (s_loading) {
        s_waiting.push_back(done);
        klog::debug("homebrew", "load: a read is under way, {} waiting", s_waiting.size());
        return;
    }
    s_loading = true;
    klog::info("homebrew", "catalogue read starts");
    ui::in_background("homebrew", [server, done]() {
        const auto t_start = std::chrono::steady_clock::now();
        lantern_app::Platform platform;
        auto                  data = std::make_shared<Loaded>();
        data->server = server;
        std::string why;
        auto        c = lantern_app::connect(server, platform.env(), platform.store());
        if (c.status != lantern_app::Status::Ok) {
            why = c.why.empty() ? "not paired" : c.why;
            klog::warn("homebrew", "server not connected: {}", why);
        } else {
            // The server's grant key, for serving its files to peers (SPEC.md 19.4).
            const std::string server_uid = c.uid, grant_key = c.grant_key;
            aurore::sync([server_uid, grant_key]() { if (!grant_key.empty()) peer_flow::note_server(server_uid, grant_key); });
            why = lantern_app::fetch_homebrew(*c.client, platform.env().platform, c.endpoint, "", data->list);
        }
        klog::debug("homebrew", "catalogue fetched in {} ms: {} item(s), {}",
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count(),
                    data->list.items.size(), why.empty() ? "ok" : why);
        aurore::sync([data, why, done]() {
            s_loading = false;
            if (why.empty()) klog::info("homebrew", "catalogue read: {} item(s)", data->list.items.size());
            else klog::warn("homebrew", "catalogue read failed: {}", why);
            if (why.empty()) s_loaded = data;
            const std::shared_ptr<const Loaded> got = why.empty() ? data : nullptr;
            done(got, why);
            auto waiting = std::move(s_waiting);
            s_waiting.clear();
            klog::debug("homebrew", "{} waiting caller(s) told", waiting.size());
            for (const auto& w : waiting) w(got, why);
            changed();
        });
    });
}

const std::string& origin()
{
    return s_origin;
}

void install(const std::shared_ptr<const Loaded>& data, size_t index, const std::function<void(std::string)>& done)
{
    if (s_busy || !data || index >= data->list.items.size()) {
        klog::warn("homebrew", "install refused: busy {}, data {}, index {}", s_busy, data != nullptr, index);
        return;
    }
    read_book();
    s_busy = true;
    const lantern_app::HomebrewItem item = data->list.items[index];
    const library::Server           server = data->server;
    const homebrew::Record*         old = s_book.find(std::string(item.entry.id));
    const std::optional<homebrew::Record> old_copy = old ? std::optional<homebrew::Record>(*old) : std::nullopt;

    klog::info("homebrew", "install of {} starts (build {}, {} byte(s), {})", std::string(item.entry.id),
               item.entry.build, item.size,
               old_copy ? "an update" : "new");
    // The paths that need consent are asked on the screen first.
    std::vector<std::string> asks;
    if (const auto package = lantern::pick_package(item.entry, ""))
        if (const auto plan = lantern::plan_install(item.entry, **package))
            for (const auto& f : plan->files)
                if (f.needs_consent) asks.emplace_back(f.path);
    klog::debug("homebrew", "{} path(s) need consent", asks.size());
    const auto go = [item, server, old_copy, done]() {
        ui::in_background("homebrew install", [item, server, old_copy, done]() {
            const auto t_start = std::chrono::steady_clock::now();
            lantern_app::Platform platform;
            lantern_app::PackageRequest request;
            request.url = item.url;
            request.size = item.size;
            request.sha256 = lantern::to_hex((*lantern::pick_package(item.entry, ""))->sha256).data();
            request.sha256.resize(64);
            request.peers = lantern_app::peers_of(server.uid);
            std::remove(package_file().c_str());
            std::string why;
            // An update of a single file reads the chunks the old copy
            // already holds (SPEC.md 22.3) and asks for the rest.
            lantern_app::DeltaResult got;
            const auto package = lantern::pick_package(item.entry, "");
            std::vector<std::string> seeds;
            if (old_copy && package && !(*package)->path.empty() && (*package)->chunks) {
                const std::string path((*package)->path);
                for (const std::string& f : old_copy->files)
                    if (f == path) seeds.push_back(paths::sd_root() + path);
            }
            klog::debug("homebrew", "{} seed file(s) for a delta, {} peer(s)", seeds.size(), request.peers.size());
            if (!seeds.empty()) {
                const auto& ch = *(*package)->chunks;
                std::string sha(lantern::to_hex(ch.sha256).data(), 64);
                got = lantern_app::fetch_package_delta(platform, server, request, item.chunks_url, ch.size, sha, seeds,
                                                       package_file(), nullptr, nullptr);
            } else {
                static_cast<lantern_app::PackageResult&>(got) =
                    lantern_app::fetch_package(platform, server, request, package_file(), nullptr, nullptr);
            }
            // What the transfer says of where the package came from.
            const std::string from_peer = got.from_peer;
            const uint64_t    taken_here = got.from_seeds, read_remote = got.from_ranges;
            const bool        was_delta = !got.whole && got.from_seeds > 0;
            klog::debug("homebrew", "package fetched: {}, whole {}, {} byte(s) from seeds, {} from ranges, peer {}",
                        got.ok ? "ok" : got.why, got.whole, got.from_seeds, got.from_ranges, from_peer.empty() ? "none" : "yes");
            homebrew::Outcome out;
            if (!got.ok) why = got.why;
            else {
                out = homebrew::install(item.entry, package_file(), paths::sd_root(), staging_dir(),
                                        old_copy ? &*old_copy : nullptr, [](const std::vector<std::string>&) { return true; },
                                        [uid = server.uid](const homebrew::Record& pending) {
                                            // The book on disk only: the screen's copy changes when it ends.
                                            homebrew::Book b;
                                            (void)b.load(book_file());   // unreadable: started afresh, as the end does
                                            if (b.newer) return true;
                                            homebrew::Record r = pending;
                                            r.server_uid = uid;
                                            b.put(r);
                                            return b.save(book_file());
                                        });
                if (!out.ok) why = out.why;
                klog::debug("homebrew", "files written: {}", out.ok ? "ok" : out.why);
            }
            std::remove(package_file().c_str());
            klog::debug("homebrew", "install took {} ms",
                        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
            // A single file written whole, whose size and SHA-256 were checked,
            // is one the console can give to its peers.
            std::string held_sha, held_path;
            uint64_t    held_size = 0;
            if (const auto held = lantern::pick_package(item.entry, ""); why.empty() && held && !(*held)->path.empty()) {
                held_sha  = std::string(lantern::to_hex((*held)->sha256).data(), 64);
                held_path = std::string((*held)->path);
                held_size = (*held)->size;
            }
            aurore::sync([out, why, done, uid = server.uid, held_sha, held_path, held_size, from_peer, taken_here, read_remote,
                          was_delta]() {
                s_busy = false;
                if (why.empty()) klog::info("homebrew", "install done");
                else klog::error("homebrew", "install failed: {}", why);
                s_origin.clear();
                if (why.empty() && !from_peer.empty()) s_origin = aurore::getStr("playshelf/homebrew/origin_peer", from_peer);
                else if (why.empty() && was_delta)
                    s_origin = aurore::getStr("playshelf/homebrew/origin_delta", library_flow::size_text(read_remote),
                                              library_flow::size_text(taken_here + read_remote));
                if (why.empty()) {
                    homebrew::Record record = out.record;
                    record.server_uid = uid;
                    s_book.put(record);
                    if (!s_book.newer) s_book.save(book_file());
                    klog::debug("homebrew", "book saved: {}, held for peers {}", !s_book.newer, !held_sha.empty());
                    if (!held_sha.empty()) peer_flow::hold(held_sha, held_size, held_path);
                }
                done(why);
                changed();
            });
        });
    };
    if (asks.empty()) {
        go();
        return;
    }
    std::string body = aurore::getStr("playshelf/homebrew/consent_body", item.name);
    for (const std::string& p : asks) body += "\n" + p;
    ui::confirm(body, "playshelf/homebrew/consent_yes"_i18n, go, [done]() {
        klog::info("homebrew", "install declined at the consent");
        s_busy = false;   // declined: nothing was done
        done(DECLINED);
    });
}

std::string remove(const std::string& id)
{
    read_book();
    const homebrew::Record* r = s_book.find(id);
    if (!r) {
        klog::debug("homebrew", "remove: {} not in the book", id);
        return {};
    }
    klog::info("homebrew", "remove {}: {} file(s)", id, r->files.size());
    const homebrew::Record copy = *r;
    peer_flow::release(copy.files);
    const auto left = homebrew::uninstall(copy, paths::sd_root());
    s_book.erase(id);
    changed();
    klog::debug("homebrew", "remove: {} file(s) could not be removed", left.size());
    if (!s_book.newer && !s_book.save(book_file())) {
        klog::warn("homebrew", "remove: book not written");
        return "homebrew.json could not be written";
    }
    return left.empty() ? std::string() : "some files could not be removed";
}

void check_data(const lantern_app::HomebrewItem& item, const std::function<void(lantern_app::PortData)>& done)
{
    const lantern::Homebrew entry = item.entry;
    klog::debug("homebrew", "port data check asked for {}", std::string(entry.id));
    ui::in_background("port data", [entry, done]() {
        const lantern_app::PortData data = lantern_app::check_port_data(entry, paths::sd_root());
        klog::debug("homebrew", "port data of {} checked", std::string(entry.id));
        aurore::sync([data, done]() { done(data); });
    });
}

}   // namespace homebrew_flow
