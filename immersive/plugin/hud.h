// The bars at the top left (drawn by the script immersive_ostim.luau), and what the game's own wheel shows in OStim mode
// (mods-tab.asi puts it there: events mod_wheel.guest, guest_turn, guest_focus, guest_pick).
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <vector>
#include "menu.h"
#include "vise/game_ui.hpp"

class Hud {
public:
    using Send = std::function<void(const Event&)>;
    void link(const OmlApi* api) { api_ = api; }
    void pictures(const vise_gameui_api_v1* ui) { ui_ = ui; }
    void log(std::function<void(const std::string&)> f) { log_ = std::move(f); }
    bool wheel_up() const { return open_; }
    void focus(bool open, int tab, int page) { open_ = open; tab_ = tab; page_ = page; seen_ = 0; }
    void pick(const std::string& id);
    // busy: the menu or the game's camera list has the screen
    void tick(uint64_t now, bool mode_on, bool busy, const Send& send, bool walking = false);
    void stop(const Send& send);

private:
    struct Tile { std::string id, label, under; const char* sign = "w_heart"; };
    struct Tab { std::string name; std::vector<Tile> tiles; };
    const OmlApi* api_ = nullptr;
    const vise_gameui_api_v1* ui_ = nullptr;
    std::unique_ptr<OmlState> s_ = std::make_unique<OmlState>();
    std::vector<Tab> tabs_;
    bool open_ = false, stick_ = false, lt_ = false, rt_ = false;
    int tab_ = 0, page_ = 0;
    uint64_t seen_ = 0, told_ = 0;
    std::string said_bars_, said_wheel_;
    struct Picture { uint64_t key = 0; bool done = false; };
    std::map<std::string, Picture> signs_;
    int loads_ = 0;
    std::function<void(const std::string&)> log_;

    void cmd(int type, int intArg = 0, int intValue = 0, const char* str = "");
    void look();
    std::string bars() const;
    std::string wheel();
    uint64_t sign(const std::string& name);
};

// The sign for a choice of NEXT, from its words
const char* sign_of(const std::string& label);
