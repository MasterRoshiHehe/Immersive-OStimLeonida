// src/walk_math.h - standing up, sitting down, looking at a thing and walking hand in hand: the sums, no game in them.
// Added by the Immersive OStim fork. Quaternions are x y z w, as everywhere here.
#pragma once
#include "pose_blend.h"

namespace ostim::walk {

constexpr float kPi = 3.14159265f;

inline void rot(const float q[4], const float v[3], float o[3]) {
    const float t[3] = {2.0f * (q[1] * v[2] - q[2] * v[1]), 2.0f * (q[2] * v[0] - q[0] * v[2]), 2.0f * (q[0] * v[1] - q[1] * v[0])};
    const float r[3] = {v[0] + q[3] * t[0] + q[1] * t[2] - q[2] * t[1], v[1] + q[3] * t[1] + q[2] * t[0] - q[0] * t[2],
                        v[2] + q[3] * t[2] + q[0] * t[1] - q[1] * t[0]};
    o[0] = r[0]; o[1] = r[1]; o[2] = r[2];
}
inline float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline void cross3(const float a[3], const float b[3], float o[3]) {
    const float r[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    o[0] = r[0]; o[1] = r[1]; o[2] = r[2];
}
inline float len3(const float v[3]) { return std::sqrt(dot3(v, v)); }
inline bool unit(float v[3]) {
    const float l = len3(v);
    if (!(l > 1e-5f)) return false;
    for (int i = 0; i < 3; ++i) v[i] /= l;
    return true;
}
inline void about(const float axis[3], float rad, float o[4]) { blend::toQuat(axis, rad, o); }  // axis of length 1
inline void fromTo(const float a[3], const float b[3], float o[4]) {  // lengths 1
    float c[3];
    cross3(a, b, c);
    const float w = 1.0f + dot3(a, b);
    if (w < 1e-4f) {  // opposite: about anything across a
        const float x[3] = {1, 0, 0}, y[3] = {0, 1, 0};
        cross3(a, std::fabs(a[0]) < 0.9f ? x : y, c);
        unit(c);
        o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; o[3] = 0.0f;
        return;
    }
    o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; o[3] = w;
    qmath::normalize(o);
}
// the short way from a to b
inline void mixQ(const float a[4], const float b[4], float t, float o[4]) {
    blend::slerpSide(a, b, blend::dot(a, b) < 0.0f ? -1.0f : 1.0f, std::clamp(t, 0.0f, 1.0f), o);
}

// A place in the world (p, q) as seen from an entity at e that is turned by h and scaled by s
inline void intoEntity(const float e[3], float h, float s, const float p[3], const float q[4], float op[3], float oq[4]) {
    const float up[3] = {0, 0, 1}, d[3] = {p[0] - e[0], p[1] - e[1], p[2] - e[2]};
    float r[4], v[3];
    about(up, -h, r);
    rot(r, d, v);
    for (int i = 0; i < 3; ++i) op[i] = v[i] / (s > 0.25f ? s : 1.0f);
    blend::mul(r, q, oq);
}

// Turns head and neck so that the face looks along dir. All in the character's space (x right, y ahead, z up);
// chest, neck, head are turns away from standing straight. w 0..1.
constexpr float kYaw = 1.15f, kUp = 0.55f, kDown = 0.75f;  // rad against the chest
inline void turnHead(const float dir[3], float w, const float chest[4], float neck[4], float head[4]) {
    const float inv[4] = {-chest[0], -chest[1], -chest[2], chest[3]};
    float d[3];
    rot(inv, dir, d);
    if (!unit(d) || w <= 0.001f) return;
    // What is behind her can't be looked at: the farther, the less she tries, so that the head never jumps from side to side
    const float all = std::atan2(-d[0], d[1]), behind = std::clamp((std::fabs(all) - 1.9f) / (kPi - 1.9f), 0.0f, 1.0f);
    w *= 1.0f - blend::ease(behind);
    const float yaw = std::clamp(all, -kYaw, kYaw);
    const float pitch = std::clamp(std::asin(std::clamp(d[2], -1.0f, 1.0f)), -kDown, kUp);
    const float z[3] = {0, 0, 1}, x[3] = {1, 0, 0};
    const auto part = [&](float k, float o[4]) {
        float a[4], b[4], c[4];
        about(z, yaw * k, a);
        about(x, pitch * k, b);
        blend::mul(a, b, c);
        blend::mul(chest, c, o);
    };
    float to[4], o[4];
    part(0.45f, to); mixQ(neck, to, w, o); std::memcpy(neck, o, 16);
    part(1.0f, to);  mixQ(head, to, w, o); std::memcpy(head, o, 16);
}

// Shoulder s, elbow e, wrist w (world) and where the wrist should be: the turns of the upper arm, then of the forearm
// on top of it. The elbow stays on its side. back: where it goes when the arm is quite straight.
inline void arm(const float s[3], const float e[3], const float w[3], const float to[3], const float back[3], float q1[4], float q2[4]) {
    const float se[3] = {e[0] - s[0], e[1] - s[1], e[2] - s[2]}, ew[3] = {w[0] - e[0], w[1] - e[1], w[2] - e[2]};
    const float a = len3(se), b = len3(ew);
    q1[0] = q1[1] = q1[2] = q2[0] = q2[1] = q2[2] = 0.0f; q1[3] = q2[3] = 1.0f;
    float d[3] = {to[0] - s[0], to[1] - s[1], to[2] - s[2]};
    const float c = std::clamp(len3(d), std::fabs(a - b) + 0.01f, (a + b) * 0.995f);
    if (a < 0.05f || b < 0.05f || !unit(d)) return;
    float pole[3], k = dot3(se, d);
    for (int i = 0; i < 3; ++i) pole[i] = se[i] - d[i] * k;
    k = dot3(back, d);
    const float was = len3(pole);
    float bk[3] = {back[0] - d[0] * k, back[1] - d[1] * k, back[2] - d[2] * k};
    unit(bk);
    const float mixBack = std::clamp(1.0f - was / 0.04f, 0.0f, 1.0f);  // a nearly straight arm doesn't say where its elbow points
    if (was > 1e-5f) for (float& v : pole) v /= was;
    for (int i = 0; i < 3; ++i) pole[i] = pole[i] * (1.0f - mixBack) + bk[i] * mixBack;
    k = dot3(pole, d);
    for (int i = 0; i < 3; ++i) pole[i] -= d[i] * k;
    if (!unit(pole)) std::memcpy(pole, bk, 12);
    const float cs = std::clamp((a * a + c * c - b * b) / (2.0f * a * c), -1.0f, 1.0f), sn = std::sqrt(1.0f - cs * cs);
    float e2[3], u1[3], u2[3], v1[3], v2[3];
    for (int i = 0; i < 3; ++i) {
        e2[i] = d[i] * a * cs + pole[i] * a * sn;  // from the shoulder
        u1[i] = se[i] / a; u2[i] = e2[i] / a;
    }
    fromTo(u1, u2, q1);
    rot(q1, ew, v1);
    for (int i = 0; i < 3; ++i) v2[i] = s[i] + d[i] * c - (s[i] + e2[i]);
    if (unit(v1) && unit(v2)) fromTo(v1, v2, q2);
}

// Where two hands meet: below the middle between the two shoulders, as low as the shorter arm lets them hang, carried
// along by half of what the arms swing in the walk. False: too far apart.
inline bool meet(const float s1[3], const float s2[3], float reach, const float swing[3], float o[3], float& ease) {
    const float dx = s2[0] - s1[0], dy = s2[1] - s1[1], half = 0.5f * std::sqrt(dx * dx + dy * dy);
    const float r = reach * 0.94f;
    ease = 1.0f - blend::ease((half / std::max(0.1f, r) - 0.70f) / 0.22f);
    if (!(ease > 0.001f)) return false;
    o[0] = 0.5f * (s1[0] + s2[0]) + 0.5f * swing[0];
    o[1] = 0.5f * (s1[1] + s2[1]) + 0.5f * swing[1];
    o[2] = std::min(s1[2], s2[2]) - std::sqrt(std::max(0.01f, r * r - half * half));
    return true;
}

// How far from its middle a box of half sizes hx hy, turned by h, reaches in the direction dx dy
inline float reachOf(float hx, float hy, float h, float dx, float dy) {
    const float c = std::cos(h), s = std::sin(h);
    const float x = std::fabs(c * dx + s * dy), y = std::fabs(-s * dx + c * dy);
    return std::min(x > 1e-4f ? hx / x : 1e9f, y > 1e-4f ? hy / y : 1e9f);
}

}  // namespace ostim::walk
