#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <map>
#include <iterator>
#include <set>
#include <string>
#include <unordered_set>
#include <vector>
#include <catch2/catch_test_macros.hpp>
#include "files.hpp"
#include "game_server.hpp"
#include "game_tables.hpp"
#include "installed_pack.hpp"
#include "item_files.hpp"
#include "packets/enemies.hpp"
#include "packets/finds.hpp"
#include "packets/learner.hpp"
#include "packets/links.hpp"
#include "packets/world.hpp"
#include "settings.hpp"
#include "recorded_messages.hpp"

namespace {
    const std::filesystem::path DATA = std::filesystem::path(__FILE__).parent_path() / "data" / "finds";

    // tests/data/finds/items: HoYoLAB's points around the cuts' objects and the game's rows for them
    std::shared_ptr<const ItemCatalog::Catalog> cut() {
        static std::shared_ptr<const ItemCatalog::Catalog> loaded = [] {
            std::string raw;
            if (!ItemFiles::pack(DATA / "items", raw))
                return std::shared_ptr<ItemCatalog::Catalog>();
            return ItemCatalog::load(raw);
        }();
        REQUIRE(loaded);
        return loaded;
    }

    // the cuts have no login, so 7.1's ids are known from the start
    Learner::Known known71() {
        Learner::Known known;
        known[""] = Learner::Shipped().at("7.1.0");
        return known;
    }

    struct Played {
        std::vector<Finds::Found> found;
        std::vector<World::Event> events;
    };

    // every find of the messages played from their start
    Played play(const std::vector<Messages::Message>& messages, std::shared_ptr<const ItemCatalog::Catalog> catalog,
        const Learner::Known& known, std::unordered_set<int32_t> done = {}, const GameServer::Server* server = nullptr,
        std::vector<Finds::Growing> growing = {}) {
        Learner::Learner learner(known);
        World::World world;
        Links::Links links(Finds::KnownLinks(catalog.get()));
        Finds::Finder finder(links);
        finder.SetCatalog(catalog);
        finder.SetDone(std::move(done), std::move(growing));
        finder.SetServer(server);
        Played played;
        std::vector<Learner::Event> in;
        std::vector<World::Event> events;
        for (const Messages::Message& m : messages) {
            learner.Feed(m, in);
            for (const Learner::Event& e : in)
                world.Feed(e, events);
            in.clear();
            for (const World::Event& e : events) {
                finder.Feed(e, world, played.found);
                played.events.push_back(e);
            }
            events.clear();
        }
        finder.Finish(world, played.found);
        return played;
    }

    Played play(const std::filesystem::path& messages, std::shared_ptr<const ItemCatalog::Catalog> catalog,
        const Learner::Known& known, std::unordered_set<int32_t> done = {}, const GameServer::Server* server = nullptr,
        std::vector<Finds::Growing> growing = {}) {
        return play(RecordedMessages::read(messages), catalog, known, std::move(done), server, std::move(growing));
    }

    // the installed pack with the enemies' tables (tests/data/finds/enemies)
    std::shared_ptr<const ItemCatalog::Catalog> enemyPack() {
        static std::shared_ptr<const ItemCatalog::Catalog> loaded = []() -> std::shared_ptr<const ItemCatalog::Catalog> {
            auto installed = installedPack();
            if (!installed || !installed->game.gadgetCount())
                return nullptr;
            auto pack = std::make_shared<ItemCatalog::Catalog>(*installed);
            if (!pack->game.read(GameTables::ENEMIES, Files::readText(DATA / "enemies" / "enemies.json"))
                || !pack->game.read(GameTables::TITLES, Files::readText(DATA / "enemies" / "titles.json")))
                return nullptr;
            return pack;
        }();
        return loaded;
    }

    // the cuts have no login, so 7.2's ids are known from the start
    Learner::Known known72() {
        Learner::Known known;
        known[""] = Learner::Shipped().at("7.2.0");
        return known;
    }

    std::vector<Finds::Found> kills(const std::vector<Finds::Found>& found) {
        std::vector<Finds::Found> out;
        std::copy_if(found.begin(), found.end(), std::back_inserter(out), [](const Finds::Found& f) { return f.how == Finds::How::Killed; });
        return out;
    }

    // the finds of a cut, with each of the learner's events changed before the World hears it
    template <typename Change>
    std::vector<Finds::Found> playChanged(const std::filesystem::path& messages, std::shared_ptr<const ItemCatalog::Catalog> catalog, Change change,
                                             const std::function<void(Finds::Finder&, const std::vector<Finds::Found>&)>& after = {},
                                             const GameServer::Server* server = nullptr,
                                             std::unordered_set<int32_t> done = {}, std::vector<Finds::Growing> growing = {}) {
        Learner::Learner learner(known72());
        World::World world;
        Links::Links links(Finds::KnownLinks(catalog.get()));
        Finds::Finder finder(links);
        finder.SetServer(server);
        finder.SetCatalog(catalog);
        finder.SetDone(std::move(done), std::move(growing));
        std::vector<Finds::Found> found;
        std::vector<Learner::Event> in;
        std::vector<World::Event> events;
        for (const Messages::Message& m : RecordedMessages::read(messages)) {
            learner.Feed(m, in);
            for (Learner::Event& e : in) {
                change(e);
                world.Feed(e, events);
            }
            in.clear();
            for (const World::Event& e : events) {
                size_t had = found.size();
                finder.Feed(e, world, found);
                if (after && found.size() > had)
                    after(finder, found);
            }
            events.clear();
        }
        finder.Finish(world, found);
        return found;
    }

    // the player's characters as another player's world gives them
    void guest(Learner::Event& e) {
        for (Learner::Avatar& a : e.avatars)
            a.peer = 2;
    }

    // 4:00 on America's clock on 2026-12-02
    const int64_t RESET = 1796202000;

    std::vector<int32_t> points(const std::vector<Finds::Found>& found) {
        std::vector<int32_t> out;
        for (const Finds::Found& f : found)
            out.push_back(f.point);
        return out;
    }
}

TEST_CASE("The Hydroculus and the Dendroculus picked up on the oculi cut are found", "[finds]") {
    std::vector<Finds::Found> found = play(DATA / "7.1-oculi.bin", cut(), known71()).found;
    REQUIRE(found.size() == 2);
    CHECK(found[0].how == Finds::How::PickedUp);
    CHECK(found[0].point == 53912);
    CHECK(found[0].type == 508);
    CHECK(found[0].gadget == 70590074);
    CHECK(found[0].group == 133409366);
    CHECK(found[0].config == 366001);
    CHECK(found[0].candidates.empty());
    CHECK(found[1].how == Finds::How::PickedUp);
    CHECK(found[1].point == 29159);
    CHECK(found[1].type == 403);
    CHECK(found[1].gadget == 70590063);
}

TEST_CASE("The mora chest opened on the stone pile cut is found, the Dendro Rock broken over it isn't", "[finds]") {
    std::vector<Finds::Found> found = play(DATA / "7.1-stonepile.bin", cut(), known71()).found;
    REQUIRE(found.size() == 1);
    CHECK(found[0].how == Finds::How::Opened);
    CHECK(found[0].point == 32859);
    CHECK(found[0].type == 359);
    CHECK(found[0].gadget == 70217020);
}

TEST_CASE("A Hydroculus that was there before listening isn't found when picked up", "[finds]") {
    Played played = play(DATA / "7.1-oculi-late.bin", cut(), known71());
    // its item still comes in the cut
    bool gotIt = false;
    for (const World::Event& e : played.events)
        if (e.what == World::What::GotItem)
            for (const auto& [item, count] : e.items)
                gotIt = gotIt || item == 107023;
    CHECK(gotIt);
    CHECK(played.found.empty());
}

TEST_CASE("Map items done before are passed over", "[finds]") {
    std::vector<Finds::Found> found = play(DATA / "7.1-oculi.bin", cut(), known71(), { 53912 }).found;
    CHECK(points(found) == std::vector<int32_t>{ 29159 });
}

TEST_CASE("Nothing is found without an items pack", "[finds]") {
    CHECK(play(DATA / "7.1-oculi.bin", nullptr, known71()).found.empty());
}

TEST_CASE("The finds on every recording", "[finds]") {
    std::vector<std::filesystem::path> recordings = RecordedMessages::recordings();
    auto catalog = installedPack();
    if (recordings.empty() || !catalog || !catalog->game.gadgetCount())
        SKIP("no recordings or no items pack with the game's tables on this PC");
    // the old found list (a473787) and the puzzles, each checked on HoYoLAB, and the 2026-11-21 and
    // 2026-11-22 plays, each ticked on the map right after it was done. The 0 on 11-22 is a Wooden Mora
    // Chest with two next to it, both ticked. On 11-24 every find was ticked by Markers itself and checked
    // by the player in game, the two 0s are the Wooden Mora Chests 65410 and 65411 opened one after the other.
    // The finds of things that grow back were checked by where they were picked against HoYoLAB's points,
    // not in game: the Starconch 4620 (10-14), the Violetgrass 65266 (11-21), the Kalpalata Lotus 30299 and
    // two ores (10-18 pickups2), the Qingxin 945 (10-19 puzzles, 11.5 units off, the only one within 40),
    // the Rimecurrants, Snowball Flowers and Flockingweed on 11-22. Each ore is a rock among more of its
    // kind, so it waits (0); the third rock mined there wasn't picked up before the end. The plants on
    // 11-22 grow a few to a map item, so most of them wait too. On g-s3-live every find was ticked by
    // Markers and checked by the player in game: a Frostfairy Flower, three ores, then a cluster of four
    // Crystal Chunk rocks under four map items (each 0 alone, Markers ticks all four) and a Cor Lapis.
    // On g-s4-live the player mined an Iron Chunk and a Crystal Chunk rock in the Wenut Tunnels (the
    // Iron Chunk grows back by the server's clock, not found without one; the Crystal Chunk's floor
    // isn't known without the minimap, so 0), then three Condessence rocks in Fontaine under three map
    // items: their rows say Crystal Chunk, the drops gave Condessence Crystal, each 0 alone. On
    // g-s4-unmark the player mined two Condessence rocks under two map items (0 each, both ticked), then
    // looked from the Fontaine viewpoint 56253, ticked on the map by hand. On g-s5-live the player opened
    // a Wooden Mora Chest floating on the water, its map item 56167 filed on HoYoLAB's underwater floor
    // but taken as on top (ticked by hand), then looked from the viewpoint 56252. With no map item within
    // the usual radius one is looked for further out, up to 25: three come out 0, each with another chest about as
    // near (2026-10-18_puzzles, 2026-11-21_a-s4-puzzles, 2026-11-22_play), and 65501 on 2026-11-22_play
    // at 10.1 is ticked. On 2026-11-26_session-09-12 the player ticked by hand the two Prime Ice
    // Constructs 104679 and 104680 a few seconds after opening each one's chest. On 2026-11-26_session-10-33
    // the snowball course 104640 is done at its chest, far down the slope from the launcher. A solved
    // puzzle's map item is looked for further out the same way: the whole Elemental Monument puzzle 29006
    // on 2026-10-19_puzzles, 12.5 from the nearest monument, and the Prime Ice Construct 104665 on
    // 2026-11-26_session-11-46, 12.6 from its chest, ticked by hand a few seconds after it was opened.
    // On 2026-11-26_session-11-06 and 2026-11-30_session-19-49 every find was ticked on the map right after
    // it was done, the puzzles by hand: the Prime Ice Construct 104669, the Mini Puzzle 104706 and the Prime
    // Ice Construct 104668 with the snowland fae, then in Fontaine the Jadewater Fruit 54102, the Energy
    // Transfer Terminals 54196 and 54197 and the Pneumousia Mechanism 54191. The chest 339001 opened on
    // session-10-33 is a Common Chest in a group with fae that was never locked, so it isn't 104706.
    // On 2026-12-01_session-10-05 every find was ticked on the map right after it was done, the Jadewater
    // Fruit 54094 by hand
    const std::map<std::string, std::vector<int32_t>> right = {
        { "2026-10-14_21-47", { 4831, 4620 } },
        { "2026-10-17_18-39", { 1305 } },
        { "2026-10-18_pickups2-check", { 53912, 29159, 30299, 0, 0 } },
        { "2026-10-18_puzzles", { 29061, 29109, 29065, 29064, 29111, 29009, 29010, 29008, 31126, 33000, 30581, 31326,
                                  29126, 0, 36953, 42155 } },
        { "2026-10-19_puzzles", { 2828, 2829, 945, 2795, 2816, 4739, 29189, 32803, 29190, 29342, 81509, 29006, 29142 } },
        { "2026-10-19_puzzles-live", { 72367 } },
        { "2026-10-19_puzzles-live-2", { 72279, 73946 } },
        { "2026-10-19_stonepile", { 32859 } },
        { "2026-11-21_a-s4-puzzles", { 65434, 64877, 64874, 65081, 0, 64804, 65046, 65047, 64994, 64949, 64971, 65266, 65069 } },
        { "2026-11-22_play", { 0, 65365, 64803, 64802, 64856, 64916, 64875, 65022, 0, 64798, 65450, 64799, 64876, 64800, 64921,
                               65435, 64920, 65502, 64868, 65436, 65501, 64969, 65048, 64898, 64805, 64970, 64806, 65367, 65368, 104473,
                               0, 0, 0, 0, 0, 0, 104610, 101909, 100876, 101692, 101693, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100812,
                               0, 0, 0, 0, 0, 104451, 0, 0, 101840, 0, 0, 101839, 101712, 101838, 0, 0, 0, 0, 0, 0, 101911, 0, 0,
                               0, 0, 101910, 0, 0, 0, 0 } },
        { "2026-11-24_g-s2-live", { 86295, 85997, 86071, 0, 0, 64852, 64813, 100836 } },
        { "2026-11-24_g-s3-live", { 101668, 5225, 1225, 664, 0, 0, 679, 0, 0 } },
        { "2026-11-25_g-s4-live", { 0, 0, 0, 0 } },
        { "2026-11-25_g-s4-unmark", { 0, 0, 56253 } },
        { "2026-11-25_g-s5-live", { 56167, 56252 } },
        { "2026-11-26_session-09-12", { 100856, 100857, 104679, 100909, 104680 } },
        { "2026-11-26_session-10-33", { 104454, 101912, 104521, 104640 } },
        { "2026-11-26_session-11-06", { 104669, 100858, 100855, 104453, 104706, 100813, 101890, 104668, 100814, 100815, 104449 } },
        { "2026-11-26_session-11-46", { 104665 } },
        { "2026-11-30_session-19-49", { 54102, 54196, 54976, 54191, 54197, 53911 } },
        { "2026-12-01_session-10-05", { 54022, 106943, 100774, 100773, 101831, 104672, 104639, 54149, 54094 } },
    };
    // on CI every recording with answers must be in the release
    if (RecordedMessages::onCI())
        for (const auto& [name, points] : right) {
            INFO(name);
            CHECK(std::filesystem::exists(RecordedMessages::RECORDINGS / name / "messages.bin"));
        }
    for (const std::filesystem::path& recording : recordings) {
        auto it = right.find(recording.filename().string());
        std::vector<int32_t> expected = it == right.end() ? std::vector<int32_t>() : it->second;
        INFO(recording.filename().string());
        CHECK(points(play(recording / "messages.bin", catalog, Learner::Shipped()).found) == expected);
    }
}

TEST_CASE("A rock whose row says Crystal Chunk is found by what its drop gave, Condessence Crystal", "[finds]") {
    std::filesystem::path folder;
    for (const std::filesystem::path& recording : RecordedMessages::recordings())
        if (recording.filename() == "2026-11-25_g-s4-live") folder = recording;
    auto catalog = installedPack();
    if (folder.empty() || !catalog || !catalog->game.knowsRanks())
        SKIP("no 2026-11-25_g-s4-live recording or no items pack with ranks on this PC");
    std::vector<Finds::Found> found = play(folder / "messages.bin", catalog, Learner::Shipped()).found;
    REQUIRE(found.size() == 4);
    // the three rocks of group 133412143 by the lake, each with the three map items there
    for (size_t i = 1; i < 4; i++) {
        INFO(i);
        CHECK(found[i].gadget == 70520042);
        CHECK(found[i].item == 101009);
        CHECK(found[i].type == 507);
        std::vector<int32_t> candidates = found[i].candidates;
        std::sort(candidates.begin(), candidates.end());
        CHECK(candidates == std::vector<int32_t>{ 58399, 58400, 58401 });
    }
    // the Wenut Tunnels one is a plain Crystal Chunk
    CHECK(found[0].gadget == 70520003);
    CHECK(found[0].type == 16);
}

TEST_CASE("A viewpoint looked from is found as it goes, its map item the Viewpoint the player ticked", "[finds]") {
    std::filesystem::path folder;
    for (const std::filesystem::path& recording : RecordedMessages::recordings())
        if (recording.filename() == "2026-11-25_g-s4-unmark") folder = recording;
    auto catalog = installedPack();
    if (folder.empty() || !catalog || !catalog->game.gadgetCount())
        SKIP("no 2026-11-25_g-s4-unmark recording or no items pack with the game's tables on this PC");
    std::vector<Finds::Found> found = play(folder / "messages.bin", catalog, Learner::Shipped()).found;
    REQUIRE(found.size() == 3);
    // the game's ViewCodex row 70500008 is this object, in Fontaine
    const Finds::Found& viewpoint = found[2];
    CHECK(viewpoint.how == Finds::How::Used);
    CHECK(viewpoint.gadget == 70800028);
    CHECK(viewpoint.group == 133402856);
    CHECK(viewpoint.config == 856001);
    CHECK(viewpoint.type == Links::VIEWPOINT);
    CHECK(viewpoint.point == 56253);
    CHECK(viewpoint.candidates.empty());
    CHECK(viewpoint.backAt == 0);
    // done before, it's passed over
    CHECK(points(play(folder / "messages.bin", catalog, Learner::Shipped(), { 56253 }).found) == std::vector<int32_t>{ 0, 0 });
    // gone with reason 2 without the player's interact, it isn't found
    std::vector<Messages::Message> messages = RecordedMessages::read(folder / "messages.bin");
    messages.erase(std::remove_if(messages.begin(), messages.end(),
        [](const Messages::Message& m) { return m.id == 1891 && m.direction == Frames::Direction::Sent; }), messages.end());
    CHECK(points(play(messages, catalog, Learner::Shipped()).found) == std::vector<int32_t>{ 0, 0 });
}

TEST_CASE("Every ViewPoint gadget of the game's tables is used and linked to the Viewpoint", "[finds]") {
    auto catalog = installedPack();
    if (!catalog || !catalog->game.gadgetCount())
        SKIP("no items pack with the game's tables on this PC");
    Links::Known viewpoints = Links::Viewpoints(*catalog);
    // all 233 viewpoints of 7.2 use this one
    CHECK(viewpoints.count(70800028));
    for (auto& [gadget, type] : viewpoints)
        CHECK(type == Links::VIEWPOINT);
    CHECK(Links::RouteOf(70800028, catalog->game) == Links::Route::Used);
    // named like it, but a plain Gadget
    CHECK(Links::RouteOf(70800029, catalog->game) == Links::Route::None);
    CHECK(Finds::KnownLinks(catalog.get()).at(70800028) == Links::VIEWPOINT);
    CHECK(Links::TypesOf(*catalog).used == std::unordered_set<int>{ Links::VIEWPOINT });
}

TEST_CASE("Pickups that grow back sit further than RADIUS from their map item, within PICKUP_RADIUS", "[finds]") {
    auto catalog = installedPack();
    if (!catalog || !catalog->game.knowsRanks()) SKIP("no items pack with ranks on this PC");
    // a picked plant (item 100031) 11.5 from its map item, a Crystal Chunk rock 10.2 from its map item
    const std::map<std::string, std::pair<int32_t, double>> far = {
        { "2026-10-19_puzzles", { 945, 11.5 } },
        { "2026-11-24_g-s3-live", { 5225, 10.2 } },
    };
    int seen = 0;
    for (const std::filesystem::path& recording : RecordedMessages::recordings()) {
        auto it = far.find(recording.filename().string());
        if (it == far.end()) continue;
        INFO(recording.filename().string());
        bool there = false;
        for (const Finds::Found& f : play(recording / "messages.bin", catalog, Learner::Shipped()).found) {
            if (f.point != it->second.first) continue;
            const ItemCatalog::Point* p = catalog->point(f.point);
            REQUIRE(p);
            double d = std::hypot(p->x - f.x, p->y - f.y);
            CHECK(f.backAt > 0);
            CHECK(d > Links::RADIUS);
            CHECK(d < Finds::PICKUP_RADIUS);
            CHECK(std::abs(d - it->second.second) < 0.1);
            there = true;
        }
        CHECK(there);
        seen++;
    }
    if (!seen) SKIP("none of the recordings on this PC");
}

TEST_CASE("Every drop on the recordings lies well within PICKUP_RADIUS of the gather point it came from", "[finds]") {
    // the drop (an object with no group) and its gone gather point within SAME_MOMENT: on the recordings
    // of 2026-10 to 2026-11 the furthest is 7.9 from its rock (an ore chunk on 2026-11-22_play)
    double furthest = 0;
    int drops = 0;
    for (const std::filesystem::path& recording : RecordedMessages::recordings()) {
        Learner::Learner learner(Learner::Shipped());
        World::World world;
        std::vector<Learner::Event> in;
        std::vector<World::Event> events, gone;
        for (const Messages::Message& m : RecordedMessages::read(recording / "messages.bin")) {
            learner.Feed(m, in);
            for (const Learner::Event& e : in) world.Feed(e, events);
            in.clear();
            for (const World::Event& e : events) {
                if (e.what == World::What::Left && e.reason == 2 && e.object.group && e.object.hasPos) gone.push_back(e);
                if (e.what != World::What::Appeared || e.object.group || !e.object.hasPos) continue;
                double best = -1;
                for (const World::Event& g : gone) {
                    if ((g.ms > e.ms ? g.ms - e.ms : e.ms - g.ms) > Finds::SAME_MOMENT) continue;
                    double d = std::hypot((double)g.object.pos.x - e.object.pos.x, (double)g.object.pos.z - e.object.pos.z);
                    if (best < 0 || d < best) best = d;
                }
                if (best < 0) continue;
                furthest = std::max(furthest, best);
                drops++;
            }
            events.clear();
        }
    }
    if (!drops) SKIP("no recordings with drops on this PC");
    CHECK(drops >= 44);
    CHECK(furthest < 8);
    CHECK(furthest < Finds::PICKUP_RADIUS / 1.5);
}

TEST_CASE("A local specialty picked on a recording is back 48 h after the pickup", "[finds]") {
    std::filesystem::path folder;
    for (const std::filesystem::path& recording : RecordedMessages::recordings())
        if (recording.filename() == "2026-10-14_21-47") folder = recording;
    auto catalog = installedPack();
    if (folder.empty() || !catalog || !catalog->game.knowsRanks())
        SKIP("no 2026-10-14_21-47 recording or no items pack with ranks on this PC");
    std::vector<Finds::Found> found = play(folder / "messages.bin", catalog, Learner::Shipped()).found;
    REQUIRE(found.size() == 2);
    // the Starconch, picked at 1792007349675 ms
    CHECK(found[1].point == 4620);
    CHECK(found[1].item == 100033);
    CHECK(found[1].backAt == 1792007349 + 48 * 3600);
    // the chest doesn't grow back
    CHECK(found[0].backAt == 0);
}

namespace {
    // the 2026-10-14_21-47 recording, with its Starconch's object
    std::filesystem::path starconchRecording() {
        for (const std::filesystem::path& recording : RecordedMessages::recordings())
            if (recording.filename() == "2026-10-14_21-47") return recording / "messages.bin";
        return {};
    }

    // well after the recording
    constexpr int64_t LATER = 1792007349 + 48 * 3600;
}

TEST_CASE("A grow-back object given as waiting that the recording shows is back, and found again when picked", "[finds]") {
    std::filesystem::path messages = starconchRecording();
    auto catalog = installedPack();
    if (messages.empty() || !catalog || !catalog->game.knowsRanks())
        SKIP("no 2026-10-14_21-47 recording or no items pack with ranks on this PC");
    Finds::Found starconch = play(messages, catalog, Learner::Shipped()).found.at(1);
    REQUIRE(starconch.point == 4620);
    // as if it was picked two days before and its time wasn't up yet: the game sent it, so it's back
    std::vector<Finds::Found> found = play(messages, catalog, Learner::Shipped(), { 4620 }, nullptr,
        { { starconch.group, starconch.config, { 4620 }, LATER } }).found;
    REQUIRE(found.size() == 3);
    CHECK(found[0].how == Finds::How::Back);
    CHECK(found[0].group == starconch.group);
    CHECK(found[0].config == starconch.config);
    CHECK(found[0].point == 0);
    CHECK(found[0].ms < starconch.ms);
    // the pickup after it is found again
    CHECK(found[2].point == 4620);
}

TEST_CASE("A hand tick doesn't hide a grow-back pickup, a tick waiting to grow back does", "[finds]") {
    std::filesystem::path messages = starconchRecording();
    auto catalog = installedPack();
    if (messages.empty() || !catalog || !catalog->game.knowsRanks())
        SKIP("no 2026-10-14_21-47 recording or no items pack with ranks on this PC");
    // ticked with no back time: the object being there shows the tick is out of date
    std::vector<Finds::Found> found = play(messages, catalog, Learner::Shipped(), { 4620 }).found;
    REQUIRE(found.size() == 2);
    CHECK(found[1].point == 4620);
    // waiting to grow back, by its point only (an older tick with no object): passed over
    found = play(messages, catalog, Learner::Shipped(), { 4620 }, nullptr, { { 0, 0, { 4620 }, LATER } }).found;
    for (const Finds::Found& f : found)
        CHECK(f.point != 4620);
}

TEST_CASE("Cooking ingredients picked on a recording are found only with a server, back at 0:00 on its clock", "[finds]") {
    std::filesystem::path folder;
    for (const std::filesystem::path& recording : RecordedMessages::recordings())
        if (recording.filename() == "2026-10-18_puzzles") folder = recording;
    auto catalog = installedPack();
    if (folder.empty() || !catalog || !catalog->game.knowsRanks())
        SKIP("no 2026-10-18_puzzles recording or no items pack with ranks on this PC");
    auto grows = [](const std::vector<Finds::Found>& found) {
        std::vector<int32_t> out;
        for (const Finds::Found& f : found)
            if (f.backAt) out.push_back(f.point);
        return out;
    };
    CHECK(grows(play(folder / "messages.bin", catalog, Learner::Shipped()).found).empty());
    std::vector<Finds::Found> found = play(folder / "messages.bin", catalog, Learner::Shipped(), {}, GameServer::find("europe")).found;
    // the Starshroom, the Mint, three Sumeru Roses, two Harra Fruits and four Zaytun Peaches, each 2 to 9
    // map units from the map item, checked on HoYoLAB's points. The fruits of a kind hang under one map
    // item, each but the last can't tell it from the next one (0), the last takes it
    CHECK(grows(found) == std::vector<int32_t>{ 40321, 40272, 31662, 31661, 31660, 0, 35765, 0, 0, 0, 35769 });
    // all picked on 2026-10-18 before 23:00 UTC, back at 0:00 in Europe (UTC+1)
    for (const Finds::Found& f : found)
        if (f.backAt) CHECK(f.backAt == 1792364400);
}

TEST_CASE("A Wooden Mora Chest opened next to another gives both map items and the other chest as its rival", "[finds]") {
    std::filesystem::path recording;
    for (const std::filesystem::path& each : RecordedMessages::recordings())
        if (each.filename() == "2026-11-22_play")
            recording = each;
    auto catalog = installedPack();
    if (recording.empty() || !catalog || !catalog->game.gadgetCount())
        SKIP("no 2026-11-22_play recording or no items pack with the game's tables on this PC");
    std::vector<Finds::Found> found = play(recording / "messages.bin", catalog, Learner::Shipped()).found;
    REQUIRE(found.size() >= 2);
    // 67006 was opened first while 67005 stood about as near to 65365
    CHECK(found[0].point == 0);
    CHECK(found[0].type == 129);
    CHECK(found[0].group == 133114067);
    CHECK(found[0].config == 67006);
    CHECK(found[0].candidates == std::vector<int32_t>{ 65365, 65366 });
    CHECK(found[0].rivals == std::vector<std::pair<uint32_t, uint32_t>>{ { 133114067, 67005 } });
    CHECK(found[1].point == 65365);
    CHECK(found[1].config == 67005);
    CHECK(found[1].rivals.empty());
}

namespace {
    std::filesystem::path tempFolder(const std::string& name) {
        std::filesystem::path folder = std::filesystem::temp_directory_path()
            / (name + "-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        return folder;
    }

    // the finds cut with game/links.json holding text
    std::shared_ptr<const ItemCatalog::Catalog> withLinks(const std::string& text) {
        std::filesystem::path folder = tempFolder("finds-links-test");
        std::filesystem::copy(DATA / "items", folder, std::filesystem::copy_options::recursive);
        REQUIRE(Files::writeFile(folder / "game" / "links.json", text));
        std::string raw;
        bool packed = ItemFiles::pack(folder, raw);
        std::filesystem::remove_all(folder);
        REQUIRE(packed);
        auto catalog = ItemCatalog::load(raw);
        REQUIRE(catalog);
        return catalog;
    }
}

TEST_CASE("The types found by themselves are the links' types, the puzzle chests and the puzzles", "[finds]") {
    CHECK(Finds::AutoTypes({}) == std::set<int>{ 18, 64, 69, 70, 71, 75, 79, 407, 499, 542, 544, 836, 879 });
    CHECK(Finds::AutoTypes({ { 70211001, 17 }, { 70211002, 17 }, { 73094157, 833 } })
        == std::set<int>{ 17, 18, 64, 69, 70, 71, 75, 79, 407, 499, 542, 544, 833, 836, 879 });
    auto pack = installedPack();
    REQUIRE(pack);
    if (!ItemCatalog::current() || !ItemCatalog::current()->game.gadgetCount())
        ItemCatalog::publish(std::make_shared<ItemCatalog::Catalog>(*pack));
    REQUIRE(ItemCatalog::current()->game.gadgetCount());
    Settings::readGameTraffic = false;
    CHECK(Finds::AutoTypesNow().empty());
    uint64_t off = Finds::AutoTypesVersion();
    Settings::readGameTraffic = true;
    std::set<int> now = Finds::AutoTypesNow();
    CHECK(Finds::AutoTypesVersion() != off);
    // the shipped ones and the Viewpoint are in, Dendro Rocks and what grows back aren't
    for (int type : { 17, 44, 45, 269, 129, 359, 838, 356, 128, 5, 6, 194, 403, 508, 626, 694, 833, 141, 472, 85 }) {
        INFO(type);
        CHECK(now.count(type));
    }
    CHECK(!now.count(415));
    uint64_t version = Finds::AutoTypesVersion();
    CHECK(Finds::AutoTypesVersion() == version);
    Settings::readGameTraffic = false;
}

TEST_CASE("The pack's links come before the shipped ones, then the chests by their names", "[finds]") {
    Links::Known known = Finds::KnownLinks(withLinks("[{\"gadget\": 70590074, \"type\": 17}, {\"gadget\": 1, \"type\": 44}]").get());
    CHECK(known.at(70590074) == 17);
    CHECK(known.at(1) == 44);
    CHECK(known.at(70590063) == 403);
    Links::Known byName = Links::ChestsByName(cut()->game);
    Links::Known shipped = Links::Shipped();
    shipped.insert(byName.begin(), byName.end());
    CHECK(known.size() == shipped.size() + 1);
    CHECK(Finds::KnownLinks(withLinks("not json").get()) == shipped);
    CHECK(Finds::KnownLinks(cut().get()) == shipped);
    CHECK(Finds::KnownLinks(nullptr) == Links::Shipped());
}

TEST_CASE("Every chest of the game's tables gets its type by name, the shipped ones agree", "[finds]") {
    auto catalog = installedPack();
    if (!catalog || !catalog->game.gadgetCount())
        SKIP("no items pack with the game's tables on this PC");
    Links::Known byName = Links::ChestsByName(catalog->game);
    // 7.2 has 118 such chests, a later version more
    CHECK(byName.size() >= 118);
    // named Lv4, they sit on Remarkable Chest markers
    const std::set<uint32_t> remarkable = { 70211150, 70211151, 73174106 };
    for (auto& [gadget, type] : Links::Shipped()) {
        auto named = byName.find(gadget);
        if (named == byName.end())
            continue;
        INFO("gadget " << gadget);
        CHECK((remarkable.count(gadget) ? type == 269 : named->second == type));
    }
    // Snezhnaya's, the ones under water and on land and water, and the frozen ones are in
    CHECK(byName.at(73174100) == 44);
    CHECK(byName.at(70211199) == 46);
    CHECK(byName.at(70211189) == 45);
    CHECK(byName.at(70211104) == 75);
}

TEST_CASE("The learned file's votes come back, and one that doesn't read is kept aside", "[finds]") {
    std::filesystem::path folder = tempFolder("finds-votes-test");
    std::filesystem::path file = folder / "learned-links.json";
    Links::Links saved;
    saved.Cast(70590074, 133409366, 366001, { 508, 53912, 1.5 });
    saved.Cast(70590074, 133409180, 180003, { 508, 53900, 2.0 });
    REQUIRE(saved.TypeOf(70590074) == 508);
    REQUIRE(Files::writeFile(file, saved.ToJson()));

    Links::Links loaded;
    Finds::LoadVotes(file, loaded);
    CHECK(loaded.TypeOf(70590074) == 508);
    CHECK(loaded.ToJson() == saved.ToJson());

    Links::Links none;
    Finds::LoadVotes(folder / "missing.json", none);
    CHECK(none.Learned().empty());

    REQUIRE(Files::writeFile(file, "not json"));
    Links::Links fresh;
    Finds::LoadVotes(file, fresh);
    CHECK(fresh.Learned().empty());
    CHECK(!std::filesystem::exists(file));
    CHECK(Files::readText(folder / "learned-links.json.broken") == "not json");
    std::filesystem::remove_all(folder);
}

TEST_CASE("The overlay's own record says a picked Starconch grew back only once it has, and lets it go when marked again", "[finds]") {
    std::filesystem::path folder;
    for (const std::filesystem::path& recording : RecordedMessages::recordings())
        if (recording.filename() == "2026-10-14_21-47") folder = recording;
    auto catalog = installedPack();
    if (folder.empty() || !catalog || !catalog->game.knowsRanks())
        SKIP("no 2026-10-14_21-47 recording or no items pack with ranks on this PC");
    std::vector<Finds::Found> found = play(folder / "messages.bin", catalog, Learner::Shipped()).found;
    REQUIRE(found.size() == 2);
    const int64_t picked = 1792007349, back = picked + 48 * 3600;

    Finds::GrowingRecord record;
    for (const Finds::Found& f : found) record.Add(f, picked);
    // the chest doesn't grow back, the Starconch does
    CHECK(record.Size() == 1);
    CHECK_FALSE(record.AllBack({ 4620 }, back - 1));
    CHECK(record.AllBack({ 4620 }, back));
    // a point it never found, or the chest, isn't vouched for, and neither is a list holding one
    CHECK_FALSE(record.AllBack({ 4831 }, back));
    CHECK_FALSE(record.AllBack({ 4620, 4831 }, back));
    CHECK_FALSE(record.AllBack({}, back));

    // saved and read back the same, and let go a month after it was back
    Finds::GrowingRecord saved;
    saved.FromJson(record.ToJson(), back);
    CHECK(saved.AllBack({ 4620 }, back));
    saved.FromJson(record.ToJson(), back + Finds::GrowingRecord::FORGET + 1);
    CHECK(saved.Size() == 0);
    saved.FromJson("not json", back);
    CHECK(saved.Size() == 0);

    // its object seen again: back at once
    Finds::Found again = found[1];
    again.how = Finds::How::Back;
    again.point = 0;
    CHECK(record.Add(again, picked + 3600));
    CHECK(record.AllBack({ 4620 }, picked + 3600));

    // unmarked on one site, it still vouches for the next
    CHECK(record.AllBack({ 4620 }, back));
    // marked again: nothing to vouch for any more
    CHECK(record.Marked({ 4620 }, back));
    CHECK_FALSE(record.AllBack({ 4620 }, back));
    CHECK_FALSE(record.Marked({ 4620 }, back));

    // one still to come back is a new find's, marking it keeps it
    Finds::GrowingRecord fresh;
    for (const Finds::Found& f : found) fresh.Add(f, picked);
    CHECK_FALSE(fresh.Marked({ 4620 }, picked + 60));
    CHECK(fresh.AllBack({ 4620 }, back));
}

TEST_CASE("Three rocks on the same three map items: any of them seen again makes the map items back", "[finds]") {
    std::filesystem::path folder;
    for (const std::filesystem::path& recording : RecordedMessages::recordings())
        if (recording.filename() == "2026-11-25_g-s4-live") folder = recording;
    auto catalog = installedPack();
    if (folder.empty() || !catalog || !catalog->game.knowsRanks())
        SKIP("no 2026-11-25_g-s4-live recording or no items pack with ranks on this PC");
    std::vector<Finds::Found> found = play(folder / "messages.bin", catalog, Learner::Shipped()).found;
    REQUIRE(found.size() == 4);
    for (int first = 1; first < 4; first++) {
        INFO(first);
        Finds::GrowingRecord record;
        for (size_t i = 1; i < 4; i++) record.Add(found[i], 1);
        REQUIRE(record.Size() == 3);
        const int64_t soon = 3600;
        CHECK_FALSE(record.AllBack({ 58399, 58400, 58401 }, soon));
        Finds::Found again = found[first];
        again.how = Finds::How::Back;
        again.candidates.clear();
        record.Add(again, soon);
        CHECK(record.AllBack({ 58399, 58400, 58401 }, soon));
        // and saved and read back, it still knows every rock
        Finds::GrowingRecord saved;
        for (size_t i = 1; i < 4; i++) saved.Add(found[i], 1);
        Finds::GrowingRecord read;
        read.FromJson(saved.ToJson(), 1);
        read.Add(again, soon);
        CHECK(read.AllBack({ 58399, 58400, 58401 }, soon));
    }
}

TEST_CASE("Each Prime Ice Construct of one group is found at its own chest", "[finds]") {
    auto catalog = installedPack();
    std::filesystem::path folder = std::filesystem::path(__FILE__).parent_path() / "recordings" / "2026-11-26_session-09-12";
    if (RecordedMessages::onCI())
        REQUIRE(std::filesystem::exists(folder / "messages.bin"));
    if (!std::filesystem::exists(folder / "messages.bin") || !catalog || !catalog->game.gadgetCount())
        SKIP("no recording or no items pack with the game's tables on this PC");
    // both constructs are in the game's group 133711012, their map items 29 apart; the player
    // ticked 104679 after the chest 12070 and 104680 after the chest 12071
    std::vector<std::pair<uint32_t, int32_t>> constructs;
    for (const Finds::Found& f : play(folder / "messages.bin", catalog, Learner::Shipped()).found)
        if (f.type == Puzzles::PRIME_ICE) {
            CHECK(f.group == 133711012);
            CHECK(f.candidates.empty());
            constructs.push_back({ f.config, f.point });
        }
    CHECK(constructs == std::vector<std::pair<uint32_t, int32_t>>{ { 12070, 104679 }, { 12071, 104680 } });
}

TEST_CASE("The Ruin Drake killed on the drake cut is found where it was born", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    std::vector<Finds::Found> found = kills(play(DATA / "7.2-drake.bin", catalog, known72()).found);
    REQUIRE(found.size() == 1);
    CHECK(found[0].point == 30143);
    CHECK(found[0].type == 388);
    CHECK(found[0].gadget == 24030201);
    CHECK(found[0].group == 133302494);
    CHECK(found[0].config == 494001);
    CHECK(found[0].candidates.empty());
}

TEST_CASE("An enemy whose map item is done isn't found, and neither is the next one over", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    // waiting to come back, by another object
    std::vector<Finds::Growing> waiting = { { 133302494, 494099, { 30143 }, INT64_MAX } };
    CHECK(kills(play(DATA / "7.2-drake.bin", catalog, known72(), { 30143 }, nullptr, waiting).found).empty());
    // camp 342's hilichurls: 342006 was born on 4095, 342007 near it and 4058
    waiting = { { 133002342, 342099, { 4095 }, INT64_MAX } };
    std::vector<Finds::Found> found = kills(play(DATA / "7.2-camps.bin", catalog, known72(), { 4095 }, nullptr, waiting).found);
    REQUIRE(!found.empty());
    CHECK(found[0].config == 342007);
    CHECK(found[0].point == 0);
    CHECK(found[0].candidates == std::vector<int32_t>{ 4058 });
    // 342006's own map item is done, so its kill can't tell whose 4058 is
    CHECK(std::find(found[0].rivals.begin(), found[0].rivals.end(), std::pair<uint32_t, uint32_t>(133002342, 342006)) == found[0].rivals.end());
    for (const Finds::Found& f : found)
        CHECK(f.config != 342006);
}

TEST_CASE("A map item of this run's kills ticked since doesn't count as an enemy come back", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    // 806 may be 82351, ticked before 803 is killed, which is 82351 or 82352
    auto tick = [](Finds::Finder& finder, const std::vector<Finds::Found>& found) {
        if (found.back().config == 807)
            finder.SetDone({ 82351 });
    };
    std::vector<Finds::Found> found = kills(playChanged(DATA / "7.2-camps.bin", catalog, [](Learner::Event&) {}, tick));
    auto it = std::find_if(found.begin(), found.end(), [](const Finds::Found& f) { return f.config == 803; });
    REQUIRE(it != found.end());
    CHECK(it->candidates == std::vector<int32_t>{ 82352 });
    CHECK_FALSE(it->maybeNone);
}

TEST_CASE("A kill while it isn't known whose world it is may be none", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    std::vector<Finds::Found> found = kills(playChanged(DATA / "7.2-drake.bin", catalog, [](Learner::Event& e) { e.avatars.clear(); }));
    REQUIRE(found.size() == 1);
    CHECK(found[0].point == 0);
    CHECK(found[0].candidates == std::vector<int32_t>{ 30143 });
    CHECK(found[0].maybeNone);
}

TEST_CASE("The enemies of a camp wait while more than one map item fits them", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    std::vector<Finds::Found> found = kills(play(DATA / "7.2-camps.bin", catalog, known72()).found);
    // two of camp 133002342, all four of 133002242, one of 133002250
    struct Right { uint32_t config; int32_t point; std::set<int32_t> candidates; };
    const std::vector<Right> right = {
        { 342007, 0, { 4095, 4058 } },
        { 342006, 4095, {} },
        { 806, 0, { 82349, 82350, 82351, 82352 } },
        { 807, 0, { 82349, 82350, 82351, 82352 } },
        { 803, 0, { 82351, 82352 } },
        { 804, 0, { 82349, 82350, 82351, 82352 } },
        { 250003, 0, { 68076, 85341, 68077, 4025 } },
    };
    REQUIRE(found.size() == right.size());
    for (size_t i = 0; i < right.size(); i++) {
        INFO(right[i].config);
        CHECK(found[i].config == right[i].config);
        CHECK(found[i].type == 55);
        CHECK(found[i].point == right[i].point);
        CHECK(std::set<int32_t>(found[i].candidates.begin(), found[i].candidates.end()) == right[i].candidates);
    }
}

TEST_CASE("An enemy of another camp isn't a rival when its own map items are others", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    // three of camp 133709396, the four of camp 133709399 alive near by on their own map items
    std::vector<Finds::Found> found = kills(play(DATA / "7.2-chimera-beetles.bin", catalog, known72()).found);
    std::set<int32_t> beetles;
    for (const Finds::Found& f : found) {
        if (f.group != 133709396) continue;
        CHECK(f.type == 845);
        if (f.point) beetles.insert(f.point);
        beetles.insert(f.candidates.begin(), f.candidates.end());
        for (const auto& [group, config] : f.rivals)
            CHECK(group == 133709396);
    }
    CHECK(beetles == std::set<int32_t>{ 104364, 104365, 104366 });
}

TEST_CASE("A camp whose map items lie wider apart than its enemies may be any of as many as it has", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    // the three of camp 133709381 are born within 7 of each other, 104419 is 14 to 17 from them
    std::vector<Finds::Found> found = kills(play(DATA / "7.2-chimera-birds.bin", catalog, known72()).found);
    std::set<int32_t> birds;
    int count = 0;
    for (const Finds::Found& f : found) {
        if (f.group != 133709381) continue;
        count++;
        if (f.point) birds.insert(f.point);
        birds.insert(f.candidates.begin(), f.candidates.end());
    }
    CHECK(count == 3);
    CHECK(birds == std::set<int32_t>{ 104417, 104418, 104419 });
}

TEST_CASE("No kill is found in another player's world, and they are again back home", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    // the cuts were made alone: the same play with the player's characters as another world gives them
    bool seen = false;
    auto guest = [&](Learner::Event& e) {
        for (Learner::Avatar& a : e.avatars) {
            seen = true;
            a.peer = 2;
        }
    };
    CHECK(kills(playChanged(DATA / "7.2-drake.bin", catalog, guest)).empty());
    CHECK(seen);
    // the last scene of the camps cut is the player's own again
    int scenes = 0;
    auto home = [&](Learner::Event& e) {
        scenes += e.kind == Learner::Kind::SceneChanged;
        if (scenes < 3)
            for (Learner::Avatar& a : e.avatars)
                a.peer = 2;
    };
    std::vector<Finds::Found> found = kills(playChanged(DATA / "7.2-camps.bin", catalog, home));
    REQUIRE(found.size() == 1);
    CHECK(found[0].config == 250003);
}

TEST_CASE("A killed enemy is back at the time the game gave for its place", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    const GameServer::Server* america = GameServer::find("america");
    // the game's rows are for 4:00 of America's clock on 2026-12-02, 9:00 UTC
    REQUIRE(GameServer::nextReset(*america, RESET - 1) == RESET);
    for (const GameServer::Server* server : { (const GameServer::Server*)nullptr, america }) {
        std::vector<Finds::Found> found = kills(play(DATA / "7.2-drake.bin", catalog, known72(), {}, server).found);
        REQUIRE(found.size() == 1);
        CHECK(found[0].backAt == RESET);
        CHECK(found[0].byServer);
        found = kills(play(DATA / "7.2-camps.bin", catalog, known72(), {}, server).found);
        REQUIRE(found.size() == 7);
        for (const Finds::Found& f : found) {
            INFO(f.config);
            // the rows sent in the cut have none of the camps. 133002342 has an elite: the
            // whole recording's row for it is the reset too
            bool elite = f.group == 133002342;
            int64_t killed = int64_t(f.ms / 1000);
            CHECK(f.backAt == (!elite ? killed + 12 * 3600 : server ? RESET : killed + 24 * 3600));
            CHECK(f.byServer == (elite && server));
        }
    }
}

TEST_CASE("Without a time from the game an elite is back at the reset, or a day later with no server", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    auto silent = [](Learner::Event& e) { e.respawns.clear(); };
    // a drake is an elite
    std::vector<Finds::Found> found = kills(playChanged(DATA / "7.2-drake.bin", catalog, silent, {}, GameServer::find("america")));
    REQUIRE(found.size() == 1);
    CHECK(found[0].backAt == RESET);
    CHECK(found[0].byServer);
    found = kills(playChanged(DATA / "7.2-drake.bin", catalog, silent));
    REQUIRE(found.size() == 1);
    CHECK(found[0].backAt == int64_t(found[0].ms / 1000) + 24 * 3600);
    CHECK_FALSE(found[0].byServer);
    // a time long past gives only how long it takes, and one too far off isn't taken
    for (int64_t at : { int64_t(1700000000), int64_t(1900000000) }) {
        auto told = [at](Learner::Event& e) {
            for (Learner::Respawn& r : e.respawns) {
                r.at = at;
                r.interval = 12 * 3600;
            }
        };
        found = kills(playChanged(DATA / "7.2-drake.bin", catalog, told));
        REQUIRE(found.size() == 1);
        CHECK(found[0].backAt == int64_t(found[0].ms / 1000) + 12 * 3600);
        CHECK_FALSE(found[0].byServer);
    }
}

TEST_CASE("An enemy waiting to come back that is seen again is back and found again", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    std::vector<Finds::Growing> waiting = { { 133302494, 494001, { 30143 }, INT64_MAX } };
    std::vector<Finds::Found> found = play(DATA / "7.2-drake.bin", catalog, known72(), { 30143 }, nullptr, waiting).found;
    auto isBack = [](const Finds::Found& f) { return f.how == Finds::How::Back && f.group == 133302494; };
    auto back = std::find_if(found.begin(), found.end(), isBack);
    REQUIRE(back != found.end());
    CHECK(back->config == 494001);
    CHECK(back->type == 388);
    REQUIRE(kills(found).size() == 1);
    CHECK(kills(found)[0].point == 30143);
    // the one alive in another player's world says nothing of the player's
    found = playChanged(DATA / "7.2-drake.bin", catalog, guest, {}, nullptr, { 30143 }, waiting);
    CHECK(std::none_of(found.begin(), found.end(), isBack));
}

TEST_CASE("An enemy killed before its world is known doesn't come back by the sight of it", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    // the player's characters heard only after the kill
    uint64_t killedMs = kills(play(DATA / "7.2-drake.bin", catalog, known72()).found).at(0).ms;
    std::vector<Learner::Avatar> avatars;
    bool given = false;
    auto later = [&](Learner::Event& e) {
        avatars.insert(avatars.end(), e.avatars.begin(), e.avatars.end());
        e.avatars.clear();
        if (e.ms > killedMs && e.kind == Learner::Kind::ObjectsNear) {
            e.avatars = avatars;
            given = true;
        }
    };
    std::vector<Finds::Found> found = playChanged(DATA / "7.2-drake.bin", catalog, later);
    CHECK(given);
    REQUIRE(kills(found).size() == 1);
    CHECK(std::none_of(found.begin(), found.end(), [](const Finds::Found& f) { return f.how == Finds::How::Back; }));
}

TEST_CASE("An enemy of another's map item ticked by hand is no find of it while its own lives", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    auto twice = [](Learner::Event& e) {
        for (size_t i = 0, n = e.monsters.size(); i < n; i++)
            if (e.monsters[i].group == 133302494) {
                Learner::Monster own = e.monsters[i];
                own.entity += 5000000;
                e.monsters.push_back(own);
                e.monsters[i].group = 133302999;
            }
    };
    std::vector<Finds::Found> found = kills(playChanged(DATA / "7.2-drake.bin", catalog, twice, {}, nullptr, { 30143 }));
    REQUIRE(found.size() == 1);
    CHECK(found[0].point == 0);
}

TEST_CASE("An enemy ticked by hand is found again when it's killed, with its time", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    std::vector<Finds::Found> found = kills(play(DATA / "7.2-drake.bin", catalog, known72(), { 30143 }).found);
    REQUIRE(found.size() == 1);
    CHECK(found[0].point == 30143);
    CHECK(found[0].backAt == RESET);
}

TEST_CASE("A quest's enemy killed near another one's map item doesn't tick it", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    // the drake killed as a quest's, and the map item's own one alive up to 20 m away
    for (float away : { 0.f, 20.f }) {
        INFO(away);
        auto twice = [away](Learner::Event& e) {
            for (size_t i = 0, n = e.monsters.size(); i < n; i++)
                if (e.monsters[i].group == 133302494) {
                    Learner::Monster own = e.monsters[i];
                    own.entity += 5000000;
                    own.pos.x += away;
                    e.monsters.push_back(own);
                    e.monsters[i].group = 133302999;
                }
        };
        std::vector<Finds::Found> found = kills(playChanged(DATA / "7.2-drake.bin", catalog, twice));
        REQUIRE(found.size() == 1);
        CHECK(found[0].group == 133302999);
        CHECK(found[0].point == 0);
        CHECK(found[0].candidates == std::vector<int32_t>{ 30143 });
        CHECK(found[0].rivals == std::vector<std::pair<uint32_t, uint32_t>>{ { 133302494, 494001 } });
    }
}

TEST_CASE("The battle on the victory cut is found at its map item, once its chest comes", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    auto victories = [](const std::vector<Finds::Found>& found) {
        std::vector<Finds::Found> out;
        std::copy_if(found.begin(), found.end(), std::back_inserter(out), [](const Finds::Found& f) { return f.type == Puzzles::VICTORY; });
        return out;
    };
    std::vector<Finds::Found> found = victories(play(DATA / "7.2-victory.bin", catalog, known72()).found);
    REQUIRE(found.size() == 1);
    CHECK(found[0].point == 106707);
    CHECK(found[0].how == Finds::How::Solved);
    CHECK(found[0].group == 133719064);
    CHECK(found[0].ms == 1796124655557);
    CHECK(found[0].backAt == 0);
    // with one of its enemies left it isn't won
    auto oneMore = [](Learner::Event& e) {
        for (size_t i = 0, n = e.monsters.size(); i < n; i++)
            if (e.monsters[i].group == 133719064) {
                Learner::Monster left = e.monsters[i];
                left.entity += 5000000;
                left.config = 64999;
                e.monsters.push_back(left);
            }
    };
    CHECK(victories(playChanged(DATA / "7.2-victory.bin", catalog, oneMore)).empty());
    // a chest that was there before comes from further away
    auto far = [](Learner::Event& e) {
        for (Learner::Object& o : e.objects)
            if (o.group == 133719064)
                o.pos.x += 80;
    };
    CHECK(victories(playChanged(DATA / "7.2-victory.bin", catalog, far)).empty());
    // nor is it the player's in another world
    CHECK(victories(playChanged(DATA / "7.2-victory.bin", catalog, guest)).empty());
    // the other cuts have kills and chests, none a battle
    CHECK(victories(play(DATA / "7.2-camps.bin", catalog, known72()).found).empty());
    CHECK(victories(play(DATA / "7.2-drake.bin", catalog, known72()).found).empty());
}

TEST_CASE("An enemy with a name of its own is no kind's", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    auto named = [](Learner::Event& e) {
        for (Learner::Monster& m : e.monsters)
            m.title = 10001;
    };
    CHECK(kills(playChanged(DATA / "7.2-drake.bin", catalog, named)).empty());
}

TEST_CASE("The enemies' kinds are the handbook's, without the bosses", "[finds]") {
    auto catalog = enemyPack();
    if (!catalog)
        SKIP("no items pack with the game's tables on this PC");
    Enemies::Kinds kinds(*catalog);
    auto typeOf = [&](uint32_t id, uint32_t title = 0) {
        Learner::Monster m;
        m.id = id;
        m.title = title;
        return kinds.TypeOf(m);
    };
    CHECK(typeOf(21010301) == 55);
    CHECK(typeOf(24030201) == 388);
    // not in the handbook itself, its family is the Ruin Guard's
    CHECK(typeOf(24010199) == 27);
    // Expedition Returner says what it is, Ultra-Massive Cryo Slime is a name
    CHECK(typeOf(24010101, 10611) == 27);
    CHECK(typeOf(24010101, 10001) == 0);
    // a title the table hasn't
    CHECK(typeOf(24010101, 99999) == 0);
    // the Ruin Grader, with the Ruin Guard in the handbook
    CHECK(typeOf(24010301) == 150);
    CHECK(typeOf(24010304) == 150);
    // not in the handbook: Eye of the Storm, the Hydro and the Cryo Abyss Herald
    CHECK(typeOf(20020101) == 257);
    CHECK(typeOf(22020102) == 337);
    CHECK(typeOf(22020201) == 337);
    // Electro Hypostasis, a fox
    CHECK(typeOf(20040101) == 0);
    CHECK(typeOf(28030301) == 0);
    for (int type : Finds::AutoTypes(Finds::KnownLinks(catalog.get()), kinds.Types()))
        CHECK(type != 547);
    // no kind is HoYoLAB's type without a name
    ItemCatalog::Catalog nameless = *catalog;
    REQUIRE(nameless.game.read(GameTables::ENEMIES, R"([{"id":1,"monsterCategory":"Common","monsterIdList":[21010301]}])"));
    CHECK(Enemies::Kinds(nameless).Types() == std::set<int>{ 257, 337 });
    CHECK(Finds::AutoTypes(Finds::KnownLinks(catalog.get()), kinds.Types()).count(55) == 1);
    CHECK(Finds::AutoTypes(Finds::KnownLinks(catalog.get())).count(55) == 0);
}

TEST_CASE("The enemies killed on every recording", "[finds]") {
    std::vector<std::filesystem::path> recordings = RecordedMessages::recordings();
    auto catalog = enemyPack();
    if (recordings.empty() || !catalog)
        SKIP("no recordings or no items pack with the game's tables on this PC");
    // the map items found for sure, by where each enemy was born against HoYoLAB's points (not checked in
    // game), and how many kills wait
    const std::map<std::string, std::pair<std::vector<int32_t>, size_t>> right = {
        { "2026-10-17_18-39", { { 2494, 2501, 2510 }, 1 } },
        { "2026-10-17_21-00", { { 2451, 1507, 3025 }, 1 } },
        { "2026-10-18_pickups2-check", { { 32784 }, 3 } },
        { "2026-10-18_puzzles", { { 87931, 30146, 29537 }, 8 } },
        { "2026-10-19_puzzles", { { 3268 }, 4 } },
        { "2026-10-19_stonepile", { {}, 1 } },
        { "2026-11-19_a-s4-live", { {}, 2 } },
        { "2026-11-21_a-s4-puzzles", { { 67433, 67474, 67497, 67547, 67439, 67484, 67496 }, 4 } },
        { "2026-11-22_play", { { 67728, 65580, 65581, 65527, 67437, 104391, 104311 }, 20 } },
        { "2026-11-24_g-s2-live", { {}, 6 } },
        { "2026-11-25_g-s4-live", { {}, 1 } },
        { "2026-11-26_session-10-33", { { 105114 }, 7 } },
        { "2026-11-30_session-19-49", { { 54888 }, 0 } },
        { "2026-12-01_session-10-05", { { 54824, 54825 }, 2 } },
    };
    for (const std::filesystem::path& recording : recordings) {
        std::vector<int32_t> sure;
        size_t waiting = 0;
        for (const Finds::Found& f : kills(play(recording / "messages.bin", catalog, Learner::Shipped()).found)) {
            if (f.point)
                sure.push_back(f.point);
            else
                waiting++;
        }
        auto it = right.find(recording.filename().string());
        INFO(recording.filename().string());
        CHECK(sure == (it == right.end() ? std::vector<int32_t>() : it->second.first));
        CHECK(waiting == (it == right.end() ? 0 : it->second.second));
    }
}

TEST_CASE("Nothing but the kills comes out different with the enemies' tables", "[finds]") {
    std::vector<std::filesystem::path> recordings = RecordedMessages::recordings();
    auto catalog = enemyPack();
    if (recordings.empty() || !catalog)
        SKIP("no recordings or no items pack with the game's tables on this PC");
    for (const std::filesystem::path& recording : recordings) {
        std::vector<Finds::Found> with = play(recording / "messages.bin", catalog, Learner::Shipped()).found;
        with.erase(std::remove_if(with.begin(), with.end(), [](const Finds::Found& f) { return f.how == Finds::How::Killed; }), with.end());
        INFO(recording.filename().string());
        CHECK(points(with) == points(play(recording / "messages.bin", installedPack(), Learner::Shipped()).found));
    }
}
