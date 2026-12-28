// tests/test_sequences.cpp — Unit tests for src/ostim_sequence.h (loader, player, recorder)
//   g++ -std=c++20 -DOSTIM_PENGVIN -Isrc tests/test_sequences.cpp -o test_sequences && ./test_sequences
//   cl /std:c++20 /EHsc /utf-8 /Isrc tests\test_sequences.cpp

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "ostim_sequence.h"

using namespace ostim;

static int g_fail = 0;
#define CHECK(cond) \
    do { if (!(cond)) { ++g_fail; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

struct FakeHost {
    std::string cur = "start";
    int         speed = 1, climaxes = 0;
    bool        busy = false;
    float       exc[2] = {0.0f, 0.0f};
    std::vector<std::string>   log;
    std::vector<seq::StepEvent> events;
    bool        change(const std::string& id) { cur = id; log.push_back(id); return true; }
    void        setSpeed(int s) { if (s >= 0) speed = s; }
    void        setExcitement(int actorIdx, float pct) { if (actorIdx >= 0 && actorIdx < 2) exc[actorIdx] = pct; }
    void        onEvent(const seq::StepEvent& ev) { events.push_back(ev); if (ev.kind == seq::EventKind::Climax) ++climaxes; }
    std::string currentId() const { return cur; }
    float       clipSec() const { return 4.0f; }
    int         climaxTotal() const { return climaxes; }
    bool        climaxing() const { return busy; }
};

static int run(seq::Player& p, FakeHost& h, float sec) {
    int finished = 0;
    for (int i = 0; i < static_cast<int>(std::lround(sec * 20.0f)); ++i) {
        if (p.tick(0.05f, h) == seq::Event::Finished) ++finished;
    }
    return finished;
}

int main() {
    namespace fs = std::filesystem;
    const fs::path    root = fs::temp_directory_path() / "ostim_sequence_test";
    const std::string dir  = root.generic_string();
    fs::remove_all(root);
    fs::create_directories(root / "Pack");
    std::ofstream(root / "plain.json") << R"({"scenes":[{"id":"A","duration":2},{"id":"b"},{"id":"c","duration":0.5}]})";
    std::ofstream(root / "Pack" / "mix.json")
        << R"({"name":"Mix","loop":true,"scenes":[{"id":"a","duration":1,"speed":2},{"id":"missing"},{"id":"a","duration":1,"speed":0},{"id":"three"},{"id":"b","until":"climax","duration":30}]})";
    std::ofstream(root / "bad.json") << "{ nope";

    // Loader
    std::vector<std::string> bad;
    std::vector<seq::Sequence> all = seq::loadAll(dir, &bad);
    CHECK(bad.size() == 1 && all.size() == 2);
    CHECK(seq::loadAll(dir + "/does-not-exist").empty());
    seq::Sequence plain, mix;
    for (seq::Sequence& s : all) {
        seq::resolve(s, [](const std::string& id) {
            seq::SceneInfo i{};
            i.found      = id == "a" || id == "b" || id == "c" || id == "three";
            i.actorCount = id == "three" ? 3 : 2;
            i.clipSec    = 4.0f;
            return i;
        });
        (s.name == "Mix" ? mix : plain) = s;
    }
    CHECK(plain.playable == 3 && plain.pack.empty() && std::fabs(plain.totalSec - 6.5f) < 1e-3f);
    CHECK(mix.playable == 3 && mix.pack == "Pack" && mix.loop && mix.actorCount == 2);

    // Timed playback; a step without a duration plays its clip once
    {
        seq::Player p;
        FakeHost    h;
        CHECK(p.start(plain, h) && h.cur == "a");
        run(p, h, 2.1f);
        CHECK(h.cur == "b");
        run(p, h, 4.0f);
        CHECK(h.cur == "c");
        CHECK(run(p, h, 0.6f) == 1 && !p.active());
    }
    // Skips missing scenes, changes speed without restarting the scene, waits for a climax, loops, pauses, resumes
    {
        seq::Player p;
        FakeHost    h;
        CHECK(p.start(mix, h) && h.speed == 2);
        run(p, h, 1.1f);
        CHECK(p.step() == 2 && h.speed == 0 && h.log.size() == 1);
        run(p, h, 1.1f);
        CHECK(p.step() == 4);
        h.climaxes = 1;
        h.busy     = true;
        run(p, h, 2.0f);
        CHECK(p.step() == 4);
        h.busy = false;
        run(p, h, 0.1f);
        CHECK(p.step() == 0 && p.active());
        p.pause();
        h.cur = "elsewhere";
        run(p, h, 10.0f);
        CHECK(p.step() == 0);
        p.resume(h);
        CHECK(h.cur == "a" && !p.paused());
        CHECK(p.skip(+1, h) == seq::Event::Stepped && p.step() == 2);
        p.skip(-1, h);
        CHECK(p.step() == 0);
    }
    // Recorder: very short event-free steps are merged; events & excitement curves round-trip and replay with durationScale
    {
        seq::Recorder r;
        auto play = [&](const char* id, int speed, float sec, float e0, float e1) {
            const int n = static_cast<int>(std::lround(sec * 20.0f));
            for (int i = 0; i < n; ++i) r.tick(0.05f, id, speed, {e0, e1});
        };
        r.start();
        play("a", 1, 2.0f, 20.0f, 25.0f);
        r.recordEvent(seq::EventKind::ClothSlot, 1, 1, 0, true);
        play("a", 1, 3.0f, 60.0f, 70.0f);
        play("a", 2, 0.2f, 65.0f, 75.0f);  // short event-free step -> carried into next
        play("a", 3, 2.0f, 80.0f, 85.0f);
        r.recordEvent(seq::EventKind::Climax, 0, -1, 0, true);
        play("a", 3, 2.0f, 95.0f, 98.0f);
        CHECK(r.eventCount() == 2);
        const std::vector<seq::Step> steps = r.finish();
        CHECK(steps.size() == 2 && steps[1].speed == 3 && std::fabs(steps[1].durationSec - 4.2f) < 0.02f);
        CHECK(steps[0].events.size() == 1 && steps[0].events[0].kind == seq::EventKind::ClothSlot);
        CHECK(steps[1].events.size() == 1 && steps[1].events[0].kind == seq::EventKind::Climax && steps[1].events[0].flag);
        CHECK(steps[0].excitement.size() == 2 && std::fabs(steps[0].excitement[0] - 20.0f) < 0.5f);
        CHECK(steps[0].excitementEnd.size() == 2 && std::fabs(steps[0].excitementEnd[0] - 60.0f) < 0.5f);

        CHECK(seq::save(dir + "/My Sequences/rec.json", "Rec", steps, true));
        seq::Sequence reloaded{};
        bool found = false;
        for (seq::Sequence& s : seq::loadAll(dir)) {
            if (s.name == "Rec" && s.pack == "My Sequences") {
                seq::resolve(s, [](const std::string&) {
                    seq::SceneInfo i{}; i.found = true; i.actorCount = 2; i.clipSec = 4.0f; return i;
                });
                reloaded = s;
                found = true;
            }
        }
        CHECK(found && reloaded.loop && reloaded.steps.size() == 2);
        CHECK(reloaded.steps[0].events.size() == 1 && reloaded.steps[1].events.size() == 1);

        // Replay at 0.5x durationScale: 5s step finishes in 2.5s, excitement interpolates, both events fire!
        seq::Player p;
        p.setDurationScale(0.5f);
        FakeHost h;
        CHECK(p.start(reloaded, h));
        CHECK(std::fabs(h.exc[0] - 20.0f) < 0.5f);
        run(p, h, 1.25f);  // halfway through 2.5s scaled step 0 -> exc[0] ~ 40, cloth event at 2.0*0.5=1.0s already fired
        CHECK(h.events.size() == 1 && h.events[0].kind == seq::EventKind::ClothSlot);
        CHECK(h.exc[0] > 35.0f && h.exc[0] < 45.0f);
        run(p, h, 3.6f);   // finishes step 0 + step 1 (4.2*0.5=2.1s) -> climax event fired!
        CHECK(h.climaxes >= 1);
    }
    fs::remove_all(root);
    std::printf(g_fail == 0 ? "test_sequences: OK\n" : "test_sequences: %d FAILED\n", g_fail);
    return g_fail == 0 ? 0 : 1;
}
