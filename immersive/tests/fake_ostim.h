// A small OStim behind the link: enough state that every command shows an effect.
#pragma once
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include "../src/ostim_menu_link.h"
namespace fake {
inline OmlState s; inline std::vector<OmlCommand> cmds; inline std::vector<std::string> log; inline int want = OML_OPEN_NONE, host = -1;
inline std::vector<OmlSetting> sets;
inline int open_req() { int w = want; want = OML_OPEN_NONE; return w; }
inline void note(const std::string& t) { log.push_back(t); std::printf("OSTIM %s\n", t.c_str()); }
inline const char* NAMES[] = {
#define X(n) #n,
OML_COMMANDS(X)
#undef X
};
inline void person(int i, const char* n, bool f, bool pl) { OmlActor& a = s.actor[i]; a = {}; std::snprintf(a.name, 64, "%s", n); a.isFemale = f; a.isPlayer = pl; a.voice = -1; a.scale = 1; a.worn = 0x3F3; a.excitement = 30 + 20 * i; a.looks = {1, -1, 1, -1, -1}; }
inline void start(int n, const char* id) {
    s.active = 1; s.actorCount = n; s.speedCount = 4; s.speed = 1; s.rolePerms = 2; std::snprintf(s.sceneId, 160, "%s", id); std::snprintf(s.sceneName, 128, "Scene %s", id);
    person(0, "Lucia (F)", true, true); person(1, "Marcus (M)", false, false); person(2, "Dana (F)", true, false);
    s.navCount = 3; for (int i = 0; i < 3; ++i) { std::snprintf(s.nav[i].id, 160, "scene_%d", 10 + i); std::snprintf(s.nav[i].label, 96, i ? "Go to %d" : "Go back", 10 + i); }
}
inline int32_t command(const OmlCommand* c) {
    cmds.push_back(*c); char b[400];
    std::snprintf(b, sizeof b, "%s int=%d sub=%d val=%d val2=%d bool=%d f=%.3f str=%s", NAMES[c->type], c->intArg, c->subArg, c->intValue, c->intValue2, c->boolValue, c->floatArg, c->str); note(b);
    switch (c->type) {
        case OML_START_2P_SCENE: start(2, "scene_1"); break; case OML_START_1P_SOLO: start(1, "scene_0"); break; case OML_START_3P_SCENE: start(3, "scene_2"); break;
        case OML_JUMP_TO_SCENE: case OML_NAVIGATE_SCENE: start(s.active ? s.actorCount : 2, c->str); break;
        case OML_END_SCENE: s.active = 0; s.actorCount = 0; s.navCount = 0; break;
        case OML_SPEED_DELTA: s.speed += c->intArg; break; case OML_TOGGLE_AUTOMODE: s.autoMode ^= 1; break;
        case OML_ALIGN_ADJUST: { OmlActor& a = s.actor[c->intArg]; if (c->subArg == 0) a.x += c->floatArg; if (c->subArg == 4) a.scale += c->floatArg; if (c->subArg == 5) a.bend += (int)c->floatArg; break; }
        case OML_TOGGLE_CLOTH_SLOT: s.actor[c->intArg].worn ^= 1u << c->intValue; s.actor[c->intArg].stripped ^= 1u << c->intValue; break;
        case OML_LIGHT_SET_AUTO: if (c->subArg == 0) s.light = (s.light + c->intArg) % 3; if (c->subArg == 1) s.lightColour = (s.lightColour + c->intArg) % 5; if (c->subArg == 2) s.lightPower += c->floatArg; break;
        case OML_PHOTO_SET_FACIAL: s.actor[c->intArg].face = (s.actor[c->intArg].face + c->subArg) % 11; break;
        case OML_SET_ACTOR_BODY_MORPH: if (c->subArg >= 0) s.actor[c->intValue].morph[c->subArg] = c->floatArg; break;
    }
    return 1;
}
inline int32_t scene(int32_t i, OmlScene* o) { *o = {}; std::snprintf(o->id, 160, "scene_%d", i); std::snprintf(o->name, 128, "Lying embrace, slow kiss %d - by the window", i); std::snprintf(o->pack, 64, i % 3 ? "OARE" : "OStim"); o->people = 1 + i % 3; o->kinds = 1u << (1 + i % 6); o->stage = i % 4; return i >= 0 && i < 1100; }
inline const char* pick(const char* const* l, int n, int i) { return i < 0 || i >= n ? "" : l[i]; }
#define P(...) [](int32_t i) -> const char* { static const char* const l[] = {__VA_ARGS__}; return pick(l, sizeof l / sizeof *l, i); }
inline const OmlApi* api() {
    s.size = sizeof s; s.ready = 1; s.scenes = 1100; std::strcpy(s.partner, "Woman"); s.partnerDist = 4; s.partnersNear = 1; s.speedCount = 1; s.seqPlaying = -1; s.seqPace = 1; s.seqCount = 2;
    s.spotCount = 2; for (int i = 0; i < 2; ++i) { s.spot[i].index = i + 1; s.spot[i].dist = 2 + i; std::strcpy(s.spot[i].label, i ? "Sofa" : "Bed"); }
    s.savedCount = 2; std::strcpy(s.saved[0].name, "Mandy \"M\""); s.saved[0].a = 1; std::strcpy(s.saved[1].name, "Bo\\b"); s.castCount = 1; std::strcpy(s.cast[0].name, "Both"); s.cast[0].a = 2;
    s.looksCount = 2; std::strcpy(s.looks[0].name, "Default"); s.looks[0].a = 1; std::strcpy(s.looks[1].name, "Mine"); s.clothesCount = 1; std::strcpy(s.clothes[0].name, "Everything"); s.clothes[0].a = 1;
    s.defaultFemale = {1, -1, 1, -1, 2}; s.defaultMale = {0, -1, 1, -1, 0}; s.light = 1; s.lightPower = 1.35f; s.lightRange = 4.5f; s.lightRim = .75f; s.dofDist = 1.6f; s.dofStrength = .65f;
    for (auto& l : s.lamp) l = {0, 0, 1.6f, 5};
    for (int t = 0; t < 8; ++t) for (int i = 0; i < 14; ++i) { OmlSetting o{}; o.id = t * 1000 + i; o.tab = t; o.kind = t == 7 ? OML_LIST : i % 3; std::snprintf(o.name, 128, "Setting %d of tab %d", i, t); o.max = 2; o.step = .1f; o.value = 1; o.base = 1; std::strcpy(o.unit, o.kind == 1 ? "x" : ""); if (o.kind == 2) std::strcpy(o.options, "Off\nSome\nAll"); sets.push_back(o); }
    static OmlApi a{};
    a.size = sizeof a; a.version = 1; a.SetHost = [](int32_t u) { if (host != u) { host = u; std::printf("OSTIM host menu %d\n", u); } }; a.DropHost = [] { host = -1; }; a.TakeOpenRequest = open_req;
    a.GetState = [](OmlState* o) -> int32_t { if (o->size != sizeof s) return 0; *o = s; return 1; }; a.Command = command;
    a.SetCamera = [](int32_t c) { note("camera " + std::to_string(c)); s.camera = c; };
    a.SetLooks = [](int32_t w, int32_t k, int32_t v) -> int32_t { note("looks " + std::to_string(w) + " " + std::to_string(k) + " " + std::to_string(v)); return 1; };
    a.SaveLooks = [](int32_t w, int32_t p) -> int32_t { note("save looks " + std::to_string(w) + " " + std::to_string(p)); return 1; };
    a.SceneCount = [] { return 1100; }; a.GetScene = scene;
    a.GetSequence = [](int32_t i, OmlSequence* o) -> int32_t { *o = {}; std::snprintf(o->name, 96, "Evening %d", i); o->people = 2; o->steps = 3; o->playable = 3; o->seconds = 95; o->editable = i; return i < 2; };
    a.GetStep = [](int32_t, int32_t i, OmlStep* o) -> int32_t { *o = {}; std::snprintf(o->scene, 128, "Step scene %d", i); o->seconds = 30; return i < 3; };
    a.SettingCount = [] { return (int32_t)sets.size(); }; a.GetSetting = [](int32_t i, OmlSetting* o) -> int32_t { *o = sets[i]; return 1; };
    a.SetSetting = [](int32_t id, float v) -> int32_t { char b[60]; std::snprintf(b, 60, "setting %d = %.3f", id, v); note(b); for (auto& x : sets) if (x.id == id) x.value = v; return 1; };
    a.ResetSettings = [](int32_t k) -> int32_t { note("reset settings " + std::to_string(k)); return 1; };
    a.TabName = P("General", "Undressing", "Orgasm", "Auto mode", "Audio and faces", "Camera", "Gamepad", "Keys");
    a.CategoryName = P("All", "Sex", "Oral", "Furniture", "Solo", "Foreplay", "Idle"); a.SlotName = P("Headgear", "Jacket", "Gloves", "Belt", "Top", "Trousers", "Shoes", "Socks", "Bra", "Panties");
    a.AreaName = [](int32_t i, int32_t* z) -> const char* { static const char* const l[] = {"Face", "Hair", "Neck"}; static const int zz[] = {0, 9, 6}; if (i > 2) return ""; *z = zz[i]; return l[i]; };
    a.MorphName = [](int32_t i, int32_t* c, const char** h) -> const char* { static char b[30]; if (i > 36) return ""; *c = i; *h = i < 7 ? "Basic" : "More"; std::snprintf(b, 30, "Shape %d", i); return b; };
    a.LooksName = [](int32_t, int32_t, int32_t, int32_t i) -> const char* { static const char* const l[] = {"Automatic", "One", "Two", "Three"}; return pick(l, 4, i); };
    a.FaceName = P("Auto", "Neutral", "Pleasure", "Intense", "Climax", "Ahegao", "Afterglow", "Kiss", "Open mouth", "Shy", "Smile"); a.LightName = P("Off", "Auto", "Always on"); a.LightColour = P("Neutral", "Warm", "Neon", "Moon", "Candle");
    a.TranslateNav = [](const char* x) { return x; };
    return &a;
}
}
