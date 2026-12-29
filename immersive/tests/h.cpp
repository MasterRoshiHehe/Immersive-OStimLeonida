// The real patched OStimGTA.asi and the real immersive_ostim.asi together, under Wine: fake ViceHook, fake VISE host, fake RaceMenu.
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <deque>
#include <map>
#include <vector>
#include <algorithm>
#include "vise.h"
#include "ostim_menu_link.h"
#include "vise/game_ui.hpp"
struct P { std::string t; uint32_t a; bool hit; }; static std::map<uint32_t, P> pr; static uint32_t next_id = 100; static int ui_dead, car, b_down;
static vise_status_t VISE_CALL p_show(void*, const char* t, uint32_t a, uint32_t* id) { if (ui_dead) return VISE_ERR_UNAVAILABLE; *id = ++next_id; pr[*id] = {t, a, false}; return VISE_OK; }
static vise_status_t VISE_CALL p_shown(void*, uint32_t id, int32_t* o) { *o = pr.count(id); return VISE_OK; }
static vise_status_t VISE_CALL p_hit(void*, uint32_t id, int32_t* o) { *o = 0; auto i = pr.find(id); if (i == pr.end()) return VISE_ERR_NOT_FOUND; *o = i->second.hit; i->second.hit = false; return VISE_OK; }
static vise_status_t VISE_CALL p_hide(void*, uint32_t id) { return pr.erase(id) ? VISE_OK : VISE_ERR_NOT_FOUND; }
extern "C" __declspec(dllexport) int VISE_CALL vise_core_get_gameui_api(void* o, uint32_t n) { vise_gameui_api_v1 a{}; a.size = sizeof a; a.available = 1; a.prompt_show_for = p_show; a.prompt_shown = p_shown; a.prompt_pressed = p_hit; a.prompt_hide = p_hide; memcpy(o, &a, n < sizeof a ? n : sizeof a); return 1; }
static vise_status_t VISE_CALL nat(void*, uint64_t h, vise_native_ctx_v1* c) { c->returns[0] = h == 0x6A8DA5B50C5DE432ull ? b_down && c->args[1] == 0x3B24C470u : h == 0x6471F11FF69D8A77ull ? 7 : (car && c->args[0] == 7); c->return_count = 1; return VISE_OK; }
static std::string shown() { std::string s; for (auto& p : pr) s += p.second.t + ";"; return s; }
static void hit(const char* t) { for (auto& p : pr) if (p.second.t == t) p.second.hit = true; }
static int ok, bad;
#define CHECK(c, ...) do { if (c) { ok++; printf("ok   "); } else { bad++; printf("FAIL "); } printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
struct Ev { std::string n, j; };
static std::deque<Ev> q; static std::map<std::string, vise_event_fn> subs; static vise_tick_fn tick; static bool plugin_on = true, answer = true;
static std::map<std::string, int> seen; static std::vector<Ev> got; static size_t biggest;
static std::string S(vise_str_view_t v) { return {v.data, v.len}; }
static void VISE_CALL log_(void*, vise_log_level_t, vise_str_view_t m) { printf("VISE %s\n", S(m).c_str()); }
static vise_status_t VISE_CALL rt(void*, vise_tick_fn f, void*, vise_handle_t* h) { tick = f; *h = {1, 1}; return VISE_OK; }
static vise_status_t VISE_CALL un(void*, vise_handle_t) { return VISE_OK; }
static vise_status_t VISE_CALL sub(void*, vise_str_view_t n, vise_event_fn f, void*, vise_handle_t* h) { subs[S(n)] = f; *h = {(uint32_t)subs.size() + 1, 1}; return VISE_OK; }
static vise_status_t VISE_CALL em(void*, vise_str_view_t n, vise_str_view_t j, uint32_t) { q.push_back({S(n), S(j)}); return VISE_OK; }
static void to(const char* n, const std::string& j) { subs[n](nullptr, {n, std::strlen(n)}, {j.data(), j.size()}); }
static void (*vh_frame)(); static void (*vh_key)(DWORD, int); static int (*vh_stat)(int);
static void frames(int n) {
    while (n--) {
        vh_frame();
        if (plugin_on && tick) tick(nullptr, 0.016);
        while (!q.empty()) {
            Ev e = q.front(); q.pop_front(); seen[e.n]++; got.push_back(e); biggest = std::max(biggest, e.j.size());
            if (e.n == "racemenu.hello" && answer) to("racemenu.ready", "{\"to\":\"immersive_ostim\"}");
        }
        Sleep(16);
    }
}
static void tap(DWORD k) { vh_key(k, 1); frames(3); vh_key(k, 0); frames(6); }
static bool has(const char* n, const char* part) { for (auto& e : got) if (e.n == n && e.j.find(part) != std::string::npos) return true; return false; }
static OmlState st;
int main() {
    LoadLibraryA("vise_core.dll"); HMODULE vh = LoadLibraryA("ViceHook.dll");
    vh_frame = (void (*)())GetProcAddress(vh, "vh_frame"); vh_key = (void (*)(DWORD, int))GetProcAddress(vh, "vh_key"); vh_stat = (int (*)(int))GetProcAddress(vh, "vh_stat");
    HMODULE os = LoadLibraryA("mods\\OStimGTA.asi"); CHECK(os, "the patched OStimGTA.asi loads (%lu)", GetLastError()); if (!os) return 1;
    auto get = (OmlGetFn)(void*)GetProcAddress(os, OML_EXPORT); CHECK(get, "it has the menu link");
    CHECK(GetProcAddress(os, "OStimGTA_GetExternalApi"), "it still has OStim's own external API");
    const OmlApi* a = get(1); CHECK(a && a->size == sizeof(OmlApi), "same table size in both compilers (%u, %u)", a ? a->size : 0, (unsigned)sizeof(OmlApi)); CHECK(!get(2), "another version is refused");
    frames(60); CHECK(!vh_stat(3), "OStim's script is running");
    st.size = sizeof st; CHECK(a->GetState(&st), "state filled: ready=%d scenes=%d", st.ready, st.scenes);
    CHECK(a->SceneCount() > 500, "%d scenes", a->SceneCount()); static OmlScene sc; a->GetScene(5, &sc); printf("     scene 5: %s | %s | %s\n", sc.id, sc.name, sc.pack);
    CHECK(a->SettingCount() > 100, "%d settings", a->SettingCount());
    // As before, without our plugin
    vh_stat(0); frames(10); int idle = vh_stat(0); tap(VK_OEM_1); vh_stat(0); frames(10); CHECK(vh_stat(0) <= idle + 20, "the old key does nothing"); tap(VK_MULTIPLY); vh_stat(0); frames(10); int d = vh_stat(0);
    CHECK(d > idle + 100, "without a host the key opens OStim's own window (%d drawings, %d before)", d, idle);
    tap(VK_MULTIPLY); vh_stat(0); frames(10); d = vh_stat(0); CHECK(d <= idle + 20, "and shuts it (%d)", d);
    // With our plugin
    HMODULE lm = LoadLibraryA("immersive_ostim.asi"); CHECK(lm, "immersive_ostim.asi loads"); if (!lm) return 1;
    static vise_host_api_v1 H{}; H.size = sizeof H; H.abi_major = 1; H.abi_minor = 11; H.log = log_; H.register_tick = rt; H.unregister_tick = un; H.subscribe_event = sub; H.unsubscribe_event = un; H.emit_event = em; H.invoke_native = nat;
    vise_plugin_info_v1 info{}; auto init = (vise_status_t (*)(const vise_host_api_v1*, vise_plugin_info_v1*))(void*)GetProcAddress(lm, "vise_plugin_init");
    CHECK(init(&H, &info) == VISE_OK, "the plugin starts"); frames(200);
    for (auto& s : seen) printf("     %s x%d\n", s.first.c_str(), s.second);
    CHECK(biggest < 16384, "largest event %u bytes", (unsigned)biggest);
    got.clear(); vh_stat(0); tap(VK_MULTIPLY); frames(5); d = vh_stat(0);
    CHECK(!has("racemenu.open", "immersive_ostim") && shown() == "OStim menu;Hold: Leave OStim;", "the key starts OStim mode: prompts, no menu (%s)", shown().c_str());
    b_down = 1; frames(10); CHECK(!pr.empty(), "a short press does not leave"); frames(50); CHECK(pr.empty(), "holding it leaves"); b_down = 0; frames(3); tap(VK_MULTIPLY); CHECK(pr.size() == 2, "on again"); tap(VK_MULTIPLY); CHECK(pr.empty(), "the key ends it too");
    tap(VK_MULTIPLY); pr.clear(); frames(80); CHECK(pr.size() == 2, "prompts the game dropped come back"); car = 1; frames(40); CHECK(pr.empty(), "getting in a car ends it"); car = 0;
    tap(VK_MULTIPLY); hit("OStim menu"); frames(3);
    CHECK(has("racemenu.open", "immersive_ostim"), "the prompt asks RaceMenu to open our menu"); CHECK(pr.empty(), "and the prompts go away"); CHECK(d == 0, "OStim draws nothing of its own (%d)", d);
    to("racemenu.opened", "{\"mod\":\"immersive_ostim\",\"page\":\"scene\"}"); frames(30);
    // every setting there and back through the plugin's own rows is in the unit test; here through the real table
    static OmlSetting x, y; int n = a->SettingCount(), same = 0, tried = 0;
    for (int i = 0; i < n; ++i) {
        a->GetSetting(i, &x); if (x.kind == OML_LIST && !std::strchr(x.options, '\n')) continue; float v = x.kind == OML_SWITCH ? !x.value : x.value > x.min ? x.min : x.max;
        a->SetSetting(x.id, v); frames(5); a->GetSetting(i, &y); tried++;
        if (y.value > v - 0.011f && y.value < v + 0.011f) same++; else printf("     %s: asked %g, is %g (%g..%g)\n", x.name, v, y.value, x.min, x.max);
        a->SetSetting(x.id, x.value); frames(2);
    }
    CHECK(same == tried, "%d of %d settings take a new value", same, tried);
    auto by = [&](const char* nm) { for (int i = 0; i < n; ++i) { a->GetSetting(i, &x); if (!std::strcmp(x.name, nm)) return true; } return false; };
    auto ini = [](const char* k) { char b[64]; for (const char* sec : {"Gameplay", "Gamepad", "Compatibility"}) { GetPrivateProfileStringA(sec, k, "", b, 64, "Z:\\tmp\\w\\mods\\OStimGTA.ini"); if (*b) return std::string(b); } return std::string("-"); };
    a->ResetSettings(0); frames(20); CHECK(by("Natural pose changes") && x.kind == OML_SWITCH && x.value > 0.5f, "\"Natural pose changes\" is in the menu's settings (tab %d) and on by itself", x.tab); a->SetSetting(x.id, 0.0f); frames(8); by("Natural pose changes"); CHECK(x.value < 0.5f, "it can be switched off"); a->SetSetting(x.id, 1.0f); frames(8); CHECK(by("Natural pose changes") && x.value > 0.5f && ini("enablePlannedMoves").rfind("true", 0) == 0, "and on again, and is kept in the ini");
    for (auto s : {std::pair<const char*, const char*>{"Walk to their places first", "walkToScene"}, {"Trouble ends the scene", "endWhenDisturbed"}}) {
        CHECK(by(s.first) && x.kind == OML_SWITCH && x.value > 0.5f, "\"%s\" is in the menu's settings and on by itself", s.first); a->SetSetting(x.id, 0.0f); frames(8); by(s.first); CHECK(x.value < 0.5f && ini(s.second).rfind("false", 0) == 0, "it can be switched off"); a->SetSetting(x.id, 1.0f); frames(8); CHECK(by(s.first) && x.value > 0.5f && ini(s.second).rfind("true", 0) == 0, "and on again, and is kept in the ini");
    }
    CHECK(by("Test: upper body only, alone") && x.kind == OML_SWITCH && x.value < 0.5f, "\"Test: upper body only, alone\" is in the menu's settings (tab %d) and off by itself", x.tab); a->SetSetting(x.id, 1.0f); frames(8); by("Test: upper body only, alone"); CHECK(x.value > 0.5f && ini("upperBodyOnly").rfind("true", 0) == 0, "it can be switched on, and is kept in the ini"); a->SetSetting(x.id, 0.0f); frames(8);
    printf("     after reset: chord %s, physics %s, hair %s\n", ini("gamepadMenuChord").c_str(), ini("enableBodyPhysics").c_str(), ini("hairClothFix").c_str());
    CHECK(ini("gamepadMenuChord").rfind("LB+BACK", 0) == 0 && ini("enableBodyPhysics").rfind("false", 0) == 0 && ini("hairClothFix").rfind("0", 0) == 0, "the three settings of this setup survive changes and a reset");
    to("racemenu.closed", "{\"mod\":\"immersive_ostim\"}"); frames(30); CHECK(pr.size() == 2, "after the menu the prompts are back"); got.clear(); hit("OStim menu"); frames(3); CHECK(has("racemenu.open", "immersive_ostim"), "it opens a second time");
    to("racemenu.opened", "{\"mod\":\"immersive_ostim\"}"); frames(5);
    a->SetPerson(3); frames(5); a->GetState(&st); CHECK(st.person == 0 && !(a->Hints() & OML_HINT_PEOPLE) && !vh_stat(3), "a person chosen without a scene: nothing");
    OmlCommand c{}; c.type = OML_START_2P_SCENE; a->Command(&c); frames(30); a->GetState(&st); CHECK(!st.active, "nobody near: no scene starts, nothing breaks"); CHECK(!vh_stat(3), "script still running");
    to("racemenu.closed", "{\"mod\":\"immersive_ostim\"}"); frames(5);
    frames(30); tap(VK_MULTIPLY); CHECK(pr.empty(), "mode off"); ui_dead = 1; got.clear(); tap(VK_MULTIPLY); frames(230); CHECK(has("racemenu.open", "immersive_ostim"), "no prompts to be had: the menu opens by itself");
    { OmlPad p{}; p.size = sizeof p; CHECK(a->GetPad(&p) && p.ticks > 100 && !p.held, "the pad can be read (%u times, connected %d)", p.ticks, p.connected); p.size = 4; CHECK(!a->GetPad(&p), "another size is refused"); }
    CHECK(a->Look() == 0, "L2 not held: nothing is looked at"); a->GoThere(1); frames(10); CHECK(a->Look() == 0 && !vh_stat(3), "asked to go with nothing looked at: nothing happens, script still running");
    CHECK(has("immersive_ostim.bars", "\"bars\":[]"), "the bars' script is told: no scene, no bars"); frames(20); for (auto& e : got) if (e.n == "mod_wheel.guest") printf("     guest %.90s\n", e.j.c_str()); CHECK(!has("mod_wheel.guest", "START") && has("mod_wheel.guest", "{\"tabs\":[]}"), "OStim not ready (no game here): the wheel is not taken");
    to("racemenu.closed", "{\"mod\":\"immersive_ostim\"}"); plugin_on = false; frames(360); vh_stat(0); tap(VK_MULTIPLY); vh_stat(0); frames(10); d = vh_stat(0); CHECK(d > idle + 100, "our plugin gone: OStim's own window is back (%d)", d);
    printf("%d ok, %d failed\n", ok, bad); fflush(stdout); TerminateProcess(GetCurrentProcess(), bad != 0);
}
