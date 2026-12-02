// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/journal_logic.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

namespace journal_logic
{

int rank(char level)
{
    switch (level) {
    case 'E': return 0;
    case 'W': return 1;
    case 'I': return 2;
    case 'D': return 3;
    case 'V': return 4;
    default: return 2;
    }
}

namespace
{
bool digits(const std::string& s, size_t from, size_t count)
{
    if (from + count > s.size()) return false;
    for (size_t i = from; i < from + count; i++)
        if (!std::isdigit((unsigned char)s[i])) return false;
    return true;
}
}   // namespace

bool parse(const std::string& raw, Line* out)
{
    // "HH:MM:SS.mmm L module text": 12 characters of time, a space, the level.
    if (raw.size() < 14 || !digits(raw, 0, 2) || raw[2] != ':' || !digits(raw, 3, 2) || raw[5] != ':' ||
        !digits(raw, 6, 2) || raw[8] != '.' || !digits(raw, 9, 3) || raw[12] != ' ')
        return false;
    const char level = raw[13];
    if (level != 'E' && level != 'W' && level != 'I' && level != 'D' && level != 'V') return false;
    Line l;
    l.time = raw.substr(0, 12);
    l.level = level;
    size_t at = raw.find_first_not_of(' ', 14);
    if (at != std::string::npos) {
        const size_t end = raw.find(' ', at);
        l.module = raw.substr(at, end == std::string::npos ? std::string::npos : end - at);
        if (end != std::string::npos) {
            const size_t t = raw.find_first_not_of(' ', end);
            if (t != std::string::npos) l.text = raw.substr(t);
        }
    }
    if (l.module.empty() || l.module == "-") l.module = "app";
    *out = std::move(l);
    return true;
}

std::vector<Line> read(const std::string& text)
{
    std::vector<Line> lines;
    std::istringstream in(text);
    std::string raw;
    while (std::getline(in, raw)) {
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        Line l;
        if (parse(raw, &l)) {
            lines.push_back(std::move(l));
        } else if (raw.starts_with("    ") && !lines.empty()) {
            lines.back().text += "\n" + raw.substr(4);
        }
    }
    return lines;
}

std::vector<Line> filter(const std::vector<Line>& lines, int max_level, const std::string& module, size_t last)
{
    std::vector<Line> out;
    for (auto it = lines.rbegin(); it != lines.rend() && out.size() < last; ++it) {
        if (rank(it->level) > max_level) continue;
        if (!module.empty() && it->module != module) continue;
        out.push_back(*it);
    }
    std::reverse(out.begin(), out.end());
    return out;
}

std::vector<std::string> modules(const std::vector<Line>& lines)
{
    std::set<std::string> seen;
    for (const Line& l : lines) seen.insert(l.module);
    return { seen.begin(), seen.end() };
}

}   // namespace journal_logic
