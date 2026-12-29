// Where the camera stands while the host's menu is open and the game's own camera is chosen: people in the middle of
// what the menu's panel leaves free, as in RaceMenu. Only sums, no game calls. (Fork: immersive-ostim.)
#pragma once
#include <algorithm>
#include <cmath>
#include "cinematic_cam.h"

namespace ostim::menu_cam {
using cine_math::Vec3;

constexpr float kFov = 32.0f;                 // degrees, top to bottom; RaceMenu's whole body view
constexpr float kPanel = 660.0f / 1080.0f;    // what the panel covers from the left, in screen heights

struct Subject { Vec3 middle{}; float radius = 0.94f; };

// From the top of each head to about the feet, which lie on the other side of the hips.
inline Subject around(const cine_math::ShotContext& c, const Vec3& fallback) {
    Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    Vec3 pts[16];
    int n = 0;
    for (int i = 0; i < c.actorCount && i < 8; ++i) {
        const auto& a = c.actors[i];
        const Vec3 up = a.eyePos - a.hipPos;
        const float l = cine_math::length(up);
        if (!a.valid || !std::isfinite(l) || l > 2.0f) continue;
        pts[n++] = a.eyePos + up * 0.18f;
        pts[n++] = a.hipPos - up * 1.3f;
    }
    if (n == 0) return {fallback, 0.94f};
    for (int i = 0; i < n; ++i) {
        lo = {std::min(lo.x, pts[i].x), std::min(lo.y, pts[i].y), std::min(lo.z, pts[i].z)};
        hi = {std::max(hi.x, pts[i].x), std::max(hi.y, pts[i].y), std::max(hi.z, pts[i].z)};
    }
    Subject s;
    s.middle = (lo + hi) * 0.5f;
    float r = 0.0f;
    for (int i = 0; i < n; ++i) r = std::max(r, cine_math::length(pts[i] - s.middle));
    s.radius = std::clamp(r + 0.05f, 0.7f, 2.2f);
    return s;
}

struct View { Vec3 pos{}; float pitch = 0.0f, yaw = 0.0f; };

inline float covered(float aspect) { return std::clamp(kPanel / aspect, 0.0f, 0.6f); }

// turn: the way from the people to the camera; tilt: how far above them it stands (both radians); zoom: 1 = all in view
inline View place(const Subject& s, float turn, float tilt, float zoom, float aspect) {
    const float t = std::tan(kFov * 0.5f * cine_math::kDeg2Rad);
    const float dist = s.radius * 1.15f / (t * std::min(1.0f, aspect * (1.0f - covered(aspect)))) * zoom;
    const Vec3 out = cine_math::pitchYawToDir(tilt, turn);
    View v;
    v.yaw = cine_math::wrapPi(turn + cine_math::kPi);
    v.pitch = -tilt;
    const Vec3 right{std::cos(v.yaw), std::sin(v.yaw), 0.0f};
    v.pos = s.middle + out * dist - right * (covered(aspect) * dist * t * aspect);
    return v;
}
}  // namespace ostim::menu_cam
