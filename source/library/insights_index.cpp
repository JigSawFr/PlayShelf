// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/insights_index.hpp"
#include "library/atlas.hpp"

#include <aurore/extern/nlohmann/json.hpp>

#include "library/signals.hpp"
#include "util/klog.hpp"
#include "util/sha256.hpp"

namespace library
{

namespace
{
// A file's path in the data branch: lower-case letters, digits, '_', '-',
// '.' and '/' (platforms/switch/games.json), upper case; no "..".
bool is_name(const std::string& name)
{
    if (name.empty() || name.size() > InsightsIndex::MAX_NAME || name.front() == '/' || name.contains(".."))
        return false;
    for (const char c : name)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == '/'))
            return false;
    return true;
}

bool is_hash(const std::string& hash)
{
    if (hash.size() != 16) return false;
    for (const char c : hash)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}
}   // namespace

bool InsightsIndex::from_json(const std::string& text)
{
    this->files.clear();
    const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
    if (!root.is_object() || root.value("schema", 0) != ATLAS_SCHEMA || !root.contains("files") || !root["files"].is_object()) {
        klog::warn("insights", "index: not an index of schema {} ({} bytes)", ATLAS_SCHEMA, text.size());
        return false;
    }
    size_t skipped = 0;
    for (const auto& [name, value] : root["files"].items()) {
        if (this->files.size() >= MAX_FILES) break;
        if (!is_name(name) || !value.is_object()) {
            skipped++;
            continue;
        }
        const auto generated = value.find("generated"), bytes = value.find("bytes"), sha = value.find("sha256");
        if (generated == value.end() || !generated->is_string() || !is_day(generated->get<std::string>()) ||
            bytes == value.end() || !bytes->is_number_unsigned() || bytes->get<uint64_t>() > MAX_BYTES ||
            sha == value.end() || !sha->is_string() || !is_hash(sha->get<std::string>())) {
            skipped++;
            klog::verbose("insights", "index: entry {} skipped (bad date, size or hash)", name);
            continue;
        }
        this->files[name] = { generated->get<std::string>(), bytes->get<uint64_t>(), sha->get<std::string>() };
        klog::verbose("insights", "index: {} {} bytes, generated {}", name, bytes->get<uint64_t>(), generated->get<std::string>());
    }
    klog::debug("insights", "index: {} files listed, {} skipped", this->files.size(), skipped);
    return true;
}

const IndexEntry* InsightsIndex::find(const std::string& name) const
{
    const auto it = this->files.find(name);
    return it == this->files.end() ? nullptr : &it->second;
}

std::string short_hash(const std::string& bytes)
{
    Sha256 sha;
    sha.update(bytes);
    return sha.hex().substr(0, 16);
}

bool must_fetch(const InsightsIndex* index, const std::string& name, const std::string& cached)
{
    const IndexEntry* entry = index ? index->find(name) : nullptr;
    if (!entry || cached.empty()) {
        klog::verbose("insights", "fetch {}: yes ({})", name, !entry ? "not in the index" : "nothing cached");
        return true;
    }
    const bool fetch = cached.size() != entry->bytes || short_hash(cached) != entry->sha256;
    klog::verbose("insights", "fetch {}: {} (cached {} bytes, index {} bytes)", name, fetch ? "yes, cache stale" : "no, cache fresh",
                  cached.size(), entry->bytes);
    return fetch;
}

}   // namespace library
