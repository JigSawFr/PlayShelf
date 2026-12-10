// source/lantern_app/nup_place.cpp over a scripted network: a package placed
// through `.part` files and renamed after its SHA-256 matched (one file and
// parts), resumed from what a cut left, a wrong checksum that leaves nothing,
// a stop that keeps the parts; placed.json (schema, a newer one, unknown keys),
// an older version replaced only after the new one is in, a removal that
// stays under /Games/.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "check.h"
#include "fs.hpp"
#include "lantern_app/nup_place.hpp"
#include "temp_dir.hpp"

using namespace lantern_app;

namespace
{
constexpr uint64_t SIZE = 900'000;
constexpr const char* URL = "https://shelf.example.org/files/frost.nup";

std::string pseudo(uint64_t n, uint32_t salt)
{
    std::string s(n, '\0');
    uint32_t x = salt * 2654435761u + 1;
    for (auto& c : s) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        c = (char)(x >> 11);
    }
    return s;
}

std::span<const std::byte> bytes_of(const std::string& s)
{
    return {reinterpret_cast<const std::byte*>(s.data()), s.size()};
}

std::string hex_of(const std::string& s)
{
    lantern::Sha256 sha;
    sha.update(bytes_of(s));
    return std::string(lantern::to_hex(sha.finish()).data(), 64);
}

struct Server final : lantern::Transport
{
    std::string              body;
    std::vector<std::string> ranges;
    std::atomic<bool>*       stop_after_first = nullptr;   // set the stop flag once a body went out

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        std::string range;
        for (const auto& hd : r.headers)
            if (hd.name == "Range") range = std::string(hd.value);
        ranges.push_back(range);
        uint64_t first = 0, last = body.size() - 1;
        if (range.starts_with("bytes=")) {
            char* dash = nullptr;
            first = std::strtoull(range.c_str() + 6, &dash, 10);
            if (dash[1] != '\0') last = std::strtoull(dash + 1, nullptr, 10);   // "bytes=450000-" runs to the end
            if (!h.on_status(206) ||
                !h.on_header("Content-Range", "bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(body.size())))
                return {};
        } else if (!h.on_status(200)) {
            return {};
        }
        // In two pieces, so that a stop can fall between them.
        const size_t total = (size_t)(last - first + 1), half = total / 2;
        (void)h.on_body(bytes_of(body).subspan((size_t)first, half));
        if (stop_after_first) stop_after_first->store(true);
        (void)h.on_body(bytes_of(body).subspan((size_t)first + half, total - half));
        return {};
    }
};

struct Random final : lantern::RandomSource
{
    lantern::Result<void> fill(std::span<std::uint8_t> out) override
    {
        for (size_t i = 0; i < out.size(); i++) out[i] = (uint8_t)(i * 31 + 7);
        return {};
    }
};

struct Clock final : lantern::Clock
{
    std::int64_t unix_seconds() override { return 1'800'000'000; }
};

struct World
{
    TempDir              tmp{"nup_place"};
    Server               server;
    Random               random;
    Clock                clock;
    lantern::ServerTrust trust;
    std::unique_ptr<lantern::Client> client;
    PackageRequest       request;
    std::string          file;

    explicit World(const std::string& body)
    {
        file = body;
        server.body = body;
        lantern::ClientConfig config;
        config.origin = "https://shelf.example.org";
        config.user_agent = "PlayShelf/test";
        config.platform = "switch";
        config.random = &random;
        config.clock = &clock;
        config.trust = &trust;
        auto made = lantern::Client::create(server, config);
        client = std::make_unique<lantern::Client>(std::move(*made));
        request = {URL, body.size(), hex_of(body), {}};
    }
    std::string abs(const std::string& path) const { return tmp.path() + path; }
    std::string read(const std::string& path) const { return fs::content_of(abs(path)); }
    PlaceResult run(const std::vector<PlaceFile>& plan, const std::atomic<bool>* stop = nullptr)
    {
        return place_nup(*client, request, plan, tmp.path(), stop, nullptr);
    }
};

const std::vector<PlaceFile> ONE = { { "/Games/Frostline Tales [0100ABCD00010000][v0].nup", SIZE } };
const std::vector<PlaceFile> THREE = { { "/Games/Frostline Tales [0100ABCD00010000][v0].nup.001", 400'000 },
                                       { "/Games/Frostline Tales [0100ABCD00010000][v0].nup.002", 400'000 },
                                       { "/Games/Frostline Tales [0100ABCD00010000][v0].nup.003", 100'000 } };

void test_one_file()
{
    World w(pseudo(SIZE, 1));
    const PlaceResult r = w.run(ONE);
    CHECK(r.ok);
    CHECK(w.read(ONE[0].path) == w.file);
    CHECK(!fs::exists(w.abs(ONE[0].path + ".part")));   // renamed, nothing left that is not a package
}

void test_parts()
{
    World w(pseudo(SIZE, 2));
    const PlaceResult r = w.run(THREE);
    CHECK(r.ok);
    CHECK(r.files.size() == 3);
    CHECK(w.read(THREE[0].path) == w.file.substr(0, 400'000));
    CHECK(w.read(THREE[1].path) == w.file.substr(400'000, 400'000));
    CHECK(w.read(THREE[2].path) == w.file.substr(800'000));
    for (const auto& p : THREE) CHECK(!fs::exists(w.abs(p.path + ".part")));
}

void test_wrong_checksum_leaves_nothing()
{
    World w(pseudo(SIZE, 3));
    w.request.sha256 = std::string(64, '0');
    const PlaceResult r = w.run(THREE);
    CHECK(!r.ok);
    for (const auto& p : THREE) {
        CHECK(!fs::exists(w.abs(p.path)));
        CHECK(!fs::exists(w.abs(p.path + ".part")));
    }
}

void test_resume()
{
    World w(pseudo(SIZE, 4));
    // A cut left the first part whole and 50 000 bytes of the second.
    fs::write(w.abs(THREE[0].path + ".part"), w.file.substr(0, 400'000));
    fs::write(w.abs(THREE[1].path + ".part"), w.file.substr(400'000, 50'000));
    const PlaceResult r = w.run(THREE);
    CHECK(r.ok);
    CHECK(w.server.ranges.size() == 1 && w.server.ranges[0].starts_with("bytes=450000-"));
    CHECK(w.read(THREE[1].path) == w.file.substr(400'000, 400'000));
    CHECK(w.read(THREE[2].path) == w.file.substr(800'000));
}

void test_resume_of_another_file_fails_clean()
{
    World w(pseudo(SIZE, 5));
    fs::write(w.abs(ONE[0].path + ".part"), pseudo(100'000, 99));   // not this package's start
    const PlaceResult r = w.run(ONE);
    CHECK(!r.ok);   // the SHA-256 of the whole does not match
    CHECK(!fs::exists(w.abs(ONE[0].path)));
    CHECK(!fs::exists(w.abs(ONE[0].path + ".part")));   // so the next try starts over
}

void test_stop_keeps_parts()
{
    World w(pseudo(SIZE, 6));
    std::atomic<bool> stop{ false };
    w.server.stop_after_first = &stop;
    const PlaceResult r = w.run(THREE, &stop);
    CHECK(!r.ok && r.stopped);
    CHECK(fs::exists(w.abs(THREE[0].path + ".part")));   // what was written stays, for the next try
    CHECK(!fs::exists(w.abs(THREE[0].path)));
}

void test_plan_that_does_not_fit_is_refused()
{
    World w(pseudo(SIZE, 7));
    const PlaceResult r = w.run({ { "/Games/x.nup", SIZE - 1 } });
    CHECK(!r.ok && !r.why.empty());
    const PlaceResult out = w.run({ { "/atmosphere/contents/x", SIZE } });
    CHECK(!out.ok);   // never outside /Games/
    CHECK(!fs::exists(w.abs("/atmosphere/contents/x")));
}

void test_resumable_drops_a_set_that_does_not_fit()
{
    TempDir tmp("nup_resume");
    fs::write(tmp.path() + THREE[1].path + ".part", std::string(1000, 'a'));   // a second part with no first
    CHECK(resumable(THREE, tmp.path()) == 0);
    CHECK(!fs::exists(tmp.path() + THREE[1].path + ".part"));
    fs::write(tmp.path() + THREE[0].path + ".part", std::string(400'000, 'a'));
    fs::write(tmp.path() + THREE[1].path + ".part", std::string(10, 'b'));
    CHECK(resumable(THREE, tmp.path()) == 400'010);
    fs::write(tmp.path() + THREE[0].path + ".part", std::string(400'001, 'a'));   // larger than planned
    CHECK(resumable(THREE, tmp.path()) == 0);
}

void test_plan_names()
{
    const auto one = nup_plan("Frostline: Tales?", "0100ABCD00010000", 65536, 6'442'450'944ull, false);
    CHECK(one.size() == 1 && one[0].path == "/Games/Frostline Tales [0100ABCD00010000][v65536].nup");
    const auto two = nup_plan("Frostline Tales", "0100ABCD00010000", 0, 4'294'967'296ull, true);   // one byte over 4 GiB - 1
    CHECK(two.size() == 2 && two[0].size == 4'294'967'295ull && two[1].size == 1);
    CHECK(two[0].path.ends_with(".nup.001") && two[1].path.ends_with(".nup.002"));
    const auto under = nup_plan("Frostline Tales", "0100ABCD00010000", 0, 4'294'967'295ull, true);
    CHECK(under.size() == 1 && under[0].path.ends_with("[v0].nup"));
}

PlacedRecord record(int64_t version, std::vector<std::string> files)
{
    PlacedRecord r;
    r.app_id = "0100ABCD00010000";
    r.version_code = version;
    r.name = "Frostline Tales";
    r.server_uid = "srv";
    r.size = 5;
    r.files = std::move(files);
    return r;
}

void test_book_round_trip_and_newer()
{
    TempDir tmp("nup_book");
    const std::string path = tmp.path() + "/placed.json";
    PlacedBook b;
    CHECK(b.load(path) && b.all().empty());   // none yet
    b.put(record(3, { "/Games/a.nup" }));
    CHECK(b.save(path));
    PlacedBook c;
    CHECK(c.load(path));
    CHECK(c.find("0100ABCD00010000") && c.find("0100ABCD00010000")->version_code == 3);
    CHECK(c.versions().at("0100ABCD00010000") == 3);

    // A newer schema is read as empty and never written over.
    fs::write(path, "{\"schema\": 2, \"placed\": [{\"app_id\": \"0100ABCD00010000\"}]}");
    PlacedBook n;
    CHECK(n.load(path) && n.newer && n.all().empty());
    CHECK(!n.save(path));
    CHECK(fs::read(path).find("\"schema\": 2") != std::string::npos);
    CHECK(!commit_placed(path, tmp.path(), record(4, { "/Games/b.nup" })).empty());
    CHECK(fs::read(path).find("\"schema\": 2") != std::string::npos);
}

void test_book_keeps_unknown_keys()
{
    TempDir tmp("nup_keys");
    const std::string path = tmp.path() + "/placed.json";
    fs::write(path, "{\"schema\": 1, \"future\": {\"a\": 1}, \"placed\": [{\"app_id\": \"0100ABCD00010000\", \"version_code\": 1, "
                    "\"files\": [\"/Games/a.nup\"], \"note\": \"kept\"}]}");
    PlacedBook b;
    CHECK(b.load(path));
    CHECK(b.save(path));
    const std::string text = fs::read(path);
    CHECK(text.find("\"future\"") != std::string::npos);
    CHECK(text.find("\"note\"") != std::string::npos);
}

void test_commit_replaces_older_version_only_after()
{
    TempDir tmp("nup_commit");
    const std::string path = tmp.path() + "/placed.json";
    fs::write(tmp.path() + "/Games/Old [0100ABCD00010000][v0].nup.001", "old1");
    fs::write(tmp.path() + "/Games/Old [0100ABCD00010000][v0].nup.002", "old2");
    fs::write(tmp.path() + "/Games/Other [0100ABCD00020000][v0].nup", "other");   // another game: untouched
    CHECK(commit_placed(path, tmp.path(), record(0, { "/Games/Old [0100ABCD00010000][v0].nup.001", "/Games/Old [0100ABCD00010000][v0].nup.002" })).empty());
    fs::write(tmp.path() + "/Games/Old [0100ABCD00010000][v1].nup", "new");
    CHECK(commit_placed(path, tmp.path(), record(1, { "/Games/Old [0100ABCD00010000][v1].nup" })).empty());
    CHECK(!fs::exists(tmp.path() + "/Games/Old [0100ABCD00010000][v0].nup.001"));
    CHECK(!fs::exists(tmp.path() + "/Games/Old [0100ABCD00010000][v0].nup.002"));
    CHECK(fs::exists(tmp.path() + "/Games/Old [0100ABCD00010000][v1].nup"));
    CHECK(fs::exists(tmp.path() + "/Games/Other [0100ABCD00020000][v0].nup"));
    PlacedBook b;
    CHECK(b.load(path));
    CHECK(b.find("0100ABCD00010000")->version_code == 1 && b.find("0100ABCD00010000")->files.size() == 1);
}

void test_remove_stays_under_games()
{
    TempDir tmp("nup_remove");
    const std::string path = tmp.path() + "/placed.json";
    fs::write(tmp.path() + "/Games/a.nup", "a");
    fs::write(tmp.path() + "/atmosphere/precious", "keep me");
    fs::write(path, "{\"schema\": 1, \"placed\": [{\"app_id\": \"0100ABCD00010000\", \"version_code\": 1, "
                    "\"files\": [\"/Games/a.nup\", \"/atmosphere/precious\", \"/Games/../atmosphere/precious\"]}]}");
    std::string why;
    const auto  left = remove_placed(path, tmp.path(), "0100ABCD00010000", &why);
    CHECK(left.empty() && why.empty());
    CHECK(!fs::exists(tmp.path() + "/Games/a.nup"));
    CHECK(fs::exists(tmp.path() + "/atmosphere/precious"));   // a path outside /Games/ is never touched
    PlacedBook b;
    CHECK(b.load(path) && b.all().empty());
}
}   // namespace

int main()
{
    test_one_file();
    test_parts();
    test_wrong_checksum_leaves_nothing();
    test_resume();
    test_resume_of_another_file_fails_clean();
    test_stop_keeps_parts();
    test_plan_that_does_not_fit_is_refused();
    test_resumable_drops_a_set_that_does_not_fit();
    test_plan_names();
    test_book_round_trip_and_newer();
    test_book_keeps_unknown_keys();
    test_commit_replaces_older_version_only_after();
    test_remove_stays_under_games();
    CHECK_DONE("nup place: placement through .part files, parts, resume, the book passed");
}
