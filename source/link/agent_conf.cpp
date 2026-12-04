// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "link/agent_conf.hpp"

#include "bl_agent_conf.h"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace agent_conf
{
std::string file()
{
    std::string root = paths::sd_root();
    if (root.empty() || root.back() != '/') root += '/';
    return root + BL_AGENT_CONF_FILE;
}

bool save_ntp(const std::string& host, bool* changed, std::string* error)
{
    if (changed) *changed = false;
    const std::string path = file();
    BlAgentConf a;
    bl_agent_conf_defaults(&a);
    std::string text;
    if (paths::read_file(path, text)) {
        bl_agent_conf_parse(&a, text.data(), text.size());
        klog::verbose("agent_conf", "read {} ({} bytes)", path, text.size());
    } else {
        klog::debug("agent_conf", "{} not there: the agent's defaults", path);
    }
    if (!bl_agent_conf_may_write(&a)) {
        klog::warn("agent_conf", "{} written by a newer version: left as it is", path);
        if (error) *error = "agent.conf left as it is: written by a newer version";
        return false;
    }
    if (host == a.ntp_server) {
        klog::verbose("agent_conf", "ntp_server already {}", host);
        return true;
    }
    klog::debug("agent_conf", "ntp_server {} -> {}", a.ntp_server, host);
    if (!bl_agent_conf_set_ntp_server(&a, host.c_str())) {
        klog::warn("agent_conf", "not a valid server name: {}", host);
        if (error) *error = "not a valid server name";
        return false;
    }
    text.assign(1024, '\0');
    const size_t n = bl_agent_conf_write(&a, &text[0], text.size());
    if (n == 0) {
        klog::error("agent_conf", "the settings do not fit in {} bytes", text.size());
        if (error) *error = "the settings do not fit";
        return false;
    }
    text.resize(n);
    paths::ensure_dir(path.substr(0, path.rfind('/')));
    if (!paths::atomic_write(path, text, error)) {
        klog::error("agent_conf", "write of {} failed: {}", path, error ? *error : std::string("?"));
        return false;
    }
    klog::info("agent_conf", "{}: ntp_server set to {} ({} bytes)", path, host, n);
    if (changed) *changed = true;
    return true;
}
}   // namespace agent_conf
