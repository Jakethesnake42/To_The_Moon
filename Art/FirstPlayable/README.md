# First-playable placeholder kit (cargo run)

**Status: placeholders, imported into Unreal under `/Game/Art/FirstPlayable/` (15 Dec 2026).** Built headless in Blender 5.2 from `build_first_playable.py`
against `Docs/ArtStyle.md`. Covers what the first playable cargo run needs: crates, the cargo hold, Gibby's Orbital
Depot dock, the fuel hose and the cockpit controls. Previews are in `Renders/`.

Rebuild everything (FBX, textures, .blend, renders) in about a minute:

```
"C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- Art/FirstPlayable
```

Add `--only PassengerBoarding` after the folder to export FBX and render previews for that section only (the
whole kit is still built and the `.blend` saved; the other sections' FBX, renders and palette files are left alone).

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

## Passenger boarding (milestone 4, stage 7; built and imported 16 Dec 2026)

Section 6 of `build_first_playable.py`, from `Docs/Art/PassengerBoarding_Brief.md`. Previews:
`Renders/06_PassengerBoarding.png` (colour sheet: the six roster looks and the four hats, seats in both belt states
with the sign on and off, the bags, the gate set), `Renders/06_PassengerBoarding_Gray.png` (same sheet, luminance only,
for the value check) and `Renders/07_CabinMockup.png` (two hold segments: three rows of two seats, some belted, bags
in the rack). The grey-box people in the previews are preview-only stand-ins, not the mannequin; they are never exported.

| Asset | What it is | Pivot / facing | Tris | Collision |
| --- | --- | --- | --- | --- |
| SM_Pax_Hat_Fedora | Walnut fedora, Ink band, crown pinched at the front | Inner rim centre, front +X | 228 | none |
| SM_Pax_Hat_Pillbox | Teal pillbox, Starlight band and bow, tipped back 15 deg | Inner rim centre, front +X | 432 | none |
| SM_Pax_Hat_SunHat | Starlight sun hat, drooping 0.30 m brim, Sunset Haze band and tails | Inner rim centre, front +X | 452 | none |
| SM_Pax_Hat_Bowler | Regolith bowler, rolled brim, Ink band | Inner rim centre, front +X | 376 | none |
| SM_Cabin_Seat | Teal molded seat, 0.62 x 0.70 x 1.20 m: chrome legs, pinstriped cushion, cream antimacassar, armrests, label plate and Gibby badge on the back | Floor centre, passenger faces +X | 1,808 | 2 UCX: pan block 0.70 x 0.66 x 0.47 (floor to pan top), back box on the 12 deg tilt |
| SM_Cabin_Seat_BeltOpen | Strap halves over the pan edges, Hi-Vis tongues; slate lamp dome (r 0.05, on a 2 cm chrome stalk) on top of the back (off) | Same as the seat | 308 | none |
| SM_Cabin_Seat_BeltBuckled | Lap strap at `BELT_Z` 0.62 m with a round Go Green buckle; Go Green glow lamp (r 0.05) | Same as the seat | 332 | none |
| SM_Bag_CarryOn | Orange flight bag 0.45 x 0.30 x 0.20 m, cream band, badges on both long faces, Hi-Vis loop handle on +Y | Bottom centre | 1,192 | 1 UCX = body |
| SM_Bag_Suitcase | Teal hard case 0.70 x 0.45 x 0.25 m, cream seam, chrome bumpers and latches, Hi-Vis bar handle on +Y | Bottom centre | 872 | 1 UCX = body |
| SM_Bag_Trunk | Walnut steamer trunk 0.90 x 0.55 x 0.50 m, flat lid, slate bands, chrome corner caps and hasp, Hi-Vis bar handles on +/-X | Bottom centre | 1,196 | 1 UCX = body |
| SM_Gate_DepartureBoard | 3.2 x 0.3 x 3.4 m flip board: DEPARTURES header, three rows of 14 blank cards | Floor centre, face -Y | 1,919 | face + header, 2 legs |
| SM_Gate_BagDropMat | 2.8 x 1.0 m teal mat, cream border, BAG DROP + "YOUR LUGGAGE IS IN SAFE HANDS. OURS.", two boomerangs | Floor centre, text reads from -Y | 541 | 1 UCX = slab |
| SM_Gate_Sign | Googie GATE 1 / GOPHER SPACELINES sign on two legs, both faces, boomerang fin, glowing 8-ray starburst (short blunt paddle rays); sub-line "NOW DEPARTING EARTH. EVENTUALLY." on the -Y face | Floor centre, main face -Y | 2,284 | board, 2 legs |
| SM_Gate_GibbyPoster | Sandwich-board poster on a walnut A-frame, card tilted back 10 deg | Floor centre, face -Y | 1,313 | card box, leg footprint box |
| SM_Cabin_LuggageRack_Floor | 2.0 x 1.5 m cream plate, Signal Blue border and diamond, LUGGAGE text | Floor centre, aisle side -Y | 205 | 1 flat UCX |
| SM_Cabin_LuggageRack_Frame | 2.0 m chrome frame, open on -Y, mid rails at 0.9 m, hanging LUGGAGE sign | Floor centre, aisle side -Y | 1,146 | 4 posts + 3 mid rails (none on the top rails) |
| SM_Cabin_SeatBeltSign | 1.0 x 0.10 x 0.30 m slate housing, chrome bezel | Centre of the back (mounting) face, face -Y | 284 | 1 UCX = housing |
| SM_Cabin_SeatBeltSign_FaceOn | Lit face: Starlight glow, Ink icon and FASTEN / SEAT BELTS | Same as the housing | 604 | none |
| SM_Cabin_SeatBeltSign_FaceOff | Dark face: Panel Slate, Station Panel icon and text | Same as the housing | 604 | none |

**Two-state pairs** (sibling meshes with the same pivot: put both on the actor at the same transform, show one, hide
the other with one bool; no material swaps):

| State | Off / default | On |
| --- | --- | --- |
| Seat belt (on `SM_Cabin_Seat`) | `SM_Cabin_Seat_BeltOpen` | `SM_Cabin_Seat_BeltBuckled` |
| Seat belt sign (on `SM_Cabin_SeatBeltSign`) | `SM_Cabin_SeatBeltSign_FaceOff` | `SM_Cabin_SeatBeltSign_FaceOn` (optionally a small warm PointLight toggled with it) |

**Sockets** are exported in the FBX as `SOCKET_<name>` empties, so the importer makes them static-mesh sockets. Their
+X points out of the face toward the reader and +Z is up, so a `TextRender` attached with zero relative rotation
should read left to right; if one reads backwards, yaw it 180 on the component. TextRender colour Ink `#1B1B1F`,
horizontal alignment as listed, default engine font. If the sockets don't come through, use this table
(Blender metres; in Unreal multiply by 100 and flip the sign of Y, see Gotchas):

Imported 16 Dec 2026: all eight sockets come through. `import_to_unreal.py` cleans them up on every run: it renames
`Tag.001` / `Tag.002` (Blender's unique-name suffix) to `Tag`, and undoes the extra local roll of -90 the FBX importer
gives every empty, so the frames match the convention above (checked with a TextRender on the seat's Label: "1A" reads
upright). Use TextRender vertical alignment Center, or the text hangs above the plate. A face listed as -Y here faces
+Y in Unreal.

| Mesh | Socket | Location (m) | Faces | TextRender |
| --- | --- | --- | --- | --- |
| SM_Cabin_Seat | SitPoint | (-0.03, 0, 0.47) | +X | none (where the seated passenger's pelvis goes) |
| SM_Cabin_Seat | Label | (-0.413, 0, 1.045), tilted back 12 deg | -X | seat id ("1A"), 6 cm, centred |
| SM_Bag_CarryOn | Tag | (-0.075, 0.05, 0.201) | +Z (up), text runs along +X | two lines `L-01` / `PLOOM`, 2.5 cm, centred |
| SM_Bag_Suitcase | Tag | (-0.135, 0.13, 0.251) | +Z, text along +X | same |
| SM_Bag_Trunk | Tag | (0.30, 0.015, 0.501) | +Z, text along -Y (card points at the +X handle) | same |
| SM_Gate_DepartureBoard | Row1 / Row2 / Row3 | (-1.30, -0.15, 2.9 / 2.5 / 2.1) | -Y | row text, 0.18 m, left-aligned |

**Hats on the passenger:** add a `HatSocket` on the mannequin's `head` bone and attach the hat mesh with
NoCollision; tune the offset once by eye (the hat's pivot is the inner rim centre, which sits about 4.5 cm above the
head centre on a head of radius 0.11 m). Fixed looks per roster entry (design call, not random; P-05 and P-06 changed in art-director's review so no two
looks match in grayscale):

| Id | Name | Body MI | Hat |
| --- | --- | --- | --- |
| P-01 | Mrs. Dorothy Ploom | MI_Pax_Regolith | SM_Pax_Hat_Pillbox |
| P-02 | Mr. Chet Vandersnoot | MI_Pax_SunsetHaze | SM_Pax_Hat_Fedora |
| P-03 | Bev Kowalski | MI_Pax_PanelSlate | SM_Pax_Hat_SunHat |
| P-04 | Dr. Ambrose Fitch | MI_Pax_WalnutVeneer | SM_Pax_Hat_Bowler |
| P-05 | Gladys Okafor | MI_Pax_WalnutVeneer | SM_Pax_Hat_Pillbox |
| P-06 | Hank Pemberton | MI_Pax_StationPanel | SM_Pax_Hat_Bowler |

**Passenger body material:** `M_Pax_Placeholder` samples `T_Palette_BaseColor` and `T_Palette_RMA` at a constant UV
(vector parameter `SwatchUV`, R = U, G = V in Unreal's top-down texture space, so `1 - V` from `Palette.csv`). The
five `MI_Pax_*` set `SwatchUV` to Regolith (0.9375, 0.625), Sunset Haze (0.4375, 0.625), Panel Slate (0.1875, 0.875),
Walnut Veneer (0.8125, 0.875) and Station Panel (0.6875, 0.625). Apply the MI to every material slot of
`SKM_Manny_Simple` / `SKM_Quinn_Simple` on `APassengerCharacter`. The material has Used with Skeletal Mesh on.

**Lit sign material:** `SM_Cabin_SeatBeltSign_FaceOn` uses `MI_Palette_Sign` (child of `M_Toon_Master`,
EmissiveStrength 1.5 instead of 6) on slot 0; at 6x the glow swallows the thin Ink text.

**Triangle savings (review fix 4):** baked text lines with a cap height under 0.08 m use curve resolution 1 instead
of 2, and Gibby badges under radius 0.1 m use 12 segments instead of 16.

**Placement notes:** the belt strap on `_BeltBuckled` floats at 0.62 m over an empty seat on purpose (it rides on the
seated passenger's thighs); retune `BELT_Z` in the script against the real seated pose. Keep the rack frame's wall-side
posts at least 0.15 m off the hold wall. Bags are placed resting on their studs (z = 0 is the bottom of the UCX).

## Import notes (re-run `import_to_unreal.py` in the editor after rebuilding)

Import just the passenger boarding set (19 meshes, plus `M_Pax_Placeholder`, the five `MI_Pax_*` and
`MI_Palette_Sign`; the palette textures, `M_Toon_Master` and every other mesh are left as they are):

```
py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set PassengerBoarding
```

It writes `import_report_PassengerBoarding.txt` (sizes, collision prims, sockets, MI swatch UVs). Without `--set` it
imports everything as before and writes `import_report.txt`.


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
