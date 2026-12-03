#pragma once
#include <deque>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include "pad_glyphs.hpp"

// The controller's pointer on the game's map. While the game hides the mouse
// for the controller, the pointer is the game's middle mark, pulled onto the
// nearest thing on the map (a ClickArea box marked as a thing) reaching into
// the game's ring round it. RB walks on to the nearest thing not visited yet,
// LB the other way; going back over the walk retraces it, and once everything
// is visited it starts again. Moving the map starts again from the nearest.
// Menu taps the thing, D-pad Up right-clicks it. Menu+LB, Menu+RB, Menu+Up and
// View click the button that takes them; so do LB, RB and Up while a button
// takes them, in place of walking and right-clicking.
namespace MapPointer {
    struct Box {
        float left, top, right, bottom;
    };

    enum class Combo { None, MenuLB, MenuRB, MenuUp, View, LB, RB, Up };
    // "Menu+LB", "Menu+RB", "Menu+Up", "View", "LB", "RB" or "Up", nullopt for
    // any other name
    std::optional<Combo> ComboNamed(const std::string& name);

    // what a tap and a right-click do to a thing, for the prompts by the ring
    struct Words {
        std::string tap, right;
    };

    // a button a combo clicks
    struct PadBox {
        Box box;
        Combo pad;
    };

    // the keys to show for a combo, faded when the keys held now don't lead
    // to it: with Menu held a Menu combo shows only the key still to press
    // and the others fade
    struct PadKeys {
        std::vector<PadGlyphs::Key> keys;
        bool faded = false;
    };
    PadKeys KeysFor(Combo pad, bool menuHeld);

    struct Picked {
        Box box;
        Words words;
    };

    struct Tap {
        bool clicked = false;
        bool hovered = false;
        bool rightClicked = false;
    };

    class Pointer {
    public:
        // A new frame. on: the controller drives the map now. middle: the
        // game's middle mark, ring: its ring's radius. moved: the map moved
        // since the last frame.
        void begin(bool on, float middleX, float middleY, float ring, bool moved);
        // a tap box drawn this frame; a button is never pointed at. Boxes on
        // one spot are told apart by their order there. pad: the combo that
        // clicks it, the first box with it this frame takes it. words: what a
        // tap does, for the prompts and the pad's button. selected: the pointer
        // goes onto it when it becomes the selected one, as the thing a card
        // shows.
        Tap area(const Box& box, bool button, Combo pad = Combo::None, const Words& words = {}, bool selected = false);
        // the frame's boxes are all in: the one for the next frame is picked
        void end();
        // Menu (right false) or D-pad Up, given between frames, for the next one
        void press(bool right);
        // LB (-1) or RB (1), given between frames
        void step(int by);
        // a combo, given between frames
        void combo(Combo pressed);

        bool on() const { return isOn; }
        float middleX() const { return midX; }
        float middleY() const { return midY; }
        // how far from the middle a thing still takes the pointer, 0 while off
        float reach() const { return isOn ? ringReach : 0; }
        // the thing the pointer is on, for its ring
        std::optional<Picked> picked() const;
        // the buttons combos click this frame, the first with each combo
        const std::vector<PadBox>& pads() const { return padBoxes; }
        // how many things the pointer can go onto this frame
        size_t things() const { return isOn ? spots.size() : 0; }
        // a button drawn this frame covers part of the box, as a picture
        // shown over the map or a card
        bool underButton(const Box& box) const;

    private:
        // a box's middle in whole pixels, and which box on that spot
        struct Place {
            long x, y;
            int nth;
            bool operator==(const Place& other) const { return x == other.x && y == other.y && nth == other.nth; }
        };
        struct Spot { Box box; Place place; float x, y; Words words; };

        bool isOn = false;
        float midX = 0, midY = 0, ringReach = 0;
        // picked at the end of the last frame
        std::optional<Spot> target;
        // the walk with LB/RB, kept by places, which stay put while the map does
        std::deque<Place> walk;
        size_t walkAt = 0;
        int waitingStep = 0, nowStep = 0;
        std::vector<Spot> spots;
        std::vector<PadBox> padBoxes;
        std::vector<Box> buttonBoxes;
        // the selected one this frame and the last
        std::optional<Place> selectedNow, selectedBefore;
        std::unordered_map<unsigned long long, int> onSpot;
        enum class Press { None, Tap, Right };
        Press waiting = Press::None, now = Press::None;
        Combo waitingCombo = Combo::None, nowCombo = Combo::None;

        const Spot* find(const Place& place) const;
        const Spot* nearestNew(const Place& from) const;
        void forget();
        // a button took this combo last frame
        bool taken(Combo pad) const;
    };

    // the overlay's one pointer
    Pointer& Get();
}
