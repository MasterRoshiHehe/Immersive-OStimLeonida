// The pages of OStim's menu, written for RaceMenu's events (API.md there). Knows neither Windows nor VISE.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "ostim_menu_link.h"

#define MOD "immersive_ostim"

struct Row {
    std::string id, kind, name, group, hint, text, unit, to, options;
    double value = 0, min = 0, max = 1, step = 0, base = 0;
    bool has_value = false, has_base = false, percent = false, off = false, ask = false, confirm = false, calm = false;
    bool operator==(const Row&) const = default;
};
struct Page {
    std::string id, title, under, note, icon;
    int order = 100;
    std::vector<Row> rows;
};
struct Event { std::string name, json; };
using Action = std::function<void(double value, const std::string& text)>;

class Menu {
public:
    void link(const OmlApi* api);           // null: OStim is gone
    void ready();                           // RaceMenu is there, or was loaded again: it has none of our pages
    void tick(uint64_t now_ms);
    void opened() { up_ = true; seen_ = 0; }
    void closed();
    bool up() const { return up_; }
    void changed(const std::string& row, double value, const std::string& how);
    void pressed(const std::string& row, const std::string& text);
    void open(int what);
    bool next(Event& e);                    // what to send now, oldest first
    size_t waiting() const { return out_.size(); }

private:
    const OmlApi* api_ = nullptr;
    OmlState s_{};
    bool up_ = false, ready_ = false;
    uint64_t now_ = 0, seen_ = 0, flushed_ = 0;
    uint32_t banner_ = 0;
    std::string open_;
    std::deque<Event> out_;
    std::map<std::string, Page> sent_;
    std::map<std::string, Action> does_;
    struct Held { double value; uint64_t until; };
    std::map<std::string, Held> held_;      // what the player just set, until OStim says the same
    std::map<std::string, double> late_;    // sliders: only the last value counts
    std::vector<Page> pages_;

    // What the player picked for the pages themselves
    int people_ = 0, kind_ = 0, pack_ = 0, stage_ = 0;
    int who_people_ = 0, who_body_ = 0, who_clothes_ = 0, who_fluid_ = 0, who_pos_ = 0, who_face_ = 0;
    int person_ = -1;
    int saved_ = 0, cast_ = 0, looks_ = 0, clothes_ = 0, amount_ = 1, seq_ = 0, lamp_ = 0, spot_ = 0;
    std::string scene_key_, scene_names_;
    std::vector<int> scene_at_;
    std::vector<OmlScene> scenes_;
    std::vector<std::string> packs_;

    void build();
    void sync();
    void send_page(const Page& p);
    void send_options(const Page& p, const Row& r);
    void send_values(const Row& r, const Row* before);
    Page& page(const char* id, const char* title, int order, const char* under = "");
    Row& add(const std::string& id, const char* kind, const std::string& name, const std::string& group, Action act);
    Row& button(const std::string& id, const std::string& name, const std::string& group, Action act);
    Row& toggle(const std::string& id, const std::string& name, const std::string& group, bool on, Action act);
    Row& slider(const std::string& id, const std::string& name, const std::string& group, double v, double lo, double hi, double step, Action act);
    Row& list(const std::string& id, const std::string& name, const std::string& group, int at, const std::string& lines, Action act);
    Row& say(const std::string& id, const std::string& name, const std::string& group, const std::string& text);
    Row& people(const std::string& id, int& who, const std::string& group, const char* first = nullptr);
    double was(const std::string& id, double state) const;

    bool cmd(int type, int intArg = 0, int subArg = 0, int intValue = 0, int intValue2 = 0, float f = 0, int b = 0, const std::string& str = {});
    void page_scene();
    void page_animations();
    void page_sequences();
    void page_people();
    void page_body();
    void page_clothes();
    void page_fluids();
    void page_position();
    void page_photo();
    void page_settings();
    bool only_in_scene();
};

std::string json_text(const std::string& s);
// One field of a flat JSON object, as text ("true" is "1"). false: it isn't there.
bool json_field(const std::string& json, const char* key, std::string& out);
