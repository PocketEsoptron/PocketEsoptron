#pragma once
#include <cstdint>
#include <vector>

// Turns the controller's buttons, read again and again, into what the overlay
// acts on. Only the buttons the game's map does nothing with are used: View,
// Menu, LB, RB and D-pad Up. A combo is Menu or View held first, then LB, RB
// or Up.
namespace ControllerButtons {
    // XInput's bits for them
    enum Button : uint16_t {
        Up = 0x0001,
        Menu = 0x0010,
        View = 0x0020,
        LB = 0x0100,
        RB = 0x0200,
    };
    inline constexpr uint16_t USED = Up | Menu | View | LB | RB;

    // how long View and Menu are held together to open or close the menu
    inline constexpr double HOLD_MS = 500;
    // LB and RB held: the first repeat, then one every REPEAT_EVERY_MS
    inline constexpr double REPEAT_AFTER_MS = 400;
    inline constexpr double REPEAT_EVERY_MS = 80;

    struct Event {
        enum Kind {
            // LB, RB and Up as they go down; View and Menu as they're let go,
            // when nothing else was pressed with them
            Press,
            // LB or RB still held, with Menu and View as at its press
            Repeat,
            // View and Menu held together for HOLD_MS, once per hold
            Hold,
        };
        Kind kind;
        Button button;
        // Menu was down with it (Menu+LB), false for Menu itself and for Hold
        bool withMenu = false;
        // View was down with it and Menu wasn't (View+LB)
        bool withView = false;

        bool operator==(const Event& other) const {
            return kind == other.kind && button == other.button && withMenu == other.withMenu && withView == other.withView;
        }
    };

    class Reader {
    public:
        // The buttons down now, read at ms. Gives what happened since the last
        // read, in order.
        std::vector<Event> step(double ms, uint16_t buttons);
        // the buttons down at the last read
        uint16_t buttonsDown() const { return down; }
        // how far View and Menu held together are to the Hold, 0 to 1, at
        // the last read; 0 once either is let go
        double holdShare() const;

    private:
        uint16_t down = 0;
        double lastMs = 0;
        // when View and Menu were first both down, -1 while they aren't
        double bothSince = -1;
        bool held = false;
        // another button went down while View (or Menu) was held
        bool viewUsed = false;
        bool menuUsed = false;
        Button repeating = Button(0);
        // Menu and View as they were when it went down
        bool repeatMenu = false, repeatView = false;
        double nextRepeat = 0;
    };
}
