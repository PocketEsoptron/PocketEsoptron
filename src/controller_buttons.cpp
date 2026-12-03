#include <algorithm>
#include "controller_buttons.hpp"

namespace ControllerButtons {
    std::vector<Event> Reader::step(double ms, uint16_t buttons) {
        std::vector<Event> events;
        uint16_t now = buttons & USED;
        uint16_t pressed = now & ~down;
        uint16_t released = down & ~now;
        bool view = now & View;
        bool menu = now & Menu;

        if ((pressed & View) && menu) viewUsed = menuUsed = true;
        else if (pressed & View) viewUsed = false;
        if ((pressed & Menu) && view) viewUsed = menuUsed = true;
        else if (pressed & Menu) menuUsed = false;

        for (Button button : { LB, RB, Up }) {
            if (!(pressed & button)) continue;
            if (view) viewUsed = true;
            if (menu) menuUsed = true;
            events.push_back({ Event::Press, button, menu, view && !menu });
            if (button != Up) {
                repeating = button;
                repeatMenu = menu;
                repeatView = view && !menu;
                nextRepeat = ms + REPEAT_AFTER_MS;
            }
        }

        if (view && menu) {
            if (bothSince < 0) bothSince = ms;
            if (!held && ms - bothSince >= HOLD_MS) {
                events.push_back({ Event::Hold, View });
                held = true;
            }
        }
        else {
            bothSince = -1;
            held = false;
        }

        if ((released & View) && !viewUsed) events.push_back({ Event::Press, View });
        if ((released & Menu) && !menuUsed) events.push_back({ Event::Press, Menu });

        if (repeating && !(now & repeating)) repeating = Button(0);
        if (repeating && ms >= nextRepeat) {
            events.push_back({ Event::Repeat, repeating, repeatMenu, repeatView });
            // after a long gap between reads, one repeat and then the usual pace
            nextRepeat = ms - nextRepeat > REPEAT_EVERY_MS ? ms + REPEAT_EVERY_MS : nextRepeat + REPEAT_EVERY_MS;
        }

        down = now;
        lastMs = ms;
        return events;
    }

    double Reader::holdShare() const {
        if (held) return 1;
        if (bothSince < 0) return 0;
        return std::min(1.0, (lastMs - bothSince) / HOLD_MS);
    }
}
