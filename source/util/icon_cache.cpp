// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/icon_cache.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <system_error>
#include <vector>

#include "util/klog.hpp"

namespace icon_cache
{

size_t prune_dir(const std::string& dir, size_t max_bytes)
{
    namespace fs = std::filesystem;
    const auto t0 = std::chrono::steady_clock::now();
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
    if (total <= max_bytes) {
        klog::debug("icons", "cache within limit: {} files, {} of {} bytes, {} ms", files.size(), (unsigned long long)total, max_bytes,
                    (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        return 0;
    }
    std::sort(files.begin(), files.end(), [](const File& a, const File& b) { return a.when < b.when; });
    size_t gone = 0;
    for (const File& f : files) {
        if (total <= max_bytes) break;
        std::error_code re;
        if (fs::remove(f.path, re) && !re) {
            total -= f.size;
            gone++;
            klog::verbose("icons", "cache pruned: {} bytes freed", (unsigned long long)f.size);
        } else {
            klog::warn("icons", "cache: a file could not be removed ({})", re.message());
        }
    }
    klog::info("icons", "cache pruned: {} of {} files removed, {} bytes left (limit {}), {} ms", gone, files.size(),
               (unsigned long long)total, max_bytes, (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    return gone;
}

}   // namespace icon_cache
