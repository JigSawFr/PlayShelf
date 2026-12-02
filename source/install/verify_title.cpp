// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "install/verify_title.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>

#include "install/recompress_meta.hpp"
#include "util/klog.hpp"
#include "util/sha256.hpp"

namespace install
{

namespace
{
constexpr size_t PIECE = 1u << 20;

long long took_ms(std::chrono::steady_clock::time_point since)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - since).count();
}
}

bool TitleVerdict::ok() const
{
    return std::all_of(contents.begin(), contents.end(), [](const ContentVerdict& c) { return c.state == ContentState::Ok; });
}

std::vector<ContentId> TitleVerdict::damaged() const
{
    std::vector<ContentId> out;
    for (const ContentVerdict& c : contents)
        if (c.state != ContentState::Ok) out.push_back(c.id);
    return out;
}

Parsed<TitleVerdict> verify_title(Console& console, const MetaKey& key, const std::function<void(uint64_t, uint64_t)>& progress,
                                  const std::atomic<bool>* cancel)
{
    const auto started = std::chrono::steady_clock::now();
    klog::info("install", "verifying title {:016X} v{}", key.id, key.version);
    const auto record = console.get_meta(key);
    if (!record) {
        klog::warn("install", "verify: title {:016X} is not installed here", key.id);
        return fail("the title is not installed here");
    }
    const auto infos = record_contents(*record);
    if (!infos) {
        klog::warn("install", "verify: install record unreadable: {}", infos.error());
        return fail(infos.error());
    }
    klog::debug("install", "verify: {} contents in the install record ({} bytes)", infos->size(), record->size());

    TitleVerdict verdict;
    verdict.key = key;
    // What exists, with the size the console gives it: the total to read, and the contents that are not there.
    uint64_t total = 0;
    for (size_t i = 0; i < infos->size(); i++) {
        const ContentInfo& c = (*infos)[i];
        ContentVerdict     v;
        v.id = c.id;
        v.type = c.type;
        v.size = c.size;
        if (!console.has_content(c.id)) {
            v.state = ContentState::Missing;
            klog::warn("install", "verify: content {} is missing", content_id_hex(c.id));
        } else if (const auto size = console.content_size(c.id); !size || *size != c.size) {
            v.state = ContentState::SizeWrong;
            klog::warn("install", "verify: content {} has the wrong size (expected {})", content_id_hex(c.id), c.size);
        } else {
            total += c.size;
        }
        verdict.contents.push_back(v);
    }

    klog::debug("install", "verify: {} bytes to read", total);
    uint64_t             done = 0;
    std::vector<uint8_t> buffer(PIECE);
    for (size_t i = 0; i < verdict.contents.size(); i++) {
        ContentVerdict& v = verdict.contents[i];
        if (v.state != ContentState::Ok) continue;
        klog::verbose("install", "verify: hashing {} ({} bytes)", content_id_hex(v.id), v.size);
        Sha256 sha;
        for (uint64_t at = 0; at < v.size;) {
            if (cancel && cancel->load()) {
                klog::info("install", "verify cancelled after {} of {} bytes", done, total);
                return fail("cancelled");
            }
            const size_t n = (size_t)std::min<uint64_t>(PIECE, v.size - at);
            if (!console.read_content(v.id, at, std::span<uint8_t>(buffer.data(), n))) {
                v.state = ContentState::Unreadable;
                klog::warn("install", "verify: content {} unreadable at {}", content_id_hex(v.id), at);
                break;
            }
            sha.update(std::span<const uint8_t>(buffer.data(), n));
            at += n;
            done += n;
            if (progress) progress(done, total);
        }
        if (v.state != ContentState::Ok) continue;   // a content cut short: the rest of its bytes are not read
        if (content_id_of(sha.digest()) != v.id) {
            v.state = ContentState::Corrupt;
            klog::warn("install", "verify: content {} is corrupt (hash differs)", content_id_hex(v.id));
        } else {
            klog::verbose("install", "verify: content {} is intact", content_id_hex(v.id));
        }
    }
    if (cancel && cancel->load()) {
        klog::info("install", "verify cancelled at the end");
        return fail("cancelled");
    }
    klog::info("install", "verified title {:016X}: {} ({} contents, {} bytes, {} ms)", key.id,
               verdict.ok() ? "all intact" : "damage found", verdict.contents.size(), done, took_ms(started));
    return verdict;
}

}   // namespace install
