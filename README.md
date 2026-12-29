# Immersive OStim

A changed version of [OStimGTA](https://github.com/charleskleinman/OStimGTA) by **charleskleinman**, for the story mode of **Leonida**. OStim's scenes, but with the game's own
wheel, button prompts and camera in place of a window over the screen.

> **This is vibecoded.** All of the code was written by Claude (Anthropic's AI). MasterRoshiHehe decided what it should do
> and tried it in the game. No human has reviewed it line by line.

> **Not affiliated with the rightful copyright owners.** Unofficial, free fan project. The names and content of Leonida belong
> to their owners, who reserve all rights to them. No game files are included. Offline story mode only.

> **Adults only (18+), explicit content.** Everybody in a scene is an adult. OStimGTA's checks that keep minors and animals out are unchanged and stay.

This is a fork. It only has the files that were changed, so you need the original OStimGTA too.

## What is different from OStimGTA

- **OStim mode.** Pick OStim in the MODS tab of the L1 wheel. Small button prompts appear at the lower right: **Square** opens the menu, hold **Circle** leaves.
- **The game's own wheel.** In OStim mode, L1 shows who to start with, and in a scene what can come next and everybody's clothes.
- **The menu looks like the game.** It opens in RaceMenu's layout, and she stands beside it.
- **Scenes begin and end naturally.** Everybody walks to their place, moves into the first pose and stands up again at the end.
- **Planned moves between poses.** Hips lead, hands and feet stay where they rest until it is their turn, and bodies go round each other.
- **Furniture.** Hold **L2** and look at a bed or a chair. **Square** goes there, **R2** goes there hand in hand.
- **Switch between people.** Hold **D-pad right** in a scene and press **R1**, as when you change between Jason and Lucia. A short press still makes the scene faster.
- **Lucia talks.** In scenes she says some of her own lines from the game, with a face that fits. Which line comes when is in a text file you can change.
- **Trouble ends the scene.** A hit, a fight or the police, and the game takes over again.
- **Everybody starts dressed.** Clothes only come off when the scene needs it.
- **Excitement bars** stand under the game's own bars, in the same style.
- A scene starts in the camera you were in, and the game's cinematic camera works.

## You need

| What | Version |
|---|---|
| Leonida, Xbox Series version, running on PC through a runtime | **1.0.2.1** |
| [VISE](https://github.com/letilav0/VISE), with `enable_overlay=true` in `vise.ini` | played on **1.2.1** |
| [OStimGTA](https://github.com/charleskleinman/OStimGTA/releases/tag/v5.8.0.1), installed with its installer and at least its base animation pack | **5.8.0.1** |
| [Open RaceMenu Port](https://github.com/MasterRoshiHehe/Open-RaceMenu-Port), which needs [Immersive Bodies](https://github.com/MasterRoshiHehe/Immersive-Bodies) | **0.22.5** or newer |
| [Immersive Mod Wheel](https://github.com/MasterRoshiHehe/Immersive-Mod-Wheel) | **0.3.0** |
| A controller | |

No animation packs are included. Get them through OStimGTA's installer, and mind each pack's own licence.

## Install

1. Close the game and back up your save.
2. Install everything from the table, and check that OStimGTA works.
3. Find the folder your `OStimGTA.asi` is in now (`mods` or `plugins`) and keep a copy of that file.
4. Download the zip from this page's **Releases**. Copy `OStimGTA.asi` over yours in that folder, put `OStimGTA.voices.txt` beside it, and keep the `OStimGTA` folder beside it.
5. Copy `immersive_ostim.asi` into `plugins`, and what is in `scripts` into `scripts`, in your VISE folder (the folder with `vise_core.dll` in it).

`OStimGTA.asi` and `immersive_ostim.asi` belong together. Don't mix versions, and don't let OStimGTA's installer put its own `OStimGTA.asi` back.

To remove it, put your copy of `OStimGTA.asi` back and delete `OStimGTA.voices.txt`, `plugins\immersive_ostim.asi`, `scripts\immersive_ostim.luau` and the folder
`scripts\immersive_ostim`.

### Her lines

`OStimGTA.voices.txt` has one row for each line: when, with whom, which face, and the code of the recording in the game. How to edit it is written at its
top. It is read again within two seconds after you save it. Put `#` in front of a row to switch that line off. **Spoken lines** in OStim's settings turns
all of them off. Only Lucia has lines so far, and what she says is not written in the file.

### Settings that go well with it

In `OStimGTA.ini`, with the game closed:

```ini
enableBodyPhysics=false
hairClothFix=0
gamepadMenuChord=LB+BACK
```

The first two leave body and hair movement to Immersive Bodies and the game. The third keeps L1 + R1 free for the wheel.

## Good to know

- **State:** the menu, OStim mode, the wheel, furniture and the planned moves work in game. **Not confirmed in play yet:** the spoken lines (0.8.0), switching between people with
  D-pad right, and L2 without lock-on (0.7.0).
- OStim's menu key on the keyboard is now **Numpad \***. You can change it in the menu.
- Without RaceMenu, OStim shows its own window again.
- People walk in a straight line. If something is in the way, they are put in place after a while.
- New switches in OStim's settings: natural pose changes, walk to their places first, trouble ends the scene. All are on. "Test: upper body only, alone" is off.
- It is made for OStimGTA 5.8.0.1. The changes in 5.8.0.2 are not in it.

## Where the source is

- The changed OStimGTA is on the branch [`immersive-5.8.0.1`](https://github.com/MasterRoshiHehe/Immersive-OStimLeonida/tree/immersive-5.8.0.1).
  [See every change to the original](https://github.com/MasterRoshiHehe/Immersive-OStimLeonida/compare/f0d6e7d1d514594319536003a97f18beda5315bd...immersive-5.8.0.1). The same changes are in
  `immersive/patch/ostimgta-5.8.0.1-immersive.patch`.
- `immersive/plugin` is the plugin `immersive_ostim.asi`, `immersive/scripts` the script and pictures, `immersive/tests` the tests.
- `src`, `tools`, `docs` and the rest on this branch are the original OStimGTA, unchanged.

**Build:** `immersive/patch/build.sh` builds `OStimGTA.asi` from that branch with clang-cl and the Windows SDK. `immersive/plugin/build.sh` builds the
plugin with MinGW and VISE's headers. The paths in both are those of the machine they were made on. The tests ran under Wine.

## Settings for mods by others

The version is the one it is played with. Others may work too. Close the game before you change an `.ini`.

| Mod | What happens | Settings |
|---|---|---|
| [VISE](https://github.com/letilav0/VISE) (1.2.1) | It draws the bars. | In `vise.ini`: `enable_overlay=true` |
| [OStimGTA](https://github.com/charleskleinman/OStimGTA) (5.8.0.1) | This is a changed version of it. | In `OStimGTA.ini`: `enableBodyPhysics=false`, `hairClothFix=0` and `gamepadMenuChord=LB+BACK`, explained under Install |

## Works together with

- **[Open RaceMenu Port](https://github.com/MasterRoshiHehe/Open-RaceMenu-Port)**: OStim's menu opens in RaceMenu's layout. Without it OStim shows its own window.
- **[Immersive Mod Wheel](https://github.com/MasterRoshiHehe/Immersive-Mod-Wheel)**: OStim mode starts from the MODS tab, and the wheel then shows people, positions and clothes.
- **[Immersive Needs](https://github.com/MasterRoshiHehe/Immersive-Needs)**: OStim's bars line up below the ones for hunger and thirst. Optional.

## My other Leonida mods

- [Immersive Bodies](https://github.com/MasterRoshiHehe/Immersive-Bodies): CBBE bodies with physics, soft breasts, muscles that grow and body presets
- [Immersive Clothing](https://github.com/MasterRoshiHehe/Immersive-Clothing): keeps clothes out of her body and out of each other
- [Open RaceMenu Port](https://github.com/MasterRoshiHehe/Open-RaceMenu-Port): a character editor and outfit menu
- [More Outfit Slots](https://github.com/MasterRoshiHehe/More-Outfit-Slots): more places to save outfits, on the phone
- [Immersive Keep Outfit](https://github.com/MasterRoshiHehe/Immersive-Keep-Outfit): she keeps her outfit after loading and after missions
- [Immersive Hair Growth](https://github.com/MasterRoshiHehe/Immersive-Hair-Growth): hair that grows with time
- [Immersive Gym Training](https://github.com/MasterRoshiHehe/Immersive-Gym-Training): each exercise trains its own muscles
- [Immersive Needs](https://github.com/MasterRoshiHehe/Immersive-Needs): hunger and thirst
- [Immersive Showers](https://github.com/MasterRoshiHehe/Immersive-Showers): a free camera in the shower, her own spoken lines, and a towel afterwards
- [Immersive Undress](https://github.com/MasterRoshiHehe/Immersive-Undress): clothes off and on in layers from the wheel, with animations
- [Immersive Shop Hours](https://github.com/MasterRoshiHehe/Immersive-Shop-Hours): shops close at night
- [Immersive Mod Wheel](https://github.com/MasterRoshiHehe/Immersive-Mod-Wheel): a MODS tab in the game's own wheel
- [Immersive Skate](https://github.com/MasterRoshiHehe/Immersive-Skate): Skate 3 skateboarding, with the board as a weapon too

## Credits

- **charleskleinman**: [OStimGTA](https://github.com/charleskleinman/OStimGTA) (GPL-3.0), the mod this is a changed version of. It has its own page, languages and support links. The OStim
  Standalone team and all pack authors are credited there and in [NOTICE.md](NOTICE.md).
- **Daniel Holden**: [Dead Blending](https://theorangeduck.com/page/dead-blending) (MIT), the idea behind the blend between poses.
- **letilav0**: [VISE](https://github.com/letilav0/VISE) and its documentation.
- **fxceless**: Lucia Emotes, the base of the tab in the wheel, and the RaceMenu port.
- **MasterRoshiHehe**: ideas, design and playtesting. **Claude**: code and text.

## Licence

GPL-3.0, see [LICENSE](LICENSE), as the original. It covers this mod, not the game.
