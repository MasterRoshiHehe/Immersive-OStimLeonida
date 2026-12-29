// src/walk_over.h - hold L2: the furniture around lights up when the camera looks at it and the player's head turns to
// it. From there everybody can stand up, walk over, hand in hand if wanted, and carry on.
// Also how a scene begins and ends: they walk to their places first and move into the first pose; at the end they move
// back into standing; and trouble (a hit, a fight, an explosion, the police) ends it at once.
// Added by the Immersive OStim fork. Included by OStimGTA.cpp only, after startSceneWithPeds(). Script fiber only.
// Only while another plugin is the menu (sdk/ostim_menu_link.h) and has its button prompts on.

namespace walk_over {

using V3 = Vector3;
static constexpr float kStandUp = 1.15f, kSitDown = 1.0f;  // seconds
static constexpr float kApart = 0.34f;                     // from the middle to each of two who walk side by side

static float camUnit() { g_freeCam.ensureRotationUnits(); return g_freeCam.rotIsDegrees() ? FreeCam::kDeg2Rad : 1.0f; }

static bool footprint(const FurnitureSpot& f, float& hx, float& hy) {
    V3 lo{}, hi{};
    hx = hy = 0.0f;
    if (!f.entity.valid() || !nat::doesEntityExist(f.entity) || !nat::getModelDimensions(nat::getEntityModel(f.entity), lo, hi)) return false;
    hx = 0.5f * std::fabs(hi.x - lo.x); hy = 0.5f * std::fabs(hi.y - lo.y);
    return true;
}
static int kindOf(const FurnitureSpot& f) {
    return f.type == "bed" ? OML_LOOK_BED : f.type == "bench" ? OML_LOOK_BENCH : f.type == "chair" ? OML_LOOK_CHAIR
         : f.type == "table" ? OML_LOOK_TABLE : f.type == "wall" ? OML_LOOK_WALL : 0;
}
static V3 middleOf(const FurnitureSpot& f) { return {f.pos.x, f.pos.y, f.surfaceZ + (f.type == "wall" ? 1.2f : 0.15f)}; }
static bool sameSpot(const FurnitureSpot& a, const FurnitureSpot& b) {
    if (a.type != b.type) return false;
    if (a.entity.valid() && b.entity.valid()) return a.entity == b.entity;
    const float dx = a.pos.x - b.pos.x, dy = a.pos.y - b.pos.y;
    return dx * dx + dy * dy < 0.36f;
}
static bool hasScenes(const std::string& type) {
    const int want = g_thread.isActive() ? g_thread.actorCount() : 0;
    static std::unordered_map<std::string, bool> known;
    static size_t of = 0;
    if (of != g_graph.playableSceneCount()) { known.clear(); of = g_graph.playableSceneCount(); }
    const std::string key = type + std::to_string(want);
    const auto it = known.find(key);
    if (it != known.end()) return it->second;
    const SceneNode* n = g_graph.getRandomStartNode(want, type);
    return known[key] = n && strutil::furnitureMatches(n->furnitureType, type);
}

// ---- Looking ----
struct Look {
    bool          held = false;
    ULONGLONG     scanned = 0, asked = 0;
    std::vector<FurnitureSpot> spots;
    int           at = -1;
    FurnitureSpot now{};       // what is looked at
    Entity        lit{};
    float         w = 0.0f, dir[3] = {0, 1, 0};
    bool          dirSet = false;
};
static Look g_look;

static void light(Entity e) {
    if (g_look.lit == e) return;
    if (g_look.lit.valid() && nat::doesEntityExist(g_look.lit)) nat::setHighlight(g_look.lit, false);
    g_look.lit = e;
    if (e.valid()) nat::setHighlight(e, true);
}

static bool camRay(V3& c, float f[3]) {
    const float k = camUnit();
    c = nat::getFinalRenderedCamCoord();
    const V3 r = nat::getFinalRenderedCamRot(2);
    const float p = r.x * k, y = r.z * k;
    f[0] = -std::sin(y) * std::cos(p); f[1] = std::cos(y) * std::cos(p); f[2] = std::sin(p);
    return std::isfinite(c.x + c.y + c.z + f[0] + f[1] + f[2]);
}
static void pickLooked() {
    V3 c; float f[3];
    if (!camRay(c, f)) return;
    int best = -1;
    float bestAng = 0.30f;  // about 17 degrees
    for (int i = 0; i < static_cast<int>(g_look.spots.size()); ++i) {
        const FurnitureSpot& s = g_look.spots[static_cast<size_t>(i)];
        const V3 m = middleOf(s);
        float d[3] = {m.x - c.x, m.y - c.y, m.z - c.z};
        const float len = walk::len3(d);
        if (!walk::unit(d)) continue;
        float ang = std::acos(std::clamp(walk::dot3(d, f), -1.0f, 1.0f));
        float hx = 0.0f, hy = 0.0f;
        if (footprint(s, hx, hy)) ang = std::max(0.0f, ang - 0.6f * std::atan2(std::max(hx, hy), len));  // big things are easier to look at
        if (i == g_look.at) ang -= 0.05f;  // no flicker between two
        if (ang < bestAng) { bestAng = ang; best = i; }
    }
    g_look.at = best;
    g_look.now = best >= 0 ? g_look.spots[static_cast<size_t>(best)] : FurnitureSpot{};
}

static void tickLook(ULONGLONG nowMs, float dt, bool walking) {
    float lt = 0.0f;
    {
        std::lock_guard<std::mutex> lk(menu_link::g_padMtx);
        if (menu_link::g_pad.connected) lt = menu_link::g_pad.lt;
    }
    const bool want = menu_link::prompts() && !menu_link::menuUp() && !menu_link::wheel() && !walking && g_engineReady &&
                      !g_freeCam.isActive() && !g_photoFrozen.load(std::memory_order_relaxed) && lt > (g_look.held ? 0.3f : 0.55f);
    // In OStim mode this button looks for furniture: the game must not lock on to people and offer to greet them.
    // These three are all that it does on foot (the game's own table of controls).
    if (menu_link::prompts() && !menu_link::menuUp() && !menu_link::wheel()) {
        for (uint32_t h : {0xF8982F00u /* INPUT_INTERACT_LOCKON */, 0xF84FA74Fu /* INPUT_AIM */, 0xEE2804D0u}) nat::disableControlActionHash(0, h);
    }
    const Ped me = nat::playerPedId();
    if (want && nat::doesEntityExist(me)) {
        if (!g_look.held || nowMs - g_look.scanned > 900ULL) {
            g_look.held = true;
            g_look.scanned = nowMs;
            const FurnitureSpot was = g_look.now;
            g_look.spots.clear();
            g_look.at = -1;
            for (FurnitureSpot& s : FurnitureScanner::scanNearby(me, std::max(8.0f, g_cfg.furnitureSearchRadius))) {
                if (!s.valid || !kindOf(s) || !hasScenes(s.type)) continue;
                if (g_thread.isActive() && sameSpot(s, g_thread.furniture())) continue;  // they are on it
                g_look.spots.push_back(std::move(s));
                if (was.valid && sameSpot(was, g_look.spots.back())) g_look.at = static_cast<int>(g_look.spots.size()) - 1;
            }
        }
        pickLooked();
    } else if (g_look.held) {
        g_look.held = false; g_look.at = -1; g_look.now = FurnitureSpot{}; g_look.spots.clear();
    }
    const bool on = g_look.held && g_look.at >= 0;
    light(on ? g_look.now.entity : Entity{});
    const auto glow = [](const FurnitureSpot& s, float power) {
        const V3 m = middleOf(s);
        nat::drawLightWithRange({m.x, m.y, m.z + 0.7f}, 255, 90, 150, 2.4f, power);
    };
    if (on) glow(g_look.now, 5.0f);
    // chosen for the next scene: a faint light until it starts
    else if (menu_link::prompts() && !g_thread.isActive() && g_hasSelectedFurniture && g_selectedFurniture.valid) glow(g_selectedFurniture, 1.5f);

    // Where her eyes go: to the thing, or, with nothing there, wherever the camera looks
    V3 to{};
    bool looks = false;
    if (on) { to = middleOf(g_look.now); looks = true; }
    else if (g_look.held) {
        V3 c; float f[3];
        looks = camRay(c, f);
        if (looks) to = {c.x + 15.0f * f[0], c.y + 15.0f * f[1], c.z + 15.0f * f[2]};
    }
    if (looks && !g_thread.isActive() && nowMs - g_look.asked > 120ULL) {  // the game turns her head
        g_look.asked = nowMs;
        const V3 p = nat::getEntityCoords(me);
        const float dx = to.x - p.x, dy = to.y - p.y, h = nat::getEntityHeading(me);
        // Behind her she'd have to turn around for: then she looks as she likes
        if (-std::sin(h) * dx + std::cos(h) * dy > -0.35f * std::sqrt(dx * dx + dy * dy)) nat::lookAtPoint(me, to, 450);
    }
    // In a scene her head is ours
    g_look.w = std::clamp(g_look.w + (looks && g_thread.isActive() ? dt : -dt) / 0.35f, 0.0f, 1.0f);
    if (g_look.w <= 0.0f) { g_look.dirSet = false; return; }
    Vector3 head{};
    if (looks && g_skelMgr.getActorHeadWorldPos(me, head)) {
        const V3 m = to;
        const float w[3] = {m.x - head.x, m.y - head.y, m.z - head.z}, up[3] = {0, 0, 1};
        float q[4], d[3];
        walk::about(up, -nat::getEntityHeading(me), q);
        walk::rot(q, w, d);
        if (walk::unit(d)) {
            const float k = g_look.dirSet ? 1.0f - std::exp(-dt * 7.0f) : 1.0f;
            for (int i = 0; i < 3; ++i) g_look.dir[i] += k * (d[i] - g_look.dir[i]);
            g_look.dirSet = true;
        }
    }
}

// ---- Walking ----
enum Phase { OFF, UP, GO, THERE, DOWN, COME, LEAVE, LAST, UPPER, UPPER_OUT };  // COME: to their places before the scene; LEAVE, LAST: back to standing
static constexpr float kMeet = 0.3f, kPart = 0.4f, kFlinch = 0.25f;  // seconds in which the last bit between our pose and the game's is mixed
static constexpr float kArm = 0.62f;                               // two who stand need that much between them
static constexpr float kReach = 2.2f;                              // farther than that nobody moves within a pose change
struct Walk {
    Phase         phase = OFF;
    FurnitureSpot to{};
    double        t0 = 0.0;
    float         goSec = 0.0f, handW = 0.0f, still = 0.0f;
    float         ahead[2] = {0, 1};
    bool          hands = false, walks = true, first = false, again = false;
    float         mix = kSitDown;
    struct One { Ped ped{}; V3 from{}, goal{}; float face = 0.0f; bool turned = false, arrived = false; float root[3] = {}, q[4] = {0, 0, 0, 1}, scale = 1.0f; bool hasRoot = false; int hand = 0, peer = -1; };
    std::vector<One> who;
};
static Walk g_walk;

static void giveUp(const char* why) {
    if (g_walk.phase != OFF) logf("Walk over: ended (%s)", why);
    g_walk = Walk{};
    skel::SkeletonManager::clearWalk();
}
static void keepRoots() {
    for (auto& w : g_walk.who) w.hasRoot = g_skelMgr.rootWorld(w.ped, w.root, w.q, w.scale);
}
static void publish(double now) {
    const Ped me = nat::playerPedId();
    const auto actors = g_thread.actors();
    for (const auto& a : actors) {
        skel::WalkPod p;
        const Walk::One* w = nullptr;
        for (const auto& o : g_walk.who) if (o.ped == a.ped) w = &o;
        if (w && g_walk.phase != OFF) {
            const float t = static_cast<float>(now - g_walk.t0);
            p.mode = g_walk.phase == UPPER ? skel::WALK_UPPER : g_walk.phase == UPPER_OUT ? skel::WALK_UPPER_OUT : g_walk.phase == LEAVE ? skel::WALK_NONE : g_walk.phase == DOWN ? skel::WALK_IN
                   : (g_walk.phase == UP && t < kStandUp) || g_walk.phase == LAST ? skel::WALK_OUT : skel::WALK_GAME;
            p.t0 = g_walk.t0;
            p.dur = g_walk.phase >= UPPER || g_walk.phase == DOWN || g_walk.phase == LAST ? g_walk.mix : kStandUp;
            if (w->hasRoot && (p.mode == skel::WALK_IN || p.mode == skel::WALK_OUT)) {
                const V3 e = nat::getEntityCoords(a.ped);
                const float ep[3] = {e.x, e.y, e.z};
                walk::intoEntity(ep, nat::getEntityHeading(a.ped), w->scale, w->root, w->q, p.rootT, p.rootQ);
                p.hasRoot = std::isfinite(p.rootT[0] + p.rootT[1] + p.rootT[2]) && walk::len3(p.rootT) < 3.5f;  // farther: no flying through the room
            }
            p.hand = g_walk.hands ? w->hand : 0;
            p.handW = g_walk.handW;
            p.peer = w->peer >= 0 && w->peer < static_cast<int>(g_walk.who.size()) ? g_skelMgr.walkIndex(g_walk.who[static_cast<size_t>(w->peer)].ped) : -1;
            p.ahead[0] = g_walk.ahead[0]; p.ahead[1] = g_walk.ahead[1];
        }
        if (a.ped == me && g_look.w > 0.0f && g_look.dirSet) {
            std::memcpy(p.look, g_look.dir, 12);
            p.lookW = 0.9f * blend::ease(g_look.w);
        }
        g_skelMgr.setWalk(a.ped, p);
    }
}

// ---- Beginning and ending ----
static skel::SkeletonManager::StandPose g_stand[OStimThread::kMaxActors];  // how each of them stood when the scene began
static Ped g_standOf[OStimThread::kMaxActors];

static float turnBy(float from, float to) { return std::remainder(to - from, 6.2831853f); }
static bool onGround(V3& p, float probeZ, float like) {
    float gz = p.z;
    if (!nat::getGroundZAndNormal({p.x, p.y, probeZ}, gz) || std::fabs(gz - like) > 1.6f) return false;
    p.z = gz;
    return true;
}
// Out of the furniture, towards where they come from
__declspec(noinline) static void clearOf(const FurnitureSpot& f, const V3& from, V3& p) {
    float hx = 0.0f, hy = 0.0f;
    if (!kindOf(f) || !footprint(f, hx, hy) || std::max(hx, hy) > 2.2f) return;  // a wall is the whole house
    float d[3] = {p.x - f.pos.x, p.y - f.pos.y, 0.0f};
    const float len = walk::len3(d);
    if (len > 0.01f && walk::unit(d) && len > walk::reachOf(hx, hy, f.headingRad, d[0], d[1]) + 0.35f) return;
    float w[3] = {from.x - f.pos.x, from.y - f.pos.y, 0.0f};
    if (walk::len3(w) < 0.05f || !walk::unit(w)) { w[0] = -std::sin(f.headingRad); w[1] = std::cos(f.headingRad); }
    const float r = walk::reachOf(hx, hy, f.headingRad, w[0], w[1]) + 0.45f;
    p.x = f.pos.x + w[0] * r; p.y = f.pos.y + w[1] * r;
}
// Two can't stand in the same place: the one who is not the player makes room, on the side they come from
__declspec(noinline) static void makeRoom(std::vector<Walk::One>& who) {
    const Ped me = nat::playerPedId();
    for (int pass = 0; pass < 4; ++pass) for (size_t i = 0; i < who.size(); ++i) for (size_t j = i + 1; j < who.size(); ++j) {
        Walk::One &a = who[j].ped == me ? who[j] : who[i], &b = who[j].ped == me ? who[i] : who[j];
        float d[3] = {b.goal.x - a.goal.x, b.goal.y - a.goal.y, 0.0f};
        const float len = walk::len3(d);
        if (len >= kArm - 0.01f) continue;
        float w[3] = {b.from.x - a.goal.x, b.from.y - a.goal.y, 0.0f};
        if (len > 0.2f || walk::len3(w) < 0.1f) std::memcpy(w, d, 12);
        if (walk::len3(w) < 0.02f || !walk::unit(w)) { w[0] = std::cos(1.3f * static_cast<float>(i + j)); w[1] = std::sin(1.3f * static_cast<float>(i + j)); }
        b.goal.x = a.goal.x + w[0] * kArm; b.goal.y = a.goal.y + w[1] * kArm;
    }
}

__declspec(noinline) static void send(Walk::One& o, float left) {
    const V3 p = nat::getEntityCoords(o.ped);
    const float dx = o.goal.x - p.x, dy = o.goal.y - p.y, far0 = std::sqrt(dx * dx + dy * dy);
    if (far0 < 0.35f || !nat::taskGoStraight(o.ped, o.goal, o.face, far0 > 7.0f ? 2.0f : 1.0f, static_cast<int>(1000.0f * std::max(1.0f, left)))) {
        nat::taskAchieveHeading(o.ped, o.face, 2500);
        o.turned = true;
    }
}

// The scene is set up around people who stand (g_walkHold is on). Where does each of them have to go?
static bool upperOnly() { return g_walk.phase >= UPPER; }
__declspec(noinline) static void comeTogether() {
    g_walk = Walk{};
    const auto& actors = g_thread.actors();
    const int n = static_cast<int>(actors.size());
    const Ped me = nat::playerPedId();
    if (g_cfg.upperBodyOnly && n == 1 && actors[0].ped == me) {  // she is never taken from the game
        Walk::One o;
        o.ped = me;
        g_walk.who.push_back(o);
        g_walk.phase = UPPER;
        g_walk.mix = 0.5f;
        g_walk.t0 = skel::math::qpcSeconds();
        nat::setBlockingOfNonTemporaryEvents(me, false);
        nat::setPedKeepTask(me, false);
        logf("Upper body only: '%s'", g_thread.currentNode() ? g_thread.currentNode()->id.c_str() : "");
        return;
    }
    auto& who = g_walk.who;
    int lead = 0;
    for (int i = 0; i < n; ++i) {
        Walk::One o;
        o.ped = actors[static_cast<size_t>(i)].ped;
        o.from = nat::getEntityCoords(o.ped);
        o.face = nat::getEntityHeading(o.ped);
        if (o.ped == me) lead = i;
        nat::forgetDamage(o.ped);
        who.push_back(o);
    }
    V3 p{}, q{};
    float hp = 0.0f, hq = 0.0f;
    if (!kindOf(g_thread.furniture()) && g_cfg.walkToScene && g_thread.placeOf(lead, p, hp)) {
        // On the open ground the scene comes to the player, turned so that the other one's place lies on their side
        const V3 a = g_thread.anchorPos(), at = who[static_cast<size_t>(lead)].from;
        const float h = g_thread.anchorHeadingRad();
        float by = turnBy(hp, who[static_cast<size_t>(lead)].face);
        for (int i = 0; i < n; ++i) {
            if (i == lead || !g_thread.placeOf(i, q, hq)) continue;
            const float dx = q.x - p.x, dy = q.y - p.y, wx = who[static_cast<size_t>(i)].from.x - at.x, wy = who[static_cast<size_t>(i)].from.y - at.y;
            if (dx * dx + dy * dy > 0.0625f && wx * wx + wy * wy > 0.04f) by = turnBy(std::atan2(dy, dx), std::atan2(wy, wx));
            break;
        }
        const float c = std::cos(by), s = std::sin(by), rx = a.x - p.x, ry = a.y - p.y;
        V3 to{at.x + c * rx - s * ry, at.y + s * rx + c * ry, a.z};
        const float feet = at.z - actors[static_cast<size_t>(lead)].originZOffset;
        if (onGround(to, at.z + 0.5f, feet) && std::fabs(to.z - feet) < 0.5f) g_thread.setGround(to, h + by);
    }
    float most = 0.0f;
    for (int i = 0; i < n; ++i) {
        auto& o = who[static_cast<size_t>(i)];
        const V3 was = o.from;
        o.goal = was;
        if (!g_cfg.walkToScene || !g_thread.placeOf(i, p, hp)) continue;
        o.goal = p; o.face = hp;
        clearOf(g_thread.furniture(), was, o.goal);
    }
    if (g_cfg.walkToScene) makeRoom(who);
    for (int i = 0; i < n; ++i) {
        auto& o = who[static_cast<size_t>(i)];
        o.goal.z = o.from.z - actors[static_cast<size_t>(i)].originZOffset;
        onGround(o.goal, o.from.z + 0.6f, o.goal.z);
        const float dx = o.goal.x - o.from.x, dy = o.goal.y - o.from.y;
        most = std::max(most, std::sqrt(dx * dx + dy * dy));
    }
    g_walk.first = true;
    g_walk.phase = g_cfg.walkToScene ? COME : THERE;
    g_walk.walks = g_cfg.walkToScene;
    g_walk.t0 = skel::math::qpcSeconds();
    g_walk.goSec = most / 0.8f + 4.0f;
    if (g_walk.phase == COME) for (auto& o : who) send(o, g_walk.goSec);
    logf("Coming together: %d people, the farthest %.1f m", n, most);
}
// They stand where they should: the scene takes them from the pose they stand in
__declspec(noinline) static bool arrive() {
    const auto& actors = g_thread.actors();
    const int n = static_cast<int>(g_walk.who.size());
    static bool kept[OStimThread::kMaxActors];
    keepRoots();
    for (int i = 0; i < n && i < OStimThread::kMaxActors; ++i) {
        const Ped p = g_walk.who[static_cast<size_t>(i)].ped;
        kept[i] = g_skelMgr.keepStand(p, nat::getEntityCoords(p), nat::getEntityHeading(p), g_stand[i]);
        g_standOf[i] = kept[i] ? p : Ped{};
    }
    skel::g_walkHold.store(true, std::memory_order_release);  // until they know where they come from
    const bool ok = g_walk.first ? g_thread.resumeAt(g_thread.furniture(), true) : g_thread.resumeAt(g_walk.to);
    int from = 0;
    float most = 0.0f;
    for (int i = 0; ok && i < n && i < OStimThread::kMaxActors; ++i) {
        const Ped p = actors[static_cast<size_t>(i)].ped;
        const V3 at = nat::getEntityCoords(p);
        const float d[3] = {at.x - g_stand[i].at[0], at.y - g_stand[i].at[1], 0.0f};
        if (!kept[i] || !(p == g_standOf[i])) continue;
        most = std::max(most, walk::len3(d));
        if (walk::len3(d) < (g_walk.first ? kReach : 2.5f) && g_skelMgr.comeFrom(p, g_stand[i], at, nat::getEntityHeading(p))) ++from;
    }
    if (from) g_skelMgr.planMoves(g_cfg.enablePlannedMoves);
    g_walk.mix = from == n ? kMeet : g_walk.first ? 0.05f : kSitDown;
    if (ok) logf("Into the pose: %d of %d from standing, %.2f m at most, %.2f s", from, n, most, g_skelMgr.fadeSeconds());
    return ok;
}

// Places to stand when it is over: where they stood before, or beside what they are on
__declspec(noinline) static std::vector<OStimThread::Stand> placesToStand() {
    const auto& actors = g_thread.actors();
    std::vector<OStimThread::Stand> at;
    auto& who = g_walk.who;
    who.clear();
    for (const auto& a : actors) {
        Walk::One o;
        o.ped = a.ped;
        o.from = nat::getEntityCoords(a.ped);
        o.face = nat::getEntityHeading(a.ped);
        o.goal = o.from;
        const float dx = a.savedPos.x - o.from.x, dy = a.savedPos.y - o.from.y;
        if (dx * dx + dy * dy < kReach * kReach && g_cfg.resetPositionOnEnd) { o.goal = a.savedPos; o.face = a.savedHeading; }
        else clearOf(g_thread.furniture(), o.from, o.goal);
        who.push_back(o);
    }
    makeRoom(who);
    for (size_t i = 0; i < who.size(); ++i) {
        const float feet = actors[i].savedPos.z - actors[i].originZOffset;
        who[i].goal.z = feet;
        onGround(who[i].goal, feet + 1.4f, feet);
        at.push_back({who[i].goal, who[i].face});
    }
    return at;
}

__declspec(noinline) static void part(float sec, bool trouble) {
    const auto at = placesToStand();
    keepRoots();
    if (!g_thread.releaseForWalk(at)) { giveUp("not now"); stopActiveScene(g_cfg.redressOnEnd); return; }
    for (const auto& o : g_walk.who) { nat::clearPedTasksImmediately(o.ped, false, true); if (!trouble) nat::taskStandStill(o.ped, -1); }
    if (trouble) g_thread.letGo();
    g_walk.phase = LAST;
    g_walk.mix = sec;
    g_walk.t0 = skel::math::qpcSeconds();
}

// The player ends the scene, or it has come to its end
__declspec(noinline) static void finish() {
    if (!g_thread.isActive()) return;
    if (g_walk.phase == UPPER) { g_walk.phase = UPPER_OUT; g_walk.t0 = skel::math::qpcSeconds(); return; }
    const int n = g_thread.actorCount();
    bool can = g_walk.phase == OFF && !g_thread.isWalking() && !g_thread.isPaused() && !g_playerHiddenForScene && n <= OStimThread::kMaxActors;
    for (int i = 0; can && i < n; ++i) {
        const Ped p = g_thread.actors()[static_cast<size_t>(i)].ped;
        can = false;
        for (const Ped& s : g_standOf) can = can || s == p;
    }
    if (!can) { giveUp("ended at once"); stopActiveScene(g_cfg.redressOnEnd); return; }
    pauseSequenceForUser();
    g_walk = Walk{};
    const auto at = placesToStand();
    g_thread.leave();
    int to = 0;
    for (int i = 0; i < n; ++i) {
        const auto& a = g_thread.actors()[static_cast<size_t>(i)];
        for (int k = 0; k < OStimThread::kMaxActors; ++k) {
            if (!(g_standOf[k] == a.ped)) continue;
            const auto& w = at[static_cast<size_t>(i)];
            to += g_skelMgr.goTo(i, a.ped, g_stand[k], nat::getEntityCoords(a.ped), nat::getEntityHeading(a.ped),
                                 {w.pos.x, w.pos.y, w.pos.z + a.originZOffset}, w.headingRad);
            break;
        }
    }
    g_thread.holdPlaces();
    g_skelMgr.planMoves(g_cfg.enablePlannedMoves);
    g_walk.phase = LEAVE;
    g_walk.t0 = skel::math::qpcSeconds();
    g_walk.goSec = g_skelMgr.fadeSeconds();
    logf("Out of the pose: %d of %d get up, %.2f s", to, n, g_walk.goSec);
    if (to != n) { giveUp("no way up"); stopActiveScene(g_cfg.redressOnEnd); }
}

// ---- Trouble ----
// In a scene nobody can be hurt or touched, so a hit has to be seen coming.
__declspec(noinline) static const char* trouble(ULONGLONG nowMs) {
    static ULONGLONG at = 0;
    static int level = 0;
    struct Seen { Ped ped{}; V3 pos{}; };
    static Seen seen[24], next[24];
    static int seenN = 0;
    static bool on = false;
    const Ped me = nat::playerPedId();
    const bool now = g_thread.isActive() && g_cfg.endWhenDisturbed && g_walk.phase != LAST && !upperOnly();
    if (!now) { on = false; return nullptr; }
    if (!on) { on = true; at = nowMs; level = nat::wantedLevelOf(me); seenN = 0; return nullptr; }
    if (nowMs - at < 120ULL) return nullptr;
    const float dt = 0.001f * static_cast<float>(nowMs - at);
    at = nowMs;
    const auto& actors = g_thread.actors();
    const int l = nat::wantedLevelOf(me);
    if (l > level) return "wanted";
    level = l;  // it may go down in the meantime
    if (nat::isBeingArrested(me)) return "arrest";
    for (const auto& a : actors) if (nat::wasDamaged(a.ped)) return "hit";
    if (nat::isExplosionNear(g_thread.anchorPos(), 14.0f)) return "explosion";
    const char* why = nullptr;
    int n = 0;
    nat::forEachNearbyPed(actors[0].ped, [&](Entity e) {
        if (why || n >= 24) return;
        for (const auto& a : actors) if (a.ped == e) return;
        const V3 p = nat::getEntityCoords(e), c = nat::getEntityCoords(actors[0].ped);
        const float cx = p.x - c.x, cy = p.y - c.y, d2 = cx * cx + cy * cy;
        if (!std::isfinite(d2) || d2 > 900.0f || nat::isPedDeadOrDying(e)) return;
        if (l > 0 && d2 < 400.0f && nat::isPedACop(e)) { why = "police"; return; }
        for (const auto& a : actors) if (nat::isPedInCombatWith(e, a.ped)) { why = "attack"; return; }
        // Somebody who comes at them fast is in a car or on a bike
        for (int i = 0; i < seenN; ++i) {
            if (!(seen[i].ped == e)) continue;
            const float vx = (p.x - seen[i].pos.x) / dt, vy = (p.y - seen[i].pos.y) / dt, v2 = vx * vx + vy * vy;
            if (v2 < 25.0f || v2 > 6400.0f) break;
            for (const auto& a : actors) {
                const V3 q = nat::getEntityCoords(a.ped);
                const float rx = q.x - p.x, ry = q.y - p.y, t = (rx * vx + ry * vy) / v2, mx = rx - vx * t, my = ry - vy * t;
                if (t > 0.0f && t < 0.75f && mx * mx + my * my < 1.7f * 1.7f && std::fabs(q.z - p.z) < 2.0f) why = "car";
            }
            break;
        }
        next[n].ped = e; next[n].pos = p; ++n;
    });
    for (int i = 0; i < n; ++i) seen[i] = next[i];
    seenN = n;
    return why;
}
__declspec(noinline) static void disturbed(const char* why) {
    logf("Scene ended by the game: %s", why);
    if (g_thread.isWalking()) {  // they are the game's already
        g_thread.letGo();
        giveUp(why);
        stopActiveScene(g_cfg.redressOnEnd);
        return;
    }
    g_walk = Walk{};
    if (g_playerHiddenForScene) { stopActiveScene(g_cfg.redressOnEnd); return; }
    part(kFlinch, true);
}

static bool begin(const FurnitureSpot& to, bool hands) {
    if (!g_thread.isActive() || g_thread.isPaused() || g_playerHiddenForScene || g_walk.phase != OFF || !to.valid) return false;
    pauseSequenceForUser();
    const auto& actors = g_thread.actors();
    const FurnitureSpot from = g_thread.furniture();
    Walk w;
    w.to = to;
    const V3 a = g_thread.anchorPos();
    float d[3] = {to.pos.x - a.x, to.pos.y - a.y, 0.0f};
    const float all = walk::len3(d);
    if (!walk::unit(d)) return false;
    // Out of what they lie on, and up to the edge of where they go
    float hx = 0.0f, hy = 0.0f;
    const float out = kindOf(from) && footprint(from, hx, hy) ? walk::reachOf(hx, hy, from.headingRad, d[0], d[1]) + 0.45f : 0.0f;
    const float before = footprint(to, hx, hy) ? walk::reachOf(hx, hy, to.headingRad, d[0], d[1]) + 0.45f : 0.15f;
    float s0 = out, s1 = all - before;
    if (s1 < s0 + 0.35f) { w.walks = false; s0 = std::max(0.0f, std::min(s0, 0.5f * all)); s1 = s0; }  // side by side already
    const float right[2] = {d[1], -d[0]}, heading = std::atan2(-d[0], d[1]);
    w.ahead[0] = d[0]; w.ahead[1] = d[1];
    for (const auto& x : actors) { Walk::One o; o.ped = x.ped; w.who.push_back(o); }
    g_walk = w;
    keepRoots();
    // The two in front keep the side they are on
    auto& who = g_walk.who;
    const int n = static_cast<int>(who.size());
    const auto sideOf = [&](const Walk::One& o) { return (o.root[0] - a.x) * right[0] + (o.root[1] - a.y) * right[1]; };
    const bool swap = n >= 2 && sideOf(who[0]) > sideOf(who[1]);
    std::vector<OStimThread::Stand> at;
    for (int i = 0; i < n; ++i) {
        const int col = (i & 1) ^ (swap && i < 2 ? 1 : 0), row = i / 2;
        const float side = n == 1 || (i == n - 1 && (n & 1)) ? 0.0f : col ? kApart : -kApart, behind = 0.8f * static_cast<float>(row);
        const auto place = [&](float s) {
            V3 p{a.x + d[0] * (s - behind) + right[0] * side, a.y + d[1] * (s - behind) + right[1] * side, a.z};
            float gz = p.z;
            const float probe = nat::getEntityCoords(who[static_cast<size_t>(i)].ped).z + 0.6f;
            if (nat::getGroundZAndNormal({p.x, p.y, probe}, gz) && std::fabs(gz - a.z) < 1.6f) p.z = gz;
            return p;
        };
        auto& o = who[static_cast<size_t>(i)];
        o.from = place(s0);
        o.goal = place(s1);
        if (i < 2 && n >= 2) { o.hand = col ? -1 : 1; o.peer = 1 - i; }  // the one on the left gives the right hand
        at.push_back({o.from, heading});
    }
    g_walk.hands = hands && n >= 2 && g_walk.walks;
    if (!g_thread.releaseForWalk(at)) { giveUp("not now"); return false; }
    g_walk.phase = UP;
    g_walk.t0 = skel::math::qpcSeconds();
    g_walk.goSec = (s1 - s0) / 0.9f + 4.0f;
    for (const auto& o : who) { nat::clearPedTasksImmediately(o.ped, false, true); nat::taskStandStill(o.ped, -1); }
    logf("Walk over: %s -> %s, %.1f m, %d people, hands=%d, roots=%d", from.type.c_str(), to.type.c_str(), s1 - s0, n, g_walk.hands ? 1 : 0, who[0].hasRoot ? 1 : 0);
    return true;
}

__declspec(noinline) static void tickWalk(float dt) {
    if (g_walk.phase == OFF) return;
    if (!g_thread.isActive()) { giveUp("the scene ended"); return; }
    if (g_thread.actorCount() != static_cast<int>(g_walk.who.size())) {
        if (g_walk.first && g_walk.phase != DOWN) { giveUp("other people"); stopActiveScene(g_cfg.redressOnEnd); return; }
        if (g_thread.isWalking()) g_thread.resumeAt(g_walk.to);
        giveUp("other people");
        return;
    }
    const double now = skel::math::qpcSeconds();
    const float  t = static_cast<float>(now - g_walk.t0);
    const auto next = [&](Phase p) { g_walk.phase = p; g_walk.t0 = now; g_walk.still = 0.0f; };
    const float heading = std::atan2(-g_walk.ahead[0], g_walk.ahead[1]);
    switch (g_walk.phase) {
        case UP:
            if (t < kStandUp) break;
            if (!g_walk.walks) { next(THERE); break; }
            for (const auto& o : g_walk.who) {
                nat::clearPedTasks(o.ped, true, true);
                if (!nat::taskGoStraight(o.ped, o.goal, heading, 1.0f, static_cast<int>(g_walk.goSec * 1000.0f))) g_walk.goSec = 0.0f;
            }
            next(GO);
            break;
        case GO: {
            g_walk.handW = std::min(1.0f, g_walk.handW + dt / 0.6f);
            bool there = true;
            float far0 = 0.0f;
            for (const auto& o : g_walk.who) {
                const V3 p = nat::getEntityCoords(o.ped);
                const float dx = o.goal.x - p.x, dy = o.goal.y - p.y, dist = std::sqrt(dx * dx + dy * dy);
                const float left = dx * g_walk.ahead[0] + dy * g_walk.ahead[1];  // past it counts as there
                if (dist > 0.30f && left > 0.12f) there = false;
                far0 = std::max(far0, dist);
            }
            static float was = 0.0f;
            g_walk.still = std::fabs(far0 - was) < 0.15f * dt ? g_walk.still + dt : 0.0f;
            was = far0;
            if (there || t > g_walk.goSec || (t > 1.5f && g_walk.still > 1.2f)) {
                logf("Walk over: %s after %.1f s, %.2f m short, hands held in %u frames", there ? "there" : t > g_walk.goSec ? "too slow" : "stuck", t, far0,
                     skel::g_walkHandsHeld.exchange(0u));
                for (const auto& o : g_walk.who) nat::taskStandStill(o.ped, -1);
                next(THERE);
            }
            break;
        }
        case THERE:  // let go, come to rest
            g_walk.handW = std::max(0.0f, g_walk.handW - dt / 0.3f);
            if (t < (g_walk.walks || g_walk.first ? 0.45f : 0.0f)) break;
            if (!arrive()) { skel::g_walkHold.store(false); giveUp("nothing to do there"); stopActiveScene(g_cfg.redressOnEnd); return; }
            next(DOWN);
            g_viewDirty = true;
            break;
        case DOWN:
            if (t >= g_walk.mix) giveUp(g_walk.first ? "in the scene" : "sat down");
            break;
        case COME: {
            bool all = true;
            float far0 = 0.0f, sum = 0.0f;
            for (auto& o : g_walk.who) {
                const V3 p = nat::getEntityCoords(o.ped);
                const float dx = o.goal.x - p.x, dy = o.goal.y - p.y, dist = std::sqrt(dx * dx + dy * dy), off = std::fabs(turnBy(nat::getEntityHeading(o.ped), o.face));
                sum += dist + 0.2f * off;
                far0 = std::max(far0, dist);
                if (o.arrived) continue;
                if (dist < 0.40f && off < 0.30f) { o.arrived = true; nat::taskStandStill(o.ped, -1); continue; }
                all = false;
                if (dist < 0.40f && !o.turned) { o.turned = true; nat::taskAchieveHeading(o.ped, o.face, 2500); }
            }
            static float was = 0.0f;
            g_walk.still = std::fabs(sum - was) < 0.12f * dt ? g_walk.still + dt : 0.0f;
            was = sum;
            const bool late = t > g_walk.goSec, stuck = t > 2.5f && g_walk.still > 1.5f;
            if (stuck && !g_walk.again && !all && !late) {  // getting up from a seat takes its time; ask once more
                g_walk.again = true;
                g_walk.still = 0.0f;
                for (auto& o : g_walk.who) if (!o.arrived) { o.turned = false; send(o, g_walk.goSec - t); }
                break;
            }
            if (!all && !late && !stuck) break;
            logf("Coming together: %s after %.1f s, %.2f m short", all ? "all there" : late ? "too slow" : "stuck", t, far0);
            for (const auto& o : g_walk.who) if (!o.arrived) nat::taskStandStill(o.ped, -1);
            next(THERE);
            break;
        }
        case LEAVE:
            if (t >= g_walk.goSec) part(kPart, false);
            break;
        case UPPER_OUT:
            if (t < g_walk.mix) break;
            g_thread.keepTasks();
            giveUp("she never stopped walking");
            stopActiveScene(g_cfg.redressOnEnd);
            break;
        case LAST:
            if (t < g_walk.mix) break;
            giveUp("on their feet");
            stopActiveScene(g_cfg.redressOnEnd);
            break;
        default: break;
    }
}

// After the scene's own tick: the entities are where they will be drawn
static void tick(ULONGLONG nowMs, float dt) {
    const int ask = menu_link::g_goThere.exchange(-1);
    const bool wasWalking = g_walk.phase != OFF;
    tickLook(nowMs, dt, wasWalking);
    if (ask >= 0 && g_look.held && g_look.at >= 0) {
        if (g_thread.isActive()) begin(g_look.now, ask > 0);
        else {
            const bool same = g_hasSelectedFurniture && sameSpot(g_selectedFurniture, g_look.now);
            g_hasSelectedFurniture = !same;
            g_selectedFurniture = same ? FurnitureSpot{} : g_look.now;
            g_viewDirty = true;
        }
    }
    static bool inScene = false;
    if (inScene && !g_thread.isActive() && menu_link::hosted()) {  // it was chosen for that scene
        g_hasSelectedFurniture = false;
        g_selectedFurniture = FurnitureSpot{};
    }
    inScene = g_thread.isActive();
    if (const char* why = trouble(nowMs)) disturbed(why);
    else if (g_thread.isActive() && g_thread.wantsEnd() && !g_thread.isLeaving() && g_walk.phase == OFF) finish();
    tickWalk(dt);
    if (g_thread.isActive()) publish(skel::math::qpcSeconds());
    else if (wasWalking) skel::SkeletonManager::clearWalk();
    skel::g_walkHold.store(false, std::memory_order_release);
    int say = g_look.held ? OML_LOOK_HELD : 0;
    if (g_look.held && g_look.at >= 0) {
        say |= kindOf(g_look.now);
        if (g_thread.isActive() && g_thread.actorCount() >= 2) say |= OML_LOOK_PAIR;
        if (!g_thread.isActive() && g_hasSelectedFurniture && sameSpot(g_selectedFurniture, g_look.now)) say |= OML_LOOK_CHOSEN;
    }
    if (g_walk.phase != OFF && g_walk.phase != UPPER) say |= OML_LOOK_WALKING;
    menu_link::g_look.store(say, std::memory_order_relaxed);
}

}  // namespace walk_over
