// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/peer_flow.hpp"

#include <memory>
#include <mutex>

#include <aurore.hpp>

#include "action/library_flow.hpp"
#include "lantern_app/peer_book.hpp"
#include "lantern_app/peers.hpp"
#include "lantern_app/peer_service.hpp"
#include "lantern_app/system.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace peer_flow
{

namespace
{
std::mutex                                    s_lock;
lantern_app::PeerBook                         s_book;
bool                                          s_loaded = false;
lantern_app::SystemClock                      s_clock;
std::unique_ptr<lantern_app::PeerResponder>   s_responder;
std::unique_ptr<lantern_app::PeerServer>      s_server;

std::string book_file() { return paths::data_dir() + "/peers.json"; }

void load_locked()
{
    if (s_loaded) return;
    s_loaded = true;
    s_book.load(book_file());
    klog::debug("peer", "book loaded from {}: {} servers known, {} files held, newer build: {}", book_file(),
                s_book.servers().size(), s_book.held().size(), s_book.newer);
}

void save_locked()
{
    if (s_book.newer) {
        klog::warn("peer", "peers.json is from a newer build, not written");
        return;
    }
    if (!s_book.save(book_file())) {
        aurore::Logger::warning("peers.json could not be written");
        klog::warn("peer", "peers.json could not be written");
    } else {
        klog::verbose("peer", "peers.json saved ({} files held)", s_book.held().size());
    }
}

void stop_locked()
{
    if (s_server || s_responder) klog::info("peer", "sharing stopped");
    s_server.reset();
    s_responder.reset();
}

// The server runs on the book as it is now, or not at all.
void rebuild_locked()
{
    stop_locked();
    if (!config::get().share_files || s_book.newer) {
        klog::debug("peer", "sharing off (share_files={}, newer book={})", config::get().share_files, s_book.newer);
        return;
    }
    if (s_book.uid().empty()) {
        uint8_t bytes[16] = {};
        lantern_app::SystemRandom random;
        if (!random.fill(std::span<uint8_t>(bytes, 16))) {
            klog::warn("peer", "no random bytes for a new identity, sharing not started");
            return;
        }
        klog::info("peer", "new peer identity made");
        s_book.set_uid(lantern_app::uuid_from(bytes));
        save_locked();
    }
    s_responder = std::make_unique<lantern_app::PeerResponder>(s_book, paths::sd_root(), "PlayShelf", s_clock);
    s_responder->set_enabled(true);
    s_server = std::make_unique<lantern_app::PeerServer>(*s_responder, lantern::discovery_port, lantern_app::PEER_PORT);
    const std::string why = s_server->start();
    if (!why.empty()) {
        aurore::Logger::warning("sharing files: {}", why);
        klog::warn("peer", "sharing could not start: {}", why);
        stop_locked();
    } else {
        klog::info("peer", "sharing started ({} files held, {} servers known)", s_book.held().size(), s_book.servers().size());
    }
}
}   // namespace

void apply()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    klog::debug("peer", "apply: share_files={}", config::get().share_files);
    load_locked();
    rebuild_locked();
}

void shutdown()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    klog::debug("peer", "shutdown");
    stop_locked();
}

void note_server(const std::string& server_uid, const std::string& key_hex)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    const auto it = s_book.servers().find(server_uid);
    if (it != s_book.servers().end() && it->second == key_hex) {
        klog::verbose("peer", "note_server: key already known");
        return;
    }
    klog::debug("peer", "note_server: {} key, {} servers known", it == s_book.servers().end() ? "new" : "changed",
                s_book.servers().size());
    s_book.set_server(server_uid, key_hex);
    save_locked();
    if (s_server) rebuild_locked();
}

void hold(const std::string& sha256_hex, uint64_t size, const std::string& sd_path)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    klog::debug("peer", "hold: {} ({} bytes), sha256 {}", sd_path, size, sha256_hex);
    s_book.hold({sha256_hex, size, sd_path});
    save_locked();
    if (s_server) rebuild_locked();
}

size_t held_count()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    return s_book.held().size();
}

void count_nearby(std::function<void(size_t)> done)
{
    std::string uid;
    for (const library::Server& sv : library::load_servers())
        if (!sv.uid.empty()) {
            uid = sv.uid;
            break;
        }
    if (uid.empty()) {
        klog::debug("peer", "count_nearby: no paired server, 0");
        done(0);
        return;
    }
    ui::in_background("peers nearby", [uid, done]() {
        const size_t n = lantern_app::peers_of(uid).size();
        klog::debug("peer", "count_nearby: {} peers", n);
        aurore::sync([n, done]() { done(n); });
    });
}

void release(const std::vector<std::string>& sd_paths)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    const size_t before = s_book.held().size();
    for (const std::string& p : sd_paths) s_book.release(p);
    if (s_book.held().size() == before) {
        klog::debug("peer", "release: {} path(s), none was held", sd_paths.size());
        return;
    }
    klog::debug("peer", "release: {} path(s), {} -> {} files held", sd_paths.size(), before, s_book.held().size());
    save_locked();
    if (s_server) rebuild_locked();
}

}   // namespace peer_flow
