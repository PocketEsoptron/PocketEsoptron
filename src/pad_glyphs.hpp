#pragma once
#include <vector>

struct ImDrawList;

// The controller's buttons drawn as the game draws them in its prompts: LB and
// RB as bumpers, Menu, View and D-pad Up as round keys.
namespace PadGlyphs {
    enum class Key { Menu, View, LB, RB, Up };

    // how wide keys drawn h tall are, side by side
    float Width(const std::vector<Key>& keys, float h);
    // a key's ground and the drawing on it, 0xRRGGBBAA like the theme's
    struct Colors {
        unsigned int fill = 0xECECECFF, ink = 0x1B1B1BFF;
    };
    // keys side by side from x, y as the top left; alpha below 1 fades them
    void Draw(ImDrawList* list, const std::vector<Key>& keys, float x, float y, float h, float alpha = 1, Colors colors = {});
    // the same with a + after the first key, as Menu + LB; gives the width,
    // drawn only when list is given
    float Combo(ImDrawList* list, const std::vector<Key>& keys, float x, float y, float h, float alpha = 1, Colors colors = {});
}
