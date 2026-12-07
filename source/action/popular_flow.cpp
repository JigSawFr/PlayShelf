// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/popular_flow.hpp"

#include <algorithm>
#include <chrono>
#include <memory>
#include <string>

#include <aurore.hpp>

#include "action/insights_index.hpp"
#include "core/sim_env.h"
#include "library/atlas.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/http.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"

namespace popular_flow
{

namespace
{
// The Switch's files, in Atlas' platforms/switch/ folder.
constexpr const char* BASE = "https://cdn.jsdelivr.net/gh/boreale-labs/Atlas@data/";
constexpr const char* FOLDER = "platforms/switch/";
constexpr size_t      MAX_BYTES = 4 * 1024 * 1024;
constexpr long        KEEP = 24 * 3600;   // fetched again a day after

// One of Atlas' files: the book read from it, the newest kept. Its
// name is the one cached (and shipped, when `shipped`); in Atlas it is in FOLDER.
template <typename Book>
struct File
{
    const char*                 name;
    bool                        shipped;
    std::shared_ptr<const Book> book = std::make_shared<Book>();

    std::string cached() const { return paths::cache_dir() + "/" + name; }
    std::string published() const { return std::string(FOLDER) + name; }
};

// popular.json and games.json ship (Home's popular rows and the names of the
// games nothing else names, offline); similar.json (megabytes) and
// editions.json are only fetched.
File<library::PopularBook> s_popular{ "popular.json", true };
File<library::SignalBook>  s_signals{ "games.json", true };
File<library::SimilarBook> s_similar{ "similar.json", false };
File<library::EditionBook> s_editions{ "editions.json", false };
File<library::UpcomingBook> s_upcoming{ "upcoming.json", false };
File<library::ReachBook>    s_reach{ "reach.json", false };
File<library::AlsoBook>     s_also{ "also.json", false };
Listeners                            s_listeners;
bool                                 s_fetching = false;

void tell()
{
    s_listeners.notify();
}

template <typename Book>
std::shared_ptr<Book> parse(const std::string& text)
{
    auto book = std::make_shared<Book>();
    return book->from_json(text) ? book : nullptr;
}

template <typename Book>
std::shared_ptr<Book> read(const std::string& path)
{
    std::string text;
    if (!paths::read_file(path, text)) {
        klog::verbose("popular", "cache read: {} not readable", path);
        return nullptr;
    }
    auto book = parse<Book>(text);
    klog::verbose("popular", "cache read: {} {} bytes, {}", path, text.size(), book ? "parsed" : "not a valid file");
    return book;
}

// On the UI thread: `book` in place of the one known, when it is newer.
template <typename Book>
bool offer(File<Book>& file, std::shared_ptr<const Book> book)
{
    if (!book || !book->size() || book->generated() < file.book->generated()) {
        klog::verbose("popular", "offer {}: turned away ({})", file.name,
                      !book ? "none" : !book->size() ? "empty" : "older than the one known");
        return false;
    }
    klog::debug("popular", "offer {}: kept, {} entries, made {} (was {})", file.name, book->size(), book->generated(),
                file.book->size() ? file.book->generated() : std::string("none"));
    file.book = std::move(book);
    return true;
}

// On a worker: the file shipped with PlayShelf, if it is one, and the cached
// one, offered; neither there, the book stays empty.
template <typename Book>
void load(File<Book>& file)
{
    const auto                  t0 = std::chrono::steady_clock::now();
    std::shared_ptr<const Book> cached = read<Book>(file.cached());
    std::shared_ptr<const Book> shipped;
    std::string                 text;
    // PLAYSHELF_SIM_NO_SHIPPED_ATLAS (the desktop smoke test's "atlas" scenario): the demo's files are older than the
    // shipped ones, so they would be turned away: the shipped ones are not read.
    if (file.shipped && !sim_env_flag("PLAYSHELF_SIM_NO_SHIPPED_ATLAS") && paths::read_file(std::string(AURORE_ASSET("data/")) + file.name, text)) {
        // The cached one made the same day or later: the shipped one would be
        // turned away by offer(), so its megabyte of JSON is not parsed. Its
        // day is read from its first bytes; not found there, it is parsed.
        const std::string day = library::atlas_day_at_head(text);
        const bool parse_it = day.empty() || !cached || !cached->size() || cached->generated() < day;
        klog::debug("popular", "load {}: shipped {} bytes, day '{}', {}", file.name, text.size(), day,
                    parse_it ? "parsed" : "skipped, the cached one is as new");
        if (parse_it) shipped = parse<Book>(text);
    } else {
        klog::verbose("popular", "load {}: no shipped file used (shipped={})", file.name, file.shipped);
    }
    klog::debug("popular", "load {}: cached={} shipped={} in {} ms", file.name, cached ? cached->size() : 0,
                shipped ? shipped->size() : 0,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    aurore::sync([&file, shipped, cached]() {
        const bool a = offer(file, shipped);
        const bool b = offer(file, cached);
        if (a || b) tell();
    });
}

// On a worker: the newest of a file, kept when it reads; false when it did not come.
// One the index says is unchanged is not downloaded again.
template <typename Book>
bool fetch(File<Book>& file)
{
    if (insights_index::unchanged(file.published(), file.cached())) {
        klog::debug("popular", "fetch {}: unchanged by the index, kept", file.published());
        return true;
    }
    const auto     t0 = std::chrono::steady_clock::now();
    http::Response r;
    std::string    why;
    klog::debug("popular", "fetch {}: GET {} (max {} bytes)", file.published(),
                klog::url_label(std::string(BASE) + file.published()), MAX_BYTES);
    if (!http::request(std::string(BASE) + file.published(), {}, "", &r, &why, MAX_BYTES, 30) || r.status != 200) {
        aurore::Logger::debug("insights data: {} not fetched ({} {})", file.published(), r.status, why);
        klog::warn("popular", "fetch {}: failed, status {} ({})", file.published(), r.status, why);
        return false;
    }
    klog::debug("popular", "fetch {}: {} bytes in {} ms", file.published(), r.body.size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    std::shared_ptr<const Book> book = parse<Book>(r.body);
    if (!book) {
        aurore::Logger::warning("insights data: the fetched {} is not one", file.published());
        klog::warn("popular", "fetch {}: {} bytes do not parse, dropped", file.published(), r.body.size());
        return false;
    }
    ui::keep_copy("insights data", file.cached(), r.body);
    aurore::Logger::info("insights data: {}, {} games, made {}", file.published(), book->size(), book->generated());
    aurore::sync([&file, book]() {
        if (offer(file, book)) tell();
    });
    return true;
}

// Every file fetched again, one after the other, then the fetch over.
void fetch_all()
{
    klog::info("popular", "fetching Atlas data files");
    const auto t0 = std::chrono::steady_clock::now();
    fetch(s_popular);
    fetch(s_signals);
    fetch(s_similar);
    fetch(s_editions);
    fetch(s_upcoming);
    fetch(s_reach);
    fetch(s_also);
    klog::info("popular", "Atlas data fetch over in {} ms",
               std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    aurore::sync([]() { s_fetching = false; });
}
}   // namespace

void start()
{
    // PLAYSHELF_SIM_NO_ATLAS (the desktop smoke test): nothing fetched, so the screens come from the files at hand.
    const bool online = config::get().popular_online && !sim_env_flag("PLAYSHELF_SIM_NO_ATLAS");
    s_fetching = online;
    klog::debug("popular", "start: online={} (popular_online={})", online, config::get().popular_online);
    ui::in_background("insights data", [online]() {
        load(s_popular);
        load(s_signals);
        load(s_similar);
        load(s_editions);
        load(s_upcoming);
        load(s_reach);
        load(s_also);
        long oldest = -1;
        // The oldest cached file decides; a missing one is as old as can be.
        for (const std::string& file : { s_popular.cached(), s_signals.cached(), s_similar.cached() }) {
            const long age = insights_index::age(file);
            oldest = std::max(oldest, age < 0 ? KEEP + 1 : age);
        }
        klog::debug("popular", "start: oldest cached file {} s (keep {} s), {}", oldest, KEEP,
                    online && oldest > KEEP ? "fetching" : "no fetch");
        if (online && oldest > KEEP) fetch_all();
        else aurore::sync([]() { s_fetching = false; });
    });
}

void refresh()
{
    if (s_fetching || !config::get().popular_online || sim_env_flag("PLAYSHELF_SIM_NO_ATLAS")) {
        klog::debug("popular", "refresh: skipped (fetching={}, online={})", s_fetching, config::get().popular_online);
        return;
    }
    klog::info("popular", "refresh requested");
    s_fetching = true;
    ui::in_background("insights data", []() {
        insights_index::forget();
        fetch_all();
    });
}

library::Renown of(uint64_t base_id)
{
    return s_popular.book->of(base_id);
}

int share_below(int score)
{
    return s_popular.book->share_below(score);
}

std::vector<std::pair<std::string, std::string>> status()
{
    auto day = [](const auto& file) { return std::make_pair(std::string(file.name), file.book->size() ? file.book->generated() : std::string()); };
    return { day(s_popular), day(s_signals), day(s_similar), day(s_editions), day(s_upcoming), day(s_reach), day(s_also) };
}

bool fetching()
{
    return s_fetching;
}

size_t size()
{
    return s_popular.book->size();
}

std::string name_of(uint64_t base_id)
{
    const library::GameSignals* g = s_signals.book->find(base_id);
    return g ? g->name : std::string();
}

std::shared_ptr<const library::SignalBook> signals()
{
    return s_signals.book;
}

std::shared_ptr<const library::SimilarBook> similar()
{
    return s_similar.book;
}

std::shared_ptr<const library::EditionBook> editions()
{
    return s_editions.book;
}

std::shared_ptr<const library::UpcomingBook> upcoming()
{
    return s_upcoming.book;
}

std::shared_ptr<const library::ReachBook> reach()
{
    return s_reach.book;
}

std::shared_ptr<const library::AlsoBook> also()
{
    return s_also.book;
}

int listen(std::function<void()> changed)
{
    return s_listeners.listen(std::move(changed));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

}   // namespace popular_flow
