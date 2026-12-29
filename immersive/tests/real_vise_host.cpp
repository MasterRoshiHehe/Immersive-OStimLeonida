// Runs a folder of scripts in VISE's own Luau plugin (libvise-luau.so, built from VISE's source), one tick and
// one HUD picture per frame. Natives are recorded, not run. Usage: host <libvise-luau.so> <folder> [nohud]
#include <vise/offline_core.hpp>
#include <vise/offline_plugin.hpp>
#include <vise/native_registry.hpp>
#include <vise.hpp>
#include <vise/game_ui.hpp>
#include <vise_luau.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <thread>

using vise::offline::Core;
static unsigned errors, draws, calls;
static int phone_out, taps, backs; // the phone: a tap on our app, then two presses of Back put it away
static std::map<std::string, unsigned> texts, natives;
static void write_log(void*, vise_log_level_t level, vise_str_view_t m) noexcept
{
    const auto t = vise::view(m);
    if (level == VISE_LOG_ERROR) ++errors;
    std::printf("%s%.*s\n", level == VISE_LOG_ERROR ? "[ERROR] " : "", int(t.size()), t.data());
}
struct Native { const char* name; int ret; uint64_t value; };
static vise_status_t on_native(void* u, vise::core::NativeCallContext& c) noexcept
{
    auto& n = *static_cast<Native*>(u);
    ++calls;
    std::string key = n.name;
    if (std::strstr(n.name, "SET_CONTROL_VALUE") && phone_out && ++backs == 2) phone_out = 0, std::puts("phone: away");
    // The flags that matter are part of the key.
    if (std::strstr(n.name, "FREEZE") || std::strstr(n.name, "RENDER_SCRIPT") || std::strstr(n.name, "0xE517"))
        key += c.arg_u64(std::strstr(n.name, "FREEZE") ? c.arg_count - 1 : 0) & 1 ? " on" : " off";
    if (std::strstr(n.name, "SET_CAM_COORD") || std::strstr(n.name, "SET_CAM_ROT"))
        key += c.arg_u64(c.arg_count - 1) & 1 ? " FORCED" : " not forced";
    if (natives[key]++ == 0 || std::strstr(key.c_str(), "FREEZE") || std::strstr(key.c_str(), "RENDER_SCRIPT"))
        std::printf("native %s\n", key.c_str());
    for (int i = 0; i < n.ret; ++i) c.set_return_u64(i ? 1 : n.value, i);
    return VISE_OK;
}
int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    static Native list[] = {
        {"PLAYER::PLAYER_PED_ID", 2, 77}, {"ENTITY::IS_ENTITY_DEAD", 1, 0}, {"PED::IS_PED_IN_ANY_VEHICLE", 1, 0},
        {"PAD::DISABLE_CONTROL_ACTION", 0, 0}, {"ENTITY::FREEZE_ENTITY_POSITION", 0, 0}, {"ENTITY::GET_ENTITY_HEADING", 1, 0},
        {"CAMERA::IS_SCREEN_FADED_OUT", 1, 0}, {"CAMERA::CREATE_CAMERA_WITH_PARAMS", 1, 9}, {"CAMERA::SET_CAM_ACTIVE", 0, 0},
        {"CAMERA::DESTROY_CAM", 0, 0}, {"CAMERA::RENDER_SCRIPT_CAMS", 0, 0}, {"CAMERA::SET_CAM_COORD", 0, 0},
        {"CAMERA::SET_CAM_ROT", 0, 0}, {"CAMERA::SET_CAM_FOV", 0, 0}, {"PAD::SET_CONTROL_VALUE_NEXT_FRAME", 1, 1}, {"0xE51744387071BD00", 0, 0}, {"0xF206D80B2D261FB3", 0, 0},
        {"PLAYER::_GET_PLAYER_CHARACTER_HASH", 1, 0xD058819F},
        {"MISC::_REQUEST_OUTFIT_COLLECTION", 1, 41},
        {"MISC::_RELEASE_OUTFIT_COLLECTION", 0, 0},
        {"MISC::_COPY_PED_OUTFIT_TO_COLLECTION", 1, 1},
        {"MISC::_COPY_OUTFIT_COLLECTION_TO_PERSCHAR_OUTFIT", 1, 1},
        {"PERSCHAR::_SET_SAVED_PERSCHAR_OUTFIT_SOURCE", 0, 0},
        {"PERSCHAR::_SET_SAVED_PERSCHAR_OUTFIT_TYPE", 0, 0},
        {"PERSCHAR::_SET_ACTIVE_PERSCHAR_OUTFIT_HASH", 0, 0},
        {"PERSCHAR::_GET_ACTIVE_PERSCHAR_OUTFIT_HASH", 1, 0x880274E1},
        {"PERSCHAR::_GET_HANDLE_OF_PERSCHAR_OUTFIT", 1, 40},
        {"PERSCHAR::_SET_HANDLE_OF_PERSCHAR_OUTFIT", 1, 1},
        {"INTERIOR::GET_INTERIOR_FROM_ENTITY", 1, 5},
        {"INTERIOR::IS_VALID_INTERIOR", 1, 1},
    };
    const uint64_t hash[] = {0x6471F11FF69D8A77ULL, 0x18AFB44582A4E077ULL, 0xE2DA35F466854298ULL, 0xF863094301664992ULL, 0x294E68AB82610485ULL, 0x91D0AAF83DCF226AULL, 0x20D007B80AB8D37FULL, 0xD81D29F467466460ULL, 0x9EC7FF3778D6A435ULL, 0x2802AEBAB1981F49ULL, 0x1B6BD1B0CCD7EE98ULL, 0x611B6219061182BEULL, 0xF52878E69C20597EULL, 0x77262BD6D89991A6ULL, 0x045C4FA1175DA798ULL, 0xE51744387071BD00ULL, 0xF206D80B2D261FB3ULL,
        0x6BB683FC651CCE47ULL, 0xF3C87E2F9F2FF6B1ULL, 0x8D7FC24751107432ULL, 0xB50C7619AE6B8700ULL, 0xFE3B247C095DE5E5ULL, 0x5DEA1F1A979DE4FBULL, 0xF33E27C8D1F03DC0ULL, 0xD6F4C201E1AFE58EULL, 0x191BF9A5317725A0ULL, 0x0E21C2761D0FB0EBULL, 0xBCDD1890C94DD6E5ULL, 0xA89B909E4BE89767ULL, 0xA6086093FE83E4CEULL};
    vise::core::NativeRegistry reg;
    for (size_t i = 0; i < std::size(list); ++i)
        if (reg.register_native(hash[i], on_native, &list[i], list[i].name) != VISE_OK) return std::puts("register"), 2;

    OfflineModule module{argv[1]};
    Core core(write_log, nullptr, true);
    core.set_native_registry(&reg);
    Core::Plugin plugin{core};
    auto watch = module.symbol<vise_luau_watch_directory_fn>("vise_luau_watch_directory");
    auto set_ui = module.symbol<vise_luau_set_ui_bridge_fn>("vise_luau_set_ui_bridge");
    auto draw = module.symbol<vise_luau_dispatch_ui_fn>("vise_luau_dispatch_ui");
    if (!watch || !set_ui || !draw) return std::puts("exports"), 2;
    if (plugin.start(module.symbol<vise_plugin_entry_fn>("vise_plugin_init"),
                     module.symbol<vise_plugin_shutdown_fn>("vise_plugin_shutdown")) != VISE_OK) return std::puts("start"), 2;
    vise_luau_ui_bridge_v1 ui{};
    ui.size = sizeof ui;
    ui.draw_rect = [](void*, float, float, float, float, float, float, float, float, float) noexcept { ++draws; };
    ui.draw_line = [](void*, float, float, float, float, float, float, float, float, float) noexcept { ++draws; };
    ui.draw_image = [](void*, const char*, float, float, float, float, float, float, float, float) noexcept { ++draws; return 1; };
    ui.get_viewport_size = [](void*, float* w, float* h) noexcept { *w = 2560; *h = 1440; };
    ui.push_clip_rect = [](void*, float, float, float, float) noexcept {};
    ui.pop_clip_rect = [](void*) noexcept {};
    ui.draw_rect_outline = [](void*, float, float, float, float, float, float, float, float, float, float) noexcept { ++draws; };
    ui.draw_rect_gradient = [](void*, float, float, float, float, float, float, float, float, float, float, float, float, int32_t) noexcept { ++draws; };
    ui.draw_text_px = [](void*, float, float, const char* s, float, int32_t, float, float, float, float, int32_t) noexcept { ++draws; ++texts[s]; };
    ui.measure_text_px = [](void*, const char* s, float px, int32_t, float* w, float* h) noexcept { *w = float(std::strlen(s)) * px * 0.42f; *h = px; };
    if (set_ui(&ui) != VISE_OK) return std::puts("ui bridge"), 2;
    vise_gameui_api_v1 gui{};
    gui.size = sizeof gui;
    gui.version = VISE_GAMEUI_API_VERSION;
    gui.available = 1;
    gui.ctx = &gui;
    gui.picture_load = [](void*, const char* path, const char* name, uint64_t* key) noexcept -> vise_status_t { std::printf("phone: picture %s as %s\n", path, name); *key = 0x99; return VISE_OK; };
    gui.picture_release = [](void*, uint64_t) noexcept -> vise_status_t { return VISE_OK; };
    gui.phone_app_add = [](void*, const char*, const char* label, uint64_t icon, uint32_t* id) noexcept -> vise_status_t {
        std::printf("phone: app %s, icon %llx\n", label, (unsigned long long)icon); *id = 0x4C415001; if (!std::getenv("NOPHONE")) phone_out = taps = 1; return VISE_OK; };
    gui.phone_app_remove = [](void*, uint32_t) noexcept -> vise_status_t { std::puts("phone: app removed"); return VISE_OK; };
    gui.phone_app_poll = [](void*, uint32_t id, uint32_t* opened) noexcept -> vise_status_t { *opened = taps ? id : 0; taps = 0; return VISE_OK; };
    gui.phone_is_open = [](void*, int32_t* out) noexcept -> vise_status_t { *out = phone_out; return VISE_OK; };
    auto set_gui = module.symbol<vise_luau_set_gameui_bridge_fn>("vise_luau_set_gameui_bridge");
    if (!set_gui || set_gui(&gui) != VISE_OK) return std::puts("game ui bridge"), 2;
    const std::string dir = argv[2];
    if (watch(vise::view(dir)) != VISE_OK) return std::puts("watch"), 2;
    const bool hud = argc < 4;
    OfflineModule mine{std::getenv("MINE")};
    Core::Plugin second{core};
    if (second.start(mine.symbol<vise_plugin_entry_fn>("vise_plugin_init"), mine.symbol<vise_plugin_shutdown_fn>("vise_plugin_shutdown")) != VISE_OK) return std::puts("start mine"), 2;
    auto want = mine.symbol<void (*)(int)>("test_want");
    auto banner = mine.symbol<void (*)()>("test_banner");
    for (int f = 0; f < 1300; ++f) {
        if (f == 300) want(0);
        if (f == 900) banner();
        core.dispatch(1.0 / 30);
        if (hud) draw(0);
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
    std::printf("SUMMARY errors=%u draws=%u different texts=%zu native calls=%u\n", errors, draws, texts.size(), calls);
    for (auto& [k, n] : natives) std::printf("  %6u %s\n", n, k.c_str());
    if (std::getenv("TEXTS")) for (auto& [k, n] : texts) std::printf("  text %s\n", k.c_str());
    second.stop(); plugin.stop();
}
