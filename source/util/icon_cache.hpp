// icon_cache — what library_icons (action/library_icons) keeps of the covers
// it showed: an LRU of decoded pictures in memory (so a cover shown again is
// not read from the SD card, decoded and reduced again), and a size bound on
// the folder of the files it fetched (the oldest go first). Plain C++ for the
// host tests (tests/icon_cache).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace icon_cache
{

// A least-recently-used map from a key to a shared value that weighs `bytes`
// (a decoded picture: its RGBA). It holds at most `max_entries` values and
// `max_bytes` bytes together; a value heavier than `max_bytes` is not kept.
// Safe to call from any thread.
template <class T>
class Lru
{
  public:
    Lru(size_t max_entries, size_t max_bytes) : max_entries_(max_entries), max_bytes_(max_bytes) {}

    // The value of `key`, now the most recently used; nullptr when absent.
    std::shared_ptr<const T> get(const std::string& key)
    {
        std::lock_guard<std::mutex> hold(lock_);
        auto                        it = index_.find(key);
        if (it == index_.end()) return nullptr;
        items_.splice(items_.begin(), items_, it->second);
        return it->second->value;
    }

    // `value` kept under `key` (replacing one), the least recently used
    // values dropped until both bounds hold.
    void put(const std::string& key, std::shared_ptr<const T> value, size_t bytes)
    {
        if (!value || bytes > max_bytes_) return;
        std::lock_guard<std::mutex> hold(lock_);
        if (auto it = index_.find(key); it != index_.end()) {
            total_ -= it->second->bytes;
            items_.erase(it->second);
            index_.erase(it);
        }
        items_.push_front({ key, std::move(value), bytes });
        index_[key] = items_.begin();
        total_ += bytes;
        while (items_.size() > max_entries_ || total_ > max_bytes_) {
            total_ -= items_.back().bytes;
            index_.erase(items_.back().key);
            items_.pop_back();
        }
    }

    size_t size() const
    {
        std::lock_guard<std::mutex> hold(lock_);
        return items_.size();
    }
    size_t bytes() const
    {
        std::lock_guard<std::mutex> hold(lock_);
        return total_;
    }
    void clear()
    {
        std::lock_guard<std::mutex> hold(lock_);
        items_.clear();
        index_.clear();
        total_ = 0;
    }

  private:
    struct Item
    {
        std::string              key;
        std::shared_ptr<const T> value;
        size_t                   bytes;
    };
    mutable std::mutex                                                 lock_;
    std::list<Item>                                                    items_;   // most recent first
    std::unordered_map<std::string, typename std::list<Item>::iterator> index_;
    size_t                                                             total_ = 0;
    const size_t                                                       max_entries_, max_bytes_;
};

// The regular files of `dir` (not its sub-folders) removed, the least
// recently modified first, until they weigh `max_bytes` or less; how many
// went. A missing folder: 0.
size_t prune_dir(const std::string& dir, size_t max_bytes);

}   // namespace icon_cache
