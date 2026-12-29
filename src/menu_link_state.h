// src/menu_link_state.h - whether another plugin is the menu now (sdk/ostim_menu_link.h). Lock-free.
#pragma once
#include <atomic>
#include <mutex>
#include <windows.h>
#include "../sdk/ostim_menu_link.h"

namespace ostim::menu_link {
inline std::atomic<ULONGLONG> g_beat{0};     // when the host last called, 0 = no host
inline std::atomic<bool>      g_menuUp{false};
inline std::atomic<int>       g_openRequest{OML_OPEN_NONE};
inline std::atomic<bool>      g_langRefresh{false};
inline std::atomic<bool>      g_prompts{false};    // the host's button prompts are on
inline std::atomic<bool>      g_wheel{false};      // the game's wheel is open for the host: OStim leaves the pad alone
inline std::atomic<int>       g_person{0};         // see person_cam.h and tickPerson: who the camera and the choices are about
inline std::atomic<int>       g_personWanted{-1};
inline std::atomic<int>       g_hints{0};          // OML_HINT_*

inline std::atomic<int>       g_look{0};           // OML_LOOK_*
inline std::atomic<int>       g_goThere{-1};       // asked for: 0 walk, 1 hand in hand

inline bool hosted() {
    const ULONGLONG b = g_beat.load(std::memory_order_relaxed);
    const ULONGLONG n = GetTickCount64();
    return b != 0 && (n < b || n - b < 5000ULL);  // long enough for a hitch, short enough to get the old menu back
}
inline bool prompts() { return g_prompts.load(std::memory_order_relaxed) && hosted(); }
inline bool wheel() { return g_wheel.load(std::memory_order_relaxed) && hosted(); }

inline std::mutex g_padMtx;
inline OmlPad     g_pad{};

inline bool menuUp() { return g_menuUp.load(std::memory_order_relaxed) && hosted(); }
}  // namespace ostim::menu_link
