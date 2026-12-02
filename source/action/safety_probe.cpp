// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/safety_probe.hpp"

#include "util/klog.hpp"

#ifdef __SWITCH__
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <switch.h>
#endif

namespace safety_probe
{

safety_logic::Probe run()
{
    safety_logic::Probe probe;
    klog::debug("safety", "probe: start");
#ifdef __SWITCH__
    // Atmosphere's configuration item that says the emuMMC type (0: none, the real memory).
    const Result spl_rc = splInitialize();
    if (R_SUCCEEDED(spl_rc)) {
        u64          type = 0;
        const Result cfg_rc = splGetConfig(static_cast<SplConfigItem>(65007), &type);
        klog::debug("safety", "emuMMC type {} (splGetConfig rc 0x{:08X})", (unsigned long long)type, (unsigned)cfg_rc);
        if (R_SUCCEEDED(cfg_rc)) probe.emummc = type != 0 ? safety_logic::Answer::Yes : safety_logic::Answer::No;
        splExit();
    } else {
        klog::warn("safety", "splInitialize failed (rc 0x{:08X}), emuMMC unknown", (unsigned)spl_rc);
    }
    // A few names the console asks for.
    static const char* const names[] = {"conntest.nintendowifi.net", "ctest.cdn.nintendo.net", "atum.hac.lp1.d4c.nintendo.net",
                                        "sun.hac.lp1.d4c.nintendo.net"};
    std::vector<std::vector<safety_logic::Address>> answers;
    for (const char* name : names) {
        std::vector<safety_logic::Address> addresses;
        addrinfo                           hints{};
        hints.ai_family = AF_INET;
        addrinfo* found = nullptr;
        const int gai = getaddrinfo(name, nullptr, &hints, &found);
        klog::verbose("safety", "getaddrinfo {} -> {}", name, gai);
        if (gai == 0 && found) {
            for (const addrinfo* r = found; r; r = r->ai_next) {
                const auto* in = reinterpret_cast<const sockaddr_in*>(r->ai_addr);
                const auto* ip = reinterpret_cast<const unsigned char*>(&in->sin_addr.s_addr);
                addresses.push_back({ip[0], ip[1], ip[2], ip[3]});
            }
            freeaddrinfo(found);
        }
        klog::debug("safety", "{}: {} address(es)", name, addresses.size());
        answers.push_back(std::move(addresses));
    }
    probe.nintendo_blocked = safety_logic::nintendo_blocked(answers);
#endif
    klog::info("safety", "probe done: emummc {}, nintendo blocked {} (0 unknown/1 yes/2 no by enum order)", (int)probe.emummc,
               (int)probe.nintendo_blocked);
    return probe;
}

}   // namespace safety_probe
