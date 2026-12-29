// src/menu_link.h - what sdk/ostim_menu_link.h offers, done with UiOverlay's own tables, labels and commands.
// Added by the Immersive OStim fork. Included by OStimGTA.cpp only, after ui_overlay.h.
#pragma once
#include "menu_link_state.h"
#include "ui_overlay.h"

namespace ostim::ui {

struct MenuLink {
    using SK  = UiOverlay::SettingKind;
    using Cmd = UiCommandType;
    static inline UiOverlay* ui = nullptr;

    template <size_t N> static void put(char (&out)[N], const std::string& s) {
        size_t n = std::min(s.size(), N - 1);
        while (n > 0 && n < s.size() && (static_cast<unsigned char>(s[n]) & 0xC0u) == 0x80u) --n;  // no half letters
        std::memcpy(out, s.data(), n);
        out[n] = '\0';
    }
    static bool ru() { return i18n::getLang() == i18n::Lang::RU; }
    static OmlLooks looks(const FemaleAppearance& f) { return {f.nipples, f.areolaStyle, f.genitals, f.genitalPack, f.pubicStyle}; }
    static OmlLooks looks(const MaleAppearance& m) { return {0, -1, m.genitals, -1, m.pubicStyle}; }

    // ---- The host ----
    static void setHost(int32_t what) {
        const bool now = what & OML_HOST_MENU_UP;
        menu_link::g_prompts.store(what & OML_HOST_PROMPTS);
        menu_link::g_wheel.store(what & OML_HOST_WHEEL);
        if (now && !menu_link::g_menuUp.exchange(true)) menu_link::g_langRefresh.store(true);
        if (!now) menu_link::g_menuUp.store(false);
        const ULONGLONG t = GetTickCount64();
        const bool first = !menu_link::hosted();
        menu_link::g_beat.store(t ? t : 1);
        if (first && ui) ui->closeMenu();  // a window of its own that was still open
    }
    static void dropHost() {
        menu_link::g_menuUp.store(false);
        menu_link::g_prompts.store(false);
        menu_link::g_wheel.store(false);
        menu_link::g_beat.store(0);
        menu_link::g_openRequest.store(OML_OPEN_NONE);
    }
    static int32_t look() { return menu_link::hosted() ? menu_link::g_look.load(std::memory_order_relaxed) : 0; }
    static void goThere(int32_t hands) { menu_link::g_goThere.store(hands ? 1 : 0); }
    static void setPerson(int32_t who) { menu_link::g_personWanted.store(who); }
    static int32_t hints() { return menu_link::g_hints.load(std::memory_order_relaxed); }
    static int32_t getPad(OmlPad* o) {
        if (!o || o->size != sizeof(OmlPad)) return 0;
        std::lock_guard<std::mutex> lk(menu_link::g_padMtx);
        *o = menu_link::g_pad;
        o->size = sizeof(*o);
        return 1;
    }
    static int32_t takeOpenRequest() { return menu_link::g_openRequest.exchange(OML_OPEN_NONE); }

    // ---- State ----
    static int32_t getState(OmlState* o) {
        if (!ui || !o || o->size != sizeof(OmlState)) return 0;
        std::memset(o, 0, sizeof(*o));
        o->size = sizeof(*o);
        std::lock_guard<std::mutex> lk(ui->stateMtx_);
        const UiViewState& v = ui->view_;
        o->ready = v.engineReady; o->scenes = v.loadedSceneCount;
        o->active = v.sceneActive; o->actorCount = v.actorCount;
        o->speed = v.speedIndex; o->speedCount = v.speedCount;
        o->rolePerm = v.rolePermIndex; o->rolePerms = v.rolePermTotal;
        o->autoMode = v.autoModeActive; o->undressed = v.actorsUndressed; o->playerHidden = v.playerHiddenForScene;
        o->camera = v.freeCamActive ? OML_CAM_FREE
                  : v.cinematicCamMode == 1 ? OML_CAM_DIRECTOR
                  : v.cinematicCamMode == 2 ? v.cinematicPovIdx + 1 : OML_CAM_GAME;
        put(o->sceneId, v.sceneId); put(o->sceneName, v.sceneTitle); put(o->furniture, v.furnitureLabel);
        put(o->partner, v.hasNearestNpc ? v.nearestNpcName : std::string());
        o->partnerDist = v.nearestNpcDist; o->partnersNear = v.nearbyAdultNpcCount;
        o->shift[0] = v.sceneShiftX; o->shift[1] = v.sceneShiftY; o->shift[2] = v.sceneShiftZ; o->shift[3] = v.sceneShiftRot;
        o->actorCount = std::min<int>({static_cast<int>(v.actors.size()), OML_MAX_ACTORS});
        for (int i = 0; i < o->actorCount; ++i) {
            const ActorHudView& a = v.actors[static_cast<size_t>(i)];
            OmlActor& p = o->actor[i];
            put(p.name, a.label);
            p.isPlayer = a.isPlayer; p.isFemale = a.isFemale; p.climaxing = a.isClimaxing; p.afterglow = a.isAfterglow;
            p.undressed = a.isUndressed; p.erection = a.erectionOverride; p.face = v.actorFacialPreset[i];
            p.worn = a.wornSlotMask; p.stripped = a.strippedSlotMask;
            p.excitement = a.excitement; p.voice = a.voiceVolumeOverride;
            p.looks = a.isFemale ? looks(a.femaleApp) : looks(a.maleApp);
            for (int m = 0; m < OML_MORPHS && m < kBodyMorphChannelCount; ++m) p.morph[m] = a.bodyMorphs[m];
            p.ped[0] = a.ped.a; p.ped[1] = a.ped.b;
            p.scale = 1.0f;
            if (static_cast<size_t>(i) < v.alignSlots.size()) {
                const AlignSlotView& s = v.alignSlots[static_cast<size_t>(i)];
                p.x = s.offsetX; p.y = s.offsetY; p.z = s.offsetZ; p.turn = s.rotation;
                p.tiltFwd = s.tiltFwd; p.tiltSide = s.tiltSide; p.scale = s.scale; p.bend = s.sosBend;
            }
        }
        o->person = std::clamp(menu_link::g_person.load(), 0, std::max(0, o->actorCount - 1));
        o->navCount = std::min<int>({static_cast<int>(v.navItems.size()), OML_MAX_NAV});
        for (int i = 0; i < o->navCount; ++i) {
            const NavItemView& n = v.navItems[static_cast<size_t>(i)];
            put(o->nav[i].id, n.destinationId);
            put(o->nav[i].label, i18n::translateNavLabel((n.label.empty() ? n.destinationId : n.label).c_str()));
        }
        o->spotCount = std::min<int>({static_cast<int>(v.nearbyFurniture.size()), OML_MAX_SPOTS});
        for (int i = 0; i < o->spotCount; ++i) {
            const FurnitureSpotView& f = v.nearbyFurniture[static_cast<size_t>(i)];
            o->spot[i].index = f.spotIndex; o->spot[i].dist = f.distanceMeters;
            put(o->spot[i].label, f.label.empty() ? f.type : f.label);
        }
        o->savedCount = std::min<int>({static_cast<int>(v.savedChars.size()), OML_MAX_SAVED});
        for (int i = 0; i < o->savedCount; ++i) {
            const auto& s = v.savedChars[static_cast<size_t>(i)];
            put(o->saved[i].name, s.name); o->saved[i].a = s.isFemale; o->saved[i].b = s.pieceCount;
        }
        o->castCount = std::min<int>({static_cast<int>(v.castPresets.size()), OML_MAX_PRESETS});
        for (int i = 0; i < o->castCount; ++i) {
            put(o->cast[i].name, v.castPresets[static_cast<size_t>(i)].name);
            o->cast[i].a = v.castPresets[static_cast<size_t>(i)].actorCount;
        }
        o->looksCount = std::min<int>({static_cast<int>(v.appearancePresets.size()), OML_MAX_PRESETS});
        for (int i = 0; i < o->looksCount; ++i) {
            put(o->looks[i].name, UiOverlay::appearancePresetLabel(v.appearancePresets[static_cast<size_t>(i)]));
            o->looks[i].a = v.appearancePresets[static_cast<size_t>(i)].builtin;
        }
        o->clothesCount = std::min<int>({static_cast<int>(v.undressPresets.size()), OML_MAX_PRESETS});
        for (int i = 0; i < o->clothesCount; ++i) {
            put(o->clothes[i].name, v.undressPresets[static_cast<size_t>(i)].name);
            o->clothes[i].a = v.undressPresets[static_cast<size_t>(i)].builtin;
        }
        o->defaultFemale = looks(v.defaultFemale); o->defaultMale = looks(v.defaultMale);
        o->rememberLooks = v.rememberAppearance;
        o->frozen = v.photoFrozen; o->roll = v.cameraRollDeg; o->dof = v.dofEnabled; o->dofAuto = v.dofAutoFocus;
        o->dofDirector = v.dofDirectorEnabled; o->dofDist = v.dofManualDist; o->dofStrength = v.dofStrength;
        o->light = v.autoLightMode; o->lightColour = v.autoLightPreset; o->lightFill = v.autoLightCrotchFill;
        o->lightPower = v.autoLightIntensity; o->lightRange = v.autoLightRange; o->lightRim = v.autoLightRimStrength;
        for (int i = 0; i < 3; ++i) {
            o->lamp[i].on = v.customLights[i].enabled; o->lamp[i].colour = v.customLights[i].preset;
            o->lamp[i].power = v.customLights[i].intensity; o->lamp[i].range = v.customLights[i].range;
        }
        o->seqCount = v.sequences ? static_cast<int>(v.sequences->size()) : 0;
        o->seqPlaying = v.seqPlayingIdx; o->seqStep = v.seqStep; o->seqSteps = v.seqStepCount; o->seqPaused = v.seqPaused;
        o->seqLoop = v.seqLoop; o->seqRecording = v.seqRecording; o->seqRecSteps = v.seqRecSteps; o->seqPace = v.seqDurationScale;
        // A message is a new one when its end was set anew.
        if (!v.statusBanner.empty() && GetTickCount64() < v.statusBannerUntilMs) {
            o->bannerId = static_cast<uint32_t>(v.statusBannerUntilMs) | 1u;
            put(o->banner, v.statusBanner);
        }
        return 1;
    }

    // ---- Commands ----
    static int32_t command(const OmlCommand* c) {
        static constexpr Cmd kMap[] = {
#define X(n) Cmd::n,
            OML_COMMANDS(X)
#undef X
        };
        if (!ui || !c || c->type < 0 || c->type >= OML_COMMAND_COUNT) return 0;
        UiCommand u{};
        u.type = kMap[c->type];
        u.intArg = c->intArg; u.subArg = c->subArg; u.intValue = c->intValue; u.intValue2 = c->intValue2;
        u.boolValue = c->boolValue != 0;
        u.floatArg = std::isfinite(c->floatArg) ? c->floatArg : 0.0f;
        u.strArg.assign(c->str, strnlen(c->str, sizeof(c->str)));
        ui->pushCommand(std::move(u));
        return 1;
    }
    // The menu goes through its cameras one by one: game, eyes 1, director, eyes 2, ... So go as far as is needed.
    static void setCamera(int32_t want) {
        if (!ui) return;
        int now, n; bool freeCam;
        {
            std::lock_guard<std::mutex> lk(ui->stateMtx_);
            const UiViewState& v = ui->view_;
            freeCam = v.freeCamActive;
            n = static_cast<int>(v.actors.size());
            const int p = v.cinematicPovIdx;
            now = freeCam || v.cinematicCamMode == 0 ? 0 : v.cinematicCamMode == 1 ? 2 : p == 0 ? 1 : p + 2;
        }
        if (want == OML_CAM_FREE) {
            if (!freeCam) ui->pushCommand({Cmd::TOGGLE_FREECAM});
            return;
        }
        const int to = want == OML_CAM_GAME ? 0 : want == OML_CAM_DIRECTOR ? 2 : want == 1 ? 1 : want + 1;
        if (to < 0 || to > n + 1) return;
        if (freeCam) ui->pushCommand({Cmd::TOGGLE_FREECAM});
        for (; now != to; now += now < to ? 1 : -1) {
            UiCommand u{};
            u.type = Cmd::TOGGLE_CINEMATIC_CAM;
            u.intValue = now < to ? 1 : -1;
            ui->pushCommand(std::move(u));
        }
    }

    // ---- Anatomy ----
    struct Target { bool female = true; int slot = -1; FemaleAppearance f{}; MaleAppearance m{}; };
    static bool target(int32_t who, Target& t) {  // stateMtx_ held
        const UiViewState& v = ui->view_;
        t.slot = who;
        if (who >= 0) {
            if (!v.sceneActive || who >= static_cast<int>(v.actors.size())) return false;
            const ActorHudView& a = v.actors[static_cast<size_t>(who)];
            t.female = a.isFemale; t.f = a.femaleApp; t.m = a.maleApp;
        } else {
            t.female = who == -1; t.f = v.defaultFemale; t.m = v.defaultMale;
        }
        return true;
    }
    static int32_t setLooks(int32_t who, int32_t what, int32_t value) {
        if (!ui) return 0;
        std::lock_guard<std::mutex> lk(ui->stateMtx_);
        Target t;
        if (!target(who, t)) return 0;
        switch (what) {
            case OML_APP_NIPPLES:  t.f.nipples = value != 0; break;
            case OML_APP_AREOLA:   t.f.areolaStyle = value; break;
            case OML_APP_GENITALS: (t.female ? t.f.genitals : t.m.genitals) = value != 0; break;
            case OML_APP_PACK:     t.f.genitalPack = value; break;
            case OML_APP_PUBIC:    (t.female ? t.f.pubicStyle : t.m.pubicStyle) = value; break;
            default: return 0;
        }
        t.f.clamp(); t.m.clamp();
        UiViewState& v = ui->view_;
        if (who >= 0) { v.actors[static_cast<size_t>(who)].femaleApp = t.f; v.actors[static_cast<size_t>(who)].maleApp = t.m; }
        if (who < 0 || v.rememberAppearance) { if (t.female) v.defaultFemale = t.f; else v.defaultMale = t.m; }
        UiCommand u{};
        u.type = Cmd::SET_ACTOR_APPEARANCE; u.intValue = who; u.femApp = t.f; u.maleApp = t.m;
        ui->pushCommand(std::move(u));
        return 1;
    }
    static int32_t saveLooks(int32_t who, int32_t preset) {
        if (!ui) return 0;
        std::lock_guard<std::mutex> lk(ui->stateMtx_);
        Target t;
        if (!target(who, t)) return 0;
        const UiViewState& v = ui->view_;
        UiCommand u{};
        u.femApp = t.female ? t.f : v.defaultFemale; u.maleApp = t.female ? v.defaultMale : t.m;
        if (preset == -1) {
            u.type = Cmd::SAVE_NEW_APPEARANCE_PRESET;
        } else if (preset == -2) {
            if (who < 0) return 0;
            u.type = Cmd::APPLY_APPEARANCE_TO_GENDER; u.boolValue = t.female; u.femApp = t.f; u.maleApp = t.m;
        } else {
            if (preset < 0 || preset >= static_cast<int>(v.appearancePresets.size()) ||
                v.appearancePresets[static_cast<size_t>(preset)].builtin) return 0;
            u.type = Cmd::OVERWRITE_APPEARANCE_PRESET; u.intValue = preset;
        }
        ui->pushCommand(std::move(u));
        return 1;
    }

    // ---- Scenes and sequences ----
    static int32_t sceneCount() {
        if (!ui) return 0;
        std::lock_guard<std::mutex> lk(ui->stateMtx_);
        return ui->view_.allScenes ? static_cast<int32_t>(ui->view_.allScenes->size()) : 0;
    }
    static int32_t getScene(int32_t i, OmlScene* o) {
        if (!ui || !o) return 0;
        std::shared_ptr<const std::vector<SceneEntryView>> all;
        { std::lock_guard<std::mutex> lk(ui->stateMtx_); all = ui->view_.allScenes; }
        if (!all || i < 0 || i >= static_cast<int32_t>(all->size())) return 0;
        const SceneEntryView& s = (*all)[static_cast<size_t>(i)];
        std::memset(o, 0, sizeof(*o));
        put(o->id, s.sceneId); put(o->name, s.name); put(o->pack, s.modpack); put(o->furniture, s.furnitureType);
        o->people = s.actorCount; o->packIndex = s.packIndex; o->kinds = s.categoryMask;
        o->stage = s.stage == SceneStage::FIRST ? 1 : s.stage == SceneStage::MIDDLE ? 2 : s.stage == SceneStage::LAST ? 3 : 0;
        return 1;
    }
    static std::shared_ptr<const std::vector<SequenceEntryView>> seqs() {
        if (!ui) return nullptr;
        std::lock_guard<std::mutex> lk(ui->stateMtx_);
        return ui->view_.sequences;
    }
    static int32_t getSequence(int32_t i, OmlSequence* o) {
        const auto all = seqs();
        if (!all || !o || i < 0 || i >= static_cast<int32_t>(all->size())) return 0;
        const SequenceEntryView& s = (*all)[static_cast<size_t>(i)];
        std::memset(o, 0, sizeof(*o));
        put(o->name, s.name); put(o->pack, s.pack); put(o->furniture, s.furniture);
        o->people = s.actorCount; o->steps = static_cast<int32_t>(s.stepViews.size()); o->playable = s.playable;
        o->seconds = s.totalSec; o->loop = s.loop; o->editable = s.editable;
        return 1;
    }
    static int32_t getStep(int32_t q, int32_t i, OmlStep* o) {
        const auto all = seqs();
        if (!all || !o || q < 0 || q >= static_cast<int32_t>(all->size())) return 0;
        const auto& steps = (*all)[static_cast<size_t>(q)].stepViews;
        if (i < 0 || i >= static_cast<int32_t>(steps.size())) return 0;
        const SequenceStepView& s = steps[static_cast<size_t>(i)];
        std::memset(o, 0, sizeof(*o));
        put(o->scene, s.sceneName); o->seconds = s.durationSec; o->untilClimax = s.untilClimax; o->playable = s.playable;
        return 1;
    }

    // ---- Settings: every tab of SETTINGS_MENU, then the keys. The id is tab * 1000 + row ----
    static constexpr int kTabs = static_cast<int>(SettingsTab::COUNT);
    static const std::vector<DWORD>& keyChoices() {
        static const std::vector<DWORD> k = [] {
            std::vector<DWORD> v{0};
            for (DWORD c = 'A'; c <= 'Z'; ++c) v.push_back(c);
            for (DWORD c = '0'; c <= '9'; ++c) v.push_back(c);
            for (DWORD c = VK_F1; c <= VK_F12; ++c) v.push_back(c);
            for (DWORD c = VK_NUMPAD0; c <= VK_DIVIDE; ++c) v.push_back(c);
            for (DWORD c : {VK_OEM_1, VK_OEM_2, VK_OEM_3, VK_OEM_4, VK_OEM_5, VK_OEM_6, VK_OEM_7, VK_OEM_PLUS, VK_OEM_COMMA,
                            VK_OEM_MINUS, VK_OEM_PERIOD, VK_INSERT, VK_DELETE, VK_HOME, VK_END, VK_PRIOR, VK_NEXT})
                v.push_back(static_cast<DWORD>(c));
            return v;
        }();
        return k;
    }
    // The bars, hints and hide keys belong to the window that isn't drawn while there is a host.
    static bool ofOwnWindow(const UiOverlay::SettingItemDesc& d) {
        return d.bField == &OStimConfig::showExcitementBars || d.bField == &OStimConfig::matchBarColorToGender ||
               d.bField == &OStimConfig::showKeyHints || d.iField == &OStimConfig::gamepadBindToggleHud;
    }
    static bool ofOwnWindow(const UiOverlay::KeybindRow& k) {
        return k.field == &OStimConfig::keyToggleHud || k.field == &OStimConfig::keyHideAllUi;
    }
    static const std::vector<int>& settingIds() {
        static const std::vector<int> ids = [] {
            std::vector<int> v;
            for (int t = 0; t < kTabs; ++t) {
                int n = 0;
                const auto* items = UiOverlay::settingsTabItems(static_cast<SettingsTab>(t), n);
                for (int i = 0; i < n; ++i) if (!ofOwnWindow(items[i])) v.push_back(t * 1000 + i);
            }
            for (int i = 0; i < UiOverlay::kKeybindCount; ++i)
                if (!ofOwnWindow(UiOverlay::keybindRows()[i])) v.push_back(kTabs * 1000 + i);
            return v;
        }();
        return ids;
    }
    static int32_t settingCount() { return static_cast<int32_t>(settingIds().size()); }

    static int listSize(const UiOverlay::SettingItemDesc& d) {
        switch (d.kind) {
            case SK::VsuMode:           return 3;
            case SK::IntAutoCount:      return static_cast<int>(std::lround(d.maxVal)) + 1;
            case SK::GamepadMenuChord:  return gamepad::kChordCount;
            case SK::GamepadEndScene:   return gamepad::kEndBindCount;
            case SK::GamepadSpeedBind:  return gamepad::kSpeedPresetCount;
            case SK::GamepadActionBind: return gamepad::kBindCount;
            case SK::GamepadQuickAlign: return gamepad::kQuickAlignCount;
            default:                    return 0;
        }
    }
    static std::string listText(const UiOverlay::SettingItemDesc& d, int i) {
        using i18n::Str; using i18n::tr;
        switch (d.kind) {
            case SK::VsuMode:           return tr(i == 1 ? Str::VsuStaged : i == 2 ? Str::VsuBottomOnly : Str::VsuOff);
            case SK::IntAutoCount:      return i <= 0 ? tr(Str::LangAuto) : std::to_string(i);
            case SK::GamepadMenuChord:  return gamepad::menuChordLabel(i);
            case SK::GamepadEndScene:   return i == gamepad::kEndDisabled ? tr(Str::Off) : gamepad::endSceneBindLabel(i);
            case SK::GamepadSpeedBind:  return i == gamepad::kSpeedOff ? tr(Str::Off) : gamepad::speedBindLabel(i);
            case SK::GamepadActionBind: return i == gamepad::kBindNone ? tr(Str::Off) : gamepad::actionBindLabel(i);
            case SK::GamepadQuickAlign: return i == gamepad::kQuickAlignOff ? tr(Str::Off) : gamepad::quickAlignModeLabel(i);
            default:                    return {};
        }
    }
    static int voiceIndex(const std::vector<std::string>& all, const std::string& now) {
        for (size_t i = 0; i < all.size(); ++i) if (_stricmp(all[i].c_str(), now.c_str()) == 0) return static_cast<int>(i);
        return 0;
    }
    static int32_t getSetting(int32_t at, OmlSetting* o) {
        const auto& ids = settingIds();
        if (!ui || !o || at < 0 || at >= static_cast<int32_t>(ids.size())) return 0;
        std::memset(o, 0, sizeof(*o));
        const OStimConfig def{};
        const int id = ids[static_cast<size_t>(at)], tab = id / 1000, row = id % 1000;
        o->id = id; o->tab = tab; o->min = 0.0f; o->max = 1.0f; o->step = 1.0f;
        std::string lines;
        std::lock_guard<std::mutex> lk(ui->stateMtx_);
        const OStimConfig& c = ui->view_.settings;
        if (tab == kTabs) {
            const UiOverlay::KeybindRow& k = UiOverlay::keybindRows()[row];
            put(o->name, k.customEn ? (ru() ? k.customRu : k.customEn) : i18n::tr(k.labelId));
            o->kind = OML_LIST;
            const auto& keys = keyChoices();
            int now = -1, base = 0;
            for (size_t i = 0; i < keys.size(); ++i) {
                if (i) lines += '\n';
                lines += OStimConfig::vkToShortLabel(keys[i]);
                if (keys[i] == c.*(k.field)) now = static_cast<int>(i);
                if (keys[i] == def.*(k.field)) base = static_cast<int>(i);
            }
            if (now < 0) { now = static_cast<int>(keys.size()); lines += "\n" + OStimConfig::vkToShortLabel(c.*(k.field)); }
            o->value = static_cast<float>(now); o->base = static_cast<float>(base);
            put(o->options, lines);
            return 1;
        }
        int n = 0;
        const UiOverlay::SettingItemDesc& d = UiOverlay::settingsTabItems(static_cast<SettingsTab>(tab), n)[row];
        put(o->name, i18n::tr(d.labelId));
        if (d.kind == SK::Bool && d.bField) {
            o->kind = OML_SWITCH; o->value = c.*(d.bField); o->base = def.*(d.bField);
        } else if (d.fField) {
            o->kind = OML_SLIDER; o->min = d.minVal; o->max = d.maxVal; o->step = d.step;
            o->value = c.*(d.fField); o->base = def.*(d.fField); o->percent = d.kind == SK::FloatPct;
            using i18n::Str; using i18n::tr;
            put(o->unit, d.kind == SK::FloatRawPct ? "%" : d.kind == SK::FloatMult ? "x" : d.kind == SK::FloatDeg ? "\xC2\xB0"
                       : d.kind == SK::FloatSec ? tr(Str::UnitSec) : d.kind == SK::FloatMeters ? tr(Str::UnitMeters)
                       : d.kind == SK::FloatSpeed ? std::string(" ") + tr(Str::UnitMetersPerSec)
                       : d.kind == SK::FloatRate ? tr(Str::UnitPerSec) : std::string());
        } else if (d.kind == SK::Language) {
            o->kind = OML_LIST;
            for (int i = 0; i < i18n::kLangOptionCount; ++i) {
                if (i) lines += '\n';
                lines += i == 0 ? "auto" : i18n::optionIndexToConfigCode(i);
            }
            o->value = static_cast<float>(i18n::configCodeToOptionIndex(c.language));
        } else if (d.kind == SK::VoicePackFemale || d.kind == SK::VoicePackMale) {
            o->kind = OML_LIST;
            const bool f = d.kind == SK::VoicePackFemale;
            const auto& all = f ? ui->view_.voicePacksFemale : ui->view_.voicePacksMale;
            for (size_t i = 0; i < all.size(); ++i) { if (i) lines += '\n'; lines += all[i]; }
            if (all.empty()) lines = "default";
            o->value = static_cast<float>(voiceIndex(all, f ? c.voicePackFemale : c.voicePackMale));
        } else if (d.iField) {
            o->kind = OML_LIST;
            const int count = listSize(d);
            for (int i = 0; i < count; ++i) { if (i) lines += '\n'; lines += listText(d, i); }
            o->value = static_cast<float>(std::clamp(c.*(d.iField), 0, std::max(0, count - 1)));
            o->base = static_cast<float>(std::clamp(def.*(d.iField), 0, std::max(0, count - 1)));
        } else {
            return 0;
        }
        put(o->options, lines);
        return 1;
    }
    static int32_t setSetting(int32_t id, float value) {
        const auto& ids = settingIds();
        if (!ui || !std::isfinite(value) || std::find(ids.begin(), ids.end(), id) == ids.end()) return 0;
        const int tab = id / 1000, row = id % 1000, line = static_cast<int>(std::lround(std::clamp(value, -1e6f, 1e6f)));
        std::lock_guard<std::mutex> lk(ui->stateMtx_);
        OStimConfig& c = ui->view_.settings;
        if (tab == kTabs) {
            const auto& keys = keyChoices();
            if (line < 0 || line >= static_cast<int>(keys.size())) return 0;
            c.*(UiOverlay::keybindRows()[row].field) = keys[static_cast<size_t>(line)];
            ui->pushSaveConfigLocked();
            return 1;
        }
        int n = 0;
        const UiOverlay::SettingItemDesc& d = UiOverlay::settingsTabItems(static_cast<SettingsTab>(tab), n)[row];
        if (d.kind == SK::Bool && d.bField) {
            c.*(d.bField) = value != 0.0f;
        } else if (d.fField) {
            c.*(d.fField) = std::clamp(value, d.minVal, d.maxVal);
        } else if (d.kind == SK::Language) {
            if (line < 0 || line >= i18n::kLangOptionCount) return 0;
            std::snprintf(c.language, sizeof(c.language), "%s", i18n::optionIndexToConfigCode(line));
            i18n::applyConfigLanguage(c.language);
            ui->pushSaveConfigLocked();
            return 1;
        } else if (d.kind == SK::VoicePackFemale || d.kind == SK::VoicePackMale) {
            const bool f = d.kind == SK::VoicePackFemale;
            const auto& all = f ? ui->view_.voicePacksFemale : ui->view_.voicePacksMale;
            if (line < 0 || line >= static_cast<int>(all.size())) return 0;
            (f ? c.voicePackFemale : c.voicePackMale) = all[static_cast<size_t>(line)];
        } else if (d.iField) {
            c.*(d.iField) = std::clamp(line, 0, std::max(0, listSize(d) - 1));
        } else {
            return 0;
        }
        UiCommand u{};
        u.type = Cmd::APPLY_SETTINGS; u.configPayload = c;
        ui->pushCommand(std::move(u));
        return 1;
    }
    static int32_t resetSettings(int32_t keys) {
        if (!ui) return 0;
        std::lock_guard<std::mutex> lk(ui->stateMtx_);
        OStimConfig& c = ui->view_.settings;
        if (keys) {
            const OStimConfig def{};
            for (int i = 0; i < UiOverlay::kKeybindCount; ++i)
                c.*(UiOverlay::keybindRows()[i].field) = def.*(UiOverlay::keybindRows()[i].field);
        } else {
            const int chord = c.gamepadMenuChord;       // the buttons that open the menu stay as they are, and
            const bool physics = c.enableBodyPhysics;   // so does the switch that lets another body mod do the physics
            c.resetGameplayDefaults();
            c.gamepadMenuChord = chord;
            c.enableBodyPhysics = physics;
            i18n::applyConfigLanguage(c.language);
        }
        ui->pushSaveConfigLocked();
        return 1;
    }

    // ---- Names ----
    static const char* tabName(int32_t i) {
        return i < 0 || i > kTabs ? "" : i == kTabs ? (ru() ? "Клавиши" : "Keys") : settingsTabLabel(static_cast<SettingsTab>(i));
    }
    static const char* categoryName(int32_t i) {
        return i < 0 || i >= static_cast<int>(SceneCategory::COUNT) ? "" : categoryLabel(static_cast<SceneCategory>(i));
    }
    static const char* slotName(int32_t i) {
        return i < 0 || i >= vsu::kClothSlotCount ? "" : UiOverlay::clothSlotLabel(static_cast<vsu::ClothSlot>(i));
    }
    static const char* areaName(int32_t i, int32_t* zone) {
        if (i < 0 || i >= kFluidAreaCount) return "";
        if (zone) *zone = kFluidAreas[i].zone;
        return ru() ? kFluidAreas[i].ru : kFluidAreas[i].en;
    }
    static const char* morphName(int32_t i, int32_t* channel, const char** heading) {
        if (i < 0 || i >= UiOverlay::kBodyMorphTotalRows - 1) return "";  // the last row is the reset
        const auto& r = UiOverlay::bodyMorphRows()[i];
        if (channel) *channel = r.channelIdx;
        if (heading) *heading = UiOverlay::bodyMorphSectionName(i, ru());
        return ru() ? r.labelRu : r.labelEn;
    }
    static const char* looksName(int32_t what, int32_t female, int32_t player, int32_t i) {
        const int v = i - 1;
        if (i < 0) return "";
        switch (what) {
            case OML_APP_AREOLA: return v > 5 ? "" : UiOverlay::femaleAreolaLabel(v, player != 0);
            case OML_APP_PACK:   return v > 2 ? "" : UiOverlay::femalePackLabel(v, player != 0);
            case OML_APP_PUBIC:  return v > (female ? 3 : 2) ? "" : UiOverlay::pubicStyleLabel(female != 0, v);
            default:             return "";
        }
    }
    static const char* faceName(int32_t i)    { return i < 0 || i > 10 ? "" : UiOverlay::facialPresetLabel(i, ru()); }
    static const char* lightName(int32_t i)   { return i < 0 || i > 2 ? "" : UiOverlay::lightModeLabel(i, ru()); }
    static const char* lightColour(int32_t i) { return i < 0 || i > 4 ? "" : UiOverlay::lightPresetLabel(i, ru()); }
    static const char* translateNav(const char* s) { return s ? i18n::translateNavLabel(s) : ""; }

    static const OmlApi* api(uint32_t version) {
        static const OmlApi t = {
            sizeof(OmlApi), OML_VERSION, setHost, dropHost, takeOpenRequest, getState, command, setCamera, setLooks, saveLooks,
            sceneCount, getScene, getSequence, getStep, settingCount, getSetting, setSetting, resetSettings,
            tabName, categoryName, slotName, areaName, morphName, looksName, faceName, lightName, lightColour, translateNav, hints, getPad, look, goThere, setPerson,
        };
        return version == OML_VERSION ? &t : nullptr;
    }
};

}  // namespace ostim::ui
