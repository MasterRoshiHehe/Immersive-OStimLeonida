// Moving from one clip to the next: dead blending. (Fork: immersive-ostim.)
// At a switch the pose and its speed are kept. The old movement then runs on, dying out, while the new clip fades in, so
// nothing stops or jumps, also when the next switch comes in the middle of a fade. Every bone turns against the bone it
// hangs on, so knees and elbows stay on their hinge between two poses that keep to it.
//
// After Daniel Holden, "Dead Blending", theorangeduck.com/page/dead-blending, and github.com/orangeduck/Spring-It-On,
// deadblending.c: Copyright (c) 2021 Daniel Holden, MIT License (see NOTICE.md). Written anew for quaternions.
#pragma once
#include "oanim.h"

namespace ostim::blend {

constexpr float kHalfLife = 0.11f;  // seconds in which the old movement loses half its speed
constexpr float kMaxTurn  = 9.0f;   // rad/s, m/s: faster is a jump inside a clip, not a movement
constexpr float kMaxMove  = 3.0f;
constexpr float kShort    = 0.35f, kLong = 1.2f;  // seconds; how long a fade takes goes by how far the body has to move

// 0..1 with no jerk at either end
inline float ease(float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * x * (x * (x * 6.0f - 15.0f) + 10.0f);
}
inline float seconds(float metres) { return std::clamp(0.30f + 0.75f * metres, kShort, kLong); }

inline float g_lastFade = 0.25f;  // of the scene's latest switch; script fiber only

inline void mul(const float a[4], const float b[4], float o[4]) {
    const float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    const float y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    const float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    const float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    o[0] = x; o[1] = y; o[2] = z; o[3] = w;
}
inline void invMul(const float a[4], const float b[4], float o[4]) {
    const float c[4] = {-a[0], -a[1], -a[2], a[3]};
    mul(c, b, o);
}
inline float dot(const float a[4], const float b[4]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]; }
inline void toQuat(const float v[3], float k, float o[4]) {
    const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    const float s = l > 1e-6f ? std::sin(0.5f * l * k) / l : 0.0f;
    o[0] = v[0] * s; o[1] = v[1] * s; o[2] = v[2] * s;
    o[3] = l > 1e-6f ? std::cos(0.5f * l * k) : 1.0f;
}
// Turn per second that leads from a to b in dt
inline void spin(const float a[4], const float b[4], float dt, float o[3]) {
    const float ai[4] = {-a[0], -a[1], -a[2], a[3]};
    float d[4];
    mul(b, ai, d);
    const float g = d[3] < 0.0f ? -1.0f : 1.0f;
    const float s = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    const float ang = 2.0f * std::atan2(s, g * d[3]);
    const float k = s > 1e-7f ? g * std::min(ang / dt, kMaxTurn) / s : 0.0f;
    for (int i = 0; i < 3; ++i) o[i] = std::isfinite(d[i] * k) ? d[i] * k : 0.0f;
}
// Slerp that keeps the side it is given: with the shortest way chosen anew each frame, a half turn could flip halfway.
inline void slerpSide(const float a[4], const float b[4], float side, float t, float o[4]) {
    const float b2[4] = {b[0] * side, b[1] * side, b[2] * side, b[3] * side};
    const float d = std::clamp(dot(a, b2), -1.0f, 1.0f);
    float ka = 1.0f - t, kb = t;
    if (std::fabs(d) < 0.9995f) {
        const float th = std::acos(d), s = std::sin(th);
        ka = std::sin((1.0f - t) * th) / s;
        kb = std::sin(t * th) / s;
    } else if (d < 0.0f) {  // a full turn apart: the same pose
        kb = -kb;
    }
    for (int i = 0; i < 4; ++i) o[i] = ka * a[i] + kb * b2[i];
    qmath::normalize(o);
}

// The slot a slot hangs on; -1 = none
inline int parentOf(int s) {
    static constexpr int8_t kBody[22] = {-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 3, 10, 11, 12, 0, 14, 15, 16, 0, 18, 19, 20};
    if (s < 22) return kBody[s];
    if (s <= 51) {
        const int f = s < 37 ? s - 22 : s - 37;
        return f % 3 != 0 ? s - 1 : s < 37 ? SLOT_L_HAND : SLOT_R_HAND;
    }
    return s < 54 ? SLOT_SPINE2 : SLOT_PELVIS;
}

// Where a character's space lies in the scene: the entity turns on the spot around piv, then moves by off; the stage
// itself may be turned and moved as a whole.
struct Frame {
    float piv[2] = {}, off[3] = {}, yaw = 0.0f, stage[3] = {}, stageYaw = 0.0f;
    static void turn(float yaw, float& x, float& y) {
        const float c = std::cos(yaw), s = std::sin(yaw), nx = c * x - s * y;
        y = s * x + c * y; x = nx;
    }
    void toScene(const float p[3], float o[3]) const {
        float x = p[0] - piv[0], y = p[1] - piv[1];
        turn(yaw, x, y);
        x += piv[0] + off[0]; y += piv[1] + off[1];
        turn(stageYaw, x, y);
        o[0] = x + stage[0]; o[1] = y + stage[1]; o[2] = p[2] + off[2] + stage[2];
    }
    void fromScene(const float p[3], float o[3]) const {
        float x = p[0] - stage[0], y = p[1] - stage[1];
        turn(-stageYaw, x, y);
        x -= piv[0] + off[0]; y -= piv[1] + off[1];
        turn(-yaw, x, y);
        o[0] = x + piv[0]; o[1] = y + piv[1]; o[2] = p[2] - off[2] - stage[2];
    }
};

// What is kept of the old movement. Bones are held against their parent.
struct Source {
    float   root[3], rootVel[3], rootQ[4], rootSpin[3], rootTo[4];
    float   q[SLOT_COUNT][4], spinQ[SLOT_COUNT][3], to[SLOT_COUNT][4];  // to: the new clip's bone at the switch
    uint8_t has[SLOT_COUNT];
    bool    spine0;
    float   slide[3];       // of the spine against the pelvis
    Frame   frame;
    float   pelv[3];        // the pelvis in the character's space at the switch, in metres
    float   worldScale;     // of root
};
inline Source* freshSource() {  // written once before it is published; far more of them than fades that can still be read
    static Source pool[64];
    static int    next = 0;
    return &pool[next++ & 63];
}

// Turns p's bones from character space to their parent's, in place (the pose thread's stack is small). Slots a clip
// leaves out follow their parent.
template <typename PoseT>
inline void toLocal(PoseT& p) {
    for (int i = static_cast<int>(PoseT::kSlotCount) - 1; i >= 0; --i) {
        int up = parentOf(i);
        while (up >= 0 && !p.hasSlot[up]) up = parentOf(up);
        const float* w  = up >= 0 ? p.qDelta[up] : p.rootRotDelta;
        const bool  top = parentOf(i) < 0;
        float q[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        if (top)               std::memcpy(q, p.hasSlot[i] ? p.qDelta[i] : p.rootRotDelta, 16);
        else if (p.hasSlot[i]) invMul(w, p.qDelta[i], q);
        qmath::normalize(q);
        std::memcpy(p.qDelta[i], q, 16);
    }
}
// And back
template <typename PoseT>
inline void toWorld(PoseT& p) {
    for (uint32_t i = 0; i < PoseT::kSlotCount; ++i) {
        const int pa = parentOf(static_cast<int>(i));
        if (pa < 0) continue;
        float q[4];
        mul(p.qDelta[pa], p.qDelta[i], q);
        qmath::normalize(q);
        std::memcpy(p.qDelta[i], q, 16);
    }
    const float id[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    for (uint32_t i = 0; i < PoseT::kSlotCount; ++i) if (!p.hasSlot[i]) std::memcpy(p.qDelta[i], id, 16);
}

// now: the pose on the screen; before: the same dt earlier; to: the new clip's first pose. Leaves them in local space.
inline void keep(SampledPose& now, SampledPose& before, float dt, SampledPose& to, Source& s) {
    toLocal(now);
    toLocal(before);
    toLocal(to);
    std::memcpy(s.to, to.qDelta, sizeof(s.to));
    float v2 = 0.0f;
    for (int k = 0; k < 3; ++k) {
        s.root[k]    = now.rootPos[k];
        s.rootVel[k] = (now.rootPos[k] - before.rootPos[k]) / dt;
        v2 += s.rootVel[k] * s.rootVel[k];
    }
    const float slow = v2 > kMaxMove * kMaxMove ? kMaxMove / std::sqrt(v2) : 1.0f;
    for (float& v : s.rootVel) v = std::isfinite(v) ? v * slow : 0.0f;
    std::memcpy(s.rootQ, now.rootRotDelta, 16);
    std::memcpy(s.rootTo, to.rootRotDelta, 16);
    spin(before.rootRotDelta, now.rootRotDelta, dt, s.rootSpin);
    for (uint32_t i = 0; i < SLOT_COUNT; ++i) {
        std::memcpy(s.q[i], now.qDelta[i], 16);
        spin(before.qDelta[i], now.qDelta[i], dt, s.spinQ[i]);
        if (i == 8 || i == 12 || i == 15 || i == 19)  // elbows and knees: run on less, or they pass straight
            for (float& v : s.spinQ[i]) v *= 0.35f;
        s.has[i] = now.hasSlot[i];
    }
}

// The old movement t seconds after the switch, its bones against their parents. frame / worldScale: the character's now.
template <typename PoseT>
inline void runOn(const Source& s, float t, const Frame& frame, float worldScale, PoseT& out, float turned[4]) {
    constexpr float kLambda = 0.6931472f / kHalfLife;
    const float     k = (1.0f - std::exp(-kLambda * std::max(0.0f, t))) / kLambda;
    // The scene may have put the character elsewhere: stay where it was on the screen
    static constexpr float kUp[3] = {0.0f, 0.0f, 1.0f};
    toQuat(kUp, s.frame.yaw + s.frame.stageYaw - frame.yaw - frame.stageYaw, turned);
    float scene[3], here[3];
    s.frame.toScene(s.pelv, scene);
    frame.fromScene(scene, here);
    float vel[3] = {s.rootVel[0], s.rootVel[1], s.rootVel[2]};
    Frame::turn(s.frame.yaw + s.frame.stageYaw - frame.yaw - frame.stageYaw, vel[0], vel[1]);
    for (int i = 0; i < 3; ++i) {
        const float moved = std::isfinite(here[i]) ? (here[i] - s.pelv[i]) / std::max(0.25f, worldScale) : 0.0f;
        out.rootPos[i] = s.root[i] + moved + vel[i] * k;
    }
    float d[4], q[4];
    toQuat(s.rootSpin, k, d);
    mul(d, s.rootQ, q);
    mul(turned, q, out.rootRotDelta);
    for (uint32_t i = 0; i < PoseT::kSlotCount; ++i) {
        toQuat(s.spinQ[i], k, d);
        mul(d, s.q[i], out.qDelta[i]);
        if (parentOf(static_cast<int>(i)) < 0) { mul(turned, out.qDelta[i], q); std::memcpy(out.qDelta[i], q, 16); }
        out.hasSlot[i] = s.has[i];
    }
}

// Only the old movement
template <typename PoseT>
inline void source(const Source& s, float t, const Frame& frame, float worldScale, PoseT& out) {
    float turned[4];
    runOn(s, t, frame, worldScale, out, turned);
    toWorld(out);
}

// pose: the new clip's pose in, the mixture out. each(slot): 0 = all old, 1 = all new; slot -1 is the root
template <typename PoseT, typename Each>
inline void mixEach(const Source& s, float t, const Frame& frame, float worldScale, Each&& each, PoseT& pose) {
    PoseT old{};
    float turned[4], first[4];
    runOn(s, t, frame, worldScale, old, turned);
    toLocal(pose);
    float a = each(-1);
    for (int k = 0; k < 3; ++k) pose.rootPos[k] = old.rootPos[k] + a * (pose.rootPos[k] - old.rootPos[k]);
    // Which way round is settled by the two poses at the switch, once for the whole fade
    const auto blendOne = [&](const float was[4], const float sw[4], const float sw2[4], const float now[4], bool top, float o[4]) {
        const float* w0 = sw;
        if (top) { mul(turned, sw, first); w0 = first; }
        float side = dot(w0, sw2) < 0.0f ? -1.0f : 1.0f;
        if (dot(sw2, now) < 0.0f) side = -side;   // the clip's own sign may change on its way
        slerpSide(was, now, side, a, o);
    };
    float q[4];
    blendOne(old.rootRotDelta, s.rootQ, s.rootTo, pose.rootRotDelta, true, q);
    std::memcpy(pose.rootRotDelta, q, 16);
    for (uint32_t i = 0; i < PoseT::kSlotCount; ++i) {
        a = each(static_cast<int>(i));
        blendOne(old.qDelta[i], s.q[i], s.to[i], pose.qDelta[i], parentOf(static_cast<int>(i)) < 0, q);
        std::memcpy(pose.qDelta[i], q, 16);
        pose.hasSlot[i] = pose.hasSlot[i] | s.has[i];
    }
    toWorld(pose);
}
template <typename PoseT>
inline void mix(const Source& s, float t, const Frame& frame, float worldScale, float a, PoseT& pose) {
    mixEach(s, t, frame, worldScale, [a](int) { return a; }, pose);
}

}  // namespace ostim::blend
