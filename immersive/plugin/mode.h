// OStim mode: chosen in the wheel, it only puts button prompts at the lower right; one of them opens the menu.
// Knows neither Windows nor VISE.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include "ostim_menu_link.h"

class Mode {
public:
    enum { MENU, LEAVE, DIRECTOR, GO, GO_HANDS, PROMPTS };
    struct In {
        uint64_t now = 0;
        int  want = OML_OPEN_NONE;          // what OStim's key, pad buttons or the wheel asked for
        int  hints = 0;                     // OML_HINT_*
        int  look = 0;                      // OML_LOOK_*
        bool menu_up = false;
        bool hit[PROMPTS] = {};             // pressed since the last tick
        bool leave_held = false;            // Circle / B (or its key) is down
        bool no_prompts = false;            // the game's prompts can't be used: the menu opens at once, as before
    };
    struct Out {
        bool show[PROMPTS] = {};
        bool director_on = false;           // what its label says
        int  open = OML_OPEN_NONE;
        bool end_scene = false;
        bool go = false, hands = false;     // to what L2 looks at
        bool set_camera = false; int camera = OML_CAM_GAME;
    };
    bool on() const { return on_; }
    void drop() { on_ = false; }

    Out tick(const In& in) {
        Out o;
        const bool scene = in.hints & OML_HINT_SCENE, list = in.hints & OML_HINT_CAMERA_LIST;
        o.director_on = in.hints & OML_HINT_DIRECTOR;
        const bool held = in.look & OML_LOOK_HELD, walking = in.look & OML_LOOK_WALKING, pair = in.look & OML_LOOK_PAIR;
        const int  kind = in.look & 0xFF;
        if (!scene || (leaving_ && in.now - leaving_ > 5000)) leaving_ = 0;
        if (scene && !leaving_) on_ = true;
        if (in.menu_up) up_at_ = in.now;
        const bool busy = in.menu_up || in.now - up_at_ < 300;  // what closed the menu is not for the prompts
        // Leaving is a hold, and one that began here: not the press that closed the menu
        if (!in.leave_held) { armed_ = !busy; since_ = 0; }
        else if (busy || list || !on_) { armed_ = false; since_ = 0; }
        else if (armed_ && !since_) since_ = in.now;
        const bool leave = since_ && in.now - since_ >= HOLD_MS;
        if (in.want == OML_OPEN_MAIN && !scene && !in.no_prompts) {
            if (!in.menu_up) on_ = !on_;
        } else if (in.want != OML_OPEN_NONE) {
            o.open = in.want;
        } else if (held && !walking && !busy && !list && on_) {  // the same buttons do something else while L2 is held
            if (kind && (in.hit[GO] || in.hit[GO_HANDS]) && in.now - went_at_ > 500) {  // one press can be heard twice
                o.go = true; o.hands = pair && !in.hit[GO]; went_at_ = in.now;
            }
        } else if (in.hit[MENU] && !busy && !list && on_ && !walking) {
            o.open = OML_OPEN_MAIN;
        } else if (leave) {
            on_ = armed_ = false; since_ = 0;
            if (scene) { o.end_scene = true; leaving_ = in.now ? in.now : 1; }
        } else if (in.hit[DIRECTOR] && list && scene) {
            o.set_camera = true;
            o.camera = o.director_on ? OML_CAM_GAME : OML_CAM_DIRECTOR;
        }
        if (o.open != OML_OPEN_NONE) { on_ = true; return o; }
        if (busy || in.no_prompts) return o;
        o.show[MENU]     = on_ && !list && !held && !walking;
        o.show[GO]       = on_ && !list && held && kind && !walking;
        o.show[GO_HANDS] = o.show[GO] && pair;
        o.show[LEAVE]    = on_ && !list;
        o.show[DIRECTOR] = scene && list;
        return o;
    }

private:
    static constexpr uint64_t HOLD_MS = 600;
    bool on_ = false, armed_ = false;
    uint64_t up_at_ = 0, since_ = 0, leaving_ = 0, went_at_ = 0;
};
