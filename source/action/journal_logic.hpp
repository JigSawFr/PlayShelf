// journal_logic — what the Journal screen shows of this run's session file
// (util/session_log): the lines of the file as records (time, level, module,
// text), a message of several lines kept whole, and the filters of the screen
// (a level, a module, the newest N). A line of the older format (no
// module) reads as the "app" module; what is not a line (the header, the
// "=== end" line) is left out.
// Plain C++ so the host tests can run it (tests/journal_logic).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

namespace journal_logic
{

struct Line
{
    std::string time;     // "14:25:31.042"
    char        level = 'I';   // E, W, I, D or V
    std::string module;   // "net"
    std::string text;
};

// 0 (E) to 4 (V); 2 (Info) for any other letter.
int rank(char level);

// One line as the file holds it ("14:25:31.042 W net link lost"); false for
// what is not one.
bool parse(const std::string& raw, Line* out);

// The records of a file's text, in order; a line indented by four spaces
// continues the one before it (its text, after a line break). When the text
// is a file's end, its first line may be cut: it is dropped when it does not
// parse.
std::vector<Line> read(const std::string& text);

// Of `lines`: those of level `max_level` (0-4) or less whose module is
// `module` ("" for all), the newest `last` of them.
std::vector<Line> filter(const std::vector<Line>& lines, int max_level, const std::string& module, size_t last);

// The modules of `lines`, sorted, each once.
std::vector<std::string> modules(const std::vector<Line>& lines);

}   // namespace journal_logic
