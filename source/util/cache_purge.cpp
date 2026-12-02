// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/cache_purge.hpp"

#include <chrono>
#include <filesystem>

namespace cache_purge
{

size_t purge(const std::string& dir, const std::string& suffix, time_t max_age, time_t now)
{
    namespace fs = std::filesystem;
    size_t      gone = 0;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e;
        if (!it->is_regular_file(e) || e) continue;
        const std::string name = it->path().filename().string();
        if (name.size() < suffix.size() || name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
        const auto mtime = it->last_write_time(e);
        if (e) continue;
        // file_time_type to time_t, without C++20's clock_cast (not on every toolchain).
        const auto sys = std::chrono::system_clock::now() + (mtime - fs::file_time_type::clock::now());
        const time_t t = std::chrono::system_clock::to_time_t(std::chrono::time_point_cast<std::chrono::system_clock::duration>(sys));
        if (now - t >= max_age && fs::remove(it->path(), e) && !e) gone++;
    }
    return gone;
}

}   // namespace cache_purge
