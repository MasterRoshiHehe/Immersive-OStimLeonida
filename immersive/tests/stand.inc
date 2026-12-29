inline void computeTargetPelvChar(const ActorPoseSlot& a,
                                  const float rootPos[3],
                                  const float rootRotDelta[4],
                                  float out[3]) {
    const float S       = (a.entityScale > 0.25f) ? a.entityScale : 1.0f;
    const float worldSc = a.sceneScale * a.actorScale * a.alignScale;
    const float scaledHtp[3] = {
        a.hipToPelvChar[0] * S,
        a.hipToPelvChar[1] * S,
        a.hipToPelvChar[2] * S,
    };
    float pivChar[3];
    math::qrot(rootRotDelta, scaledHtp, pivChar);
    out[0] = rootPos[0] * worldSc + pivChar[0];
    out[1] = rootPos[1] * worldSc + pivChar[1];
    out[2] = rootPos[2] * worldSc + pivChar[2];
}
inline float blendScale(const ActorPoseSlot& a) { return a.sceneScale * a.actorScale * a.alignScale; }
struct M { bool occ=true; struct {bool occupied=true; ActorPoseSlot pose;} slots_[1]; int findByPed(Ped) const {return 0;}

    struct StandPose {
        float   turn[SLOT_COUNT][4];
        uint8_t has[SLOT_COUNT];
        float   pelvis[3];             // the bone, in the world
        float   at[3], heading;        // the entity then
    };
bool keepStand(Ped ped, Vector3 at, float heading, StandPose& s) const {
        const int i = findByPed(ped);
        if (i < 0 || !slots_[i].occupied || !slots_[i].pose.active) return false;
        const ActorPoseSlot& a = slots_[i].pose;
        std::memset(s.has, 0, sizeof(s.has));
        if (!guardedWorldPos(a.skelObj, a.pelvisBoneIdx, s.pelvis)) return false;
        float off[SLOT_COUNT];
        for (float& o : off) o = 1.0f;
        for (int b = 0; b < a.boneCount; ++b) {
            const MappedBoneEntry& e = a.bones[b];
            // the spine has more bones than slots: the one that lies nearest to the slot speaks for it
            const bool  second = e.oanimSlotA != e.oanimSlotB && e.blendT > 0.5f;
            const int   slot   = second ? e.oanimSlotB : e.oanimSlotA;
            const float o      = e.oanimSlotA == e.oanimSlotB ? 0.0f : second ? 1.0f - e.blendT : e.blendT;
            float w[4], back[4], t[4], u[4];
            if (slot >= SLOT_COUNT || (s.has[slot] && o >= off[slot]) || !guardedWorldRot(a.skelObj, e.boneIdx, w)) continue;
            math::qconj(e.qBindObj, back);
            math::qmul(w, back, t);
            math::qmul(a.qBasisInv, t, u);
            math::qmul(u, a.qBasis, s.turn[slot]);
            qmath::normalize(s.turn[slot]);
            if (!std::isfinite(s.turn[slot][0] + s.turn[slot][1] + s.turn[slot][2] + s.turn[slot][3])) continue;
            s.has[slot] = 1;
            off[slot]   = o;
        }
        s.at[0] = at.x; s.at[1] = at.y; s.at[2] = at.z;
        s.heading = heading;
        return s.has[SLOT_PELVIS] && s.has[SLOT_SPINE2] && s.has[SLOT_L_THIGH] && s.has[SLOT_R_THIGH] &&
               std::isfinite(s.pelvis[0] + s.pelvis[1] + s.pelvis[2]);
    }
static void moveStand(StandPose& s, Vector3 to, float heading, const ActorPoseSlot& a) {
        static constexpr float kUp[3] = {0.0f, 0.0f, 1.0f};
        float q[4], c[4], t[4], d[3] = {s.pelvis[0] - s.at[0], s.pelvis[1] - s.at[1], s.pelvis[2] - s.at[2]}, r[3];
        blend::toQuat(kUp, heading - s.heading, q);
        math::qrot(q, d, r);
        s.pelvis[0] = to.x + r[0]; s.pelvis[1] = to.y + r[1]; s.pelvis[2] = to.z + r[2];
        math::qmul(a.qBasisInv, q, t);
        math::qmul(t, a.qBasis, c);
        for (int i = 0; i < SLOT_COUNT; ++i) if (s.has[i]) { math::qmul(c, s.turn[i], t); std::memcpy(s.turn[i], t, 16); }
        s.at[0] = to.x; s.at[1] = to.y; s.at[2] = to.z;
        s.heading = heading;
    }
static void standAsClip(const ActorPoseSlot& a, const StandPose& s, Vector3 at, float heading, float moves, SampledPose& o) {
        static constexpr float kUp[3] = {0.0f, 0.0f, 1.0f};
        const float S = a.entityScale > 0.25f ? a.entityScale : 1.0f;
        float q[4], t[4], c[4], v[3], bind[3];
        blend::toQuat(kUp, -heading, q);
        math::qmul(a.qBasisInv, q, t);
        math::qmul(t, a.qBasis, c);
        for (int i = 0; i < SLOT_COUNT; ++i) {
            o.hasSlot[i] = s.has[i];
            if (s.has[i]) { math::qmul(c, s.turn[i], o.qDelta[i]); qmath::normalize(o.qDelta[i]); }
        }
        std::memcpy(o.rootRotDelta, o.qDelta[SLOT_PELVIS], 16);
        o.hasSpine0Off = false;
        // Where the root bone would be if it had put the pelvis there
        const float d[3] = {s.pelvis[0] - at.x, s.pelvis[1] - at.y, s.pelvis[2] - at.z};
        blend::toQuat(kUp, -moves, q);
        math::qrot(q, d, v);
        math::qrot(a.rootBindRot, a.pelvisBindT, bind);
        for (int k = 0; k < 3; ++k) bind[k] += a.rootBindT[k];
        float turned[3];
        blend::toQuat(kUp, heading - moves, q);
        math::qrot(q, bind, turned);
        for (int k = 0; k < 3; ++k) v[k] = v[k] / S - turned[k];
        float r[3], pelv[3], htp[3] = {a.hipToPelvChar[0] * S, a.hipToPelvChar[1] * S, a.hipToPelvChar[2] * S}, piv[3];
        math::qrot(a.qBasisInv, v, r);
        for (int k = 0; k < 3; ++k) pelv[k] = r[k] * S + a.entityRootChar[k];
        math::qrot(o.rootRotDelta, htp, piv);
        const float w = blendScale(a) > 0.25f ? blendScale(a) : 1.0f;
        for (int k = 0; k < 3; ++k) o.rootPos[k] = (pelv[k] - piv[k]) / w;
        if (a.hasTilt) {  // the scene leans everything over later
            float back[4];
            math::qconj(a.tiltQ, back);
            math::qmul(back, o.rootRotDelta, t); std::memcpy(o.rootRotDelta, t, 16);
            for (int i = 0; i < SLOT_COUNT; ++i) if (o.hasSlot[i]) { math::qmul(back, o.qDelta[i], t); std::memcpy(o.qDelta[i], t, 16); }
        }
    }
static std::shared_ptr<const OAnimClip> stillClip(const SampledPose& p) {
        auto c = std::make_shared<OAnimClip>();
        c->name = "standing";
        c->header.numFrames = 1;
        c->header.fps = 30.0f;
        c->header.duration = 1.0f;
        c->header.flags = OANIM_FLAG_LOOPING;
        c->rootPos.assign(p.rootPos, p.rootPos + 3);
        c->rootRotDelta.assign(p.rootRotDelta, p.rootRotDelta + 4);
        for (uint32_t i = 0; i < SLOT_COUNT; ++i) {
            if (!p.hasSlot[i]) continue;
            int16_t q[4];
            qmath::quantizeI16Quat(p.qDelta[i], q);
            c->boneSlots.push_back(i);
            c->qDelta.insert(c->qDelta.end(), q, q + 4);
        }
        c->header.numBones = static_cast<uint32_t>(c->boneSlots.size());
        return c;
    }
};