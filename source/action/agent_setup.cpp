// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/agent_setup.hpp"

#include <aurore.hpp>
#include <string>

#include "action/agent_manage_flow.hpp"
#include "action/link_flow.hpp"
#include "core/sim_env.h"
#include "util/klog.hpp"

namespace agent_setup
{

namespace
{
// The romfs folder holding the agent (cmake/bundle_sysmodules.cmake); the
// desktop build reads PLAYSHELF_SIM_BUNDLED instead, to try an update.
std::string bundle_dir()
{
#ifndef __SWITCH__
    if (const char* sim = sim_env("PLAYSHELF_SIM_BUNDLED")) {
        klog::debug("agent", "bundle dir from PLAYSHELF_SIM_BUNDLED: {}", sim);
        return sim;
    }
#endif
    klog::verbose("agent", "bundle dir: {}", std::string(AURORE_ASSET("sysmodules")));
    return AURORE_ASSET("sysmodules");
}
}   // namespace

void install()
{
    klog::debug("agent", "install: hooks wired to the agent manager");
    auto& h = agent_manage_flow::hooks();
    h.bundle_dir = bundle_dir;
    h.hold = [](bool on) {
        klog::debug("agent", "hook hold({})", on);
        link_flow::hold(on);
    };
    // The turns of link_flow look for the agent again by themselves.
    h.link_back = []() {
        klog::debug("agent", "hook link_back");
        link_flow::hold(false);
    };
}

}   // namespace agent_setup
