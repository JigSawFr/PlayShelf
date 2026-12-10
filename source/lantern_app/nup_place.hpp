// A `nup` package placed on the SD card for a launcher to run (SPEC.md
// Annex A.1, L-A.1-1 to L-A.1-5): fetched into `<path>.part` files under
// /Games/, in parts of 4 GiB - 1 at most when the card is FAT32, renamed
// once the SHA-256 of the whole file matched, an older version of the same
// game removed only after that. Never installed: the launcher of the user's
// choice runs it. What was placed is kept in placed.json (schema 1).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <lantern/lantern.hpp>

#include "lantern_app/package.hpp"

namespace lantern_app
{

// A file the placement writes: a path from the SD card's root, and its size.
struct PlaceFile
{
    std::string path;
    uint64_t    size = 0;
};

// Where `title`'s package of `size` bytes goes, and in which parts
// (L-A.1-2, L-A.1-4: lantern::nup_files); `split` on a FAT32 card.
std::vector<PlaceFile> nup_plan(const std::string& title, const std::string& app_id, int64_t version_code,
                                uint64_t size, bool split);

struct PlaceResult : PackageResult
{
    std::vector<PlaceFile> files;   // what was placed, once ok
};

// How many bytes of the plan's `.part` files can be taken up: the parts in
// order, all full but the last. A set that does not fit the plan (a part
// larger than planned, one missing in the middle) is deleted and gives 0.
uint64_t resumable(const std::vector<PlaceFile>& plan, const std::string& sd_root);

// Fetches `request` into the plan's `.part` files under `sd_root` (resuming
// what they hold), checks the SHA-256 of the whole, then renames each part to
// its final name. On a failed check the parts are deleted; on `stop` they
// are kept.
PlaceResult place_nup(lantern::Client& client, const PackageRequest& request, const std::vector<PlaceFile>& plan,
                      const std::string& sd_root, const std::atomic<bool>* stop,
                      const std::function<void(uint64_t)>& progress);

// The same over the server's own link (open_client); false `ok` and `why` when
// there is none.
PlaceResult place_package(Platform& platform, const library::Server& server, const PackageRequest& request,
                          const std::vector<PlaceFile>& plan, const std::string& sd_root, const std::atomic<bool>* stop,
                          const std::function<void(uint64_t)>& progress);

// Deletes the plan's `.part` files (a placement given up).
void drop_parts(const std::vector<PlaceFile>& plan, const std::string& sd_root);

// What PlayShelf placed: one record by app id, the last version only.
struct PlacedRecord
{
    std::string              app_id;          // 16 hex digits
    int64_t                  version_code = 0;
    std::string              name;            // the game's, for a screen
    std::string              server_uid;
    uint64_t                 size = 0;
    std::vector<std::string> files;           // paths from the SD root
    std::string              kept;            // the record's keys this build does not know (a JSON object)
};

class PlacedBook
{
  public:
    static constexpr int    SCHEMA = 1;
    static constexpr size_t MAX_RECORDS = 2000;
    static constexpr size_t MAX_FILES = 512;

    // A missing file is an empty book; a file of a newer schema is read as
    // empty, `newer` set, and never written over.
    bool load(const std::string& path);
    bool save(const std::string& path) const;

    const PlacedRecord* find(const std::string& app_id) const;
    void                put(const PlacedRecord& record);
    void                erase(const std::string& app_id);
    const std::map<std::string, PlacedRecord>& all() const { return records; }

    // What the console tells /v1/apps/missing: app id -> version placed.
    std::map<std::string, int64_t> versions() const;

    bool newer = false;

  private:
    std::map<std::string, PlacedRecord> records;
    std::string                         kept;   // the file's top-level keys this build does not know
};

// `fresh` recorded in the book at `book_path` once its files are in place
// (L-A.1-5): the older record's files that `fresh` does not reuse are
// deleted after the book lists both, then the book is written with `fresh`
// only. "" or why not (a newer book is never written over).
std::string commit_placed(const std::string& book_path, const std::string& sd_root, const PlacedRecord& fresh);

// Deletes a placed game's files and forgets it (the launcher's saves are
// never touched): paths that could not be removed.
std::vector<std::string> remove_placed(const std::string& book_path, const std::string& sd_root, const std::string& app_id,
                                       std::string* why);

}   // namespace lantern_app
