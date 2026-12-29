// SPDX-License-Identifier: GPL-3.0-only
#include "hud.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static std::string caps(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32; return s; }
static std::string short_id(const char* id) {  // a scene's id can be longer than an entry's may be
    uint64_t h = 1469598103934665603ull;
    for (; *id; ++id) h = (h ^ static_cast<unsigned char>(*id)) * 1099511628211ull;
    char b[24];
    std::snprintf(b, sizeof b, "n%016llx", static_cast<unsigned long long>(h));
    return b;
}

static const char* const CLOTH[] = {"cloth0", "cloth1", "cloth2", "cloth3", "cloth4", "cloth5", "cloth6", "cloth7", "cloth8", "cloth9"};
static_assert(sizeof CLOTH / sizeof *CLOTH == OML_SLOTS);

void Hud::cmd(int type, int intArg, int intValue, const char* str) {
    OmlCommand c{};
    c.type = type; c.intArg = intArg; c.intValue = intValue;
    std::snprintf(c.str, sizeof c.str, "%s", str);
    api_->Command(&c);
    seen_ = 0;  // look again at once
}

void Hud::look() {
    s_->size = sizeof *s_;
    if (!api_->GetState(s_.get())) std::memset(static_cast<void*>(s_.get()), 0, sizeof *s_);
    const OmlState& s = *s_;
    tabs_.clear();
    if (!s.ready) return;
    if (!s.active) {
        Tab t{"START", {}};
        if (s.partner[0]) t.tiles.push_back({"s2", std::string("With ") + s.partner, "START", "w_two"});
        if (s.partnersNear >= 2) t.tiles.push_back({"s3", "With the two nearest", "START", "w_three"});
        t.tiles.push_back({"s1", "Alone", "START", "w_one"});
        for (int i = 0; i < s.castCount; ++i) t.tiles.push_back({"k" + std::to_string(i), s.cast[i].name, "SAVED CAST", "w_two"});
        tabs_.push_back(std::move(t));
        return;
    }
    Tab next{"NEXT", {}};
    for (int i = 0; i < std::min<int>(s.navCount, 48); ++i) next.tiles.push_back({short_id(s.nav[i].id), s.nav[i].label, "NEXT", sign_of(s.nav[i].label)});
    if (!next.tiles.empty()) tabs_.push_back(std::move(next));
    for (int i = 0; i < s.actorCount; ++i) {
        const int w = i == 0 ? s.person : i <= s.person ? i - 1 : i;  // who was chosen with D-pad right comes first
        const OmlActor& a = s.actor[w];
        const std::string who = caps(a.name), p = std::to_string(w) + ".";
        Tab t{"CLOTHES", {}};
        for (int i = 0; i < OML_SLOTS; ++i) {
            const bool worn = a.worn & (1u << i);
            if (worn || (a.stripped & (1u << i))) t.tiles.push_back({"c" + p + std::to_string(i), api_->SlotName(i), who + (worn ? " - TAKE OFF" : " - PUT ON"), CLOTH[i]});
        }
        for (int i = 0; i < std::min<int>(s.clothesCount, 12); ++i) t.tiles.push_back({"p" + p + std::to_string(i), s.clothes[i].name, who, "w_clothes"});
        t.tiles.push_back({"u", s.undressed ? "Dress everyone" : "Undress everyone", "EVERYONE", "w_clothes"});
        tabs_.push_back(std::move(t));
    }
}

void Hud::pick(const std::string& id) {
    if (!api_ || id.empty()) return;
    look();  // the list may be older than the scene
    for (const Tab& t : tabs_) for (const Tile& k : t.tiles) {
        if (k.id != id) continue;
        const int a = std::atoi(id.c_str() + 1);
        const size_t dot = id.find('.');
        const int b = dot == std::string::npos ? 0 : std::atoi(id.c_str() + dot + 1);
        switch (id[0]) {
            case 's': cmd(a == 1 ? OML_START_1P_SOLO : a == 2 ? OML_START_2P_SCENE : OML_START_3P_SCENE); break;
            case 'k': cmd(OML_START_CAST_PRESET, 0, a); break;
            case 'c': cmd(OML_TOGGLE_CLOTH_SLOT, a, b); break;
            case 'p': cmd(OML_APPLY_UNDRESS_PRESET, a, b); break;
            case 'u': cmd(OML_TOGGLE_UNDRESS); break;
            case 'n':
                for (int i = 0; i < s_->navCount; ++i) if (short_id(s_->nav[i].id) == id) { cmd(OML_NAVIGATE_SCENE, 0, 0, s_->nav[i].id); break; }
                break;
        }
        return;
    }
}

const char* sign_of(const std::string& label) {
    std::string w = " ";
    for (char ch : label) {
        if (ch >= 'A' && ch <= 'Z') ch += 32;
        w += (ch >= 'a' && ch <= 'z') || (ch & 0x80) ? ch : ' ';
    }
    w += ' ';
    static const struct { const char* sign; const char* words[8]; } SIGNS[] = {  // the first that fits
        {"w_back", {"return ", "go back "}},
        {"w_list", {"access ", "shortcut", "open anim"}},
        {"w_clothes", {"undress", "strip ", "dress ", "clothes "}},
        {"w_turn", {"turn ", "turns ", "rotate "}},
        {"w_swap", {"swap", "switch", "change places "}},
        {"w_kiss", {"kiss", "lips "}},
        {"w_hug", {"hug ", "hugs ", "embrace", "cuddle", "snuggle", "wrap "}},
        {"w_kneel", {"kneel", "knees ", "all fours "}},
        {"w_lie", {"lie ", "lies ", "lay ", "lying "}},
        {"w_sit", {"sit ", "sits ", "sitting ", "mount ", "straddle", "ride ", "lap ", "cowgirl "}},
        {"w_stand", {"stand", "get up ", "idle "}},
        {"w_lean", {"lean", "bend "}},
        {"w_hand", {"hand", "touch", "finger", "rub ", "stroke", "stroking ", "grab ", "caress"}},
    };
    for (const auto& s : SIGNS) for (const char* word : s.words) if (word && w.find(std::string(" ") + word) != std::string::npos) return s.sign;
    return "w_heart";
}

// The pictures are loaded as soon as OStim mode is on, so that they are there before the wheel is.
uint64_t Hud::sign(const std::string& name) {
    Picture& p = signs_[name];
    if (p.done || !ui_ || !ui_->picture_load || loads_ >= 3) return p.key;  // three at a time
    ++loads_;
    const vise_status_t s = ui_->picture_load(ui_->ctx, ("immersive_ostim/" + name + ".png").c_str(), ("immersive_ostim_" + name).c_str(), &p.key);
    if (s == VISE_ERR_UNAVAILABLE) { p.key = 0; return 0; }  // not now: again in a moment
    p.done = true;
    if (s != VISE_OK) { p.key = 0; if (log_) log_("wheel picture " + name + " not loaded, status " + std::to_string(static_cast<int>(s))); }
    return p.key;
}

std::string Hud::bars() const {
    std::string b = "[";
    for (int i = 0; s_->active && !s_->frozen && i < s_->actorCount; ++i) {
        const OmlActor& a = s_->actor[i];
        char v[48];
        std::snprintf(v, sizeof v, ",\"v\":%d,\"f\":%d,\"c\":%d}", static_cast<int>(std::lround(std::clamp(a.excitement, 0.0f, 100.0f) * 2)), a.isFemale != 0, a.climaxing != 0);
        b += std::string(i ? "," : "") + "{\"n\":" + json_text(a.name) + v;
    }
    return b + "]";
}

std::string Hud::wheel() {
    std::string w = "{\"tabs\":[";
    size_t shown = 0;
    loads_ = 0;
    for (size_t t = 0; t < tabs_.size(); ++t) {
        std::string one = (t ? ",{\"name\":" : "{\"name\":") + json_text(tabs_[t].name) + ",\"items\":[";
        for (size_t i = 0; i < tabs_[t].tiles.size(); ++i) {
            const Tile& k = tabs_[t].tiles[i];
            uint64_t key = sign(k.sign);
            if (!key) key = sign("w_heart");
            char icon[24];
            std::snprintf(icon, sizeof icon, "0x%llx", static_cast<unsigned long long>(key));
            one += std::string(i ? "," : "") + "{\"id\":" + json_text(k.id) + ",\"label\":" + json_text(k.label) + ",\"mod\":" + json_text(k.under) + ",\"icon\":\"" + icon + "\"}";
        }
        one += "]}";
        if (w.size() + one.size() > 15000) break;  // an event holds 16 KB
        w += one; ++shown;
    }
    return shown ? w + "]}" : "{\"tabs\":[]}";
}

void Hud::tick(uint64_t now, bool mode_on, bool busy, const Send& send, bool walking) {
    if (!api_) return;
    const bool again = !told_ || now - told_ >= 1000;  // the others may have been loaded a moment ago, or we may be gone
    if (again) told_ = now;
    if (!seen_ || now - seen_ >= 100) {
        seen_ = now ? now : 1;
        look();
        const std::string b = "{\"on\":" + std::string(mode_on && !busy ? "true" : "false") + ",\"bars\":" + bars() + "}";
        if (again || b != said_bars_) send({"immersive_ostim.bars", said_bars_ = b});
        const std::string w = mode_on && !busy && !walking ? wheel() : "{\"tabs\":[]}";
        if (w != said_wheel_ || (again && mode_on && !busy && !walking)) send({"mod_wheel.guest", said_wheel_ = w});
    } else if (again) {
        if (!said_bars_.empty()) send({"immersive_ostim.bars", said_bars_});
        if (mode_on && !busy && !walking && !said_wheel_.empty()) send({"mod_wheel.guest", said_wheel_});
    }
    if (!mode_on) open_ = false;
    if (!open_) { lt_ = rt_ = true; if (stick_) { stick_ = false; send({"mod_wheel.stick", "{\"on\":false}"}); } return; }
    OmlPad p{};
    p.size = sizeof p;
    if (!api_->GetPad(&p) || !p.connected) return;
    const bool lt = p.lt > 0.5f, rt = p.rt > 0.5f, stick = std::max(p.lx * p.lx + p.ly * p.ly, p.rx * p.rx + p.ry * p.ry) > 0.25f;
    if ((lt && !lt_) || (rt && !rt_)) send({"mod_wheel.guest_turn", rt && !rt_ ? "{\"d\":1}" : "{\"d\":-1}"});
    lt_ = lt; rt_ = rt;
    if (stick != stick_) { stick_ = stick; send({"mod_wheel.stick", stick ? "{\"on\":true}" : "{\"on\":false}"}); }
}

void Hud::stop(const Send& send) {
    open_ = false;
    if (said_bars_.empty()) return;
    said_bars_.clear(); said_wheel_.clear();
    send({"immersive_ostim.bars", "{\"on\":false,\"bars\":[]}"});
    send({"mod_wheel.guest", "{\"tabs\":[]}"});
}
