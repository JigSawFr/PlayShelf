// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/library_icons.hpp"

#include <aurore.hpp>
#include <algorithm>
#include <deque>
#include <format>
#include <mutex>
#include <set>

#include <aurore/extern/nanovg/stb_image.h>
#include <webp/decode.h>

#include "action/titledb_flow.hpp"
#include "library/catalog.hpp"
#include "library/servers.hpp"
#include "titledb/nlib.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/http.hpp"
#include "util/icon_cache.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/sha256.hpp"

namespace library_icons
{
namespace
{
constexpr size_t MAX_ICON = 1024 * 1024;
constexpr int    MAX_SIDE = 4096;   // a JPEG or PNG larger than this is not decoded

struct Job
{
    std::string                                 url;
    Done                                        done;
    uint64_t                                    title_id = 0;   // the game's: the title database's icon, then Nlib API's
    bool                                        online = false; // config nlib_api when it was asked
    int                                         max_w = 0, max_h = 0;   // a picture (picture()): its bounds
};

// Off the UI thread: a JPEG or PNG (`ext` "webp": a WebP of 1024 × 1024 at
// most) decoded, nullptr when it does not. stb_image gives the pixels NanoVG
// would have made of the file itself.
Picture decoded(const uint8_t* data, size_t size, const std::string& ext = "")
{
    if (!data || !size) return nullptr;
    auto out = std::make_shared<Pixels>();
    int  w = 0, h = 0, n = 0;
    if (ext == "webp") {
        uint8_t* px = WebPDecodeRGBA(data, size, &w, &h);
        if (px && w > 0 && h > 0 && w <= 1024 && h <= 1024) out->rgba.assign(px, px + (size_t)w * (size_t)h * 4);
        WebPFree(px);
    } else {
        uint8_t* px = stbi_load_from_memory(data, (int)size, &w, &h, &n, 4);
        if (px && w > 0 && h > 0 && w <= MAX_SIDE && h <= MAX_SIDE) out->rgba.assign(px, px + (size_t)w * (size_t)h * 4);
        stbi_image_free(px);
    }
    if (out->rgba.empty()) {
        klog::debug("icons", "decode failed: {} byte(s), {}, {}x{}", size, ext.empty() ? "jpeg/png" : ext, w, h);
        return nullptr;
    }
    klog::verbose("icons", "decoded {} byte(s) ({}) to {}x{}", size, ext.empty() ? "jpeg/png" : ext, w, h);
    out->width = w;
    out->height = h;
    return out;
}

Picture decoded(const std::string& bytes)
{
    return decoded((const uint8_t*)bytes.data(), bytes.size());
}

// A JPEG or PNG decoded and made at most max_w × max_h, each pixel of the
// result the mean of those it covers; nullptr when it does not decode.
Picture scaled(const std::string& bytes, int max_w, int max_h)
{
    const Picture full = decoded(bytes);
    if (!full) return nullptr;
    const int    w = full->width, h = full->height;
    const double scale = std::min({ 1.0, (double)max_w / w, (double)max_h / h });
    const int    ow = std::max(1, (int)(w * scale)), oh = std::max(1, (int)(h * scale));
    klog::verbose("icons", "scaled {}x{} -> {}x{} (bounds {}x{})", w, h, ow, oh, max_w, max_h);
    if (ow == w && oh == h) return full;
    const uint8_t* px = full->rgba.data();
    auto           out = std::make_shared<Pixels>();
    out->rgba.resize((size_t)ow * (size_t)oh * 4);
    for (int y = 0; y < oh; y++) {
        const int y0 = y * h / oh, y1 = std::max(y0 + 1, (y + 1) * h / oh);
        for (int x = 0; x < ow; x++) {
            const int x0 = x * w / ow, x1 = std::max(x0 + 1, (x + 1) * w / ow);
            uint32_t  sum[4] = { 0, 0, 0, 0 };
            for (int sy = y0; sy < y1; sy++)
                for (int sx = x0; sx < x1; sx++)
                    for (int k = 0; k < 4; k++) sum[k] += px[((size_t)sy * w + sx) * 4 + k];
            const uint32_t count = (uint32_t)((y1 - y0) * (x1 - x0));
            for (int k = 0; k < 4; k++) out->rgba[((size_t)y * ow + x) * 4 + k] = (uint8_t)(sum[k] / count);
        }
    }
    out->width = ow;
    out->height = oh;
    return out;
}

// Decoded pictures kept (about 4 MB of pixels, 32 pictures at most): a cover
// shown again is not read, decoded and reduced again. Keys: the url and the
// bounds it was made at, or the title's id for local().
constexpr size_t MEMORY_ENTRIES = 32;
constexpr size_t MEMORY_BYTES = 4 * 1024 * 1024;
// The folder of fetched icons is brought under this size once per start.
constexpr size_t DISK_BYTES = 32 * 1024 * 1024;

icon_cache::Lru<Pixels>& memory()
{
    static icon_cache::Lru<Pixels> lru(MEMORY_ENTRIES, MEMORY_BYTES);
    return lru;
}

Picture remembered(const std::string& key)
{
    Picture hit = memory().get(key);
    klog::verbose("icons", "memory {}", hit ? "hit" : "miss");
    return hit;
}

Picture remember(const std::string& key, Picture picture)
{
    if (picture) memory().put(key, picture, picture->rgba.size());
    klog::verbose("icons", "memory put: {}",
                  picture ? std::format("{} byte(s)", picture->rgba.size()) : std::string("nothing"));
    return picture;
}

std::string key_of(const std::string& url, int max_w, int max_h)
{
    return url + "|" + std::to_string(max_w) + "x" + std::to_string(max_h);
}

std::mutex         s_lock;
std::deque<Job>    s_jobs;
bool               s_running = false;
std::set<uint64_t> s_unknown;   // the games Nlib API had no icon for (s_lock)

std::string dir()
{
    return paths::cache_dir() + "/library_icons";
}

std::string file_of(const std::string& url)
{
    Sha256 h;
    h.update(url);
    return dir() + "/" + h.hex().substr(0, 32) + ".img";
}

// On the worker: the bytes at `url`, from the cache, else fetched (1 MB
// at most) and kept there; "" when none came.
std::string fetched(const std::string& url, const http::Headers& headers, const std::string& pin, int timeout)
{
    const std::string file = file_of(url);
    std::string       data;
    if (paths::read_file(file, data) && !data.empty()) {
        klog::verbose("icons", "disk cache hit: {} byte(s)", data.size());
        return data;
    }
    klog::verbose("icons", "disk cache miss, fetching (timeout {} s)", timeout);
    http::Response r;
    std::string    why;
    if (!http::request(url, headers, pin, &r, &why, MAX_ICON, timeout) || r.status != 200 || r.body.empty()) {
        aurore::Logger::debug("library: no icon from {} ({} {})", url, r.status, why);
        klog::debug("icons", "no icon fetched: status {}, {}, {} byte(s)", r.status, why, r.body.size());
        return "";
    }
    klog::debug("icons", "icon fetched: {} byte(s)", r.body.size());
    ui::keep_copy("library icon", file, r.body);
    return r.body;
}

// On the worker: the game's icon from the title database, else from Nlib
// API (a game it did not know left alone).
Picture local_picture_uncached(const Job& job)
{
    std::vector<uint8_t> bytes;
    std::string          ext;
    if (titledb_flow::icon(job.title_id, &bytes, &ext)) {
        klog::verbose("icons", "{:016X}: from the title database ({}, {} byte(s))", job.title_id, ext, bytes.size());
        return decoded(bytes.data(), bytes.size(), ext);
    }
    const uint64_t    base = library::base_of(job.title_id);
    const std::string url = job.online ? titledb::nlib_icon_url(base) : "";
    if (url.empty()) {
        klog::verbose("icons", "{:016X}: not in the title database, Nlib API {}", job.title_id,
                      job.online ? "has no url" : "off");
        return nullptr;
    }
    {
        std::lock_guard<std::mutex> hold(s_lock);
        if (s_unknown.contains(base)) {
            klog::verbose("icons", "{:016X}: known to have no Nlib icon", base);
            return nullptr;
        }
    }
    klog::verbose("icons", "{:016X}: asking Nlib API {}", base, klog::url_label(url));
    std::string data = fetched(url, {}, "", 10);
    if (data.empty()) {
        klog::debug("icons", "{:016X}: no Nlib icon, remembered", base);
        std::lock_guard<std::mutex> hold(s_lock);
        s_unknown.insert(base);
    }
    return decoded(data);
}

// The same, kept in memory once decoded (a game with no icon is not: the
// title database may have it later, and s_unknown already spares Nlib API).
Picture local_picture(const Job& job)
{
    const std::string key = std::format("title:{:016X}:{}", job.title_id, job.online ? 1 : 0);
    if (Picture hit = remembered(key)) return hit;
    return remember(key, local_picture_uncached(job));
}

void drain()
{
    // Once per start, before the first icon is read: the oldest files of the
    // folder go when it outgrew its bound.
    static std::once_flag pruned;
    std::call_once(pruned, []() {
        const size_t gone = icon_cache::prune_dir(dir(), DISK_BYTES);
        if (gone) aurore::Logger::debug("library: {} old icons removed from the cache", gone);
        klog::debug("icons", "cache pruned to {} MB: {} old file(s) removed", DISK_BYTES / (1024 * 1024), gone);
    });
    for (;;) {
        Job job;
        {
            std::lock_guard<std::mutex> hold(s_lock);
            if (s_jobs.empty() || ui::quitting()) {
                klog::verbose("icons", "worker ends: {} job(s) left, quitting {}", s_jobs.size(), ui::quitting());
                s_running = false;
                return;
            }
            job = std::move(s_jobs.front());
            s_jobs.pop_front();
        }
        Picture picture;
        klog::verbose("icons", "job: {}", job.max_w ? "picture" : "game icon");
        if (job.max_w) {
            const std::string key = key_of(job.url, job.max_w, job.max_h);
            picture = remembered(key);
            if (!picture) picture = remember(key, scaled(fetched(job.url, {}, "", 15), job.max_w, job.max_h));
        } else {
            picture = job.title_id ? local_picture(job) : nullptr;
        }
        aurore::sync([picture, done = std::move(job.done)]() { done(picture); });
    }
}

void queue(Job job)
{
    bool start = false;
    {
        std::lock_guard<std::mutex> hold(s_lock);
        s_jobs.push_back(std::move(job));
        if (!s_running) start = s_running = true;
        klog::verbose("icons", "queued: {} job(s), worker {}", s_jobs.size(), start ? "started" : "running");
    }
    if (start) ui::in_background("library icons", drain);
}
}   // namespace

bool show(aurore::Image* image, const Picture& picture)
{
    if (!image || !picture) return false;
    image->setImageFromRGBA(picture->rgba.data(), picture->width, picture->height);
    return true;
}

void local(uint64_t title_id, Done done)
{
    if (!title_id) return;
    klog::verbose("icons", "local icon asked: {:016X}", title_id);
    Job job;
    job.title_id = title_id;
    job.online = config::get().nlib_api;
    job.done = std::move(done);
    queue(std::move(job));
}

void picture(const std::string& url, int max_w, int max_h, Done done)
{
    if (url.empty() || max_w <= 0 || max_h <= 0) {
        klog::verbose("icons", "picture refused: url {}, bounds {}x{}", url.empty() ? "empty" : "set", max_w, max_h);
        return;
    }
    klog::verbose("icons", "picture asked, bounds {}x{}", max_w, max_h);
    Job job;
    job.url = url;
    job.max_w = max_w;
    job.max_h = max_h;
    job.done = std::move(done);
    queue(std::move(job));
}

void cached(const std::string& url, const Done& done)
{
    if (url.empty()) {
        klog::verbose("icons", "cached: empty url");
        done(nullptr);
        return;
    }
    const std::string file = file_of(url);
    const std::string key = key_of(url, 0, 0);
    ui::in_background("cached icon", [file, key, done]() {
        Picture picture = remembered(key);
        if (!picture) {
            std::string data;
            if (!paths::read_file(file, data)) {
                klog::verbose("icons", "cached: no file on disk");
                data.clear();
            }
            picture = remember(key, decoded(data));
        }
        aurore::sync([picture, done]() { done(picture); });
    });
}

void decode(std::shared_ptr<const std::vector<uint8_t>> bytes, Done done)
{
    if (!bytes) {
        klog::verbose("icons", "decode: no bytes");
        done(nullptr);
        return;
    }
    aurore::async([bytes = std::move(bytes), done = std::move(done)]() {
        aurore::sync([picture = decoded(bytes->data(), bytes->size()), done]() { done(picture); });
    });
}

void drop_pending()
{
    std::lock_guard<std::mutex> hold(s_lock);
    const size_t before = s_jobs.size();
    std::erase_if(s_jobs, [](const Job& j) { return !j.max_w; });
    klog::debug("icons", "pending jobs dropped: {} of {}", before - s_jobs.size(), before);
}

}   // namespace library_icons
