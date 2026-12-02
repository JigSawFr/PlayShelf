// util/icon_cache: the LRU of decoded pictures (entry and byte bounds, the
// least recently used goes first, a read renews, a value too heavy is not
// kept) and the size bound of the icon folder (the oldest files go first,
// nothing under the bound, a missing folder).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

#include "check.h"
#include "util/icon_cache.hpp"

namespace
{
namespace fs = std::filesystem;
using Lru = icon_cache::Lru<int>;

std::shared_ptr<const int> v(int n) { return std::make_shared<const int>(n); }

void test_entries()
{
    Lru lru(2, 1000);
    lru.put("a", v(1), 10);
    lru.put("b", v(2), 10);
    CHECK(lru.get("a") && *lru.get("a") == 1);   // a renewed: b is the oldest
    lru.put("c", v(3), 10);
    CHECK(lru.size() == 2);
    CHECK(!lru.get("b"));
    CHECK(lru.get("a") && lru.get("c"));
}

void test_bytes()
{
    Lru lru(10, 100);
    lru.put("a", v(1), 60);
    lru.put("b", v(2), 30);
    CHECK(lru.bytes() == 90);
    lru.put("c", v(3), 30);   // 120 > 100: a, the oldest, goes
    CHECK(!lru.get("a") && lru.get("b") && lru.get("c"));
    CHECK(lru.bytes() == 60);
    lru.put("huge", v(4), 101);   // heavier than the whole budget: not kept
    CHECK(!lru.get("huge") && lru.bytes() == 60);
    lru.put("b", v(5), 10);   // replaced, its weight too
    CHECK(*lru.get("b") == 5 && lru.bytes() == 40 && lru.size() == 2);
    lru.put("none", nullptr, 1);
    CHECK(lru.size() == 2);
    lru.clear();
    CHECK(lru.size() == 0 && lru.bytes() == 0 && !lru.get("b"));
}

void put_file(const fs::path& p, size_t size, int age_seconds)
{
    std::ofstream(p, std::ios::binary) << std::string(size, 'x');
    fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::seconds(age_seconds));
}

void test_prune()
{
    const fs::path dir = fs::temp_directory_path() / "playshelf_icon_cache";
    fs::remove_all(dir);
    fs::create_directories(dir / "sub");
    CHECK(icon_cache::prune_dir((dir / "missing").string(), 0) == 0);
    put_file(dir / "old", 40, 300);
    put_file(dir / "mid", 40, 200);
    put_file(dir / "new", 40, 100);
    put_file(dir / "sub" / "kept", 500, 1000);   // a sub-folder is left alone
    CHECK(icon_cache::prune_dir(dir.string(), 120) == 0);   // exactly at the bound
    CHECK(fs::exists(dir / "old"));
    CHECK(icon_cache::prune_dir(dir.string(), 100) == 1);   // the oldest goes
    CHECK(!fs::exists(dir / "old") && fs::exists(dir / "mid") && fs::exists(dir / "new"));
    CHECK(icon_cache::prune_dir(dir.string(), 40) == 1);
    CHECK(!fs::exists(dir / "mid") && fs::exists(dir / "new") && fs::exists(dir / "sub" / "kept"));
    fs::remove_all(dir);
}
}   // namespace

int main()
{
    test_entries();
    test_bytes();
    test_prune();
    CHECK_DONE("icon_cache");
}
