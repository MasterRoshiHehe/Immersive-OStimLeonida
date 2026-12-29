// SPDX-License-Identifier: GPL-3.0-only
#include "menu.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>

static const char* COLOR = "9E4A66";
static const size_t PART = 12000;  // of one text; RaceMenu takes 16 KB from a plugin

// ---- JSON ----
std::string json_text(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += static_cast<char>(c); }
        else if (c == '\n') o += "\\n";
        else if (c < 32) o += ' ';
        else o += static_cast<char>(c);
    }
    return o + "\"";
}
static std::string number(double v) {
    char b[40];
    if (!std::isfinite(v)) v = 0;
    std::snprintf(b, sizeof b, "%.6g", v);
    return b;
}
static size_t skip_text(const std::string& j, size_t i) {  // i is on the first quote; after the last one
    for (++i; i < j.size() && j[i] != '"'; ++i) if (j[i] == '\\') ++i;
    return i + 1;
}
static std::string plain(const std::string& j, size_t a, size_t b) {
    std::string o;
    for (size_t i = a; i < b && i < j.size(); ++i) {
        if (j[i] != '\\' || i + 1 >= b) { o += j[i]; continue; }
        const char c = j[++i];
        if (c == 'n') o += '\n'; else if (c == 't') o += '\t'; else if (c == 'r') o += '\r';
        else if (c == 'u' && i + 4 < b) {
            const unsigned u = static_cast<unsigned>(std::strtoul(j.substr(i + 1, 4).c_str(), nullptr, 16));
            i += 4;
            if (u < 0x80) o += static_cast<char>(u);
            else if (u < 0x800) { o += static_cast<char>(0xC0 | (u >> 6)); o += static_cast<char>(0x80 | (u & 63)); }
            else { o += static_cast<char>(0xE0 | (u >> 12)); o += static_cast<char>(0x80 | ((u >> 6) & 63)); o += static_cast<char>(0x80 | (u & 63)); }
        } else o += c;
    }
    return o;
}
bool json_field(const std::string& j, const char* key, std::string& out) {
    size_t i = j.find('{');
    if (i == std::string::npos) return false;
    for (++i; i < j.size();) {
        while (i < j.size() && (std::isspace(static_cast<unsigned char>(j[i])) || j[i] == ',')) ++i;
        if (i >= j.size() || j[i] != '"') return false;
        const size_t a = i + 1; i = skip_text(j, i);
        const std::string name = plain(j, a, i - 1);
        while (i < j.size() && (std::isspace(static_cast<unsigned char>(j[i])) || j[i] == ':')) ++i;
        const size_t b = i;
        if (i < j.size() && j[i] == '"') {
            i = skip_text(j, i);
            if (name == key) { out = plain(j, b + 1, i - 1); return true; }
            continue;
        }
        for (int deep = 0; i < j.size(); ++i) {
            if (j[i] == '"') { i = skip_text(j, i) - 1; continue; }
            if (j[i] == '{' || j[i] == '[') ++deep;
            else if ((j[i] == '}' || j[i] == ']') && deep-- == 0) break;
            else if (j[i] == ',' && deep == 0) break;
        }
        if (name == key) {
            out = j.substr(b, i - b);
            while (!out.empty() && std::isspace(static_cast<unsigned char>(out.back()))) out.pop_back();
            if (out == "true") out = "1"; else if (out == "false") out = "0"; else if (out == "null") return false;
            return true;
        }
    }
    return false;
}

// ---- Rows ----
static bool is(const Row& r, const char* kind) { return r.kind == kind; }
static int lines_of(const std::string& s) { return s.empty() ? 0 : 1 + static_cast<int>(std::count(s.begin(), s.end(), '\n')); }

Page& Menu::page(const char* id, const char* title, int order, const char* under) {
    Page p;
    p.id = id; p.title = title; p.order = order;
    if (*under) p.under = std::string(MOD "/") + under; else p.icon = std::string(MOD "/") + id + ".png";
    pages_.push_back(std::move(p));
    return pages_.back();
}
Row& Menu::add(const std::string& id, const char* kind, const std::string& name, const std::string& group, Action act) {
    Row r;
    r.id = id; r.kind = kind; r.name = name; r.group = group;
    if (act) does_[id] = std::move(act);
    pages_.back().rows.push_back(std::move(r));
    return pages_.back().rows.back();
}
double Menu::was(const std::string& id, double state) const {
    const auto h = held_.find(id);
    return h != held_.end() && now_ < h->second.until ? h->second.value : state;
}
Row& Menu::button(const std::string& id, const std::string& name, const std::string& group, Action act) {
    return add(id, "button", name, group, std::move(act));
}
Row& Menu::toggle(const std::string& id, const std::string& name, const std::string& group, bool on, Action act) {
    Row& r = add(id, "switch", name, group, std::move(act));
    r.has_value = true; r.value = was(id, on ? 1 : 0) != 0;
    return r;
}
Row& Menu::slider(const std::string& id, const std::string& name, const std::string& group, double v, double lo, double hi,
                  double step, Action act) {
    Row& r = add(id, "slider", name, group, std::move(act));
    r.has_value = true; r.value = std::clamp(was(id, v), lo, hi); r.min = lo; r.max = hi; r.step = step;
    return r;
}
// `at` is counted from 0, here and for the action.
Row& Menu::list(const std::string& id, const std::string& name, const std::string& group, int at, const std::string& lines, Action act) {
    Row& r = add(id, "list", name, group, std::move(act));
    r.options = lines.empty() ? "None" : lines;
    r.off = lines.empty();
    r.has_value = true; r.value = std::clamp(was(id, at), 0.0, std::max(0.0, lines_of(r.options) - 1.0)) + 1;
    return r;
}
Row& Menu::say(const std::string& id, const std::string& name, const std::string& group, const std::string& text) {
    Row& r = add(id, "text", name, group, nullptr);
    r.text = text;
    return r;
}
Row& Menu::people(const std::string& id, int& who, const std::string& group, const char* first) {
    std::string lines = first ? first : "";
    for (int i = 0; i < s_.actorCount; ++i) { if (!lines.empty()) lines += '\n'; lines += s_.actor[i].name; }
    who = std::clamp(who, 0, std::max(0, lines_of(lines) - 1));
    return list(id, "Person", group, who, lines, [this, &who](double v, const std::string&) { who = static_cast<int>(v); held_.clear(); });
}
bool Menu::cmd(int type, int intArg, int subArg, int intValue, int intValue2, float f, int b, const std::string& str) {
    if (!api_) return false;
    OmlCommand c{};
    c.type = type; c.intArg = intArg; c.subArg = subArg; c.intValue = intValue; c.intValue2 = intValue2; c.floatArg = f; c.boolValue = b;
    std::snprintf(c.str, sizeof c.str, "%s", str.c_str());
    return api_->Command(&c) != 0;
}
static std::string names(const OmlName* n, int count, const char* one = nullptr) {
    std::string o;
    for (int i = 0; i < count; ++i) {
        if (i) o += '\n';
        o += n[i].name;
        if (one) { o += " ("; o += std::to_string(n[i].a); o += one; o += ")"; }
    }
    return o;
}
template <class F> static std::string all_names(F name) {
    std::string o;
    for (int i = 0; i < 100; ++i) {
        const char* n = name(i);
        if (!n || !*n) break;
        if (i) o += '\n';
        o += n;
    }
    return o;
}
static int step_of(int now, double want) { return static_cast<int>(want) - now; }

bool Menu::only_in_scene() {
    if (s_.active) return true;
    say("no_scene_" + pages_.back().id, "Start a scene first", "", " ");
    return false;
}

// ---- Pages ----
void Menu::page_scene() {
    page("scene", "Scene", 1);
    if (!s_.ready) { say("not_ready", "OStim isn't ready yet", "", " "); return; }
    if (!s_.active) {
        const bool near_one = s_.partner[0] != 0;
        char t[96] = "Nobody near";
        if (near_one) std::snprintf(t, sizeof t, "%s, %.0f m", s_.partner, s_.partnerDist);
        Row& two = button("start2", "With the nearest person", "Start", [this](double, const std::string&) { cmd(OML_START_2P_SCENE); });
        two.text = t; two.off = !near_one;
        Row& three = button("start3", "With the two nearest", "Start", [this](double, const std::string&) { cmd(OML_START_3P_SCENE); });
        three.off = s_.partnersNear < 2;
        button("start1", "Alone", "Start", [this](double, const std::string&) { cmd(OML_START_1P_SOLO); });
        cast_ = std::clamp(cast_, 0, std::max(0, s_.castCount - 1));
        if (s_.castCount) {
            list("start_cast", "Saved cast", "Start", cast_, names(s_.cast, s_.castCount, " people"), [this](double v, const std::string&) {
                cast_ = static_cast<int>(v);
                cmd(OML_START_CAST_PRESET, 0, 0, cast_);
            }).calm = true;
        }
    } else {
        for (int i = 0; i < s_.navCount; ++i) {
            const std::string id = s_.nav[i].id;
            button("next" + std::to_string(i), s_.nav[i].label, "Next", [this, id](double, const std::string&) {
                cmd(OML_NAVIGATE_SCENE, 0, 0, 0, 0, 0, 0, id);
            });
        }
        say("now", "Now", "This scene", s_.sceneName);
        if (s_.speedCount > 1)
            slider("speed", "Pace", "This scene", s_.speed + 1, 1, s_.speedCount, 1, [this](double v, const std::string&) {
                const int d = step_of(s_.speed, std::lround(v) - 1);
                for (int i = 0; i < std::abs(d); ++i) cmd(OML_SPEED_DELTA, d < 0 ? -1 : 1);
                s_.speed += d;
            });
        toggle("auto", "Goes on by itself", "This scene", s_.autoMode, [this](double v, const std::string&) {
            if ((v != 0) != (s_.autoMode != 0)) { cmd(OML_TOGGLE_AUTOMODE); s_.autoMode = v != 0; }
        });
        if (s_.actorCount > 1) {
            Row& r = button("swap", "Swap roles", "This scene", [this](double, const std::string&) { cmd(OML_SWAP_ROLES, 0, 0, 1); });
            r.text = std::to_string(s_.rolePerm + 1) + " of " + std::to_string(std::max(1, s_.rolePerms));
        }
        button("finish", "Finish", "This scene", [this](double, const std::string&) { cmd(OML_TRIGGER_PULLOUT); });
        button("end", "End the scene", "This scene", [this](double, const std::string&) { cmd(OML_END_SCENE); });
        for (int i = 0; i < s_.actorCount; ++i) {
            const OmlActor& a = s_.actor[i];
            Row& r = add("bar" + std::to_string(i), "bar", a.name, "Excitement", nullptr);
            r.has_value = true; r.value = std::round(std::clamp(a.excitement, 0.0f, 100.0f)); r.max = 100; r.step = 1; r.unit = "%";
        }
        std::string cams = "As in the game\nFree camera\nDirector";
        for (int i = 0; i < s_.actorCount; ++i) { cams += "\nEyes of "; cams += s_.actor[i].name; }
        const int at = s_.camera == OML_CAM_GAME ? 0 : s_.camera == OML_CAM_FREE ? 1 : s_.camera == OML_CAM_DIRECTOR ? 2 : s_.camera + 2;
        list("camera", "Camera", "Camera", at, cams, [this](double v, const std::string&) {
            const int i = static_cast<int>(v);
            api_->SetCamera(i == 0 ? OML_CAM_GAME : i == 1 ? OML_CAM_FREE : i == 2 ? OML_CAM_DIRECTOR : i - 2);
        }).calm = true;
    }
    std::string where = "On the ground";
    for (int i = 0; i < s_.spotCount; ++i) {
        char t[100];
        std::snprintf(t, sizeof t, "\n%s, %.1f m", s_.spot[i].label, s_.spot[i].dist);
        where += t;
    }
    spot_ = std::clamp(spot_, 0, s_.spotCount);
    Row& w = list("where", "Where", "Place", spot_, where, [this](double v, const std::string&) {
        spot_ = static_cast<int>(v);
        cmd(OML_SELECT_FURNITURE, spot_ > 0 && spot_ <= s_.spotCount ? s_.spot[spot_ - 1].index : -1);
    });
    w.calm = true;
    if (s_.active && s_.furniture[0]) w.text = s_.furniture;
    button("scan", "Look for furniture", "Place", [this](double, const std::string&) { spot_ = 0; cmd(OML_SCAN_FURNITURE); });
}

void Menu::page_animations() {
    page("animations", "Animations", 2);
    const int count = api_->SceneCount();
    if (static_cast<int>(scenes_.size()) != count) {
        scenes_.assign(static_cast<size_t>(count), OmlScene{});
        packs_.clear();
        for (int i = 0; i < count; ++i) {
            api_->GetScene(i, &scenes_[static_cast<size_t>(i)]);
            const std::string p = scenes_[static_cast<size_t>(i)].pack;
            if (!p.empty() && std::find(packs_.begin(), packs_.end(), p) == packs_.end()) packs_.push_back(p);
        }
        scene_key_.clear();
    }
    int most = 1;
    for (const OmlScene& s : scenes_) most = std::max(most, static_cast<int>(s.people));
    const int people = s_.active ? s_.actorCount : people_;
    const std::string key = std::to_string(people) + "," + std::to_string(kind_) + "," + std::to_string(pack_) + "," + std::to_string(stage_);
    if (key != scene_key_) {
        scene_key_ = key; scene_names_.clear(); scene_at_.clear();
        for (int i = 0; i < count; ++i) {
            const OmlScene& s = scenes_[static_cast<size_t>(i)];
            if (people > 0 && s.people != people) continue;
            if (kind_ > 0 && !(s.kinds & (1u << kind_))) continue;
            if (pack_ > 0 && (pack_ > static_cast<int>(packs_.size()) || packs_[static_cast<size_t>(pack_ - 1)] != s.pack)) continue;
            if (stage_ > 0 && s.stage != stage_) continue;
            if (scene_at_.size() >= 3000) break;
            if (!scene_at_.empty()) scene_names_ += '\n';
            scene_names_ += s.name[0] ? s.name : s.id;
            scene_at_.push_back(i);
        }
    }
    int at = 0; bool found = false;
    for (size_t i = 0; s_.active && i < scene_at_.size(); ++i)
        if (!std::strcmp(scenes_[static_cast<size_t>(scene_at_[i])].id, s_.sceneId)) { at = static_cast<int>(i); found = true; break; }
    Row& r = list("animation", "Animation", "Choose", at, scene_names_, [this](double v, const std::string&) {
        const size_t i = static_cast<size_t>(v);
        if (i < scene_at_.size()) cmd(OML_JUMP_TO_SCENE, 0, 0, 0, 0, 0, 0, scenes_[static_cast<size_t>(scene_at_[i])].id);
    });
    r.calm = true;
    r.hint = "Cross plays it. Create searches.";
    held_.erase("animation");
    r.value = at + 1;
    r.text = found ? s_.sceneName : std::to_string(scene_at_.size()) + " to choose from";
    if (!s_.active) {
        std::string n = "Any number";
        for (int i = 1; i <= most; ++i) n += "\n" + std::to_string(i);
        list("people", "People", "Show only", people_, n, [this](double v, const std::string&) { people_ = static_cast<int>(v); });
    }
    list("kind", "Kind", "Show only", kind_, all_names(api_->CategoryName), [this](double v, const std::string&) { kind_ = static_cast<int>(v); });
    std::string p = "All";
    for (const std::string& n : packs_) p += "\n" + n;
    list("pack", "Pack", "Show only", pack_, p, [this](double v, const std::string&) { pack_ = static_cast<int>(v); });
    list("stage", "Stage", "Show only", stage_, "All\nBeginnings\nMiddles\nEndings", [this](double v, const std::string&) { stage_ = static_cast<int>(v); });
}

void Menu::page_sequences() {
    page("sequences", "Sequences", 3);
    std::string lines;
    for (int i = 0; i < s_.seqCount && i < 500; ++i) {
        OmlSequence q{};
        if (!api_->GetSequence(i, &q)) break;
        if (i) lines += '\n';
        lines += q.name;
    }
    seq_ = std::clamp(seq_, 0, std::max(0, s_.seqCount - 1));
    list("seq", "Sequence", "Choose", seq_, lines, [this](double v, const std::string&) { seq_ = static_cast<int>(v); held_.clear(); });
    OmlSequence q{};
    const bool there = s_.seqCount > 0 && api_->GetSequence(seq_, &q);
    const int i = seq_;
    if (there) {
        Row& r = button("seq_play", "Play", "Choose", [this, i](double, const std::string&) { cmd(OML_SEQ_PLAY, i); });
        char t[64];
        std::snprintf(t, sizeof t, "%d people, %d:%02d", q.people, q.seconds / 60, q.seconds % 60);
        r.text = t; r.off = q.playable <= 0;
    }
    if (s_.seqPlaying >= 0) {
        say("seq_now", "Step", "Playing", std::to_string(s_.seqStep) + " of " + std::to_string(s_.seqSteps));
        toggle("seq_pause", "Paused", "Playing", s_.seqPaused, [this](double v, const std::string&) {
            if ((v != 0) != (s_.seqPaused != 0)) { cmd(OML_SEQ_PAUSE); s_.seqPaused = v != 0; }
        });
        button("seq_next", "Next step", "Playing", [this](double, const std::string&) { cmd(OML_SEQ_SKIP, 1); });
        button("seq_back", "Step before", "Playing", [this](double, const std::string&) { cmd(OML_SEQ_SKIP, -1); });
        toggle("seq_loop", "Starts again", "Playing", s_.seqLoop, [this](double v, const std::string&) {
            if ((v != 0) != (s_.seqLoop != 0)) { cmd(OML_SEQ_LOOP); s_.seqLoop = v != 0; }
        });
        button("seq_stop", "Stop", "Playing", [this](double, const std::string&) { cmd(OML_SEQ_STOP); });
    }
    slider("seq_pace", "Length of the steps", "All of them", s_.seqPace, 0.25, 4, 0.25, [this](double v, const std::string&) {
        const float d = static_cast<float>(v - s_.seqPace);
        if (std::fabs(d) > 0.01f) { cmd(OML_SEQ_DURATION_SCALE, 0, 0, 0, 0, d); s_.seqPace = static_cast<float>(v); }
    }).unit = "x";
    Row& rec = button("seq_rec", s_.seqRecording ? "Stop and save" : "Record this scene", "All of them", [this](double, const std::string&) { cmd(OML_SEQ_RECORD); });
    rec.off = !s_.active && !s_.seqRecording;
    if (s_.seqRecording) rec.text = std::to_string(s_.seqRecSteps) + " steps";
    button("seq_read", "Read the files again", "All of them", [this](double, const std::string&) { cmd(OML_SEQ_RELOAD); });
    if (there && q.editable) {
        toggle("seq_eloop", "Starts again", "Change this one", q.loop, [this, i](double, const std::string&) { cmd(OML_SEQ_EDIT_LOOP, i); });
        button("seq_longer", "10 % longer", "Change this one", [this, i](double, const std::string&) { cmd(OML_SEQ_EDIT_SCALE_ALL, i, 0, 0, 0, 1.1f); });
        button("seq_shorter", "10 % shorter", "Change this one", [this, i](double, const std::string&) { cmd(OML_SEQ_EDIT_SCALE_ALL, i, 0, 0, 0, 0.9f); });
        button("seq_del", "Delete it", "Change this one", [this, i](double, const std::string&) { cmd(OML_SEQ_DELETE, i); }).confirm = true;
        for (int n = 0; n < q.steps && n < 60; ++n) {
            OmlStep st{};
            if (!api_->GetStep(i, n, &st)) break;
            const std::string at = std::to_string(n), g = "Step " + std::to_string(n + 1);
            const double sec = st.seconds;
            slider("seq_t" + at, st.scene, g, sec, 1, std::max(120.0, std::ceil(sec)), 1, [this, i, n, sec](double v, const std::string&) {
                const float d = static_cast<float>(v - sec);
                if (std::fabs(d) > 0.01f) cmd(OML_SEQ_EDIT_STEP_DUR, i, n, 0, 0, d);
            }).unit = " s";
            toggle("seq_c" + at, "Until the climax", g, st.untilClimax, [this, i, n](double, const std::string&) { cmd(OML_SEQ_EDIT_STEP_CLIMAX, i, n); });
            if (q.steps > 1) button("seq_d" + at, "Take this step out", g, [this, i, n](double, const std::string&) { cmd(OML_SEQ_EDIT_STEP_DEL, i, n); }).confirm = true;
        }
    }
}

void Menu::page_people() {
    page("people", "People", 4);
    if (s_.active) {
        const char* g = "In this scene";
        people("who_people", who_people_, g);
        const int w = who_people_;
        const OmlActor& a = s_.actor[w];
        std::string v = "As in the settings";
        for (int i = 0; i <= 20; ++i) v += "\n" + std::to_string(i * 5) + " %";
        list("voice", "Voice", g, a.voice < 0 ? 0 : 1 + static_cast<int>(std::lround(a.voice * 20)), v, [this, w](double x, const std::string&) {
            cmd(OML_SET_ACTOR_VOICE_VOLUME, 0, 0, w, 0, x < 1 ? -1.0f : static_cast<float>((x - 1) / 20));
        });
        if (!a.isFemale)
            list("erection", "Erection", g, a.erection, "By itself\nAlways\nNever", [this, w](double x, const std::string&) {
                cmd(OML_SET_ACTOR_ERECTION, 0, 0, w, static_cast<int>(x));
            });
        button("save_person", "Save this person", g, [this, w](double, const std::string&) { cmd(OML_SAVE_ACTOR_CHARACTER, 0, 0, w); });
        if (s_.actorCount > 1)
            button("remove_person", "Take out of the scene", g, [this, w](double, const std::string&) { cmd(OML_REMOVE_SCENE_ACTOR, 0, 0, w); });
        if (s_.playerHidden)
            button("return_player", "Join in yourself", g, [this](double, const std::string&) { cmd(OML_RESTORE_PLAYER_TO_SCENE); });
    } else {
        button("save_player", "Save who you play now", "Saved people", [this](double, const std::string&) { cmd(OML_SAVE_ACTOR_CHARACTER, 0, 0, -1); });
    }
    const char* g = "Saved people";
    saved_ = std::clamp(saved_, 0, std::max(0, s_.savedCount - 1));
    list("saved", "Saved person", g, saved_, names(s_.saved, s_.savedCount), [this](double v, const std::string&) { saved_ = static_cast<int>(v); held_.clear(); });
    if (s_.savedCount) {
        const int i = saved_;
        if (s_.active) {
            const int w = who_people_;
            button("add_saved", "Add to the scene", g, [this, i](double, const std::string&) { cmd(OML_ADD_SAVED_ACTOR_TO_SCENE, 0, 0, i); }).off = s_.actorCount >= 8;
            button("replace", "Put in place of", g, [this, i, w](double, const std::string&) { cmd(OML_REPLACE_SCENE_ACTOR, 0, 0, w, i); }).text = s_.actor[w].name;
        }
        list("saved_sex", "Counts as", g, s_.saved[i].a ? 0 : 1, "Woman\nMan", [this, i](double v, const std::string&) {
            if ((v == 0) != (s_.saved[i].a != 0)) { cmd(OML_TOGGLE_SAVED_CHAR_GENDER, 0, 0, i); s_.saved[i].a = v == 0; }
        });
        button("rename_saved", "Rename", g, [this, i](double, const std::string& t) { if (!t.empty()) cmd(OML_RENAME_SAVED_CHARACTER, 0, 0, i, 0, 0, 0, t); }).ask = true;
        button("delete_saved", "Delete", g, [this, i](double, const std::string&) { cmd(OML_DELETE_SAVED_CHARACTER, 0, 0, i); }).confirm = true;
    }
    g = "Saved casts";
    cast_ = std::clamp(cast_, 0, std::max(0, s_.castCount - 1));
    list("cast", "Cast", g, cast_, names(s_.cast, s_.castCount, " people"), [this](double v, const std::string&) { cast_ = static_cast<int>(v); });
    if (s_.active) button("save_cast", "Save everyone here", g, [this](double, const std::string&) { cmd(OML_SAVE_CAST_PRESET); });
    if (s_.castCount) {
        const int i = cast_;
        button("use_cast", s_.active ? "Put into this scene" : "Start with them", g, [this, i](double, const std::string&) {
            cmd(s_.active ? OML_APPLY_CAST_PRESET : OML_START_CAST_PRESET, 0, 0, i);
        });
        button("rename_cast", "Rename the cast", g, [this, i](double, const std::string& t) { if (!t.empty()) cmd(OML_RENAME_CAST_PRESET, 0, 0, i, 0, 0, 0, t); }).ask = true;
        button("delete_cast", "Delete the cast", g, [this, i](double, const std::string&) { cmd(OML_DELETE_CAST_PRESET, 0, 0, i); }).confirm = true;
    }
}

void Menu::page_body() {
    page("body", "Body", 5);
    int who; bool female, player = false; OmlLooks l;
    if (s_.active) {
        people("who_body", who_body_, "Who");
        who = who_body_;
        female = s_.actor[who].isFemale; player = s_.actor[who].isPlayer; l = s_.actor[who].looks;
    } else {
        who_body_ = std::clamp(who_body_, 0, 1);
        list("who_body", "Person", "Who", who_body_, "Every woman\nEvery man", [this](double v, const std::string&) { who_body_ = static_cast<int>(v); held_.clear(); });
        female = who_body_ == 0; who = female ? -1 : -2; l = female ? s_.defaultFemale : s_.defaultMale;
    }
    const char* g = "Undressed";
    auto looks = [&](const char* id, const char* name, int what, int now) {
        list(id, name, g, now + 1, all_names([&](int i) { return api_->LooksName(what, female, player, i); }),
             [this, who, what](double v, const std::string&) { api_->SetLooks(who, what, static_cast<int>(v) - 1); });
    };
    if (female) {
        toggle("nipples", "Nipples", g, l.nipples, [this, who](double v, const std::string&) { api_->SetLooks(who, OML_APP_NIPPLES, v != 0); });
        looks("areola", "Areolas", OML_APP_AREOLA, l.areola);
    }
    toggle("genitals", "Genitals", g, l.genitals, [this, who](double v, const std::string&) { api_->SetLooks(who, OML_APP_GENITALS, v != 0); });
    if (female && !player) looks("pack_f", "Kind", OML_APP_PACK, l.pack);
    looks("pubic", "Pubic hair", OML_APP_PUBIC, l.pubic);
    toggle("remember", "Keep for the next scenes", g, s_.rememberLooks, [this](double v, const std::string&) { cmd(OML_SET_REMEMBER_APPEARANCE, 0, 0, 0, 0, 0, v != 0); });
    if (who >= 0) {
        int same = 0;
        for (int i = 0; i < s_.actorCount; ++i) same += (s_.actor[i].isFemale != 0) == female;
        if (same > 1) button("for_all", female ? "The same for every woman here" : "The same for every man here", g, [this, who](double, const std::string&) { api_->SaveLooks(who, -2); });
    }
    g = "Presets";
    looks_ = std::clamp(looks_, 0, std::max(0, s_.looksCount - 1));
    list("looks", "Preset", g, looks_, names(s_.looks, s_.looksCount), [this](double v, const std::string&) { looks_ = static_cast<int>(v); });
    if (s_.looksCount) {
        const int i = looks_; const bool own = !s_.looks[i].a;
        button("looks_use", "Use it", g, [this, i, who](double, const std::string&) { held_.clear(); cmd(OML_APPLY_APPEARANCE_PRESET, 0, 0, i, who); });
        if (own) {
            button("looks_over", "Save over it", g, [this, i, who](double, const std::string&) { api_->SaveLooks(who, i); }).confirm = true;
            button("looks_del", "Delete it", g, [this, i](double, const std::string&) { cmd(OML_DELETE_APPEARANCE_PRESET, 0, 0, i); }).confirm = true;
        }
    }
    button("looks_new", "Save as a new preset", g, [this, who](double, const std::string&) { api_->SaveLooks(who, -1); });
    // The shape of the one you play belongs to RaceMenu and the body mod; two that set it would fight.
    if (s_.active && !player) {
        for (int i = 0; i < 60; ++i) {
            int32_t ch = -1; const char* head = "";
            const char* n = api_->MorphName(i, &ch, &head);
            if (!n || !*n) break;
            if (ch < 0 || ch >= OML_MORPHS) continue;
            Row& r = slider("m" + std::to_string(ch), n, std::string("Shape: ") + head, s_.actor[who].morph[ch], -2, 2, 0.05,
                            [this, who, ch](double v, const std::string&) { cmd(OML_SET_ACTOR_BODY_MORPH, 0, ch, who, 0, static_cast<float>(v)); });
            r.has_base = true;
        }
        button("m_reset", "Back to their own shape", "Shape", [this, who](double, const std::string&) { held_.clear(); cmd(OML_SET_ACTOR_BODY_MORPH, 0, -1, who); });
    } else if (s_.active) {
        say("m_yours", "Your own shape", "Shape", "In RaceMenu");
    }
}

void Menu::page_clothes() {
    page("clothes", "Clothes", 6);
    if (!only_in_scene()) return;
    button("undress_all", s_.undressed ? "Dress everyone" : "Undress everyone", "Everyone", [this](double, const std::string&) { held_.clear(); cmd(OML_TOGGLE_UNDRESS); });
    people("who_clothes", who_clothes_, "Piece by piece");
    const int w = who_clothes_;
    const OmlActor& a = s_.actor[w];
    for (int i = 0; i < OML_SLOTS; ++i) {
        const bool worn = a.worn & (1u << i), off = a.stripped & (1u << i);
        Row& r = toggle("cloth" + std::to_string(i), api_->SlotName(i), "Piece by piece", worn, [this, w, i](double v, const std::string&) {
            if ((v != 0) != ((s_.actor[w].worn & (1u << i)) != 0)) { cmd(OML_TOGGLE_CLOTH_SLOT, w, 0, i); s_.actor[w].worn ^= 1u << i; }
        });
        if (!worn && !off) { r.off = true; r.text = "Nothing on"; }
    }
    const char* g = "Presets";
    clothes_ = std::clamp(clothes_, 0, std::max(0, s_.clothesCount - 1));
    list("undress", "Preset", g, clothes_, names(s_.clothes, s_.clothesCount), [this](double v, const std::string&) { clothes_ = static_cast<int>(v); });
    const int i = clothes_;
    if (s_.clothesCount) button("undress_use", "Use it", g, [this, w, i](double, const std::string&) { held_.clear(); cmd(OML_APPLY_UNDRESS_PRESET, w, 0, i); });
    button("undress_save", "Save what is off now", g, [this, w](double, const std::string&) { cmd(OML_SAVE_UNDRESS_PRESET, w); });
    if (s_.clothesCount && !s_.clothes[i].a) button("undress_del", "Delete it", g, [this, i](double, const std::string&) { cmd(OML_DELETE_UNDRESS_PRESET, 0, 0, i); }).confirm = true;
}

void Menu::page_fluids() {
    page("fluids", "Fluids", 7);
    if (!only_in_scene()) return;
    button("clean", "Wash everyone", "Clean", [this](double, const std::string&) { cmd(OML_CLEAN_ACTORS); });
    button("clean_all", "Fluids off everyone and the ground", "Clean", [this](double, const std::string&) { cmd(OML_FLUID_CLEAR, -1, 0, -1); });
    people("who_fluid", who_fluid_, "Person");
    const int w = who_fluid_;
    button("clean_one", "Fluids off this person", "Person", [this, w](double, const std::string&) { cmd(OML_FLUID_CLEAR, w, 0, -1); });
    list("amount", "How much", "Person", amount_, "A little\nSome\nA lot", [this](double v, const std::string&) { amount_ = static_cast<int>(v); });
    std::string areas;
    std::vector<int> zones;
    for (int i = 0; i < 60; ++i) {
        int32_t zone = -1;
        const char* n = api_->AreaName(i, &zone);
        if (!n || !*n) break;
        if (i) areas += '\n';
        areas += n; zones.push_back(zone);
    }
    Row& put = list("fluid_put", "Put on", "Person", 0, areas, [this, w, zones](double v, const std::string&) { cmd(OML_FLUID_APPLY, w, amount_, zones[static_cast<size_t>(v)]); });
    put.calm = true; put.text = "Choose where";
    Row& off = list("fluid_off", "Wipe off", "Person", 0, areas, [this, w, zones](double v, const std::string&) { cmd(OML_FLUID_CLEAR, w, 0, zones[static_cast<size_t>(v)]); });
    off.calm = true; off.text = "Choose where";
}

void Menu::page_position() {
    page("position", "Position", 8);
    if (!only_in_scene()) return;
    people("who_pos", who_pos_, "Move", "Everyone");
    if (who_pos_ == 0) {
        static const struct { const char* id; const char* name; double lo, hi, step; } AX[] = {
            {"sx", "Left and right", -3, 3, 0.01}, {"sy", "Forward and back", -3, 3, 0.01}, {"sz", "Up and down", -2, 2, 0.01}, {"st", "Turn", -180, 180, 1}};
        for (int i = 0; i < 4; ++i) {
            slider(AX[i].id, AX[i].name, "Move", s_.shift[i], AX[i].lo, AX[i].hi, AX[i].step, [this, i](double v, const std::string&) {
                cmd(OML_SCENE_SHIFT, 0, i, 0, 0, static_cast<float>(v) - s_.shift[i]);
                s_.shift[i] = static_cast<float>(v);
            }).unit = i == 3 ? "\xC2\xB0" : " m";
        }
        button("pos_reset", "Back to where it was", "Move", [this](double, const std::string&) { held_.clear(); cmd(OML_SCENE_SHIFT_RESET); });
        button("pos_copy", "The same in the other stages", "Move", [this](double, const std::string&) { cmd(OML_ALIGN_COPY_STAGES, -1); });
    } else {
        const int w = who_pos_ - 1;
        static const struct { const char* id; const char* name; int axis; double lo, hi, step; const char* unit; } AX[] = {
            {"px", "Left and right", 0, -3, 3, 0.01, " m"}, {"py", "Forward and back", 1, -3, 3, 0.01, " m"}, {"pz", "Up and down", 2, -2, 2, 0.01, " m"},
            {"pt", "Turn", 3, -180, 180, 1, "\xC2\xB0"}, {"pf", "Lean forward", 6, -90, 90, 1, "\xC2\xB0"}, {"ps", "Lean to the side", 7, -90, 90, 1, "\xC2\xB0"},
            {"pg", "Size", 4, 0.7, 1.3, 0.01, "x"}};
        auto field = [this, w](int axis) -> float& {
            OmlActor& a = s_.actor[w];
            return axis == 0 ? a.x : axis == 1 ? a.y : axis == 2 ? a.z : axis == 3 ? a.turn : axis == 6 ? a.tiltFwd : axis == 7 ? a.tiltSide : a.scale;
        };
        for (const auto& x : AX) {
            const int axis = x.axis;
            Row& r = slider(x.id, x.name, "Move", field(axis), x.lo, x.hi, x.step, [this, w, axis, field](double v, const std::string&) {
                cmd(OML_ALIGN_ADJUST, w, axis, 0, 0, static_cast<float>(v) - field(axis));
                field(axis) = static_cast<float>(v);
            });
            r.unit = x.unit; r.has_base = true; r.base = axis == 4 ? 1 : 0;
        }
        if (!s_.actor[w].isFemale)
            slider("pb", "Bend", "Move", s_.actor[w].bend, -10, 9, 1, [this, w](double v, const std::string&) {
                const int d = step_of(s_.actor[w].bend, std::lround(v));
                for (int i = 0; i < std::abs(d); ++i) cmd(OML_ALIGN_ADJUST, w, 5, 0, 0, d < 0 ? -1.0f : 1.0f);
                s_.actor[w].bend += d;
            });
        button("pos_reset", "Back to where they were", "Move", [this, w](double, const std::string&) { held_.clear(); cmd(OML_ALIGN_RESET, w); });
        button("pos_copy", "The same in the other stages", "Move", [this, w](double, const std::string&) { cmd(OML_ALIGN_COPY_STAGES, w); });
    }
    button("pos_save", "Save the positions", "Move", [this](double, const std::string&) { cmd(OML_ALIGN_SAVE); });
}

void Menu::page_photo() {
    page("photo", "Photo and light", 9);
    const char* g = "Photo";
    if (s_.active) {
        toggle("frozen", "Hold still", g, s_.frozen, [this](double v, const std::string&) {
            if ((v != 0) != (s_.frozen != 0)) { cmd(OML_TOGGLE_PHOTOMODE); s_.frozen = v != 0; }
        });
        if (s_.frozen) {
            button("frame_on", "A moment on", g, [this](double, const std::string&) { cmd(OML_PHOTO_STEP_FRAME, 0, 0, 0, 0, 0.05f); });
            button("frame_back", "A moment back", g, [this](double, const std::string&) { cmd(OML_PHOTO_STEP_FRAME, 0, 0, 0, 0, -0.05f); });
        }
        if (s_.camera == OML_CAM_FREE)
            slider("roll", "Tilt of the camera", g, s_.roll, -90, 90, 1, [this](double v, const std::string&) {
                cmd(OML_PHOTO_ADJUST_ROLL, 0, 0, 0, 0, static_cast<float>(v) - s_.roll);
                s_.roll = static_cast<float>(v);
            }).unit = "\xC2\xB0";
        people("who_face", who_face_, "Face");
        const int w = who_face_;
        list("face", "Expression", "Face", s_.actor[w].face, all_names(api_->FaceName), [this, w](double v, const std::string&) {
            const int d = step_of(s_.actor[w].face, v), n = 11;
            if (d) { cmd(OML_PHOTO_SET_FACIAL, w, d < 0 ? d + n : d); s_.actor[w].face = static_cast<int>(v); }
        });
        button("photo_reset", "Tilt and faces back to normal", "Face", [this](double, const std::string&) { held_.clear(); cmd(OML_PHOTO_RESET_ALL); });
    }
    g = "Blur";
    auto flip = [this](int sub, int32_t OmlState::* f) {
        return [this, sub, f](double v, const std::string&) { if ((v != 0) != (s_.*f != 0)) { cmd(OML_PHOTO_SET_DOF, 0, sub); s_.*f = v != 0; } };
    };
    toggle("dof", "Blurred background", g, s_.dof, flip(0, &OmlState::dof));
    toggle("dof_auto", "Finds the distance itself", g, s_.dofAuto, flip(1, &OmlState::dofAuto));
    slider("dof_dist", "Distance", g, s_.dofDist, 0.15, 20, 0.05, [this](double v, const std::string&) {
        cmd(OML_PHOTO_SET_DOF, 0, 2, 0, 0, static_cast<float>(v) - s_.dofDist);
        s_.dofDist = static_cast<float>(v); s_.dofAuto = 0;
    }).unit = " m";
    slider("dof_power", "Strength", g, s_.dofStrength, 0, 1, 0.05, [this](double v, const std::string&) {
        cmd(OML_PHOTO_SET_DOF, 0, 3, 0, 0, static_cast<float>(v) - s_.dofStrength);
        s_.dofStrength = static_cast<float>(v);
    }).percent = true;
    toggle("dof_dir", "With the director too", g, s_.dofDirector, flip(4, &OmlState::dofDirector));
    g = "Light";
    // These step through their list, so go on by as many as it takes.
    list("light", "Light", g, s_.light, all_names(api_->LightName), [this](double v, const std::string&) {
        const int d = (step_of(s_.light, v) + 3) % 3;
        if (d) { cmd(OML_LIGHT_SET_AUTO, d, 0); s_.light = static_cast<int>(v); }
    });
    list("light_colour", "Colour", g, s_.lightColour, all_names(api_->LightColour), [this](double v, const std::string&) {
        const int d = (step_of(s_.lightColour, v) + 5) % 5;
        if (d) { cmd(OML_LIGHT_SET_AUTO, d, 1); s_.lightColour = static_cast<int>(v); }
    });
    auto power = [this](int sub, float OmlState::* f) {
        return [this, sub, f](double v, const std::string&) { cmd(OML_LIGHT_SET_AUTO, 0, sub, 0, 0, static_cast<float>(v) - s_.*f); s_.*f = static_cast<float>(v); };
    };
    slider("light_power", "Brightness", g, s_.lightPower, 0.2, 4, 0.05, power(2, &OmlState::lightPower));
    slider("light_range", "Reach", g, s_.lightRange, 1.5, 12, 0.5, power(3, &OmlState::lightRange)).unit = " m";
    slider("light_rim", "Light from behind", g, s_.lightRim, 0, 2, 0.05, power(4, &OmlState::lightRim));
    toggle("light_fill", "Light from below", g, s_.lightFill, [this](double v, const std::string&) {
        if ((v != 0) != (s_.lightFill != 0)) { cmd(OML_LIGHT_SET_AUTO, 0, 5); s_.lightFill = v != 0; }
    });
    g = "Lamps of your own";
    list("lamp", "Lamp", g, lamp_, "Lamp 1\nLamp 2\nLamp 3", [this](double v, const std::string&) { lamp_ = static_cast<int>(v); held_.clear(); });
    const int n = std::clamp(lamp_, 0, 2);
    toggle("lamp_on", "On", g, s_.lamp[n].on, [this, n](double v, const std::string&) {
        if ((v != 0) != (s_.lamp[n].on != 0)) { cmd(OML_LIGHT_CUSTOM_OP, n, 0); s_.lamp[n].on = v != 0; }
    });
    button("lamp_cam", "Put it where the camera is", g, [this, n](double, const std::string&) { cmd(OML_LIGHT_CUSTOM_OP, n, 1); });
    if (s_.active) {
        button("lamp_face", "Put it at the face", g, [this, n](double, const std::string&) { cmd(OML_LIGHT_CUSTOM_OP, n, 2); });
        button("lamp_mid", "Put it in the middle", g, [this, n](double, const std::string&) { cmd(OML_LIGHT_CUSTOM_OP, n, 3); });
    }
    list("lamp_colour", "Its colour", g, s_.lamp[n].colour, all_names(api_->LightColour), [this, n](double v, const std::string&) {
        const int d = (step_of(s_.lamp[n].colour, v) + 5) % 5;
        if (d) { cmd(OML_LIGHT_CUSTOM_OP, n, 4, d); s_.lamp[n].colour = static_cast<int>(v); }
    });
    slider("lamp_power", "Its brightness", g, s_.lamp[n].power, 0.2, 5, 0.1, [this, n](double v, const std::string&) {
        cmd(OML_LIGHT_CUSTOM_OP, n, 5, 0, 0, static_cast<float>(v) - s_.lamp[n].power); s_.lamp[n].power = static_cast<float>(v);
    });
    slider("lamp_range", "Its reach", g, s_.lamp[n].range, 1.5, 14, 0.5, [this, n](double v, const std::string&) {
        cmd(OML_LIGHT_CUSTOM_OP, n, 6, 0, 0, static_cast<float>(v) - s_.lamp[n].range); s_.lamp[n].range = static_cast<float>(v);
    }).unit = " m";
    button("lamps_reset", "All lamps off and back to normal", g, [this](double, const std::string&) { held_.clear(); cmd(OML_LIGHT_CUSTOM_OP, 0, 7); });
}

void Menu::page_settings() {
    page("settings", "Settings", 10);
    int tabs = 0;
    for (; tabs < 20; ++tabs) {
        const char* n = api_->TabName(tabs);
        if (!n || !*n) break;
        add("to_set" + std::to_string(tabs), "link", n, "", nullptr).to = MOD "/set" + std::to_string(tabs);
    }
    button("set_reset", "All settings back to normal", "", [this](double, const std::string&) { held_.clear(); api_->ResetSettings(0); }).confirm = true;
    button("dump", "Write the skeleton to a file", "For testing", [this](double, const std::string&) { cmd(OML_DUMP_SKELETON); });
    const int count = api_->SettingCount();
    std::vector<OmlSetting> all(static_cast<size_t>(std::max(0, count)));
    for (int i = 0; i < count; ++i) if (!api_->GetSetting(i, &all[static_cast<size_t>(i)])) all[static_cast<size_t>(i)].tab = -1;
    for (int t = 0; t < tabs; ++t) {
        page(("set" + std::to_string(t)).c_str(), api_->TabName(t), 10, "settings");
        for (const OmlSetting& s : all) {
            if (s.tab != t) continue;
            const std::string id = "s" + std::to_string(s.id);
            const int n = s.id;
            Action act = [this, n](double v, const std::string&) { api_->SetSetting(n, static_cast<float>(v)); };
            if (s.kind == OML_SWITCH) {
                Row& r = toggle(id, s.name, "", s.value != 0, act);
                r.has_base = true; r.base = s.base;
            } else if (s.kind == OML_SLIDER) {
                Row& r = slider(id, s.name, "", s.value, s.min, s.max, s.step, act);
                r.has_base = true; r.base = s.base; r.percent = s.percent; r.unit = s.unit;
            } else {
                Row& r = list(id, s.name, "", static_cast<int>(s.value), s.options, act);
                r.calm = t == tabs - 1 || s.id == 0;  // keys and the language only when chosen
                r.has_base = !r.calm; r.base = s.base + 1;
            }
        }
        if (t == tabs - 1) button("keys_reset", "All keys back to normal", "", [this](double, const std::string&) { held_.clear(); api_->ResetSettings(1); }).confirm = true;
    }
}

void Menu::build() {
    pages_.clear();
    does_.clear();
    pages_.reserve(32);
    page_scene(); page_animations(); page_sequences(); page_people(); page_body();
    page_clothes(); page_fluids(); page_position(); page_photo(); page_settings();
}

// ---- To RaceMenu ----
static std::string head_of(const std::string& options) {  // as many whole lines as one text may hold
    if (options.size() <= PART) return options;
    const size_t cut = options.rfind('\n', PART);
    return options.substr(0, cut == std::string::npos ? PART : cut);
}
static std::string value_of(const Row& r) { return is(r, "switch") ? (r.value != 0 ? "true" : "false") : number(r.value); }

static std::string row_json(const Row& r) {
    std::string j = "{\"id\":" + json_text(r.id) + ",\"kind\":" + json_text(r.kind) + ",\"name\":" + json_text(r.name);
    if (!r.group.empty()) j += ",\"group\":" + json_text(r.group);
    if (!r.hint.empty()) j += ",\"hint\":" + json_text(r.hint);
    if (!r.options.empty()) j += ",\"options\":" + json_text(head_of(r.options));
    if (is(r, "slider") || is(r, "bar")) {
        j += ",\"min\":" + number(r.min) + ",\"max\":" + number(r.max);
        if (r.step > 0) j += ",\"step\":" + number(r.step);
        if (r.percent) j += ",\"percent\":true";
        if (!r.unit.empty()) j += ",\"unit\":" + json_text(r.unit);
    }
    if (r.has_value) j += ",\"value\":" + value_of(r);
    if (r.has_base) j += ",\"base\":" + (is(r, "switch") ? std::string(r.base != 0 ? "true" : "false") : number(r.base));
    if (!r.text.empty()) j += ",\"text\":" + json_text(r.text);
    if (!r.to.empty()) j += ",\"to\":" + json_text(r.to);
    if (r.off) j += ",\"off\":true";
    if (r.ask) j += ",\"ask\":true";
    if (r.confirm) j += ",\"confirm\":true";
    if (r.calm) j += ",\"rest\":false";
    return j + "}";
}
static std::string set_head(const Row& r) { return std::string("{\"mod\":\"" MOD "\",\"row\":") + json_text(r.id); }

void Menu::send_options(const Page&, const Row& r) {  // what row_json had no room for
    size_t at = head_of(r.options).size();
    if (at >= r.options.size()) return;
    while (at < r.options.size()) {
        const std::string part = head_of(r.options.substr(at + 1));
        out_.push_back({"racemenu.set", set_head(r) + ",\"more\":true,\"options\":" + json_text(part) + "}"});
        at += 1 + part.size();
    }
    std::string j = set_head(r) + ",\"value\":" + value_of(r);
    if (!r.text.empty()) j += ",\"text\":" + json_text(r.text);
    out_.push_back({"racemenu.set", j + "}"});
}
void Menu::send_page(const Page& p) {
    const std::string head = std::string("{\"mod\":\"" MOD "\",\"page\":") + json_text(p.id);
    std::string about = head + ",\"title\":" + json_text(p.title) + ",\"order\":" + std::to_string(p.order) +
                        ",\"menu\":\"Immersive OStim\",\"alone\":true,\"view\":\"game\",\"sticks\":\"camera\",\"color\":\"" + COLOR + "\"";
    if (!p.under.empty()) about += ",\"under\":" + json_text(p.under);
    if (!p.icon.empty()) about += ",\"icon\":" + json_text(p.icon);
    if (!p.note.empty()) about += ",\"note\":" + json_text(p.note);
    std::string rows;
    int n = 0;
    bool first = true;
    auto flush = [&] {
        out_.push_back({"racemenu.page", (first ? about : head + ",\"more\":true") + ",\"rows\":[" + rows + "]}"});
        first = false; rows.clear(); n = 0;
    };
    for (const Row& r : p.rows) {
        const std::string j = row_json(r);
        if (n && (n >= 25 || rows.size() + j.size() > 24000)) flush();
        if (n++) rows += ',';
        rows += j;
    }
    if (n || first) flush();
    for (const Row& r : p.rows) send_options(p, r);
}
void Menu::sync() {
    for (const Page& p : pages_) {
        const auto old = sent_.find(p.id);
        bool same = old != sent_.end() && old->second.rows.size() == p.rows.size() && old->second.title == p.title;
        for (size_t i = 0; same && i < p.rows.size(); ++i) {  // all but what racemenu.set can change
            Row a = old->second.rows[i]; const Row& b = p.rows[i];
            a.value = b.value; a.text = b.text; a.off = b.off; a.name = b.name; a.hint = b.hint;
            if (a.options != b.options && a.options.size() <= PART && b.options.size() <= PART) a.options = b.options;
            same = a == b;
        }
        if (!same) { send_page(p); sent_[p.id] = p; continue; }
        for (size_t i = 0; i < p.rows.size(); ++i) {
            const Row& a = old->second.rows[i]; const Row& b = p.rows[i];
            if (a == b) continue;
            std::string j = set_head(b);
            const bool lines = a.options != b.options;
            if (lines) j += ",\"options\":" + json_text(b.options);
            if (a.name != b.name) j += ",\"name\":" + json_text(b.name);
            if (a.hint != b.hint) j += ",\"hint\":" + json_text(b.hint);
            if (a.off != b.off) j += b.off ? ",\"off\":true" : ",\"off\":false";
            const bool value = b.has_value && (a.value != b.value || lines);
            if (value) j += ",\"value\":" + value_of(b);
            if (a.text != b.text || (value && !b.text.empty())) j += ",\"text\":" + json_text(b.text);  // a value takes the text away
            out_.push_back({"racemenu.set", j + "}"});
        }
        old->second = p;
    }
}
bool Menu::next(Event& e) {
    if (out_.empty()) return false;
    e = std::move(out_.front());
    out_.pop_front();
    return true;
}

// ---- From the outside ----
void Menu::link(const OmlApi* api) {
    if (api == api_) return;
    api_ = api;
    scenes_.clear(); scene_key_.clear(); held_.clear(); late_.clear(); does_.clear();
    if (!api_) {
        out_.clear();
        if (ready_ && !sent_.empty()) out_.push_back({"racemenu.remove", "{\"mod\":\"" MOD "\"}"});
        sent_.clear();
        up_ = false;
    }
    seen_ = 0;
}
void Menu::ready() {
    ready_ = true;
    up_ = false;
    out_.clear(); sent_.clear();
    seen_ = 0;
}
void Menu::closed() {
    for (const auto& [id, v] : late_) if (const auto a = does_.find(id); a != does_.end()) { const Action f = a->second; f(v, ""); }
    late_.clear(); held_.clear();
    up_ = false;
}
void Menu::open(int what) {
    open_ = what == OML_OPEN_ANIMATIONS ? "animations" : what == OML_OPEN_POSITION ? "position" : what == OML_OPEN_PHOTO ? "photo" : "scene";
    seen_ = 0;
}
void Menu::tick(uint64_t now) {
    now_ = now ? now : 1;
    if (!api_ || !ready_) return;
    if (!late_.empty() && now_ - flushed_ >= 120) {
        flushed_ = now_;
        seen_ = now_;  // OStim needs a frame or two; its old numbers would be added to twice
        auto all = std::move(late_);
        late_.clear();
        for (const auto& [id, v] : all) if (const auto a = does_.find(id); a != does_.end()) { const Action f = a->second; f(v, ""); }
    }
    // Pages are kept right while they are looked at. Once they are there, nothing is done until the menu is asked for.
    const bool first = sent_.empty();
    if ((first || up_ || !open_.empty()) && (seen_ == 0 || now_ - seen_ >= (up_ ? 200u : 1000u)) && out_.empty()) {
        seen_ = now_;
        s_.size = sizeof s_;
        if (!api_->GetState(&s_)) return;
        if (s_.scenes == 0 && open_.empty() && !up_) return;  // still loading
        if (const int p = s_.active ? s_.person : -1; p != person_) {  // D-pad right: the pages are about this one now
            if (p >= 0) {
                who_people_ = who_body_ = who_clothes_ = who_fluid_ = who_face_ = p;
                who_pos_ = s_.actor[p].isPlayer ? 0 : p + 1;  // the player: everyone, as before
            }
            person_ = p;
        }
        build();
        sync();
        if (!open_.empty()) {
            if (!up_) out_.push_back({"racemenu.open", "{\"mod\":\"" MOD "\",\"page\":" + json_text(std::string(MOD "/") + open_) + "}"});
            open_.clear();
        }
        if (s_.bannerId && s_.bannerId != banner_ && up_) out_.push_back({"racemenu.say", "{\"text\":" + json_text(s_.banner) + "}"});
        banner_ = s_.bannerId;
    }
}
void Menu::changed(const std::string& row, double value, const std::string& how) {
    const auto a = does_.find(row);
    if (a == does_.end() || !api_) return;
    const Row* r = nullptr;
    for (auto& [id, p] : sent_) for (Row& x : p.rows) if (x.id == row) { x.value = value; r = &x; }  // RaceMenu shows it already
    if (!r) return;
    if (is(*r, "slider")) {
        held_[row] = {value, now_ + 900};
        late_[row] = value;
        return;
    }
    if (is(*r, "list")) {
        if (r->calm && how == "discard") return;
        value -= 1;
    }
    held_[row] = {value, now_ + 900};
    const Action f = a->second;  // it may clear what it comes from
    f(value, "");
    seen_ = now_ > 80 ? now_ - 80 : 1;  // soon, but not before OStim did it
}
void Menu::pressed(const std::string& row, const std::string& text) {
    const auto a = does_.find(row);
    if (a == does_.end() || !api_) return;
    const Action f = a->second;
    f(0, text);
    seen_ = now_ > 80 ? now_ - 80 : 1;
}
