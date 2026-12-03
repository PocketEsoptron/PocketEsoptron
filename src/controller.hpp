#pragma once
#include <vector>
#include "controller_buttons.hpp"

// The controller, read through XInput. It works with the game in front and
// without admin, but the game gets every press too, so the overlay only acts
// on it while the game's map is open.
namespace Controller {
    // Reads the controllers and gives what was pressed since the last call.
    // Called once per turn of the main loop.
    std::vector<ControllerButtons::Event> Poll();
    // the buttons down at the last Poll
    uint16_t Down();
    // how far View and Menu held together are to opening or closing the menu, 0 to 1
    double HoldShare();
}
