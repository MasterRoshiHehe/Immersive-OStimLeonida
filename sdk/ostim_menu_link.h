// sdk/ostim_menu_link.h - lets another plugin be OStimGTA's menu (C ABI, version 1).
// Not part of the original OStimGTA: added by the Immersive OStim fork. Used by both sides.
//
//   auto get = (OmlGetFn)GetProcAddress(ostimModule, OML_EXPORT);
//   const OmlApi* api = get ? get(OML_VERSION) : nullptr;
//
// While OML_HOST_WHEEL is set (the game's wheel is open for the host) OStim does nothing with the pad.
// The host calls SetHost() at least once a second. While it does, OStimGTA draws nothing of its own and opens no
// window: what would have opened one is kept for TakeOpenRequest(). When the calls stop, OStimGTA is itself again.
// Every function may be called from any thread. Changes are queued and run on OStimGTA's script fiber, with all
// its own checks (living adults only).
//
// SPDX-License-Identifier: GPL-3.0-only
#ifndef OSTIM_MENU_LINK_H
#define OSTIM_MENU_LINK_H
#include <stdint.h>

#define OML_VERSION 1u
#define OML_EXPORT  "OStimGTA_GetMenuLink"

// Commands of OStimGTA's own menu, by the names of ui::UiCommandType (its comments say what the numbers mean).
#define OML_COMMANDS(X) \
    X(START_2P_SCENE) X(START_3P_SCENE) X(START_1P_SOLO) X(START_CAST_PRESET) X(END_SCENE) X(NAVIGATE_SCENE) \
    X(JUMP_TO_SCENE) X(SPEED_DELTA) X(TOGGLE_UNDRESS) X(CLEAN_ACTORS) X(SWAP_ROLES) X(TOGGLE_FREECAM) \
    X(TOGGLE_CINEMATIC_CAM) X(TOGGLE_AUTOMODE) X(TRIGGER_PULLOUT) X(SCAN_FURNITURE) X(SELECT_FURNITURE) \
    X(ALIGN_ADJUST) X(ALIGN_COPY_STAGES) X(ALIGN_RESET) X(ALIGN_SAVE) X(SCENE_SHIFT) X(SCENE_SHIFT_RESET) \
    X(DUMP_SKELETON) X(SET_REMEMBER_APPEARANCE) X(APPLY_APPEARANCE_PRESET) X(DELETE_APPEARANCE_PRESET) \
    X(SAVE_ACTOR_CHARACTER) X(REPLACE_SCENE_ACTOR) X(ADD_SAVED_ACTOR_TO_SCENE) X(REMOVE_SCENE_ACTOR) \
    X(RESTORE_PLAYER_TO_SCENE) X(RENAME_SAVED_CHARACTER) X(DELETE_SAVED_CHARACTER) X(TOGGLE_SAVED_CHAR_GENDER) \
    X(SET_ACTOR_BODY_MORPH) X(SET_ACTOR_VOICE_VOLUME) X(SET_ACTOR_ERECTION) X(SAVE_CAST_PRESET) X(APPLY_CAST_PRESET) \
    X(RENAME_CAST_PRESET) X(DELETE_CAST_PRESET) X(TOGGLE_PHOTOMODE) X(PHOTO_STEP_FRAME) X(PHOTO_ADJUST_ROLL) \
    X(PHOTO_SET_DOF) X(PHOTO_SET_FACIAL) X(PHOTO_RESET_ALL) X(LIGHT_SET_AUTO) X(LIGHT_CUSTOM_OP) X(SEQ_PLAY) \
    X(SEQ_PAUSE) X(SEQ_SKIP) X(SEQ_STOP) X(SEQ_LOOP) X(SEQ_DURATION_SCALE) X(SEQ_RECORD) X(SEQ_RELOAD) X(SEQ_DELETE) \
    X(SEQ_EDIT_LOOP) X(SEQ_EDIT_SCALE_ALL) X(SEQ_EDIT_STEP_DUR) X(SEQ_EDIT_STEP_CLIMAX) X(SEQ_EDIT_STEP_DEL) \
    X(TOGGLE_CLOTH_SLOT) X(APPLY_UNDRESS_PRESET) X(SAVE_UNDRESS_PRESET) X(DELETE_UNDRESS_PRESET) X(FLUID_APPLY) \
    X(FLUID_CLEAR)
enum {
#define X(n) OML_##n,
    OML_COMMANDS(X)
#undef X
    OML_COMMAND_COUNT
};

// What was asked for (TakeOpenRequest)
enum { OML_OPEN_NONE = -1, OML_OPEN_MAIN = 0, OML_OPEN_ANIMATIONS, OML_OPEN_POSITION, OML_OPEN_PHOTO, OML_OPEN_OTHER };
enum { OML_CAM_GAME = 0, OML_CAM_FREE = -1, OML_CAM_DIRECTOR = -2 };  // 1.. = through the eyes of person 1..
enum { OML_HOST_MENU_UP = 1, OML_HOST_PROMPTS = 2, OML_HOST_WHEEL = 4 };  // SetHost
enum { OML_HINT_SCENE = 1, OML_HINT_CAMERA_LIST = 2, OML_HINT_DIRECTOR = 4, OML_HINT_B = 8, OML_HINT_PEOPLE = 16 };  // Hints: a scene runs, D-pad down is held in it, Director is on, Circle / B is held by itself; D-pad right is held: which person is it about
// Look: what the camera looks at while L2 / LT is held, and what goes on with it. The lowest byte is the kind.
enum { OML_LOOK_BED = 1, OML_LOOK_BENCH, OML_LOOK_CHAIR, OML_LOOK_TABLE, OML_LOOK_WALL,
       OML_LOOK_HELD = 0x100,      // L2 is held
       OML_LOOK_PAIR = 0x200,      // two or more could walk there hand in hand
       OML_LOOK_CHOSEN = 0x400,    // no scene yet: the next one starts there
       OML_LOOK_WALKING = 0x800 }; // they stand up, walk, sit down
enum { OML_SWITCH = 0, OML_SLIDER, OML_LIST };                          // kinds of a setting
enum { OML_APP_NIPPLES = 0, OML_APP_AREOLA, OML_APP_GENITALS, OML_APP_PACK, OML_APP_PUBIC };

enum { OML_MAX_ACTORS = 8, OML_MAX_NAV = 48, OML_MAX_SPOTS = 48, OML_MAX_SAVED = 200, OML_MAX_PRESETS = 64,
       OML_MORPHS = 37, OML_SLOTS = 10 };

typedef struct OmlCommand {     // the fields of ui::UiCommand
    int32_t type, intArg, subArg, intValue, intValue2, boolValue;
    float   floatArg;
    char    str[200];
} OmlCommand;

typedef struct OmlLooks { int32_t nipples, areola, genitals, pack, pubic; } OmlLooks;

typedef struct OmlActor {
    char     name[64];
    int32_t  isPlayer, isFemale, climaxing, afterglow, undressed, erection, bend, face;
    uint32_t worn, stripped;            // bits of the ten kinds of clothes
    float    excitement, voice;         // 0..100, -1 = as in the settings
    float    x, y, z, turn, tiltFwd, tiltSide, scale;
    float    morph[OML_MORPHS];
    uint64_t ped[2];                    // the game's own reference
    OmlLooks looks;
} OmlActor;

typedef struct OmlName { char name[64]; int32_t a, b; } OmlName;

typedef struct OmlState {
    uint32_t size;
    int32_t  ready, scenes;
    int32_t  active, actorCount, speed, speedCount, rolePerm, rolePerms, autoMode, camera, undressed, playerHidden;
    char     sceneId[160], sceneName[128], furniture[64];
    char     partner[64];               // the nearest adult, "" = nobody
    float    partnerDist;
    int32_t  partnersNear;
    float    shift[4];                  // left/right, forward/back, up/down, turn
    OmlActor actor[OML_MAX_ACTORS];
    int32_t  navCount;
    struct { char id[160], label[96]; } nav[OML_MAX_NAV];
    int32_t  spotCount;
    struct { int32_t index; float dist; char label[64]; } spot[OML_MAX_SPOTS];
    int32_t  savedCount;   OmlName saved[OML_MAX_SAVED];          // a = female, b = pieces
    int32_t  castCount;    OmlName cast[OML_MAX_PRESETS];         // a = people
    int32_t  looksCount;   OmlName looks[OML_MAX_PRESETS];        // a = built in
    int32_t  clothesCount; OmlName clothes[OML_MAX_PRESETS];      // a = built in
    OmlLooks defaultFemale, defaultMale;
    int32_t  rememberLooks;
    // Photo and light
    int32_t  frozen, dof, dofAuto, dofDirector, light, lightColour, lightFill;
    float    roll, dofDist, dofStrength, lightPower, lightRange, lightRim;
    struct { int32_t on, colour; float power, range; } lamp[3];
    // Sequences
    int32_t  seqCount, seqPlaying, seqStep, seqSteps, seqPaused, seqLoop, seqRecording, seqRecSteps;
    float    seqPace;
    uint32_t bannerId;
    char     banner[256];
    int32_t  person;                    // whose camera and choices these are; the player's again when the scene ends
} OmlState;

typedef struct OmlScene {
    char     id[160], name[128], pack[64], furniture[48];
    int32_t  people, stage, packIndex;  // stage: 0 = in no order, 1 first, 2 middle, 3 last
    uint32_t kinds;                     // 1 << category
} OmlScene;

typedef struct OmlSequence {
    char     name[96], pack[64], furniture[48];
    int32_t  people, steps, playable, seconds, loop, editable;
} OmlSequence;

typedef struct OmlStep { char scene[128]; float seconds; int32_t untilClimax, playable; } OmlStep;

typedef struct OmlSetting {
    int32_t id, tab, kind, percent;
    float   min, max, step, value, base;     // of a list: the number of the line, from 0
    char    name[128], unit[12];
    char    options[3000];                   // of a list: one line each
} OmlSetting;

typedef struct OmlPad {         // the pad as OStimGTA read it last
    uint32_t size, ticks;       // ticks: goes up by one each time it is read
    int32_t  connected;
    uint32_t held;              // OML_PAD_*
    float    lx, ly, rx, ry, lt, rt;
} OmlPad;
enum { OML_PAD_UP = 0x1, OML_PAD_DOWN = 0x2, OML_PAD_LEFT = 0x4, OML_PAD_RIGHT = 0x8, OML_PAD_L1 = 0x100, OML_PAD_R1 = 0x200,
       OML_PAD_A = 0x1000, OML_PAD_B = 0x2000, OML_PAD_X = 0x4000, OML_PAD_Y = 0x8000 };  // XInput's numbers

typedef struct OmlApi {
    uint32_t size, version;
    void     (*SetHost)(int32_t what);                       // OML_HOST_*: its menu is up; its button prompts are on
    void     (*DropHost)(void);
    int32_t  (*TakeOpenRequest)(void);
    int32_t  (*GetState)(OmlState* out);                     // out->size set; 1 = filled
    int32_t  (*Command)(const OmlCommand* c);
    void     (*SetCamera)(int32_t camera);
    int32_t  (*SetLooks)(int32_t who, int32_t what, int32_t value);   // who: person, -1 every woman, -2 every man
    int32_t  (*SaveLooks)(int32_t who, int32_t preset);               // preset -1 = a new one, -2 = put on all of that sex
    int32_t  (*SceneCount)(void);
    int32_t  (*GetScene)(int32_t i, OmlScene* out);
    int32_t  (*GetSequence)(int32_t i, OmlSequence* out);
    int32_t  (*GetStep)(int32_t sequence, int32_t i, OmlStep* out);
    int32_t  (*SettingCount)(void);
    int32_t  (*GetSetting)(int32_t i, OmlSetting* out);
    int32_t  (*SetSetting)(int32_t id, float value);
    int32_t  (*ResetSettings)(int32_t keys);                 // 1 = the keys, 0 = everything else
    // Names in OStimGTA's language, "" after the last
    const char* (*TabName)(int32_t i);
    const char* (*CategoryName)(int32_t i);
    const char* (*SlotName)(int32_t i);
    const char* (*AreaName)(int32_t i, int32_t* zone);
    const char* (*MorphName)(int32_t i, int32_t* channel, const char** heading);
    const char* (*LooksName)(int32_t what, int32_t female, int32_t player, int32_t i);   // i from 0 = automatic
    const char* (*FaceName)(int32_t i);
    const char* (*LightName)(int32_t i);
    const char* (*LightColour)(int32_t i);
    const char* (*TranslateNav)(const char* label);
    int32_t  (*Hints)(void);                                 // OML_HINT_*, cheap enough for every tick
    int32_t  (*GetPad)(OmlPad* out);                         // out->size set; 1 = filled
    int32_t  (*Look)(void);                                  // OML_LOOK_*
    void     (*GoThere)(int32_t handInHand);                 // to what is looked at; without a scene: choose it (again: not)
    void     (*SetPerson)(int32_t who);                      // see OmlState.person
} OmlApi;

typedef const OmlApi* (*OmlGetFn)(uint32_t version);
#endif
