#include <algorithm>
#include <cmath>
#include "map_pointer.hpp"

namespace MapPointer {
    static float gap(const Box& box, float x, float y) {
        float gapX = std::max({ box.left - x, 0.0f, x - box.right });
        float gapY = std::max({ box.top - y, 0.0f, y - box.bottom });
        return std::hypot(gapX, gapY);
    }

    std::optional<Combo> ComboNamed(const std::string& name) {
        if (name == "Menu+LB") return Combo::MenuLB;
        if (name == "Menu+RB") return Combo::MenuRB;
        if (name == "Menu+Up") return Combo::MenuUp;
        if (name == "View") return Combo::View;
        if (name == "LB") return Combo::LB;
        if (name == "RB") return Combo::RB;
        if (name == "Up") return Combo::Up;
        return std::nullopt;
    }

    void Pointer::forget() {
        target.reset();
        walk.clear();
        walkAt = 0;
        selectedBefore.reset();
    }

    void Pointer::begin(bool on, float middleX, float middleY, float ring, bool moved) {
        isOn = on;
        spots.clear();
        onSpot.clear();
        padBoxes.clear();
        buttonBoxes.clear();
        selectedNow.reset();
        if (!on) {
            forget();
            waiting = now = Press::None;
            waitingCombo = nowCombo = Combo::None;
            waitingStep = nowStep = 0;
            return;
        }
        if (moved) walk.clear();
        midX = middleX;
        midY = middleY;
        ringReach = ring;
        now = waiting;
        waiting = Press::None;
        nowStep = waitingStep;
        waitingStep = 0;
        nowCombo = waitingCombo;
        waitingCombo = Combo::None;
    }

    Tap Pointer::area(const Box& box, bool button, Combo pad, const Words& words, bool selected) {
        Tap tap;
        if (!isOn) return tap;
        if (pad != Combo::None && std::none_of(padBoxes.begin(), padBoxes.end(), [&](const PadBox& taken) { return taken.pad == pad; }))
            padBoxes.push_back({ box, pad });
        if (pad != Combo::None && pad == nowCombo) {
            tap.clicked = true;
            nowCombo = Combo::None;
        }
        if (button) {
            buttonBoxes.push_back(box);
            return tap;
        }
        float x = (box.left + box.right) / 2, y = (box.top + box.bottom) / 2;
        long px = std::lround(x), py = std::lround(y);
        Place place{ px, py, onSpot[(unsigned long long)(uint32_t)px << 32 | (uint32_t)py]++ };
        spots.push_back({ box, place, x, y, words });
        if (selected && !selectedNow) selectedNow = place;
        tap.hovered = target && target->place == place;
        if (tap.hovered && now != Press::None) {
            tap.clicked = tap.clicked || now == Press::Tap;
            tap.rightClicked = now == Press::Right;
            now = Press::None;
        }
        return tap;
    }

    const Pointer::Spot* Pointer::find(const Place& place) const {
        for (const Spot& spot : spots)
            if (spot.place == place) return &spot;
        return nullptr;
    }

    // the nearest to from that isn't on the walk; on one spot, the first box there
    const Pointer::Spot* Pointer::nearestNew(const Place& from) const {
        const Spot* best = nullptr;
        double bestDistance = 0;
        for (const Spot& spot : spots) {
            if (std::find(walk.begin(), walk.end(), spot.place) != walk.end()) continue;
            double distance = std::hypot(double(spot.place.x - from.x), double(spot.place.y - from.y));
            if (!best || distance < bestDistance) best = &spot, bestDistance = distance;
        }
        return best;
    }

    void Pointer::end() {
        now = Press::None;
        nowCombo = Combo::None;
        if (!isOn) return;
        if (spots.empty()) {
            forget();
            nowStep = 0;
            return;
        }
        const Spot* at = nullptr;
        // a newly selected one takes the pointer and starts the walk over,
        // unless the pointer is on it already
        bool newlySelected = selectedNow && !(selectedBefore && *selectedBefore == *selectedNow)
            && !(target && target->place == *selectedNow);
        selectedBefore = selectedNow;
        if (newlySelected && (at = find(*selectedNow))) {
            walk.assign(1, at->place);
            walkAt = 0;
        } else if (walk.empty()) {
            // not walking: the nearest reaching into the ring
            float best = 0;
            for (const Spot& spot : spots) {
                if (gap(spot.box, midX, midY) > ringReach) continue;
                float distance = std::hypot(spot.x - midX, spot.y - midY);
                if (!at || distance < best) at = &spot, best = distance;
            }
        } else if (!(at = find(walk[walkAt]))) {
            // the one walked to is gone, as one hidden once marked: the nearest to where it was
            Place gone = walk[walkAt];
            walk.erase(walk.begin() + walkAt);
            at = nearestNew(gone);
            if (at) {
                walk.insert(walk.begin() + walkAt, at->place);
            } else if (!walk.empty()) {
                walkAt = std::min(walkAt, walk.size() - 1);
                at = find(walk[walkAt]);
            }
        }
        if (nowStep != 0) {
            int by = nowStep;
            nowStep = 0;
            if (walk.empty()) {
                // a walk starts where the pointer is; with nothing in the ring
                // the first step is the nearest to the middle
                if (!at) {
                    at = nearestNew({ std::lround(midX), std::lround(midY), -1 });
                    by = 0;
                }
                walk.push_back(at->place);
                walkAt = 0;
            }
            if (by > 0 && walkAt + 1 < walk.size()) {
                walkAt++;
            } else if (by < 0 && walkAt > 0) {
                walkAt--;
            } else if (by != 0) {
                const Spot* next = nearestNew(walk[walkAt]);
                if (!next) {
                    walkAt = by > 0 ? 0 : walk.size() - 1;
                } else if (by > 0) {
                    walk.push_back(next->place);
                    walkAt = walk.size() - 1;
                } else {
                    walk.push_front(next->place);
                    walkAt = 0;
                }
            }
            at = find(walk[walkAt]);
        }
        if (at) target = *at;
        else target.reset();
    }

    std::optional<Picked> Pointer::picked() const {
        if (!isOn || !target) return std::nullopt;
        return Picked{ target->box, target->words };
    }

    bool Pointer::underButton(const Box& box) const {
        return std::any_of(buttonBoxes.begin(), buttonBoxes.end(), [&](const Box& button) {
            return box.left <= button.right && box.right >= button.left && box.top <= button.bottom && box.bottom >= button.top;
        });
    }

    PadKeys KeysFor(Combo pad, bool menuHeld) {
        using PadGlyphs::Key;
        PadKeys shown;
        if (pad == Combo::None) return shown;
        Key second = pad == Combo::MenuLB || pad == Combo::LB ? Key::LB : pad == Combo::MenuRB || pad == Combo::RB ? Key::RB : Key::Up;
        bool alone = pad == Combo::View || pad == Combo::LB || pad == Combo::RB || pad == Combo::Up;
        if (alone) {
            shown.keys = { pad == Combo::View ? Key::View : second };
            shown.faded = menuHeld;
        } else if (menuHeld) {
            shown.keys = { second };
        } else {
            shown.keys = { Key::Menu, second };
        }
        return shown;
    }

    bool Pointer::taken(Combo pad) const {
        return std::any_of(padBoxes.begin(), padBoxes.end(), [&](const PadBox& box) { return box.pad == pad; });
    }

    void Pointer::press(bool right) {
        if (right && taken(Combo::Up)) waitingCombo = Combo::Up;
        else waiting = right ? Press::Right : Press::Tap;
    }

    void Pointer::step(int by) {
        Combo pad = by < 0 ? Combo::LB : Combo::RB;
        if (taken(pad)) waitingCombo = pad;
        else waitingStep = by;
    }

    void Pointer::combo(Combo pressed) {
        waitingCombo = pressed;
    }

    Pointer& Get() {
        static Pointer pointer;
        return pointer;
    }
}
