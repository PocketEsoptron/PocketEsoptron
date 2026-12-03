#pragma once
#include <GL/glew.h>
#include <sol/sol.hpp>
#include <memory>
#include <string>
#include <tuple>
#include "keybindings.hpp"
#include "net.hpp"
#include "extensions.hpp"
#include "controls.hpp"
#include "screens.hpp"
#include "packets/game_traffic.hpp"
#include "accounts.hpp"

namespace ItemCatalog { class Catalog; }
namespace ItemFiles { struct Status; }
namespace MiniMap { struct Spot; }
namespace MapTracking { struct MapView; }

namespace LuaFunctions {
    // Every function an extension can call, each with the permission it needs.
    // A call without it does nothing and gives nil (false for yes/no ones),
    // with one log line per function per extension.
    void registerLuaFunctions(sol::state& luaState);
    // the name and permission of each function registered above, as
    // "Net_Get" or "WebSocket.connect", for the tests
    struct Bound {
        std::string name;
        Extensions::ExtensionPermissionTypes permission;
    };
    const std::vector<Bound>& boundFunctions();
    // the registry table where each bound function sits under its name, so a test can
    // tell a global that came through bind from one that didn't
    inline const char* BOUND_TABLE = "overlayBoundFunctions";

    struct LuaInterval
    {
        int id;
        int milliseconds;
        double nextExecution;
        Extensions::Extension* owner;
        sol::protected_function callback;
    };
    extern std::vector<LuaInterval> intervals;
    // removes the extension's intervals, see Extensions::unload
    void forgetIntervals(Extensions::Extension* owner);

    void ImGUI_Text(const std::string& str, sol::optional<sol::table> table);
    void ImGUI_Button(const std::string& label, sol::protected_function callback, sol::optional<sol::table> options);
    // ImGUI_Image(texture or web link, width, height, { onClick = function })
    // Sizes are pixels at 1080p. image is a texture, a handle from GetWebImage
    // or a web link; a link needs Network Access and goes through WebImages,
    // a grey box shows until it's there. True when it was clicked.
    bool ImGUI_Image(sol::object image, float width, float height, sol::optional<sol::table> options);
    // a web image's download size at most
    inline const size_t ImageMaxBody = 4 * 1024 * 1024;
    bool ImGUI_Checkbox(const std::string& label, bool currentValue);
    // a muted line with a spinner, for something under way
    void ImGUI_Waiting(const std::string& text);
    // a muted line for nothing there yet
    void ImGUI_Empty(const std::string& text);
    // the text and a bar, fraction 0 to 1, nil when it isn't known
    void ImGUI_Progress(const std::string& text, sol::optional<float> fraction);
    float ImGUI_SliderFloat(const std::string& label, float currentValue, float minValue, float maxValue);
    int ImGUI_SliderInt(const std::string& label, int currentValue, int minValue, int maxValue);
    double ImGUI_Number(const std::string& label, double currentValue, sol::optional<sol::table> options);
    bool ImGUI_Toggle(const std::string& label, bool currentValue, sol::optional<sol::table> options);
    sol::object ImGUI_Tabs(sol::table names, sol::this_state state);
    bool ImGUI_Header(const std::string& label, sol::optional<sol::table> options);
    void ImGUI_EndHeader();
    sol::object ImGUI_SideList(const std::string& id, sol::table items, sol::optional<sol::table> options, sol::this_state state);
    void ImGUI_EndSideList();
    // View on the controller inside the part beside a side list: the highlight
    // goes back to the list's open item. False when it isn't in one.
    bool PadLeaveSideList();
    sol::variadic_results ImGUI_RightClick(const std::string& id, sol::table items, sol::this_state state);
    sol::variadic_results ImGUI_InputText(const std::string& label, const std::string& currentText, sol::optional<sol::table> options,
        sol::this_state state);
    void ImGUI_SameLine();
    void ImGUI_Tooltip(const std::string& text);
    // Notice(text, { kind = "error" | "tip" | "done", id }): a short message
    // in the menu, kept on the extension's page. A tip shows once, id tells
    // tips apart. False when it wasn't shown.
    bool Notice(const std::string& text, sol::optional<sol::table> options);
    // Dot(part, on): an attention dot on one of its tabs, headers or controls,
    // by name or label, false takes it off. On a tab or header it goes once
    // that part has been open 2 seconds, on a control once it's used. At
    // most 3 at once.
    void Dot(const std::string& part, sol::optional<bool> on);
    void ImGUI_Separator();
    sol::table GetScreens(sol::this_state state);
    sol::table screensTable(const Screens::Up& up, sol::state_view lua);
    // GetScreenPicture(screen, options): { texture, width, height } of a screen
    // that is up, nil when it isn't. options.width, 1280 when not given.
    sol::object GetScreenPicture(const std::string& screen, sol::optional<sol::table> options, sol::this_state state);
    sol::object screenPictureTable(const std::string& screen, int width, const Screens::Up& up, sol::state_view lua);
    std::string RegisterKeybind(int glfwKey, sol::protected_function callbackFunction, sol::optional<int> modifiers,
        sol::optional<std::string> label);
    bool DeleteKeybind(const std::string& uuid);
    std::string WhyNotMenuLabel(const std::string& label);
    std::string AddMenuItem(const std::string& label, sol::protected_function callbackFunction);
    bool RemoveMenuItem(const std::string& id);
    void DefineExtensionSetting(const std::string& id, const std::string& label, const std::string& type, sol::object defaultValue,
        sol::object minOrOptions, sol::optional<float> max);
    sol::object GetExtensionSetting(const std::string& id, sol::this_state state);
    sol::variadic_results LoadTextureFromFileLua(const std::string& path, sol::this_state state);
    sol::object GetMapView(sol::this_state state);
    // GetMapView's table for a view, nil while it isn't shown
    sol::object mapViewTable(const MapTracking::MapView& view, sol::state_view lua);
    void FollowMapWhileMoving();
    // left, right: the widest stretch across the map between y0 and y1 that
    // the game's map UI and the floor picker leave free, nil while the map
    // isn't open. In overlay pixels, like GetMapView.
    sol::variadic_results FreeSpace(float y0, float y1, sol::this_state state);
    sol::table GetPlayer(sol::this_state state);
    // GetPlayer's table for a spot the minimap gave
    sol::table playerTable(const MiniMap::Spot& spot, sol::state_view lua);
    sol::object GetMapGrid(int mapId, sol::this_state state);
    GLuint GetMapTile(int mapId, int x, int y, int size);
    sol::table GetItems(sol::this_state state);
    sol::object GetRoutes(sol::this_state state);
    void CheckForMapItems();
    sol::object GetItemTypes(sol::this_state state);
    sol::object GetItemPositions(int type, sol::this_state state);
    sol::object GetItemRegions(sol::this_state state);
    sol::object GetItemIcon(int type, sol::this_state state);
    sol::object GetMapFloor(int groupId, int floorId, sol::this_state state);
    sol::table GetGameTraffic(sol::this_state state);
    // what GetGameTraffic and the GameTraffic trigger give
    sol::table gameTrafficTable(bool on, const GameTraffic::Status& status, sol::state_view lua);
    // GetGameServer(), with the Game server permission: { server, name,
    // utcOffset, nextReset }. server is america, europe, asia, tw_hk_mo or
    // china, name what the menu shows, utcOffset the server's clock against
    // UTC in hours, nextReset the Unix second the game's next day starts
    // (4:00 server time). Nil until the player picks one.
    sol::object GetGameServer(sol::this_state state);
    // what GetGameServer and the GameServer trigger give, for a server key
    // at a Unix second. The trigger's changed is "server" or "reset" (a
    // new game day).
    sol::object gameServerTable(const std::string& key, int64_t now, sol::state_view lua);
    // GetFinds(after), with Map info: the map items the player did while the
    // overlay read the game's traffic, the newest 256 of the run after the id
    // given (all of them without one), oldest first. Each { id, how, type, map,
    // x, y, object } and point, or when it can't tell which: maybe, the ones it
    // can be, nearest first, rivals, the objects about as near whose map item
    // it may be instead, and maybe_none = true when it may be none of them: its
    // floor isn't known, or for an enemy one that fits was ticked without a
    // kill found or it isn't known whose world it was. how is opened, picked_up, solved, used (a
    // viewpoint looked from), killed (an enemy, in the player's own world) or
    // back. object is the game's object as
    // "group/config", "" for a puzzle. A pickup also has item, the game's item
    // got, and back_at when it grows back (Unix seconds);
    // one that grows back by the server's clock isn't found while no server is
    // picked, and is left out for an extension without Game server, as its time
    // would tell the server. A killed enemy has back_at too, up to a day later
    // without a server or Game server. A back find is an object or an enemy
    // waiting to come back seen again, so back before its time: object, type and where, no point. Ids go
    // up, also from one run to the next. The Finds trigger's changed is "new".
    sol::table GetFinds(sol::optional<uint64_t> after, sol::this_state state);
    // SetFindsDone(done, growing), with Map info: the point ids the extension has
    // as done, and what waits to come back, each { object, points, back_at } as
    // GetFinds gave it (object may be missing). The finds pass over what's done,
    // and a waiting object seen again comes as a back find. With more than one
    // extension only the points all of them have count. Called again it replaces
    // what it gave before.
    void SetFindsDone(sol::table done, sol::optional<sol::table> growing);
    void forgetFinds(Extensions::Extension* owner);
    sol::table findsTable(uint64_t after, sol::state_view lua);
    // GetAccount("hoyolab_map" or "appsample"): { site, state, problem, account }.
    // state is logged_out, window_open, logged_in, needs_login or captcha,
    // problem what went wrong last for the player, "" when nothing did.
    // account (HoYoLAB's id, appsample's email) and name (HoYoLAB's nickname)
    // only with the site's account permission. Nil for a site it doesn't know.
    sol::object GetAccount(const std::string& site, sol::this_state state);
    // what GetAccount and the Account trigger give
    sol::table accountTable(Accounts::Site site, const Accounts::Status& status, sol::state_view lua);
    // Opens the site's login window, from its menu only, with the site's
    // account permission. It closes on its own once logged in.
    void LogIn(const std::string& site);
    void LogOut(const std::string& site);
    // Marks_Start(sites, "fetch" or "change", add, remove, onDone) gives an id,
    // nil when refused (logged). sites is "hoyolab_map", "appsample" or a list
    // of them, each needing its account permission; add and remove are lists
    // of HoYoLAB point ids, for "change"; for "fetch", add's ids that can't
    // be marked on the site come back in skipped. "restore" takes one site and a
    // backup's name from Marks_Backups instead of add, and only adds back
    // what that backup had. The jobs run one after another on
    // the overlay's own thread. The answer has a table per site name: { ok,
    // error, marks, added, removed, kept, skipped, backup }, see Marks::SiteResult.
    // onDone gets it once; without onDone Marks_Result(id) gives nil while it
    // runs, then the answer once. An answer nobody took goes after 5 minutes.
    sol::object MarksStart(sol::object sites, const std::string& action, sol::object add, sol::object remove, sol::object onDone,
        sol::this_state state);
    sol::object MarksResult(int id, sol::this_state state);
    // Marks_Backups(site): the backups of the account logged in there, newest
    // first, { { name, count, date = "2026-11-16 14:02" }, ... }; the site's
    // account permission is needed, an empty list without it
    sol::table MarksBackups(const std::string& site, sol::this_state state);
    // gives the jobs that are done to their onDone, see UpdateAnswers
    void UpdateMarks();
    // drops the extension's jobs and answers, see Extensions::unload
    void forgetMarks(Extensions::Extension* owner);
    // the most point ids one Marks_Start takes, add and remove together
    inline const size_t MarksMaxIds = 200000;
    // image is a texture the extension may draw, or a handle from GetWebImage
    void DrawImage(double image, float x0, float y0, float x1, float y1, sol::optional<float> alpha);
    sol::variadic_results GetWebImage(const std::string& url, sol::optional<sol::table> options, sol::this_state state);
    sol::object GetPointGuide(double pointId, sol::this_state state);
    // DrawText(text, x, y, size, color, { wrap = width }), color is 0xRRGGBBAA
    void GDrawText(const std::string& text, float x, float y, sol::optional<float> size, sol::optional<uint32_t> color,
        sol::optional<sol::table> options); // The "G" is only there because DrawText is already used by the Windows API
    // the overlay's colours (0xRRGGBBAA) and sizes (pixels, from the font
    // size now) in the player's look, see Controls::Theme
    sol::table GetTheme(sol::this_state state);
    sol::table themeTable(const Controls::Theme& theme, sol::state_view lua);
    // width, height of the text DrawText would draw
    std::tuple<float, float> TextSize(const std::string& text, sol::optional<float> size, sol::optional<sol::table> options);
    // DrawPadKeys(pad, x, y, height): the controller keys for a pad name
    // ("Menu+LB", "View", "Up", as ClickArea takes) drawn as the overlay draws
    // them, height tall (the font size without), x, y the top left. With Menu
    // held a Menu combo shows only the key still to press, the others fade.
    // For a button's own label while the controller drives the map
    // (GetMousePosition's reach above 0). PadKeysSize(pad, height) is their width.
    void DrawPadKeys(const std::string& pad, float x, float y, sol::optional<float> height);
    float PadKeysSize(const std::string& pad, sol::optional<float> height);
    // filled, or { outline = thickness }; DrawRect also takes { rounding = radius }
    void DrawRect(float x0, float y0, float x1, float y1, sol::optional<uint32_t> color, sol::optional<sol::table> options);
    void DrawCircle(float x, float y, float radius, sol::optional<uint32_t> color, sol::optional<sol::table> options);
    // DrawBadge(x, y, radius, icon, { ring = color, faded = true }): a round
    // badge like the game's map icons, the icon a texture of its own or 0
    void DrawBadge(float x, float y, float radius, sol::optional<GLuint> icon, sol::optional<sol::table> options);
    // DrawBubble(x, y, radius, text, { color, sign = "clock" }): a small bubble with
    // a count or a sign, or a clock in it for something that comes back later
    void DrawBubble(float x, float y, float radius, const std::string& text, sol::optional<sol::table> options);
    // ClickArea(x0, y0, x1, y1, { thing = true }) gives clicked, hovered,
    // right-clicked. With the controller on the map, the box the pointer is on
    // is the hovered one, Menu clicks it and D-pad Up right-clicks it. thing:
    // a thing on the map the pointer goes onto; any other box is a button,
    // which it never goes onto. pad: "Menu+LB", "Menu+RB", "Menu+Up" or
    // "View" clicks it then; the first box drawn with it takes it, and shows
    // the combo on it. "LB", "RB" and "Up" too, in
    // place of walking and right-clicking while the button is drawn. hint and
    // rightHint: a word or two for what a tap and a right-click do, shown
    // beside the pointer ("Select" without hint, nothing without rightHint)
    // unless a button shows that key, and beside the combo on a box too big to
    // cover, as a picture. selected: the pointer goes onto this box when it
    // becomes the selected one, as the thing a card shows.
    std::tuple<bool, bool, bool> ClickArea(float x0, float y0, float x1, float y1, sol::optional<sol::table> options);
    void PushClipRect(float x0, float y0, float x1, float y1);
    void PopClipRect();
    // Net_Get and Net_Post wait for the answer, at most 5 s. Net_Start doesn't:
    // Net_Start(url, options, onDone) gives an id, the request runs on its own
    // thread. options: method ("GET" or "POST") and body. The answer is
    // { status, body }, or { error } with "timeout", "too_big", "refused" or
    // "failed". onDone gets it once, in the frame after it came; without
    // onDone Net_Result(id) gives nil while it waits, then the answer once.
    // Each body is 16 MB at most, Net_Start's whole request 30 s.
    sol::object NetGet(const std::string& url, sol::this_state state);
    sol::object NetPost(const std::string& url, const std::string& data, sol::this_state state);
    sol::object NetStart(const std::string& url, sol::object options, sol::object onDone, sol::this_state state);
    sol::object NetResult(int id, sol::this_state state);
    inline const size_t NetMaxBody = 16 * 1024 * 1024;
    inline const int NetWaitMs = 5000;
    inline const int NetStartMs = 30000;
    // requests of one extension waiting or not collected yet
    inline const int NetMaxWaiting = 16;
    // Windows' open and save windows, from the function of the extension's
    // button or key only, else nil. filter: { "JSON", "*.json" } or nil for
    // all files. The answer is { name, data } for an open, { name } for a
    // save, or { error } with "cancelled", "too_big" or "failed". onDone gets
    // it once; without onDone FileDialogResult(id) gives nil while the window
    // is open, then the answer once. One window at a time, 64 MB at most.
    sol::object OpenFileDialog(sol::object filter, sol::object onDone, sol::this_state state);
    sol::object SaveFileDialog(const std::string& name, const std::string& data, sol::object filter, sol::object onDone,
        sol::this_state state);
    sol::object FileDialogResult(int id, sol::this_state state);
    // each turn of the overlay, drawn or not: file windows, web requests and
    // sockets give what came to their handlers
    void UpdateAnswers();
    // answers to their onDone, the focus back to the game
    void UpdateFileDialogs();
    // drops the extension's answers, see Extensions::unload
    void forgetFileDialogs(Extensions::Extension* owner);
    // gives the requests that are done to their onDone, see UpdateAnswers
    void UpdateNetRequests();
    // stops the extension's requests and drops their answers, see Extensions::unload
    void forgetNetRequests(Extensions::Extension* owner);
    // its requests waiting or not collected, for the tests
    int netRequestsOf(const Extensions::Extension* owner);
    sol::object JSONEncode(sol::object value, sol::this_state state);
    sol::object JSONDecode(const std::string& json, sol::this_state state);
	sol::optional<std::string> ReadFile(const std::string& path);
	bool WriteFile(const std::string& path, const std::string& contents);
	bool AppendFile(const std::string& path, const std::string& contents);
    bool FileExists(const std::string& path);
    sol::object ListDirectory(const std::string& path, sol::this_state state);
    // An extension's web socket, WebSocket.new() in Lua. It runs on its own
    // thread: connect(url, handlers) gives true once it's trying and returns at
    // once. handlers is optional: onOpen(), onMessage(message) and
    // onClose(reason), each called in a frame, reason "closed", "refused",
    // "timeout", "too_many_messages" or "failed". Without onMessage, poll and
    // pollAll take the messages. send queues, also while connecting; close
    // asks it to end. Each way holds 1000 messages at most.
    struct SocketLink;
    struct Socket {
        std::shared_ptr<SocketLink> link;
        Socket() = default;
        Socket(const Socket&) = delete;
        Socket& operator=(const Socket&) = delete;
        ~Socket();
    };
    bool WebSocketConnect(Socket& socket, const std::string& url, sol::optional<sol::table> handlers);
    bool WebSocketSend(Socket& socket, const std::string& message);
    sol::object WebSocketPoll(Socket& socket, sol::this_state state);
    sol::object WebSocketPollAll(Socket& socket, sol::this_state state);
    bool WebSocketIsConnected(Socket& socket);
    void WebSocketClose(Socket& socket);
    inline const size_t SocketMaxQueued = 1000;
    // sockets of one extension open or connecting
    inline const int SocketMax = 16;
    // calls the handlers and lets go of ended sockets, see UpdateAnswers
    void UpdateSockets();
    // ends the extension's sockets without calling it again, see Extensions::unload
    void forgetSockets(Extensions::Extension* owner);
    // its sockets not let go of yet, for the tests
    int socketsOf(const Extensions::Extension* owner);
	double CompareImages(GLuint textureID1, GLuint textureID2, int accuracy);
    double GetOSTimeMS(); // Yeah I think we need to expose this because Lua doesn't have a way to get time, since with don't include sol::lib:os
    int SetInterval(sol::protected_function callback, int milliseconds);
    void ClearInterval(int id);
    void UpdateIntervals();
    // By a permission's fixed name ("network") or an overlay setting's name.
    // PermissionState gives "allowed", "not_asked", "refused" (this start),
    // "never" (Never ask again) or "off" (switched off on its Permissions
    // tab), nil for a name nothing has. AskForPermission queues the question,
    // it shows while the map or menu is open. A "refused" is asked again only
    // from a button's or key's function, or right after the player flips one
    // of its switches.
    sol::object PermissionState(const std::string& name, sol::this_state state);
    void AskForPermission(const std::string& name);
    // OpenPermissions(name): its Permissions tab, from its menu only; with a
    // permission's name the tab scrolls to its row and outlines it for a moment
    void OpenPermissions(sol::optional<std::string> name);

    // The cursor in overlay pixels and how far round it a ClickArea box still
    // takes it. Without Mouse anywhere only over the game window, nil anywhere
    // else. With the controller on the map: the game's middle mark, and its
    // ring's radius as the reach (0 with the mouse).
    sol::variadic_results GetMousePosition(sol::this_state state);
    // GetMousePosition's answer for a cursor on the screen: game is the game
    // window's client area on screen (nullopt without the game), overlay the
    // overlay window's corner
    std::optional<std::pair<int, int>> mouseFor(POINT cursor, const std::optional<RECT>& game, POINT overlay, bool anywhere);

    // what the GetItem functions give, from the catalog passed in (nullptr for none)
    namespace Items {
        // takes the catalog the GetItem functions read until the next frame, and frees
        // the icons of an older one; call before the extensions update
        void beginFrame();
        // GetItems' table
        sol::table table(uint64_t version, const ItemFiles::Status& status, sol::state_view lua);
        sol::table types(const ItemCatalog::Catalog* catalog, sol::state_view lua);
        sol::object positions(const ItemCatalog::Catalog* catalog, int type, sol::state_view lua);
        sol::table regions(const ItemCatalog::Catalog* catalog, sol::state_view lua);
		sol::object routes(const ItemCatalog::Catalog* catalog, sol::state_view state);
    }

}
