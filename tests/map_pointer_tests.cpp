#include <catch2/catch_test_macros.hpp>
#include <vector>
#include "map_pointer.hpp"

// Plain geometry, so the boxes are made up: a 4K game with its middle mark at
// 1920, 1080 and its ring 55 px round it, as a screenshot of the map shows.

using MapPointer::Box;
using MapPointer::Pointer;
using MapPointer::Tap;

namespace {
    const float MID_X = 1920, MID_Y = 1080, RING = 55;

    // a badge's tap box, 40 px wide, its middle at x, y
    Box badge(float x, float y) { return { x - 20, y - 20, x + 20, y + 20 }; }

    struct Frame {
        bool on = true;
        bool moved = false;
        std::vector<Box> buttons;
    };

    // one frame with these boxes drawn, their taps in order
    std::vector<Tap> frame(Pointer& pointer, const std::vector<Box>& boxes, const Frame& how = {}) {
        pointer.begin(how.on, MID_X, MID_Y, RING, how.moved);
        std::vector<Tap> taps;
        for (const Box& box : boxes) taps.push_back(pointer.area(box, false));
        for (const Box& box : how.buttons) taps.push_back(pointer.area(box, true));
        pointer.end();
        return taps;
    }

    // where the pointer is: the middle of the picked box, -1 with none
    float pickedX(const Pointer& pointer) {
        auto picked = pointer.picked();
        return picked ? (picked->box.left + picked->box.right) / 2 : -1;
    }
}

TEST_CASE("the pointer is pulled onto the nearest thing reaching into the ring") {
    Pointer pointer;
    // 60 px right: its edge is 40 px off the middle, in the ring.
    // 30 px up and 30 left: nearer. 120 px down: out of reach.
    std::vector<Box> boxes = { badge(1980, 1080), badge(1890, 1050), badge(1920, 1200) };
    frame(pointer, boxes);
    std::vector<Tap> taps = frame(pointer, boxes);
    CHECK_FALSE(taps[0].hovered);
    CHECK(taps[1].hovered);
    CHECK_FALSE(taps[2].hovered);
    CHECK(pickedX(pointer) == 1890);
    CHECK(pointer.reach() == RING);
}

TEST_CASE("a button is never pointed at, however near") {
    Pointer pointer;
    Frame how;
    how.buttons = { badge(1920, 1080) };
    std::vector<Box> boxes = { badge(1960, 1080) };
    frame(pointer, boxes, how);
    pointer.press(false);
    std::vector<Tap> taps = frame(pointer, boxes, how);
    CHECK(taps[0].clicked);
    CHECK_FALSE(taps[1].hovered);
    CHECK_FALSE(taps[1].clicked);
}

TEST_CASE("only the picked box is pointed at, not one overlapping it or under it") {
    Pointer pointer;
    // the second covers the first's middle, 10 px off; the third is on the first's spot
    std::vector<Box> boxes = { badge(1930, 1080), badge(1940, 1080), badge(1930, 1080) };
    frame(pointer, boxes);
    pointer.press(false);
    std::vector<Tap> taps = frame(pointer, boxes);
    CHECK(taps[0].hovered);
    CHECK(taps[0].clicked);
    CHECK_FALSE(taps[1].hovered);
    CHECK_FALSE(taps[2].hovered);
}

TEST_CASE("Menu taps and D-pad Up right-clicks the picked thing, once") {
    Pointer pointer;
    std::vector<Box> boxes = { badge(1980, 1080) };
    frame(pointer, boxes);

    pointer.press(false);
    std::vector<Tap> taps = frame(pointer, boxes);
    CHECK(taps[0].clicked);
    CHECK_FALSE(taps[0].rightClicked);
    CHECK_FALSE(frame(pointer, boxes)[0].clicked);

    pointer.press(true);
    taps = frame(pointer, boxes);
    CHECK(taps[0].rightClicked);
    CHECK_FALSE(taps[0].clicked);
}

TEST_CASE("nothing in reach: a press does nothing and is gone") {
    Pointer pointer;
    std::vector<Box> far = { badge(1920, 1200) };
    frame(pointer, far);
    pointer.press(false);
    CHECK_FALSE(frame(pointer, far)[0].clicked);
    CHECK_FALSE(pointer.picked());
    // the box comes into reach later: the old press isn't kept for it
    std::vector<Box> near = { badge(1940, 1080) };
    frame(pointer, near);
    CHECK_FALSE(frame(pointer, near)[0].clicked);
}

TEST_CASE("RB walks to the nearest not visited yet, LB retraces, and both start again at the end") {
    Pointer pointer;
    // 30 and 60 px right, a second one on the spot at 60, 70 down, 300 right
    std::vector<Box> boxes = { badge(1950, 1080), badge(1980, 1080), badge(1980, 1080), badge(1920, 1150), badge(2220, 1080) };
    // a frame picks, the next one shows what's pointed at
    auto on = [&](size_t box) {
        frame(pointer, boxes);
        std::vector<Tap> taps = frame(pointer, boxes);
        for (size_t i = 0; i < taps.size(); i++)
            if (taps[i].hovered != (i == box)) return false;
        return true;
    };
    frame(pointer, boxes);
    CHECK(on(0));

    // from 1950: the one at 1980, the one under it, then 92 px to 1920, 1150 before 2220
    pointer.step(1);
    CHECK(on(1));
    CHECK(on(1));
    pointer.step(1);
    CHECK(on(2));
    pointer.step(1);
    CHECK(on(3));
    pointer.step(1);
    CHECK(on(4));
    // everything visited: back to the first
    pointer.step(1);
    CHECK(on(0));
    // and LB from the first to the last
    pointer.step(-1);
    CHECK(on(4));
    pointer.step(-1);
    CHECK(on(3));

    // Menu taps the one walked to
    pointer.press(false);
    std::vector<Tap> taps = frame(pointer, boxes);
    CHECK_FALSE(taps[0].clicked);
    CHECK(taps[3].clicked);
}

TEST_CASE("LB first walks the other way, RB then comes back") {
    Pointer pointer;
    std::vector<Box> boxes = { badge(1950, 1080), badge(1990, 1080), badge(1850, 1080) };
    frame(pointer, boxes);
    pointer.step(-1);
    frame(pointer, boxes);
    CHECK(pickedX(pointer) == 1990);
    pointer.step(1);
    frame(pointer, boxes);
    CHECK(pickedX(pointer) == 1950);
    // past the start: on to the next new one, not back over the walk
    pointer.step(1);
    frame(pointer, boxes);
    CHECK(pickedX(pointer) == 1850);
}

TEST_CASE("nothing in the ring: RB goes to the nearest anywhere, and moving the map starts again from the ring") {
    Pointer pointer;
    std::vector<Box> far = { badge(2220, 1080), badge(2520, 1080) };
    frame(pointer, far);
    CHECK_FALSE(pointer.picked());
    pointer.step(1);
    frame(pointer, far);
    CHECK(pickedX(pointer) == 2220);

    // the map moved to these
    std::vector<Box> boxes = { badge(1950, 1080), badge(1980, 1080) };
    Frame moved;
    moved.moved = true;
    frame(pointer, boxes, moved);
    CHECK(pickedX(pointer) == 1950);
    pointer.step(1);
    frame(pointer, boxes);
    CHECK(pickedX(pointer) == 1980);
    frame(pointer, boxes, moved);
    CHECK(pickedX(pointer) == 1950);
}

TEST_CASE("the one walked to going away takes the pointer to the nearest new one") {
    Pointer pointer;
    std::vector<Box> boxes = { badge(1950, 1080), badge(1990, 1080), badge(2100, 1080) };
    frame(pointer, boxes);
    pointer.step(1);
    frame(pointer, boxes);
    CHECK(pickedX(pointer) == 1990);
    std::vector<Box> left = { badge(1950, 1080), badge(2100, 1080) };
    frame(pointer, left);
    CHECK(pickedX(pointer) == 2100);
}

TEST_CASE("a combo clicks the first button that takes it, once, and only with the controller") {
    using MapPointer::Combo;
    Pointer pointer;
    Box next = badge(2400, 600), alsoNext = badge(2500, 600), back = badge(2300, 600);
    auto frameWith = [&](bool on = true) {
        pointer.begin(on, MID_X, MID_Y, RING, false);
        std::vector<Tap> taps = { pointer.area(back, true, Combo::MenuLB), pointer.area(next, true, Combo::MenuRB),
            pointer.area(alsoNext, true, Combo::MenuRB) };
        pointer.end();
        return taps;
    };
    frameWith();
    pointer.combo(Combo::MenuRB);
    std::vector<Tap> taps = frameWith();
    CHECK_FALSE(taps[0].clicked);
    CHECK(taps[1].clicked);
    CHECK_FALSE(taps[2].clicked);
    CHECK_FALSE(frameWith()[1].clicked);
    // nobody takes View: it's gone by the next frame
    pointer.combo(Combo::View);
    frameWith();
    CHECK_FALSE(frameWith()[1].clicked);
    // with the mouse a combo does nothing
    pointer.combo(Combo::MenuLB);
    CHECK_FALSE(frameWith(false)[0].clicked);
    CHECK_FALSE(frameWith()[0].clicked);
}

TEST_CASE("combos are named as extensions write them") {
    using MapPointer::Combo;
    CHECK(MapPointer::ComboNamed("Menu+LB") == Combo::MenuLB);
    CHECK(MapPointer::ComboNamed("Menu+RB") == Combo::MenuRB);
    CHECK(MapPointer::ComboNamed("Menu+Up") == Combo::MenuUp);
    CHECK(MapPointer::ComboNamed("View") == Combo::View);
    CHECK_FALSE(MapPointer::ComboNamed("menu+rb"));
    CHECK_FALSE(MapPointer::ComboNamed("A"));
}

TEST_CASE("with the mouse the pointer gives nothing and reaches nowhere") {
    Pointer pointer;
    std::vector<Box> boxes = { badge(1920, 1080) };
    frame(pointer, boxes);
    pointer.press(false);
    pointer.step(1);
    Frame off;
    off.on = false;
    frame(pointer, boxes, off);
    CHECK_FALSE(pointer.on());
    CHECK(pointer.reach() == 0);
    CHECK_FALSE(pointer.picked());
    // back on: neither the old box, the press nor the step carried over
    std::vector<Tap> taps = frame(pointer, boxes);
    CHECK_FALSE(taps[0].hovered);
    CHECK_FALSE(taps[0].clicked);
    CHECK(pickedX(pointer) == 1920);
}

TEST_CASE("the picked thing carries its words, and the pads are the first button with each combo") {
    using MapPointer::Combo;
    Pointer pointer;
    Box mark = badge(1920, 1080), back = badge(2300, 600), next = badge(2400, 600), alsoNext = badge(2500, 600);
    auto frameWith = [&]() {
        pointer.begin(true, MID_X, MID_Y, RING, false);
        pointer.area(mark, false, Combo::None, { "Open", "Mark" });
        pointer.area(back, true, Combo::MenuLB);
        pointer.area(next, true, Combo::MenuRB);
        pointer.area(alsoNext, true, Combo::MenuRB);
        pointer.end();
    };
    frameWith();
    auto picked = pointer.picked();
    REQUIRE(picked);
    CHECK(picked->words.tap == "Open");
    CHECK(picked->words.right == "Mark");
    REQUIRE(pointer.pads().size() == 2);
    CHECK(pointer.pads()[0].pad == Combo::MenuLB);
    CHECK(pointer.pads()[1].box.left == next.left);
    CHECK(pointer.things() == 1);
}

TEST_CASE("a combo shows Menu and its key, with Menu held only the key still to press") {
    using MapPointer::Combo;
    using PadGlyphs::Key;
    CHECK(MapPointer::KeysFor(Combo::MenuLB, false).keys == std::vector<Key>{ Key::Menu, Key::LB });
    CHECK(MapPointer::KeysFor(Combo::MenuUp, false).keys == std::vector<Key>{ Key::Menu, Key::Up });
    CHECK(MapPointer::KeysFor(Combo::View, false).keys == std::vector<Key>{ Key::View });
    CHECK_FALSE(MapPointer::KeysFor(Combo::View, false).faded);
    CHECK(MapPointer::KeysFor(Combo::MenuLB, true).keys == std::vector<Key>{ Key::LB });
    CHECK_FALSE(MapPointer::KeysFor(Combo::MenuLB, true).faded);
    CHECK(MapPointer::KeysFor(Combo::View, true).faded);
    CHECK(MapPointer::KeysFor(Combo::None, false).keys.empty());
}

TEST_CASE("a button over the map covers what is under it") {
    Pointer pointer;
    pointer.begin(true, MID_X, MID_Y, RING, false);
    pointer.area(badge(1920, 1080), false);
    pointer.area({ 1000, 500, 1500, 900 }, true);
    pointer.end();
    CHECK(pointer.underButton({ 1200, 700, 1200, 700 }));
    CHECK(pointer.underButton({ 1450, 850, 1600, 1000 }));
    CHECK_FALSE(pointer.underButton({ 1920, 1080, 1920, 1080 }));
}

TEST_CASE("LB, RB and Up go to a button that takes them, else they walk and right-click") {
    using MapPointer::Combo;
    Pointer pointer;
    Box mark = badge(1920, 1080), other = badge(1990, 1080), back = badge(2300, 600), next = badge(2400, 600), markButton = badge(2500, 600);
    bool withButtons = true;
    auto frameWith = [&]() {
        pointer.begin(true, MID_X, MID_Y, RING, false);
        std::vector<Tap> taps = { pointer.area(mark, false), pointer.area(other, false) };
        if (withButtons) {
            taps.push_back(pointer.area(back, true, Combo::LB));
            taps.push_back(pointer.area(next, true, Combo::RB));
            taps.push_back(pointer.area(markButton, true, Combo::Up));
        }
        pointer.end();
        return taps;
    };
    frameWith();
    pointer.step(1);
    std::vector<Tap> taps = frameWith();
    CHECK(taps[3].clicked);
    CHECK(pickedX(pointer) == 1920);
    pointer.press(true);
    taps = frameWith();
    CHECK(taps[4].clicked);
    CHECK_FALSE(taps[0].rightClicked);
    // without the buttons RB walks and Up right-clicks
    withButtons = false;
    frameWith();
    pointer.step(1);
    frameWith();
    CHECK(pickedX(pointer) == 1990);
    pointer.press(true);
    CHECK(frameWith()[1].rightClicked);
}

TEST_CASE("a newly selected thing takes the pointer once, then the walk goes on from it") {
    Pointer pointer;
    Box near = badge(1920, 1080), far = badge(1990, 1080), farther = badge(2100, 1080);
    int selected = -1;
    auto frameWith = [&]() {
        pointer.begin(true, MID_X, MID_Y, RING, false);
        std::vector<Box> boxes = { near, far, farther };
        for (int i = 0; i < 3; i++) pointer.area(boxes[i], false, MapPointer::Combo::None, {}, i == selected);
        pointer.end();
    };
    frameWith();
    CHECK(pickedX(pointer) == 1920);
    selected = 1;
    frameWith();
    CHECK(pickedX(pointer) == 1990);
    // still selected: RB walks on from it to the nearest new, and stays there
    pointer.step(1);
    frameWith();
    CHECK(pickedX(pointer) == 1920);
    frameWith();
    CHECK(pickedX(pointer) == 1920);
}

TEST_CASE("a thing that becomes selected as the pointer goes onto it keeps the walk going") {
    // as a card following the pointer: the one pointed at is the selected one
    Pointer pointer;
    std::vector<Box> boxes = { badge(1920, 1080), badge(1990, 1080), badge(2100, 1080) };
    auto frameWith = [&]() {
        float at = pickedX(pointer);
        pointer.begin(true, MID_X, MID_Y, RING, false);
        for (const Box& box : boxes) pointer.area(box, false, MapPointer::Combo::None, {}, (box.left + box.right) / 2 == at);
        pointer.end();
    };
    frameWith();
    frameWith();
    CHECK(pickedX(pointer) == 1920);
    pointer.step(1);
    frameWith();
    frameWith();
    CHECK(pickedX(pointer) == 1990);
    // on to the one not visited yet, not back to the nearer first one
    pointer.step(1);
    frameWith();
    frameWith();
    CHECK(pickedX(pointer) == 2100);
}

TEST_CASE("LB, RB and Up show alone, faded while Menu is held") {
    using MapPointer::Combo;
    using PadGlyphs::Key;
    CHECK(MapPointer::KeysFor(Combo::LB, false).keys == std::vector<Key>{ Key::LB });
    CHECK(MapPointer::KeysFor(Combo::Up, false).keys == std::vector<Key>{ Key::Up });
    CHECK_FALSE(MapPointer::KeysFor(Combo::LB, false).faded);
    CHECK(MapPointer::KeysFor(Combo::Up, true).faded);
    CHECK(MapPointer::ComboNamed("LB") == Combo::LB);
    CHECK(MapPointer::ComboNamed("Up") == Combo::Up);
}
