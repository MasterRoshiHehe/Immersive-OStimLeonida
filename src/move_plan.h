// src/move_plan.h - Planned moves between two poses, on top of the dead blending in pose_blend.h.
// Added by the Immersive OStim fork. No game in it.
//
// The bare blend moves every joint at once: hands and feet slide, and arms go through whoever is in the way. Here a
// switch is thought through once, when it begins: the hips lead, a hand or foot that rests on something stays there
// while the body moves, then lifts, travels round the bodies and settles, one after the other. The result is kept as
// corrections to the blend at 33 moments, nothing at the first and the last, so the pose thread only looks them up and
// bends two joints per limb.
//
// "Scene" below is the space all characters of a scene share, in metres.
#pragma once
#include "walk_math.h"

namespace ostim::plan {

constexpr int kKnots = 33, kLimbs = 4, kJoints = 22, kMaxPeople = 8;
constexpr float kLongest = 2.4f, kJolt = 70.0f;  // seconds; m/s^2
struct Limb { int8_t top, mid, end; };
constexpr Limb kLimb[kLimbs] = {{SLOT_L_UPPERARM, SLOT_L_FOREARM, SLOT_L_HAND}, {SLOT_R_UPPERARM, SLOT_R_FOREARM, SLOT_R_HAND},
                                {SLOT_L_THIGH, SLOT_L_CALF, SLOT_L_FOOT}, {SLOT_R_THIGH, SLOT_R_CALF, SLOT_R_FOOT}};

struct Plan {                          // in the character's own space, unscaled
    float dur = 0.0f;
    bool  shifts = false, moves[kLimbs] = {};
    float root[kKnots][3];
    float turn[kLimbs][3][kKnots][4];  // of upper arm, forearm, hand / thigh, calf, foot in front of the blend's
    float from[kLimbs], to[kLimbs];    // when it is on its way, 0..1 of dur
};
inline Plan* fresh() {                 // as blend::freshSource()
    static Plan pool[64];
    static int  next = 0;
    Plan* p = &pool[next++ & 63];
    p->dur = 0.0f; p->shifts = false;
    std::memset(p->root, 0, sizeof(p->root));
    std::memset(p->turn, 0, sizeof(p->turn));
    for (int l = 0; l < kLimbs; ++l) {
        p->moves[l] = false; p->from[l] = 0.0f; p->to[l] = 1.0f;
        for (auto& b : p->turn[l]) for (auto& q : b) q[3] = 1.0f;
    }
    return p;
}

inline float span(float x, float a, float b) { return blend::ease((x - a) / std::max(0.01f, b - a)); }
inline float bump(float s) { const float k = s * (1.0f - s); return 16.0f * k * k; }  // 0 1 0
// How far limb l is on its way from the old place to the new one
inline float limbAt(const Plan& p, int l, float x) { return span(x, p.from[l], p.to[l]); }

// The hips lead, the back follows, the head looks ahead. x: 0..1 of the whole way. slot -1: the root
inline float slotAlpha(int slot, float x) {
    switch (slot) {
        case -1: case SLOT_PELVIS:        return span(x, 0.0f, 0.74f);
        case SLOT_SPINE0:                 return span(x, 0.02f, 0.78f);
        case SLOT_SPINE1:                 return span(x, 0.05f, 0.81f);
        case SLOT_SPINE2:                 return span(x, 0.08f, 0.84f);
        case SLOT_NECK: case SLOT_HEAD:   return span(x, 0.0f, 0.70f);
        default:                          return span(x, 0.06f, 0.92f);
    }
}

// ---- On the pose thread ----
inline void knotAt(float x, int& i, float w[4]) {  // Catmull-Rom over knots i-1..i+2
    const float f = std::clamp(x, 0.0f, 1.0f) * static_cast<float>(kKnots - 1);
    i = std::min(static_cast<int>(f), kKnots - 2);
    const float t = f - static_cast<float>(i), t2 = t * t, t3 = t2 * t;
    w[0] = -0.5f * t3 + t2 - 0.5f * t; w[1] = 1.5f * t3 - 2.5f * t2 + 1.0f; w[2] = -1.5f * t3 + 2.0f * t2 + 0.5f * t; w[3] = 0.5f * t3 - 0.5f * t2;
}
template <int N>
inline void look(const float (&v)[kKnots][N], int i, const float w[4], float o[N]) {
    for (int k = 0; k < N; ++k) {
        o[k] = 0.0f;
        for (int j = 0; j < 4; ++j) o[k] += w[j] * v[std::clamp(i - 1 + j, 0, kKnots - 1)][k];
    }
}

// pose: the blend, every bone in the character's space
template <typename PoseT>
inline void apply(const Plan& p, float x, PoseT& pose) {
    if (!(x > 0.0f && x < 1.0f)) return;
    int i; float w[4], v[3];
    knotAt(x, i, w);
    if (p.shifts) {
        look(p.root, i, w, v);
        for (int k = 0; k < 3; ++k) pose.rootPos[k] += v[k];
    }
    for (int l = 0; l < kLimbs; ++l) {
        if (!p.moves[l]) continue;
        const int bone[3] = {kLimb[l].top, kLimb[l].mid, kLimb[l].end};
        for (int b = 0; b < 3; ++b) {
            float t[4], d[4];
            look(p.turn[l][b], i, w, t);
            if (!std::isfinite(t[0] + t[1] + t[2] + t[3])) break;
            qmath::normalize(t);
            const auto turnOne = [&](int s) {
                if (s >= static_cast<int>(PoseT::kSlotCount) || !pose.hasSlot[s]) return;
                blend::mul(t, pose.qDelta[s], d);
                qmath::normalize(d);
                std::memcpy(pose.qDelta[s], d, 16);
            };
            turnOne(bone[b]);
            if (b < 2) continue;
            if (l >= 2) turnOne(bone[2] + 1);  // the toes; the fingers
            else for (int f = 0; f < 15; ++f) turnOne((l == 0 ? SLOT_L_THUMB0 : SLOT_R_THUMB0) + f);
        }
    }
}

// ---- When the switch begins ----
struct Body { float p[kJoints][3], q[kJoints][4]; };  // joints and bone turns, scene
struct Person {
    Plan* plan = nullptr;       // null: stays in its clip, the others still go round it
    Body  mix[kKnots];          // the blend, no corrections
    Body  to[kKnots];           // the new clip alone at the same moments
    float yaw = 0.0f, scale = 1.0f;  // of the character's space in the scene
};

struct Seg { int8_t a, b; float r; };  // b < 0: a point ahead of a
constexpr int kSegs = 14;
constexpr Seg kSeg[kSegs] = {{SLOT_HEAD, -1, 0.10f}, {SLOT_SPINE2, SLOT_NECK, 0.13f}, {SLOT_SPINE1, SLOT_SPINE2, 0.13f}, {SLOT_SPINE0, SLOT_SPINE1, 0.12f},
    {SLOT_PELVIS, SLOT_SPINE0, 0.14f}, {SLOT_L_THIGH, SLOT_L_CALF, 0.09f}, {SLOT_R_THIGH, SLOT_R_CALF, 0.09f}, {SLOT_L_CALF, SLOT_L_FOOT, 0.055f},
    {SLOT_R_CALF, SLOT_R_FOOT, 0.055f}, {SLOT_L_UPPERARM, SLOT_L_FOREARM, 0.05f}, {SLOT_R_UPPERARM, SLOT_R_FOREARM, 0.05f},
    {SLOT_L_FOREARM, SLOT_L_HAND, 0.04f}, {SLOT_R_FOREARM, SLOT_R_HAND, 0.04f}, {SLOT_NECK, SLOT_HEAD, 0.06f}};
constexpr float kPalm[3] = {0.0f, 0.017f, -0.09f}, kSole[3] = {0.0f, 0.06f, -0.06f}, kHeadUp[3] = {0.0f, 0.02f, 0.10f};

inline void at(const Body& b, int j, const float off[3], float o[3]) {
    walk::rot(b.q[j], off, o);
    for (int k = 0; k < 3; ++k) o[k] += b.p[j][k];
}
inline void ends(const Body& b, const Seg& s, float o1[3], float o2[3]) {
    std::memcpy(o1, b.p[s.a], 12);
    if (s.b >= 0) std::memcpy(o2, b.p[s.b], 12);
    else at(b, s.a, kHeadUp, o2);
}
inline float between(const float a1[3], const float a2[3], const float b1[3], const float b2[3]) {  // two pieces of line
    float d1[3], d2[3], r[3];
    for (int k = 0; k < 3; ++k) { d1[k] = a2[k] - a1[k]; d2[k] = b2[k] - b1[k]; r[k] = a1[k] - b1[k]; }
    const float a = walk::dot3(d1, d1) + 1e-9f, e = walk::dot3(d2, d2) + 1e-9f, f = walk::dot3(d2, r), c = walk::dot3(d1, r), b = walk::dot3(d1, d2);
    const float den = a * e - b * b;
    float s = den > 1e-9f ? std::clamp((b * f - c * e) / den, 0.0f, 1.0f) : 0.0f, t = (b * s + f) / e;
    if (t < 0.0f) { t = 0.0f; s = std::clamp(-c / a, 0.0f, 1.0f); }
    else if (t > 1.0f) { t = 1.0f; s = std::clamp((b - c) / a, 0.0f, 1.0f); }
    float v[3];
    for (int k = 0; k < 3; ++k) v[k] = r[k] + d1[k] * s - d2[k] * t;
    return walk::len3(v);
}
inline void conj(const float q[4], float o[4]) { o[0] = -q[0]; o[1] = -q[1]; o[2] = -q[2]; o[3] = q[3]; }

struct Hold { int8_t who = -1, joint = 0; bool scene = false; };  // who < 0 and not scene: free

// What a hand or foot rests on
inline Hold holdOf(Person* const* all, int n, int me, int l, const Body& mine, int knot, bool isNew) {
    Hold h;
    float pt[3];
    const Limb& b = kLimb[l];
    at(mine, b.end, l < 2 ? kPalm : kSole, pt);
    float best = l < 2 ? 0.06f : 0.045f;
    for (int o = 0; o < n; ++o) {
        const Body& other = o == me ? mine : isNew ? all[o]->to[knot] : all[o]->mix[knot];
        for (int s = 0; s < kSegs; ++s) {
            if (s >= 11 && s <= 12) continue;          // forearms move too much to lean on
            if (o == me && (l >= 2 || s >= 7)) continue;  // hands on one's own trunk, head, thighs
            float a[3], c[3];
            ends(other, kSeg[s], a, c);
            const float d = between(pt, pt, a, c) - kSeg[s].r + (o == me ? 0.03f : 0.0f);
            if (d < best) { best = d; h.who = static_cast<int8_t>(o); h.joint = kSeg[s].a; }
        }
    }
    if (h.who >= 0) return h;
    float low = 1e9f;
    for (int o = 0; o < n; ++o) {
        const Body& other = o == me ? mine : isNew ? all[o]->to[knot] : all[o]->mix[knot];
        for (const int j : {SLOT_PELVIS, SLOT_L_CALF, SLOT_R_CALF, SLOT_L_FOOT, SLOT_R_FOOT, SLOT_HEAD, SLOT_SPINE2}) low = std::min(low, other.p[j][2]);
    }
    h.scene = pt[2] < low + (l < 2 ? 0.10f : 0.12f);
    return h;
}

struct Scratch {
    float e[kKnots][3], r[kKnots][4], s[kKnots], old[kKnots][3], now[kKnots][3];
    float t[kKnots][4], m[kKnots][4], dir[kKnots][3];  // the limb on its straight way
    float pen0[kMaxPeople][kSegs], pen1[kMaxPeople][kSegs];
};

// How deep the lower arm / leg with its end is in segment s
inline float depth(const float mid[3], const float end[3], const float tip[3], const Body& o, const Seg& s, bool hand) {
    float a[3], c[3];
    ends(o, s, a, c);
    return std::max(0.0f, s.r + (hand ? 0.035f : 0.045f) - std::min(between(mid, end, a, c), between(end, tip, a, c)));
}

inline bool skips(int me, int o, int l, int s) {  // own bones that belong to the limb or hang on it
    if (o != me) return false;
    if (l < 2) return s == 9 + l || s == 11 + l || s == 1 || s == 13;
    return s == 5 + (l - 2) || s == 7 + (l - 2) || s == 4 || s == 3;
}

// How far the elbow / knee is open for the wrist to be dist from the shoulder. It turns on its own hinge, whatever else
// the forearm does is the blend's. m: the forearm against the upper arm; w: shoulder to wrist, both in the upper arm's
// space. up, lo: the bones at rest.
inline void hinge(const float up[3], const float lo[3], const float mix[4], float dist, float sign, float m[4], float w[3]) {
    static constexpr float kX[3] = {1.0f, 0.0f, 0.0f};
    float v[3], q[4];
    walk::rot(mix, lo, v);
    const float A = up[0] * v[0], B = up[1] * v[1] + up[2] * v[2], C = up[2] * v[1] - up[1] * v[2];
    const float r = std::max(1e-5f, std::sqrt(B * B + C * C));
    const float want = 0.5f * (dist * dist - walk::dot3(up, up) - walk::dot3(lo, lo));
    const float open = std::acos(std::clamp((want - A) / r, -0.90f, 0.99995f));  // 0: straight; at most 154 degrees
    walk::about(kX, std::remainder(std::atan2(C, B) + sign * open, 2.0f * walk::kPi), q);
    blend::mul(q, mix, m);
    walk::rot(m, lo, w);
    for (int k = 0; k < 3; ++k) w[k] += up[k];
}

// The limb along the whole way z.e: from the old pose on, turning as little as it can, and likewise back from the new
// one; between the two only the elbow's side differs, and it goes over from the one to the other on the way.
inline void trace(const Person& P, int l, const float (*e)[3], const float* s, float swing, const float up[3], const float lo[3],
                  float (*t)[4], float (*m)[4], float (*dir)[3]) {
    const Limb& L = kLimb[l];
    const int trunk = l < 2 ? SLOT_SPINE2 : SLOT_PELVIS, last = kKnots - 1;
    static float w[kKnots][3], v[kKnots][3], b[kKnots][4], f[kKnots][4], d[kKnots];
    float c[4], q[4], g[4], a[3];
    for (int i = 0; i < kKnots; ++i) {
        const Body& x = P.mix[i];
        for (int k = 0; k < 3; ++k) a[k] = e[i][k] - x.p[L.top][k];
        conj(x.q[L.top], c);
        blend::mul(c, x.q[L.mid], q);
        hinge(up, lo, q, walk::len3(a), l < 2 ? 1.0f : -1.0f, m[i], w[i]);
        walk::unit(w[i]);
        if (!walk::unit(a)) std::memcpy(a, i ? dir[i - 1] : w[i], 12);
        std::memcpy(dir[i], a, 12);
        conj(x.q[trunk], c);
        walk::rot(c, a, v[i]);                      // as the trunk sees it
    }
    const auto step = [&](const float was[4], int i, float o[4]) {
        walk::rot(was, w[i], a);
        walk::fromTo(a, v[i], q);
        blend::mul(q, was, o);
        qmath::normalize(o);
    };
    conj(P.mix[0].q[trunk], c);    blend::mul(c, P.mix[0].q[L.top], g);    step(g, 0, f[0]);
    conj(P.mix[last].q[trunk], c); blend::mul(c, P.mix[last].q[L.top], g); step(g, last, b[last]);
    for (int i = 1; i <= last; ++i) step(f[i - 1], i, f[i]);
    for (int i = last - 1; i >= 0; --i) step(b[i + 1], i, b[i]);
    for (int i = 0; i <= last; ++i) {
        conj(f[i], c);
        blend::mul(b[i], c, q);
        d[i] = 2.0f * std::atan2(walk::dot3(q, v[i]), q[3]);
        if (i) d[i] = d[i - 1] + std::remainder(d[i] - d[i - 1], 2.0f * walk::kPi);
    }
    int half = 0;
    while (half < last && s[half] < 0.5f) ++half;
    const float turns = 2.0f * walk::kPi * std::round(d[half] / (2.0f * walk::kPi));
    for (int i = 0; i <= last; ++i) {
        walk::about(v[i], s[i] * (d[i] - turns) + swing * bump(s[i]), q);
        blend::mul(q, f[i], g);
        blend::mul(P.mix[i].q[trunk], g, t[i]);
        qmath::normalize(t[i]);
        blend::mul(t[i], m[i], q);
        std::memcpy(m[i], q, 16);
    }
}

// w: what the wrist does beside its straight way, at its most
inline float costOf(Person* const* all, int n, int me, int l, const Scratch& z, const float up[3], const float lo[3], const float w[3], float swing, float floorZ) {
    float sum = 0.0f;
    for (int i = 2; i < kKnots - 2; i += 2) {
        const float g = bump(z.s[i]);
        if (g < 0.02f) continue;
        const Body& b = all[me]->mix[i];
        float e[3], mid[3], tip[3], v[3], c[4], q[4], m[4], r[4];
        const float* s0 = b.p[kLimb[l].top];
        for (int k = 0; k < 3; ++k) { e[k] = z.e[i][k] + w[k] * g; v[k] = e[k] - s0[k]; }
        conj(z.t[i], c);
        blend::mul(c, z.m[i], q);
        const float far1 = walk::len3(v);
        hinge(up, lo, q, far1, l < 2 ? 1.0f : -1.0f, m, tip);
        walk::rot(z.t[i], tip, mid);
        if (!walk::unit(mid) || !walk::unit(v)) continue;
        walk::fromTo(mid, v, r);
        walk::about(v, swing * g, q);
        blend::mul(q, r, c);
        blend::mul(c, z.t[i], q);
        walk::rot(q, up, mid);
        for (int k = 0; k < 3; ++k) mid[k] += s0[k];
        walk::rot(z.r[i], l < 2 ? kPalm : kSole, tip);
        for (int k = 0; k < 3; ++k) tip[k] += e[k];
        for (int o = 0; o < n; ++o) for (int s = 0; s < kSegs; ++s) {
            if (skips(me, o, l, s)) continue;
            const float d = depth(mid, e, tip, all[o]->mix[i], kSeg[s], l < 2) - (z.pen0[o][s] + z.s[i] * (z.pen1[o][s] - z.pen0[o][s]));
            if (d > 0.0f) sum += d * d;
        }
        const float close = 0.42f * (walk::len3(up) + walk::len3(lo)) - far1;  // folded up against the shoulder
        if (close > 0.0f && l >= 2) sum += close * close;
        const float under = floorZ - std::min(e[2], tip[2]);
        if (under > 0.0f) sum += under * under;
    }
    return sum * (2.0f / kKnots) + 0.004f * walk::dot3(w, w) + 0.0002f * swing * swing;
}

// The trunks of two people on their way through each other: the one who moves more goes round
inline void goRound(Person* const* all, int n) {
    for (int a = 0; a < n; ++a) for (int c = a + 1; c < n; ++c) {
        const auto way = [&](int i) {
            if (!all[i]->plan) return -1.0f;
            const float* p = all[i]->mix[0].p[0], *q = all[i]->to[kKnots - 1].p[0];
            const float d[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]};
            return walk::len3(d);
        };
        const int me = way(a) >= way(c) ? a : c, other = me == a ? c : a;
        if (way(me) < 0.12f) continue;
        static constexpr int kTrunk[7] = {0, 1, 2, 3, 4, 5, 6};
        const auto pen = [&](const Body& x, const float w[3], const Body& y, int s, int t) {
            float p1[3], p2[3], q1[3], q2[3];
            ends(x, kSeg[s], p1, p2);
            ends(y, kSeg[t], q1, q2);
            for (int k = 0; k < 3; ++k) { p1[k] += w[k]; p2[k] += w[k]; }
            return std::max(0.0f, kSeg[s].r + kSeg[t].r - between(p1, p2, q1, q2));
        };
        static constexpr float kNo[3] = {};
        float p0[7][7], p1[7][7];
        for (int s = 0; s < 7; ++s) for (int t = 0; t < 7; ++t) {
            p0[s][t] = pen(all[me]->mix[0], kNo, all[other]->mix[0], kTrunk[s], kTrunk[t]);
            p1[s][t] = pen(all[me]->mix[kKnots - 1], kNo, all[other]->mix[kKnots - 1], kTrunk[s], kTrunk[t]);
        }
        const auto cost = [&](const float w[3]) {
            float sum = 0.0f;
            for (int i = 2; i < kKnots - 2; i += 3) {
                const float x = slotAlpha(-1, static_cast<float>(i) / (kKnots - 1)), g = bump(x), v[3] = {w[0] * g, w[1] * g, w[2] * g};
                if (g < 0.02f) continue;
                for (int s = 0; s < 7; ++s) for (int t = 0; t < 7; ++t) {
                    const float d = pen(all[me]->mix[i], v, all[other]->mix[i], kTrunk[s], kTrunk[t]) - (p0[s][t] + x * (p1[s][t] - p0[s][t]));
                    if (d > 0.0f) sum += d * d;
                }
            }
            return sum * (3.0f / kKnots) + 0.02f * walk::dot3(w, w);
        };
        float best[3] = {}, least = cost(best);
        if (least < 2e-4f) continue;
        static constexpr float kDir[9][3] = {{0, 0, 1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0.7f, 0.7f, 0}, {-0.7f, 0.7f, 0}, {0.7f, -0.7f, 0}, {-0.7f, -0.7f, 0}};
        for (const auto& d : kDir) for (const float m : {0.12f, 0.24f, 0.36f}) {
            const float w[3] = {d[0] * m, d[1] * m, d[2] * m}, v = cost(w);
            if (v < least) { least = v; std::memcpy(best, w, 12); }
        }
        if (walk::len3(best) < 0.01f) continue;
        Plan& p = *all[me]->plan;
        p.shifts = true;
        for (int i = 1; i < kKnots - 1; ++i) {
            const float g = bump(slotAlpha(-1, static_cast<float>(i) / (kKnots - 1)));
            for (int k = 0; k < 3; ++k) {
                p.root[i][k] += best[k] * g;  // scene still; turned at the end
                for (auto& j : all[me]->mix[i].p) j[k] += best[k] * g;
            }
        }
    }
}

// The way from a to b swings about the shoulder or hip instead of cutting past it; between opposite sides it leads
// through where a limb goes by itself: forward and down, arms a little outward.
inline void arc(const Body& body, int l, const float a[3], const float b[3], float s, float o[3]) {
    static constexpr float kEasy[kLimbs][3] = {{-0.45f, 0.75f, -0.45f}, {0.45f, 0.75f, -0.45f}, {-0.15f, 0.65f, -0.75f}, {0.15f, 0.65f, -0.75f}};
    const float* c = body.p[kLimb[l].top];
    float u[3], v[3], m[3];
    for (int k = 0; k < 3; ++k) { u[k] = a[k] - c[k]; v[k] = b[k] - c[k]; }
    const float la = walk::len3(u), lb = walk::len3(v);
    if (!walk::unit(u) || !walk::unit(v)) { for (int k = 0; k < 3; ++k) o[k] = a[k] + s * (b[k] - a[k]); return; }
    walk::rot(body.q[l < 2 ? SLOT_SPINE2 : SLOT_PELVIS], kEasy[l], m);
    const float apart = std::clamp(0.5f - 0.5f * walk::dot3(u, v), 0.0f, 1.0f), g = 2.4f * s * (1.0f - s) * apart * apart;
    // evenly in angle as far as the two sides allow
    const float th = std::acos(std::clamp(walk::dot3(u, v), -0.98f, 0.9999f)), sn = std::sin(th);
    const float ka = std::sin((1.0f - s) * th) / sn, kb = std::sin(s * th) / sn;
    float d[3];
    for (int k = 0; k < 3; ++k) d[k] = ka * u[k] + kb * v[k] + g * m[k];
    if (!walk::unit(d)) std::memcpy(d, m, 12);
    const float len = la + s * (lb - la);
    float w[3];
    for (int k = 0; k < 3; ++k) w[k] = a[k] + s * (b[k] - a[k]) - c[k];
    const float x = std::clamp((walk::len3(w) / std::min(la, lb) - 0.45f) / 0.40f, 0.0f, 1.0f), straight = x * x * (3.0f - 2.0f * x);
    for (int k = 0; k < 3; ++k) o[k] = c[k] + d[k] * len + straight * (w[k] - d[k] * len);
}

inline void planLimb(Person* const* all, int n, int me, int l, const Hold& h0, const Hold& h1, float from, float to, Scratch& z) {
    Person& P = *all[me];
    Plan&   p = *P.plan;
    const Limb& L = kLimb[l];
    const int   E = L.end, last = kKnots - 1;
    const float dt = p.dur / last;
    const auto pt = [&](const Body& b, int j) { return b.p[j]; };
    const float len = [&] {
        float a[3], b[3];
        for (int k = 0; k < 3; ++k) { a[k] = P.mix[0].p[L.mid][k] - P.mix[0].p[L.top][k]; b[k] = P.mix[0].p[E][k] - P.mix[0].p[L.mid][k]; }
        return walk::len3(a) + walk::len3(b);
    }();
    float upR[3], loR[3];
    {
        const Body& b = P.mix[0];
        float q[4], v[3];
        conj(b.q[L.top], q);
        for (int k = 0; k < 3; ++k) v[k] = b.p[L.mid][k] - b.p[L.top][k];
        walk::rot(q, v, upR);
        conj(b.q[L.mid], q);
        for (int k = 0; k < 3; ++k) v[k] = b.p[E][k] - b.p[L.mid][k];
        walk::rot(q, v, loR);
    }
    // Where the old place and the new one are at every moment
    float off0[3], v0[3] = {}, c[4], d[3];
    float rel0[4];
    const Body* anchor0 = h0.who >= 0 ? all[h0.who]->mix : nullptr;
    if (anchor0) {
        conj(anchor0[0].q[h0.joint], c);
        for (int k = 0; k < 3; ++k) d[k] = P.mix[0].p[E][k] - anchor0[0].p[h0.joint][k];
        walk::rot(c, d, off0);
        blend::mul(c, P.mix[0].q[E], rel0);
    }
    float r0[kKnots][4], r1[kKnots][4];
    for (int i = 0; i < kKnots; ++i) {
        if (anchor0) { at(anchor0[i], h0.joint, off0, z.old[i]); blend::mul(anchor0[i].q[h0.joint], rel0, r0[i]); }
        else if (h0.scene) { std::memcpy(z.old[i], P.mix[0].p[E], 12); std::memcpy(r0[i], P.mix[0].q[E], 16); }
        else { std::memcpy(z.old[i], P.mix[i].p[E], 12); std::memcpy(r0[i], P.mix[i].q[E], 16); }
        std::memcpy(z.now[i], P.to[i].p[E], 12);
        std::memcpy(r1[i], P.to[i].q[E], 16);
        if (h1.who >= 0) {  // on somebody who is not there yet: on the same spot of them
            const Body& t = all[h1.who]->to[i], &m = all[h1.who]->mix[i];
            float o[3], q[4];
            conj(t.q[h1.joint], c);
            for (int k = 0; k < 3; ++k) d[k] = P.to[i].p[E][k] - t.p[h1.joint][k];
            walk::rot(c, d, o);
            at(m, h1.joint, o, z.now[i]);
            blend::mul(c, P.to[i].q[E], q);
            blend::mul(m.q[h1.joint], q, r1[i]);
        }
    }
    // It doesn't stop dead where it is held: its speed against that place runs out
    for (int k = 0; k < 3; ++k) v0[k] = (P.mix[1].p[E][k] - P.mix[0].p[E][k] - z.old[1][k] + z.old[0][k]) / dt;
    const float sp = walk::len3(v0);
    if (sp > 1.5f) for (float& v : v0) v *= 1.5f / sp;
    constexpr float kOut = 11.55f;  // half gone in 0.06 s
    if (anchor0 || h0.scene) for (int i = 1; i < kKnots; ++i) {
        const float k = (1.0f - std::exp(-kOut * dt * static_cast<float>(i))) / kOut;
        for (int j = 0; j < 3; ++j) z.old[i][j] += v0[j] * k;
    }
    // As long as the arm reaches the old place, and not before it reaches the new one
    const auto reach = [&](int i, const float q[3]) {
        const float* s = pt(P.mix[i], L.top);
        const float v[3] = {q[0] - s[0], q[1] - s[1], q[2] - s[2]};
        return walk::len3(v) / len;
    };
    const float most0 = std::max(0.97f, reach(0, z.old[0]) + 0.005f), most1 = std::max(0.97f, reach(last, z.now[last]) + 0.005f);
    const float took = to - from;
    if (anchor0 || h0.scene) {
        int i = 0;
        while (i < last && reach(i, z.old[i]) <= most0) ++i;
        const float till = static_cast<float>(i) / last;
        if (till < from + 0.35f * took) from = std::max(0.0f, till - 0.35f * took);  // on its way by then
    }
    {
        int i = last;
        while (i > 0 && reach(i, z.now[i]) <= most1) --i;
        const float since = static_cast<float>(i) / last;
        to = std::min(1.0f, std::max(to, since + 0.06f));
    }
    to = std::max(to, std::min(1.0f, from + 0.35f));
    float w[3] = {}, swing = 0.0f, cor[kKnots][3];
    // As thought out; without the detours and with more time; else this limb stays with the bare blend
    int tries = 0;
    for (;; ++tries) {
    if (tries == 1) { from = std::max(0.0f, from - 0.12f); to = 1.0f; }
    p.from[l] = from; p.to[l] = to;
    w[0] = w[1] = w[2] = swing = 0.0f;
    for (int i = 0; i < kKnots; ++i) {
        z.s[i] = span(static_cast<float>(i) / last, from, to);
        arc(P.mix[i], l, z.old[i], z.now[i], z.s[i], z.e[i]);
        walk::mixQ(r0[i], r1[i], z.s[i], z.r[i]);
    }
    trace(P, l, z.e, z.s, 0.0f, upR, loR, z.t, z.m, z.dir);
    // Round what is in the way
    for (int o = 0; o < n; ++o) for (int s = 0; s < kSegs; ++s) {
        z.pen0[o][s] = z.pen1[o][s] = 0.0f;
        if (skips(me, o, l, s)) continue;
        float tip[3];
        at(P.mix[0], E, l < 2 ? kPalm : kSole, tip);
        z.pen0[o][s] = depth(P.mix[0].p[L.mid], P.mix[0].p[E], tip, all[o]->mix[0], kSeg[s], l < 2);
        at(P.mix[last], E, l < 2 ? kPalm : kSole, tip);
        z.pen1[o][s] = depth(P.mix[last].p[L.mid], P.mix[last].p[E], tip, all[o]->mix[last], kSeg[s], l < 2);
    }
    float dir[3], tipA[3], tipB[3];
    for (int k = 0; k < 3; ++k) dir[k] = z.now[last][k] - z.old[0][k];
    const float dist = walk::len3(dir);
    at(P.mix[0], E, l < 2 ? kPalm : kSole, tipA);
    at(P.mix[last], E, l < 2 ? kPalm : kSole, tipB);
    const float floorZ = std::min(std::min(tipA[2], tipB[2]), std::min(z.old[0][2], z.now[last][2])) - 0.02f;
    if (dist > 0.03f) {
        const float lift = h0.scene || h1.scene ? std::min(l < 2 ? 0.07f : 0.11f, 0.3f * dist) : 0.0f;
        float best[3] = {0.0f, 0.0f, lift};
        walk::unit(dir);
        float up[3] = {0, 0, 1}, side[3];
        if (std::fabs(dir[2]) > 0.9f) { up[1] = 1.0f; up[2] = 0.0f; }
        walk::cross3(dir, up, side);
        walk::unit(side);
        walk::cross3(side, dir, up);
        const float price = 0.004f * lift * lift;
        float least = costOf(all, n, me, l, z, upR, loR, best, 0.0f, floorZ);
        if (tries == 0 && least - price > 2e-5f) {
            for (int a = 0; a < 8; ++a) for (const float m : {0.09f, 0.18f, 0.28f}) {
                const float g = static_cast<float>(a) * 0.7853982f, cs = std::cos(g) * m, sn = std::sin(g) * m;
                const float t[3] = {up[0] * cs + side[0] * sn, up[1] * cs + side[1] * sn, up[2] * cs + side[2] * sn + lift};
                const float v = costOf(all, n, me, l, z, upR, loR, t, 0.0f, floorZ);
                if (v < least) { least = v; std::memcpy(best, t, 12); }
            }
            float stepBy = 0.07f, turnBy = 0.45f;
            for (int round = 0; round < 3 && least > 3e-5f; ++round) {  // from there downhill
                for (int c4 = 0; c4 < 4; ++c4) for (const float g : {-1.0f, 1.0f}) {
                    float t[3] = {best[0], best[1], best[2]}, a = swing;
                    if (c4 < 3) t[c4] += g * stepBy; else a = std::clamp(a + g * turnBy, -0.9f, 0.9f);
                    const float v = costOf(all, n, me, l, z, upR, loR, t, a, floorZ);
                    if (v < least) { least = v; std::memcpy(best, t, 12); swing = a; break; }
                }
                stepBy *= 0.7f; turnBy *= 0.7f;
            }
        }
        std::memcpy(w, best, 12);
    }
    // Against the blend, not farther than the limb reaches
    for (int i = 0; i < kKnots; ++i) {
        const float g = bump(z.s[i]), *s = pt(P.mix[i], L.top);
        float v[3];
        for (int k = 0; k < 3; ++k) v[k] = z.e[i][k] + w[k] * g - s[k];
        const float far1 = walk::len3(v), lim = len * (most0 + z.s[i] * (most1 - most0));
        if (far1 > lim) for (float& u : v) u *= lim / far1;
        for (int k = 0; k < 3; ++k) cor[i][k] = i == 0 || i == last ? 0.0f : s[k] + v[k] - P.mix[i].p[E][k];
    }
    for (int pass = 0; pass < 2; ++pass) {  // no corners where the reach or the start cut in
        float was[3] = {};
        for (int i = 1; i < last; ++i) for (int k = 0; k < 3; ++k) {
            const float t = cor[i][k];
            cor[i][k] = 0.25f * (was[k] + 2.0f * t + cor[i + 1][k]);
            was[k] = t;
        }
    }
    for (int i = 0; i < kKnots; ++i) for (int k = 0; k < 3; ++k) z.e[i][k] = P.mix[i].p[E][k] + cor[i][k];
    trace(P, l, z.e, z.s, swing, upR, loR, z.t, z.m, z.dir);
    float jolt = 0.0f, j0[2][3] = {}, j1[2][3] = {};  // elbow and wrist: how hard they are thrown about
    for (int i = 0; i < kKnots; ++i) {
        float x[2][3];
        walk::rot(z.t[i], upR, x[0]);
        walk::rot(z.m[i], loR, x[1]);
        for (int k = 0; k < 3; ++k) { x[0][k] += P.mix[i].p[L.top][k]; x[1][k] += x[0][k]; }
        for (int b = 0; b < 2 && i > 1; ++b) {
            const float v[3] = {x[b][0] - 2.0f * j1[b][0] + j0[b][0], x[b][1] - 2.0f * j1[b][1] + j0[b][1], x[b][2] - 2.0f * j1[b][2] + j0[b][2]};
            jolt = std::max(jolt, walk::len3(v));
        }
        std::memcpy(j0, j1, 24);
        std::memcpy(j1, x, 24);
    }
    if (jolt / (dt * dt) < kJolt) break;
    if (tries) return;
    }
    float qy[4], qyi[4];
    const float up[3] = {0, 0, 1};
    walk::about(up, P.yaw, qy);
    conj(qy, qyi);
    p.moves[l] = true;
    for (int i = 1; i < last; ++i) {
        Body& b = P.mix[i];
        float relNow[4], relMix[4], r[4], q[4];
        // A wrist or an ankle gives way only so far: beyond that the hand turns along
        conj(b.q[L.mid], c);  blend::mul(c, b.q[E], relMix);
        conj(z.m[i], c);      blend::mul(c, z.r[i], relNow);
        const float ang = 2.0f * std::acos(std::min(1.0f, std::fabs(blend::dot(relMix, relNow)))), most = l < 2 ? 0.95f : 0.6f;
        if (ang > most) { walk::mixQ(relMix, relNow, most / ang, q); blend::mul(z.m[i], q, r); }
        else std::memcpy(r, z.r[i], 16);
        qmath::normalize(r);
        const float* want[3] = {z.t[i], z.m[i], r};
        const int    bone[3] = {L.top, L.mid, E};
        for (int k = 0; k < 3; ++k) {
            float a1[4];
            conj(b.q[bone[k]], c);
            blend::mul(want[k], c, q);                    // scene
            blend::mul(qyi, q, a1); blend::mul(a1, qy, q);  // the character's space
            if (blend::dot(q, p.turn[l][k][i - 1]) < 0.0f) for (float& v : q) v = -v;
            std::memcpy(p.turn[l][k][i], q, 16);
            std::memcpy(b.q[bone[k]], want[k], 16);
        }
        walk::rot(b.q[L.top], upR, b.p[L.mid]);
        for (int k = 0; k < 3; ++k) b.p[L.mid][k] += b.p[L.top][k];
        walk::rot(b.q[L.mid], loR, b.p[E]);
        for (int k = 0; k < 3; ++k) b.p[E][k] += b.p[L.mid][k];
    }
    for (int k = 0; k < 3; ++k) {
        auto& t = p.turn[l][k];
        if (t[last - 1][3] < 0.0f) t[last][3] = -1.0f;    // back to no turn, on the side the knots are on
    }
    for (int pass = 0; pass < 2; ++pass) {                // the hand's own turn, where the limit cut in
        float was[4];
        auto& t = p.turn[l][2];
        std::memcpy(was, t[0], 16);
        for (int i = 1; i < last; ++i) {
            float q[4];
            for (int k = 0; k < 4; ++k) q[k] = was[k] + 2.0f * t[i][k] + t[i + 1][k];
            qmath::normalize(q);
            std::memcpy(was, t[i], 16);
            std::memcpy(t[i], q, 16);
        }
    }
}

// Everybody's mix and to are filled, their plans fresh with dur set. Script fiber; a few milliseconds.
inline void build(Person* const* all, int n, Scratch& z) {
    goRound(all, n);
    const int last = kKnots - 1;
    Hold h0[kMaxPeople][kLimbs], h1[kMaxPeople][kLimbs];
    for (int a = 0; a < n; ++a) if (all[a]->plan) for (int l = 0; l < kLimbs; ++l) {
        h0[a][l] = holdOf(all, n, a, l, all[a]->mix[0], 0, false);
        h1[a][l] = holdOf(all, n, a, l, all[a]->to[last], last, true);
    }
    // Feet of everybody first: hands may lie on the legs. One foot after the other, one hand after the other.
    for (const int first : {2, 0}) for (int a = 0; a < n; ++a) {
        if (!all[a]->plan) continue;
        const auto way = [&](int l) {
            const float* p = all[a]->mix[0].p[kLimb[l].end], *q = all[a]->to[last].p[kLimb[l].end];
            const float d[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]};
            return walk::len3(d);
        };
        const auto rests = [&](int l) { return h0[a][l].who >= 0 || h0[a][l].scene; };
        int l1 = first, l2 = first + 1;
        if ((!rests(l2) && rests(l1)) || (rests(l1) == rests(l2) && way(l2) > way(l1))) std::swap(l1, l2);
        const bool both = rests(l1) && rests(l2) && way(l1) > 0.06f && way(l2) > 0.06f;
        const bool hand = first == 0;
        planLimb(all, n, a, l1, h0[a][l1], h1[a][l1], rests(l1) ? (both ? 0.06f : 0.14f) : 0.0f, both ? 0.56f : 0.80f, z);
        planLimb(all, n, a, l2, h0[a][l2], h1[a][l2], rests(l2) ? (both ? (hand ? 0.36f : 0.44f) : 0.14f) : 0.0f, both ? (hand ? 0.90f : 0.95f) : 0.80f, z);
    }
    for (int a = 0; a < n; ++a) {  // the hips' way round, into the character's space
        if (!all[a]->plan || !all[a]->plan->shifts) continue;
        const float up[3] = {0, 0, 1};
        float q[4], v[3];
        walk::about(up, -all[a]->yaw, q);
        for (auto& r : all[a]->plan->root) {
            walk::rot(q, r, v);
            for (int k = 0; k < 3; ++k) r[k] = v[k] / all[a]->scale;
        }
    }
}

}  // namespace ostim::plan
