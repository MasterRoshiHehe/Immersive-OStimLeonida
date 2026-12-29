#include "../src/menu.h"
#include "fake_ostim.h"
#include <cmath>
#include <fstream>
static int bad, good;
static void check(bool c, const std::string& w) { std::printf("%s %s\n", c ? "ok  " : "FAIL", w.c_str()); c ? ++good : ++bad; }
static uint64_t now = 1000; static std::vector<Event> ev;
static void run(Menu& m, int ms) { for (int t = 0; t < ms; t += 16) { now += 16; m.tick(now); Event e; for (int i = 0; i < 12 && m.next(e); ++i) ev.push_back(e); } }
static size_t values(const std::string& j) { size_t n = 0; for (size_t i = 0; i < j.size(); ++i) { if (j[i] == '"') { for (++i; j[i] != '"'; ++i) if (j[i] == '\\') ++i; } else if (j[i] == ':') ++n; else if (j[i] == '{' || j[i] == '[') ++n; } return n; }
static bool last(const std::string& w) { return !fake::log.empty() && fake::log.back() == w; }
static int count(const char* n) { int c = 0; for (auto& e : ev) c += e.name == n; return c; }
int main(int argc, char** argv) {
    std::string v;
    check(json_field("{\"a\":{\"mod\":\"x\"},\"mod\":\"le\\\"wd\\u00e6\",\"value\":-1.5e0,\"on\":true}", "mod", v) && v == "le\"wd\xC3\xA6", "json text"); 
    check(json_field("{\"value\":-1.5 }", "value", v) && v == "-1.5", "json number"); check(!json_field("{\"x\":1", "mod", v) && !json_field("", "mod", v) && !json_field("{\"x\":\"", "y", v), "broken json");
    Menu m; m.link(fake::api()); run(m, 500); check(ev.empty(), "nothing before RaceMenu is there");
    m.ready(); run(m, 2000);
    check(count("racemenu.page") >= 18 && count("racemenu.open") == 0, "pages sent: " + std::to_string(count("racemenu.page")));
    size_t most = 0, vals = 0, text = 0; for (auto& e : ev) { most = std::max(most, e.json.size()); vals = std::max(vals, values(e.json)); size_t q = 0, a = 0; for (size_t i = 0; i < e.json.size(); ++i) if (e.json[i] == '"' && (i == 0 || e.json[i-1] != '\\')) { if (q++ % 2) text = std::max(text, i - a); a = i; } }
    check(most < 32000 && vals < 500 && text < 16000, "events within VISE's limits: " + std::to_string(most) + " bytes, " + std::to_string(vals) + " values, " + std::to_string(text) + " text");
    size_t n = ev.size(); run(m, 5000); check(ev.size() == n, "then quiet");
    if (argc > 1) { std::ofstream f(argv[1]); for (auto& e : ev) f << e.name << "\t" << e.json << "\n"; }
    fake::want = OML_OPEN_MAIN; m.open(fake::open_req()); ev.clear(); run(m, 50); check(!ev.empty() && ev.back().name == "racemenu.open" && ev.back().json.find("lewd_mode/scene") != std::string::npos, "opens on Scene"); m.opened();
    m.pressed("start2", ""); check(last("START_2P_SCENE int=0 sub=0 val=0 val2=0 bool=0 f=0.000 str="), "start"); ev.clear(); run(m, 400); check(count("racemenu.page") > 3, "pages change when a scene runs");
    if (argc > 2) { std::ofstream f(argv[2]); for (auto& e : ev) f << e.name << "\t" << e.json << "\n"; }
    ev.clear(); run(m, 3000); check(ev.empty(), "quiet while nothing changes");
    fake::s.actor[0].excitement = 55; run(m, 300); check(ev.size() == 1 && ev[0].json == "{\"mod\":\"lewd_mode\",\"row\":\"bar0\",\"value\":55}", "one row for one change");
    m.pressed("next1", ""); check(last("NAVIGATE_SCENE int=0 sub=0 val=0 val2=0 bool=0 f=0.000 str=scene_11"), "next scene"); run(m, 400);
    m.changed("speed", 4, "change"); run(m, 400); check(fake::s.speed == 3, "pace 4: " + std::to_string(fake::s.speed));
    m.changed("auto", 1, "change"); run(m, 400); check(fake::s.autoMode == 1, "auto on"); m.changed("auto", 1, "redo"); run(m, 400); check(fake::s.autoMode == 1, "auto stays on");
    m.changed("animation", 2, "change"); check(fake::log.back().find("JUMP_TO_SCENE") == 0 && fake::log.back().find("str=scene_4") != std::string::npos, "the second of the scenes for two: " + fake::log.back()); run(m, 400);
    m.changed("animation", 3, "discard"); check(fake::log.back().find("str=scene_4") != std::string::npos, "discard starts no scene");
    m.changed("camera", 5, "change"); check(last("camera 2"), "eyes of the second person"); m.changed("camera", 1, "change"); check(last("camera 0"), "the game's camera"); run(m, 400);
    m.changed("who_pos", 3, "change"); run(m, 400);
    fake::cmds.clear(); for (int i = 1; i <= 60; ++i) { m.changed("px", i * 0.01, "change"); run(m, 16); } run(m, 1500);
    check(std::fabs(fake::s.actor[1].x - 0.6f) < 0.001f, "a dragged slider ends where it was let go: " + std::to_string(fake::s.actor[1].x)); check(fake::cmds.size() < 14, "with few commands: " + std::to_string(fake::cmds.size()));
    ev.clear(); run(m, 1500); check(ev.empty(), "and the row isn't moved back"); 
    m.changed("pb", -4, "change"); run(m, 500); check(fake::s.actor[1].bend == -4, "bend"); m.changed("who_clothes", 1, "change"); run(m, 300); m.changed("cloth4", 0, "change"); run(m, 300); check(!(fake::s.actor[0].worn & 16), "top off"); m.changed("cloth4", 1, "undo"); run(m, 300); check(fake::s.actor[0].worn & 16, "and on again");
    m.changed("light", 1, "change"); run(m, 300); check(fake::s.light == 0, "light off"); m.changed("light_colour", 5, "change"); run(m, 300); check(fake::s.lightColour == 4, "colour"); m.changed("face", 3, "change"); run(m, 300); check(fake::s.actor[0].face == 2, "face"); m.changed("face", 1, "change"); run(m, 300); check(fake::s.actor[0].face == 0, "face back");
    m.changed("s1", 1.5, "change"); m.closed(); check(last("setting 1 = 1.500"), "a slider's last value is kept on closing"); m.changed("s2", 3, "change"); check(last("setting 2 = 2.000"), "a list setting");
    m.opened(); m.changed("who_body", 2, "change"); run(m, 300); m.changed("m5", 0.5, "change"); run(m, 400); check(last("SET_ACTOR_BODY_MORPH int=0 sub=5 val=1 val2=0 bool=0 f=0.500 str="), "shape of the other person: " + fake::log.back());
    m.changed("who_body", 1, "change"); ev.clear(); run(m, 300); bool sl = false; for (auto& e : ev) if (e.json.find("\"page\":\"body\"") != std::string::npos) sl |= e.json.find("\"id\":\"m5\"") != std::string::npos; check(!sl && !ev.empty(), "none for the player");
    m.pressed("rename_saved", "O'Neil \"x\""); check(last("RENAME_SAVED_CHARACTER int=0 sub=0 val=0 val2=0 bool=0 f=0.000 str=O'Neil \"x\""), "rename"); 
    m.pressed("end", ""); run(m, 300); check(!fake::s.active, "end"); m.changed("people", 2, "change"); run(m, 400);
    fake::s.bannerId = 7; std::strcpy(fake::s.banner, "Hello"); ev.clear(); run(m, 300); check(count("racemenu.say") == 1, "messages are said once"); run(m, 600); check(count("racemenu.say") == 1, "only once");
    ev.clear(); m.link(nullptr); run(m, 100); Event e; while (m.next(e)) ev.push_back(e); check(count("racemenu.remove") == 1, "OStim gone: pages away"); m.changed("speed", 1, "change"); m.pressed("end", ""); 
    std::printf("%d ok, %d failed\n", good, bad); return bad;
}
