// D-pad right in a scene: whose camera and choices it is about. The rules only; game_boxes.h shows them.
// Knows neither Windows nor VISE.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>

class People {
public:
    enum { LEFT = 0, RIGHT = 1 };
    struct In {
        bool held = false;      // D-pad right (or its key), long enough to be meant
        bool next = false;      // R1 went down
        bool cancel = false;    // the menu, the wheel, a walk; or the scene is over
        int  count = 0, player = 0, now = 0;  // people in the scene, the player's place, whose it is
        int  side = RIGHT;      // the player's own box: Lucia's is the right one, Jason's the left
    };
    struct Out {
        bool open = false;
        int  who[2] = {-1, -1};
        int  lit = RIGHT;
        int  take = -1;         // let go: it is this one now
    };
    bool open() const { return open_; }

    Out tick(const In& in) {
        Out o;
        if (!in.held) armed_ = true;
        if (in.cancel || in.count < 2) { open_ = false; armed_ = armed_ && !in.held; return o; }
        if (!open_) {
            if (!in.held || !armed_) return o;
            open_ = true;
            count_ = in.count;
            at_ = in.now >= 0 && in.now < count_ ? in.now : 0;
            lit_ = at_ == in.player ? in.side : !in.side;
        } else if (in.count != count_) {  // somebody came or went
            open_ = armed_ = false;
            return o;
        }
        if (!in.held) { open_ = false; o.take = at_; return o; }
        if (in.next) { at_ = (at_ + 1) % count_; lit_ = !lit_; }
        o.open = true; o.lit = lit_;
        o.who[lit_] = at_;
        o.who[!lit_] = (at_ + 1) % count_;  // who R1 goes to
        return o;
    }

private:
    bool open_ = false, armed_ = true;
    int  count_ = 0, at_ = 0, lit_ = RIGHT;
};
