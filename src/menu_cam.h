// The camera beside the host's menu, see menu_cam_math.h. Script fiber only. (Fork: immersive-ostim.)
#pragma once
#include "menu_cam_math.h"
#include "natives.h"

namespace ostim {
class MenuCam {
public:
    struct Stick { float lx = 0, ly = 0, rx = 0, ry = 0; };
    bool isActive() const { return cam_ > 0; }

    void tick(float dt, const cine_math::ShotContext& ctx, bool inScene, Ped player, const Stick& s, bool degrees) {
        using namespace menu_cam;
        dt = std::clamp(dt, 0.0f, 0.1f);
        dropOld(false);
        const Subject want = around(ctx, {ctx.sceneCenter.x, ctx.sceneCenter.y, ctx.sceneCenter.z + (inScene ? 0.5f : -0.08f)});
        if (!isActive()) {
            now_ = want; zoom_ = zoomTo_ = 1.0f; tilt_ = tiltTo_ = 0.0f; reach_ = -1.0f;
            turn_ = ctx.sceneHeadingRad + 0.35f;  // in front of her, a little aside, as in RaceMenu
            if (inScene) {                        // a scene has no front: from the side the player looks from already
                const Vector3 g = nat::getGameplayCamCoord();
                const cine_math::Vec3 d = cine_math::Vec3{g.x, g.y, g.z} - want.middle;
                const float flat = std::sqrt(d.x * d.x + d.y * d.y);
                if (std::isfinite(flat) && flat > 0.3f && flat < 30.0f) {
                    turn_ = std::atan2(-d.x, d.y);
                    tilt_ = tiltTo_ = std::clamp(std::atan2(d.z, flat), -0.1f, 0.6f);
                }
            }
            turnTo_ = turn_;
        }
        // As in RaceMenu: the right stick turns and zooms. The left one goes up and down.
        turnTo_ += s.rx * dt * 2.4f;
        zoomTo_ = std::clamp(zoomTo_ * std::exp(-s.ry * dt * 1.1f), 0.35f, 1.9f);
        tiltTo_ = std::clamp(tiltTo_ + s.ly * dt * 1.1f, -0.35f, 1.35f);
        const float quick = cine_math::expAlpha(dt, 9.0f);
        turn_ += (turnTo_ - turn_) * quick;
        zoom_ += (zoomTo_ - zoom_) * quick;
        tilt_ += (tiltTo_ - tilt_) * quick;
        if (cine_math::length(want.middle - now_.middle) > 3.0f) { now_ = want; reach_ = -1.0f; }
        const float slow = cine_math::expAlpha(dt, inScene ? 1.5f : 6.0f);  // not up and down with every move
        now_.middle = cine_math::lerp(now_.middle, want.middle, slow);
        now_.radius += (want.radius - now_.radius) * slow;

        View v = place(now_, turn_, tilt_, zoom_, nat::getScreenAspectRatio());
        v.pos = beforeWalls(v, dt, player, inScene ? 1 : 17);  // in a scene the furniture is not in the way
        if (!isActive() && !create()) return;
        const auto a = [&](float r) { return degrees ? r * cine_math::kRad2Deg : r; };
        nat::setCamCoord(cam_, Vector3{v.pos.x, v.pos.y, v.pos.z}, false);
        nat::setCamRot(cam_, Vector3{a(v.pitch), 0.0f, a(v.yaw)}, 2, false);
        nat::setCamFov(cam_, menu_cam::kFov);
        if (fresh_) {
            fresh_ = false;
            nat::setCamActive(cam_, true);
            nat::renderScriptCams(true, true, 350, true, false, 0);
        }
        for (uint32_t h : {0xA987235Fu, 0xD2047988u}) nat::disableControlActionHash(0, h);  // the game's camera waits where it was
    }

    // otherCam: one of OStim's own cameras has the picture now
    void stop(bool otherCam) {
        if (isActive()) {
            dropOld(true);
            if (!otherCam) nat::renderScriptCams(false, true, 350, true, false, 0);
            old_ = cam_; oldAt_ = GetTickCount64() + (otherCam ? 0ULL : 600ULL);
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
    // Comes in at once and goes back out at 2.8 m a second.
    cine_math::Vec3 beforeWalls(const menu_cam::View& v, float dt, Ped player, int flags) {
        using cine_math::Vec3;
        const Vec3 from = now_.middle, d = v.pos - from;
        const float dist = cine_math::length(d);
        if (dist < 0.05f) return v.pos;
        const Vec3 end = from + d * ((dist + 0.14f) / dist), right{std::cos(v.yaw) * 0.08f, std::sin(v.yaw) * 0.08f, 0.0f};
        float free = dist;
        for (const Vec3& o : {Vec3{}, right, right * -1.0f, Vec3{0, 0, 0.08f}, Vec3{0, 0, -0.08f}}) {
            const Vec3 e = end + o;
            const int probe = nat::startSyncLosProbe(Vector3{from.x, from.y, from.z}, Vector3{e.x, e.y, e.z}, flags, player, 4);
            bool hit = false; Vector3 at{}, normal{}; Entity what{};
            if (probe == 0 || nat::getShapeTestResult(probe, hit, at, normal, what, false) != 2 || !hit) continue;
            const float l = cine_math::length(Vec3{at.x, at.y, at.z} - from);
            if (std::isfinite(l) && l > 0.05f) free = std::min(free, std::max(l - 0.14f, std::min(0.3f, dist)));
        }
        reach_ = reach_ < 0.0f || free <= reach_ ? free : std::min(free, reach_ + 2.8f * dt);
        return from + d * (reach_ / dist);
    }

    Cam   cam_ = 0, old_ = 0;
    ULONGLONG oldAt_ = 0, failedAt_ = 0;
    bool  fresh_ = false;
    menu_cam::Subject now_{};
    float turn_ = 0, turnTo_ = 0, tilt_ = 0, tiltTo_ = 0, zoom_ = 1, zoomTo_ = 1, reach_ = -1;
};
}  // namespace ostim
