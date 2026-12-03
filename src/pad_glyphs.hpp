#pragma once
#include <vector>

struct ImDrawList;

// The controller's buttons drawn as the game draws them in its prompts: LB and
// RB as bumpers, Menu, View and D-pad Up as round keys.
namespace PadGlyphs {
    enum class Key { Menu, View, LB, RB, Up };

    // how wide keys drawn h tall are, side by side
    float Width(const std::vector<Key>& keys, float h);
    // keys side by side from x, y as the top left; alpha below 1 fades them
    void Draw(ImDrawList* list, const std::vector<Key>& keys, float x, float y, float h, float alpha = 1);
}
