#include <catch2/catch_test_macros.hpp>
#include <set>
#include <string>
#include <vector>
#include <imgui.h>
#include <imgui_internal.h>
#include "asks.hpp"
#include "controls.hpp"
#include "extensions.hpp"
#include "lua_functions.hpp"
#include "test_extension.hpp"

// Everything an extension can draw that the player presses or changes is
// reached by the controller: LB/RB stop on it, and nothing keeps the
// highlight from moving on. Every ImGUI_ function is in one of the lists
// below, so a new one has to be added here before the tests pass.

namespace {
    // the menu's frames with the controller moving the highlight, the
    // page's window the only one
    struct PadFrames {
        ImGuiContext* context = ImGui::CreateContext();
        PadFrames() {
            ImGuiIO& io = ImGui::GetIO();
            io.DisplaySize = ImVec2(800, 900);
            io.DeltaTime = 1.0f / 60.0f;
            io.IniFilename = nullptr;
            io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        }
        ~PadFrames() { ImGui::DestroyContext(context); }

        // focusFirst: the highlight goes on the page's first stop
        bool draw(Extensions::Extension* ext, const std::string& lua, bool focusFirst = false) {
            ImGui::NewFrame();
            Controls::KeepTextBoxesShut();
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(ImVec2(760, 860));
            ImGui::Begin("page", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
            if (focusFirst) {
                ImGui::SetKeyboardFocusHere();
                ImGui::SetNavCursorVisible(true);
            }
            bool ran = false;
            {
                Extensions::InPhase menu(Extensions::Phase::Menu);
                ran = TestExtension::run(ext, lua);
            }
            ImGui::End();
            ImGui::EndFrame();
            return ran;
        }

        // a key tapped, as LB/RB and Menu send them, and the frames it takes
        void tap(Extensions::Extension* ext, const std::string& lua, ImGuiKey key, bool shift = false) {
            ImGuiIO& io = ImGui::GetIO();
            if (shift) io.AddKeyEvent(ImGuiMod_Shift, true);
            io.AddKeyEvent(key, true);
            io.AddKeyEvent(key, false);
            if (shift) io.AddKeyEvent(ImGuiMod_Shift, false);
            for (int i = 0; i < 5; i++) draw(ext, lua);
        }
    };

    // the highlight's stops, RB after RB from the first, until it's back on
    // the first (round) or it stops moving
    struct Walk { std::vector<ImGuiID> seen; bool round = false; };
    Walk stops(PadFrames& frames, Extensions::Extension* ext, const std::string& lua) {
        REQUIRE(frames.draw(ext, lua, true));
        for (int i = 0; i < 3; i++) frames.draw(ext, lua);
        Walk walk;
        walk.seen.push_back(GImGui->NavId);
        for (int i = 0; i < 20; i++) {
            frames.tap(ext, lua, ImGuiKey_Tab);
            ImGuiID now = GImGui->NavId;
            walk.round = now == walk.seen.front();
            if (walk.round || now == walk.seen.back()) break;
            walk.seen.push_back(now);
        }
        return walk;
    }

    const char* BEFORE = "ImGUI_Button('before', function() end)\n";
    const char* AFTER = "\nImGUI_Button('after', function() end)";

    struct Piece { const char* name; const char* lua; };

    // what the player presses or changes, each drawn between two buttons
    const std::vector<Piece> PRESSED = {
        { "ImGUI_Button", "ImGUI_Button('Go', function() end)" },
        { "ImGUI_Checkbox", "ImGUI_Checkbox('Box', true)" },
        { "ImGUI_Toggle", "ImGUI_Toggle('Switch', false)" },
        { "ImGUI_InputText", "ImGUI_InputText('Name', 'kept')" },
        { "ImGUI_Number", "ImGUI_Number('Count', 3, { min = 0, max = 10 })" },
        { "ImGUI_SliderFloat", "ImGUI_SliderFloat('Size', 0.5, 0, 1)" },
        { "ImGUI_SliderInt", "ImGUI_SliderInt('Steps', 2, 0, 9)" },
        { "ImGUI_Header", "if ImGUI_Header('Part') then ImGUI_Text('inside') end ImGUI_EndHeader()" },
        { "ImGUI_Image", "ImGUI_Image(7, 40, 40, { onClick = function() end })" },
        { "ImGUI_Tabs", "ImGUI_Tabs({ 'One', 'Two' })" },
        { "ImGUI_SideList", "ImGUI_SideList('side', { { name = 'One' }, { name = 'Two' } }) ImGUI_Button('beside', function() end) ImGUI_EndSideList()" },
    };

    // reached their own way, each with its own test below
    const std::set<std::string> OWN_WAY = { "ImGUI_RightClick" };

    // nothing to press
    const std::set<std::string> SHOWN_ONLY = {
        "ImGUI_Text", "ImGUI_Separator", "ImGUI_SameLine", "ImGUI_Empty", "ImGUI_Waiting",
        "ImGUI_Progress", "ImGUI_Tooltip", "ImGUI_EndHeader", "ImGUI_EndSideList",
    };

    Extensions::Extension* page(const std::string& name) {
        Extensions::Extension* ext = TestExtension::load(name, "function Init() end");
        if (ext) ext->textures.push_back(7);
        return ext;
    }
}

TEST_CASE("every ImGUI_ function is in the controller's lists") {
    Extensions::Extension* ext = page("reach_names");
    REQUIRE(ext != nullptr);
    std::set<std::string> listed = OWN_WAY;
    listed.insert(SHOWN_ONLY.begin(), SHOWN_ONLY.end());
    for (const Piece& piece : PRESSED) listed.insert(piece.name);
    sol::table bound = ext->luaState->registry()[LuaFunctions::BOUND_TABLE];
    int found = 0;
    for (auto& [key, value] : bound) {
        if (!key.is<std::string>()) continue;
        std::string name = key.as<std::string>();
        if (name.rfind("ImGUI_", 0) != 0) continue;
        INFO(name);
        CHECK(listed.count(name) == 1);
        found++;
    }
    CHECK(found == (int)listed.size());
    TestExtension::unloadAll();
}

TEST_CASE("LB/RB stop on every piece the player presses and move on past it") {
    Extensions::Extension* ext = page("reach_pieces");
    REQUIRE(ext != nullptr);
    for (const Piece& piece : PRESSED) {
        INFO(piece.name);
        PadFrames frames;
        std::string lua = BEFORE + std::string(piece.lua) + AFTER;
        Walk walk = stops(frames, ext, lua);
        // before, at least one stop on the piece, after
        CHECK(walk.seen.size() >= 3);
        // and back round to the first: nothing held the highlight
        CHECK(walk.round);
        // nothing was opened for typing on the way
        CHECK(GImGui->ActiveId == 0);
    }
    TestExtension::unloadAll();
}

TEST_CASE("Menu on a side list's item goes beside it, View comes back to the item") {
    Extensions::Extension* ext = page("reach_side");
    REQUIRE(ext != nullptr);
    PadFrames frames;
    const std::string lua = "ImGUI_SideList('side', { { name = 'One' }, { name = 'Two' } }) "
        "ImGUI_Button('beside', function() end) ImGUI_EndSideList()";
    REQUIRE(frames.draw(ext, lua, true));
    for (int i = 0; i < 3; i++) frames.draw(ext, lua);
    ImGuiID item = GImGui->NavId;
    REQUIRE(item != 0);
    REQUIRE(GImGui->NavWindow != nullptr);
    ImGuiWindow* list = GImGui->NavWindow;

    frames.tap(ext, lua, ImGuiKey_Space);
    REQUIRE(GImGui->NavWindow != nullptr);
    CHECK(std::string(GImGui->NavWindow->Name).find("##beside") != std::string::npos);

    CHECK(LuaFunctions::PadLeaveSideList());
    for (int i = 0; i < 5; i++) frames.draw(ext, lua);
    CHECK(GImGui->NavId == item);
    CHECK(GImGui->NavWindow == list);
    // on the list, View is the menu's own again
    CHECK_FALSE(LuaFunctions::PadLeaveSideList());
    TestExtension::unloadAll();
}

TEST_CASE("Menu+Up opens the highlighted item's right-click menu, Menu picks, View closes it") {
    Extensions::Extension* ext = page("reach_menu");
    REQUIRE(ext != nullptr);
    PadFrames frames;
    const std::string lua = "ImGUI_Button('Go', function() end) "
        "local name = ImGUI_RightClick('row', { { name = 'Rename' }, { name = 'Remove' } }) "
        "if name then picked = name end";
    REQUIRE(frames.draw(ext, lua, true));
    for (int i = 0; i < 3; i++) frames.draw(ext, lua);
    ImGuiID item = GImGui->NavId;
    REQUIRE(item != 0);

    Controls::AskItemMenu();
    for (int i = 0; i < 5; i++) frames.draw(ext, lua);
    REQUIRE(GImGui->OpenPopupStack.Size == 1);
    REQUIRE(GImGui->NavWindow != nullptr);
    CHECK((GImGui->NavWindow->Flags & ImGuiWindowFlags_Popup) != 0);

    frames.tap(ext, lua, ImGuiKey_Space);
    CHECK((*ext->luaState)["picked"].get_or<std::string>("") == "Rename");
    // closed, and the ask was for one frame only: not opened again
    CHECK(GImGui->OpenPopupStack.Size == 0);

    Controls::AskItemMenu();
    for (int i = 0; i < 5; i++) frames.draw(ext, lua);
    REQUIRE(GImGui->OpenPopupStack.Size == 1);
    frames.tap(ext, lua, ImGuiKey_Escape);
    CHECK(GImGui->OpenPopupStack.Size == 0);
    CHECK(GImGui->NavId == item);
    TestExtension::unloadAll();
}

TEST_CASE("a question takes the controller: its first button highlighted, LB/RB round its buttons, Menu answers") {
    Asks::clear();
    Extensions::Extension* ext = page("reach_ask");
    REQUIRE(ext != nullptr);
    Asks::askPermission(*ext, Extensions::ExtensionPermissionTypes::NetworkAccess);
    REQUIRE(Asks::showing(true, false) != nullptr);

    PadFrames frames;
    auto draw = [] {
        ImGui::NewFrame();
        Controls::KeepTextBoxesShut();
        Asks::draw(true, false);
        ImGui::EndFrame();
    };
    auto tap = [&](ImGuiKey key) {
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(key, true);
        io.AddKeyEvent(key, false);
        for (int i = 0; i < 5; i++) draw();
    };
    draw();
    Asks::PadFocus();
    for (int i = 0; i < 4; i++) draw();
    ImGuiID first = GImGui->NavId;
    REQUIRE(first != 0);
    REQUIRE(GImGui->NavWindow != nullptr);
    CHECK(std::string(GImGui->NavWindow->Name) == "##question");

    // Allow, Don't allow, Never ask again, and round to Allow
    std::vector<ImGuiID> seen = { first };
    for (int i = 0; i < 6 && seen.size() < 4; i++) {
        tap(ImGuiKey_Tab);
        if (GImGui->NavId == first) break;
        seen.push_back(GImGui->NavId);
    }
    CHECK(seen.size() == 3);
    CHECK(GImGui->NavId == first);

    tap(ImGuiKey_Space);
    CHECK(Asks::showing(true, false) == nullptr);
    Asks::clear();
    TestExtension::unloadAll();
}
