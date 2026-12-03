#include <windows.h>
#include <xinput.h>
#include <array>
#include <chrono>
#include "controller.hpp"

namespace Controller {
    // asking an empty slot is slow, so they're only looked at again after this
    static constexpr std::chrono::seconds EMPTY_SLOT_WAIT{ 2 };

    static ControllerButtons::Reader reader;
    static std::array<std::chrono::steady_clock::time_point, XUSER_MAX_COUNT> emptyUntil{};

    std::vector<ControllerButtons::Event> Poll() {
        auto now = std::chrono::steady_clock::now();
        uint16_t buttons = 0;
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; slot++) {
            if (now < emptyUntil[slot]) continue;
            XINPUT_STATE state{};
            if (XInputGetState(slot, &state) != ERROR_SUCCESS) {
                emptyUntil[slot] = now + EMPTY_SLOT_WAIT;
                continue;
            }
            // two controllers count as one
            buttons |= state.Gamepad.wButtons;
        }
        static const auto start = now;
        double ms = std::chrono::duration<double, std::milli>(now - start).count();
        return reader.step(ms, buttons);
    }

    uint16_t Down() {
        return reader.buttonsDown();
    }

    double HoldShare() {
        return reader.holdShare();
    }
}
