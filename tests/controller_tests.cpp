#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <tuple>
#include <vector>
#include <catch2/catch_test_macros.hpp>
#include "controller_buttons.hpp"

// tests/data/controller/presses.txt and menu-presses.txt are a real controller,
// see answers.md for what was pressed when.

using namespace ControllerButtons;
namespace fs = std::filesystem;

namespace {
    struct Change {
        double ms;
        uint16_t buttons;
    };

    // the presses of one thing done, between two pauses
    struct Part {
        std::vector<Event> events;
        // the most of the hold to open the menu reached in it
        double mostHold = 0;
    };

    std::vector<Change> recording(const char* name) {
        std::ifstream file(fs::path(__FILE__).parent_path() / "data" / "controller" / name);
        std::vector<Change> changes;
        double ms;
        std::string hex;
        while (file >> ms >> hex) changes.push_back({ ms, (uint16_t)std::stoi(hex, nullptr, 16) });
        return changes;
    }

    // Plays the recording to a Reader read every 5 ms, as the overlay's loop
    // does, and splits what came out at the pauses of 2 s or more.
    std::vector<Part> play(double everyMs = 5, const char* name = "presses.txt") {
        std::vector<Change> changes = recording(name);
        REQUIRE(changes.size() > 1);
        Reader reader;
        std::vector<Part> parts;
        size_t next = 0;
        uint16_t buttons = 0;
        double lastChange = changes[0].ms;
        bool started = false;
        double end = changes.back().ms + 1000;
        for (double ms = changes[0].ms; ms <= end; ms += everyMs) {
            while (next < changes.size() && changes[next].ms <= ms) {
                if (changes[next].buttons && (!started || changes[next].ms - lastChange >= 2000)) {
                    parts.push_back({});
                    started = true;
                }
                buttons = changes[next].buttons;
                lastChange = changes[next].ms;
                next++;
            }
            for (const Event& event : reader.step(ms, buttons)) {
                REQUIRE(!parts.empty());
                parts.back().events.push_back(event);
            }
            if (!parts.empty()) parts.back().mostHold = std::max(parts.back().mostHold, reader.holdShare());
        }
        return parts;
    }

    Event press(Button button, bool withMenu = false, bool withView = false) { return { Event::Press, button, withMenu, withView }; }
    const Event HOLD = { Event::Hold, View };

    size_t repeats(const Part& part, Button button) {
        size_t count = 0;
        for (const Event& event : part.events) count += event.kind == Event::Repeat && event.button == button;
        return count;
    }
}

TEST_CASE("the recorded presses give what answers.md says") {
    std::vector<Part> parts = play();
    // part 5 is three holds with pauses between them
    REQUIRE(parts.size() == 11);

    CHECK(parts[0].events == std::vector<Event>{ HOLD });
    CHECK(parts[1].events.empty());
    CHECK(parts[2].events == std::vector<Event>{ press(Menu), press(View), HOLD });
    CHECK(parts[3].events == std::vector<Event>{ press(LB), press(LB), press(LB), press(RB), press(RB), press(RB) });

    // held 2562, 2302 and 2438 ms: the first repeat at 400 ms, then every 80
    for (auto [part, button, count] : { std::tuple{ 4, RB, 28 }, std::tuple{ 5, LB, 24 }, std::tuple{ 6, LB, 26 } }) {
        INFO("part " << part + 1);
        REQUIRE(!parts[part].events.empty());
        CHECK(parts[part].events.front() == press(button));
        CHECK(repeats(parts[part], button) == (size_t)count);
        CHECK(repeats(parts[part], button) + 1 == parts[part].events.size());
    }

    CHECK(parts[7].events == std::vector<Event>{ press(LB, false, true), press(LB, false, true), press(RB, false, true), press(RB, false, true) });
    CHECK(parts[8].events == std::vector<Event>{ press(View) });
    CHECK(parts[9].events == std::vector<Event>{ press(Up) });
    CHECK(parts[10].events == std::vector<Event>{ HOLD });
}

TEST_CASE("Menu held with LB, RB or Up makes a combo and no Menu press") {
    std::vector<Part> parts = play(5, "menu-presses.txt");
    // Menu and View were tapped 1.5 s apart, so they're one part
    REQUIRE(parts.size() == 4);
    CHECK(parts[0].events == std::vector<Event>{ press(LB, true), press(LB, true) });
    CHECK(parts[1].events == std::vector<Event>{ press(RB, true), press(RB, true) });
    CHECK(parts[2].events == std::vector<Event>{ press(Up, true) });
    CHECK(parts[3].events == std::vector<Event>{ press(Menu), press(View) });
}

TEST_CASE("a slow loop still gives one Hold and no extra presses") {
    // the overlay reads only every 50 ms while it has nothing to draw
    std::vector<Part> parts = play(50);
    REQUIRE(parts.size() == 11);
    CHECK(parts[0].events == std::vector<Event>{ HOLD });
    CHECK(parts[1].events.empty());
    CHECK(parts[2].events == std::vector<Event>{ press(Menu), press(View), HOLD });
    CHECK(parts[8].events == std::vector<Event>{ press(View) });
    CHECK(parts[10].events == std::vector<Event>{ HOLD });
}

TEST_CASE("the hold fills up only while View and Menu are held together") {
    std::vector<Part> parts = play();
    REQUIRE(parts.size() == 11);
    // held 1.5 s, 0.9 s and 1.3 s: full
    CHECK(parts[0].mostHold == 1);
    CHECK(parts[2].mostHold == 1);
    CHECK(parts[10].mostHold == 1);
    // tapped together for 0.1 s: a little, never full
    CHECK(parts[1].mostHold > 0);
    CHECK(parts[1].mostHold < 0.5);
    // never both down
    for (int part : { 3, 4, 5, 6, 7, 8, 9 }) {
        INFO("part " << part + 1);
        CHECK(parts[part].mostHold == 0);
    }
}

TEST_CASE("a held LB repeats as it was pressed, Menu pressed later doesn't make it a combo") {
    Reader reader;
    reader.step(0, LB);
    std::vector<Event> later = reader.step(REPEAT_AFTER_MS + 10, LB | Menu);
    REQUIRE(later.size() == 1);
    CHECK(later[0].kind == Event::Repeat);
    CHECK_FALSE(later[0].withMenu);
}

TEST_CASE("buttons the map doesn't leave alone are left out") {
    Reader reader;
    // A, B, X, Y and the stick clicks
    CHECK(reader.step(0, 0x1000 | 0x2000 | 0x4000 | 0x8000 | 0x0040 | 0x0080).empty());
    CHECK(reader.step(100, 0).empty());
}
