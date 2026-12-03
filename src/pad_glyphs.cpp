#include <imgui.h>
#include "pad_glyphs.hpp"

namespace PadGlyphs {
    static constexpr float GAP = 0.15f;

    static bool bumper(Key key) {
        return key == Key::LB || key == Key::RB;
    }

    static float keyWidth(Key key, float h) {
        return bumper(key) ? h * 1.6f : h;
    }

    float Width(const std::vector<Key>& keys, float h) {
        float width = 0;
        for (Key key : keys) width += keyWidth(key, h);
        if (keys.size() > 1) width += h * GAP * (keys.size() - 1);
        return width;
    }

    static ImU32 faded(unsigned int rgba, float alpha) {
        return IM_COL32(rgba >> 24, (rgba >> 16) & 0xFF, (rgba >> 8) & 0xFF, int((rgba & 0xFF) * alpha));
    }

    static void drawKey(ImDrawList* list, Key key, float x, float y, float h, float alpha, Colors colors) {
        ImU32 fill = faded(colors.fill, alpha), ink = faded(colors.ink, alpha);
        float w = keyWidth(key, h);
        if (bumper(key)) {
            list->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h * 0.6f), fill, h * 0.5f, ImDrawFlags_RoundCornersTop);
            list->AddRectFilled(ImVec2(x, y + h * 0.5f), ImVec2(x + w, y + h), fill, h * 0.2f, ImDrawFlags_RoundCornersBottom);
            const char* label = key == Key::LB ? "LB" : "RB";
            float size = h * 0.66f;
            ImVec2 text = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0, label);
            list->AddText(ImGui::GetFont(), size, ImVec2(x + (w - text.x) / 2, y + (h - text.y) / 2), ink, label);
            return;
        }
        ImVec2 middle(x + h / 2, y + h / 2);
        list->AddCircleFilled(middle, h / 2, fill);
        float line = h * 0.09f;
        if (key == Key::Menu) {
            for (float at : { -0.2f, 0.0f, 0.2f })
                list->AddLine(ImVec2(middle.x - h * 0.24f, middle.y + h * at), ImVec2(middle.x + h * 0.24f, middle.y + h * at), ink, line);
        } else if (key == Key::Up) {
            list->AddTriangleFilled(ImVec2(middle.x, middle.y - h * 0.22f), ImVec2(middle.x + h * 0.25f, middle.y + h * 0.18f),
                ImVec2(middle.x - h * 0.25f, middle.y + h * 0.18f), ink);
        } else {
            // two windows, one over the other
            float side = h * 0.3f;
            ImVec2 back(middle.x - h * 0.2f, middle.y - h * 0.2f), front(middle.x - h * 0.08f, middle.y - h * 0.08f);
            list->AddRect(back, ImVec2(back.x + side, back.y + side), ink, h * 0.04f, 0, line * 0.8f);
            list->AddRectFilled(front, ImVec2(front.x + side, front.y + side), ink, h * 0.04f);
        }
    }

    void Draw(ImDrawList* list, const std::vector<Key>& keys, float x, float y, float h, float alpha, Colors colors) {
        for (Key key : keys) {
            drawKey(list, key, x, y, h, alpha, colors);
            x += keyWidth(key, h) + h * GAP;
        }
    }

    float Combo(ImDrawList* list, const std::vector<Key>& keys, float x, float y, float h, float alpha, Colors colors) {
        if (keys.empty()) return 0;
        std::vector<Key> rest(keys.begin() + 1, keys.end());
        float gap = h * 0.4f, first = keyWidth(keys[0], h);
        float restAt = first + gap * 2 + ImGui::CalcTextSize("+").x;
        if (list) {
            Draw(list, { keys[0] }, x, y, h, alpha, colors);
            list->AddText(ImVec2(x + first + gap, y + (h - ImGui::GetTextLineHeight()) / 2), faded(colors.fill, alpha), "+");
            Draw(list, rest, x + restAt, y, h, alpha, colors);
        }
        return restAt + Width(rest, h);
    }
}
