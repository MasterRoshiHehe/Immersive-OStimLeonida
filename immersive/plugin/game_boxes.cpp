// SPDX-License-Identifier: GPL-3.0-only
#include "game_boxes.h"
#include <windows.h>
#include <cstring>

// Places in the game's program, build 1.0.2.1. The way to the data is the one VISE itself takes to the phone.
static constexpr uint32_t REGISTRY = 0x9E24948, LOCK_OBJECT = 0xAAD44E0, LOCK = 0x4B40, UNLOCK = 0x4D9DAB0, FROM_HANDLE = 0x1540FD0,
                          NOTIFY = 0x1517F10;
static constexpr uint32_t HUD_DATA = 0xC7258F1E;  // UiHudDataProvider
static constexpr uint32_t SWITCH_DATA = 0x18;     // its _characterSwitchData
static constexpr uint64_t POINTER = 0x00FFFFFFFFFFFFFFull;

static bool copy(uint64_t from, void* to, size_t n) {
    SIZE_T got = 0;
    return from >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(from), to, n, &got) && got == n;
}
template <class T> static bool get(uint64_t from, T& to) { return copy(from, &to, sizeof to); }
template <class T> static T of(const uint8_t* block, uint32_t at) { T v; std::memcpy(&v, block + at, sizeof v); return v; }

void GameBoxes::say(const char* why) {
    if (said_ == why) return;
    said_ = why;
    if (log_) log_(std::string("the game's picture boxes: ") + why);
}

bool GameBoxes::ready() {
    if (looked_) return usable_;
    vise_target_image_info_v1 t{};
    t.size = sizeof t;
    if (!host_ || !host_->target_image || host_->target_image(host_->ctx, &t) != VISE_OK || !t.base_address) return false;
    looked_ = true;
    base_ = t.base_address; size_ = t.image_size;
    // Other mods hook the lock's first bytes, so there it is what comes after them that is looked at.
    static const struct { uint32_t at; uint8_t n, b[8]; } IS[] = {
        {FROM_HANDLE, 8, {0x56, 0x48, 0x83, 0xEC, 0x30, 0x85, 0xC9, 0x0F}},
        {NOTIFY, 8, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48}},
        {LOCK + 0x21, 6, {0x8B, 0xB8, 0x54, 0x14, 0x00, 0x00}},
        {UNLOCK + 14, 4, {0xFF, 0xFF, 0xFF, 0xFF}},
    };
    for (const auto& c : IS) {
        uint8_t b[8];
        if (c.at + 8ull > size_ || !copy(base_ + c.at, b, c.n) || std::memcmp(b, c.b, c.n)) { say("another version of the game, not used"); return false; }
    }
    return usable_ = true;
}

uint64_t GameBoxes::find() {
    // The game keeps its script memory per thread; on a thread without it the handle can't be followed.
    // The place among the thread's own data is the one that knows the lock's owner, who is us now.
    uint64_t tls;
    __asm__("movq %%gs:0x58, %0" : "=r"(tls));
    uint32_t owner = 0;
    if (!get(base_ + LOCK_OBJECT + 4, owner)) return 0;
    const auto good = [&](int i) {
        uint64_t block = 0, heap = 0, context = 0; uint32_t who = 0;
        return get(tls + i * 8ull, block) && get(block + 0x1454, who) && who == owner && get(block + 0x1470, heap) && heap >= 0x10000 &&
               get(block + 0x1478, context) && context >= 0x10000;
    };
    if (slot_ < 0 || !good(slot_)) {
        slot_ = -1;
        for (int i = 0; i < 128 && slot_ < 0; ++i) if (good(i)) slot_ = i;
        if (slot_ < 0) { say("not on the game's thread"); return 0; }
    }
    uint32_t groups = 0; uint64_t storage = 0;
    if (!get(base_ + REGISTRY, groups) || !groups || groups > 4096 || (groups & (groups - 1)) || !get(base_ + REGISTRY + 8, storage)) return 0;
    uint32_t h = HUD_DATA;
    h = (h ^ (h >> 16)) * 0x85EBCA6Bu; h = (h ^ (h >> 13)) * 0xC2B2AE35u; h ^= h >> 16;
    for (uint32_t p = 0; p < groups; ++p) {
        const uint64_t group = storage + (((h >> 7) + p) & (groups - 1)) * 0x190ull;
        uint8_t slot[16]; bool empty = false;
        if (!get(group, slot)) return 0;
        for (uint32_t i = 0; i < 16; ++i) {
            empty = empty || slot[i] == 0x80;
            uint32_t key = 0;
            if (slot[i] != (h & 0x7F) || !get(group + 0x10 + i * 0x18ull, key) || key != HUD_DATA) continue;
            uint64_t binding = 0, type = 0, inner = 0; uint32_t handle = 0, is = 0, want = 0;
            if (!get(group + 0x18 + i * 0x18ull, binding) || !get(binding + 0x4C0, handle) || (handle & 0x8000000Fu) != 0x80000002u ||
                !get(binding + 0x4C8, want)) return 0;
            const uint64_t object = reinterpret_cast<uint64_t (*)(uint32_t)>(base_ + FROM_HANDLE)(handle);
            if (!object || !get(object, type) || !get((type & POINTER) + 0x18, is) || is != want) { say("the HUD's data is of another kind"); return 0; }
            if (!get(object + 8 + SWITCH_DATA, inner) || !(inner &= POINTER) || !get(inner, type) || !(type & POINTER)) { say("the HUD has no such boxes now"); return 0; }
            return inner + 8;
        }
        if (empty) break;
    }
    say("the HUD's data isn't there now");
    return 0;
}

bool GameBoxes::with_fields(const std::function<bool(uint64_t)>& f) {
    if (!ready()) return false;
    void* const lock = reinterpret_cast<void*>(base_ + LOCK_OBJECT);
    reinterpret_cast<void (*)(void*)>(base_ + LOCK)(lock);
    const uint64_t at = find();
    const bool ok = at && f(at);
    reinterpret_cast<void (*)(void*)>(base_ + UNLOCK)(lock);
    return ok;
}

void GameBoxes::write(uint64_t fields, uint32_t at, const void* v, uint32_t n) {
    void* const p = reinterpret_cast<void*>(fields + at);
    if (!std::memcmp(p, v, n)) return;
    std::memcpy(p, v, n);
    reinterpret_cast<void (*)(void*)>(base_ + NOTIFY)(p);
}

static const struct { uint32_t at, n; } FIELDS[] = {
    {GameBoxes::BOXES, 4}, {GameBoxes::RELATION, 4}, {GameBoxes::R_MISSIONS, 4}, {GameBoxes::R_TEMPER, 4}, {GameBoxes::R_LIT, 1},
    {GameBoxes::R_STATE, 4}, {GameBoxes::R_COOLDOWN, 1}, {GameBoxes::R_DICT, 8}, {GameBoxes::R_TEXTURE, 4}, {GameBoxes::L_MISSIONS, 4},
    {GameBoxes::L_TEMPER, 4}, {GameBoxes::L_LIT, 1}, {GameBoxes::L_STATE, 4}, {GameBoxes::L_COOLDOWN, 1}, {GameBoxes::L_DICT, 8},
    {GameBoxes::L_TEXTURE, 4}, {GameBoxes::VISIBLE, 1},  // last: the rest is right when they appear
};

bool GameBoxes::show(const Picture& left, const Picture& right, int lit) {
    const bool ok = with_fields([&](uint64_t at) {
        uint8_t is[SIZE];
        if (!copy(at, is, SIZE)) return false;
        if (of<uint32_t>(is, BOXES) > 2 || is[R_LIT] > 1 || is[L_LIT] > 1 || is[VISIBLE] > 1 || of<uint32_t>(is, R_STATE) > 8 || of<uint32_t>(is, L_STATE) > 8) {
            say("their data looks different, not used");
            usable_ = false;
            return false;
        }
        if (!kept_) { std::memcpy(old_, is, SIZE); old_[VISIBLE] = 0; kept_ = true; }
        std::memcpy(ours_, is, SIZE);
        const auto put = [&](uint32_t where, auto v) { std::memcpy(ours_ + where, &v, sizeof v); };
        for (uint32_t f : {RELATION, R_MISSIONS, R_TEMPER, L_MISSIONS, L_TEMPER}) put(f, uint32_t{0});
        put(BOXES, uint32_t{2}); put(R_STATE, uint32_t{1}); put(L_STATE, uint32_t{1});
        put(R_COOLDOWN, uint8_t{0}); put(L_COOLDOWN, uint8_t{0});
        put(R_LIT, static_cast<uint8_t>(lit == 1)); put(L_LIT, static_cast<uint8_t>(lit == 0));
        if (left.dictionary) { put(L_DICT, left.dictionary); put(L_TEXTURE, left.texture); }
        if (right.dictionary) { put(R_DICT, right.dictionary); put(R_TEXTURE, right.texture); }
        put(VISIBLE, uint8_t{1});
        for (const auto& f : FIELDS) write(at, f.at, ours_ + f.at, f.n);
        return true;
    });
    if (ok) { back_at_ = 0; if (!shown_) say("shown"); said_.clear(); shown_ = true; }
    return ok;
}

void GameBoxes::hide(uint64_t now) {
    if (!shown_) return;
    shown_ = false;
    with_fields([&](uint64_t at) { const uint8_t no = 0; write(at, VISIBLE, &no, 1); return true; });
    back_at_ = now + 400;
}

void GameBoxes::put_back() {
    back_at_ = 0; kept_ = false;
    with_fields([&](uint64_t at) {
        for (const auto& f : FIELDS)  // what the game has changed itself since then stays
            if (f.at != VISIBLE && !std::memcmp(reinterpret_cast<const void*>(at + f.at), ours_ + f.at, f.n)) write(at, f.at, old_ + f.at, f.n);
        return true;
    });
}
