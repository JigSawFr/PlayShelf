// link/link_state.cpp: the `state` document built from the downloads' queue
// (counts, the running job's whole percents, the last game finished, the SD
// card's room), what it holds when nothing is known, a name that needs
// escaping, and the orders it takes (the pause button, nothing else).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <cstring>

#include "check.h"
#include "link/link_state.hpp"

using namespace link_state;
using download::Job;
using download::State;

namespace
{
Job job(State state, const char* name, const char* game = "")
{
    Job j;
    j.id = name;
    j.name = name;
    j.game = game;
    j.state = state;
    return j;
}

bool has(const std::string& text, const char* part)
{
    return text.find(part) != std::string::npos;
}

void test_counts_and_progress()
{
    const std::vector<Job> jobs = {job(State::Done, "Old Quest · Update", "Old Quest"),
                                   job(State::Running, "Moon Racer"), job(State::Waiting, "Tiny Farm"),
                                   job(State::Paused, "Sky Fort"), job(State::Failed, "Dust Maze"),
                                   job(State::Done, "Pixel Cats")};
    const Summary s = summarize(jobs, 250, 1000, true, 5ull << 30, "1.4.0");
    CHECK(s.pending == 3 && s.running == 1 && s.paused == 1 && s.failed == 1);
    CHECK(s.progress == 25);
    CHECK(s.last_installed == "Pixel Cats");   // the last one finished, by the game's name else the job's
    CHECK(s.free_known && s.free_bytes == (5ull << 30) && s.version == "1.4.0");

    const std::string text = state_json(s);
    CHECK(has(text, "\"schema\":1") && has(text, "\"version\":\"1.4.0\""));
    CHECK(has(text, "\"downloads\":{\"pending\":3,\"running\":1,\"paused\":1,\"failed\":1,\"progress\":25}"));
    CHECK(has(text, "\"last_installed\":\"Pixel Cats\"") && has(text, "\"storage\":{\"free\":5368709120}"));
    CHECK(text == state_json(s));   // the same summary, the same text
}

void test_game_name_over_job_name()
{
    const Summary s = summarize({job(State::Done, "Old Quest · Update v3", "Old Quest")}, 0, 0, false, 0, "1.0.0");
    CHECK(s.last_installed == "Old Quest");
}

void test_nothing_known()
{
    const Summary s = summarize({}, 0, 0, false, 0, "1.0.0");
    CHECK(s.pending == 0 && s.progress == -1 && s.last_installed.empty() && !s.free_known);
    const std::string text = state_json(s);
    CHECK(has(text, "\"progress\":null") && has(text, "\"last_installed\":null") && has(text, "\"storage\":{\"free\":null}"));
    CHECK(has(text, "\"pending\":0"));
}

void test_progress_bounds()
{
    // Whole percents; a running job whose size is unknown has none; more done than total is full.
    const std::vector<Job> running = {job(State::Running, "A")};
    CHECK(summarize(running, 0, 0, false, 0, "v").progress == -1);
    CHECK(summarize(running, 10, 0, false, 0, "v").progress == -1);
    CHECK(summarize(running, 999, 1000, false, 0, "v").progress == 99);
    CHECK(summarize(running, 5000, 1000, false, 0, "v").progress == 100);
    // Nothing runs: the figures of a job that just ended say nothing.
    CHECK(summarize({job(State::Paused, "A")}, 500, 1000, false, 0, "v").progress == -1);
}

void test_escaping_and_size()
{
    const Summary s = summarize({job(State::Done, "He said \"hi\"\n\\ \xC3\xA9")}, 0, 0, false, 0, "1.0.0");
    const std::string text = state_json(s);
    CHECK(has(text, "He said \\\"hi\\\"\\n\\\\ ") && text.find('\n') == std::string::npos);
    // A name too long for the document: no document, rather than a cut one.
    const Summary big = summarize({job(State::Done, std::string(2000, 'x').c_str())}, 0, 0, false, 0, "1.0.0");
    CHECK(state_json(big).empty());
}

void test_orders()
{
    CHECK(parse_order("pause_downloads/set", "PRESS") == Order::PauseDownloads);
    CHECK(parse_order("pause_downloads/set", "") == Order::None);            // a retained order cleared
    CHECK(parse_order("pause_downloads/set", "press") == Order::None);
    CHECK(parse_order("pause_downloads/set", "PRESS ") == Order::None);
    CHECK(parse_order("other/set", "PRESS") == Order::None);
    CHECK(parse_order("pause_downloads", "PRESS") == Order::None);
    CHECK(parse_order("", "") == Order::None);
}
Job failed(const char* name, const char* why)
{
    Job j = job(State::Failed, name);
    j.error = why;
    return j;
}

void test_events()
{
    Watch w;
    // The first look only learns: nothing is told of what was already there.
    CHECK(watch_events(w, {job(State::Done, "Old"), job(State::Running, "A")}).empty());
    CHECK(watch_events(w, {job(State::Done, "Old"), job(State::Running, "A")}).empty());   // nothing changed
    // A finishes with B still waiting: finished, no empty queue.
    auto ev = watch_events(w, {job(State::Done, "Old"), job(State::Done, "A", "Moon Racer"), job(State::Waiting, "B")});
    CHECK(ev.size() == 1 && ev[0].type == "download_finished" && ev[0].title == "Moon Racer" && ev[0].pending == 1);
    // B fails, the last one: failed, then the queue is empty.
    ev = watch_events(w, {job(State::Done, "Old"), job(State::Done, "A", "Moon Racer"), failed("B", "no room")});
    CHECK(ev.size() == 2 && ev[0].type == "download_failed" && ev[0].reason == "no room" && ev[0].pending == 0);
    CHECK(ev[1].type == "queue_empty" && ev[1].pending == 0 && ev[1].title.empty());
    // Told once.
    CHECK(watch_events(w, {job(State::Done, "Old"), job(State::Done, "A", "Moon Racer"), failed("B", "no room")}).empty());
    // A failed job tried again then running: nothing. A job removed by the user: nothing, no empty queue.
    CHECK(watch_events(w, {job(State::Running, "B")}).empty());
    CHECK(watch_events(w, {}).empty());
    // A job added and finished between two looks is told as finished.
    ev = watch_events(w, {job(State::Done, "C")});
    CHECK(ev.size() == 2 && ev[0].type == "download_finished" && ev[1].type == "queue_empty");
}

void test_event_json()
{
    Watch w;
    watch_events(w, {job(State::Running, "A")});
    const auto ev = watch_events(w, {job(State::Done, "A", "He said \"hi\"")});
    CHECK(ev.size() == 2);
    const std::string text = event_json(ev[0], 1700000000);
    CHECK(has(text, "\"schema\":1") && has(text, "\"event_type\":\"download_finished\"") && has(text, "\"ts\":1700000000"));
    CHECK(has(text, "\"title\":\"He said \\\"hi\\\"\"") && has(text, "\"reason\":null") && has(text, "\"pending\":0"));
    CHECK(has(event_json(ev[1], 0), "\"event_type\":\"queue_empty\"") && has(event_json(ev[1], 0), "\"title\":null"));
    // A reason cut short at a character's edge, never in its middle; a title too long: no document.
    std::string long_reason(EVENT_REASON_MAX - 1, 'x');
    long_reason += "\xC3\xA9\xC3\xA9";   // two bytes a character, the cut falls inside the first one
    Watch w2;
    watch_events(w2, {job(State::Running, "A")});
    const auto cut = watch_events(w2, {failed("A", long_reason.c_str())});
    CHECK(cut.size() == 2 && cut[0].reason == std::string(EVENT_REASON_MAX - 1, 'x'));
    Event big;
    big.type = "download_finished";
    big.title = std::string(2000, 'x');
    CHECK(event_json(big, 0).empty());
}
}   // namespace

int main()
{
    test_counts_and_progress();
    test_game_name_over_job_name();
    test_nothing_known();
    test_progress_bounds();
    test_escaping_and_size();
    test_orders();
    test_events();
    test_event_json();
    return CHECK_DONE("link_state: counts, progress, last game, storage, escaping, orders and events assertions passed");
}
