// action/journal_logic: the session file's lines as records, a message of
// several lines kept whole, and the screen's filters.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/journal_logic.hpp"
#include "check.h"

using namespace journal_logic;

namespace
{
const char* FILE_TEXT =
    "=== PlayShelf session ===\n"
    "started : 2026-12-02 14:25:00\n"
    "\n"
    "14:25:31.042 W net link lost\n"
    "14:25:31.100 I app start-up: ready\n"
    "14:25:31.200 D net GET host/path -> 200 in 41 ms\n"
    "14:25:31.300 V net 1024 byte(s) read\n"
    "14:25:32.000 E task failed: first\n"
    "    second line\n"
    "=== end: exit ===\n";

void test_parse()
{
    Line l;
    CHECK(parse("14:25:31.042 W net link lost", &l));
    CHECK(l.time == "14:25:31.042" && l.level == 'W' && l.module == "net" && l.text == "link lost");
    CHECK(parse("00:00:00.000 V ui", &l) && l.module == "ui" && l.text.empty());
    CHECK(parse("14:25:31.042 I - hello", &l) && l.module == "app" && l.text == "hello");
    // Not lines.
    CHECK(!parse("", &l));
    CHECK(!parse("=== end: exit ===", &l));
    CHECK(!parse("14:25:31 I net old format", &l));
    CHECK(!parse("14:25:31.042 X net unknown level", &l));
    CHECK(!parse("14:25:3x.042 I net bad", &l));
    CHECK(!parse("    continued", &l));
}

void test_read()
{
    const auto lines = read(FILE_TEXT);
    CHECK(lines.size() == 5);
    CHECK(lines[4].level == 'E' && lines[4].module == "task" && lines[4].text == "failed: first\nsecond line");
    // The end of a file: its first line may be cut.
    CHECK(read("1:31.042 W net cut\n14:25:31.100 I app ok\n").size() == 1);
    CHECK(read("").empty());
    // A continuation with nothing before it is dropped.
    CHECK(read("    orphan\n").empty());
    CHECK(read("14:25:31.042 I app a\r\n").size() == 1);
}

void test_filter()
{
    const auto lines = read(FILE_TEXT);
    CHECK(filter(lines, 4, "", 100).size() == 5);
    CHECK(filter(lines, 2, "", 100).size() == 3);   // E, W, I
    CHECK(filter(lines, 0, "", 100).size() == 1 && filter(lines, 0, "", 100)[0].level == 'E');
    CHECK(filter(lines, 4, "net", 100).size() == 3);
    CHECK(filter(lines, 4, "nothing", 100).empty());
    // The newest ones, still in order.
    const auto last = filter(lines, 4, "", 2);
    CHECK(last.size() == 2 && last[0].level == 'V' && last[1].level == 'E');
    CHECK(filter(lines, 4, "", 0).empty());
    CHECK(filter(lines, 2, "net", 100).size() == 1);
}

void test_modules()
{
    const auto m = modules(read(FILE_TEXT));
    CHECK(m == (std::vector<std::string>{ "app", "net", "task" }));
    CHECK(modules({}).empty());
    CHECK(rank('E') == 0 && rank('V') == 4 && rank('?') == 2);
}
}   // namespace

int main()
{
    test_parse();
    test_read();
    test_filter();
    test_modules();
    CHECK_DONE("journal_logic");
}
