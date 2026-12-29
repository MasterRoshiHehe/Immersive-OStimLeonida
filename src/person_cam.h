// The game's own camera, moved over to another person of the scene: the same distance, turn and zoom, controlled as
// always, only around them. Script fiber only. (Fork: Immersive OStim.)
#pragma once
#include <algorithm>
#include <cmath>
#include "cinematic_cam.h"
#include "natives.h"

namespace ostim {
class PersonCam {
public:
    bool isActive() const { return cam_ > 0; }

    // from / to: the chest of the player and of the person the camera goes to
    void tick(float dt, const cine_math::Vec3& from, const cine_math::Vec3& to, Ped player) {
        using cine_math::Vec3;
        dropOld(false);
        const Vector3 p = nat::getGameplayCamCoord(), r = nat::getGameplayCamRot(2);
        const float fov = nat::getGameplayCamFov();
        const Vec3 want = to - from;
        if (!std::isfinite(p.x + p.y + p.z + r.x + r.y + r.z + want.x + want.y + want.z) || cine_math::length(want) > 6.0f) return;
        if (!isActive()) over_ = want;
        over_ = cine_math::lerp(over_, want, cine_math::expAlpha(std::clamp(dt, 0.0f, 0.1f), 3.0f));  // not with every move
        Vec3 pos = beforeWall(from + over_, Vec3{p.x, p.y, p.z} + over_, player);
        if (!isActive() && !create()) return;
        nat::setCamCoord(cam_, Vector3{pos.x, pos.y, pos.z}, false);
        nat::setCamRot(cam_, r, 2, false);
        if (std::isfinite(fov) && fov > 5.0f && fov < 130.0f) nat::setCamFov(cam_, fov);
        if (fresh_) {
            fresh_ = false;
            nat::setCamActive(cam_, true);
            nat::renderScriptCams(true, true, 450, true, false, 0);
        }
    }

    // otherCam: one of OStim's own cameras has the picture now
    void stop(bool otherCam) {
        if (isActive()) {
            dropOld(true);
            if (!otherCam) nat::renderScriptCams(false, true, 450, true, false, 0);
            old_ = cam_; oldAt_ = GetTickCount64() + (otherCam ? 0ULL : 700ULL);
            cam_ = 0;
        }
        dropOld(false);
        failedAt_ = 0;
    }
    void shutdown() { stop(false); dropOld(true); }

private:
    bool create() {
        const ULONGLONG now = GetTickCount64();
        if (failedAt_ && now - failedAt_ < 5000) return false;
        const Cam c = nat::createCamera(joaat("DEFAULT_SCRIPTED_CAMERA"), false);
        if (c <= 0) { failedAt_ = now; return false; }
        cam_ = c; fresh_ = true;
        return true;
    }
    void dropOld(bool now) {
        if (old_ <= 0 || (!now && GetTickCount64() < oldAt_)) return;
        if (nat::doesCamExist(old_)) { nat::setCamActive(old_, false); nat::destroyCam(old_, false); }
        old_ = 0;
    }
    static cine_math::Vec3 beforeWall(const cine_math::Vec3& at, const cine_math::Vec3& pos, Ped player) {
        using cine_math::Vec3;
        const Vec3 d = pos - at;
        const float dist = cine_math::length(d);
        if (dist < 0.3f) return pos;
        const Vec3 end = at + d * ((dist + 0.14f) / dist);
        const int probe = nat::startSyncLosProbe(Vector3{at.x, at.y, at.z}, Vector3{end.x, end.y, end.z}, 1, player, 4);
        bool hit = false; Vector3 h{}, normal{}; Entity what{};
        if (probe == 0 || nat::getShapeTestResult(probe, hit, h, normal, what, false) != 2 || !hit) return pos;
        const float l = cine_math::length(Vec3{h.x, h.y, h.z} - at);
        return std::isfinite(l) && l > 0.05f ? at + d * (std::clamp(l - 0.14f, 0.3f, dist) / dist) : pos;
    }

    Cam   cam_ = 0, old_ = 0;
    ULONGLONG oldAt_ = 0, failedAt_ = 0;
    bool  fresh_ = false;
    cine_math::Vec3 over_{};
};
}  // namespace ostim
