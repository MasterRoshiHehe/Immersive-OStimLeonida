// src/walk_pose.h - the pose thread's part of standing up, walking hand in hand, sitting down and turning the head.
// Added by the Immersive OStim fork. Included in the middle of skeleton_engine.h, in ostim::skel.
//
// Standing up and sitting down mix the scene's pose with the game's own, which is in the skeleton before ours is
// written. In between the game animates alone; only the arms that hold hands are ours.

enum { WALK_NONE = 0, WALK_IN, WALK_OUT, WALK_GAME, WALK_UPPER, WALK_UPPER_OUT };  // UPPER: the game walks, only the upper body is the scene's
inline bool upperMode(int mode) { return mode == WALK_UPPER || mode == WALK_UPPER_OUT; }
inline bool lowerSlot(int s) { return s == SLOT_PELVIS || (s >= SLOT_L_THIGH && s <= SLOT_R_TOE0) || s > 53; }
struct WalkPod {
    uintptr_t skel = 0;
    int       mode = WALK_NONE;
    double    t0 = 0.0;
    float     dur = 1.0f;
    int       hasRoot = 0;                              // rootT / rootQ: where the body was, in the entity's space now
    float     rootT[3] = {}, rootQ[4] = {0, 0, 0, 1};
    int       hand = 0, peer = -1;                      // the hand that is held: -1 left, 1 right
    float     handW = 0.0f, ahead[2] = {0, 1};          // the way they walk
    float     look[3] = {0, 1, 0}, lookW = 0.0f;        // in the entity's space
};
struct WalkBox { std::atomic<uint32_t> seq{0}; WalkPod pod; };
inline WalkBox g_walkBox[kMaxActors];
inline std::atomic<bool> g_walkHold{false};  // a scene is being set up around people who stand: nothing of it is drawn yet
struct WalkArm { std::atomic<double> at{0.0}; std::atomic<float> s[3], swing[3], reach{0.0f}; };
inline WalkArm g_walkArm[kMaxActors];
inline std::atomic<uint32_t> g_walkHandsHeld{0};

inline void setWalkPod(int i, const WalkPod& p) {  // script fiber only
    if (i < 0 || i >= kMaxActors) return;
    WalkBox& b = g_walkBox[i];
    const uint32_t s = b.seq.load(std::memory_order_relaxed);
    b.seq.store(s + 1u, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    b.pod = p;
    b.seq.store(s + 2u, std::memory_order_release);
}
inline int getWalkPod(uintptr_t skel, WalkPod& o) {
    for (int i = 0; i < kMaxActors; ++i) {
        const WalkBox& b = g_walkBox[i];
        for (int k = 0; k < 4; ++k) {
            const uint32_t s = b.seq.load(std::memory_order_acquire);
            if (s & 1u) continue;
            if (b.pod.skel != skel) break;
            o = b.pod;
            std::atomic_thread_fence(std::memory_order_acquire);
            if (b.seq.load(std::memory_order_relaxed) == s && o.skel == skel) return i;
        }
    }
    o = WalkPod{};
    return -1;
}
// 0 = all the game's, 1 = all the scene's
inline float walkWeight(const WalkPod& p, double nowSec) {
    const float x = blend::ease(static_cast<float>(nowSec - p.t0) / std::max(0.05f, p.dur));
    return p.mode == WALK_GAME ? 0.0f : p.mode == WALK_OUT || p.mode == WALK_UPPER_OUT ? 1.0f - x
         : p.mode == WALK_IN || p.mode == WALK_UPPER ? x : 1.0f;
}

inline float g_walkGame[kMaxActors][kMaxMappedBones + 3][7];  // the game's pose, kept while ours is written over it

inline float* walkSlot(uintptr_t buf, int slot) { return reinterpret_cast<float*>(buf + static_cast<size_t>(slot) * 48); }

__declspec(noinline) inline void walkKeepGame(const ActorPoseSlot& a, int idx, uintptr_t buf, int n) {
    const int three[3] = {a.rootSlot, a.spineRootSlot, a.pelvisSlot};
    for (int i = 0; i < 3; ++i) if (three[i] >= 0 && three[i] < n) std::memcpy(g_walkGame[idx][kMaxMappedBones + i], walkSlot(buf, three[i]), 28);
    for (int i = 0; i < a.boneCount; ++i) if (a.bones[i].slotIdx >= 0 && a.bones[i].slotIdx < n) std::memcpy(g_walkGame[idx][i], walkSlot(buf, a.bones[i].slotIdx), 28);
}

inline void walkWrite(uintptr_t frame, uintptr_t map, int bone, int total, bool sync, ActorFrameSync* fs, const float* q, const float* t) {
    if (!sync || bone < 0) return;
    int wq = 0, wt = 0;
    uint16_t sq = 0, st = 0;
    guardedWriteFrameBone(frame, map, bone, total, 0, q, t, &wq, &wt, &sq, &st);
    if (fs && wq) fs->pushOverride(sq, true, q);
    if (fs && wt) fs->pushOverride(st, false, t);
}

// Ours is in buf, the game's is kept: mix them. w = how much of ours
__declspec(noinline) inline void walkMix(const ActorPoseSlot& a, int idx, const WalkPod& p, float w, uintptr_t buf, int n,
                                         bool sync, uintptr_t frame, uintptr_t map, ActorFrameSync* fs) {
    float q[4];
    const auto& game = g_walkGame[idx];
    const bool upper = upperMode(p.mode);
    if (!upper && a.rootSlot >= 0 && a.rootSlot < n) {
        float* r = walkSlot(buf, a.rootSlot);
        const float* g = game[kMaxMappedBones];
        // getting up starts where the body was in the scene, sitting down where it stood
        const float* fromT = p.hasRoot && p.mode == WALK_IN ? p.rootT : g;
        const float* fromQ = p.hasRoot && p.mode == WALK_IN ? p.rootQ : g;
        const float* toT   = p.hasRoot && p.mode == WALK_OUT ? p.rootT : r + 4;
        const float* toQ   = p.hasRoot && p.mode == WALK_OUT ? p.rootQ : r;
        const float* gT    = fromT == g ? g + 4 : fromT;
        walk::mixQ(fromQ, toQ, w, q);
        float t[3];
        for (int k = 0; k < 3; ++k) t[k] = gT[k] + w * (toT[k] - gT[k]);
        std::memcpy(r, q, 16);
        std::memcpy(r + 4, t, 12);
        if (fs) { std::memcpy(fs->rootQ, r, 16); std::memcpy(fs->rootT, r + 4, 12); }
        walkWrite(frame, map, a.rootBoneIdx, a.totalBones, sync, fs, r, r + 4);
    }
    if (!upper && a.spineRootSlot >= 0 && a.spineRootSlot < n) {
        float* r = walkSlot(buf, a.spineRootSlot);
        const float* g = game[kMaxMappedBones + 1];
        walk::mixQ(g, r, w, q);
        std::memcpy(r, q, 16);
        for (int k = 4; k < 7; ++k) r[k] = g[k] + w * (r[k] - g[k]);
        if (fs) { std::memcpy(fs->spineRootQ, r, 16); std::memcpy(fs->spineRootT, r + 4, 12); }
        walkWrite(frame, map, a.spineRootBoneIdx, a.totalBones, sync, fs, r, r + 4);
    }
    if (!upper && a.pelvisSlot >= 0 && a.pelvisSlot < n) {
        float* r = walkSlot(buf, a.pelvisSlot);
        const float* g = game[kMaxMappedBones + 2];
        for (int k = 4; k < 7; ++k) r[k] = g[k] + w * (r[k] - g[k]);
        if (fs) std::memcpy(fs->pelvisT, r + 4, 12);
        walkWrite(frame, map, a.pelvisBoneIdx, a.totalBones, sync, fs, nullptr, r + 4);
    }
    int at = 0;  // fs lists the written bones in the same order
    for (int i = 0; i < a.boneCount; ++i) {
        const MappedBoneEntry& e = a.bones[i];
        if (e.slotIdx < 0 || e.slotIdx >= n || (upper && lowerSlot(e.oanimSlotA))) continue;
        float* r = walkSlot(buf, e.slotIdx);
        walk::mixQ(game[i], r, w, q);
        std::memcpy(r, q, 16);
        if (fs && at < fs->boneCount && fs->boneIdx[at] == e.boneIdx) std::memcpy(fs->boneQ[at++], q, 16);
        walkWrite(frame, map, e.boneIdx, a.totalBones, sync, fs, q, nullptr);
    }
}

inline const MappedBoneEntry* walkBone(const ActorPoseSlot& a, int slot, int n) {
    for (int i = 0; i < a.boneCount; ++i) {
        const MappedBoneEntry& e = a.bones[i];
        if (e.oanimSlotA == slot && e.oanimSlotB == slot && e.slotIdx >= 0 && e.slotIdx < n) return &e;
    }
    return nullptr;
}

// extra: the turn (in the world) that the bone's parent has got already; more: the bone's own on top of it
inline void walkTurn(uintptr_t skel, uintptr_t buf, const MappedBoneEntry& e, const float extra[4], const float more[4],
                     uintptr_t frame, uintptr_t map, int total, bool sync) {
    float p[4], par[4], inv[4], a[4], b[4], q[4];
    if (!guardedWorldRot(skel, e.parentBoneIdx, p)) return;
    blend::mul(extra, p, par);
    inv[0] = -par[0]; inv[1] = -par[1]; inv[2] = -par[2]; inv[3] = par[3];
    float* r = walkSlot(buf, e.slotIdx);
    blend::mul(par, r, a);
    blend::mul(more, a, b);
    blend::mul(inv, b, q);
    qmath::normalize(q);
    if (!std::isfinite(q[0] + q[1] + q[2] + q[3])) return;
    std::memcpy(r, q, 16);
    walkWrite(frame, map, e.boneIdx, total, sync, nullptr, q, nullptr);
}

// The game's pose is in buf. Leads the hand to the other one's.
__declspec(noinline) inline void walkHoldHand(const ActorPoseSlot& a, const WalkPod& p, int me, double nowSec, uintptr_t skel,
                                              uintptr_t buf, int n, bool sync, uintptr_t frame, uintptr_t map) {
    if (!p.hand || me < 0) return;
    const bool right = p.hand > 0;
    const int  first = right ? SLOT_R_UPPERARM : SLOT_L_UPPERARM, thumb = right ? SLOT_R_THUMB0 : SLOT_L_THUMB0;
    const MappedBoneEntry* U = walkBone(a, first, n);
    const MappedBoneEntry* F = walkBone(a, first + 1, n);
    const MappedBoneEntry* H = walkBone(a, first + 2, n);
    if (!U || !F || !H) return;
    guardedSkelUpdate(skel);  // the bones' places from the pose the game has just written
    float s[3], e[3], w[3];
    if (!guardedWorldPos(skel, U->boneIdx, s) || !guardedWorldPos(skel, F->boneIdx, e) || !guardedWorldPos(skel, H->boneIdx, w)) return;
    const float se[3] = {e[0] - s[0], e[1] - s[1], e[2] - s[2]}, ew[3] = {w[0] - e[0], w[1] - e[1], w[2] - e[2]};
    WalkArm& mine = g_walkArm[me];
    for (int k = 0; k < 3; ++k) { mine.s[k].store(s[k]); mine.swing[k].store(w[k] - s[k]); }
    mine.reach.store(walk::len3(se) + walk::len3(ew));
    mine.at.store(nowSec);
    if (p.handW <= 0.001f || p.peer < 0 || p.peer >= kMaxActors || p.peer == me) return;
    const WalkArm& other = g_walkArm[p.peer];
    if (nowSec - other.at.load() > 0.2) return;
    const float s2[3] = {other.s[0].load(), other.s[1].load(), other.s[2].load()};
    const float swing[3] = {0.5f * (w[0] - s[0] + other.swing[0].load()), 0.5f * (w[1] - s[1] + other.swing[1].load()), 0.0f};
    float to[3], ease = 0.0f;
    if (!walk::meet(s, s2, std::min(mine.reach.load(), other.reach.load()), swing, to, ease)) return;
    const float W = ease * std::clamp(p.handW, 0.0f, 1.0f);
    // One palm looks back, the other ahead: the hands lie one before the other
    const float ahead[3] = {p.ahead[0], p.ahead[1], 0.0f}, back[3] = {-p.ahead[0], -p.ahead[1], 0.0f};
    const float side = right ? 1.0f : -1.0f;
    for (int k = 0; k < 3; ++k) to[k] += ahead[k] * 0.02f * side;
    to[2] += 0.07f;  // the palm is that much below the wrist
    float q1[4], q2[4], both[4];
    static constexpr float kId[4] = {0, 0, 0, 1};
    walk::arm(s, e, w, to, back, q1, q2);
    walk::mixQ(kId, q1, W, both); std::memcpy(q1, both, 16);
    walk::mixQ(kId, q2, W, both); std::memcpy(q2, both, 16);
    blend::mul(q2, q1, both);

    // Which way the palm looks and the fingers point after that
    float ix[3], pk[3], md[3], u[3], palm[3], fa[3];
    const MappedBoneEntry* I = walkBone(a, thumb + 3, n);
    const MappedBoneEntry* M = walkBone(a, thumb + 6, n);
    const MappedBoneEntry* P = walkBone(a, thumb + 12, n);
    const bool fingers = I && M && P && guardedWorldPos(skel, I->boneIdx, ix) && guardedWorldPos(skel, M->boneIdx, md) && guardedWorldPos(skel, P->boneIdx, pk);
    float rollArm[4] = {0, 0, 0, 1}, rollHand[4] = {0, 0, 0, 1};
    bool known = false;
    if (fingers) {
        for (int k = 0; k < 3; ++k) { ix[k] -= w[k]; pk[k] -= w[k]; u[k] = md[k] - w[k]; }
        walk::cross3(ix, pk, palm);
        for (float& v : palm) v *= side;
        known = walk::unit(u) && walk::unit(palm);
    }
    if (known) {
        walk::rot(both, u, u);
        walk::rot(both, palm, palm);
        const float* want = right ? back : ahead;
        float d[3], k = walk::dot3(want, u), c[3];
        for (int i = 0; i < 3; ++i) d[i] = want[i] - u[i] * k;
        if (walk::unit(d)) {
            walk::cross3(palm, d, c);
            const float ang = std::clamp(std::atan2(walk::dot3(c, u), walk::dot3(palm, d)), -1.9f, 1.9f) * W;
            walk::rot(both, ew, fa);
            if (walk::unit(fa)) walk::about(fa, ang * 0.6f, rollArm);
            walk::about(u, ang * 0.4f, rollHand);
        }
    }
    float fore[4], hand[4], tmp[4];
    walkTurn(skel, buf, *U, kId, q1, frame, map, a.totalBones, sync);
    blend::mul(rollArm, q2, fore);
    walkTurn(skel, buf, *F, q1, fore, frame, map, a.totalBones, sync);
    blend::mul(fore, q1, tmp);                       // what the hand's parent has turned by
    walkTurn(skel, buf, *H, tmp, rollHand, frame, map, a.totalBones, sync);
    blend::mul(rollHand, tmp, hand);
    if (known) {  // close the fingers
        float after[4], axis[3], b[4];
        blend::mul(rollHand, rollArm, after);
        walk::rot(after, u, u);
        walk::rot(after, palm, palm);
        walk::cross3(u, palm, axis);
        if (walk::unit(axis)) {
            static constexpr float kCurl[3] = {0.45f, 0.55f, 0.35f};
            for (int f = 1; f < 5; ++f) {
                float got[4];
                std::memcpy(got, hand, 16);
                for (int j = 0; j < 3; ++j) {
                    const MappedBoneEntry* J = walkBone(a, thumb + f * 3 + j, n);
                    if (!J) break;
                    walk::about(axis, kCurl[j] * W, b);
                    walkTurn(skel, buf, *J, got, b, frame, map, a.totalBones, sync);
                    blend::mul(b, got, tmp);
                    std::memcpy(got, tmp, 16);
                }
            }
        }
    }
    guardedSkelUpdate(skel);
    g_walkHandsHeld.fetch_add(1u, std::memory_order_relaxed);
}

// True: the game has this body, nothing of the scene is to be written
inline bool walkGameOnly(const ActorPoseSlot& a, int idx, uintptr_t skel, uintptr_t buf, int n, uintptr_t frame, uintptr_t map) {
    WalkPod p;
    int me = getWalkPod(skel, p);
    if (g_walkHold.load(std::memory_order_acquire)) { p = WalkPod{}; p.mode = WALK_GAME; me = idx; }
    if (me < 0 || p.mode == WALK_NONE || n != a.posedSlots) return false;
    const double now = math::qpcSeconds();
    if (walkWeight(p, now) > 0.001f) return false;
    if (p.mode == WALK_IN) return false;
    if (idx >= 0 && idx < kMaxActors) {  // nothing of the scene's last frame for hair and cloth either
        ActorFrameSync& fs = g_frameSync[idx];
        const uint32_t s = fs.seq.load(std::memory_order_relaxed);
        fs.seq.store((s + 1u) | 1u, std::memory_order_release);
        fs.rootBoneIdx = fs.spineRootBoneIdx = fs.pelvisBoneIdx = -1;
        fs.boneCount = 0;
        fs.clearOverrides();
        const uint32_t s2 = fs.seq.load(std::memory_order_relaxed);
        fs.seq.store((s2 + 1u) & ~1u, std::memory_order_release);
    }
    const bool sync = !diag::off(diag::kFrame) && frame > 0x10000 && map > 0x10000 && (frame & 15u) == 0 && a.totalBones > 0;
    walkHoldHand(a, p, me, now, skel, buf, n, sync, frame, map);
    return true;
}
