// cache_purge — a cache folder's files past their life, removed. A cache
// file read only while it is fresh (action/nlib_flow: a game's details, a
// week) is otherwise never deleted: one file per game and language shown,
// growing slowly for good. Plain C++ for the host tests (tests/cache_purge).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <ctime>
#include <string>

namespace cache_purge
{

// The regular files of `dir` (not its sub-folders) whose name ends with
// `suffix` and whose last change is `max_age` seconds or more before `now`,
// removed; how many went. A missing folder is nothing to do; a file that
// cannot be removed is left (tried again at the next start).
size_t purge(const std::string& dir, const std::string& suffix, time_t max_age, time_t now);

}   // namespace cache_purge
