// immersive_ostim.asi - a VISE plugin: finds OStimGTA's menu link, hears RaceMenu, and lets menu.cpp speak.
// SPDX-License-Identifier: GPL-3.0-only
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <map>
#include <string>
#include <cstdlib>
#include <cstring>
#include <memory>
#include "vise.h"
#include "menu.h"
#include "mode.h"
#include "hud.h"
#include "people.h"
#include "game_boxes.h"
#include "vise/game_ui.hpp"

#define VERSION "0.7.0"

static const vise_host_api_v1* g_host;
static std::unique_ptr<Menu> g_menu;
static Hud g_hud;
static vise_handle_t g_tick, g_sub[7];
static const OmlApi* g_api;
static HMODULE g_ostim;
static ULONGLONG g_looked, g_beat, g_heard, g_asked, g_open_at;
static bool g_wrong, g_ready;

static vise_str_view_t view(const char* s) { return {s, std::strlen(s)}; }
static void log_line(vise_log_level_t level, const char* text) { g_host->log(g_host->ctx, level, view(text)); }
static bool emit(const Event& e) {
    return g_host->emit_event(g_host->ctx, {e.name.data(), e.name.size()}, {e.json.data(), e.json.size()}, VISE_EVENT_EMIT_DEFERRED) == VISE_OK;
}

static void look_for_ostim(ULONGLONG now) {
    if (g_api) {
        HMODULE m = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(g_api), &m) && m == g_ostim) return;
        g_api = nullptr; g_ostim = nullptr;
        g_menu->link(nullptr);
        g_hud.link(nullptr);
        log_line(VISE_LOG_INFO, "immersive ostim: OStimGTA was unloaded");
    }
    if (g_looked && now - g_looked < 2000) return;
    g_looked = now;
    HMODULE all[1024]; DWORD need = 0;
    if (!EnumProcessModules(GetCurrentProcess(), all, sizeof all, &need)) return;
    const DWORD n = need / sizeof(HMODULE) < 1024 ? need / sizeof(HMODULE) : 1024;
    for (DWORD i = 0; i < n; ++i) {
        const auto get = reinterpret_cast<OmlGetFn>(reinterpret_cast<void*>(GetProcAddress(all[i], OML_EXPORT)));
        if (!get) continue;
        const OmlApi* a = get(OML_VERSION);
        if (!a || a->size < sizeof(OmlApi)) {
            if (!g_wrong) log_line(VISE_LOG_WARN, "immersive ostim: this OStimGTA has another version of the menu link");
            g_wrong = true;
            return;
        }
        g_api = a; g_ostim = all[i];
        g_menu->link(a);
        g_hud.link(a);
        log_line(VISE_LOG_INFO, "immersive ostim: OStimGTA found");
        return;
    }
}

// ---- The game's own prompts at the lower right ----
static vise_gameui_api_v1 g_ui;
static bool g_no_prompts;             // tried and failed; tried again a minute later
static ULONGLONG g_failed_at;
static Mode g_mode;
static struct { uint32_t id; const char* text; ULONGLONG checked, failing; } g_prompt[Mode::PROMPTS];
static const uint32_t BUTTON[Mode::PROMPTS] = {0xE3BF959Bu, 0x3B24C470u, 0x07B8BEAFu, 0xE3BF959Bu, 0x07B8BEAFu};  // INPUT_CONTEXT_X, _B, _RT, _X, _RT

static bool prompts_there() {
    if (g_ui.available) return true;
    using Get = int(VISE_CALL*)(void*, uint32_t);
    const HMODULE core = GetModuleHandleW(L"vise_core.dll");
    const auto get = core ? reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(core, "vise_core_get_gameui_api"))) : nullptr;
    vise_gameui_api_v1 a{};
    if (!get || !get(&a, sizeof a) || !a.available || a.size < offsetof(vise_gameui_api_v1, prompt_shown) + sizeof a.prompt_shown ||
        !a.prompt_show_for || !a.prompt_shown || !a.prompt_pressed || !a.prompt_hide) return false;
    g_ui = a;
    return true;
}
static void show_prompt(int i, const char* text, ULONGLONG now) {  // null: none
    auto& p = g_prompt[i];
    if (!text) p.failing = 0;
    if (p.id && text && now - p.checked >= 1000) {
        p.checked = now;
        int32_t there = 0;
        if (g_ui.prompt_shown(g_ui.ctx, p.id, &there) == VISE_OK && !there) { g_ui.prompt_hide(g_ui.ctx, p.id); p.id = 0; }
    }
    if (p.id && p.text != text) {
        const vise_status_t s = g_ui.prompt_hide(g_ui.ctx, p.id);
        if (s == VISE_ERR_UNAVAILABLE) return;  // not now
        p.id = 0;
    }
    if (p.id || !text) return;
    if (prompts_there() && g_ui.prompt_show_for(g_ui.ctx, text, BUTTON[i], &p.id) == VISE_OK && p.id) {
        p.text = text; p.checked = now; p.failing = 0;
        return;
    }
    p.id = 0;
    if (!p.failing) p.failing = now;
    else if (now - p.failing > 3000) {
        g_no_prompts = true; g_failed_at = now; p.failing = 0;
        log_line(VISE_LOG_WARN, "immersive ostim: the game's prompts can't be used, OStim's menu opens at once");
    }
}
static bool in_car() {
    vise_native_ctx_v1 me{}, c{};
    me.size = c.size = sizeof me;
    if (g_host->invoke_native(g_host->ctx, 0x6471F11FF69D8A77ull, &me) != VISE_OK || !me.returns[0]) return false;  // PLAYER::PLAYER_PED_ID
    c.arg_count = 2;  // a handle is two words
    c.args[0] = me.returns[0]; c.args[1] = me.returns[1];
    return g_host->invoke_native(g_host->ctx, 0x124601077D955A79ull, &c) == VISE_OK && (c.returns[0] & 0xFF);  // PED::IS_PED_SITTING_IN_ANY_VEHICLE
}

// ---- D-pad right: the people of the scene, in the game's own boxes for Jason and Lucia ----
static constexpr uint32_t LUCIA = 0xD058819Fu, JASON = 0x072B3FF4u;
static constexpr uint32_t D_RIGHT = 0xF72F6DE8u, NEXT_ONE = 0x9654DBE5u;       // the game's control for it; INPUT_CONTEXT_RB
static constexpr uint32_t NO_SWITCH = 0x5F6C1D83u;                         // the game's own word for "no changing of characters now"
static People g_people;
static GameBoxes g_boxes;
static bool g_blocked;

struct Pair { uint64_t a = 0, b = 0; };
static bool native(uint64_t hash, std::initializer_list<uint64_t> args, Pair& out) {
    vise_native_ctx_v1 c{};
    c.size = sizeof c;
    for (uint64_t v : args) c.args[c.arg_count++] = v;
    if (g_host->invoke_native(g_host->ctx, hash, &c) != VISE_OK) return false;
    out = {c.returns[0], c.returns[1]};
    return true;
}
static bool pressed(uint32_t control) {
    Pair r;
    return native(0x6A8DA5B50C5DE432ull, {0, control}, r) && (r.a & 0xFF);  // PAD::IS_CONTROL_PRESSED
}
static void block_switch(bool on) {  // holding D-pad right must not end in the real change to Jason
    Pair r;
    if (on) {
        if (native(0x5BCEDE49ECAADB25ull, {NO_SWITCH}, r) && (r.a & 0xFF)) return;  // MISC::_IS_CONTEXT_GOAL_ACTIVE: ours or the game's own
        if (native(0xA2BD4F18E965537Bull, {NO_SWITCH}, r)) {                        // MISC::ACTIVATE_GOAL_CONTEXT
            if (!g_blocked) log_line(VISE_LOG_INFO, "immersive ostim: the game's own change of characters waits for the scene to end");
            g_blocked = true;
        }
    } else if (g_blocked) {
        native(0xEB6E2CA502645108ull, {NO_SWITCH}, r);                              // MISC::DEACTIVATE_GOAL_CONTEXT
        g_blocked = false;
    }
}
static uint32_t player_character() {
    Pair i, c;
    return native(0x26A8372BB81C7A4Full, {}, i) && native(0x6BB683FC651CCE47ull, {i.a}, c) ? static_cast<uint32_t>(c.a) : 0;  // GET_PLAYER_INDEX, _GET_PLAYER_CHARACTER_HASH
}
static GameBoxes::Picture portrait(uint32_t character) {  // the one the game puts in these boxes
    Pair n, d;
    if (!native(0x45651669594B90BAull, {character}, n) || !native(0x85F32F00ECA27047ull, {n.a & 0xFFFFFFFFu}, d) || !d.a) return {};  // _GET_PERSCHAR_NAME, _STREAMING_PRESET_GET_CHARACTER_TEXTURE
    return {d.a, static_cast<uint32_t>(-1502608297)};
}
static bool is_character(const OmlActor& a, uint32_t character) {
    Pair h, p;
    return native(0xCFF4391AEED220A9ull, {character}, h) && (h.a || h.b) && native(0x9351E011CE38F58Eull, {h.a, h.b}, p) &&  // _QUERY_PERSCHAR_INDEX_FROM_HASH, _GET_PERSCHAR_PED_INDEX
           (p.a || p.b) && p.a == a.ped[0] && p.b == a.ped[1];
}
static GameBoxes::Picture plain(bool woman, int nth) {  // nobody has a portrait but those two
    static std::map<std::string, uint64_t> have;
    const std::string n = std::string(woman ? "box_woman" : "box_man") + std::to_string(std::min(nth, 4));
    uint64_t& key = have[n];
    if (!key && g_ui.available && g_ui.picture_load &&
        g_ui.picture_load(g_ui.ctx, ("immersive_ostim/" + n + ".png").c_str(), ("immersive_ostim_" + n).c_str(), &key) != VISE_OK) key = 0;
    uint32_t h = 0;  // the picture inside carries the same name
    for (char c : "immersive_ostim_" + n) { h += static_cast<uint8_t>(c); h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; h += h << 15;
    return {key, h};
}

static void close_people(ULONGLONG now) {
    g_people = {};
    g_boxes.hide(now);
    block_switch(false);
}
static void run_people(ULONGLONG now, bool busy) {
    static ULONGLONG key_since, asked;
    static bool next_was = true;
    static OmlState s;
    static GameBoxes::Picture pic[OML_MAX_ACTORS];
    static uint32_t who_plays;
    g_boxes.tick(now);
    const int hints = g_api->Hints();
    if (!(hints & OML_HINT_SCENE)) { if (g_people.open() || g_blocked) close_people(now); key_since = 0; return; }
    if (now - asked >= 500) { asked = now; block_switch(true); }
    People::In in;
    OmlPad p{};
    p.size = sizeof p;
    const bool pad = g_api->GetPad(&p) && p.connected;
    if (!(pad && (p.held & OML_PAD_RIGHT)) && pressed(D_RIGHT)) { if (!key_since) key_since = now; } else key_since = 0;  // the keyboard's
    in.held = (hints & OML_HINT_PEOPLE) || (key_since && now - key_since >= 200);
    const bool r1 = (pad && (p.held & OML_PAD_R1)) || pressed(NEXT_ONE);
    in.next = r1 && !next_was; next_was = r1;
    if (!in.held && !g_people.open()) { g_people.tick(in); return; }
    const bool was = g_people.open();
    s.size = sizeof s;
    if (!g_api->GetState(&s) || !s.active) { g_people.tick(in); g_boxes.hide(now); return; }
    in.cancel = busy;
    in.count = std::min<int>(s.actorCount, OML_MAX_ACTORS);
    in.now = s.person;
    in.player = -1;
    for (int i = 0; i < in.count; ++i) if (s.actor[i].isPlayer) in.player = i;
    if (!was) who_plays = player_character();
    in.side = who_plays == JASON ? People::LEFT : People::RIGHT;
    const People::Out o = g_people.tick(in);
    if (o.take >= 0) {
        if (o.take != s.person) g_api->SetPerson(o.take);
        log_line(VISE_LOG_INFO, ("immersive ostim: person " + std::to_string(o.take + 1) + " of " + std::to_string(in.count) + (o.take == in.player ? ", the player" : "")).c_str());
    }
    if (!o.open) { g_boxes.hide(now); return; }
    if (!was) {
        prompts_there();
        int women = 0, men = 0;
        for (int i = 0; i < in.count; ++i) {
            const OmlActor& a = s.actor[i];
            const uint32_t c = i == in.player ? who_plays : is_character(a, LUCIA) ? LUCIA : is_character(a, JASON) ? JASON : 0;
            pic[i] = c == LUCIA || c == JASON ? portrait(c) : GameBoxes::Picture{};
            if (!pic[i].dictionary) pic[i] = plain(a.isFemale, a.isFemale ? ++women : ++men);
        }
    }
    g_boxes.show(pic[o.who[People::LEFT]], pic[o.who[People::RIGHT]], o.lit);
}

static void stop_mode() {
    g_people = {}; g_boxes.stop(); block_switch(false);
    g_mode.drop();
    g_hud.stop([](const Event& e) { emit(e); });
    for (int i = 0; i < Mode::PROMPTS; ++i) show_prompt(i, nullptr, 0);
}
static void run_mode(ULONGLONG now, int want) {
    static bool was_on;
    if (g_no_prompts && now - g_failed_at > 60000) g_no_prompts = false;
    Mode::In in;
    static ULONGLONG looked;
    if (g_mode.on() && !(g_api->Hints() & OML_HINT_SCENE) && now - looked > 500) { looked = now; if (in_car()) g_mode.drop(); }
    in.now = now; in.want = want; in.hints = g_api->Hints(); in.menu_up = g_menu->up() || g_open_at; in.no_prompts = g_no_prompts; in.look = g_api->Look();
    for (int i = 0; i < Mode::PROMPTS; ++i) {
        int32_t hit = 0;
        if (g_prompt[i].id && g_ui.prompt_pressed(g_ui.ctx, g_prompt[i].id, &hit) == VISE_OK) in.hit[i] = hit != 0;
    }
    {   // the prompts may not hear their buttons while the game's controls are off in a scene
        static bool x = true, r2 = true;
        OmlPad p{};
        p.size = sizeof p;
        const bool pad = g_api->GetPad(&p) && p.connected, x2 = pad && (p.held & OML_PAD_X), r = pad && p.rt > 0.5f;
        if (g_prompt[Mode::GO].id && x2 && !x) in.hit[Mode::GO] = true;
        if (g_prompt[Mode::GO_HANDS].id && r && !r2) in.hit[Mode::GO_HANDS] = true;
        x = x2; r2 = r;
    }
    in.leave_held = in.hints & OML_HINT_B;
    if (g_hud.wheel_up()) in.hit[Mode::MENU] = in.leave_held = false;
    else if (!in.leave_held && g_mode.on()) {  // the same button of the keyboard
        vise_native_ctx_v1 c{};
        c.size = sizeof c; c.arg_count = 2; c.args[1] = BUTTON[Mode::LEAVE];
        in.leave_held = !(in.hints & OML_HINT_CAMERA_LIST) && g_host->invoke_native(g_host->ctx, 0x6A8DA5B50C5DE432ull, &c) == VISE_OK && (c.returns[0] & 0xFF);  // PAD::IS_CONTROL_PRESSED
    }
    const Mode::Out o = g_mode.tick(in);
    if (o.end_scene) { OmlCommand c{}; c.type = OML_END_SCENE; g_api->Command(&c); }
    if (o.set_camera) g_api->SetCamera(o.camera);
    if (o.go) g_api->GoThere(o.hands);
    if (o.open != OML_OPEN_NONE && !g_menu->up()) {
        g_open_at = now;
        g_menu->open(o.open);
        log_line(VISE_LOG_INFO, "immersive ostim: OStim's menu was asked for");
    }
    if (g_mode.on()) prompts_there();
    static const bool told = (g_hud.log([](const std::string& s) { log_line(VISE_LOG_WARN, ("immersive ostim: " + s).c_str()); }), true);
    (void)told;
    g_hud.pictures(g_ui.available ? &g_ui : nullptr);
    g_hud.tick(now, g_mode.on(), in.menu_up || (in.hints & OML_HINT_CAMERA_LIST), [](const Event& e) { emit(e); }, in.look & OML_LOOK_WALKING);
    const bool wheel = g_hud.wheel_up();  // it has the screen and the buttons
    run_people(now, in.menu_up || wheel || (in.hints & OML_HINT_CAMERA_LIST) || (in.look & (OML_LOOK_WALKING | OML_LOOK_HELD)));
    show_prompt(Mode::MENU, o.show[Mode::MENU] && !wheel ? "OStim menu" : nullptr, now);
    show_prompt(Mode::LEAVE, o.show[Mode::LEAVE] && !wheel ? "Hold: Leave OStim" : nullptr, now);
    static const char* const THERE[2][6] = {{"", "Go to the bed", "Go to the bench", "Go to the chair", "Go to the table", "Go to the wall"},
                                            {"", "Use the bed", "Use the bench", "Use the chair", "Use the table", "Use the wall"}};
    const int kind = in.look & 0xFF;
    show_prompt(Mode::GO, !o.show[Mode::GO] || wheel || kind > 5 ? nullptr : in.look & OML_LOOK_CHOSEN ? "Don't use it" : THERE[!(in.hints & OML_HINT_SCENE)][kind], now);
    show_prompt(Mode::GO_HANDS, o.show[Mode::GO_HANDS] && !wheel ? "Go there hand in hand" : nullptr, now);
    show_prompt(Mode::DIRECTOR, !o.show[Mode::DIRECTOR] ? nullptr : o.director_on ? "Stop Director" : "Director", now);
    if (was_on != g_mode.on()) {
        was_on = g_mode.on();
        log_line(VISE_LOG_INFO, was_on ? "immersive ostim: OStim mode on" : "immersive ostim: OStim mode off");
    }
    if (g_no_prompts && was_on && !(in.hints & OML_HINT_SCENE) && !in.menu_up) { g_mode.drop(); g_open_at = now; g_menu->open(OML_OPEN_MAIN); }
}

static void VISE_CALL on_event(void*, vise_str_view_t name, vise_str_view_t payload) {
    if (!g_menu) return;
    const std::string n(name.data ? name.data : "", name.data ? name.len : 0), j(payload.data ? payload.data : "", payload.data ? payload.len : 0);
    std::string to, mod, row, v;
    if (n == "racemenu.ready") {
        g_heard = GetTickCount64();
        if (json_field(j, "to", to)) {
            if (to != MOD || g_ready) return;   // the answer to somebody else, or to our asking whether it is still there
        }
        g_ready = true;
        g_menu->ready();
        log_line(VISE_LOG_INFO, "immersive ostim: RaceMenu is there");
        return;
    }
    if (n == "mod_wheel.guest_focus") {
        json_field(j, "id", row); json_field(j, "open", v);
        std::string tab, page; json_field(j, "tab", tab); json_field(j, "page", page);
        g_hud.focus(v == "true", std::atoi(tab.c_str()), std::atoi(page.c_str()));
        return;
    }
    if (n == "mod_wheel.guest_pick") { if (json_field(j, "id", row)) g_hud.pick(row); return; }
    if (!json_field(j, "mod", mod) || mod != MOD) {
        if (n == "racemenu.opened" && g_open_at && GetTickCount64() - g_open_at < 5000)
            log_line(VISE_LOG_WARN, "immersive ostim: this RaceMenu opens no menus for others, 0.22.0 or newer is needed");
        return;
    }
    if (n == "racemenu.opened") { g_open_at = 0; g_menu->opened(); log_line(VISE_LOG_INFO, "immersive ostim: menu opened"); }
    else if (n == "racemenu.closed") { g_menu->closed(); log_line(VISE_LOG_INFO, "immersive ostim: menu closed"); }
    else if (n == "racemenu.changed" && json_field(j, "row", row) && json_field(j, "value", v)) {
        std::string how; json_field(j, "how", how);
        g_menu->changed(row, std::atof(v.c_str()), how);
    } else if (n == "racemenu.pressed" && json_field(j, "row", row)) {
        std::string t; json_field(j, "text", t);
        g_menu->pressed(row, t);
    }
}

static void VISE_CALL on_tick(void*, double) {
    if (!g_menu) return;
    const ULONGLONG now = GetTickCount64();
    look_for_ostim(now);
    if (now - g_asked >= (g_ready ? 10000u : 2000u)) {  // is RaceMenu there, is it still there
        g_asked = now;
        emit({"racemenu.hello", "{\"from\":\"" MOD "\"}"});
    }
    if (g_ready && now - g_heard > 35000) {
        g_ready = false;
        g_menu->closed();
        if (g_api) g_api->DropHost();
        log_line(VISE_LOG_WARN, "immersive ostim: RaceMenu is gone, OStim has its own menu again");
    }
    if (!g_api || !g_ready) { stop_mode(); return; }
    if (g_open_at && now - g_open_at > 5000) g_open_at = 0;  // RaceMenu didn't open it
    static int was_host = -1;
    const int host = (g_menu->up() ? OML_HOST_MENU_UP : 0) | (g_mode.on() && !g_no_prompts ? OML_HOST_PROMPTS : 0) | (g_hud.wheel_up() ? OML_HOST_WHEEL : 0);
    if (now - g_beat >= 500 || was_host != host) {
        g_beat = now; was_host = host;
        g_api->SetHost(host);
    }
    run_mode(now, g_api->TakeOpenRequest());
    g_menu->tick(now);
    Event e;
    for (int i = 0; i < 12 && g_menu->next(e); ++i) emit(e);
}

extern "C" __declspec(dllexport) vise_status_t VISE_CALL vise_plugin_init(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!host || !info) return VISE_ERR_INVALID_ARG;
    if (host->abi_major != 1 || host->abi_minor < 3) return VISE_ERR_ABI_MISMATCH;
    if (g_host) return VISE_ERR_ALREADY_REGISTERED;
    info->size = sizeof *info; info->abi_major = 1; info->abi_minor = 3;
    info->name = view(MOD); info->version = view(VERSION); info->author = view("M. Roshi");
    g_host = host;
    g_menu = std::make_unique<Menu>();
    g_boxes.link(host, [](const std::string& s) { log_line(VISE_LOG_INFO, ("immersive ostim: " + s).c_str()); });
    static const char* const NAMES[7] = {"racemenu.ready", "racemenu.opened", "racemenu.closed", "racemenu.changed", "racemenu.pressed",
                                         "mod_wheel.guest_focus", "mod_wheel.guest_pick"};
    vise_status_t s = VISE_OK;
    for (int i = 0; i < 7 && s == VISE_OK; ++i) s = host->subscribe_event(host->ctx, view(NAMES[i]), on_event, nullptr, &g_sub[i]);
    if (s == VISE_OK) s = host->register_tick(host->ctx, on_tick, nullptr, &g_tick);
    if (s != VISE_OK) {
        for (auto& h : g_sub) if (vise_handle_valid(h)) host->unsubscribe_event(host->ctx, h);
        g_menu.reset(); g_host = nullptr;
        return s;
    }
    log_line(VISE_LOG_INFO, "immersive ostim " VERSION ": started");
    return VISE_OK;
}
extern "C" __declspec(dllexport) void VISE_CALL vise_plugin_shutdown(const vise_host_api_v1* host) {
    if (!g_host || host != g_host) return;
    g_people = {}; g_boxes.stop(); block_switch(false);
    for (auto& h : g_sub) if (vise_handle_valid(h)) host->unsubscribe_event(host->ctx, h);
    if (vise_handle_valid(g_tick)) host->unregister_tick(host->ctx, g_tick);
    HMODULE m = nullptr;
    if (g_api && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(g_api), &m) && m == g_ostim)
        g_api->DropHost();
    g_api = nullptr; g_menu.reset(); g_host = nullptr;
}
