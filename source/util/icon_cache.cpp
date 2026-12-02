// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/icon_cache.hpp"

#include <algorithm>
#include <filesystem>
#include <system_error>
#include <vector>

namespace icon_cache
{

size_t prune_dir(const std::string& dir, size_t max_bytes)
{
    namespace fs = std::filesystem;
    struct File
    {
        fs::path               path;
        fs::file_time_type     when;
        uintmax_t              size;
    };
    std::vector<File> files;
    uintmax_t         total = 0;
    std::error_code   ec;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        std::error_code fe;
        if (!e.is_regular_file(fe) || fe) continue;
        const uintmax_t size = e.file_size(fe);
        const auto      when = e.last_write_time(fe);
        if (fe) continue;
        files.push_back({ e.path(), when, size });
        total += size;
    }
    if (total <= max_bytes) return 0;
    std::sort(files.begin(), files.end(), [](const File& a, const File& b) { return a.when < b.when; });
    size_t gone = 0;
    for (const File& f : files) {
        if (total <= max_bytes) break;
        std::error_code re;
        if (fs::remove(f.path, re) && !re) {
            total -= f.size;
            gone++;
        }
    }
    return gone;
}

}   // namespace icon_cache
