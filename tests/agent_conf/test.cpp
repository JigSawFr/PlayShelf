// link/agent_conf.cpp: the agent's time server written into agent.conf (the
// file made when it is missing, the other keys kept, nothing written when it
// already says the same, a bad name refused, a newer version's file left as it
// is).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>

#include "bl_agent_conf.h"
#include "check.h"
#include "link/agent_conf.hpp"
#include "temp_dir.hpp"
#include "util/paths.hpp"

namespace
{
std::string read()
{
    std::string text;
    paths::read_file(agent_conf::file(), text);
    return text;
}

BlAgentConf parsed()
{
    BlAgentConf a;
    bl_agent_conf_defaults(&a);
    const std::string text = read();
    bl_agent_conf_parse(&a, text.data(), text.size());
    return a;
}

void test_creates_the_file()
{
    bool changed = false;
    std::string error;
    CHECK(agent_conf::save_ntp("europe.pool.ntp.org", &changed, &error));
    CHECK(changed && error.empty());
    CHECK(std::string(parsed().ntp_server) == "europe.pool.ntp.org");
}

void test_same_server_writes_nothing()
{
    bool changed = true;
    CHECK(agent_conf::save_ntp("europe.pool.ntp.org", &changed));
    CHECK(!changed);
}

void test_other_keys_kept()
{
    BlAgentConf a = parsed();
    a.check_clock = !a.check_clock;
    const bool clock = a.check_clock;
    std::string text(1024, '\0');
    text.resize(bl_agent_conf_write(&a, &text[0], text.size()));
    CHECK(paths::atomic_write(agent_conf::file(), text));

    bool changed = false;
    CHECK(agent_conf::save_ntp("ntp.nict.jp", &changed));
    CHECK(changed);
    const BlAgentConf b = parsed();
    CHECK(std::string(b.ntp_server) == "ntp.nict.jp");
    CHECK(b.check_clock == clock);
}

void test_bad_name()
{
    const std::string before = read();
    bool changed = true;
    std::string error;
    CHECK(!agent_conf::save_ntp("not a host\nname", &changed, &error));
    CHECK(!changed && !error.empty());
    CHECK(read() == before);
}

void test_newer_version_left_alone()
{
    const std::string newer = "schema=999\nntp_server=pool.ntp.org\n";
    CHECK(paths::atomic_write(agent_conf::file(), newer));
    bool changed = true;
    std::string error;
    CHECK(!agent_conf::save_ntp("europe.pool.ntp.org", &changed, &error));
    CHECK(!changed && !error.empty());
    CHECK(read() == newer);
}
}   // namespace

int main()
{
    TempDir tmp("agent_conf", TempDir::Enter);   // paths::sd_root() is under the working directory on the host
    test_creates_the_file();
    test_same_server_writes_nothing();
    test_other_keys_kept();
    test_bad_name();
    test_newer_version_left_alone();
    CHECK(tmp.remove());
    return CHECK_DONE("agent.conf time server assertions passed");
}
