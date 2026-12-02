// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "install/http_source.hpp"

#include <cstring>

#include "install/split_stream.hpp"
#include "util/http.hpp"
#include "util/klog.hpp"

namespace install
{

HttpSource::HttpSource(std::string url_, std::vector<std::string> headers_, const std::atomic<bool>* cancel_, std::string pin_,
                       int connections_)
    : url(std::move(url_)), headers(std::move(headers_)), cancel(cancel_), pin(std::move(pin_)), connections(connections_)
{
}

Done HttpSource::open()
{
    klog::debug("install", "http source: asking the size of {}", klog::url_label(url));
    const auto got = http::resource_size(url, headers, pin);
    if (!got) {
        klog::warn("install", "http source: size of {} unknown: {}", klog::url_label(url), got.error().error);
        return fail(got.error().error);
    }
    total = *got;
    klog::debug("install", "http source: {} is {} bytes, {} connections", klog::url_label(url), total, connections);
    return {};
}

Done HttpSource::read(uint64_t offset, uint8_t* out, size_t n)
{
    if (total && (offset > total || n > total - offset)) {
        klog::debug("install", "http read of {} at {} past the end ({} bytes)", n, offset, total);
        return fail("read past the package's end");
    }
    klog::verbose("install", "http range read: {} bytes at {}", n, offset);
    size_t     got = 0;
    const auto r = http::range(
        url, offset, n,
        [&](const uint8_t* data, size_t size) {
            std::memcpy(out + got, data, size);
            got += size;
            return true;
        },
        headers, cancel, pin);
    if (!r) {
        klog::warn("install", "http range at {} failed: {}", offset, r.error().error);
        return fail(r.error().error);
    }
    if (got != n) {
        klog::warn("install", "http range at {} came out short: {} of {} bytes", offset, got, n);
        return fail("the range came out short");
    }
    return {};
}

Done HttpSource::stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink)
{
    if (total && (offset > total || length > total - offset)) {
        klog::debug("install", "http stream of {} at {} past the end ({} bytes)", length, offset, total);
        return fail("read past the package's end");
    }
    klog::debug("install", "http stream: {} bytes at {} over {} connections", length, offset, connections);
    const auto fetch = [this](uint64_t at, uint64_t n, const std::function<bool(const uint8_t*, size_t)>& to,
                              const std::atomic<bool>* stop) -> Done {
        const auto r = http::range(url, at, n, to, headers, stop, pin);
        if (!r) {
            klog::debug("install", "http part at {} ({} bytes) failed: {}", at, n, r.error().error);
            return fail(r.error().error);
        }
        return {};
    };
    const Done done = split_stream(offset, length, connections, fetch, sink, cancel);
    if (!done) klog::warn("install", "http stream at {} ended: {}", offset, done.error());
    return done;
}

}   // namespace install
