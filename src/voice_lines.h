// src/voice_lines.h - has the game say its own recorded lines in a scene (list and rules: voice_book.h).
// The words, the lip movement and the subtitle are the game's; nothing of them is in this mod.
// Included by OStimGTA.cpp after its globals.
#pragma once
#include "voice_book.h"
#include <fstream>

namespace voice_lines {

using namespace voice_book;

constexpr uint64_t kPlayingContext = 0x56C92433B5671DD7ull;  // AUDIO::_GET_PLAYING_SPEECH_CONTEXT
constexpr uint32_t kLucia = 0xD058819Fu, kJason = 0x072B3FF4u;  // the game's names for its characters
constexpr uint32_t kForce          = 0xF85DD899u;            // the game's own "say it anyway" parameters

// 1.0.2.1; every start is compared before any of them is called.
struct Fn { uint32_t rva; uint8_t first[8]; };
constexpr Fn kInit    {0x007D1E30u, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0xC5, 0xF8}};
constexpr Fn kParams  {0x02A9E610u, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x85, 0xD2}};
constexpr Fn kSubmit  {0x01799750u, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xD6}};
constexpr Fn kStrFree {0x003C9020u, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x0F}};
constexpr Fn kHas     {0x025AC930u, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x78, 0x48, 0x8D}};
constexpr uint32_t kFree = 0x04D9C130u;  // a bare jump, nothing to compare

inline bool startsWith(const Fn& f) {
    uint8_t b[8]{};
    return hooks::guardedPeek(skel::g_base + f.rva, b, sizeof(b)) && std::memcmp(b, f.first, sizeof(b)) == 0;
}
__declspec(noinline) inline bool usable() {
    static int ok = -1;
    if (ok < 0 && skel::isReady() && skel::g_base) {
        ok = startsWith(kInit) && startsWith(kParams) && startsWith(kSubmit) && startsWith(kStrFree) && startsWith(kHas);
        if (!ok) logf("Voice lines: this game version is a different one, off");
    }
    return ok == 1;
}

template <class T> inline T at(uint32_t rva) { return reinterpret_cast<T>(skel::g_base + rva); }

alignas(16) inline uint8_t g_req[0x1E0];

// 1 = handed to the game, 0 = her voice has no such take, -1 = a fault.
__declspec(noinline) inline int submit(uintptr_t cped, uint32_t voice, uint32_t context, uint32_t take) {
    __try {
        if (!at<uint8_t(__fastcall*)(uint32_t, uint32_t, uint32_t)>(kHas.rva)(voice, context, take)) return 0;
        std::memset(g_req, 0, sizeof(g_req));
        at<void(__fastcall*)(void*)>(kInit.rva)(g_req);
        at<void(__fastcall*)(void*, uint32_t)>(kParams.rva)(g_req, kForce);
        *reinterpret_cast<uint32_t*>(g_req + 0x118) = voice;    // asked for by name: the player has no voice set
        *reinterpret_cast<uint32_t*>(g_req + 0x130) = context;
        *reinterpret_cast<uint32_t*>(g_req + 0x154) = take;
        at<uint64_t(__fastcall*)(uintptr_t, void*)>(kSubmit.rva)(cped, g_req);
        at<void(__fastcall*)(void*)>(kStrFree.rva)(g_req + 0x120);
        const uint64_t list = *reinterpret_cast<uint64_t*>(g_req + 0xD8);
        if (*reinterpret_cast<uint16_t*>(g_req + 0xE2) && list > 0x10000ull) at<void(__fastcall*)(uint64_t)>(kFree)(list);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

struct Person { Timing timing; };
inline Book        g_book;
inline Person      g_people[face_driver::kMaxActors];
inline uint32_t    g_rnd = 0;
inline std::string g_path;
inline FILETIME    g_stamp{};
inline ULONGLONG   g_looked = 0, g_began = 0;
inline bool        g_broken = false, g_wasActive = false;

// The line being said. Only one at a time.
struct Talk {
    int who = -1, voice = -1, line = -1;
    Ped ped{};
    ULONGLONG asked = 0, heard = 0;
    float guessMs = 0.0f;
};
inline Talk g_talk;

inline uint32_t rnd() {
    if (!g_rnd) g_rnd = static_cast<uint32_t>(GetTickCount64()) | 1u;
    g_rnd ^= g_rnd << 13; g_rnd ^= g_rnd >> 17; g_rnd ^= g_rnd << 5;
    return g_rnd;
}

inline bool talking(int who) { return who >= 0 && g_talk.who == who; }

// Who is who, looked up twice a second.
struct Who { int voice = -1; bool jason = false; Ped ped{}; };
inline Who       g_who[face_driver::kMaxActors];
inline ULONGLONG g_whoAt = 0;

__declspec(noinline) inline void look(ULONGLONG nowMs) {
    if (g_looked && nowMs - g_looked < 2000ULL) return;
    g_looked = nowMs;
    if (g_path.empty()) {
        const size_t s = g_cfg.iniPath.find_last_of("\\/");
        g_path = (s == std::string::npos ? std::string() : g_cfg.iniPath.substr(0, s + 1)) + "OStimGTA.voices.txt";
    }
    WIN32_FILE_ATTRIBUTE_DATA d{};
    if (!GetFileAttributesExA(g_path.c_str(), GetFileExInfoStandard, &d)) {
        static bool said = false;
        if (!said) { said = true; logf("Voice lines: no OStimGTA.voices.txt, off"); }
        return;
    }
    if (CompareFileTime(&d.ftLastWriteTime, &g_stamp) == 0 || g_talk.who >= 0) return;
    std::ifstream f(g_path);
    if (!f) return;
    g_stamp = d.ftLastWriteTime;
    g_book = parse(f);
    size_t n = 0;
    for (const Voice& v : g_book.voices) n += v.lines.size();
    for (Who& w : g_who) w = Who{};  // the voices may stand in another order now
    g_whoAt = 0;
    logf("Voice lines: %d lines, %d voices", static_cast<int>(n), static_cast<int>(g_book.voices.size()));
    for (size_t i = 0; i < g_book.problems.size() && i < 10; ++i) logf("Voice lines: %s", g_book.problems[i].c_str());
}

__declspec(noinline) inline uint32_t playing(Ped p) {
    return nativeExists(kPlayingContext) ? vh::invoke<uint32_t>(kPlayingContext, p) : 0u;
}

__declspec(noinline) inline bool isPerson(Ped ped, uint32_t person) {
    const uint64_t model = nat::getEntityModel(ped);
    if (model == vicepeds::kLuciaModelKey) return person == kLucia;
    if (model == vicepeds::kJasonModelKey) return person == kJason;
    if (ped == nat::playerPedId()) {  // the player in another body is still the player
        constexpr uint64_t kIndex = 0x26A8372BB81C7A4Full, kWho = 0x6BB683FC651CCE47ull;
        return nativeExists(kIndex) && nativeExists(kWho) && vh::invoke<uint32_t>(kWho, vh::invoke<uint64_t>(kIndex)) == person;
    }
    constexpr uint64_t kFind = 0xCFF4391AEED220A9ull, kPed = 0x9351E011CE38F58Eull;  // _QUERY_PERSCHAR_INDEX_FROM_HASH, _GET_PERSCHAR_PED_INDEX
    if (!nativeExists(kFind) || !nativeExists(kPed)) return false;
    const Entity h = vh::invoke<Entity>(kFind, person);
    return h.valid() && vh::invoke<Entity>(kPed, h) == ped;
}

__declspec(noinline) inline void finish(bool ok, ULONGLONG nowMs) {
    Line& l = g_book.voices[static_cast<size_t>(g_talk.voice)].lines[static_cast<size_t>(g_talk.line)];
    const auto lips = face_driver::endSpeech(g_talk.who);
    if (ok) logf("Voice line: \"%s\" said, began after %d ms, took %d ms, mouth from the game in %u of %u frames", l.text.c_str(),
                 static_cast<int>(g_talk.heard - g_talk.asked), static_cast<int>(nowMs - g_talk.heard), lips.game, lips.all);
    else { ++l.failed; logf("Voice line: \"%s\" did not start", l.text.c_str()); }
    g_people[g_talk.who].timing.ended(g_book, 0.001f * static_cast<float>(nowMs - g_began), rnd());
    g_talk = Talk{};
}

__declspec(noinline) inline void begin(int who, int voice, int line, Ped ped, ULONGLONG nowMs, Moment m) {
    Voice& v = g_book.voices[static_cast<size_t>(voice)];
    Line& l = v.lines[static_cast<size_t>(line)];
    ++l.said;
    const uintptr_t cped = skel::resolvePed(ped);
    const int r = cped ? submit(cped, v.voice, l.context, static_cast<uint32_t>(l.take)) : 0;
    logf("Voice line (%s): \"%s\" %08X:%d %s", kMoments[m], l.text.c_str(), l.context, l.take,
         r > 0 ? "asked" : r == 0 ? "is not in this voice" : "FAULT, voice lines off");
    if (r < 0) { g_broken = true; return; }
    if (r == 0) { l.failed = 2; return; }
    g_talk = Talk{who, voice, line, ped, nowMs, 0, 0.0f};
}

// Once per script tick.
__declspec(noinline) inline void tick(ULONGLONG nowMs) {
    const bool active = g_cfg.voiceLines && !g_broken && g_thread.isActive() && usable();
    if (!active) {
        if (g_talk.who >= 0) { face_driver::endSpeech(g_talk.who); g_talk = Talk{}; }
        g_wasActive = false;
        return;
    }
    look(nowMs);
    if (!g_wasActive) {
        g_wasActive = true;
        g_began = nowMs;
        for (Person& p : g_people) p.timing.reset();
    }
    const auto& actors = g_thread.actors();
    const int n = std::min(static_cast<int>(actors.size()), face_driver::kMaxActors);
    const float sec = 0.001f * static_cast<float>(nowMs - g_began);

    if (g_talk.who >= 0) {
        if (g_talk.who >= n || !(actors[static_cast<size_t>(g_talk.who)].ped == g_talk.ped)) { face_driver::endSpeech(g_talk.who); g_talk = Talk{}; return; }
        const Line& l = g_book.voices[static_cast<size_t>(g_talk.voice)].lines[static_cast<size_t>(g_talk.line)];
        const bool on = playing(g_talk.ped) != 0;
        if (!g_talk.heard) {
            if (on) {
                g_talk.heard = nowMs;
                const Mouth m = guessMouth(l.text);
                g_talk.guessMs = 20.0f * static_cast<float>(m.amp.size());
                face_driver::beginSpeech(g_talk.who, static_cast<uint8_t>(l.face));
                face_driver::onVocalAudioStart(g_talk.who, face_driver::VocalKind::Moan, m.amp.data(), m.round.data(), 1,
                                               static_cast<uint32_t>(m.amp.size()), 20.0f, false, 255);
            } else if (nowMs - g_talk.asked > 2500ULL) finish(false, nowMs);
        } else if (!on || nowMs - g_talk.heard > 12000ULL) finish(true, nowMs);
        return;
    }
    if (g_thread.isPaused()) return;

    bool stale = nowMs - g_whoAt > 500ULL;
    for (int i = 0; i < n; ++i) stale = stale || !(g_who[i].ped == actors[static_cast<size_t>(i)].ped);
    if (stale) {
        g_whoAt = nowMs;
        for (int i = 0; i < n; ++i) {
            const Ped ped = actors[static_cast<size_t>(i)].ped;
            Who w;
            w.ped = ped;
            for (size_t k = 0; k < g_book.voices.size() && w.voice < 0; ++k) if (isPerson(ped, g_book.voices[k].person)) w.voice = static_cast<int>(k);
            w.jason = isPerson(ped, kJason);
            g_who[i] = w;
        }
    }

    for (int i = 0; i < n; ++i) {
        const auto& a = actors[static_cast<size_t>(i)];
        const int voice = g_who[i].voice;
        if (voice < 0) continue;
        Company c;
        for (int k = 0; k < n; ++k) {
            if (k == i) continue;
            const auto& o = actors[static_cast<size_t>(k)];
            ++c.others;
            (o.isFemale ? c.woman : c.man) = true;
            if (g_who[k].jason) c.jason = true;
        }
        Now now;
        now.sec = sec;
        now.scene = g_thread.currentNode();
        now.speed = g_thread.speedIndex();
        now.speeds = g_thread.speedCount();
        now.excitement = a.excitement;
        now.climaxing = a.isClimaxing;
        now.mouthBusy = a.isKissing || a.isGivingOral || a.roleMuffled;
        const uint32_t r1 = rnd(), r2 = rnd();
        const int m = g_people[i].timing.tick(g_book, now, r1, r2);
        if (m < 0 || playing(a.ped)) continue;
        const int line = pick(g_book.voices[static_cast<size_t>(voice)], static_cast<Moment>(m), c, rnd());
        if (line < 0) continue;
        begin(i, voice, line, a.ped, nowMs, static_cast<Moment>(m));
        return;
    }
}

}  // namespace voice_lines
