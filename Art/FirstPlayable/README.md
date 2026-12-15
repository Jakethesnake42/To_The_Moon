# First-playable placeholder kit (cargo run)

**Status: placeholders, imported into Unreal under `/Game/Art/FirstPlayable/` (15 Dec 2026).** Built headless in Blender 5.2 from `build_first_playable.py`
against `Docs/ArtStyle.md`. Covers what the first playable cargo run needs: crates, the cargo hold, Gibby's Orbital
Depot dock, the fuel hose and the cockpit controls. Previews are in `Renders/`.

Rebuild everything (FBX, textures, .blend, renders) in about a minute:

```
"C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- Art/FirstPlayable
```

## How the colour works (the "palette texture" rule)

Every mesh uses one material and UVs that point at a swatch cell in `Textures/T_Palette_BaseColor.png` (8 x 4 cells,
16 px each). `Textures/T_Palette_RMA.png` has the same cells with R = roughness (0.8 / 0.5 / 0.2 bands), G = metallic
(Chrome Trim only), B = emissive mask (lamps, screens, the starburst). `Textures/Palette.csv` lists every index, hex
and UV centre. In Unreal, `M_Toon_Master` samples both textures with **Nearest** filtering, no mips and no sRGB on the
RMA texture. Change a swatch in the PNG and every asset recolours.

The CRT screen is the one exception: material slot 1 (`M_CRT_Screen`) with 0-1 UVs, for a render target.

## Assets (all FBX in metres, +Z up, collision included as `UCX_` boxes)

| Asset | What it is | Pivot / moving part |
| --- | --- | --- |
| SM_Crate_Standard (0.9 m) | Cream crate, teal band, box icon, Hi-Vis handles | Bottom centre |
| SM_Crate_Small (0.5 m) | One-hand standard crate | Bottom centre |
| SM_Crate_Fragile (0.7 m) | Sunset Haze band, wine-glass icon | Bottom centre |
| SM_Crate_Heavy (1.4 x 1.0 x 1.0 m) | Slate band and corner caps, weight icon, two-person lift | Bottom centre |
| SM_Crate_Live (0.9 x 0.8 x 0.8 m) | Teal band with Starlight pinstripes, vents, paw icon | Bottom centre |
| SM_Crate_Hazard (0.8 x 0.8 x 0.9 m) | Hazard-stripe band, red warning triangle | Bottom centre |
| SM_Hold_Segment | 4 m ribbed tunnel, 4 m wide, 3.4 m tall; tie-down rails, Hi-Vis D-rings, portholes, dome lights | Floor centre of the -X end; tiles every 4 m along X |
| SM_Hold_Bulkhead | End wall with a 1.8 x 2.3 m door opening, hazard-striped header, door button | Floor centre |
| SM_Hold_DoorLeaf | Sliding door with porthole and Hi-Vis handle | Bottom centre; slides along Y |
| SM_Dock_Platform | 10 x 8 m dock: tiled deck, three Signal Blue unload bays, edge lights, railings, docking collar on -Y, Googie pylon with starburst | Deck-top centre |
| SM_Dock_Clock | Flip-board dock clock on legs; four blank digit cards | Floor centre; face is -Y |
| SM_Fuel_Pump | Orange fuel cabinet, gauge, hose reel, nozzle holster, lit sign | Floor centre; front is -Y |
| SM_Fuel_Nozzle | Pistol nozzle, Hi-Vis grip, red trigger (1.5x real size) | The grip; spout +X, hose at -X |
| SM_Fuel_HoseSegment | 1 m of hose for a spline mesh or cable | Start of the segment (X = 0) |
| SM_Fuel_ShipPort | Hull fuel receptacle with a Go Green "connected" ring lamp | Hull surface; faces +X |
| SM_Cockpit_Console | Central console stack: slate body, walnut sloped panel, instrument hood | Floor centre; pilot at -X |
| SM_Ctrl_Lever_Base / _Handle | Throttle slot with red/yellow/green marks; lever | Handle rotates on local Y |
| SM_Ctrl_Toggle_Base / _Arm | Toggle switch | Arm flips on local Y (+/-25 deg) |
| SM_Ctrl_Button_Base / _Cap_Green / _Cap_HiVis | Push buttons | Cap sinks along local -Z |
| SM_Ctrl_Abort_Base / _Cap | Big red abort mushroom with hazard collar | Cap sinks along local -Z |
| SM_Ctrl_Dial_Face / _Needle | Dial with red/yellow/green zones | Needle rotates on local Z |
| SM_Ctrl_LaunchKey_Base / _LaunchKey | Launch key | Key turns 90 deg on local Z |
| SM_Ctrl_Stick_Base / _Stick | Floor flight stick | Stick tilts on local X and Y |
| SM_Ctrl_CRT | Rounded CRT with status lamps | Screen faces +Z |

Control parts are separate meshes so the gameplay code can move them (levers travel, switches flip, buttons sink,
needles swing, per the art guide). Mount them with local +Z out of the panel; `Source/FirstPlayable.blend` has the
full console layout to copy positions from.

## Import notes (re-run `import_to_unreal.py` in the editor after rebuilding)

- Target folder: `/Game/Art/FirstPlayable/` (`Meshes/`, `Textures/`, `Materials/`).
- FBX import (`import_to_unreal.py` does all this): Combine Meshes on, Convert Scene Unit on, Import Collision on (UCX), Generate Lightmap UVs on, Import Materials off; assign
  `MI_Palette` to slot 0 (and `MI_CRT_Screen` to slot 1 on the CRT).
- Textures: compression `UserInterface2D` or `VectorDisplacementmap`, filter Nearest, no mipmaps; RMA sRGB off.
- Crates simulate physics: use the UCX box only, never complex-as-simple. Masses come from physics-netcode and
  economy-designer (the mission plan says 10-200 kg).
- The hold, dock and console are static; their UCX boxes are walkable approximations.

## Style self-check

Palette only (every face samples a swatch). Roughness bands only. Smooth-shaded bevels on manufactured parts.
Reserved colours used for their meaning only: Hi-Vis on handles, grips, D-rings and the door button; Hazard Red on
the abort button, trigger and warning triangle; Go Green on ready lamps and the fuel-port ring; Signal Blue on the
unload bays (objectives) and dock edge lights. Hazard stripes on moving or dangerous parts (door header, gangway,
hazardous crate, abort collar). Square = cargo, round = the console's friendly controls, spiky = the starburst only.
