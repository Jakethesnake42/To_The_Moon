# Asset survey: what's already on Jake's PC

**Status: done 15 Dec 2026, read-only.** Nothing was moved, copied or changed. Judged against `Docs/ArtStyle.md`
(low-poly 60s retro-future, clean image, fixed palette, no photo textures).

**Bottom line:** none of the visual packs on disk fit the look. They are all realistic PBR (post-apocalyptic,
military, modern city), and restyling them would mean remodelling them. The real wins are **audio** and
**placeholder animations**. All visual art is being made to the guide instead (first kit: `Art/FirstPlayable/`).

## Where I looked

- Fab / Epic vault cache: `C:\ProgramData\Epic\EpicGamesLauncher\VaultCache` (38 packs, plus `FabLibrary`)
- Unreal projects: `OneDrive\Documents\Unreal Projects` (AI_3rd_person_game, LyraStarterGame, MineField, MyProject,
  shooterProject, FirstPerson, CoverSystem, CitySubwayTrainModular, AAAGunshotSFXPack365Weap) and
  `OneDrive\Documents\FirstGame`
- `OneDrive\Documents\...TargetGameAssets` (course project), `Downloads` (models), `Projects\`, Tabletop Simulator mods
- No `.blend` files anywhere outside this repo.

## Fits, use as is

| Pack (Fab) | Use | Notes |
| --- | --- | --- |
| Body Falls Sounds | Passengers and crew falling, crates landing | Great fit for ragdoll chaos |
| Sci-Fi Robotics Sound Effects | Servos and mechanisms: doors, levers, docking clamps, the fuel reel | Pitch up for a cheerier feel |
| Action Game Sounds Pack | UI clicks, pickups, confirm/deny | Check each sound for "modern shooter" tone |
| LevelPrototyping (already in the project, from the UE template) | Greybox walls, ramps, doors | Fine for blockouts |

## Could work with restyling

| Pack | Idea | Cost / risk |
| --- | --- | --- |
| Ultra Dynamic Sky, Ultra Volumetrics | Launch-base sky and clouds, tuned to Earth Sky / Sunset Haze | Our skies are simple gradients; a custom gradient sky may be simpler and cheaper. Try it before buying into it |
| Interaction Animation (Vicon mocap), Movement Animation | Placeholder carry, push, pick-up, open-door and walk cycles for crew and passengers | Realistic mocap on the UE mannequin. Retarget to our 3-head-tall characters for prototyping, then replace with exaggerated, bouncy animation |
| Tavern Animations | Passenger idles: sitting, drinking, chatting (lounge and bar later) | Same retarget caveat |
| Atmospheric Sci-Fi Music vol. III | Space ambience under menus or the cruise | Modern and moody, not cheery 60s. Placeholder only |

## Doesn't fit

- **Realistic environments and props:** Post Apocalyptic Bundle, Safe House, Modular Survival Mega Bundle (characters),
  Future City (pipes and wires), City Subway Train, Apartment Tech Props and the Matrix-demo apartment, Buildings
  (modular elevator), PalmetroCity. Photo textures, grime and realism break the clean low-poly rule.
- **Realistic VFX:** explosions, dust and meteor VDBs, muzzle flash, Realistic Starter VFX. Volumetric and gritty;
  our effects should be flat, palette-coloured shapes. Useful only as timing reference.
- **Weapons and combat:** gunshot and bullet sound packs, rifle/pistol/crouch/injured/tense/GunFu/dodge/hit-reaction
  animations, parkour, climbing, cover system, dismemberment. Not this kind of game (and dismemberment is off-tone).
- **Lyra:** a good code reference (abilities, UI, experiences), but its art is a modern shooter.
- **TargetGameAssets** (sci-fi sniper, target): off-style, and course material with unclear terms.
- **Meshy AI models in Downloads** (mechs, post-apocalyptic rifles, backpacks): off-style, very dense (50-200 MB
  each). AI-generated rights depend on the Meshy plan they were made under.
- **Tabletop Simulator mod models:** other people's mod content with no license. Don't use.
- **Code/plugin packs** (Sliding Movement, Procedural Wind, MetaHuman Animator, Performance Capture): not art; judge
  them separately if gameplay wants them.

## Licenses

- **Fab Standard License:** allows use in commercial games (personal and professional tiers differ by revenue).
  You may not redistribute or resell the source assets, so **keep Fab content out of git** (import it locally, list
  it in `.gitignore`), the same way `Art/Reference/` is kept out. Some listings are Unreal-only, which is fine here.
  Before shipping, re-read the full Fab EULA: https://www.fab.com/eula and
  https://dev.epicgames.com/documentation/en-us/fab/licenses-and-pricing-in-fab
- **Lyra and UE template content:** covered by the Unreal Engine EULA; Unreal-only use, which is fine here.
- **Unknown or third-party (Tabletop mods, course assets):** no.
