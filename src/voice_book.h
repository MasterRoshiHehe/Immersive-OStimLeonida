// src/voice_book.h - spoken lines in scenes: the editable list (OStimGTA.voices.txt) and who says what when.
// Plain logic, no game calls: see voice_lines.h for those.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace voice_book {

enum Moment : int { START, SLOW, FAST, NEAR_CLIMAX, CLIMAX, AFTER, CHANGE, FASTER, SLOWER, MOMENTS };
inline constexpr const char* kMoments[MOMENTS] = {"start", "slow", "fast", "near", "climax", "after", "change", "faster", "slower"};

enum With : uint32_t { ANYONE = 0, ALONE = 1, PARTNER = 2, JASON = 4, MAN = 8, WOMAN = 16 };

// The expression that goes with the words (facial_engine.h).
enum Face : int { NONE, SMILE, PLEASED, INTENSE, TEASE, SPENT, TENDER, FACES };
inline constexpr const char* kFaces[FACES] = {"none", "smile", "pleased", "intense", "tease", "spent", "tender"};

struct Line {
    uint32_t moments = 0, with = ANYONE, context = 0;
    int face = NONE, take = 1;
    std::string text;
    int said = 0, failed = 0;
};
struct Voice {
    std::string name;
    uint32_t person = 0, voice = 0;
    std::vector<Line> lines;
};
struct Book {
    float gapMin = 10.0f, gapMax = 20.0f, afterSeconds = 25.0f;
    float chance[MOMENTS] = {60, 70, 70, 80, 90, 80, 35, 35, 25};
    std::vector<Voice> voices;
    std::vector<std::string> problems;
};

inline std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}
inline std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
inline int indexOf(const char* const* names, int n, const std::string& w) {
    for (int i = 0; i < n; ++i) if (w == names[i]) return i;
    return -1;
}

// "Jay" is Jason: such a line is never said to anybody else, whatever its row says.
inline bool namesJason(const std::string& text) {
    const std::string t = lower(text);
    for (const char* n : {"jay", "jason"}) {
        const size_t len = std::string(n).size();
        for (size_t p = t.find(n); p != std::string::npos; p = t.find(n, p + 1)) {
            const bool l = p == 0 || !std::isalpha(static_cast<unsigned char>(t[p - 1]));
            const bool r = p + len >= t.size() || !std::isalpha(static_cast<unsigned char>(t[p + len]));
            if (l && r) return true;
        }
    }
    return false;
}

__declspec(noinline) inline bool parseLine(const std::string& row, Line& out, std::string& why) {
    std::vector<std::string> f;
    size_t p = 0;
    for (int i = 0; i < 4; ++i) {
        const size_t q = row.find('|', p);
        if (q == std::string::npos) { why = "needs five parts with | between them"; return false; }
        f.push_back(trim(row.substr(p, q - p)));
        p = q + 1;
    }
    out = Line{};
    out.text = trim(row.substr(p));
    std::string w;
    for (std::istringstream s(lower(f[0])); s >> w;) {
        const int m = indexOf(kMoments, MOMENTS, w);
        if (m < 0) { why = "unknown moment '" + w + "'"; return false; }
        out.moments |= 1u << m;
    }
    if (!out.moments) { why = "no moment"; return false; }
    for (std::istringstream s(lower(f[1])); s >> w;) {
        if (w == "anyone") continue;
        if (w == "alone") out.with |= ALONE;
        else if (w == "partner") out.with |= PARTNER;
        else if (w == "jason") out.with |= JASON;
        else if (w == "man") out.with |= MAN;
        else if (w == "woman") out.with |= WOMAN;
        else { why = "unknown company '" + w + "'"; return false; }
    }
    if (namesJason(out.text)) out.with |= JASON;
    out.face = indexOf(kFaces, FACES, lower(f[2]));
    if (out.face < 0) { why = "unknown face '" + f[2] + "'"; return false; }
    char* end = nullptr;
    out.context = static_cast<uint32_t>(std::strtoul(f[3].c_str(), &end, 16));
    if (!out.context || !end || *end != ':') { why = "the line code should look like 6959D1DE:4"; return false; }
    out.take = std::atoi(end + 1);
    if (out.take < 1 || out.take > 99) { why = "take out of range"; return false; }
    return true;
}

__declspec(noinline) inline Book parse(std::istream& in) {
    Book b;
    std::string row;
    Voice* v = nullptr;
    bool settings = false;
    for (int n = 1; std::getline(in, row); ++n) {
        if (n == 1 && row.rfind("\xEF\xBB\xBF", 0) == 0) row.erase(0, 3);
        row = trim(row);
        if (row.empty() || row[0] == '#' || row[0] == ';') continue;
        auto bad = [&](const std::string& why) { b.problems.push_back("row " + std::to_string(n) + ": " + why); };
        if (row[0] == '[') {
            const std::string name = lower(trim(row.substr(1, row.find(']') == std::string::npos ? std::string::npos : row.find(']') - 1)));
            settings = name == "settings";
            v = nullptr;
            if (!settings) { b.voices.push_back({}); v = &b.voices.back(); v->name = name; }
            continue;
        }
        const size_t bar = row.find('|'), eq = row.find('=');
        if (bar == std::string::npos && eq != std::string::npos) {
            const std::string key = lower(trim(row.substr(0, eq))), val = trim(row.substr(eq + 1));
            if (settings) {
                if (key == "gap") {
                    float lo = 0, hi = 0;
                    if (std::sscanf(val.c_str(), "%f %f", &lo, &hi) == 2 && lo >= 1.0f && hi >= lo) { b.gapMin = lo; b.gapMax = std::min(hi, 600.0f); }
                    else bad("gap needs two numbers, the shorter first");
                } else if (key == "after_seconds") b.afterSeconds = std::clamp(static_cast<float>(std::atof(val.c_str())), 1.0f, 300.0f);
                else if (key.rfind("chance", 0) == 0 && indexOf(kMoments, MOMENTS, trim(key.substr(6))) >= 0)
                    b.chance[indexOf(kMoments, MOMENTS, trim(key.substr(6)))] = std::clamp(static_cast<float>(std::atof(val.c_str())), 0.0f, 100.0f);
                else bad("unknown setting '" + key + "'");
            } else if (v) {
                const uint32_t h = static_cast<uint32_t>(std::strtoul(val.c_str(), nullptr, 16));
                if (key == "person") v->person = h; else if (key == "voice") v->voice = h; else bad("unknown setting '" + key + "'");
            }
            continue;
        }
        if (!v) { bad("a line outside a voice"); continue; }
        Line l;
        std::string why;
        if (parseLine(row, l, why)) v->lines.push_back(l); else bad(why);
    }
    return b;
}

// Who the speaker is with. For a scene with several people, any one of them counts.
struct Company { int others = 0; bool jason = false, man = false, woman = false; };
inline bool fits(uint32_t with, const Company& c) {
    if ((with & ALONE) && c.others) return false;
    if ((with & (PARTNER | JASON | MAN | WOMAN)) && !c.others) return false;
    // Jason lines only when he is the one she is with, not somebody beside him.
    if ((with & JASON) && !(c.jason && c.others == 1)) return false;
    if ((with & MAN) && !(c.man && !c.woman)) return false;
    if ((with & WOMAN) && !(c.woman && !c.man)) return false;
    return true;
}

// A line comes back only when all the others that fit have been said as often. -1 = none.
__declspec(noinline) inline int pick(const Voice& v, Moment m, const Company& c, uint32_t rnd) {
    int least = 1 << 30, n = 0;
    auto ok = [&](const Line& l) { return (l.moments & (1u << m)) && l.failed < 2 && fits(l.with, c); };
    for (const Line& l : v.lines) if (ok(l)) least = std::min(least, l.said);
    for (const Line& l : v.lines) if (ok(l) && l.said == least) ++n;
    if (!n) return -1;
    int k = static_cast<int>(rnd % static_cast<uint32_t>(n));
    for (size_t i = 0; i < v.lines.size(); ++i)
        if (ok(v.lines[i]) && v.lines[i].said == least && k-- == 0) return static_cast<int>(i);
    return -1;
}

// What the speaker is doing now, once a tick.
struct Now {
    float sec = 0.0f;                 // seconds since the scene started
    const void* scene = nullptr;      // changes with every pose
    int speed = 0, speeds = 1;
    float excitement = 0.0f;
    bool climaxing = false, mouthBusy = false;
};

// Decides when it is time for a line. One per speaker, reset with every scene.
struct Timing {
    bool live = false, wasClimaxing = false, started = false;
    const void* scene = nullptr;
    int speed = 0;
    float next = 0.0f, lastEnd = -100.0f, climaxEnd = -1000.0f;
    int waiting = -1;                 // a moment that has just happened
    float waitFrom = 0.0f, waitTo = 0.0f;

    void reset() { *this = Timing{}; }
    static float unit(uint32_t r) { return static_cast<float>(r % 10007u) / 10006.0f; }
    void rest(const Book& b, float now, uint32_t r) { next = now + b.gapMin + (b.gapMax - b.gapMin) * unit(r); }
    void ended(const Book& b, float now, uint32_t r) { lastEnd = now; rest(b, now, r); }

    // The moment a line should be said for now, or -1.
    __declspec(noinline) int tick(const Book& b, const Now& n, uint32_t r1, uint32_t r2) {
        if (!live) { live = true; scene = n.scene; speed = n.speed; rest(b, n.sec, r1); }
        auto wait = [&](int m, float delay, float keep) {
            if (unit(r1) * 100.0f >= b.chance[m]) return;
            waiting = m; waitFrom = n.sec + delay; waitTo = waitFrom + keep;
        };
        if (!started && n.sec >= 2.0f) { started = true; wait(START, 0.5f + 2.0f * unit(r2), 6.0f); }
        if (n.climaxing && !wasClimaxing) wait(CLIMAX, 1.2f, 4.0f);
        if (!n.climaxing && wasClimaxing) { climaxEnd = n.sec; if (waiting < 0) wait(AFTER, 2.5f, 8.0f); }
        const bool calm = n.climaxing || n.sec - climaxEnd < b.afterSeconds;
        if (!calm && waiting < 0 && n.sec > 8.0f) {
            if (n.scene != scene) wait(CHANGE, 1.0f, 3.0f);
            else if (n.speed > speed) wait(FASTER, 0.5f, 3.0f);
            else if (n.speed < speed) wait(SLOWER, 0.5f, 3.0f);
        }
        scene = n.scene; speed = n.speed; wasClimaxing = n.climaxing;
        if (waiting >= 0) {
            const bool now = waiting == CLIMAX;
            if (n.sec > waitTo) waiting = -1;
            else if (n.sec >= waitFrom && !n.mouthBusy && (now || n.sec - lastEnd >= 3.0f)) { const int m = waiting; waiting = -1; return m; }
            return -1;
        }
        if (n.sec < next || n.mouthBusy || n.climaxing) return -1;
        const int m = n.sec - climaxEnd < b.afterSeconds ? AFTER
                    : n.excitement >= 75.0f ? NEAR_CLIMAX
                    : n.speeds > 1 && n.speed * 2 >= n.speeds ? FAST : SLOW;
        rest(b, n.sec, r1);
        return unit(r2) * 100.0f < b.chance[m] ? m : -1;
    }
};

// Mouth movement guessed from the text, used only when the game brings none with the line.
struct Mouth { std::vector<uint8_t> amp, round; };  // one value per 20 ms
__declspec(noinline) inline Mouth guessMouth(const std::string& text) {
    Mouth m;
    auto put = [&](int frames, float peak, uint8_t r) {
        for (int i = 0; i < frames; ++i) {
            const float s = std::sin(3.14159265f * (static_cast<float>(i) + 0.5f) / static_cast<float>(frames));
            m.amp.push_back(static_cast<uint8_t>(255.0f * peak * s));
            m.round.push_back(r);
        }
    };
    const std::string t = lower(text);
    for (size_t i = 0; i < t.size() && m.amp.size() < 480;) {
        const char c = t[i];
        if (c == '.' || c == '!' || c == '?') {
            size_t n = 0;
            while (i < t.size() && (t[i] == '.' || t[i] == '!' || t[i] == '?')) { ++i; ++n; }
            if (i < t.size()) put(n > 2 ? 18 : 12, 0.0f, 0);
        } else if (c == ',') { put(8, 0.0f, 0); ++i; }
        else if (std::string("aeiouy").find(c) != std::string::npos) {
            const bool round = c == 'o' || c == 'u';
            while (i < t.size() && std::string("aeiouyw").find(t[i]) != std::string::npos) ++i;
            put(8, c == 'a' ? 0.85f : round ? 0.70f : 0.55f, round ? 190 : 40);
        } else { if (std::isalpha(static_cast<unsigned char>(c))) put(1, 0.12f, 30); ++i; }
    }
    if (m.amp.empty()) put(10, 0.4f, 60);
    return m;
}

}  // namespace voice_book
