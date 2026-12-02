// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/recommend.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>

#include "library/seen.hpp"
#include "util/klog.hpp"

namespace library
{

namespace
{
// How much each signal counts in a suggestion's score.
constexpr double LIKE = 1.6, SERIES = 1.0, DEVELOPER = 0.5, GENRE = 0.6, QUALITY = 0.5, FRESH = 0.15;
constexpr double UNWANTED = 1.6;   // as much as a likeness: one cancels the other
// What a game already in the row takes off the next ones: of its series,
// by its developer, much like it (similar.json, from SIMILAR on).
constexpr double SAME_SERIES = 0.45, SAME_DEVELOPER = 0.75, MUCH_LIKE = 0.7;
constexpr int    SIMILAR = 60;

bool share(const std::vector<Trait>& a, const std::vector<Trait>& b)
{
    for (const Trait& x : a)
        for (const Trait& y : b)
            if (x.id == y.id) return true;
    return false;
}
constexpr size_t   MAX_SHARED_THEMES = 2;   // themes a likeness names

// A trait of `kinds` shared with the console's games: the weightiest such
// game's weight (relative), and the trait's label.
struct Shared
{
    double      weight = 0;
    std::string label;
};

Shared shared(const std::vector<Trait>& mine, const std::vector<Owned>& owned, const SignalBook& signals, double top,
              std::vector<Trait> GameSignals::*kind)
{
    Shared best;
    if (mine.empty() || top <= 0) return best;
    for (const Owned& o : owned) {
        const GameSignals* g = signals.find(o.id);
        if (!g || o.weight / top <= best.weight) continue;
        for (const Trait& t : g->*kind)
            if (std::any_of(mine.begin(), mine.end(), [&](const Trait& m) { return m.id == t.id; })) {
                best = { o.weight / top, t.label };
                break;
            }
    }
    return best;
}
}   // namespace

double quality_of(const Renown& r, int players_rating)
{
    return 0.5 * r.score / 100.0 + 0.3 * r.critics / 100.0 + 0.2 * players_rating / 100.0;
}

double owned_weight(uint64_t play_s, uint32_t launches, uint64_t last_played, uint64_t now)
{
    if (!play_s && !launches) return 0.3;
    double w = 1.0 + std::log2(1.0 + (double)play_s / 3600.0);
    if (last_played && now >= last_played && now - last_played < 30ULL * 86400) w *= 1.5;
    return w;
}

std::vector<Suggestion> recommend(const std::vector<Owned>& owned, const std::vector<Candidate>& candidates,
                                  const std::map<std::string, double>& genres, const SimilarBook& similar,
                                  const SignalBook& signals, const std::vector<uint64_t>& unwanted, uint32_t today,
                                  size_t max, const EditionBook& editions)
{
    const auto t0 = std::chrono::steady_clock::now();
    klog::debug("insights", "recommend: {} owned, {} candidates, {} unwanted, max {}", owned.size(), candidates.size(),
                unwanted.size(), max);
    // A game and its editions are one: none suggested when the console has
    // one of them, and among the candidates, the game rather than an edition.
    std::set<uint64_t> owned_games, candidate_ids;
    for (const Owned& o : owned) owned_games.insert(editions.game_of(o.id));
    for (const Candidate& c : candidates) candidate_ids.insert(c.id);

    double top = 0;
    for (const Owned& o : owned) top = std::max(top, o.weight);
    double genre_top = 0;
    for (const auto& g : genres) genre_top = std::max(genre_top, g.second);

    std::vector<Suggestion> out;
    for (const Candidate& c : candidates) {
        // One the player does not want: never; like one: less.
        if (std::ranges::contains(unwanted, c.id)) {
            klog::verbose("insights", "recommend: {:016X} left out, not wanted", c.id);
            continue;
        }
        const uint64_t game = editions.game_of(c.id);
        if (owned_games.contains(game) || (game != c.id && candidate_ids.contains(game))) {
            klog::verbose("insights", "recommend: {:016X} left out, owned or an edition of a candidate", c.id);
            continue;
        }
        double unlike = 0;
        for (uint64_t u : unwanted) unlike = std::max(unlike, similar.between(u, c.id) / 100.0);
        // Like the console's games: each one's likeness, by its weight.
        double   like = 0, like_best = 0;
        uint64_t because = 0;
        if (top > 0)
            for (const Owned& o : owned) {
                const int s = similar.between(o.id, c.id);
                if (!s) continue;
                const double part = (o.weight / top) * s / 100.0;
                like += part;
                if (part > like_best) like_best = part, because = o.id;
            }
        like = std::min(like, 1.0);
        // Its series and developers among the console's games'.
        const GameSignals* mine = signals.find(c.id);
        const Shared       series = mine ? shared(mine->series, owned, signals, top, &GameSignals::series) : Shared{};
        const Shared       developer = mine ? shared(mine->developers, owned, signals, top, &GameSignals::developers) : Shared{};
        // Its genres among the console's games', the weightiest.
        double      genre = 0;
        std::string genre_label;
        if (genre_top > 0)
            for (const std::string& g : c.genres) {
                const auto it = genres.find(g);
                if (it != genres.end() && it->second / genre_top > genre) genre = it->second / genre_top, genre_label = g;
            }
        // How good it is said to be: its renown, its critics, its players
        // (Steam's and IGDB's, the two as one when both are known).
        double quality = 0.5 * c.renown.score / 100.0 + 0.3 * c.renown.critics / 100.0;
        double players = 0;
        int    says = 0;
        if (mine && mine->steam.positive + mine->steam.negative >= STEAM_TRUSTED)
            players += (double)mine->steam.positive / (double)(mine->steam.positive + mine->steam.negative), says++;
        if (mine && mine->igdb.count >= IGDB_TRUSTED) players += mine->igdb.rating / 100.0, says++;
        if (says) quality += 0.2 * players / says;
        // Out in the last year: a little more.
        double fresh = 0;
        if (c.release_date && today) {
            const long days = days_between(c.release_date, today);
            if (days >= 0 && days < 365) fresh = 1.0 - days / 365.0;
        }

        const double parts[] = { LIKE * like, SERIES * series.weight, DEVELOPER * developer.weight, GENRE * genre,
                                 QUALITY * quality };
        const double score = parts[0] + parts[1] + parts[2] + parts[3] + parts[4] + FRESH * fresh - UNWANTED * unlike;
        // Nothing of the player's taste and little renown, or more like what
        // they do not want than anything: not worth saying.
        if (parts[0] + parts[1] + parts[2] + parts[3] <= 0 && quality < 0.3) {
            klog::verbose("insights", "recommend: {:016X} left out, no taste match and quality {:.2f}", c.id, quality);
            continue;
        }
        if (score <= 0) {
            klog::verbose("insights", "recommend: {:016X} left out, score {:.2f} (unlike {:.2f})", c.id, score, unlike);
            continue;
        }
        klog::verbose("insights",
                      "recommend: {:016X} score {:.2f} (like {:.2f} series {:.2f} dev {:.2f} genre {:.2f} quality {:.2f} fresh {:.2f})",
                      c.id, score, parts[0], parts[1], parts[2], parts[3], quality, fresh);
        Suggestion s;
        s.id = c.id;
        s.score = score;
        const size_t why = (size_t)(std::max_element(std::begin(parts), std::end(parts)) - std::begin(parts));
        switch (why) {
            case 0: s.reason = { Reason::Kind::Like, because, 0, "", "" }; break;
            case 1: s.reason = { Reason::Kind::Series, 0, 0, series.label, "" }; break;
            case 2: s.reason = { Reason::Kind::Developer, 0, 0, developer.label, "" }; break;
            case 3: s.reason = { Reason::Kind::Genre, 0, 0, genre_label, "" }; break;
            default: s.reason = { Reason::Kind::Popular, 0, 0, "", "" }; break;
        }
        // A series or a studio without a name says nothing: its likeness instead.
        if ((s.reason.kind == Reason::Kind::Series || s.reason.kind == Reason::Kind::Developer) && s.reason.label.empty())
            s.reason = because ? Reason{ Reason::Kind::Like, because, 0, "", "" } : Reason{ Reason::Kind::Popular, 0, 0, "", "" };
        if (s.reason.kind == Reason::Kind::Like) {
            for (const Owned& o : owned)
                if (o.id == s.reason.because) s.reason.hours = o.hours;
            // What they have in common: the IGDB themes of both, the game's order.
            const GameSignals* other = signals.find(s.reason.because);
            if (mine && other) {
                size_t n = 0;
                for (const Trait& t : mine->themes) {
                    if (n >= MAX_SHARED_THEMES) break;
                    if (std::ranges::none_of(other->themes, [&t](const Trait& o) { return o.id == t.id; })) continue;
                    s.reason.traits += (n++ ? ", " : "") + t.label;
                }
            }
        }
        out.push_back(std::move(s));
    }
    std::stable_sort(out.begin(), out.end(), [](const Suggestion& a, const Suggestion& b) { return a.score > b.score; });

    // Varied: the best one at a time, each counting against the next ones
    // like it (a few hundred candidates, a dozen picked).
    std::vector<Suggestion> row;
    std::vector<double>     kept(out.size(), 1.0);   // what is left of each one's score
    std::vector<bool>       taken(out.size(), false);
    while (row.size() < max) {
        size_t best = out.size();
        for (size_t i = 0; i < out.size(); i++)
            if (!taken[i] && (best == out.size() || out[i].score * kept[i] > out[best].score * kept[best])) best = i;
        if (best == out.size()) break;
        taken[best] = true;
        row.push_back(out[best]);
        // One cover a game: its other editions out.
        const uint64_t game = editions.game_of(out[best].id);
        for (size_t i = 0; i < out.size(); i++)
            if (!taken[i] && editions.game_of(out[i].id) == game) taken[i] = true;
        const GameSignals* picked = signals.find(out[best].id);
        for (size_t i = 0; i < out.size(); i++) {
            if (taken[i]) continue;
            const GameSignals* g = signals.find(out[i].id);
            if (picked && g && share(picked->series, g->series)) kept[i] *= SAME_SERIES;
            else if (picked && g && share(picked->developers, g->developers)) kept[i] *= SAME_DEVELOPER;
            if (similar.between(out[best].id, out[i].id) >= SIMILAR) kept[i] *= MUCH_LIKE;
        }
    }
    klog::debug("insights", "recommend: {} scored, {} picked in {} ms", out.size(), row.size(),
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    if (klog::enabled(session_log::VERBOSE))
        for (size_t i = 0; i < row.size(); i++)
            klog::verbose("insights", "recommend: pick #{} {:016X} score {:.2f} reason {}", i + 1, row[i].id, row[i].score,
                          (int)row[i].reason.kind);
    return row;
}

}   // namespace library
