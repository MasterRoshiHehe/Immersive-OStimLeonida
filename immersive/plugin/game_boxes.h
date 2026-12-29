// The game's own two picture boxes at the lower right (Jason and Lucia), with the pictures and the light we want.
// What is written are plain values of the game's own HUD data; everything is put back afterwards.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include "vise.h"

class GameBoxes {
public:
    struct Picture { uint64_t dictionary = 0; uint32_t texture = 0; };
    void link(const vise_host_api_v1* host, std::function<void(const std::string&)> log) { host_ = host; log_ = std::move(log); }
    bool show(const Picture& left, const Picture& right, int lit);  // every tick while open; false: not possible
    void hide(uint64_t now);        // the boxes go, their old contents come back when they are out of sight
    void tick(uint64_t now) { if (back_at_ && now >= back_at_) put_back(); }
    void stop() { if (shown_) hide(0); if (kept_) put_back(); }
    bool shown() const { return shown_; }

    // The fields as they lie in memory, from the 8 byte header on
    enum : uint32_t {
        BOXES = 0x00, RELATION = 0x04, R_MISSIONS = 0x0C, R_TEMPER = 0x10, R_LIT = 0x14, R_STATE = 0x18, R_COOLDOWN = 0x38,
        R_DICT = 0x40, R_TEXTURE = 0x48, L_MISSIONS = 0x4C, L_TEMPER = 0x50, L_LIT = 0x54, L_STATE = 0x58, L_COOLDOWN = 0x78,
        L_DICT = 0x80, L_TEXTURE = 0x88, VISIBLE = 0x8C, SIZE = 0x90
    };

private:
    const vise_host_api_v1* host_ = nullptr;
    std::function<void(const std::string&)> log_;
    uint64_t base_ = 0, size_ = 0, back_at_ = 0;
    int slot_ = -1;
    bool looked_ = false, usable_ = false, shown_ = false, kept_ = false;
    uint8_t old_[SIZE] = {}, ours_[SIZE] = {};
    std::string said_;

    bool ready();
    void say(const char* why);
    uint64_t find();                                   // under the lock; the fields, 0: not there
    bool with_fields(const std::function<bool(uint64_t)>& f);
    void write(uint64_t fields, uint32_t at, const void* v, uint32_t n);
    void put_back();
};
