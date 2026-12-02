// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/peers.hpp"

#include "library/catalog.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
namespace
{
class Collect final : public lantern::DiscoveryHandler
{
  public:
    explicit Collect(const std::string& uid_) : uid(uid_) {}

    std::vector<PeerAddress> found;

    // Servers are not asked for here.
    bool on_server(const lantern::DiscoveredServer&) override { return true; }

    bool on_peer(const lantern::DiscoveredPeer& p) override
    {
        if (!p.reply || p.reply->port == 0 || p.reply->port > 65535 || !lantern::peer_serves(*p.reply, uid)) {
            klog::verbose("peer", "discovery: a peer ignored (no reply, bad port, or not serving this server)");
            return true;
        }
        PeerAddress a;
        a.uid  = std::string(p.reply->uid);
        a.name = library::display_text(std::string(p.reply->name), 128);
        a.host = std::string(p.endpoint.host);
        a.base = std::string(p.endpoint.base);
        a.port = (uint16_t)p.endpoint.port;
        a.tls  = p.endpoint.tls;
        if (a.uid.empty() || a.host.empty()) return true;
        for (const PeerAddress& old : found)
            if (old.uid == a.uid) return true;
        klog::verbose("peer", "discovery: peer #{} found on port {}", found.size() + 1, a.port);
        found.push_back(std::move(a));
        return found.size() < PEERS_MAX;
    }

  private:
    std::string uid;
};
}   // namespace

std::vector<PeerAddress> find_peers(lantern::UdpSocket& socket, const std::string& server_uid, std::string_view directed)
{
    Collect                   collect(server_uid);
    lantern::DiscoveryOptions options;
    options.address = "255.255.255.255";
    options.peers   = true;
    klog::debug("peer", "discovery: broadcast");
    (void)lantern::discover(socket, options, collect);
    if (collect.found.empty() && !directed.empty() && directed != options.address) {
        klog::debug("peer", "discovery: nothing on the global broadcast, trying the directed one");
        options.address = directed;
        (void)lantern::discover(socket, options, collect);
    }
    klog::debug("peer", "discovery: {} peers found", collect.found.size());
    return std::move(collect.found);
}

}   // namespace lantern_app
