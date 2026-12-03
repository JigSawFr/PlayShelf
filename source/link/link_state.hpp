// link_state — what PlayShelf says of itself to Home Assistant, through the
// broker (boreale/<id>/playshelf/…): the `state` document (schema 1) and the
// orders it takes (`<entity>/set`). Pure: the downloads' queue and the
// console's figures in, JSON out, and a topic and a payload in, an order out;
// the part that talks to the agent is action/link_flow.
//
// The document is retained and small: the downloads' counts, the running
// one's progress (whole percents, so it does not change every second), the
// last game installed, the SD card's room, the version. A key added keeps
// the schema; a key that changes meaning raises it (AGENTS.md of the
// workbench, "Formats versionnés").
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "download/queue.hpp"

namespace link_state
{

constexpr int STATE_SCHEMA = 1;
constexpr const char* MODULE = "playshelf";

struct Summary
{
    uint32_t    pending = 0;     // not finished: waiting, running or paused
    uint32_t    running = 0;
    uint32_t    paused = 0;
    uint32_t    failed = 0;
    int         progress = -1;   // the running job's, 0..100; -1 when none runs or its size is unknown
    std::string last_installed;  // the last finished game's name in the queue, "" when none
    bool        free_known = false;
    uint64_t    free_bytes = 0;  // the SD card's
    std::string version;
};

// `running_done` / `running_total`: the running job's bytes (download_flow::live()).
Summary summarize(const std::vector<download::Job>& jobs, uint64_t running_done, uint64_t running_total,
                  bool free_known, uint64_t free_bytes, const std::string& version);

// The `state` document, one JSON object. The same summary gives the same text.
std::string state_json(const Summary& s);

enum class Order { None, PauseDownloads };

// The order a message below the module's level is: `sub` is the topic
// after `playshelf/` (e.g. "pause_downloads/set"), `payload` what came. A
// button is pressed with "PRESS"; anything else, another entity or an empty
// payload (a retained order cleared) is no order.
Order parse_order(std::string_view sub, std::string_view payload);

// What PlayShelf does as it does it, on `playshelf/event` (not retained, schema 1):
// a download finished or failed, the queue emptied. Told once, when it happens:
// `Watch` remembers each job's state between two looks at the queue, and a look
// gives the events since the last. The first look only learns (no event for
// what was already there); a job that disappears (removed by the user) says
// nothing. `queue_empty` follows a finished or failed job that left nothing
// waiting, running or paused.
constexpr int    EVENT_SCHEMA = 1;
constexpr size_t EVENT_REASON_MAX = 160;   // bytes of a failure's reason carried in the event

struct Event
{
    std::string type;     // "download_finished", "download_failed", "queue_empty"
    std::string title;    // the game's name, else the job's ("" for queue_empty)
    std::string reason;   // download_failed: why, cut short ("" otherwise)
    uint32_t    pending = 0;   // jobs left not finished (waiting, running or paused) once it happened
};

struct Watch
{
    bool                                   primed = false;
    std::map<std::string, download::State> seen;   // job id -> its state at the last look
};

std::vector<Event> watch_events(Watch& w, const std::vector<download::Job>& jobs);

// The `event` document: `ts` is the time it is told (seconds since 1970, 0 when the clock is not known).
// Empty when it does not fit the buffer.
std::string event_json(const Event& e, int64_t ts);

}   // namespace link_state
