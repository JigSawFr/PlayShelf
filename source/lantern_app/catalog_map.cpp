// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/catalog_map.hpp"

#include <map>
#include <set>

#include "util/klog.hpp"

namespace lantern_app
{
namespace
{
bool hex16(const std::string& s, uint64_t* out)
{
    if (s.size() != 16) return false;
    uint64_t v = 0;
    for (const char c : s) {
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return false;
        v = v << 4 | (uint64_t)d;
    }
    *out = v;
    return true;
}

library::Kind kind_of(const std::string& type, uint64_t title_id)
{
    if (type == "base") return library::Kind::Base;
    if (type == "update") return library::Kind::Update;
    if (type == "dlc") return library::Kind::Dlc;
    return library::kind_of(title_id);
}

// What makes two apps the same package for a client: the game, its version and its type.
std::string twin_key(const lantern::App& app)
{
    return std::string(app.app_id) + "|" + std::to_string(app.version_code) + "|" + std::string(app.type);
}
}   // namespace

void add_apps(library::Catalog& catalog, AppIndex& index, std::span<const lantern::App> apps, const std::string& origin)
{
    const size_t before = catalog.items.size(), skipped_before = (size_t)catalog.skipped;
    // A game offered as an installable package and as a `nup`: the installable one wins
    // (SPEC.md Annex B.15, the fewest `requires`), the `nup` is not listed beside it.
    std::set<std::string> installable;
    for (const lantern::App& app : apps)
        if (app.format != "nup") installable.insert(twin_key(app));
    size_t twins = 0;
    for (const lantern::App& app : apps) {
        if (app.format == "nup" && installable.contains(twin_key(app))) {
            twins++;
            klog::verbose("library", "a nup left out: the same game is offered as an installable package");
            continue;
        }
        if (catalog.items.size() >= library::MAX_ITEMS) {
            catalog.truncated = true;
            klog::warn("library", "catalogue truncated at {} items", library::MAX_ITEMS);
            return;
        }
        library::Item item;
        const std::string url = library::resolve(origin, std::string(app.file));
        if (url.empty() || !hex16(std::string(app.app_id), &item.title_id)) {
            catalog.skipped++;
            continue;
        }
        item.url         = url;
        item.name        = library::display_text(std::string(app.name), 128);
        item.size        = app.size;
        item.version     = app.version_code > UINT32_MAX ? UINT32_MAX : (uint32_t)app.version_code;
        item.has_version = true;
        item.sha256      = std::string(lantern::to_hex(app.sha256).data(), 64);
        item.kind        = kind_of(std::string(app.type), item.title_id);
        item.format      = std::string(app.format);
        index[std::string(app.id)] = catalog.items.size();
        catalog.items.push_back(std::move(item));
    }
    klog::debug("library", "apps mapped: {} of {} kept, {} skipped (bad id or url), {} nup(s) left out for an installable twin",
                catalog.items.size() - before, apps.size(), (size_t)catalog.skipped - skipped_before, twins);
}

void add_sections(library::Catalog& catalog, const AppIndex& index, std::span<const lantern::Section> sections)
{
    size_t unknown = 0;
    for (const lantern::Section& s : sections) {
        library::Section out;
        out.id    = library::display_text(std::string(s.id), 64);
        out.title = library::display_text(std::string(s.title), 128);
        for (const auto& id : s.apps) {
            const auto it = index.find(std::string(id));
            if (it == index.end()) {
                unknown++;
                continue;
            }
            out.items.push_back(it->second);
            if (catalog.items[it->second].section.empty()) catalog.items[it->second].section = out.id;
        }
        klog::verbose("library", "section \"{}\": {} apps", out.id, out.items.size());
        catalog.sections.push_back(std::move(out));
    }
    klog::debug("library", "sections mapped: {} sections, {} app references unknown", sections.size(), unknown);
}

void add_titles(library::Catalog& catalog, std::vector<ServerTitle>& out, std::span<const lantern::Title> titles,
                const std::string& origin)
{
    size_t bad = 0;
    for (const lantern::Title& t : titles) {
        uint64_t id = 0;
        if (!hex16(std::string(t.title_id), &id)) {
            bad++;
            continue;
        }
        ServerTitle s;
        s.base = library::base_of(id);
        library::Facts& f = s.facts;
        f.name         = library::display_text(std::string(t.name), 128);
        f.publisher    = library::display_text(std::string(t.publisher), 128);
        f.developer    = library::display_text(std::string(t.developer), 128);
        f.release_date = library::date_of(std::string(t.release));
        for (const auto& g : t.genres)
            if (f.categories.size() < 8) f.categories.push_back(library::display_text(std::string(g), 64));
        for (const auto& l : t.languages)
            if (f.languages.size() < 32) f.languages.push_back(library::display_text(std::string(l), 16));
        if (t.players && t.players->max) f.players = *t.players->max > 99 ? 99 : (int)*t.players->max;
        std::string icon;
        if (t.icon) icon = library::resolve(origin, std::string(t.icon->url));
        if (!icon.empty())
            for (library::Item& item : catalog.items)
                if (library::base_of(item.title_id) == s.base) item.icon_url = icon;
        klog::verbose("library", "sheet {:016X}: icon={}", id, !icon.empty());
        out.push_back(std::move(s));
    }
    klog::debug("library", "sheets mapped: {} of {}, {} with a bad id", titles.size() - bad, titles.size(), bad);
}

}   // namespace lantern_app
