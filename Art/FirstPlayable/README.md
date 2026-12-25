# First-playable placeholder kit (cargo run)

**Status: placeholders, imported into Unreal under `/Game/Art/FirstPlayable/` (15 Dec 2026).** Built headless in Blender 5.2 from `build_first_playable.py`
against `Docs/ArtStyle.md`. Covers what the first playable cargo run needs: crates, the cargo hold, Gibby's Orbital
Depot dock, the fuel hose and the cockpit controls. Previews are in `Renders/`.

Rebuild everything (FBX, textures, .blend, renders) in about a minute:

```
"C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- Art/FirstPlayable
```

Add `--only PassengerBoarding` (or `--only PassengerMoods`, `--only FlightDeck`, `--only DamageZones`, `--only AsteroidField`) after the folder to export FBX and render previews for that section only (the
whole kit is still built and the `.blend` saved; the other sections' FBX and renders are left alone, and the palette
files are rewritten only if the swatch list changed).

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
| SM_Ctrl_Button_Base / _Cap_Green / _Cap_HiVis | Push buttons. `_Cap_Green` is the Go Green lamp cell `GoGreen_Lamp` (cell 23) on `MI_Palette_Lamp` (F3 round 3 fix R3-1, was `GoGreen_Glow` on `MI_Palette`, which lit cyan-white with a halo); shared by the launch-ready, preflight-signed and arrival buttons | Cap sinks along local -Z |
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
| SM_Cabin_LuggageRack_Floor | 2.0 x 1.5 m cream plate, Signal Blue border and diamond, LUGGAGE text | Floor centre, aisle side -Y | 205 | 1 UCX block 2.0 x 1.5 x 0.20 m sunk into the floor (top flush with the plate at 0.015, bottom at -0.185) |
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
+Y in Unreal. It also resets every socket's relative scale to 1: the importer gives each one scale 100 (see the import
notes), which made anything attached with KeepRelativeTransform 100x too big.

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

**Rack floor collision (fix, 16 Dec 2026):** `SM_Cabin_LuggageRack_Floor`'s UCX was a 1.5 cm plate floating just over
the hold floor, and a bag got squeezed through both (Docs/Gotchas.md, "Thin floating collision"). It is now a 20 cm
block from z 0.015 (flush with the plate top) down to -0.185, into the floor; the visual mesh and pivot did not change.
Only `FBX/SM_Cabin_LuggageRack_Floor.fbx` was re-exported (`--only PassengerBoarding`, the section's other FBX and
renders restored to their previous bytes). Once it is re-imported, the level's stopgap `PX_LuggageRack_Collision` box
can be removed and the rack floor's collision turned back on.

## Passenger moods (milestone 4, stage 12; built 16 Dec 2026)

Section 7 of `build_first_playable.py` (`--only PassengerMoods`) and `build_mood_icons.py`, from
`Docs/Art/PassengerMoods_Brief.md`. Previews: `Renders/08_PassengerMoods_Icons.png` (+ `_Gray`: all eight icons at
256 px, at 32 px shown 4x and at true 32 px, on a Hull Cream strip and a Deep Space strip) and
`Renders/09_PassengerMoods.png` (+ `_Gray`: the dispenser front and 3/4 with cups, seats with the call lamp off and on
under the tallest hat and the widest brim, the belt switch plate OFF with the lens off and ON with it lit).

Rebuild the icons (plain system Python with Pillow, about 5 s; colours are read from `Textures/Palette.csv`):

```
python Art/FirstPlayable/build_mood_icons.py
```

Rebuild the meshes: the Blender command at the top with `--only PassengerMoods`.

**Icons** (`Textures/Icons/`, RGBA 256, straight alpha, drawn at 1024 and resized with LANCZOS; no text on any icon):

| Texture | Fill | Read in grayscale |
| --- | --- | --- |
| T_Mood_Happy | Go Green | U smile and two Starlight cheek dots |
| T_Mood_Fine | Hull Cream | flat mouth, nothing else |
| T_Mood_Uneasy | Hi-Vis Yellow | sideways eyes, wavy mouth, Starlight sweat drop over the rim (upper right) |
| T_Mood_Upset | Shuttle Orange | lidded eyes, frown, Panel Slate storm cloud over the rim (upper left) |
| T_Mood_Furious | Hazard Red | V brows, tight frown, Hi-Vis bolt over the rim (upper right) |
| T_Want_Drink / _Calm / _Stretch | Hull Cream thought bubble, Signal Blue diamond top right | cup with orange fizz / heart with two tremble strokes each side / arms-up stick figure (head r 70, ~350 tall). Calm and Stretch keep at least 64 px (at 1024) clear of the outline; the script prints the clearance. The two top bumps are uneven on purpose (even ones read as ears) |

Placement (editor-operator, gameplay-coder): face icon 0.35 m wide, centred 0.45 m above the head top; want bubble
0.40 m, beside the face on the reader's right; both always face the camera.

**Meshes:**

| Asset | What it is | Pivot / facing | Tris | Collision |
| --- | --- | --- | --- | --- |
| SM_Galley_FizzDispenser | Gibby Fizz: walnut cabinet with a taped FREE REFRESHMENT* card, cream counter, fountain body with an orange dome, GIBBY FIZZ header, Gibby badge, fizz porthole, Hi-Vis push paddle under a chrome nozzle, drip tray, chrome cup tube on +X with the bottom cup showing, taped-over coin slot on the -X side. 0.74 x 0.54 x 1.35 m | Floor centre; front -Y, back at +Y (keep 0.05 m off the wall) | 1,964 | 3 UCX: cabinet + counter 0.74 x 0.54 x 0.98, fountain body + dome 0.44 x 0.30 x 0.41, cup tube 0.11 x 0.11 x 0.36 |
| SM_Galley_Cup | Paper cup, 0.08 m: Starlight body, Hi-Vis grab band, orange fizz (stays put when it tumbles), rolled rim | Bottom centre, +Z up | 199 | 1 UCX convex hull: 8-sided frustum r 0.030 to 0.040, so it rolls |
| SM_Cabin_Seat_CallLampOff / _On | Chrome stalk from a plate on the rear of the seat back, elbow back to x -0.49, collar, diamond lens (0.08 deep x 0.12 x 0.12) centred at z 1.50. Off: Panel Slate lens. On: Signal Blue glow | Same as `SM_Cabin_Seat` (add at zero offset) | 144 each | none |
| SM_Ctrl_SeatBeltPlate | 0.24 x 0.16 m Hull Cream plate, 4 mm Ink border: SEAT BELTS with a belt icon, ON (+X) / OFF (-X) on the reader's right (y -0.056) beside the arm's throw line, Ink bezel for the repeater lens | Plate back centre, +Z out of the panel, +X = up the slope = ON | 355 | none (the console UCX covers it) |
| SM_Ctrl_IndicatorLens_Off / _On | Repeater dome r 0.014. Off: Panel Slate. On: Starlight glow (the lit belt sign's face colour) | Base centre, +Z out | 36 each | none |

**Two-state pairs** (same pivot, show one, hide the other): call lamp `SM_Cabin_Seat_CallLampOff` / `_On` on every
seat; repeater `SM_Ctrl_IndicatorLens_Off` / `_On` at the plate's `RepeaterLens` socket. The SEAT BELTS switch is the
existing `SM_Ctrl_Toggle_Base` (at the plate's `Toggle` socket) + `SM_Ctrl_Toggle_Arm` (0.025 above the base, flips
+/-25 deg on local Y; +25 = ON).

**Sockets** (all unique names; the export now gives every empty its exact name, so nothing arrives as `.001`):

| Mesh | Socket | Location (m, Blender) | Frame |
| --- | --- | --- | --- |
| SM_Galley_FizzDispenser | Use | (0.10, -0.112, 1.059), on the paddle front | +X out of the front (-Y), pitched 10 deg with the paddle |
| SM_Galley_FizzDispenser | CupSpawn | (0.10, -0.15, 0.96), drip tray top | +Z up (a cup's bottom goes here) |
| SM_Ctrl_SeatBeltPlate | Toggle | (0, 0, 0.006) | +Z out of the panel |
| SM_Ctrl_SeatBeltPlate | RepeaterLens | (0.058, 0.055, 0.006) | +Z out of the panel |

**Notes:** the lit call lens uses `MI_Palette_Lamp` (exposure-compensated, so its Signal Blue stays blue; it was on `MI_Palette_Sign` before the flight deck added the lamp MI, and at 6x it clipped to the same pale cyan as the Go Green belt lamp); the lit repeater uses plain `MI_Palette`. The call-lamp stalk passes under
1 cm behind the brim of the sun hat on the grey-box seated stand-in; check it against the real seated mannequin and
raise `CALL_Z` or move `CALL_X` back in the script if a hat hides the lens. The dispenser is static (no physics); the
cup simulates (0.3 kg on the Blueprint).

## Flight deck (milestone 4F, stage F1; built 16 Dec 2026, not yet imported)

Section 8 of `build_first_playable.py` (`--only FlightDeck`), from `Docs/Art/FlightDeck_Brief.md`. Previews:
`Renders/10_FlightDeck.png` (+ `_Gray`), a 4 x 4 sheet: 3/4 overview in two hold segments closed by the nose wall; the
cabin-door view (about 6 m, AUTO on); the nose wall; over the pilot's right shoulder; the seat from behind; the left
wing (launch key, gyro toggle, belt plate); the yoke pulled back -12 and pushed forward +10 (side views); roll -40 /
+40; throttle idle / cruise / full; AUTO off / on; the course ball level, nose up 20 + roll 30, rolled 90; the OFF COURSE
lamp off / on; speed and fuel dials at empty / half / full; the docking reticle placed. `Renders/11_FlightDeck_PilotEye.png`
(+ `_Gray`): camera at `PilotEye`, 90 deg horizontal FOV, 16:9, level, -8 deg, and -8 deg with a pale depot-hull card
behind the glass and the reticle shown. The starfield and depot cards are preview-only (never exported).

Rebuild: the Blender command at the top with `--only FlightDeck`. A partial run now also rewrites the palette files when
the swatch list changed (it did here: **cell 22 `EarthSky` `#8ECAE6`**, U 0.8125, V 0.625, satin 0.5, not metal, no
emissive; no other cell changed).

**Deck frame** = the console's pivot (floor centre of its footprint): +X toward the nose (the pilot faces +X), +Y = the
pilot's left, +Z up. In Unreal flip Y (see the import notes). **Panel frame** (sockets on the console's slope and hood
face): +Z out of the panel toward the pilot, +X up the panel, +Y = the pilot's left, as `SM_Ctrl_SeatBeltPlate`.

| Asset | What it is | Pivot / moving part | Tris (budget) | Collision |
| --- | --- | --- | --- | --- |
| SM_FlightDeck_PilotSeat | Captain's chair 0.72 x 0.74 x 1.28: cream bucket shell, orange cushions with tuck seams, egg-chair head wings, chrome pedestal, slate armrests (right one 10 cm short), badges front and back of the head, taped cushion split, CAPTAIN / OR WHOEVER card | Floor centre, faces +X; at console `PilotSeat` | 2,184 (2,500) | 2 UCX: pan block 0.72 x 0.74 x 0.47, back box on the 12 deg tilt |
| SM_FlightDeck_Console | Low console 2.0 x 0.8 x 1.06: slate body, walnut knee panel with orange stripe and GOPHER SPACELINES plaque, walnut slope panel, slate hood face with 1.5 cm Ink recesses (dials and hull slot r 0.13, radar slot r 0.14) and the course-ball well (r 0.14, 0.34 deep), chrome strip, glare shield with a cream round-nosed lip at x -0.11 | Floor centre; holds every control by socket | 1,161 (2,500) | 3 UCX 2 cm under the panels: knee block, slope wedge hull, hood hull |
| SM_FlightDeck_YokeColumn | Slate floor plate, Ink bellows boot, slate tube, chrome collar at 0.82, fork cap | Floor boot; pitch about local Y, -12 (back) to +10 | 408 (600) | 1 UCX box 0.20 x 0.20 x 0.82 |
| SM_FlightDeck_YokeWheel | Chrome hub with a Gibby badge toward the pilot, slate ram's-horn U, Hi-Vis capsule grips (top at deck z 1.00), chrome tip domes, Ink thumb button (left horn) | Hub centre; roll about local X, +/-40 | 944 (1,200) | none |
| SM_FlightDeck_ThrottleQuadrant | Slate housing 0.14 x 0.34 x 0.09, arched top, chrome top plates either side of an Ink slot, Go Green idle band (Ink dot) and Hazard Red full band (Ink triangle) on the +Y edge, IDLE / FULL strip on the +Y side | Base centre on the panel | 525 (900) | 1 UCX box (the mug stops here) |
| SM_FlightDeck_ThrottleLever | Twin chrome shafts 0.04 apart, 0.24 tall, Hi-Vis crossbar grip, chrome end rings | At quadrant `LeverPivot`; about local Y: idle -30 (toward the pilot), full +30 | 320 (400) | none |
| SM_FlightDeck_AutoBase | Slate plinth 0.18 x 0.16, Hi-Vis square collar centred 2.5 cm up the slope, AUTOPILOT / (MOSTLY) placard toward the pilot | Base centre on the panel | 471 (500) | none (console UCX under it) |
| SM_FlightDeck_AutoCap_Off / _On | Soft square cap 9 x 9 x 4 with an AUTO legend 2 mm proud. Off: Panel Slate cap, Hull Cream legend (dark off, Review 1). On: Go Green lamp cell `GoGreen_Lamp` (`MI_Palette_Lamp`; F3 round 2, was `GoGreen_Glow`), Ink legend | Same pivot as the base; sinks along local -Z: press 1.5 cm, engaged latched at 1.0 cm | 157 each (300) | none |
| SM_FlightDeck_CourseBallHousing | Deep Ink cup r 0.155 behind the ball, chrome bezel r 0.15 / 0.13 on the hood face (leaning back with it), slate lamp tab | Ball centre, deck axes (console `CourseBall`) | 460 (700) | none |
| SM_FlightDeck_CourseBall | r 0.13 UV sphere 24 x 16: Earth Sky top, walnut bottom, Ink horizon, orange line with Ink edges round the vertical XZ great circle, Ink pitch ladder front and back | Sphere centre, deck axes; code sets its relative rotation | 896 (1,000) | none |
| SM_FlightDeck_CourseBallMarker | Placeholder Gibby G badge r 0.03 floating 1 cm in front of the ball, orange Ink-edged wings, chrome arm from the bezel bottom | Ball centre (same socket, zero offset) | 288 (300) | none |
| SM_FlightDeck_OffCourseLamp_Off / _On | Rounded triangle lens 4.5 cm a side, 1.2 cm thick, pointing up the panel. Off: Panel Slate. On: Hazard Red glow (`MI_Palette_Lamp`) | Base centre at housing `OffCourseLamp` | 32 each (60) | none |
| SM_FlightDeck_DialFace_Speed | Chrome bezel r 0.115, cream face, 270 deg sweep, Go Green 0-15% (dot), Hazard Red 80-100% (triangle), 9 ticks, SPEED, rocket icon | Face back centre, +Z out, 12 o'clock = +X | 506 (700) | none |
| SM_FlightDeck_DialFace_Fuel | Same with Hazard Red 0-20% (triangle), FUEL, E / F, fuel-drop icon | as above | 462 (700) | none |
| SM_FlightDeck_DialNeedle | Ink tapered blade 8.8 cm along +X, chrome hub cap (shared by both dials) | At face `Needle`; about local +Z: angle = 135 - 270 x value | 48 (60) | none |
| SM_FlightDeck_BlankPlate | Slate plug filling the 1.5 cm recess + slate flange r 0.135, four chrome screws, taped INSTRUMENT / ON ORDER card | Back centre (recess floor), +Z out, +X up. Radar slot: scale (1.1, 1.1, 1.0) | 419 (450, raised in Review 1 for the joke card's text) | none |
| SM_FlightDeck_NoseBulkhead | Hold outline (as `SM_Hold_Bulkhead`), 15 cm thick, 2.4 x 1.0 rounded windshield opening (z 0.98-1.98), slate reveal, chrome mullions at Y +/-0.62, chrome frame ring with 24 rivets, slate dado + orange stripe, empty board mount tilted 15 deg | Floor centre, wall X 0..0.15, cabin face at X 0; place at deck x +0.50 | 1,150 (2,200) | 4 wall boxes round the opening + 1 thin box filling the opening at the glass plane |
| SM_FlightDeck_WindshieldGlass | Three flat single-sided panes toward the cabin + six glint strips (vertex alpha 1; panes 0). Slot 0 = `M_Windshield_Glass` | Floor centre in the glass plane; at bulkhead `Glass` | 42 (200) | none |
| SM_FlightDeck_DockReticle | Orange hand-painted ring 0.40 across with four outside ticks, 0.4 cm Ink edges, taped LINE UP HERE / (APPROX.) card. Opaque `MI_Palette`, 3 mm in front of the glass | Ring centre, deck axes; at bulkhead `Reticle`. F1: placed hidden | 341 (400) | none |

Whole deck as placed (both meshes of every two-state pair, the radar plate twice, plus the reused left-wing controls):
about 12,000 tris, under the 18,000 budget.

**Sockets** (Blender metres, deck frame for the console; in Unreal multiply by 100 and flip Y; `import_to_unreal.py`
undoes the importer's extra roll, see above):

| Mesh | Socket | Location | Frame | What goes there |
| --- | --- | --- | --- | --- |
| Console | PilotSeat | (-1.08, 0, 0) | deck axes | `SM_FlightDeck_PilotSeat` |
| Console | YokePivot | (-0.55, 0, 0) | deck axes | `SM_FlightDeck_YokeColumn` |
| Console | CourseBall | (0.06, 0, 0.89) | deck axes, no tilt | housing, ball, marker |
| Console | Dial_Speed / Dial_Fuel | hood face y +0.42 / -0.82, z 0.89, on the recess floor | panel frame (hood, leans back 11.3 deg) | dial face + needle |
| Console | Slot_HullDial / Slot_Radar | hood face y +0.82 / -0.44, z 0.89, recess floor | panel frame | `SM_FlightDeck_BlankPlate` (radar scaled 1.1, 1.1, 1.0); F3 hull dial / F4 radar scope later |
| Console | Auto / Throttle | slope halfway up (0.175 m), y +0.34 / -0.36, on the walnut panel | panel frame (slope 23.6 deg) | AUTO base + cap / quadrant + lever |
| Console | LaunchKey | slope halfway, y +0.88 | panel frame | `SM_Ctrl_LaunchKey_Base` + key (key 0.03 above) |
| Console | GyroToggle | slope halfway + 0.08, y +0.72 | panel frame | `SM_Ctrl_Toggle_Base` + arm (arm 0.025 above) |
| Console | SeatBeltPlate | slope halfway - 0.05, y +0.58 | panel frame | `SM_Ctrl_SeatBeltPlate` + toggle + repeater lens (its own sockets) |
| Console | Spare_1 / Spare_2 | slope halfway, y -0.66 / -0.88 | panel frame | empty in F1 |
| PilotSeat | SitPoint / PilotEye / ExitPoint | (0.05, 0, 0.47) / (0.18, 0, 1.22) = deck (-0.90, 0, 1.22) / (0, 0.80, 0) | +X forward | pelvis / seated camera (pitch -8, no head bob) / stand point on the pilot's left |
| YokeColumn | Wheel | (0, 0, 0.88) | +X toward the nose | `SM_FlightDeck_YokeWheel` |
| YokeWheel | Grip_L / Grip_R | (0, +/-0.17, 0.06) | +X toward the nose | hand IK |
| ThrottleQuadrant | LeverPivot | (0, 0, 0.05) | panel frame | `SM_FlightDeck_ThrottleLever` |
| CourseBallHousing | OffCourseLamp | on the lamp tab at the bezel's 10 o'clock (pilot's upper left) | +Z out of the hood face, +X up it | OFF COURSE lamp pair |
| DialFace_Speed / _Fuel | Needle | (0, 0, 0.05) | +Z out | `SM_FlightDeck_DialNeedle` |
| NoseBulkhead | Glass | (0.10, 0, 0) | deck axes | `SM_FlightDeck_WindshieldGlass` |
| NoseBulkhead | HullBoard | board plate centre, (-0.065, 0, 2.24) | +Z out toward the cabin (tilted 15 deg down), +X up | F3 Hull Status Board (1.20 x 0.35) |
| NoseBulkhead | Reticle | (0.097, 0, 1.22) | deck axes | `SM_FlightDeck_DockReticle` |

**Two-state pairs** (same pivot, show one, hide the other): AUTO cap `_Off` / `_On` (the On cap also sits 1.0 cm down
when engaged), OFF COURSE lamp `_Off` / `_On`.

**Materials:** `SM_FlightDeck_AutoCap_On` and `SM_FlightDeck_OffCourseLamp_On` use `MI_Palette_Lamp` (child of
`M_Toon_Master` with `ExposureCompensate` on, EmissiveStrength 1.0: emissive x EyeAdaptationInverse, so the lamp keeps
its swatch's hue at any exposure). `SM_FlightDeck_WindshieldGlass` uses `M_Windshield_Glass` (UNLIT
translucent since art Review 4 M1, built by `build_glass_material.py`; see "Glass: unlit" below). Everything else uses `MI_Palette`. In the Blender previews the lamps render at 1.0x glow and the glass
with the same opacity rule (the previews were rendered with the old 0.06 body).

**Glass: unlit (art Review 4 M1, 20 Dec 2026).** Space still read tan through the windshield in E4 Cruise (181,163,126;
navy 10,12,42 with `FD_WindshieldGlass` hidden or the DirectionalLight off) with `OpacityBase` already 0.0: a Default Lit
translucent in Surface ForwardShading keeps its lit specular at any opacity, so the sun lit the glass into a veil at
the cabin exposure. `M_Windshield_Glass` is now Translucent + **Unlit**, single-sided, built headless by
`build_glass_material.py` (`import_to_unreal.py` calls the same function for FlightDeck):
Emissive = lerp(`BodyColour` Earth Sky (0.2705, 0.5906, 0.7913) x `BodyGlow` 0.15, `GlassColor` Starlight (1.0, 0.922,
0.686), vertex alpha) x EyeAdaptationInverse; Opacity = saturate(lerp(`OpacityBase` 0.03, `OpacityGlint` 0.30, vertex
alpha) + Fresnel(exp 5) x `EdgeOpacity` 0.10). Before: Default Lit, Surface ForwardShading, GlassColor Starlight,
OpacityBase 0.0, OpacityGlint 0.30, roughness 0.2, specular 0.5. Expected: Cruise space through the centre pane within
about 10 grey of the glass-hidden navy (grey 21 -> about 30, target at most 40), the field 3% darker and a touch cooler,
the glint strips Starlight white. Tuning, one value at a time: a tint visible on space -> `OpacityBase` 0.015; no glass
read at all -> `EdgeOpacity` 0.2. Every slot on `M_Windshield_Glass` changes with it (windshield, hold portholes, the
airlock door, helmet, bubble, tug, lounge window, vending, moon rock dome, pillbox).
**The glints veiled space (art Review 4, second round).** In game the unlit glass still read 165,161,145 over space:
every pane drew at `OpacityGlint`. The FBX vertex alpha was right (panes 0, glints 1), but the legacy FBX importer's
`VertexColorImportOption` defaults to Ignore, so the meshes had no colour buffer and VertexColor read alpha 1.
Fixes: `import_to_unreal.py` sets Replace (on the import and on each asset's import data); the build also writes the
glint flag into the glass faces' UV0 (`glass_uv_mask` in `build_first_playable.py`: glint U 0.75, body U 0.25, V 0.5);
the material's glint mask is min(vertex alpha, saturate((U - 0.5) x 20)), so missing colours can't veil again and old
UVs only lose the glints. The 17 glass meshes are set `GlassVC`; `blender ... build_first_playable.py -- <out> --only
GlassUV` re-exports just them. In the open editor: `py "<repo>/Art/FirstPlayable/fix_glass_glints.py"` rebuilds the
material, re-imports the set and logs a `GLASSFIX` line per mesh.
**Glints down to 0.07 (art Review 5 G1, 20 Dec 2026).** Unlit, the glints at `OpacityGlint` 0.30 read as solid cream
planks over space (about 153 grey); the rule is at most 60 grey over space with the clear glass at 25-27. `OpacityGlint`
is now 0.03 (0.07 measured 83-88 grey in game, 0.04 63-72; nothing else changes). Headless or in the open editor:
`build_glass_material.py` (logs `GLASS before/after`, saves the material). Tune that one value: 0.02 if a strip still
reads over 60, 0.04 if the strips vanish over the bright sky. **UE 5.8's `delete_all_material_expressions` leaves part
of a graph** (21 of 40 deleted in one pass; M_Windshield_Glass kept stale OpacityGlint / BodyGlow / EdgeOpacity nodes
and used them), so the glass, planet and Hull-O-Vision builders wipe with `_wipe_expressions` (delete_all, then each
of `get_material_expressions` one by one) and check after the build that the count equals what they made, one
parameter per name and each scalar at its built value (`expressions clean: True`; the glass and planet builders don't
save otherwise).

**`OpacityBase` 0.06 -> 0.0 (F4 Review 1, must-fix 1; confirmed in round 2, 17 Dec 2026; superseded by the unlit glass above).** The PIE check settled it:
with the glass shown, empty space read (55,43,22)-(60,48,26); with `SM_FlightDeck_WindshieldGlass` hidden it read
(0,0,0). The lit translucent body (GlassColor (1.0, 0.92, 0.69) at 0.06, lit by the cabin) was the brown veil, so the
body is 0.0 for good: the import script's default (`g_o0` in `import_to_unreal.py`) stays 0.0 and the editor asset is set
to match (round 3 step 2 below). `OpacityGlint` stays 0.30: the frame and the glint strips say "glass". The black seen
with the glass hidden was the second fault, M_Starfield's background (round 3 step 3).

**Departures from the brief** (geometry that did not fit as written; all accepted in the brief's Review 1, yoke pitch now -12..+6):
1. Ball well and radar recess are r 0.14, not 0.16: the hood face is 0.30 m tall round z 0.89, so r 0.16 would cut
   into the glare shield and the slope. The blank plate is r 0.135 with a plug, so it covers both (radar at 1.1x, not 1.25x).
2. OFF COURSE lamp at the bezel's 10 o'clock, not on top: on top it sits under the glare-shield lip and is hidden
   from `PilotEye`.
3. Throttle slot: the twin shafts are 4 cm apart, so the Ink slot is 6 cm wide (the brief's 3 cm would not pass them).
   The housing top is a gentle arc (radius 0.30 about a point below the panel); the bands sit at the ends of the plate
   (0-15% and 85-100% of its length), where the grip hangs over them at idle and full.
4. Reticle: the 6 o'clock tick is 2.3 cm, not 10 (the ring's bottom is 4 cm above the sill, z 0.98), and the card sits
   left of the ring at z 1.06 instead of below-left (below would be inside the wall).
5. Yoke at +10 deg clears the walnut knee panel's top edge by about 0.6 cm, not 4 cm (column r 0.035 from x -0.55).
   +6 deg gives 4.6 cm: gameplay-coder may want -12..+6.
6. From `PilotEye` at -8 deg, the throttle grip (cruise) covers the lower right of the radar slot. Fine for the blank
   plate; check again when F4's scope goes in.

## Damage zones (milestone 4F, stage F3; built 16 Dec 2026, not yet imported)

Section 9 of `build_first_playable.py` (`--only DamageZones`), from `Docs/Art/DamageZones_Brief.md` with the design
answers in `Docs/ShipFlightDamage_Plan.md` "F3 art calls" (windshield patch plate exists; junk is an overlay of three
meshes; no aft board; the hold tie-down pops and gets bolted back in F5, so its D-ring stays Hi-Vis). 38 FBX, about
11,470 tris for the whole set (brief: under 25,000). Every state is a sibling mesh at its zone's pivot (mesh swaps and
mesh decals, never deformation). Damage geometry is flat-shaded; intact parts keep the kit's smoothing.

Previews (all preview stand-ins are never exported):
- `Renders/12_DamageZones.png` (+ `_Gray`), 4 x 3: the six wall-panel states in two rows of three hold bays seen from
  across the hold (4 m) over seat backs and a two-crate stack (labels CABIN PORT / HOLD / CABIN STBD as TextRender
  stand-ins); the holed panel at 45 deg with a frozen `NS_Hiss`; the dented panel at 45 deg from below; patched;
  riveted; the popped tie-down; the engine bay trio (shut / ajar, slow sparks, small scorch / open, fuse out, fast
  sparks, wisp, full scorch); the open junction box close up; the engine bay on fire beside the same panel after the
  fire; the cabin vent fire beside the same bay after it; the particle meshes.
- `Renders/13_HullBoard.png` (+ `_Gray`), 4 x 2: all OK; the busy board blink-on and blink-off frames (Nose Ok,
  CabinPort Hole, CabinStarboard Dent, Hold Patch, EngineBay Fire, ThrusterPort Ok, ThrusterStarboard Dent, Antenna Ok;
  the off frame shows Hole and Fire as `_Off`); the lens bench (Off, Ok, Dent, Patch, Hole, Fire); `PilotEye` 90 deg
  looking up 20 deg; from the cabin about 5 m away, eye 1.6 m, blink on and off; the hull dial empty / half / full.
- `Renders/14_Windshield_Damage.png` (+ `_Gray`), 4 x 2 from `PilotEye`, 90 deg horizontal FOV, 16:9, 8 deg down:
  cracked, shattered, patched, junk; top row on the starfield, bottom row on the pale depot card.
- Frozen effect stills are hand-placed particle meshes (sparks, flames, puffs, streaks) in the brief's numbers, not a
  Niagara capture. Lit lenses, sparks and flames render at 1.0x glow (`MI_Palette_Lamp` stand-in); in Blender the
  Go Green lamp clips to cyan (G and B at 255), so the lamp pass test must be done in Unreal.

### Assets

Wall frame (wall panels and the dado vent): pivot at floor level on the wall's inner face at the bay centre (the
porthole's X), +X along the ship, +Y into the cabin, +Z up. Panel frame (board, dial, junction box): +Z out, +X up.
Deck axes (windshield overlays and junk): the bulkhead `Glass` socket, +X toward the nose, +Y = the pilot's left.

| Asset | What it is | Pivot | Tris (budget) | Collision |
| --- | --- | --- | --- | --- |
| SM_HullBoard | 1.20 x 0.35 x 0.07 slate housing (back open: it sits on the mount), chrome bezel, Ink face, the shuttle in a thin Regolith line (nose up, port on the pilot's left), a slate seat in a chrome ring per zone, G badge, HULL / STATUS, legend OK / DENT / PATCH / HOLE / FIRE with the "blinks" ticks, the taped PASSENGERS CAN / SEE THIS / KEEP SMILING card | Back centre; at bulkhead `HullBoard`, panel frame | 1,962 (2,000) | 1 UCX box |
| SM_HullBoard_Lens_Off / _Ok / _Dent / _Patch / _Hole / _Fire | Lenses 1.0 thick with a 0.3 chamfer, back open (sits on the seat): Off Ink circle r 2.2 (a dead bulb at the face's value; review fix 1, was Panel Slate); Ok Go Green lamp circle (cell 23 `GoGreen_Lamp`, F3 round 2 fix 1; the board's legend dot stays unlit `GoGreen`); Dent orange glow bitten circle (bite r 1.0 at 45 deg up-right); Patch orange glow circle + Ink tape cross; Hole red glow triangle (side 5.4) + Ink "!"; Fire red glow triangle + Ink flame. Ink marks 2 mm proud, never glow | Seat centre = `Zone_<Id>` socket | 78 / 78 / 88 / 102 / 67 / 91 (120) | none |
| SM_FlightDeck_DialFace_Hull | Third face of the speed / fuel family: Hazard Red 0-25% (Ink triangle), Go Green 85-100% (Ink dot), HULL, TOW at the empty end, a solid Ink dart icon (the board's fuselage and delta wings as one polygon, nose up, no pods or fin, 3.0 tall x 3.4 wide, 3.6 above the hub; F3 round 2 fix 3) | Face back centre; console `Slot_HullDial`; `Needle` socket for the shared needle | 513 (700) | none |
| SM_Zone_WallPanel_Intact | Hull Cream access plate 1.80 x 1.035, 2.5 cm, 1 cm chamfer, flat on the chord of the hold wall's first two arc facets (z 1.40-2.40, 15 deg back), slate lip, 10 chrome screws, slate end cheeks to the wall | Wall frame | 346 (400) | none |
| SM_Zone_WallPanel_Dented | + crumpled bulge 56 x 38 round `Hole`: steep flanks to a shoulder ring 3.6 proud, low cone to the 5 cm peak; the whole inner cone (8 facets inside the shoulder ring, about 31 x 21) bare `PanelSlate` and two 1.0 cm Ink creases from bulge edge to bulge edge (F3 round 2 fix 2), the two nearest screws popped | Wall frame | 382 (800) | none |
| SM_Zone_WallPanel_Holed | Plate torn open (boolean, 26-point jagged 50 x 30, slate torn edges), seven petals bent 6-12 into the cabin (cream front, slate back), Deep Space void with five stars, Ink creases, screws popped | Wall frame | 645 (1,000) | none |
| SM_Zone_WallPanel_Patched | Intact plate (the hole is hidden) under a 0.60 square slate patch plate 1.2 thick, 1.5 cm off, turned 4 deg, chrome weld lumps every 4 cm, TEMPORARY PATCH / WARRANTY VOID IF HIT, two Regolith tape strips over the top right corner | Wall frame | 947 (1,100) | none |
| SM_Zone_WallPanel_Riveted | _Patched without the tape + 12 chrome rivet tails on a 0.54 square + crooked Ink INSPECTED stamp | Wall frame | 1,277 (1,300) | none |
| SM_Zone_WallPanel_Taped (Should) | _Holed with the petals pressed flat (1.2 cm) under five 6 cm Regolith tape strips in a hash (three at +28 deg, two at -32 deg), one peeling up in an 8 cm flap | Wall frame | 697 (-) | none |
| SM_Zone_DadoVent | Chrome frame 0.40 x 0.18, five slate louvres over Ink, centred 0.30 up | Wall frame (same pivot as the bay's panel) | 162 (250) | none |
| SM_Zone_TieDown_Popped | Buckled slate floor plate (convex hull 0.40 x 0.30, peak 0.18), two Ink tears, torn chrome rail stubs curling up 25 deg, Hi-Vis D-ring hanging off the peak, two loose chrome bolts | Floor D-ring position, +X along the rail | 386 (400) | 1 UCX hull over the bulge |
| SM_Zone_EngineBayPanel | Slate plate 0.70 x 2.00 (2.1 off the wall, 3 thick), ENGINE BAY, ribbon cables (from a chrome grommet under the stencil to the box, box to vent), louvred hot vent 0.50 x 0.25 in a hazard-striped frame, 8 chrome bolts | On the aft bulkhead's inner face at floor level, panel on -X, +Y along the wall | 566 (1,200) | none (bulkhead UCX) |
| SM_Zone_JunctionBox_Body | Slate box 0.46 x 0.56 x 0.16 open at the front, Ink inside, walnut fuse block (two dummy fuses, empty middle seat), ribbon cables, chrome hinge knuckles on the left, DO NOT SMACK / (WORKS HALF THE TIME) plate, Hazard Red lightning sticker on the right side | Back centre; panel `JunctionBox` | 828 (900) | 1 UCX box |
| SM_Zone_JunctionBox_Door | Slate door 0.44 x 0.54 x 0.02, 1.5x Hi-Vis latch on the free edge | Hinge line; body `Door` | 88 (250) | none |
| SM_Zone_JunctionBox_Fuse | 1.5x cartridge fuse: cream body r 2.2, chrome caps r 2.4, 9 long, Hi-Vis pull ring | Seat; body `Fuse` | 144 (150) | none |
| SM_Zone_Windshield_Cracked | Left side pane: chip ring at (y +0.92, z 1.62), 8 zigzag Starlight cracks 10-28 cm with Ink edges, two forks | Deck axes, bulkhead `Glass` | 144 (300) | none |
| SM_Zone_Windshield_Shattered | Right side pane: 9 shard triangles round a 6 cm opening at (y -0.90, z 1.50), 10 radial cracks, 3 jagged rings, the web stops at y -0.32 in the centre pane; `Hole` socket | Deck axes | 366 (800) | none |
| SM_Zone_Windshield_Patched | _Shattered (cracks under the plate removed) + slate plate 0.40 x 0.46 4 mm off the glass, TEMPORARY / PATCH, four Regolith tapes folded over the reveal onto the frame and mullion, two across the centre pane cracks; `Hole` socket | Deck axes | 542 (700) | none |
| SM_Zone_Junk_Tray / _Tape / _Foil | Outside the glass: teal meal tray 0.40 x 0.30 with cream compartments and a G badge, open side to the cabin, 20 deg tilt; walnut magnetic tape in three loops with a chrome reel; crumpled Regolith foil over the left mullion | Deck axes | 396 / 280 / 36 (400 / 300 / 300) | none |
| SM_Decal_Scorch_Wall | Flame plume 0.50 x 0.60, Ink core in a slate band, 2 mm proud | Bottom centre, +X out of the wall, +Z up | 26 (100) | none |
| SM_Decal_Scorch_Floor | Jagged 12-point blob 0.70 x 0.45, same two tones | Centre, +Z up | 44 (100) | none |
| SM_FX_Spark / _Spark_Orange | Four-ray starburst 3 cm, two-sided, facing +X (Starlight / Shuttle Orange glow), on an Ink copy at 1.4x 1 mm behind on -X (F3 round 2 fix 5: reads on Hull Cream; Ink has no emissive mask, so it stays dark on `MI_Palette_Lamp`). Camera-facing keeps the glow side toward the viewer | Centre | 16 each | none |
| SM_FX_Flame_Red / _Orange / _Core | Three-sided spike, base 8, 30 tall, slight curl (glow) | Base centre, +Z up | 10 each | none |
| SM_FX_Puff / _Puff_Light | Icosahedron r 0.10, flat (Panel Slate / Station Panel, lit) | Centre | 20 each | none |
| SM_FX_Streak / _Streak_Ink | Tapered blade 25 x 1.5 pointing +X, two crossed planes, two-sided. Starlight (reads on space and the shattered windshield) / Ink (reads on the cream walls; review fix 2) | Centre | 8 each | none |
| SM_FX_Shard | Triangle 4 a side, 0.5 thick (Hull Cream) | Centre | 8 | none |

### Sockets (cm, Blender axes; in Unreal flip Y; `import_to_unreal.py` resets the scale and roll)

| Mesh | Socket | Location | Frame | What goes there |
| --- | --- | --- | --- | --- |
| HullBoard | Zone_Nose, Zone_CabinPort, Zone_CabinStarboard, Zone_Hold, Zone_EngineBay, Zone_ThrusterPort, Zone_ThrusterStarboard, Zone_Antenna | (11.4, 0), (3.8, +6.5), (3.8, -6.5), (-3.6, 0), (-11.4, 0), (-7.5, +34), (-7.5, -34), (10.5, -17); all z 8.1 (the seat face) | board axes (+Z out, +X up, +Y = the pilot's left) | that zone's lens mesh (one of six) |
| DialFace_Hull | Needle | (0, 0, 5) | +Z out | `SM_FlightDeck_DialNeedle`, yaw -135 + 270 x integrity in Unreal |
| WallPanel_* | Hole | (0, 13.1, 179.4) | +X out of the plate (into the cabin, 15 deg down), +Z up the slope | `NS_Hiss` (holed), `NS_HitBurst` |
| WallPanel_* | Label | (72, 5.4, 150) | as Hole; text runs along +Y | TextRender, Ink, cap 4 cm, left-aligned: CABIN PORT / CABIN STBD / HOLD |
| DadoVent | Fire | (0, 3, 30) | +X out of the wall, +Z up | `NS_Fire_Small`, component offset +20 along X (see Niagara) |
| DadoVent | Scorch / ScorchFloor | (0, 0, 22) / (0, 30, 0) | +X out of the wall / +Z up | `SM_Decal_Scorch_Wall` / `_Floor` |
| EngineBayPanel | JunctionBox | (-5.1, 0, 130) | panel frame (+Z out of the panel = -X, +X up) | `SM_Zone_JunctionBox_Body` |
| EngineBayPanel | Fire | (-30, 0, 4) | +X up | `NS_Fire_Small` (floor in front of the vent) |
| EngineBayPanel | Scorch / ScorchBox / ScorchFloor | (-5.1, 0, 10) / (-5.1, 0, 140) / (-30, 0, 0) | +X out of the panel, +Z up / same / +Z up | wall scorch at the vent / above the box (scale 0.5 when Dented, 1.0 from Broken) / floor scorch |
| JunctionBox_Body | Door | (0, 23, 16) | +X out of the box, +Z up the hinge, +Y across the door | `SM_Zone_JunctionBox_Door`; open = Unreal yaw +angle (0-110: ajar 30, broken 70) |
| JunctionBox_Body | Fuse | (0, 0, 3.8) | +Z out | `SM_Zone_JunctionBox_Fuse`; popped = +4 along Z, then tilt 20 |
| JunctionBox_Body | Sparks / Smoke | (0, 0, 5) / (28, 0, 16) | +X out of the box / +X up | `NS_Sparks` / `NS_SmokeWisp` |
| Windshield_Shattered / _Patched | Hole | deck (-0.3, -90, 150) | +X toward the cabin, +Z up | `NS_Hiss` at scale 0.5 (shattered only) |

### State map (one zone actor per zone, all siblings at one pivot, show one)

| Zone | Intact | Dented | Holed / Broken | Patched | Fixed | On fire |
| --- | --- | --- | --- | --- | --- | --- |
| CabinPort / CabinStarboard | `_Intact` | `_Dented` | `_Holed` + `NS_Hiss` | `_Patched` (or `_Taped`, F5 Should) | `_Riveted` | + `NS_Fire_Small` at the vent; wall + floor scorch after |
| Hold | `_Intact` | `_Dented` + popped tie-down | `_Holed` + `NS_Hiss` + popped tie-down | `_Patched` | `_Riveted` | - |
| EngineBay | shut | door 30 (ajar), sparks slow, scorch 0.5 | door 70, fuse popped, sparks fast, wisp, scorch 1.0 | - | shut, fuse seated, scorches stay | + fire at panel `Fire`, vent scorch, floor scorch after |
| Nose | glass | + `Windshield_Cracked` | + `_Shattered` + `NS_Hiss` x 0.5 | + `_Patched` | glass | - |
| Nose junk | the three junk meshes while junk is on, removed one by one (F6) | | | | | |
Board lens per zone: Intact / Fixed `_Ok`; Dented `_Dent`; Holed / Broken `_Hole` (1 Hz: 0.7 s on, 0.3 s `_Off`);
Patched `_Patch`; On fire `_Fire` (2.5 Hz: 0.2 s on, 0.2 s `_Off`); board unpowered all `_Off`.

**Materials:** the five lit lenses, `SM_FX_Spark`, `_Spark_Orange` and the three flames get `MI_Palette_Lamp` (import
`LAMPS`); everything else `MI_Palette`. Ink marks on a lit lens sit on non-glow cells, so they stay dark.

**F3 round 2 (in-engine review, 16 Dec 2026):** palette **cell 23 `GoGreen_Lamp` `#1DB07A`** (U 0.9375, V 0.625, satin
0.5, not metal, emissive) appended for the lit green lamps on `MI_Palette_Lamp`: `SM_HullBoard_Lens_Ok` and
`SM_FlightDeck_AutoCap_On`. `GoGreen_Glow` (cell 18) lit up pale cyan in UE (the tonemapper lifts its low channel);
everything else on `MI_Palette` (fuel port ring, button caps, belt lamp) keeps `GoGreen_Glow`, and no other cell moved.
Also: the dented panel's bare-slate inner cone and wider creases, the hull dial's solid dart icon, and the Ink backing
on the two spark meshes (rows above). Rebuilt with `--only FlightDeck` and `--only DamageZones`; only
`SM_FlightDeck_AutoCap_On`, `SM_HullBoard_Lens_Ok`, `SM_FlightDeck_DialFace_Hull`, `SM_Zone_WallPanel_Dented`,
`SM_FX_Spark`, `SM_FX_Spark_Orange`, the palette files and renders 10, 12, 13 and 14 changed. Re-import
`--set FlightDeck` first (palette textures + the AUTO cap), then `--set DamageZones`. In the Blender preview the lit
`_Ok` lens now reads (81, 255, 192), G highest (it was G and B both at 255), but Blender's tonemapping is not UE's: the
lamp pass test stays in Unreal.

**F3 round 3 fix R3-1 (16 Dec 2026):** `SM_Ctrl_Button_Cap_Green` moves from `GoGreen_Glow` (cell 18) to
`GoGreen_Lamp` (cell 23) and joins import `LAMPS` (slot 0 `MI_Palette_Lamp`), like the AUTO cap. Rebuilt with
`--only Kit` into a scratch folder; only `SM_Ctrl_Button_Cap_Green.fbx` (UVs moved to U 0.9375, V 0.625, same 82 faces)
and `Source/FirstPlayable.blend` were copied back. The other 31 Kit meshes and the palette files are unchanged; no
renders (Kit renders only on a full run). The cap is in no import set: re-import it alone (full runs pick it up too).

### Departures from the brief
1. Reality card 18 x 6.5 in three lines (PASSENGERS CAN / SEE THIS / KEEP SMILING) at cap 1.4: the 23-character line
   does not fit 16 cm. Tape tabs moved to the card's top corners so they cover no letters.
2. Board housing and lens backs are open (no back cap) and the housing has no chamfer (the full-size bezel hides its
   edge): budget.
3. Wall `Label` socket at wall x +72 (the reader's left) and 1 mm in front of the plate, not x -72: at -72 a
   left-aligned label runs off the plate's right end.
4. `_Patched` and `_Riveted` leave the hole, petals and void out (the patch plate hides them): saves 300+ tris; the
   brief's "petals hammered to 3 proud" applies to `_Taped`, where they are 1.2 proud under the tape. Weld lumps every
   4 cm (brief 3) and three-sided; rivet tails 6-sided: budget.
5. Dent: a two-ring bulge (shoulder 3.6 proud at 55% radius, peak 5) instead of one cone: a single cone up to 5 cm was
   invisible from across the hold in grey. Still within "up to 5 proud", 24 facets.
6. Hull dial: TOW moved into the dial's bottom gap (it does not fit beside E).
7. Engine bay ribbons start at a chrome grommet at 1.76 m (not the panel top) so they do not cross the ENGINE BAY
   stencil. Extra sockets `ScorchBox`, `ScorchFloor` on the panel and `Scorch`, `ScorchFloor` on the dado vent, so every
   decal has a named place.
8. `SM_FX_Streak` is two crossed blades (8 tris, brief 4) so a velocity-aligned streak never goes edge-on.
9. Popped tie-down D-ring is Hi-Vis (the plan's F5 bolt-back job), and the bulge is a convex hull of 14 points (more
   facets than the brief's 6-8; it doubles as the UCX).
10. Windshield patch stencil in two lines, TEMPORARY / PATCH.

### Niagara systems (editor-operator builds them; there is no headless Niagara authoring)

Folder `/Game/Art/FirstPlayable/FX/`. Every system: CPU sim, fixed bounds (stated), Determinism off, no collision, no
lights unless stated, Scalability Low = half the spawn rates (Effect Type `EFT_FirstPlayable_Low`: Low spawn count scale
0.5; one shared effect type). Each emitter: Empty template, Mesh Renderer with the named mesh(es), "Override Materials"
off (the meshes carry `MI_Palette` / `MI_Palette_Lamp`), Local Space off unless stated, Emitter State Life Cycle =
Self, Loop Behavior Infinite. Several meshes in one emitter: Mesh Renderer mesh array + `MeshIndex` set by "Random
Range Int" weighted with a curve or simply use two emitters (the numbers below say which). Socket +X = out of the
surface, so mesh orientation "Default" with the component attached at the socket gives local +X.

1. **NS_Sparks** (bounds box +-150). User param `User.Rate` (float, 0 = slow, 1 = fast).
   - Emitter `Sparks_White` (`SM_FX_Spark`) and `Sparks_Orange` (`SM_FX_Spark_Orange`): Spawn Burst Instantaneous,
     count 5-8 (white) / 5-8 (orange) (F3 round 2 fix 5: 50/50, was 7-11 / 3-5); the burst repeats on a loop whose duration is random each loop:
     Emitter State Loop Duration Mode "Infinite" off, Loop Duration = lerp(1.5-3.0, 0.6-1.2, User.Rate)
     ("Recalculate Duration Each Loop" on). Initialize Particle: lifetime 0.35-0.6, mesh scale 2 (6 cm, 8.4 cm with the Ink rim; round 2, was 1), random roll
     (Mesh Orientation: random rotation about X). Add Velocity in Cone: axis (1,0,0) in local space, angle 60, speed
     150-400. Gravity Force -980. Scale Mesh Size by curve 1 -> 0 over normalized age. Mesh renderer Facing Mode:
     Camera Position (the starburst faces you). Max particles 32 (white 16, orange 16).
   - Emitter `Flash` (`SM_FX_Spark`): one particle per loop (same loop setting), lifetime 0.08, scale 5 (15 cm; round 2, was 4), no
     velocity, camera-facing.
2. **NS_Fire_Small** (bounds box +-60 x +-60, z -10..+200). Attach with relative location (20, 0, 0) at the dado vent
   (the socket is in the vent face; the 22 cm disc must stand in front of the wall), (0, 0, 0) at the engine panel.
   - Emitters `Flame_Orange` (6 per s), `Flame_Red` (3.6 per s), `Flame_Core` (2.4 per s): Spawn Rate as given
     (12 per s in total). Shape Location: Disc (Cylinder with height 0) r 22 for orange; Ring r 13-22 for red; Disc r 8
     for core; world-space orientation: set the shape's rotation so the disc lies flat in world XY whatever the
     socket's facing (Shape Location "Rotation Mode" world, or put the emitter in world space and use Local Space off).
     Lifetime 0.5-0.8. Velocity (world) Z +40..+80. Mesh orientation: world up (Mesh renderer Facing Mode Default,
     with Initialize Mesh Orientation yaw random 0-360 about world Z and no pitch/roll). Scale by curve over age
     0.6 -> 1.2 at 30% -> 0 at 100%, times a flicker: Scale Mesh Size x (1 + 0.15 x sin(8 Hz x 2 pi x Age)) (Dynamic
     Input "Sine" on Engine.Time). Max 24 (12 / 7 / 5).
   - Emitter `Smoke` (`SM_FX_Puff`): 5 per s, spawn at local (0, 0, 50) in world up, velocity world Z +60, lifetime
     1.5-2.0, scale 1 -> 3 (r 10 -> 30) over age, then to 0 over the last 0.3 s (curve: 0 -> 1, 0.8 -> 3, 1.0 -> 0),
     random rotation. Max 12.
   - Optional `Glow` light renderer on Flame_Core: off by default (User.LightOn bool), colour ShuttleOrange
     (1.0, 0.48, 0.18), radius 300, no shadows, intensity flicker +-20%.
3. **NS_SmokeWisp** (bounds box +-80, z 0..+120): emitters `Wisp` (`SM_FX_Puff`, 2.8 per s) and `Wisp_Light`
   (`SM_FX_Puff_Light`, 1.2 per s). Spawn at the socket. The socket's +X is up: velocity along local +X 30, plus Curl
   Noise Force strength 15, frequency 0.5 (the slow sideways drift). Lifetime 1.5. Scale 0.4 -> 1.5 (r 4 -> 15) over
   age, -> 0 in the last 0.3 s. Random rotation. Max 8 (6 / 2).
4. **NS_Hiss** (bounds box +-100; scale the component 0.5 for the windshield). Local Space on.
   - Emitters `Streaks` (`SM_FX_Streak`, Starlight: reads on space) and `Streaks_Ink` (`SM_FX_Streak_Ink`: reads on the
     cream walls), identical but for the mesh: 15 per s each, max 6 each. Shape Location: Torus / Ring r 50-70 in the
     socket's YZ plane, offset +40 along X. Velocity: "Add Velocity from Point" with the point at the socket origin,
     speed -300..-500 (negative = toward it). Lifetime 0.15-0.25 (they arrive as they die). Mesh renderer Facing Mode:
     Velocity (the blade points along its flight). Scale 1 -> 0 over age.
   - Emitter `Swirl` (`SM_FX_Puff_Light`): 2 per s, same ring r 40, Add Velocity from Point -150, Vortex Velocity 200
     about +X, lifetime 0.5, scale 0.3 -> 0. Max 2 (system total 14: 6 + 6 + 2).
5. **NS_HitBurst** (Should; one shot, bounds +-150): Emitter State Life Cycle Self, Loop Behavior Once, duration 0.6.
   Flash (`SM_FX_Spark`, 1 particle, scale 6.7 = 20 cm, life 0.1, camera-facing); Sparks (12 x `SM_FX_Spark` burst,
   as NS_Sparks); Chips (6 x `SM_FX_Shard`, cone 45 deg round +X, speed 200-350, gravity -980, life 0.8, random spin
   180-540 deg/s); Puffs (3 x `SM_FX_Puff`, speed 40, scale 0.3 -> 1 -> 0, life 0.6). Max 25.

Worst case on screen (two fires, two leaks, the junction box): about 130 particles, under 3,000 tris, all opaque.

### Placement and test (editor-operator)

1. Import: `py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set DamageZones` (run
   `--set FlightDeck` first if `MI_Palette_Lamp` does not exist yet). It imports the 38 meshes, puts the lamps on
   `MI_Palette_Lamp`, resets every socket's scale to 1 and its roll, turns on "Used with Niagara Mesh Particles" on
   `M_Toon_Master` and writes `import_report_DamageZones.txt`. If the report says it could not set the usage flag,
   tick it by hand on `M_Toon_Master` (Details > Usage) and save.
2. Check in the report that every socket says `scale 100->1`; if a mesh lists none, open it and reset the socket scale.
3. Place (world cm, floor z 35, per the brief's table; check the result with a top-down and a cabin-eye screenshot and
   move a pivot only to the next bay centre if something is in the way):
   - CabinPort (-200, -1100, 35) yaw +90; CabinStarboard (+200, -1100, 35) yaw -90; Hold (-200, -700, 35) yaw +90:
     all six wall-panel meshes + (cabin bays) the dado vent at that one transform. Check the plate's face points into
     the ship and leans over the cabin; if it faces the wall, add 180 to the yaw.
   - Popped tie-down at tie-down L1 (-80, -650, 35) yaw 90 (rail along Y): it must hide the segment's own ring and rail.
   - Engine bay panel at (+150, -415, 35) with the panel on the ship side of the aft bulkhead (local -X toward the
     nose: yaw +90, or match the placed bulkhead's rotation); the junction box at the panel's `JunctionBox` socket,
     door at the body's `Door`, fuse at `Fuse`.
     **As placed (editor-operator, 17 Dec 2026):** `DZ_EngineBay` at (+150, -415, 35) yaw +90 in both levels, as
     specified. The `ReadyButton` (was (130, -415.5, 145) on the bulkhead, its lit green cap poking through the
     junction box) moved to the starboard hull wall at (+200, -445, 145) yaw -90 in both levels; tests find it by
     class. `PF_FuelPort` and `PF_Check_Hose` (y -400 and -405) sit in or behind the bulkhead and don't reach the
     inner face. Placement script: `Tools/Tests/fx/f3_zones_place.py`.
   - Hull board at `FD_NoseBulkhead` socket `HullBoard`, one lens component per `Zone_<Id>` socket (relative
     transform zero).
   - Hull dial at console `Slot_HullDial` in place of the blank plate (hide or delete the blank plate there), the
     shared needle at its `Needle` socket.
   - Windshield overlays and junk at `FD_NoseBulkhead` socket `Glass` (relative zero, hidden by default).
4. Lamp pass test in PIE with `MI_Palette_Lamp` at the deck's real exposure, also while looking at a bright planet:
   `_Ok` centre pixel G highest, R under 120; `_Dent` R highest, G 90-180, B under 100; `_Hole` and `_Fire` R highest,
   G and B under 110; no lit lens with two channels at 250 or more.
5. Screenshots for art-director: the busy board from `PilotEye` looking up 20 deg and from the cabin at 5 m (both
   blink frames), the six wall states from across the hold, the engine bay states, the windshield states.

## Asteroid field and radar (milestone 4F, stage F4; built 16 Dec 2026, not yet imported)

Section 10 of `build_first_playable.py` (`--only AsteroidField`), from `Docs/Art/AsteroidField_Brief.md`. 22 new FBX
plus a re-export of `SM_FlightDeck_Console` (two new sockets, no geometry change) and `SM_FlightDeck_ThrottleLever`
(shafts 0.20 -> 0.16 m). Every other FBX and the renders 01-14 in the repo are the previous files (a full build was
checked against the pre-F4 build: the other 115 FBX are identical in geometry, UVs, slots and sockets). Palette cells
24-26 appended (`RockDust`, `RockShadow`, `ScopeAmber_Glow` FFA530 glow); cells 0-23 unchanged.

**Review 1 palette fix (17 Dec 2026, must-fix 2):** `RockDust` 9C8E7E -> **7B7063**, `RockShadow` 54493F -> **413830**
(the old colours at 0.6 x their linear value, so sunlit facets land 150-215 grey at the cabin's exposure). Roughness,
metal and emissive unchanged; no mesh changed (the rocks' UVs point at the cells). Only the palette was rebuilt, with the
new `--palette-only` flag (writes the two PNGs and `Palette.csv`, then stops: no FBX, render or .blend):
`"C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python
Art/FirstPlayable/build_first_playable.py -- Art/FirstPlayable --palette-only`. Pixel diff against the pre-fix PNG: exactly cells 24 and 25 changed (256 px each, 9C8E7E -> 7B7063 and
54493F -> 413830); against git HEAD (pre-F4) cells 24, 25, 26 (all three new in F4); `T_Palette_RMA.png` byte-identical
to the pre-fix file. The renders 15-17 still show the old rock colours. editor-operator re-imports the two palette
textures (`--set AsteroidField`); a fallback pair is in the brief if the sunlit facets miss 150-215.

**Review 1 round 2 (17 Dec 2026): the 0.5 x fallback.** In flight the 0.6 x rocks still read too bright (per rock, lit
side p90 223-245 with 15-44 % of lit pixels above 230; shade side p10 37-131), so per the brief's rule cell 24 `RockDust`
7B7063 -> **71675B** and cell 25 `RockShadow` 413830 -> **3B332C** (0.5 x the first colours' linear value; the brief's
floor, nothing lower without art-director). Same `--palette-only` run. Pixel diff against the round 1 PNG: only cells 24
and 25 changed (256 px each, 7B7063 -> 71675B and 413830 -> 3B332C; in the PNG they are the top row's first two 16 px
cells, the palette's V runs up), `T_Palette_RMA.png` byte-identical, `Palette.csv` only rows 24 and 25. No mesh changed.

Rebuild: `"C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python
Art/FirstPlayable/build_first_playable.py -- Art/FirstPlayable --only AsteroidField` (exports only section 10's FBX and
renders 15-17; the console and lever FBX need a full run or `--only FlightDeck`, which also rewrites renders 10/11).
Radar textures: `python Art/FirstPlayable/build_radar_textures.py`. Sounds: `python Tools/Audio/synth_sfx.py`.

Previews (stand-ins never exported):
- `Renders/15_AsteroidField.png` (+ `_Gray`): true-size row (common scale), the 3 x 3 at own scale, the same with the
  Starlight rim stand-in, the six-view silhouette sheet, the distance sheet on Deep Space / Earth Sky / Mars cards at
  90 deg HFOV, chunks and a frozen `NS_RockShatter`, the three junk meshes tumbling, a spin strip, hazard vs decor.
- `Renders/16_RadarScope.png` (+ `_Gray`): scope face-on with the sketch's intact and broken discs as the screen, scope
  3/4, the bar off / ROCK / ROCK + COLLISION + LEFT + LOW, the busy bar close, the knob at NEAR and FAR, the klaxon, the
  console 3/4 with everything placed.
- `Renders/17_RadarScope_PilotEye.png` (+ `_Gray`): `PilotEye`, 90 deg HFOV, level and -8 deg, throttle idle / cruise /
  full; the standing crew eye; the busy bar close-up. Throttle check (printed as `THROTTLE_CHECK`): with 16 cm shafts the
  lever covers nothing of the scope at idle or cruise; at full it covers the bottom of the disc below the dart line
  (294 of 1,741 sample points) and none of the dart or anything ahead of it.

### Assets

| Asset | Pivot | Tris (budget) | Collision / sockets |
| --- | --- | --- | --- |
| `SM_Asteroid_Small_01..03` | hit sphere centre, r 1.5 m | 28 / 32 / 36 (24-36) | none |
| `SM_Asteroid_Medium_01..03` | centre, r 4 m | 56 / 64 / 72 (48-72) | none |
| `SM_Asteroid_Large_01..03` | centre, r 10 m | 112 / 128 / 144 (96-144) | none |
| `SM_FX_RockChunk`, `_Dark` (mirrored) | centre, 30 cm | 8 each (8-12) | none |
| `SM_FlightDeck_RadarScope` | recess floor centre, +Z out, +X up the face | 779 (600) | none; slot 0 `MI_Palette`, slot 1 `M_RadarScope` |
| `SM_FlightDeck_ThreatBar` | front bottom edge centre, deck axes | 142 (500) | 1 UCX; 6 sockets below |
| `SM_FlightDeck_RockLamp_Off/_On` | lens seat centre, +Z out, +X up | 100 each (120) | none |
| `SM_FlightDeck_CollisionLamp_Off/_On` | seat centre | 67 each (100) | none |
| `SM_FlightDeck_ThreatArrow_Off/_On` | seat centre, points local +X | 18 each (40) | none |
| `SM_FlightDeck_RadarKnobPlate` | plate back centre, +Z out, +X up | 190 (300) | socket `Knob` (1.5 cm left of centre, on the face) |
| `SM_FlightDeck_RadarKnob` (redrawn, cockpit walls review 2) | skirt base centre | 122 (200) | none; +X = the pointer; FAR = +35 deg about local Z, NEAR = -35. A round Hi-Vis grip (no taper) and one pointer fin with an Ink line to its arrow tip at r 3.7, past the skirt; the HullCam selector uses it too |
| `SM_FlightDeck_Klaxon` | bracket wall face, +X out of the wall, +Z up | 420 (500) | none |

Rocks: **scale 1 = the hit radius**; every vertex sits at 0.85-1.10 r (printed per rock as `ROCK ...`: min 0.850-0.904,
mean 0.929-1.002, max 1.07-1.10). Flat-shaded, `RockDust` body with 24.5-26.6 % `RockShadow`; `StationPanel` fracture
faces on Small_02 (6.3 %), Medium_02 (9.7 %), Large_02 (6.9 %). Seeded per mesh name, so a rebuild is byte-stable.

Threat bar sockets (cm on the face, u = to the pilot's right, v = up the face; +Z out of the face): `Arrow_Left`
(-14.5, 0, points right), `Lamp_Rock` (-7.5, 0), `Lamp_Collision` (+1.5, 0), `Arrow_High` (+9.5, +1.9, points down),
`Arrow_Low` (+9.5, -1.9, points up), `Arrow_Right` (+14.5, 0, points left). Each lens is a sibling pair at one pivot:
show one (`_Off` on `MI_Palette`, `_On` on `MI_Palette_Lamp`).

New console sockets: `ThreatBar` at deck (-0.08, -0.27, 1.06); `RadarKnob` on the hood face at y -0.22, z 0.91, panel
frame. Every existing console socket is unchanged (checked).

### Materials

- `MI_Palette_Rock` (built by the import script): child of `M_Toon_Master` with the new `RimLight` static switch on,
  `RimStrength` 0.6, `RimColour` Starlight (1.0, 0.922, 0.686): Fresnel (exponent 3) x strength x colour x
  EyeAdaptationInverse, added to the emissive. The switch defaults off, so every other instance compiles as before. The
  hazard rocks use it; decor copies override to `MI_Palette`.
- `M_RadarScope`: built by hand in the editor (below). The import script assigns it to the scope's slot 1 when
  `/Game/Art/FirstPlayable/Materials/M_RadarScope` exists, else `MI_Palette` and a NOTE in the report.
- Radar textures in `Textures/Radar/` (`build_radar_textures.py`): `T_RadarScope_Graticule` 512 (R = rings at 0.2308 and
  0.4615 UV round (0.5, 0.6923), 2 px, plus 12 edge ticks; G = the own-ship dart, 24 px), `T_RadarScope_Noise` 64 (4 px
  blocks), `T_RadarScope_Blip` 32, `T_RadarScope_Ring` 32 (4 px stroke), `T_RadarScope_Bracket` 64 (6 px stroke). All
  sRGB off, no mips, never stream; Nearest on Noise only.

**RT contract (brief 4.3):** 256 x 256 canvas RT, R = phosphor intensity, G = hot marks; the dart at RT pixel (128, 177)
= UV (0.5, 0.6923); 5.08 m per pixel on FAR, a third on NEAR; `SweepAngle` in turns, clockwise from ahead. The screen
dome's UVs are planar 0-1: u = the pilot's right, v = up the face (UE texture V 0 = ahead).

### Departures from the brief

- Scope 779 tris against 600: the card text (two lines of baked letters) is most of the overage. The bezel and dome are
  already at 24 segments.
- The ROCKS MAY BE CLOSER card is 17 x 4.8 cm at 2 o'clock (cantilevered off the bezel, never over the screen): at
  1:30 the glare-shield lip hid it from `PilotEye`. Text cap 1.0-1.1 cm.
- ROCK legend cap 1.7 (2.0 does not fit the 6.6 cm inside the lens) and flat on the lens; FAR / NEAR cap 1.3-1.4.
- Silhouette test vs the radius rule: with every vertex inside 0.85-1.10 r a silhouette corner sharper than about
  100 deg is impossible (the outline holds a disc of 0.85 r, a tip reaches 1.10 r at most). Small rocks show 1-3 corners
  at 115 deg or less per view; Medium_01/_03 up to 2; Medium_02 and the large rocks read as rounded polygons. For
  art-director: loosen the band (for example 0.75-1.25 r) or drop "two corners under 90 deg".
- Junk back-face check (brief 3): nothing needed. Ray test (20,000 rays each, every side): Tray and Foil have no
  see-through faces; on the Tape 2 % of rays reach the inner side through the 1 mm open edge between its two sheets,
  never through a sheet (sub-pixel; closing it would cost about 180 tris).

### M_RadarScope (editor-operator builds it; there is no headless material-graph authoring here)

`/Game/Art/FirstPlayable/Materials/M_RadarScope`: Material Domain Surface, Blend Mode Opaque, Shading Model **Unlit**,
two-sided off. Parameters (names must match, the code sets them on a MID):

| Parameter | Node | Default |
| --- | --- | --- |
| `ScopeRT` | TextureSampleParameter2D, **Sampler Type Linear Color** | black (`/Engine/EngineResources/Black`) |
| `Graticule` | TextureSampleParameter2D, Linear Color | `T_RadarScope_Graticule` |
| `Noise` | TextureSampleParameter2D, Linear Grayscale (Masks) | `T_RadarScope_Noise` |
| `SweepAngle` | Scalar | 0 (turns, clockwise from ahead) |
| `SweepCentre` | Vector | (0.5, 0.6923, 0, 0) |
| `Static` | Scalar | 0 |
| `Power` | Scalar | 1 |
| `PhosphorColour` | Vector | (1.0, 0.376, 0.030) = FFA530 linear |
| `HotColour` | Vector | (1.0, 0.922, 0.686) = Starlight linear |
| `FaceColour` | Vector | (0.011, 0.011, 0.014) = Ink linear |
| `Brightness` | Scalar | 1.0 |

Graph (simplest as one Custom node, Output Type CMOT Float 3, inputs `UV` (TexCoord 0), `RT` (ScopeRT RGB), `Grat`
(Graticule RGB), `Snow` (Noise R, sampled at `UV * 4 + frac(floor(Time * 15) * float2(0.37, 0.71))`), `T` (Time), and
the scalar/vector parameters; then multiply the output by `Brightness` and by `EyeAdaptationInverse` and plug into
Emissive Color; Base Color black):

```hlsl
float2 d = UV - SweepCentre.xy;                       // sweep turns about the dart
float ang = frac(atan2(d.x, -d.y) / 6.2831853);       // 0 = ahead (up the screen), clockwise
float behind = frac(SweepAngle - ang) * 360.0;        // degrees behind the sweep line
float sweep = (behind < 1.5 ? 0.9 : 0.0) + 0.25 * saturate(1.0 - behind / 35.0);
float rr = length(UV - 0.5) / 0.5;                    // disc centre, for the edge darkening
float roll = (Static > 0.5 && abs(frac(UV.y - T * 0.5) - 0.5) < 0.025) ? 0.18 : 0.0;
float I = RT.r + Grat.r * 0.35 + sweep + Static * Snow * step(1.0 - 0.6 * Static, Snow) + roll;   // sparse snow: ~15 % of blocks at Static 0.25, ~60 % at 1.0
I = saturate(I * (1.0 - 0.35 * rr * rr)) * Power;
float3 c = I < 0.85 ? lerp(FaceColour, PhosphorColour, I / 0.85)
                    : lerp(PhosphorColour, HotColour, (I - 0.85) / 0.15 * 0.2);   // amber core: 20 % toward Hot at I = 1
if (RT.g > 0.5 || Grat.g > 0.5) c = HotColour * Power;
float ga = atan2(UV.y - 0.5, UV.x - 0.5) * 57.29578;   // glint: thin crescent, upper left (V down: 180-270)
if (ga < 0.0) ga += 360.0;
if (ga > 200.0 && ga < 245.0 && abs(rr - 0.93) < 0.03) c += HotColour * 0.12;
return c;
```

(Check the glint lands upper left on the placed scope; if it lands elsewhere, change the 200-245 window, not the UVs.)

Review 1 (17 Dec 2026, must-fixes 5 and 6) changed two lines above: the snow term is gated by
`step(1.0 - 0.6 * Static, Snow)` (Dented is sparse specks with every blip findable, Broken stays busy), and the core lerps
`* 0.3` toward `HotColour` (was `* 0.6`; fresh blips read amber, white stays the threat colour). Round 2 took the
brief's fallback: the editor's node now uses **`* 0.2`**, and the block above matches it. Paste the whole block into the
existing Custom node; nothing else changes.
Sweep direction, the dart and the `NavScopeTest` pattern are checked in PIE per brief 8.2.

### Import, build and placement (editor-operator, in order)

1. If `MI_Palette_Lamp` does not exist yet, run `--set FlightDeck` first.
2. Build `M_RadarScope` as above and save it (so the import finds it for slot 1).
3. Run `py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set AsteroidField`.
   It imports the 22 meshes and re-imports `SM_FlightDeck_Console` and `SM_FlightDeck_ThrottleLever`, the palette
   textures (cells 24-26), the five radar textures, adds the `RimLight` switch to `M_Toon_Master` if missing, builds
   `MI_Palette_Rock`, assigns slot 0 of the rocks, slot 1 of the scope and the lamp `_On` meshes, and writes
   `import_report_AsteroidField.txt`. Check every socket says `scale 100->1` and the ThreatBar has 6 sockets, the
   console its new `ThreatBar` and `RadarKnob`.
4. The console code (`AFlightDeckConsole`) mounts the scope at `Slot_Radar` (hiding the blank plate), the bar at
   `ThreatBar` and the lenses at its sockets by itself once the meshes exist: re-run the construction script (move the
   console actor 0 and back, or reopen the level) in both levels and check from `PilotEye`.
5. Place an `ARadarRangeKnob` and set it as the console's `LinkedRangeKnob` (it snaps to `RadarKnob`). Place
   `SM_FlightDeck_Klaxon` on the nose bulkhead's cabin face at about deck (+0.50, -1.50, 1.75) m, bell toward the cabin,
   turned 20 deg inward (yaw 160 in deck axes), and set it as `LinkedKlaxonHorn`.
6. Import the ten `Art/Audio/SFX/SFX_Rock*`, `SFX_Scope*`, `SFX_JunkSplat` waves to `/Game/Audio/SFX` (tick Looping on
   `SFX_RockKlaxon` and `SFX_ScopeStatic`; attenuation and volumes per `Art/Audio/README.md`).
7. Build `NS_RockShatter` (brief section 2, user param `User.Chunks` int, `SM_FX_RockChunk` / `_Dark`) and, if time,
   `NS_FieldDust`. Then aim its chunks with the code's two new user parameters: "NS_RockShatter: aim the chunks" below.
8. Tests and shots for art-director: brief 8.1 (rock exposure and rim; tune `RimStrength` once), 8.2 (scope readability,
   `NavScopeTest`, tune `Brightness` once), 8.3 (lamp test on the bar lenses).

### Review 1 round 3: editor steps (editor-operator, 17 Dec 2026)

Round 2 measured the rocks still hot and space brown through the glass, black without it. Three changes, then re-shoot.

1. **Rock cells.** Pull the round 2 palette into the editor: run
   `py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set AsteroidField` (re-imports both
   palette PNGs, as in round 1), or reimport just `/Game/Art/FirstPlayable/Textures/T_Palette_BaseColor` from
   `Art/FirstPlayable/Textures/T_Palette_BaseColor.png` (RMA is unchanged) and check sRGB on, Nearest, no mips. Save the
   texture. Spot check: the texture's cell 24 reads 71675B. Do not save any stale copy of it over the reimport.
2. **Windshield glass.** Open `/Game/Art/FirstPlayable/Materials/M_Windshield_Glass`, select the Scalar Parameter
   **`OpacityBase`**, set Default Value **0.0** (from 0.06). `OpacityGlint` stays **0.30**, `GlassColor` unchanged. Apply,
   save. (If an instance of it is on the mesh instead, set the override there.)
3. **Deep Space behind the stars.** Run `py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/build_starfield_space.py"`.
   It edits `/Game/Preflight/M_Starfield` (unlit, two-sided; emissive `T_Sky_Stars` x 4, built by
   `Tools/Tests/preflight/pf_make_assets.py`) without touching the star nodes: a Vector Parameter **`SpaceColour`**
   (linear **0.0070, 0.0086, 0.0273**, alpha 1 = `#14172E`) x a Scalar Parameter **`SpaceStrength` 1.0** x an
   **`EyeAdaptationInverse`** node, added to the star term (an Add with the description `DeepSpaceBackground`) and wired to
   Emissive Color. It saves the material and lists every `*Starfield*` actor in the open level with its slot 0 material:
   each must be `M_Starfield` (or an instance of it). By hand, the same: in `M_Starfield` add those three nodes, two
   Multiplies and an Add (A = the existing star Multiply, B = `SpaceColour` x `SpaceStrength` x `EyeAdaptationInverse`),
   Add -> Emissive Color, apply, save.
   **Exposure:** the background is exposure-compensated like the lamps and the scope face, so it lands near its swatch
   whatever auto exposure does. For the record: `FD_CockpitExposure` (`Tools/Tests/flight/f1_ppv.py`) clamps the deck to
   EV100 -2 .. -1 where it is placed; the docs' in-flight reading is near EV100 -4. Expected on screen through the centre
   pane (glass on): about (8-12, 10-16, 30-40), grey 13-22, blue highest (from the scope's Ink face: linear 0.011 lands
   16-25 grey; Deep Space is 0.87 x Ink's luminance).
   **One tuning value**, `SpaceStrength`: grey under 10 -> 1.5; over 35 -> 0.7. Never change `SpaceColour`.
   **Never re-run `pf_make_assets.py` on its own afterwards:** it deletes all of `M_Starfield`'s nodes and rebuilds the
   black version. If it is re-run, run `build_starfield_space.py` after it.
4. **Re-shoot** (client at `PilotEye`, field core, colour and grey; the glass shown): F2_collision, L1_core, C1_bar_b,
   C2_dented, C2_broken, F2_pa_subtitle, plus
   - empty space through the centre pane (`Tools/Tests/flight/f4r2_space.py` with glass shown and hidden): pass = blue
     highest, grey 10-35, and the two readings within about 5 grey of each other (the glass adds no veil);
   - rocks (`f4r2_rocks.py`): sunlit `RockDust` 150-215 with none above 230, shade facets 60-120. This is the brief's
     floor (0.5 x): if the lit side is still above 215, report, do not go darker; art-director then calls a flight-phase
     sun or exposure instead;
   - then the rim (brief must-fix 3, `RimStrength` 0.6 first) and the blip core (`* 0.2`: R at least 200, G 140-185,
     B at most 110).
   If a veil is still there with `OpacityBase` 0.0 (space with glass more than 5 grey above space without), the lit
   body's specular is leaking: report it, don't change other glass values.

### NS_RockShatter: aim the chunks (Review 1; editor-operator)

What the code does (`AAsteroidFieldActor::PlayShatter`): spawns `NS_RockShatter` at the touch point with rotation
`HitNormal.Rotation()` (so the component's +X is the hit normal) and scale = the rock's DrawScale clamped 0.05-1, then
sets `User.Chunks` (12 shatter, 4 chip), **`User.HitNormal`** (world unit vector, hull -> rock, i.e. out of the hull) and
**`User.RockVelocity`** (world cm/s, the rock's velocity relative to the ship before the hit). The built system (from
`Tools/Tests/fx/f4_rockshatter.py`) ignores the last two: its `Chunks` emitter flies out in a 3-12 m/s sphere. Brief
section 2 wants: 3-12 m/s in a **70 degree cone** (35 degrees either side of the normal) away from the hull, **plus 30 %
of the rock's relative velocity**. Only the `Chunks` emitter changes; `Dust` and `Flash` stay as built.

Stock modules only. In 5.8 the old "Add Velocity in Cone" module is hidden from the library (deprecated); use **Add
Velocity** (`/Niagara/Modules/Spawn/Velocity/AddVelocity`, the combined Linear / In Cone / From Point module) twice.

1. **User parameters** (system User Parameters panel): add `HitNormal`, type **Vector** (Vector3f, not Position),
   default **(1, 0, 0)**; add `RockVelocity`, type **Vector**, default **(0, 0, 0)**. Names exact: the code sets
   `User.HitNormal` / `User.RockVelocity` with `SetVariableVec3`. `User.Chunks` stays.
2. **`Chunks` > Particle Spawn > the Set Parameters module:** delete the `Particles.Velocity` entry (the random sphere).
   Keep `Particles.MeshIndex`, `ChunkS`, `ChipAxis`, `ChipRate`. Nothing else in the stack sets velocity.
3. **Add Velocity #1, the cone** (Particle Spawn, below Set Parameters):
   - `Velocity Mode` = **In Cone**
   - `Coordinate Space` = **World** (the axis is a world vector; the module turns it into the emitter's local space)
   - `Cone Axis` = link **`User.HitNormal`**
   - `Cone Angle Mode` (if shown) = **Degrees**; `Cone Angle` = **70**; `Inner Cone Angle` = **0**
   - `Distribution Along Cone Axis` = **0** (even spread over the cone)
   - `Velocity Speed` = dynamic input **Random Range Float**, Minimum **300**, Maximum **1200** (cm/s)
   - `Use Cone Falloff` (speed falloff from the axis) = **off**; `Velocity Speed Scale` = **1.0**
4. **Add Velocity #2, the rock's carry** (Particle Spawn, below #1):
   - `Velocity Mode` = **Linear**; `Coordinate Space` = **World**
   - `Velocity` = dynamic input **Multiply Vector By Float**: Vector = link **`User.RockVelocity`**, Float = **0.3**
   - `Velocity Speed Scale` = **1.0**
5. **`Chunks` emitter properties:** keep **Local Space on** (the component scale shrinks the burst with DrawScale, as
   built) and CPU. Fixed Bounds **-15000..15000** on all axes (was +-1500): 30 % of a 120 m/s pass is 36 m/s, so a chunk
   travels up to about 120 m in its 2.5 s and a 15 m box would cull the burst while chunks are still on screen. Cap stays
   12, `Dust` / `Flash` bounds stay +-1500. `SolveForcesAndVelocity` in Particle Update stays (it integrates the velocity).
6. Compile, poll `GetSystemCompileState` until not compiling and not stale, then save (Gotchas: never save mid-compile).

Scripted (NiagaraToolsets, `f3_fx_lib.py` helpers): `module(em, PS, '/Niagara/Modules/Spawn/Velocity/AddVelocity')`
twice; set `Velocity Mode` with `enum_in` (enum `/Niagara/Enums/Utility/ENiagara_VelocityMode`, Linear / In Cone / From
Point); `Coordinate Space` with `enum_in` on `/Niagara/Enums/ENiagaraCoordinateSpace` (Simulation / Local / World); the
links and the random speed as HLSL inputs with `hl`: `User.HitNormal`, `lerp(300.0, 1200.0, rand(1.0))`,
`User.RockVelocity * 0.3`. Read the real input and enumerator names from the stack first (`stacks()` /
`GetEmitterTopology`): the names above are the module's display names.

**Checks**
- a. **Cone width** (Niagara editor preview: identity transform, so the default `HitNormal` (1, 0, 0) = preview +X).
  Fire the system five times and view it from the side (down -Y): every chunk path within about 35-40 degrees of +X,
  none behind the spawn point. If the outermost paths are near 70 degrees off the axis, this version reads `Cone Angle`
  as the half angle: set it to **35**. Report which.
- b. **Carry:** set the `RockVelocity` default to (0, 3000, 0) for a moment: the whole burst drifts +Y at about 9 m/s on
  top of the cone. Put it back to (0, 0, 0) before saving.
- c. **In PIE through the game's code** (Python-spawned systems never activate in PIE, see Gotchas), 2 players: a small
  rock shattering and a medium one chipping. Chunks leave the hull outward round the contact normal and drift with the
  rock's motion, on host and client alike (cosmetic: each machine rolls its own chunks, only the direction must agree).
- d. **Head-on hits (watch for this):** `RockVelocity` mostly points **into** the hull (rock -> ship), so on a head-on hit
  30 % of it (for example 36 m/s inward) beats the 3-12 m/s cone and the chunks fly into the ship; particles have no
  collision, so they can show inside the cabin. If any chunk is seen inside the cabin or through a porthole from inside,
  set #4's `Velocity` to this expression instead of the multiply (a stock "New Expression" input) and tell art-director,
  since it departs from the brief's wording: it keeps the sliding part of the rock's velocity and drops the part that
  points into the hull.
  `0.3 * (User.RockVelocity - min(dot(User.RockVelocity, User.HitNormal), 0.0) * User.HitNormal)`

## Inside repairs (milestone 4F, stage F5; built 17 Dec 2026, not yet imported)

Brief: `Docs/Art/InsideRepairs_Brief.md` (sketch `Docs/Art/InsideRepairs_Sketch.png`), `Docs/ArtStyle.md` "Repairs (F5)",
spec `Docs/ShipFlightDamage_Plan.md` "F5 spec: inside repairs". Section 11 of `build_first_playable.py`
(`SECTION = 'InsideRepairs'`); the F3 meshes the brief changed are built in section 9 with the shared `patch_plate()`
and exported with `--only DamageZones`. Every Must and Should item is built; the Coulds (`SM_FX_Paper`,
`SM_Zone_ZapCard`, `SM_Cabin_OxygenBag`, `NS_PaperBits`) are not.

Rebuild (headless Blender, the scratch-folder method in `Docs/Gotchas.md`: copy back only the files below):
```
blender -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- <scratch> --only InsideRepairs
blender -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- <scratch> --only DamageZones
python Art/FirstPlayable/build_repair_textures.py            # Textures/Icons/T_UI_FoamSplat.png
python Tools/Audio/synth_sfx.py LeakHiss ... LostOverboard   # the 36 F5 rows (Art/Audio/README.md)
```
(`<scratch>` needs `Textures/Palette.csv`.) `--only InsideRepairs` writes the 35 FBX below and renders 18 and 19;
`--only DamageZones` writes the eight re-built zone FBX (and renders 12-14, which show the new `_Patched`).

Renders: `Renders/18_InsideRepairs.png` (26 tiles: the locker full and empty, its nose end, the brackets, the poster, the
tools at 3/4 and side-on, the tape siblings and dial needles, the silhouette sheet, the bay row of plate / bead / taped
states, the swap pair, the flap at rest and lifted, a weld arc and the weld done, tape peel, the draft, edge whistle, the
tie-down popped and bolted, the foam bench, the zap, the lens bench, a put-out fire with steam and splats, the windshield
taped / patched), `Renders/19_InsideRepairs_InHand.png` (2 x 3 first-person shots at 90 deg HFOV with the crosshair:
plate held, welder near and at the end of its cable, tape, wrench, extinguisher on a fire). `_Gray` copies of both.

### Assets (tris against the brief's budget; all FBX in metres, +Z up)

| Mesh | What | Tris (budget) | Collision |
| --- | --- | --- | --- |
| SM_Tool_PatchPlate | The standard F5 plate: slate 60 x 60 x 1.2, stencil, four chrome magnet pucks, two Hi-Vis bar handles | 581 (600) | 1 UCX box 60 x 60 x 2.7 (X 0-2.7), handles left out |
| SM_Tool_PatchPlate_Bead_01..12 | One weld-bead run each (the `_Patched` bead, same lumps), pivot = the plate's pivot | 15 each (60) | none |
| SM_Tool_Welder | "Spark-O-Matic Jr.": Hi-Vis grip, teal body, orange stripe, CABLE dial, gooseneck, stencil | 1,193 (1,200) | 2 UCX: body + grip, gooseneck |
| SM_Tool_Welder_Needle | Dial needle | 30 (30) | none |
| SM_Tool_WelderCable | 1 m orange cable segment (8 sides, an Ink band at 50 cm), +X along | 48 (50 / m) | none |
| SM_Tool_TapeRoll / _Low / _Empty | Gibby-Grip roll: tape r 7 / 5.5 / core only, Hi-Vis core, badge, tail | 326 (400) / 326 (350) / 104 (150) | 1 UCX 12-sided cylinder each (its own radius) x 5 |
| SM_Tool_Wrench | Chrome wrench, Hi-Vis grip, IF FOUND / RETURN TO GIBBY tag | 489 (500) | 2 UCX: shank + grip, jaw head |
| SM_Tool_Extinguisher | Orange can, FIRE label, horn, gauge, Hi-Vis handle and lever | 1,359 (1,400) | 3 UCX: 12-sided can, valve head + handle box, 8-point horn hull |
| SM_Tool_Extinguisher_Needle | Gauge needle | 30 (30) | none |
| SM_Tool_ExtinguisherBracket | Back plate with the can's halo, foot cup, C-band, FIRE EXTINGUISHER sign | 657 (700) | 1 UCX box round the back plate (sign none) |
| SM_RepairLocker | The shadow board round the hold porthole: header, plate rack and tray, hooks, halos, outlet | 2,340 (2,500) | 2 UCX: board slab 180 x 4 x 133, tray floor 74 x 22 x 1.5 |
| SM_RepairLocker_Reel | Cable reel (Ink knob) | 278 (300) | none |
| SM_Zone_TapeFlap | The loose tape end (6 x 8, two-sided), pivot on its hinge line | 12 (12) | none |
| SM_Zone_Windshield_Taped | Windshield tape hash over the shattered hole, `Flap` socket | 376 (600) | none |
| SM_FX_TapeStrip | Curled tape strip for `NS_TapePeel` | 12 (4-24) | none |
| SM_Zone_TieDown_Bolted | Splice plate and three hex bolts over the popped rail | 148 (300) | none |
| SM_HullBoard_Lens_HoleHeld | The `_Hole` triangle with an Ink tape bar instead of the "!" (`MI_Palette_Lamp`) | 55 (120) | none |
| SM_FX_Puff_Foam / _FoamBlue | Starlight / EarthSky puff (lit `MI_Palette`) | 20 / 20 (4-24) | none |
| SM_FX_Bolt | Zigzag bolt, Starlight glow with an Ink copy behind (`MI_Palette_Lamp`) | 24 (24) | none |
| SM_Decal_FoamSplat_Floor | Lumpy foam blob 60 x 40, 2 mm proud | 55 (80) | none |
| SM_Poster_PatchItUp | HOLE? NO PROBLEM! poster, 50 x 70 | **1,149 (800): over** | none |

Re-built F3 meshes (`--only DamageZones`): `SM_Zone_WallPanel_Intact` 346, `_Dented` 382, `_Holed` 645 (all gained
`PatchSeat`), `_Patched` 999 (1,100; no tape now), `_Riveted` 1,245 (1,300; no pucks), `_Taped` 691 (700; flap cut short,
`Flap` socket), `SM_Zone_Windshield_Shattered` 366 (800; `PatchSeat`), `SM_Zone_Windshield_Patched` 821 (1,300).

**Over budget: `SM_Poster_PatchItUp`, 1,149 against 800.** The lettering alone is 837 tris (the small line 484):
`bm_text` triangles do not shrink when the text is scaled to fit. Every word in the brief is kept; to reach 800,
drop the small line TEMPORARY REPAIRS. PERMANENT SMILES. GOPHER SPACELINES. (art-director's call).

Busy cabin (locker + reel, two brackets with cans, all tools, plate + 12 beads, 9 m of cable, two `_Patched` zones, the
poster): about 13,100 tris (15,000), effects not counted.

### Pivots, sockets and physics (cm, Blender axes; in Unreal flip Y; `import_to_unreal.py` resets the scale and roll)

Every tool's pivot is where the hand holds, +X the working direction, +Z up. Masses are the spec's (physics-netcode sets
them as overrides); CCD on anything thinner than 4 cm.

| Mesh | Pivot | Sockets | Mass, CoM, CCD | Bounding radius (measured) |
| --- | --- | --- | --- | --- |
| PatchPlate | The seat point: back centre, the pucks' contact plane; +X out of the front | Grip_L / Grip_R (4.2, -+25, 0); Bead_01..12 (leading end of each run, +X out; Bead_01 at (0.9, -11.4, -30.6)) | 4 kg, centre, CCD on | 40.7: plugs |
| Welder | Grip centre, +X along the torch | Tip (29.1, 0, 6.1), +X along the torch (25 deg down); CablePoint (-16, 0, 11), +X out of the back; Needle (4, 0, 17.6), +Z out of the dial face (tilted 30 deg back) | 3 kg, CoM in the body | 24.4: plugs |
| TapeRoll / _Low / _Empty | Roll centre, +X along the axis (badge side) | none | 0.5 kg | 10.7 / 9.1 / 7.2: goes out a hole |
| Wrench | Grip centre, +X to the open jaw, lying flat, +Z out of the face | Jaw (17.4, 1, 0); Lanyard (-14.1, 0, 0) | 1 kg, CCD on | 17.6: goes out a hole (under 18) |
| Extinguisher | Carry-handle grip, +X = the jet | Nozzle (29, 0, -10.6), +X along the jet; Gauge (-7.2, 0, -6.5), +Z out of the face (45 deg up) | 6 kg, CoM about z -28 (low in the can) | 32.1: plugs |
| ExtinguisherBracket | Wall face at floor level, wall frame (+X along the ship, +Y into the cabin) | Home_Extinguisher (0, 13, 75), the can's grip pivot, +X along the wall | static | - |
| RepairLocker | Wall face at floor level on the porthole axis, wall frame | Home_Plate_1/2/3 (0, 17.6 / 12.8 / 8.0, 42.2), plates leaning back 6 deg; Home_Welder (70, 11, 104), +X to the aft end; Home_Wrench (-52, 6.6, 117.2), +X up; Home_Tape (-74, 7.7, 122); CableOutlet (79, 5.2, 74), +X out of the board (the `UHoseTetherComponent` anchor, 900 cm, axis X, `SM_Tool_WelderCable`); Reel (60, 4, 38) | static; every tool at home is 1 cm clear of both boxes | - |
| WallPanel_* | as F3 | `PatchSeat` (0, 13.1, 179.4): the `Hole` point, +X out of the panel, turned 4 deg about +X (the plate's seated pose: the prop's pivot goes exactly here) | - | - |
| WallPanel_Taped | as F3 | `Flap` (-21, 13.9, 172.9): the hinge of `SM_Zone_TapeFlap`; rest = the socket, lift by rotating about the socket's +Y (render 18: -20 deg rest, -55 deg in the 50 s flutter) | - | - |
| Windshield_Shattered / _Patched / _Taped | deck (bulkhead `Glass` socket) | `PatchSeat` (-0.3, -90, 150), +X toward the cabin, turned 4 deg; `_Taped` also `Flap` (-0.6, -90.3, 154) | - | - |

Siblings swap at one pivot: the tape roll `_Low` at 1 use left and `_Empty` at 0; the welder needle at
`135 - 270 x slack` (UE yaw `-135 + 270 x slack`, Gotchas), the extinguisher needle at `charge / 12`; bead run n shows at
weld n / 12.

### State map additions (gameplay-coder)

| Zone state | Wall zones | Nose |
| --- | --- | --- |
| Holed, a plate seated (square or crooked), not welded | `_Holed` + the plate prop at `PatchSeat` (crooked = +4..12 deg about its +X) + `NS_Hiss` `User.Mode` 2 | `_Shattered` + plate prop |
| Welding | + bead runs 1..n at the plate's pivot, `NS_WeldArc` at `Bead_n` | same |
| Welded (100 %) | square the plate (0.12 s), `NS_WeldDone`, hide prop and beads, show `_Patched` | `_Patched` |
| Taped (0-50 s / 50-60 s) | `_Taped` + `SM_Zone_TapeFlap` at `Flap` (rest / flutter, `NS_Hiss` Mode 2 after 50 s) | `_Shattered` + `Windshield_Taped` + flap |
| Tape fails | `NS_TapePeel` at `Hole`, back to `_Holed` | scale 0.7 |
| Rail popped / bolted back | `SM_Zone_TieDown_Popped` / `SM_Zone_TieDown_Bolted` (for the rest of the mission) | - |
| Board lens | `_Hole` blinking while leaking; `_HoleHeld` steady when taped, plugged, corked or a plate seated before the weld ends | |

### Departures from the brief

1. Locker board top at z 1.43, not 1.40: the porthole cut needs a 3 cm bridge over it.
2. The plate tray is 4 cm deeper than drawn (y 4-26) so three leaning plates clear the board, and its UCX is the floor
   only (a box round the whole tray would hold a plate inside it on unlock).
3. Four thin chrome divider rods (r 0.45, 5 tall), not three, sitting in the 13 mm gaps between the plates.
4. The welder hangs 11 cm off the board on longer J-hook arms than drawn (every tool at home 1 cm clear of the UCX).
5. Extinguisher can z -44..-15 (7 cm shorter than the brief's -46..-8) so the fingers fit under the carry bar; the same
   overall height. Its UCX follow the built can.
6. Patch plate: pucks 8-sided, handle bars 8-sided with no bevel, posts square, stencil at text resolution 1, to meet
   600 with the shared function (the same in `_Patched`, `_Riveted` and the windshield patch). `_Riveted` drops the
   magnet pucks (riveted from outside; it was 1,341 against 1,300 with them).
7. The windshield plate spans the right pane from the mullion to the outer frame, its edges tucked into the mullion and
   the reveal (the brief's call 9 plate, placed where the right pane allows).
8. The poster's small line runs as one line, and the poster is over budget (above).
9. The AFT extinguisher at y about -565, the welder outlet at the locker's nose end, and the locker's two collision boxes
   follow the brief (its "Clashes" 4 and 7), not the plan.

### Niagara systems (editor-operator builds them; there is no headless Niagara authoring)

Folder `/Game/Art/FirstPlayable/FX/`, the F3 conventions ("Damage zones" > Niagara systems: CPU, fixed bounds, no
lights, mesh renderers with the meshes' own materials, Scalability Low halves the rates, socket +X = out of the
surface). Full numbers in the brief's sections 3, 4, 6, 7 and 9; the short form:

1. **NS_WeldArc** (bounds +-150; at `Bead_n`, or the welder's `Tip` with `User.Shower` = 1). `Core`: one `SM_FX_Spark`
   scale 4, camera-facing, random roll every frame, scale jitter +-20 % (never off and on). `Sparks`: `SM_FX_Spark` /
   `_Orange` 50/50, 25 per s, 150-350 cm/s in a 70 deg cone round +X, gravity -980, life 0.3-0.5, scale 1.5 to 0, max 16.
   `Fume`: `SM_FX_Puff` 3 per s, r 2 to 8, rising 40 cm/s, life 1, max 4. `User.Shower` (bool/float): no core, sparks
   40 per s. Optional light off. Cap 22.
2. **NS_WeldDone** (one shot at the plate centre; bounds +-150). `Ring`: 10 `SM_FX_Puff_Light` round the edge (r 30),
   out at 80 cm/s, scale 0.5 to 1.5 to 0 over 0.5 s. `Flash`: one `SM_FX_Spark` scale 8, 0.08 s. `Sparks`: 12 (50/50).
3. **NS_TapePeel** (one shot at `Hole`; bounds +-100; Local Space on). `Strips`: 5 `SM_FX_TapeStrip` from a ring r 15,
   100-180 cm/s out (+X) and sideways, spin 180-360 deg/s; after 0.25 s Point Attraction to the origin (strength about
   1,200); kill within 8 cm of the origin or at 1.2 s; scale 1 to 0.6. `Puffs`: 2 `SM_FX_Puff_Light`. Component scale
   0.7 on the windshield.
4. **NS_FoamJet** (at `Nozzle` while spraying; bounds +-400; user float `User.Pressure` 0-1). `Foam`: two emitters,
   `SM_FX_Puff_Foam` (60 %) and `SM_FX_Puff_FoamBlue` (40 %), 40 per s x Pressure together, 550-700 cm/s x Pressure along
   +X in a 20 deg cone, Drag 2.0, gravity -150, scale 0.15 to 1.0 over the first 60 % of life and to 0 over the last
   15 %, life 0.55-0.7, spin 90 deg/s, max 30. `Core`: `SM_FX_Streak` 15 per s at 700 cm/s, life 0.12, velocity-aligned,
   scale 1.2, max 3.
5. **NS_Steam** (one shot at the fire's `Fire` socket, world up; bounds +-200). 12 puffs (70 % `SM_FX_Puff_Foam`, 30 %
   `SM_FX_Puff_Light`), rising 90-140 cm/s, spreading 30 cm/s, scale 0.3 to 2.0 to 0 over 1.2-1.6 s, spinning.
6. **NS_Fire_Small: add `User.Size`** (float, default 1.0): multiply every flame emitter's spawn rate and mesh scale,
   and the smoke's spawn height, by it. Code uses 0.75 / 1.0 / 1.3, foam brings it down to 0.3.
7. **NS_Zap** (one shot at the box's `Sparks`; bounds +-200; user vector `User.Target`, world space). `Flash`: one
   `SM_FX_Spark` scale 10, 0.1 s, once. `Bolts`: 8 `SM_FX_Bolt` at random points along the first 60 % of the line
   socket -> Target, random roll, scale 1-1.6, life 0.15-0.25, no motion. `Sparks`: 16 (50/50) out of +X at 200-450 cm/s,
   gravity. `Smoke`: 3 `SM_FX_Puff` rising. Starlight only, never blue.
8. **NS_SmackPuff** (Should; one shot at the box's `Smoke`): 4 `SM_FX_Puff_Light` at 60 cm/s, life 0.5.
9. **NS_ZapFrizz** (Should; attached to the zapped player's head for 3 s, owner-no-see): 3 `SM_FX_Bolt` at scale 0.4
   popping round the helmet, 3 per s, life 0.25.
10. **NS_Draft** (at `Hole` while leaking; bounds +-500; user float `User.Burst`). `Streaks` (`SM_FX_Streak`) and
    `Streaks_Ink` (`SM_FX_Streak_Ink`): 6 per s each, born on a shell r 150-450 in a 70 deg cone round +X, Add Velocity
    from Point (negative) 150-250 cm/s toward the origin, velocity-aligned, mesh scale (1, 2, 2), scale 0 to 1 over the
    first 20 % of life; kill within 60 cm of the origin or at 2.5 s; max 8 each. `User.Burst` = 1: spawn x3, speed x2.
11. **NS_Hiss: add `User.Mode`** (int, default 1): 1 = as now; 2 = only a new emitter `EdgeWhistle` (4 + 4 two-tone
    streaks per s on a ring r 38-42 round the socket axis, 8 cm out, inward at 120 cm/s, life 0.12, scale 0.6, max 8);
    0 = off.

Budget check (brief 14.2): worst case on screen under 250 particles and 4,000 particle tris.

### Import, build and placement (editor-operator, in order)

1. In the open editor (Python console):
   `py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set InsideRepairs`
   It imports the 35 new meshes, re-imports the eight F3 zone meshes in place, imports `T_UI_FoamSplat`, sets
   `MI_Palette_Lamp` on `SM_FX_Bolt` and `SM_HullBoard_Lens_HoleHeld`, and checks "Used with Niagara Mesh Particles" on
   `M_Toon_Master`. Read `import_report_InsideRepairs.txt`: 43 meshes, the sockets above with scale 1, collision prims
   PatchPlate 1, Welder 2, TapeRoll x 3 1 each, Wrench 2, Extinguisher 3, Bracket 1, Locker 2.
2. Import the 36 new WAVs from `Art/Audio/SFX` to `/Game/Audio/SFX` (Looping on the loops; attenuation and volume in
   `Art/Audio/README.md`).
3. Build the Niagara systems above.
4. Place (both levels): the locker at world (+200, -900, 35), yaw -90 on the starboard wall (check the board faces into
   the cabin and the outlet is at the nose end: the cable must reach the windshield hole within 8 m); the AFT bracket on
   the starboard wall at about y -565 and the FORE bracket on the port wall at about y -1365, each 5 cm clear of porthole
   rings, ribs and buttons; the poster on the starboard wall at about y -765, bottom at z 70.
5. Run the in-game checks in the brief's 14.2 with colour and grey shots for art-director.

## EVA (milestone 4F, stage F6a; built 17 Dec 2026, Review 1 fixes the same day; not yet imported)

Brief: `Docs/Art/EVA_Brief.md` (sketch `Docs/Art/EVA_Sketch.png`), `Docs/ArtStyle.md` "EVA (F6)", spec
`Docs/EVA_Plan.md` ("Art brief calls" settles the brief's clashes). Section 12 of the build lives in its own file,
`build_eva.py`, exec'd by `build_first_playable.py` (`SECTION = 'EVA'`; hooks: `eva_meshes()` before the build loop,
`eva_post_build()` after it, `eva_previews()` before the FBX export, `eva_renders()` with the other render branches).
Only F6a is built: the airlock, the suit, the locker and reels, the tether, the grab rails, the exterior hull and the
crew bar. The F6b tools, decals and junk sockets are in "EVA jobs (F6b)" below; the damaged zone states and the F6c tug
are not built.

Rebuild (headless Blender, the scratch-folder method in `Docs/Gotchas.md`: copy back only the files below):
```
blender -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- <scratch> --only EVA
blender -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- <scratch> --only FlightDeck
python Art/FirstPlayable/build_eva_textures.py               # Textures/Icons/T_UI_HelmetFrame.png
python Tools/Audio/synth_sfx.py DoorWheel ... AdriftBuzzer   # the 30 F6a rows (Art/Audio/README.md)
```
(`<scratch>` needs `Textures/Palette.csv` and, for render 21, `Textures/Icons/T_UI_HelmetFrame.png`.) `--only EVA`
writes the 73 FBX below and renders 20-22; `--only FlightDeck` is only for `SM_FlightDeck_Console.fbx` (new `CrewBar`
socket; copy back that one file). `EVA_NORENDER=1` in the environment skips the EVA renders (a fast check run).

`T_UI_HelmetFrame` (Jake, Dec 2026: an elliptical visor with a soft vignette, not the square-cut frame of the brief's
section 8). 1920 x 1080 RGBA, straight alpha, stretched over the whole view, so it is set in screen fractions and the
ellipse stays an ellipse on 16:9, 16:10 and 21:9 (only wider or narrower). Visor ellipse r = sqrt((u/1.04)^2 +
(v/1.10)^2) with u, v from -1 to 1: clear inside r 0.80 (holds the middle 60 % x 60 %, asserted), an Ink vignette
(eased smoothstep) from there to the solid Ink rim at r 1.12. The corners are solid rim; the top-edge middle is about
15 % Ink and the side middles about 35 %. The neck ring (Hull Cream, 3 % of the height in the middle to 9 % at the
corners, eight Chrome Trim rivets between 16 % and 84 % of the width) and the ear discs keep their brief shapes and sit
under the vignette, so the ring sinks into the rim at the corners; the two Starlight glint arcs (25 %) follow the visor
edge in the upper left. Palette swatches only. The script prints `HUD READ` lines, the frame's alpha under each HUD
element at ToTheMoonHUD.cpp's positions: the crosshair, the use prompt and notice, the wrist strip as the HUD draws it
(centre, 0.80 x height) and the held-tool strip all sit at 0.00-0.02; the Next-step panel at its typical width averages
0.06 (max 0.41 at its ends), and only a panel wrapped to its full 0.8 x width runs its ends into the solid top corners
(mean 0.27). The dev-only mission lines (top left, 24 px in) start in the solid corner (mean 0.35-0.46): their white text
stays legible on Ink, it just loses the frame's see-through. The brief's bottom-left wrist strip position (not what the
HUD draws) would sit in the rim (mean 0.77): its own Ink panel keeps it legible, but it would read as part of the rim.
The build prints `EVA PILOTEYE` (nose samples visible through the windshield from `PilotEye`: must be 0),
`EVA CREWBAR` (the bar's sightline), `EVA RADIUS` (the grabbable props), `EVA RAIL` (run lengths) and `EVA RAIL frames`
(each rail segment's surface normal against the rail: 137 of 145 square within 1 deg; the rest are where the surface
bends under a segment, worst 16 deg where the nose drops meet the chin's flank).

Renders: `Renders/20_EVA_Airlock.png` (17 tiles: the room from the inner door and from the hatch; the hold side with the
door, the twin panel and the EVA station; the door shut and open; frost 1-3 through the porthole from the hold, a lit Hull
Cream card in the room behind the glass as the hold sees it in game; the hatch
shut and open, inside and outside; the CYCLE panel off / SEALED / CYCLING / OPEN; the seal lamps safe / vacuum; the
locker full, suit 1 out, empty; reel 1 at home FREE, reel 2 at the end of the line LOCK), `Renders/21_EVA_Suit.png` (a
crude stand-in body suited, front / side / back with the beacon lit / back with it off, at about 4 m and at 15 m on Deep
Space and Hull Cream cards; the silhouette sheet, suited vs a bubble-helmet passenger stand-in; T_UI_HelmetFrame over a
16:9 90 deg view of the hold with the crosshair and a wrist-strip mock-up where the HUD draws it, centred with its top
at 0.80 x height), `Renders/22_EVA_Exterior.png` (top, port side,
3/4 front with the rail network; from the hatch forward along the port flank; from a cabin porthole down at the wing and
pod; 20 m out; the PilotEye 90 deg view with the F4 deck as built (scope, threat bar, range knob, hull dial) and a
close look at the crew bar; an intact outer plate and the port flank rail, pod and the spur's end hoop, the dish 3/4 front
at bowl height, nozzle and the aft spurs; Review 1 additions: a close-up of `RailStart` with its end hoop, the nose 3/4,
the dish from the spine rail). `_Gray` copies of all three.

### Assets (tris against the brief's budget; all FBX in metres, +Z up)

| Mesh | Tris (budget) | Notes |
| --- | --- | --- |
| `SM_Airlock_Room` | 1,504 (3,500) | 15 UCX: floor, ceiling, aft and fore walls, inner wall in 3 boxes round the door, outboard wall as 8 wedges round the hatch circle |
| `SM_Airlock_InnerDoor_Frame` / `_Leaf` / `_Wheel` | 975 (1,500) / 656 (900) / 372 (400) | leaf: 2 slots, slot "M_Windshield_Glass" = the porthole glass |
| `SM_Airlock_Porthole_Frost_1` / `_2` / `_3` | 132 / 216 / 360 (Review 1: up to 400 for `_3`) | separate crystals round a round clear middle (Review 1 fix 3): film one-sided copies at +0.2 / 0 mm, flakes at +0.7 / -0.5 mm (over the film from both sides); small flakes are two crossed triangles |
| `SM_Airlock_OuterHatch_Frame` / `_Leaf` | 1,328 (1,400) / 1,138 (1,200) | frame: no collision (the room's wedges) |
| `SM_Airlock_HomeLamp_Off` / `_On` | 30 (60) | |
| `SM_Airlock_CyclePanel` / `_CycleButton` | 648 (900) / 136 (150) | placed twice |
| `SM_Airlock_Lens_Green` / `_Orange` / `_Red` `_Off` / `_On` | 78 / 58 / 67 (80-100) | |
| `SM_Airlock_PlateRack` | 374 (600) | 2 UCX |
| `SM_Tool_HullPlate` | 703 (700) | 1 UCX 100 x 100 x 2.5, 6 kg, CCD on, bounding radius 68 cm |
| `SM_Airlock_DRing` | 230 (250) | |
| `SM_Suit_Helmet` | 1,076 (1,800) | 2 slots, slot "M_Windshield_Glass" = the bubble (glints by vertex alpha) |
| `SM_Suit_Backpack` / `_ChestBox` / `_Belt` | 794 (1,500) / 252 (600) / 392 (700) | |
| `SM_Suit_Beacon_Off` / `_On`, `SM_Suit_ChestLamp_Off` / `_On` | 20 (60), 60 (60) | |
| `SM_Suit_Number_1` / `_2`, `SM_Suit_EarNumber_1` / `_2` | 2-10 (40) | |
| `SM_SuitLocker` / `SM_SuitLocker_Suit` | 1,228 (2,500) / 1,926 (3,000) | suit: 2 slots (glass). Review 1 item 7: the slate back now sits inside the walnut sides and top (it shared their outer faces: the z-fight noise); a probe finds no other coplanar overlaps in the locker, reel bodies, drum or crank (the drum's noise is preview shading) |
| `SM_TetherReel_Body` (fore) / `_Body_Aft` | 746 (900) | mirror pair, 1 UCX each |
| `SM_TetherReel_Drum` / `_Crank` / `_Lever` / `_Needle` / `_Number_1` / `_2` | 106 (300) / 200 (200) / 136 (150) / 30 (30) / 4-12 (30) | |
| `SM_Tether_Segment` / `SM_Tether_Hook` | 80 (80) / 128 (150) | segment: 25 cm along +X |
| `SM_GrabRail_Straight` / `_Tube` / `_Standoff` / `_Corner90` / `_TJunction` / `_EndHoop` | 158 / 130 / 28 / 220 / 276 / 298 (320 / 140 / 90 / 420 / 450 / 300) | Review 1: 8-sided tube, Cabin Teal band 6 wide every 25 cm (X 0-6, 25-31, 50-56, 75-81 on the 1 m pieces; every 25 cm of length on the bent ones), slate track 16 wide 2 mm proud, standoffs every 100 cm (one at X 0 on `_Straight`). No UCX: the rails are traced by code. LOD (producer's call): auto LOD1 at 50 % on `_Tube` and `_Straight` at screen size 0.03; no LOD on `_Standoff` (28 tris), max draw distance 2,500 cm instead |
| `SM_ShipExt_Hull` | 2,370 (6,000) | 12 UCX shell slabs (walkable inside) |
| `SM_ShipExt_Nose` | 1,481 (1,500) | 1 UCX. Review 1 fix 4: r 60 fillet all round from the chrome ring (X 1,190) to the flat cab face (X 1,250); the chin blends out of the face below Z 80 and rounds to its tip at X 1,372, Z 40 |
| `SM_ShipExt_AirlockBlister` | 1,253 (1,500) | 6 UCX shell slabs |
| `SM_ShipExt_Wing` (both wings) / `_Fin` / `_Nozzle` / `_AntennaMast` | 168 (1,200) / 672 (800) / 368 (1,200) / 324 (400) | |
| `SM_ThrusterPod_Root` / `_Tip` / `_Letter_P` / `_S` | 106 (400) / 546 (1,200) / 22 / 20 (40) | |
| `SM_Antenna_Dish` / `SM_Antenna_CableSegment` | 996 (1,000) / 48 (48 a m) | dish (Review 1 fix 5): smooth bowl r 40 x 20 deep tilted 20 deg up, chrome rolled rim, chrome struts and feed, horn r 5 x 8 with an Ink mouth, GIBBY-VISION on a plate on the back; 2 UCX (convex hull of the bowl, a box round the spigot), 10 kg, bounding radius 45 cm |
| `SM_ZoneOut_Plate_Intact` / `_Flat` | 174 (300) | curved r 220 (flanks) / flat (aft face, engine bay) |
| `SM_FlightDeck_CrewBar` + `_CrewLamp_Off` / `_On` + `_AdriftLamp_Off` / `_On` | 266 (300) + 74 + 67 (100 each) | |
| `SM_Hold_Segment_Airlock` | 6,868 | the aft hold segment with the door cut in the port wall |

Drawn at once (Review 1 build): the exterior with the hatch, plates, mast and dish about 12,200; the 64 m rail network as
`AGrabRail` draws it (about 71 `_Tube` pieces of up to 1 m, 70 standoffs, 7 junctions, 6 end hoops) about 16,000:
28,200 at LOD0, over the brief's 22,000. The producer's LOD call takes it under in play: the `_Tube` LOD1 halves the far
runs (most of the network is far from any one camera), and the standoffs drop out past 25 m. Suited crew
2,700 (5,000). The airlock room with door, wheels, hatch, both panels and lenses, rack with 4 plates and the D-rings about
12,300 (14,000); the locker with 2 suits and both reels (hold side) another 7,500.

### Frames, placement and sockets (cm; Unreal axes: +X nose, +Y starboard, +Z up)

- **HF (the ship frame):** the hold's aft floor centre, the pivot of every `SM_ShipExt_*`, `SM_Hold_Segment_Airlock` and
  the plates' poses below. In `Lvl_CargoRun` HF = world (0, -400, 35), yaw -90 (the nose points world -Y).
- **AF (the airlock frame):** HF (90, -200, 0): the inner door's axis on the hold wall's inner face, floor level, port
  side. World (-200, -490, 35), yaw -90. Every airlock piece below is in AF unless it says HF.
- **The hold:** replace the aft `SM_Hold_Segment` (the one at HF 0, world (0, -400, 35)) with `SM_Hold_Segment_Airlock`
  at the same transform. Nothing else in the hold moves.

| Actor | Where (HF unless noted) | Rotation |
| --- | --- | --- |
| `SM_ShipExt_Hull`, `_Nose`, `_AirlockBlister`, `_Wing`, `_Fin`, `_Nozzle`, `_AntennaMast` | (0, 0, 0) | 0 |
| `SM_Antenna_Dish` | mast socket `DishSeat` (1050, 0, 466) | 0 |
| `SM_ThrusterPod_Root` port / starboard | (725, -430, 40) / (725, 430, 40) with scale (1, -1, 1) | 0 |
| `SM_ThrusterPod_Tip` | the root's `Kink` socket (16 up) | 0 (starboard inherits the mirror) |
| `SM_ThrusterPod_Letter_P` / `_S` | the tip's `Letter` socket | starboard: relative scale (1, -1, 1) to undo the mirror |
| `SM_ZoneOut_Plate_Intact` CabinPort / CabinStarboard / Hold | (700, -214.2, 190) / (700, 214.2, 190) / (300, -214.2, 190) | +X stays nose-ward, +Z out of the hull (port: (0, -0.974, 0.227)) |
| `SM_ZoneOut_Plate_Intact_Flat` EngineBay | (-10, 158, 120) on the aft face | +X up, +Z aft (-X) |
| `SM_Airlock_Room`, `_InnerDoor_Frame` | AF (0, 0, 0) | 0 |
| `SM_Airlock_InnerDoor_Leaf` | frame socket `Hinge`; yaw 0 shut, +100 open (into the hold) | |
| `SM_Airlock_InnerDoor_Wheel` | leaf sockets `Wheel_Hold`, `Wheel_Room`; roll = the spin | |
| `SM_Airlock_Porthole_Frost_1..3` | leaf socket `Frost` (show one at 30 / 60 / 90 % of the cycle out) | |
| Seal lenses | frame sockets `Lamp_Safe_Hold` / `_Room` (Green), `Lamp_Vacuum_Hold` / `_Room` (Red) | |
| `SM_Airlock_OuterHatch_Frame` | AF (20, -275, 125) = HF (110, -475, 125) | +X out (world-port, HF -Y) |
| `SM_Airlock_OuterHatch_Leaf` | frame socket `Hinge`; yaw 0 shut, +110 open (outward) | |
| `SM_Airlock_HomeLamp_*` | frame socket `HomeLamp` (outside) | |
| `SM_Airlock_CyclePanel` room / hold | AF (-85, -245, 138) facing +X / AF (85, 0, 138) facing the hold (HF (175, -200, 138), +X = HF +Y) | button and three lenses on its sockets `Button`, `Lamp_Sealed` (Green), `Lamp_Cycling` (Orange), `Lamp_Open` (Red) |
| `SM_Airlock_PlateRack` | AF (125, -95, 0) facing -X (into the room) | plates on `Home_Plate_1..4` |
| `SM_Airlock_DRing` 1 / 2 | AF (125, -250, 135) / (125, -250, 100), facing -X | `SM_TetherReel_Number_1` / `_2` on each ring's `Number` |
| `SM_SuitLocker` | AF (210, 0, 0) (hold side of the door, fore) | suits on `Home_Suit_1` / `_2`; `SM_TetherReel_Body_Aft` on `Reel_Aft` (reel 1), `SM_TetherReel_Body` on `Reel_Fore` (reel 2) |
| Reel parts | body sockets: drum at the body pivot (roll = line paid out: 107 cm a turn), `Crank` (roll), `Lever` (pitch +40 = FREE, -40 = LOCK), `Needle` (yaw = 135 - 270 x line left / 25 m), `Number` | |
| `SM_FlightDeck_CrewBar` | console socket `CrewBar` (the threat bar's mirror, the pilot's left) | lamps on `Lamp_CrewOutside`, `Lamp_Adrift` |

Grabbable props (bounding radius, mass): `SM_Tool_HullPlate` 68 cm, 6 kg, CCD on; `SM_Antenna_Dish` 45 cm (was 40), 10 kg.
Sockets that code uses: room `Vent_1` / `Vent_2` (+X down), `Interior`, `Stage9`; hatch frame `Sill`, `HatchPlane`,
`RailStart`; panel `Button`; plate `Grip_L` / `_R`, `Rivet_1..4`; backpack `TetherPoint`, `Beacon`, `Puff` (+X backward),
`Grab`, `Number`; chest box `Lamp`; belt `Clip_L` / `_R` / `_Back`; helmet `Number_L` / `_R`; D-ring `Ring`, `UsePoint`;
locker `UsePoint_1` / `_2`; reel `LineExit`, `UsePoint_Lever`, `UsePoint_Crank`; nose `Dent`, `PlateSeat_Out`; plates
`PlateSeat_Out`, `Hole_Out`, `JobPoint`; pod tip `Dent`, `Smoke`, `JobPoint`, `Splint`; nozzle `Dent`, `JobPoint`, `Smoke`;
mast `DishSeat`, `JobPoint`, `CablePoint`; dish `Grab`, `CablePoint`, `Dent`, `Bolt_1` / `_2`.
Review 1 kept every mesh and socket name; three sockets moved with their surfaces (HF cm, Blender axes; flip Y for UE):
nose `PlateSeat_Out` to X 1,250.3 (the face moved from 1,240 to 1,250), nose `Dent` to (1292, 80, 64.5) on the chin's
top (+Z up and out), dish `Grab` to (-3.8, 0, 37.3) (the handle on the tilted bowl's back) and dish `Dent` to
(11.5, 0, 10.1) below the bowl's back centre (+Z out of the back). `CablePoint`, `Bolt_1` / `_2` and `DishSeat` are
unchanged.
The suit stand-in parts (render 21) sit on the mannequin at: helmet on the head bone (Z 162 in the stand-in), backpack 16
behind the spine at Z 130, chest box 15 in front at Z 128, belt at Z 98. Fit them to the real mannequin's sockets.

**The rail network** (Review 1). `AGrabRail` bends `SM_GrabRail_Tube` along each spline (pieces of up to 1 m), with
`_Standoff` every 100 cm, `_TJunction` at the crossings and branches, `_EndHoop` at every bare end. The preview draws each
run the same way (`pv_ev_rail_*`: the tube bent along the run, banded by length, the track square to the surface normal at
every point). Spline points should carry the hull normal as their up vector, never an average across a corner: on the
blister's fore edge and the hull's aft edge the axis wraps the edge (12.5 cm off), at the concave corners (blister fore
face to hull, side wall to wing top) it rounds the corner at r 15, and on the hull's arc the points sit on its own 7.5 deg
facets (so the track never dips under). `arc(x, a)` = HF (x, -220 cos a, 140 + 220 sin a), a from world-port over the top:
- Hatch rail 3.76 m: `RailStart` (HF (170, -490, 228)) with an end hoop pointing aft and up (clear of the ring), forward
  along the outboard face round its r 6 fore edge, inboard and up the fore face (X 230), round the corner onto the hull at
  arc(257, 30), where the port flank starts.
- Port flank arc(257..1180, 30) 9.23 m; starboard flank arc(10..1180, 150) 11.70 m; cross-over hoop X 430, a 30-150,
  4.87 m; spine arc(10..1020, 100) 10.20 m with an end hoop at its fore end (short of the mast); nose ring X 1180,
  a 30-150, 4.87 m.
- Nose drops 3.17 m each: down the side from the ring to Z 62, a r 10 bend forward, round the nose's r 60 fillet (5 deg
  steps) onto the cab face; windshield sill 3.52 m across the chin's top at Z 62 (21 points on the surface; its tube top
  is under the PilotEye sightline over the glass's bottom edge).
- Pod spurs 3.61 m each: from a junction on the flank at X 775 down the side, round the concave corner onto the wing's
  top, out to an end hoop at Y +-390. Nozzle spur 1.01 m (spine's aft end, over the aft edge, down the aft face to an end
  hoop) and engine bay spur 1.61 m (starboard flank's aft end, over the edge, down the aft face at Y +200).
- Junctions: hoop meets the flanks (a 30 / 150) and crosses the spine (a 100); the flanks meet the nose ring (a 30 / 150);
  the pod spurs leave the flanks (X 775). End hoops: `RailStart`, spine fore end, both pod spurs, nozzle, engine bay.
Total about 64 m. The exact polylines are `eva_rails()` in `build_eva.py`.

### State maps (gameplay-coder)

Door: leaf yaw 0 / 100, wheel roll 3 turns over 2 s, frost 0-3, seal lenses Green (safe) / Red (vacuum) on both faces.
Hatch: leaf yaw 0 / 110, home lamp on while the hatch is open. CYCLE panel: one of SEALED / CYCLING / OPEN lit (the
`_On` lens swapped in). Locker: each suit present or not. Reel: drum and crank roll, needle yaw, lever pitch. Suit:
beacon `_On` while adrift (1 Hz), chest lamp `_On` while suited. Crew bar: CREW OUT steady, ADRIFT 1 Hz (0.7 / 0.3 s).

### Departures from the brief

- The blister is raised to Z 300 (the stencil fits); hull and blister collision are shell slabs, not convex fills, so the
  hold and the room stay walkable inside them. Outside hatch ring r 100-114; the home lamp at the ring's upper aft.
- The nose is a flat cab face with the windshield, rounded per Review 1 (r 60 fillet all round, the chin blended out of the
  face), instead of a pointed nose to X 1,500 Z 120: a point there would cover the windshield from `PilotEye` (the check
  prints 0 samples visible). The window tunnel cuts into the fillet at its top corners (the face inside the fillet is
  narrower than the view cone there); the chrome window frame follows the surface onto it.
- Both wings are one mesh (NO STEP reads both sides), two hulls. The engine bay plate is a separate flat variant on the
  aft face at Y 158 (brief 150: clears the door frame).
- The plate rack is 46 deep (brief 22: a plate with handles is 10.5 deep) and the plates stand upright (a 5 deg lean hit
  the back panel). The two reel bodies are a mirror pair of meshes. The D-ring CLIP ON card is baked into the room.
- The tether segment twists in steps (80 tris). The suit numbers are separate meshes; the backpack number sits on a strap
  disc. The CREW OUT diamond is 3.8 a side (brief 5: fits the bar). The frost is two-sided. The door glass has no glints.
  Frost `_3`: the film's inner edge is round (r 4) and its twelve teeth are Starlight triangles on the film (tips at r 4),
  so the clear middle stays round as fix 3 asks.
- Rails: the cross-over hoop is at X 430 and the spine at a 100 deg (the fin root covers the crown from X 0 to 400); the
  pod spurs are at X 775 (clear of the CabinPort plate); the engine bay spur goes down the aft face at Y +200. The sill
  rail now rides the chin's top at Z 62 (was the cab face at Z 68): at 68 the blended chin is concave under it and a
  flat 16 cm track sinks into it. The nose ring stays on the hull at X 1,180 (the hull there did not change).
- Rail bands sit at X 0-6, 25-31, 50-56, 75-81 on the 1 m pieces, not centred on 12.5 ... 87.5: the same 25 cm rhythm
  across joins, and 130 tris for `_Tube` (centred bands cut it into 9 sections, 146 tris, over the 140 cap).
- The end hoop at `RailStart` points aft and up at 45 deg (straight aft it sat on the hatch ring, straight up on the
  AIRLOCK stencil); the start of the hatch rail's track tucks under the ring's 5 cm lip for its first few cm.
- Dish: the GIBBY-VISION plate is 40 x 8 (brief 30 x 8) so the word fits at cap 5.
- The crew bar hides the bottom 2.8 deg of the windshield from `PilotEye` (glass bottom 9.1 deg below eye level, bar top
  6.3 deg).
- `DamageZones` junk sockets (`PeelEdge`, `ScrapePoint`): added in F6b (see "EVA jobs (F6b)").

### Niagara systems (editor-operator builds them; there is no headless Niagara authoring)

Folder `/Game/Art/FirstPlayable/FX/`, the F3 conventions (CPU, fixed bounds, no lights, mesh renderers with the meshes'
own materials, Scalability Low halves the rates, socket +X = out of the surface). Full numbers in the brief's section 12.

1. **NS_SuitPuff** (one shot at the backpack's `Puff`; bounds +-300; user vector `User.Direction` = the gas direction,
   the opposite of the puff; no gravity). `Gas`: 5 `SM_FX_Puff_Light` and 3 `SM_FX_Puff`, 180-260 cm/s along
   `User.Direction` in a 25 deg cone, drag 3, scale 0.2 to 0.9 over 0.35 s then to 0 over 0.15 s, spin 120 deg/s, max 8.
   `Lines`: 2 `SM_FX_Streak` and 2 `SM_FX_Streak_Ink`, 400 cm/s, life 0.15 s, velocity-aligned, max 4. User float
   `User.Burst` = 1 for a push-off: counts x1.5, cap 12. Owner-no-see (it is behind the wearer).
2. **NS_CycleHiss** (at the room's `Vent_1` and `Vent_2` while cycling; bounds +-200; user int `User.Mode`). Mode 1 (air
   out): `Streaks` and `Streaks_Ink`, 8 per s each, born on a shell r 60-140 round the vent, Point Attraction / velocity
   from point (negative) 200 cm/s into it, velocity-aligned, killed within 10 cm (the F3 `NS_Hiss` look). Mode 2 (air in):
   6 `SM_FX_Puff_Light` per s out along +X at 120 cm/s, scale 0.3 to 1.2 to 0 over 0.8 s, plus the streaks flying outward.
   Max 12 a vent.
3. **NS_HatchBurst** (one shot at the hatch frame's `HatchPlane` when it opens; bounds +-400): 10 `SM_FX_Puff_Light` and
   12 `SM_FX_Spark` at scale 0.4 (the last of the air freezing), thrown along +X at 150-300 cm/s in a 40 deg cone, no
   gravity, life 1.2 s, cap 22.
Frost is the porthole meshes, not particles.

### Import, build and placement (editor-operator, in order)

1. In the open editor (Python console):
   `py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set EVA`
   It imports the 72 new meshes, re-imports `SM_FlightDeck_Console` in place (new socket `CrewBar`), imports
   `T_UI_HelmetFrame`, sets `MI_Palette_Lamp` on the eight `_On` lenses and `M_Windshield_Glass` on the glass slot of
   `SM_Suit_Helmet`, `SM_Airlock_InnerDoor_Leaf` and `SM_SuitLocker_Suit`, and gives `SM_GrabRail_Tube` and
   `_Straight` an auto LOD1 at 50 % switching at screen size 0.03 (Review 1). Read `import_report_EVA.txt`: 73 meshes,
   every socket scale 1, the glass meshes with `M_Windshield_Glass` on one slot and `MI_Palette` on the other, and the two
   "LODs 2" lines (if it says "LOD1 NOT SET", set it by hand in the mesh editor). `SM_GrabRail_Standoff` gets no LOD:
   its instances need a max draw distance of 2,500 cm (the ISM component in `AGrabRail`, code side).
2. Import the 30 new WAVs from `Art/Audio/SFX` to `/Game/Audio/SFX` (Looping on ReelRatchet, ReelPayout, SelfReel,
   RailHands, SuitBreath, AdriftBuzzer; attenuation and volume in `Art/Audio/README.md`).
3. Build the three Niagara systems above.
4. Place in `Lvl_CargoRun` with the table above: swap the aft hold segment for `SM_Hold_Segment_Airlock`, add the
   exterior at HF, the airlock pieces at AF, the crew bar on the console. Check from inside the hold that the old port
   wall and its porthole are gone where the door is, and that nothing of the exterior pokes into the hold, the cabin or the
   flight deck (the hull's shell is outside the existing walls). Rails: give each `AGrabRail` spline the points in "The
   rail network" with the hull normal as each point's up vector (at the edge wraps and corner roundings, the blended
   normal), so the track lies flat; look at the hatch rail from the hatch and the sill rail from the seat.
5. Run the in-game checks in the brief's 20.2 with colour and grey shots for art-director: the frost through the porthole
   at 3 m, the seal lamps and the twin panel at 2 m, the crew bar from the seat, `SignalBlue_Glow` on the lit CREW OUT lens
   (B highest, R under 120; if it reads pale cyan, report it: the brief's fallback is a new `SignalBlue_Lamp` cell).

## EVA jobs (milestone 4F, stage F6b; built 17 Dec 2026; not yet imported)

Brief: `Docs/Art/EVA_Brief.md` sections 13-20 (F6b) and the tools, spec `Docs/EVA_Plan.md` "The outside jobs (F6b)".
The code is the F6b half of `build_eva.py` (`evj_*`; hooks: `evj_meshes()` at the end of `eva_meshes()`, `evj_post_build()`
at the end of `eva_post_build()`, `evj_previews()` at the end of `eva_previews()`, `evj_renders()` in its own
`--only EVAJobs` branch). Assets use `SECTION = 'EVAJobs'`; the three F3 junk meshes keep `DamageZones` and are exported by
an `EVAJobs` run too (`Asset.also`), because F6b adds their sockets.

**Not built (ship layout redesign, `Docs/ShipLayout_Plan.md`):** the thruster pod states (kinked, splinted, bolted), the nose
riveted gasket (`SM_ZoneOut_Reglazed`), the outer damage states (dented, holed, crumple), the antenna dish states and the
broken nozzle. They change with the new nose cone and the under-wing thrusters. The tool board is a stand-alone mesh with
no place in the level yet.

Rebuild (headless Blender, the scratch-folder method in `Docs/Gotchas.md`; copy back only the files below):
```
blender -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- <scratch> --only EVAJobs
```
(`EVA_NORENDER=1` skips the renders.) Copy back `FBX/` (the 17 files in the table), `Renders/23_EVA_Tools*.png`,
`Renders/24_EVA_JobDecals*.png` and `Source/FirstPlayable.blend`. The log prints `EVJ TRIS` against the budgets,
`EVJ BOARD gap` between neighbouring halos (all 3 cm or more) and each tool's back from the wall (all 1 cm or more in front
of the board).

### Assets (tris against the brief's budget; all FBX in metres, +Z up)

| Mesh | What | Tris (budget) | Collision |
| --- | --- | --- | --- |
| SM_Tool_Mallet | "The Persuader": walnut handle, Hi-Vis sleeve, walnut barrel head r 7.7, chrome faces, THE PERSUADER | 415 (600) | 2 UCX: handle box, 12-sided head hull |
| SM_Tool_RivetGun | "Pop-Pop Riveteer": Shuttle Orange teardrop, three chrome fins, stepped chrome barrel, Ink magazine with six rivets, Ink battery BATTERY NOT INCLUDED. / THIS ONE WAS. | 1231 (1400) | 2 UCX: body + battery + grip hull, barrel box |
| SM_Tool_Scraper | "JUNK-B-GONE": chrome tube 1 m, Hi-Vis sleeve, Cabin Teal wedge head 36 wide, Ink blade | 223 (500) | 2 UCX: handle box, head box |
| SM_Tool_PryBar | Ink hex crowbar, Hi-Vis sleeve, chrome split claw, chrome chisel, PRY HERE / (NOT HERE) tag | 400 (400) | 2 UCX: shank box, claw hull |
| SM_Tool_LanyardCoil | 10 cm coiled cord segment (Cabin Teal, 4 turns) | 96 (96) | none |
| SM_Airlock_ToolBoard | Outside tool board 104 x 80 (F6d Review 1; was 120), header plate, halos, J-pegs, lanyard pegs | 1362 (2000) | 1 UCX box (the slab) |
| SM_ZoneOut_Rivet | Chrome rivet head r 2.5 | 36 (40) | none |
| SM_ZoneOut_RivetedPlate | The hull plate riveted on: no handles, four rivets, INSPECTED stamp, Go Green check sticker | 643 (650) | 1 UCX box 100 x 100 x 2.5 |
| SM_ZoneOut_BangedOut / _Flat | Mallet fix: five flat Station Panel facets, chalk loop, chalk OK and tick (bent and flat plate) | 83 / 83 (200) | none |
| SM_FX_Shard_Slate / _Teal / _Walnut / _Regolith | SM_FX_Shard's chip in four colours (Niagara) | 8 each | none |
| SM_Zone_Junk_Tray / _Tape / _Foil (F3) | Unchanged meshes, new sockets `PeelEdge`, `ScrapePoint` | 396 / 280 / 36 | none |

Masses (the plan's; set on the actors, not the meshes): mallet 2 kg, rivet gun 3 kg, scraper 1 kg, pry bar 3 kg, all with CCD.
Grab radii from the pivot: mallet 31.5 cm, rivet gun 25.0, scraper 60.2, pry bar 37.0.

### Pivots, sockets and holding (cm, Blender axes; in Unreal flip Y)

Every tool's pivot is the centre of its Hi-Vis grip: the hand. +X runs along the tool toward its working end.
- **Mallet:** +X up the handle to the head (head centre X 43), +Z = the striking direction. `Grip` (pivot), `Face`
  (43, 0, 11): the +Z chrome face, +Z out (the clang, `NS_MalletClang`), `Lanyard` (-9.5, 0, 0) at the butt, +X out of it.
- **Rivet gun:** +X along the barrel, +Z up; the grip rakes back 15 deg and the barrel axis is 11 above the pivot. `Grip`,
  `Muzzle` (30.3, 0, 11): the bore mouth, +X out (`NS_RivetSparks`), `Lanyard` at the grip's butt, +X out of it.
- **Scraper:** +X along the handle to the blade, +Z = the blade's working-face normal (JUNK-B-GONE is on -Z, the side you
  see while scraping). `Grip`, `Blade` (106, 0, 0.6): the contact point, +Z out, `Lanyard` (-8, 0, 0).
- **Pry bar:** +X toward the claw, +Z = the claw's curl (the claw hooks back over the shank). `Grip`, `Claw` at the claw
  tip: +X along the tip (the pull direction), +Z out of the curl, `Lanyard` (-10, 0, 0) at the split ring, +X out of the
  chisel end.
- **In first person** (targets from the brief, gameplay-coder sets them; the poses in render 23, camera space in UE cm,
  X forward, Y right, Z up, of the `Grip` socket): mallet (40, 24, -40), +X toward (0.3, -0.1, 1.0) so the head stands above
  the bottom right; rivet gun (30, 17, -27), barrel aimed at the point 80 cm out along the ray 8 deg below and right of the
  crosshair; scraper (18, 26, -42), +X toward (105, 0, -22) so the blade sits under the crosshair; pry bar (33, 25, -17),
  +X toward (1.0, -0.30, 0.10), +Z down so the claw points forward and down.
- **Lanyard:** a 60 cm tether from the tool's `Lanyard` socket to the belt clip, drawn like the hose: six
  `SM_Tool_LanyardCoil` segments, each from one point to the next, scaled along X to the span (10 cm unscaled; the coil
  opens up when stretched). Both ends are on the axis, so segments chain end to end. Pivot at the start.
- **Tool board** (stand-alone, not placed): pivot = the board's bottom centre on the wall, +X out of the wall, +Z up, +Y =
  the reader's right (Blender; flip Y in Unreal). `Home_Mallet`, `Home_RivetGun`, `Home_Scraper`, `Home_PryBar`,
  `Home_Wrench`: attach the tool's pivot to the socket with a zero relative transform. `Home_Wrench` is the second
  `SM_Tool_Wrench` (F5 mesh, reused). `LanyardPeg_<Tool>`: the peg tip, +X out, where a racked tool's lanyard hangs.
  **EVA_Brief Review 1 (F6d): 104 wide** (was 120), so its chrome edge is about 9 cm clear of the hold's porthole rings
  each side; the tools are re-laid inside it and the height stays 80. The 115 cm scraper cannot fit inside 104 x 90 at
  any angle (its head is 36 wide), so it hangs **head-down up the board's right edge**: its grip at the top on two pegs,
  its head 25 to 37 cm below the board's bottom right, below the porthole rings. The board needs 1.04 m of flat wall and
  40 cm clear under its right half; nothing hangs over the top any more (the header is centred).
  Socket names are unchanged. Positions (cm, Blender (x out, y reader's right, z up); Unreal Y = -y):

  | Socket | Was | Now | Tool axes (Blender) |
  | --- | --- | --- | --- |
  | `Home_Scraper` | (7.3, -49.5, 68) | (7.3, 44, 69) | +X down (was +X to the reader's right), +Z into the wall |
  | `Home_Mallet` | (13, -45, 12) | (13, -39.5, 26.5) | unchanged (+X up, head up) |
  | `Home_RivetGun` | (15, 2, 36) | (15, 6.3, 52.3) | unchanged (barrel left) |
  | `Home_PryBar` | (7.8, -17, 11) | (7.8, -30, 11) | unchanged (rising 12 deg) |
  | `Home_Wrench` | (6.8, 50, 25) | (6.8, 33, 28) | unchanged (+X up) |
  | `LanyardPeg_Mallet` / `_Scraper` / `_RivetGun` / `_PryBar` / `_Wrench` | y, z (-54.5, 9) / (6, 75) / (21, 52) / (-2, 4) / (56.5, 6) | (-33, 20) / (36, 74) / (25.3, 68.3) / (-15, 4) / (24, 5); x 7.8 | +X out |

  Clearances (build log): tools 4.5 cm or more apart, lanyard pegs 2.7 cm or more from any tool, every tool 1 cm or more
  off the board's front.
- **Rivets:** `SM_ZoneOut_Rivet` is +X out (the kit's socket convention, not the brief's +Z), so it attaches to
  `SM_Tool_HullPlate`'s `Rivet_1`..`Rivet_4` with no rotation. One per rivet done; hide them at Fixed.
- **Riveted plate:** same pivot and axes as `SM_Tool_HullPlate` (the seat point, +X out of the front, +Z up the plate). At
  Fixed, hide the plate prop and its rivets and show `SM_ZoneOut_RivetedPlate` at the prop's last world transform.
  Seating rule (see `Docs/Gotchas.md`): `PlateSeat_Out` is +Z out, +X along the ship, so the plate's frame is
  plate +X = socket +Z, plate +Z = world up projected on the face; not a zero relative transform.
- **Banged out:** pivot = the plate's `Hole_Out` (+Z out, +X along the ship). Attach `SM_ZoneOut_BangedOut` to bent
  plates and `_Flat` to `SM_ZoneOut_Plate_Intact_Flat`. The chalk OK reads with +Y up: on the port flank (where `Hole_Out`'s
  +Y points down) attach with a 180 deg yaw about +Z. The facets follow the plate's real top facets (the socket floats
  5 mm above the stripe), so use the zero offset.
- **Junk sockets** (in the junk's own pivot frame, the bulkhead `SOCKET_Glass`): `PeelEdge` lies on the edge the scraper
  lifts: +X into the piece, +Z out of the glass, +Y along the edge. Per stroke, turn the piece 10 deg about `PeelEdge`'s
  +Y so that +X tips toward +Z (the far side lifts off the glass): `NewRelative = PeelEdge * Rot(10 deg) * PeelEdge^-1 *
  OldRelative` (in UE a +10 Pitch in the socket frame; check that the piece rises away from the glass, render 24 shows
  30 deg). `ScrapePoint` is the middle of the piece's outer face, +X out of the glass: `SFX_Scrape`, and `NS_JunkPeel` on
  the third stroke. Tray: `PeelEdge` on a long edge; tape: at its lowest ribbon point; foil: on its edge furthest along
  deck +Y.

### Niagara systems (editor-operator builds them; specs in the brief section 20, F3 conventions: CPU, fixed bounds, no lights, no gravity)

| System | Where | Emitters (meshes) |
| --- | --- | --- |
| `NS_RivetSparks` | the gun's `Muzzle`, the 1.5 s of each rivet | `Sparks`: `SM_FX_Spark` + `SM_FX_Spark_Orange` 50/50, 20/s, 120-260 cm/s in a 90 deg cone round `User.Normal` (the plate's), life 0.4 s, scale 1.2 to 0, max 10. `Pop` at the end: one `SM_FX_Spark` scale 3 for 0.08 s, 2 `SM_FX_Puff` at 40 cm/s. Cap 13 |
| `NS_RivetDone` | the plate centre at Fixed | 10 `SM_FX_Puff_Light` round the plate's edge, 80 cm/s outward, scale 0.5 to 1.5 to 0 over 0.5 s; 8 sparks. Cap 18 |
| `NS_MalletClang` | the mallet's `Face`, each hit | `Chips`: 3 `SM_FX_Shard` (Hull Cream, F3) + 3 `SM_FX_Shard_Slate`, 60-140 cm/s in a 120 deg cone out of the surface, spin 360 deg/s, life 0.8 s, shrink over the last 30 %. `Ring`: 4 `SM_FX_Puff_Light` flat on the surface, 50 cm/s out, life 0.4 s. `Star`: one `SM_FX_Spark` scale 2.5 for 0.06 s. Cap 11 |
| `NS_JunkPeel` | the junk's `ScrapePoint`, third stroke | `Piece`: one particle with the junk's own mesh (`User.Mesh`, or one emitter per junk mesh), 150-250 cm/s off the glass, 30 % sideways, spin 90-180 deg/s, life 4 s, scale to 0 over the last 0.5 s. `Flakes`: 6 shards in the piece's colour, 60 cm/s, life 1 s: tray `SM_FX_Shard_Teal`, tape `_Walnut`, foil `_Regolith`. Cap 7 |
| `NS_PryCreak` (Should) | the pried part while prying | 2/s `SM_FX_Shard_Slate`, 1/s `SM_FX_Puff`. Max 4. Waits for the redesigned thrusters |

All shards and puffs stay on `MI_Palette` (not lamps); the sparks are lamps already (F3). `--set EVAJobs` turns on Used with
Niagara Mesh Particles on `M_Toon_Master` (already on after a DamageZones run). Render 23 shows these as stills
(rivet sparks and pop, rivet done, mallet clang, junk peel) on cream and on space.

### Sounds (F6b rows of `Tools/Audio/synth_sfx.py`)

`python Tools/Audio/synth_sfx.py MalletClang_01 MalletClang_02 MalletClang_03 PlateSnap MagClamps PlateBlownOff RivetGun
RivetDone Scrape JunkPeel PryCreak LanyardBonk_01 LanyardBonk_02` writes the 13 WAVs to `Art/Audio/SFX/` and the rows,
attenuation and volume to `Art/Audio/README.md`. `PryCreak` is the one loop (1 s, two pitch bends). Bolting reuses
`SFX_WrenchRatchet` and `SFX_BoltClunk`. `PodClunk` and `DishClunk` wait for the redesign.

### Departures from the brief

- Mallet and pry bar pivots are on the Hi-Vis sleeve's centre (the hand): the brief's X are shifted +13 (mallet) and +19
  (pry bar), so the brief's "pivot at 0" lands where the brief draws the sleeve.
- `SM_ZoneOut_Rivet` is +X out (brief: +Z) so it fits `SM_Tool_HullPlate`'s `Rivet_n` sockets with no turn.
- `SM_ZoneOut_RivetedPlate` drops the hull plate's rivet holes and mag pucks (the rivets cover the holes, the pucks face the
  hull) to fit 650; the rivet heads are 10-sided.
- `SM_ZoneOut_BangedOut_Flat` is extra: the flat flank plates need their own facets. The chalk OK sits on the orange stripe
  beside the patch (chalk on Hull Cream is too faint).
- The board's header is its own cream plate above the board, centred (F6d Review 1; it was left of centre while the
  scraper's head hung over the top right corner). The scraper now hangs head-down up the right edge, its head below the
  board (it cannot fit inside 104 x 90 at any angle).
- The pry bar lost 12 tris on its split ring (6-sided) to hit 400 exactly; the lanyard coil is 14 helix steps over 4 turns,
  open ends (96).
- Four coloured shard meshes (`SM_FX_Shard_Slate`, `_Teal`, `_Walnut`, `_Regolith`) instead of tinting one shard: the
  palette material takes its colour from the UVs, so a Niagara colour can't recolour it.
- Not built (the redesign): see the note at the top of this section. `NS_LeakOut` needs no new mesh (F3 streaks and sparks).

### Import, build and placement (editor-operator, in order)

1. In the open editor (Python console):
   `py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set EVAJobs`
   It imports the 14 new meshes and re-imports `SM_Zone_Junk_Tray`, `_Tape` and `_Foil` in place (new sockets
   `PeelEdge`, `ScrapePoint`; the meshes are unchanged). Read `import_report_EVAJobs.txt`: 17 meshes, every socket scale 1,
   the junk meshes listing both new sockets, the board listing its ten sockets. The junk meshes are in `Lvl_CargoRun`: after
   the re-import, don't save any stale copy over them.
2. Import the 13 new WAVs from `Art/Audio/SFX` to `/Game/Audio/SFX` (Looping on PryCreak; attenuation and volume in
   `Art/Audio/README.md`).
3. Build `NS_RivetSparks`, `NS_RivetDone`, `NS_MalletClang` and `NS_JunkPeel` from the table above.
4. Check (no level placement yet): drop `SM_Airlock_ToolBoard` in an empty test map, attach each tool to its `Home_<Tool>`
   socket (and a second `SM_Tool_Wrench` to `Home_Wrench`), and compare with render 23's board shots: every tool inside its
   halo, none touching another or the board. Open each tool in the mesh editor with Show Simple Collision and check the
   UCX matches the table. Put a junk piece on the windshield and rotate it 30 deg about `PeelEdge` by hand: its far side
   must lift off the glass (render 24, bottom right).
5. Colour and grey screenshots of the board, the four tools in hand and a riveted plate for art-director.

## PR 25 set: outside hull damage, EVA suit kit and airlock (from master; merged into claude/f6-eva; not yet imported)

Section 12 of `build_first_playable.py`, from `Docs/Art/HazardsEVA_Brief.md` (design calls and colour choices are
there). Two export sections, each rebuilt alone with the Blender command at the top and `--only HullExterior` or
`--only HazardsEVA`; import with `import_to_unreal.py --set HullExterior` / `--set HazardsEVA`. The asteroids, radar scope and inside
repair tools (wrench, welder, patch plate, extinguisher, tape, locker) are sections 10 and 11; this set reuses them. No
new palette cell, no new material: lamps on `MI_Palette_Lamp`, the helmet bubble on `M_Windshield_Glass`, everything
else on `MI_Palette`; the EVA set also makes `MI_Crew_Suit` (Shuttle Orange body for the mannequin). Previews (each with
a `_Gray` copy): `Renders/16_HullExterior.png` (five hull panel states from outside, close-ups of dented / holed /
patched / fixed, thruster pods intact and bent, mast with dish and torn with the bent dish on its cable, the engine
nozzle intact and scorched, the outer hatch shut and open with the tether anchor, the rail kit and both decals),
`Renders/17_EVA_Airlock_Tools.png` (suited grey-box crew front and back, the four player bands, the airlock room, the
CYCLE panel in its three states, the plate rack and suit locker, the outside tools, the CREW OUTSIDE lamp off and on).
Grey-box crew, slabs and tables are preview-only, never exported.

**Merge with the F6 set (claude/f6-eva).** This set was built in parallel with the F6a / F6b set above (`build_eva.py`,
from `Docs/Art/EVA_Brief.md`, wired into the EVA C++ by name). Where the names clash, the F6 set wins:
- **Cut from this set** (their builders are gone; the FBX of the name is the F6 one): `SM_Tool_Mallet`, `SM_Tool_PryBar`,
  `SM_Tool_Scraper`, `SM_Tool_RivetGun`, `SM_Tool_HullPlate` (F6b / F6a), `SM_Airlock_CyclePanel`, `SM_Airlock_PlateRack`
  (F6a). Their rows are struck from the table below. `--set HazardsEVA` no longer lists them.
- **Renamed:** this set's `'EVA'` section and import set are `'HazardsEVA'` (so `--only EVA` / `--set EVA` stay the F6a
  set), and its `hull_plate()` helper is `hx_hull_plate()` (it clashed with `build_eva.py`'s).
- **Previews** (`17_EVA_Airlock_Tools`) now show the F6 cycle panel, plate rack, tools and hull plate in this set's
  layout; the hull plate on `SM_HullExt_Panel_Patched` is turned so the F6 plate (+X out) sits on `PlateSnap` (+Z out),
  with `SM_ZoneOut_Rivet` at its rivet sockets.
- Everything else here has its own name and is **available** (imported by a full run or `--set HullExterior` /
  `--set HazardsEVA`). Against the ship redesign (`Docs/ShipLayout_Plan.md`: the hold is the airlock with one rear door,
  two thrusters under the wings at the back, a pointed cone nose):
  - **Worth keeping:** `SM_HullExt_Decal_Scorch` and `SM_HullExt_Decal_Dent` (hull-agnostic decals; the dent was made for
    the nose cone); `SM_HullExt_Panel_Dented` / `_Holed` / `_Patched` / `_Fixed` (the outer damage states F6 has not
    built; usable as stand-ins on flat hull, to be rebuilt on the new hull's curvature); `SM_HullExt_AntennaMast_Torn` and
    `SM_HullExt_AntennaDish_Bent` (antenna damage states F6 lacks; the antenna survives the redesign);
    `SM_HullExt_EngineNozzle_Scorched` (the scorch look for the main nozzle); `SM_EVA_HelmetBand_1`..`_4` (player bands
    for four players; the F6 suit numbers cover two); `MI_Crew_Suit`.
  - **Superseded by the redesign:** `SM_HullExt_ThrusterPod_Intact` / `_Bent` (wingtip pods; the thrusters move under the
    wings), `SM_Airlock_OuterHatchFrame` / `_OuterHatchLeaf` / `_InnerDoorFrame` / `_InnerDoorLeaf` / `_HatchWheel`,
    `SM_Airlock_Lamp_*`, `SM_Airlock_TetherReel` / `_TetherReelDrum`, `SM_Airlock_SuitLocker`, `SM_Airlock_TetherAnchor`
    (the side airlock room; the hold becomes the airlock).
  - **Duplicates of wired F6 meshes (don't use):** `SM_EVA_GrabRail_*` (F6: `SM_GrabRail_*` with `AGrabRail`),
    `SM_EVA_Helmet` / `_HelmetBubble` / `_Backpack` / `_ChestBox` / `_Belt` (F6: `SM_Suit_*`), `SM_EVA_ToolLanyard`
    (F6b: `SM_Tool_LanyardCoil`), `SM_EVA_TetherSegment` / `_TetherClip` (F6: `SM_Tether_Segment` / `_Hook`),
    `SM_FlightDeck_CrewOutsidePlate` / `_CrewOutsideLamp_*` (F6: the crew bar's `SM_FlightDeck_CrewLamp_*`),
    `SM_Tool_Rivet` (F6b: `SM_ZoneOut_Rivet`; this one is +Z out, matching this set's panel `Rivet_n` sockets),
    `SM_HullExt_AntennaMast` / `_AntennaDish` / `SM_HullExt_EngineNozzle_Intact` (F6: `SM_ShipExt_AntennaMast`,
    `SM_Antenna_Dish`, `SM_ShipExt_Nozzle`).

**Ship layout cleanup (claude/f6-eva, the producer's calls).** The duplicates and the superseded meshes above are cut
from the build, their FBX deleted and their names dropped from `--set HullExterior` / `--set HazardsEVA`: the
`SM_EVA_*` suit, tether and grab rail duplicates, `SM_Tool_Rivet`, the side airlock set (`SM_Airlock_HatchWheel`,
`_OuterHatchFrame` / `_Leaf`, `_InnerDoorFrame` / `_Leaf`, `_Lamp_*`, `_TetherAnchor`, `_TetherReel` / `_Drum`,
`_SuitLocker`), the wingtip pods (`SM_HullExt_ThrusterPod_*`) and the CREW OUTSIDE plate and lamps. Kept: the decals,
the outer panel damage states, the torn mast and bent dish, the scorched nozzle (and the intact mast, dish and nozzle
they swap from), `SM_EVA_HelmetBand_1`..`_4` and `MI_Crew_Suit`. The struck rows in the table say so; the placement notes
below for cut pieces are history.

**Placement (editor-operator):**
- **CREW OUTSIDE:** plate at console `Spare_1`, the `_Off` / `_On` lens pair at the plate's `Lens` socket. On while any
  crew member is outside the airlock.
- **Outer hull panels:** at the same pivot as the zone's inside panel (`DamageZones` placement table), one sibling per
  state: Intact, Dented, Holed, Patched, Fixed. During the rivet job put `SM_Tool_HullPlate` (the F6 plate, +X out: turn it so its +X is
  the socket's +Z) at `PlateSnap` and one rivet per finished rivet at the plate's `Rivet_1..4`; swap to `_Fixed` when all four are in. They float on the current
  hold mesh's outer face until the F6 exterior hull exists.
- **Thruster pods, mast, nozzle, hatch, rails:** pivots on the hull surface with +Z out of the hull (pods and mast +X
  toward the nose). Antenna: dish at the mast's `Dish` socket; Broken = show `SM_HullExt_AntennaMast_Torn`, swap to
  `SM_HullExt_AntennaDish_Bent` and hang it from a cable between the two `Cable` sockets. Outer hatch leaf at the
  frame's `Hinge`, opens +110 about local Y; `SM_Airlock_HatchWheel` at `Wheel_Out` / `Wheel_In` (and on the inner
  door leaf at `Wheel_Cabin` / `Wheel_Lock`).
- **Suit pieces on the mannequin (NoCollision):** helmet + bubble + the player's band on the head (pivot = neck-ring
  centre, tune once by eye), backpack and chest box on `spine_05`, belt on `pelvis`, a lanyard from a belt
  `ToolClip_*` socket to the tool's `Lanyard` socket.
- **Outside tools:** the F6b tools ("EVA jobs (F6b)" above). Dish 10 kg. The wrench, welder and patch plate are section 11's.

Asset list (tris and collision from the export log; full notes on each `Asset(...)` in the script):

| Asset | Tris | UCX | Sockets |
| --- | --- | --- | --- |
| `SM_HullExt_Panel_Intact` | 1255 | 0 | Hole, PlateSnap, Rivet_1, Rivet_2, Rivet_3, Rivet_4 |
| `SM_HullExt_Panel_Dented` | 1333 | 0 | Hole, PlateSnap, Rivet_1, Rivet_2, Rivet_3, Rivet_4 |
| `SM_HullExt_Panel_Holed` | 1460 | 0 | Hole, PlateSnap, Rivet_1, Rivet_2, Rivet_3, Rivet_4 |
| `SM_HullExt_Panel_Patched` | 1613 | 0 | Hole, PlateSnap, Rivet_1, Rivet_2, Rivet_3, Rivet_4 |
| `SM_HullExt_Panel_Fixed` | 2087 | 0 | Hole, PlateSnap, Rivet_1, Rivet_2, Rivet_3, Rivet_4 |
| `SM_HullExt_Decal_Scorch` | 264 | 0 | - |
| `SM_HullExt_Decal_Dent` | 100 | 0 | - |
| ~~`SM_HullExt_ThrusterPod_Intact`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_HullExt_ThrusterPod_Bent`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| `SM_HullExt_AntennaMast` | 684 | 1 | Dish, Cable |
| `SM_HullExt_AntennaMast_Torn` | 80 | 0 | - |
| `SM_HullExt_AntennaDish` | 1784 | 1 | Grip_L, Grip_R, Plug, Cable |
| `SM_HullExt_AntennaDish_Bent` | 1704 | 1 | Grip_L, Grip_R, Plug, Cable |
| `SM_HullExt_EngineNozzle_Intact` | 1798 | 1 | Exhaust |
| `SM_HullExt_EngineNozzle_Scorched` | 2176 | 1 | Exhaust |
| ~~`SM_EVA_GrabRail_Straight`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_EVA_GrabRail_Corner90`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_EVA_GrabRail_Tee`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_HatchWheel`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_OuterHatchFrame`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_OuterHatchLeaf`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_FlightDeck_CrewOutsidePlate`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_FlightDeck_CrewOutsideLamp_Off`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_FlightDeck_CrewOutsideLamp_On`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_EVA_Helmet`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_EVA_HelmetBubble`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| `SM_EVA_HelmetBand_1` | 200 | 0 | - |
| `SM_EVA_HelmetBand_2` | 208 | 0 | - |
| `SM_EVA_HelmetBand_3` | 216 | 0 | - |
| `SM_EVA_HelmetBand_4` | 224 | 0 | - |
| ~~`SM_EVA_Backpack`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_EVA_ChestBox`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_EVA_Belt`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_EVA_ToolLanyard`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_EVA_TetherSegment`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_EVA_TetherClip`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_TetherAnchor`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_InnerDoorFrame`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_InnerDoorLeaf`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_CyclePanel`~~ | cut in the merge: the F6 mesh of this name wins | | |
| ~~`SM_Airlock_Lamp_Sealed_Off`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_Lamp_Sealed_On`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_Lamp_Cycling_Off`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_Lamp_Cycling_On`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_Lamp_Open_Off`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_Lamp_Open_On`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_TetherReel`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_TetherReelDrum`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Airlock_PlateRack`~~ | cut in the merge: the F6 mesh of this name wins | | |
| ~~`SM_Airlock_SuitLocker`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Tool_Mallet`~~ | cut in the merge: the F6 mesh of this name wins | | |
| ~~`SM_Tool_PryBar`~~ | cut in the merge: the F6 mesh of this name wins | | |
| ~~`SM_Tool_Scraper`~~ | cut in the merge: the F6 mesh of this name wins | | |
| ~~`SM_Tool_RivetGun`~~ | cut in the merge: the F6 mesh of this name wins | | |
| ~~`SM_Tool_Rivet`~~ | cut in the ship layout cleanup (duplicate or superseded) | | |
| ~~`SM_Tool_HullPlate`~~ | cut in the merge: the F6 mesh of this name wins | | |

## Ship layout (the redesign: hold as airlock, cone nose, two-seat cockpit; built 17 Dec 2026; not yet imported)

`build_ship.py`, from `Docs/Art/ShipLayout_Brief.md` and `Docs/ShipLayout_Plan.md` (section 17 holds the producer's
calls: the luggage rack on the cabin port wall forward of the EVA corner, seat rows at the bay centre +-50). The script is
exec'd by `build_first_playable.py` after `build_eva.py` (it uses the EVA helpers). New meshes are export section
`ShipLayout`; the pieces the brief keeps are **rebuilt in place under the same name** (same export section, plus
`ShipLayout`), so every mesh and socket name the code uses still resolves.

Rebuild alone (about 9 minutes with renders; `SHIP_NORENDER=1` and `EVA_NORENDER=1` skip the ship and EVA renders):

    "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- <out folder> --only ShipLayout

The build prints `LAYOUT ...` lines: tris against the brief's budgets and the brief's automatic checks (results below).
It also writes `ShipLayout_Rails.csv` (the rail spline points, see "Rails").

**Review 1 fixes (art-director, end of the brief; rebuilt 17 Dec 2026):** (1) the round cream rod on the glare lip is
gone: a flush chrome strip 3 deep, 1 proud, lies on the shield's 10 deg slope at its aft edge and the 2 cm lip face is
slate; every hood bezel is whole from both eyes (`LAYOUT HOOD`). (2) The nose cone's lower half keeps the hull's own
section (straight side, chine, belly, scaled to the station) back to X 2120 and blends into the superellipse by X 2275;
the cockpit shell's lower walls and floor taper to stay 6 cm inside it, the floor is 2 thick, any shell vertex still
within 6 cm of the skin (pane reveals and frames excepted) slides toward the section centre, and the console's outer
corners keep 2 cm inside the tapered walls (`LAYOUT SKIN`). The cone stripe is sampled every 20 cm on the skin (no
sawtooth at X 1850). (3) The cabin-face AIRLOCK sign: Ink, cap 8, strokes grown 4 mm a side (`text(..., bold=)`), 3 mm
proud of the plate. (4) Both seats share one builder (`sl_seat`); the pilot seat is rebuilt in place (same sockets): the
cushion colour (Shuttle Orange / Cabin Teal) runs in a band 6 tall over the top of the shell back and on a rear headrest
pad 46 x 17 under the G badge; the CAPTAIN / OR WHOEVER and CO-PILOT / ALSO WHOEVER cards are 20 x 9 on the shell
backs. Also: `SM_Airlock_CyclePanel` gets `Lamp_Loose` (see departures) and the exterior previews hide the seat views'
depot card (the grey square ahead of the nose in render 30's side tile: a preview card, never exported).

Previews, each with a `_Gray` copy: `Renders/30_ShipExterior.png` (three-quarter front and back, side, plan, the cockpit
from above the nose, the rear door and the port pod), `Renders/31_ShipInterior.png` (the hold to the rear door, bulkhead
A's cabin face with the reels and CYCLE pad, the cabin to the cockpit door, the cockpit from the door, the ceiling hatch,
the copilot's console side), `Renders/32_SeatEyes.png` (PilotEye and CopilotEye forward, each seat's side pane, the
reticle, the Hull Status Board from the pilot), `Renders/33_ShipZones.png` (the windshield Cracked / Shattered / Patched /
Taped from the copilot, the outside copy, the board's lamps, a cabin wall panel Dented and Patched). The renders made
before the redesign (10-15, 20-24) are not re-rendered: they show the old layout.

### Assets (tris against the brief's budget; FBX in metres, +Z up; full notes on each `Asset(...)`)

| Asset | Tris / budget | Collision | Sockets |
| --- | --- | --- | --- |
| `SM_Ship_HoldSegment` (x3) | 6756 / 7000 | floor, walls, arc in 4 slabs | - |
| `SM_Ship_AftBulkhead` | 1232 / 1500 | boxes round the door | as `SM_Hold_Bulkhead` |
| `SM_Ship_BulkheadA` (CYCLE pad 39 wide) | 1436 / 2000 | boxes round the door, window box | InnerDoor, Reel_1, Reel_2, CyclePanel, Stage9, ViewWindow |
| `SM_Ship_CabinSegment` | 2448 / 3800 | floor, walls, arc in 4 slabs | - |
| `SM_Ship_CabinSegment_Twin` (x2) | 3600 / 4600 | as above | - |
| `SM_Ship_BulkheadB` | 987 / 1500 | boxes round the opening | DoorLeaf, Fore_Extinguisher, CrewQuarters |
| `SM_Ship_CockpitShell` | 3626 / 6000 | 232 hulls: floor, lower-wall slabs (2 stations long, 1 forward of HF X 2120), wall and roof patches above the rail (87 a side, mirrored, each split until it sags 2 cm or less into the cabin), a box per pane, kick panel | Glass, Console, BoardMount, Pane_Pilot, Pane_Copilot |
| `SM_FlightDeck_Console` (rebuilt) | 1186 / 3500 | knee, slope, hood, pedestal | brief section 8 (below) |
| `SM_FlightDeck_WindshieldGlass` (rebuilt) | 72 / 300 | none (shell UCX) | - |
| `SM_FlightDeck_DockReticle` (rebuilt) | 369 / 400 | none | - |
| `SM_HullBoard` (rebuilt drawing) | 1982 | 1 box | Zone_<Id> at the new lamp seats |
| `SM_HullBoard_RoofMount` | 36 / 200 | none | HullBoard |
| `SM_FlightDeck_DialFace_Hull` (rebuilt icon) | 533 | none | as before |
| `SM_Zone_Windshield_Cracked` / `_Shattered` / `_Patched` / `_Taped` (rebuilt) | 288 / 300, 678 / 800, 1137 / 1300, **688 / 600** | none | Hole, PatchSeat; Flap on _Taped |
| `SM_Zone_Junk_Tray` / `_Tape` / `_Foil` (re-posed on the slanted pane) | 396, 280, 36 | as before | as before |
| `SM_Airlock_InnerDoor_Frame` (rebuilt: no arc cheeks, flat AIRLOCK sign, bold Ink letters) | 1064 | as before | as before |
| `SM_ShipExt_Hull` (rebuilt) | 5090 / 6000 | skin slabs, aft face round the door | Zone_Hold_Out, Zone_CabinPort_Out, Zone_CabinStarboard_Out |
| `SM_ShipExt_NoseCone` | 2741 / 3000 | a shell of 238 thin skin slabs round the cockpit (X 1850-2350) + 1 tip hull (in-level fix: the 3 solid hulls filled the cockpit) | Dent, PlateSeat_Out, Hole_Out, JobPoint (the outside nose job, over the inside hole on the copilot pane) |
| `SM_ShipExt_Wing` (rebuilt) | 168 / 1200 | 1 hull per wing | - |
| `SM_ThrusterPod_Root` / `_Tip` (rebuilt: under-wing engine pods; placed 83 forward, the root's pad sunk in the wing) | 120 / 300, 680 / 1400 | 1 box, 1 capsule hull | Kink; Dent, Smoke, Exhaust, JobPoint, Splint, Letter |
| `SM_ShipExt_AntennaMast` (pivot moved to the flange) | 324 | 1 box | DishSeat, JobPoint, CablePoint |
| `SM_ShipExt_RearDoorRing` | 812 / 1200 | none (the hull's aft face has it) | HomeLamp, DoorPlane |
| `SM_ShipExt_PillboxCap` | **619 / 600** | 1 hull | - |
| `SM_Cabin_CeilingHatch` | 499 / 500 | none (above head height) | - |
| `SM_TetherReel_WallMount` | **88 / 80** | none | Reel |
| `SM_ZoneOut_Plate_Intact_Flat` (socket added) | 174 | as before | + Scorch |
| `SM_FlightDeck_PilotSeat` (rebuilt: orange band and headrest pad on the back) | 2336 / 2500 | 2 boxes | SitPoint, PilotEye, ExitPoint |
| `SM_FlightDeck_CopilotSeat` | 2349 / 2500 | as the pilot seat | SitPoint, CopilotEye, ExitPoint |
| `SM_Airlock_CyclePanel` (rebuilt: 33 wide, LOOSE CARGO lamp) | 744 | 1 box 3.5 x 33 x 36 | Lamp_Sealed, Lamp_Cycling, Lamp_Open, Lamp_Loose, Button |
| `SM_CockpitDoor_Leaf` | 649 / 700 | 1 box 104 x 5 x 204 | UsePoint_Cabin, UsePoint_Cockpit, Knock |
| `SM_FlightDeck_DoorAirPanel` | 827 / 900 | none | Lamp_Rear, Lamp_Inner, Lamp_Hold, Lamp_Loose |

Sets: interior shell 47,554 / 52,000 (controls not counted), exterior 13,718 / 17,000 (rails separate). Glass: the
portholes (hold, cabin), bulkhead A's window and the door leaf's porthole are on material slot 1 (`M_Windshield_Glass`,
glints by vertex alpha); the import sets it by slot name.

**Console sockets (brief section 8; deck frame = HF - (2210, 0, 0), cm, Blender Y = port):** PilotSeat (-108, 58, 0),
CopilotSeat (-108, -58, 0), YokePivot (-55, 58, 0), CourseBall (6, 58, 89), Dial_Speed / Dial_Fuel / Slot_Radar /
Slot_HullDial / Slot_CopilotDial on the hood (y 89 / 117 / 0 / -36 / -72), RadarKnob, LaunchKey (y 122), GyroToggle
(106), SeatBeltPlate (92), DoorAirPanel (-72), Spare_1 (-40), Spare_2 (-104), Throttle (-62, 4, pedestal top), Auto
(-88, 0, pedestal top), ThreatBar (-8, 12, 105.4), CrewBar (-8, -20, 105.4), CopilotCard (knee face). Every old socket
name is kept; most moved (the console is wider and the throttle and AUTO moved to the pedestal).

### Renamed, retired and removed (for the coders)

- **No socket was renamed or removed on a rebuilt mesh** (checked FBX against the last commit). Added sockets:
  console CopilotSeat, Slot_CopilotDial, DoorAirPanel, CopilotCard; hull Zone_*_Out; pod Exhaust;
  SM_ZoneOut_Plate_Intact_Flat Scorch.
- **Replaced by new meshes (still built so the EVA previews and current code keep working; retire them in the level):**
  `SM_ShipExt_Nose` -> `SM_ShipExt_NoseCone` (Dent, PlateSeat_Out kept; adds Hole_Out, JobPoint);
  `SM_ShipExt_Nozzle` -> the pods' `SM_ThrusterPod_Tip` (Dent, JobPoint, Smoke kept; adds Exhaust);
  `SM_ShipExt_AirlockBlister`, `SM_Airlock_Room`, `SM_Airlock_OuterHatch_Frame` / `_Leaf`, `SM_Hold_Segment_Airlock`
  -> the hold is the airlock: `SM_ShipExt_RearDoorRing` (HomeLamp kept; the frame's Hinge, RailStart, Sill and
  HatchPlane have no successor: the rear door is `SM_Hold_DoorLeaf`); `SM_Hold_Segment` -> `SM_Ship_HoldSegment`;
  `SM_Hold_Bulkhead` -> `SM_Ship_AftBulkhead`; `SM_FlightDeck_NoseBulkhead` -> `SM_Ship_CockpitShell` (Glass kept;
  its HullBoard socket -> shell BoardMount + `SM_HullBoard_RoofMount` HullBoard; Reticle -> the reticle sits at Glass).
  Code that still loads `SM_Airlock_Room` and `SM_Airlock_OuterHatch_*` (EVA/EvaAirlock) needs the new layout.
- **Removed from the build** (master PR 25 duplicates and superseded pieces, FBX deleted): see "Ship layout cleanup" in
  the PR 25 section.

### Placement map (editor-operator; HF cm -> world: (HF Y, -400 - HF X, HF Z + 35), yaw -90; HF +Y = starboard)

| Piece | HF | World | Notes |
| --- | --- | --- | --- |
| `SM_Ship_HoldSegment` x3 | X 0, 400, 800 | (0, -400 / -800 / -1200, 35) | yaw -90 |
| `SM_Ship_AftBulkhead` | X 15, turned 180 | (0, -415, 35) | yaw +90 |
| `SM_Hold_DoorLeaf` (the rear door, unchanged) | X 7.5 | (0, -407.5, 35) | yaw -90 |
| `SM_Ship_BulkheadA` | X 1200 | (0, -1600, 35) | inner door frame at InnerDoor; `SM_TetherReel_WallMount` at Reel_1 / Reel_2, the reel body (Reel_1 `_Aft`, Reel_2 fore) at the mount's Reel; CYCLE panel at CyclePanel |
| `SM_Ship_CabinSegment` | X 1200 | (0, -1600, 35) | |
| `SM_Ship_CabinSegment_Twin` x2 | X 1400, 1600 | (0, -1800 / -2000, 35) | seat rows at bay centre +-50 |
| `SM_Ship_BulkheadB` | X 1800 | (0, -2200, 35) | `SM_CockpitDoor_Leaf` at DoorLeaf; it slides 105 toward HF +Y (world +X) in 0.6 s |
| `SM_Cabin_CeilingHatch` | (1500, 0, 342), upside down | (0, -1900, 377), roll 180 | +Z down into the cabin |
| `SM_Ship_CockpitShell` | X 1815 | (0, -2215, 35) | console at Console (HF 2210 = world Y -2610); glass, reticle (hidden), overlays and junk at Glass (HF (2268, 0, 94) = world (0, -2668, 129)); roof mount at BoardMount, board at the mount's HullBoard |
| Pilot / copilot seat | console PilotSeat / CopilotSeat | | DOORS & AIR panel at DoorAirPanel, its lenses at Lamp_* |
| Wall zones (10 cm higher) | Hold (1100, -200, 10), CabinPort (1500, -200, 10), CabinStarboard (1700, 200, 10) | (-200, -1500, 45), (-200, -1900, 45), (200, -2100, 45) | port panels turned 180; dado vents under the cabin ones |
| `SM_ShipExt_Hull`, `_NoseCone`, `_Wing`, `_RearDoorRing` | origin | (0, -400, 35) | yaw -90; `SM_ShipExt_Fin` 10 up |
| `SM_ShipExt_AntennaMast` | (450, 0, 370) | (0, -850, 405) | dish at DishSeat |
| `SM_ShipExt_PillboxCap` | (1500, 0, 370) | (0, -1900, 405) | |
| Pods: `SM_ThrusterPod_Root` | port (183, -310, 66.5); starboard mirrored (scale Y -1) | (-310, -583, 101.5) / (310, -583, 101.5) | Tip at Root's Kink, letter at Tip's Letter (placement fix: was (100, -310, 52); the pod now runs X +3 to 243, ahead of the aft face) |
| Outer zone plates | hull Zone_*_Out; engine bay flat plate at (-10, 158, 120) facing aft | (158, -390, 155) | |
| D-rings | (30, -88 / +88, 110) inside the door jambs | (-88 / 88, -430, 145) | |

**Rails.** 11 runs, 80.3 m (brief about 78): the door arch with its edge drops (running forward along the lower flank to
X 120, for the pods) and two arch legs from the rear door (leaning out along the line from the door's centre to the
arch's top corners, Y +-124 / Z 197 up to Y +-175 / Z 256), both flanks at a 30 / 150 deg on the hull's r 213 axis arc
(wrapping from the aft face) to the cone ring at X 1840, the cross-over hoop at X 420, the spine at a 100 to X 1390, the
two cone spurs (the straight chord over the shoulder laid on the skin) from the cone ring to the windshield top rail over
each front pane's middle (Y +-50), and the windshield top rail at X 2180, Y +-110 with end hoops. `ShipLayout_Rails.csv` lists every spline point (HF cm, +Y starboard) with the hull normal as its up vector
(`axis` 1: the point is already on the tube axis, a corner wrap); give each `AGrabRail` spline those points.

### Checks (from the build log)

- Board centre HF (2150, 0, 171): bottom 13.9 cm over the eye-to-glass-top sightline, top 1.4 cm under the roof;
  closest lamps 8.0 cm. Console 7.1 cm inside the cockpit's (tapered) walls. Reticle round within 1.6 %, lowest point -8.2 deg.
- PilotEye / CopilotEye: 0 cone, rail or board samples in the front panes' middle zone above -10 deg.
- `LAYOUT SKIN`: 0 shell and 0 console vertices within 5 cm of the nose cone's skin or outside it (closest 6.0 cm,
  the shell's floor corner at HF (1980, -196, 0); the console 19 cm); the pane reveals and frames reach the skin by design
  and are skipped (outside the glass planes).
- `LAYOUT NOSECOL`: 0 of 7,104 samples of the cockpit's inside (from each shell row's centre out to 97 % of the way to
  the panelling) sit inside a nose cone collision hull (control: the first build's solid shoulder hull held 5,184).
  The slabs are the skin and the skin 2 cm in, merged over stations and segments while the inner chord sags 1.5 cm or
  less; `import_to_unreal.py` sets the cone's collision complexity back to Default (undoing the Complex-as-Simple
  stopgap). It does so BEFORE the import (a reimport copies the old flag onto the new body setup, and a body cooked
  under Complex-as-Simple has no hulls), then again after it with a forced physics recook (an ALWAYS-notified write of
  `support_physical_material_masks`, whose PostEditChange runs InvalidatePhysicsData + CreatePhysicsMeshes). Check it
  in the editor with `test_ucx_shell_recook.py` (header has the steps; scratch copy only, saves nothing).
- `LAYOUT HOOD`: 0 of 25 rays from each eye to the upper bezels of the five hood dials hit the console.
- `LAYOUT UCXWALL` (cockpit walls review 2): per side, rays go sideways from the centre line every 10 cm from HF X
  1830 to 2260 and Z 5 to 235 to the shell's render mesh (skipping rays through a window); from each hit the check
  steps back along the ray while any shell UCX holds the point, and reports that depth normal to the face. Result:
  port 1.9 cm, starboard 1.9 cm (must be 3 or less). The old upper slabs were fixed row ranges, not mirrored, and
  bridged the wall's curve: starboard stood up to 20 cm in. Now each side's wall and roof above the rail start as 12
  patches, and a patch whose hull holds a point 2 cm inside its own skin (`CK_UCX_FIT`) is split along its longer side.
  Starboard is port mirrored.
- `LAYOUT SEETHROUGH` (dash-gap fix, Jake's playtest): from PilotEye, CopilotEye and three standing eyes (HF (1990, 0,
  165), (2040, +-50, 160)), 25,252 rays each: azimuth -80..+80 and elevation -60..+20 every 2 deg, plus the dash at
  azimuth -60..+60 and elevation -40..+5 every 0.5 deg. Every ray walks through back faces, which Unreal culls. It
  must end on a front face or on the windshield glass. Ending on nothing, or on glass after crossing a back face,
  shows space where a wall should be. Result: 0 for every eye (must be 0). Rays that see through a back face to a
  solid face behind it are listed for information: the throttle quadrant (up to 16), the shell (3-18) and the console
  (up to 7).
  Before the fix there were three faults:
  - The exact boolean returned an empty mesh for the console body (`bool_cut` now checks the volume and retries with
    the Manifold solver, printing `BOOL CHECK`).
  - The shell's skin faces under the windshield were wound outward (the grid aimed them at z 1.4 instead of the clamp
    centre 0.9).
  - The ±30 cm pane cutters and the open-sheet boolean tore the skin between each front pane and its side pane.
    Three changes in the shell fix it. The cutters are now ±6 cm. Flat Hull Cream frame bands, 15 cm wide, sit 2 mm
    outside the glass plane behind the skin, run 2 cm past the hinge, and stay 5 mm inside the cone. A walnut cove
    closes the slit between the floor edge and the cone-pinched wall foot (HF X 1960-2262).
- Windshield-post sliver and side-wall folds (Jake's playtest after the dash fix):
  - The pale crumpled polygon at the foot of each outer hinge strut, seen from both seats, was the skin between the
    rail and the wall top near the nose (HF X 2230-2260). The radial clamp laid each row's wall-top point on the front
    glass plane just inboard of the hinge line, so the quad up from the rail cut across the side window's lower
    corner 6-23 cm inside the glass, and the pane cutter trimmed it into the sliver. The dash fix's rewinding had made
    it visible. Two changes fix it:
    - `ck_hinge_foot` slides that point outward along the front plane to the hinge line, so the quad lies on the
      side pane's plane and the pane cut opens it.
    - `LAYOUT SKINCULL` drops each skin face whose corners, edge midpoints and centre all lie on a band or its glass.
      The test covers up to 25 cm in front of a front pane and 6 cm in front of a side pane, with the side bands
      reaching down to the sill. It applies only where the band clears the cone by 0.5 cm below Z 140 (the strut
      feet), or by 3 cm above (the hinge tops, where less opens space). About 310 faces are dropped and the bands show
      there.
    A few small band and reveal facets remain behind the glass at the copilot's strut foot (HF (2237-2265, 92-111,
    95-114)), where the boolean left the starboard side slightly different from the port side.
  - The lower side walls (the walnut dado and the orange rail, floor to Z 75) followed the nose cone point by point,
    so they creased into four faceted folds. They are now one straight panel per side, from the foot at Z 0 to the
    rail at Z 75. At each station the panel sits at the tightest cone limit over the whole band, 1.2 cm more than the
    6 cm the slide wants. Along the ship the panel is fitted concave and non-increasing from bulkhead B, so it runs
    flat and then only turns in toward the nose. `LAYOUT LOWERWALL` prints the half-width at the foot and at the rail:
    1.91 / 2.00 m at the bulkhead, 1.83 / 1.99 at X 1995, then tapering in toward the kick panel. The exterior nose is
    unchanged.
    - `ck_wall_y` returns the panel, so the floor, the console (now clamped 5 cm off the wall) and the F6d cheek
      block follow it.
    - The walnut cove is now a 2 cm 45-degree fillet along the whole floor-wall seam.
    - The lower band has its own UCX slabs, and the nose chunk of the upper slabs is split in two. The old single
      hull over the cheek pinch reached 30 cm into the cabin by the console's cheek; now no hull reaches more than
      2.5 cm past the wall.
  - `LAYOUT SEETHROUGH` now counts a leaking ray only if one of four rays 0.02 deg off it leaks too. A single ray
    landing exactly on the shared edge of a front and a back triangle (the hinge foot, HF (2231, 104, 110)) leaked or
    not depending on the BVH order between builds; Unreal's raster is watertight there. A slit half a pixel wide still
    fails.
  - `LAYOUT BENT`: about 50 shell faces bent by the cone slide and the wall taper are triangulated before export, so
    the check, the FBX and Unreal see the same triangles.
  - Before/after pictures from Jake's camera (standing behind the seats, culled):
    `Saved/Shots/ShipLayout/jake_bugs/cockpit_walls_before.png` and `_after.png` (not in git).
- `Renders/36_DashCulled.png` draws the cockpit with backface culling on every material, as Unreal does: the pilot's
  and copilot's dash at -12 deg, the copilot's hinge corner from the pilot, standing behind the seats, the floor edge by
  the pilot's seat, and the copilot's sill corner. The other sheets draw both sides of each face, so they hid these
  gaps.
- Side pane from PilotEye: 19-49 deg left, -16 to +12 deg (brief about 40-75 / -10 to +15): a consequence of the
  brief's hinge-line geometry, not a build error.
- `LAYOUT PATH` uses the level check's metric (`Tools/Tests/eva/eva_reach.py`: D-ring -> the DoorPlane centre -> any rail
  sample within 2 m -> along the rails, hops under 35 cm -> the rail sample nearest the job + the reach from it; it
  matched the level within 5 cm). Rule 27 m (plan section 18's nose-reach target is 27 m: the coordinator's 26.5 m was
  extra margin, dropped so the outside patch stays over the inside hole): engine bay 5.15 m, pods 7.55 m (JobPoint 46 cm
  from the edge drop; pod top Dent 80 cm), hold / cabin plates 15.28 / 19.28 / 21.28 m (67 cm), mast base 10.42 m,
  DishSeat 11.09 m (98 cm: reached from the mast base), nose Dent 24.6 m (26 cm), the nose's outside job (PlateSeat_Out /
  JobPoint over the copilot pane hole) 26.83 m (71 cm; was 27.29 before the rail changes), the pane middles 26.87 m.
  `LAYOUT NOSEJOB`: a 60 x 60 plate on the nose seat clears every rail.

### Departures from the brief

- Cockpit: the Should portholes skipped; the pane reveal 12 deep (brief 4: it has to reach the cone's skin); the board
  sits at HF 2150 / 171 (brief 2158 / 173: the roof there is lower than the brief assumed).
- Console: fuel recess r 12; the plaque on the pedestal's aft face; the pedestal starts at deck X -40.
- DOORS & AIR plate 26 tall; `SM_ZoneOut_Reglazed` not rebuilt; helmet bands keep the neck-ring pivot; master's
  intact mast, dish and nozzle kept as the base states of the torn / bent / scorched swaps.
- Cone: 32 segments and 33 stations (brief 24 / 20) so the windshield flats blend cleanly; GS-112 aft of the side pane.
- Placement fixes (plan section 18 and the in-level test): the pods sit 83 further forward (the nozzle mouth at X +3,
  ahead of the aft face and the berth's deck and hull rails); the nose job stays
  over the copilot pane's hole point (brief section 10) and its path comes under the 27 m rule from the rail changes: the
  spurs meet the windshield top rail over the panes' middles, not at its ends, and take the chord over the shoulder, and
  the arch legs lean out (brief: vertical).
- Hull stripe does not sweep into the fin. Rail cross-over at X 420 (brief 430: clears the mast flange).
- `SM_Airlock_CyclePanel`: the LOOSE CARGO lamp (`Lamp_Loose`, amber lens) sits in the OPEN row, right of the OPEN
  legend at the lens spacing (face X +7, Y +5 from the pivot), with a two-line LOOSE / CARGO legend to its right; below
  OPEN there is no room (the button collar), so the back plate is widened 24 -> 33 (pivot, other sockets and the button
  unchanged), the Ink face 20 -> 24.5, the UCX box to 33, and bulkhead A's CYCLE pad 30 -> 39.
- Slightly over budget: `_Taped` 688 / 600 (it carries the outside copy of the cracks), pillbox cap 619 / 600 (the two
  lettered bands), wall mount 88 / 80.

### Import and placement (editor-operator, in order)

1. In the open editor (Python console):
   `py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set ShipLayout`
   It imports the 16 new meshes and re-imports the 21 rebuilt ones in place (Review 1 added the pilot seat and the
   CYCLE panel), and puts `M_Windshield_Glass` on the glass
   slot of the hold and cabin segments, bulkhead A and the cockpit door leaf. Read `import_report_ShipLayout.txt`: 37
   meshes, the glass meshes with one `M_Windshield_Glass` slot. Run `--set FlightDeck` first if `M_Windshield_Glass` is
   missing. Then re-run `--set HullExterior` and `--set HazardsEVA` once and delete the cut assets listed in the PR 25
   section from `/Game/Art/FirstPlayable/Meshes` if nothing references them.
2. Import `Art/Audio/SFX/SFX_CockpitDoorSlide.wav` and `SFX_CockpitDoorKnock.wav` to `/Game/Audio/SFX` (the cockpit
   door code already loads these names).
3. Place with the map above in `Lvl_CargoRun`, replacing the old hold, airlock room, cabin, flight deck bulkhead, nose,
   nozzle and blister. Check from inside that no exterior piece pokes into the hold, cabin or cockpit, and from the pilot
   seat that the reticle lines up and no rail shows through the front panes.
4. Colour and grey shots for art-director: the four views of render 32 in game, the hold from the rear door, the cabin
   from bulkhead A.

## F6d: suit colours and the Hull-O-Vision (EVA_Brief sections 22-23; built 17 Dec 2026; not yet imported)

Built headless by `build_f6d.py` (hooked into `build_first_playable.py`: `f6d_meshes()` before the build,
`f6d_post_build()` checks, `f6d_previews()`, `f6d_renders()`), the player palette by `make_player_palette()` in
`build_first_playable.py`, the label atlas by `build_f6d_textures.py`, the sounds by `Tools/Audio/synth_sfx.py`.

Rebuild:
```
py Art/FirstPlayable/build_f6d_textures.py
"C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- <out> --only F6d
python Tools/Audio/synth_sfx.py HullCamChannel HullCamOn
```
Render numbers clash: master's Pillbox set also writes `Renders/34_Pillbox.png`, next to this set's `34_SuitColours` (and
35 / 36). The files keep their names; they are different files, but `34_*` in copy-back steps means both.
`--only F6d` exports the 18 meshes below and renders 34 and 35; copy `FBX/`, `Textures/T_Palette_Player*.png`,
`Textures/Palette_Player.csv`, `Renders/34_*`, `35_*` and `Source/FirstPlayable.blend` back from `<out>`.

### Player colours (section 22)

- `Textures/T_Palette_Player.png` (128 x 16, sRGB) and `T_Palette_Player_RMA.png` (R 0.5 rough, G 0 metal, B 0): one row of
  eight 16 px cells, in this order: JetBlack, CherryRed, CobaltBlue, Grape, Avocado, ShuttleOrange, HarvestGold, MoonWhite.
  `Textures/Palette_Player.csv` lists each cell's U, V, trim swatch, tether pair and the five MI names the code uses
  (`BodyMI`, `TrimMI`, `PairMI` for the suit; `BandMI`, `PipingMI` for the uniform's collar and cuffs).
- Material slots by name (the importer matches the name, not the index):
  `PlayerColour` (the suit colour), `PlayerTrim` (the trim: Starlight on the dark four, Ink on Avocado, Harvest Gold and
  Moon White, Cabin Teal on Shuttle Orange), `TetherPair` (the tether's second colour: Hull Cream, Ink for Moon White).
  The import puts MI_Suit_ShuttleOrange / MI_SuitTrim_CabinTeal / MI_SuitTrim_HullCream on them; the game code swaps in
  each player's `BodyMI` / `TrimMI` / `PairMI` from the CSV (or `/Game/Art/FirstPlayable/Materials/<name>`).
- Default order when players join: Shuttle Orange, Cobalt Blue, Moon White, Jet Black. Players pick a colour at the suit
  rack in the hold (coordinator's call; the pick is gameplay code).
- The indoor uniform stays Shuttle Orange (ArtStyle) and carries the player colour on its collar and cuffs (coordinator's
  call). EVA_Brief Review 1 rule: the bands are the body colour with trim piping, except for Shuttle Orange (the uniform's
  own colour): solid Cabin Teal bands with Ink piping. The collar and cuff have their own slots, `UniformBand` and
  `UniformPiping`; `Palette_Player.csv`'s `BandMI` / `PipingMI` columns carry the rule (the code just reads them). The
  import gives them the default player's MI_SuitTrim_CabinTeal / MI_SuitTrim_Ink.

| Mesh | Tris (budget) | Slots | Pivot, attach | Collision |
| --- | --- | --- | --- | --- |
| `SM_Suit_Glove_L` / `_R` | 244 (250) | 0 palette, 1 PlayerTrim (cuff ring, knuckle bar) | the wrist; +X toward the fingers, +Z the back of the hand. `hand_l` / `hand_r` | none |
| `SM_Suit_Boot_L` / `_R` | 212 (300) | 0 palette (Ink sole), 1 PlayerTrim (foot, cuff, roll) | the ankle; the sole 12.1 below. `foot_l` / `foot_r`. L and R are the same shape | none |
| `SM_Suit_KneePad` | 44 (80) | PlayerTrim | the pad's back centre, +X out of the knee. `calf_l` / `calf_r` at the knee | none |
| `SM_Uniform_Collar` | 232 | 0 UniformBand, 1 UniformPiping | the neck's base; +X forward (the opening). `neck_01`, only while NOT suited. A 6 cm ring | none |
| `SM_Uniform_Cuff` | 192 | 0 UniformBand, 1 UniformPiping | the band centre on the arm axis, +X toward the hand. `lowerarm_l` / `_r` above the wrist, NOT suited. 8 cm wide | none |
| `SM_Suit_Helmet` (rebuilt) | 1116 | + 2 PlayerColour (crest middle), 3 PlayerTrim (crest edges) | unchanged | unchanged |
| `SM_Suit_Backpack` (rebuilt) | 794 | + 1 PlayerColour (side stripes) | unchanged | unchanged |
| `SM_Suit_ChestBox` (rebuilt) | 252 | + 1 PlayerColour (edge band) | unchanged | unchanged |
| `SM_Tether_Segment` (rebuilt) | 80 | 0 PlayerColour, 1 TetherPair (the twist halves) | unchanged (start, 1 m along +X) | none |

The `SM_EVA_HelmetBand_*` meshes are retired by the crest (not deleted; nothing new references them).

### The Hull-O-Vision (section 23)

**Jake's call (20 Dec 2026): a clear feed, slightly bigger; the glare shield flush.**
- `M_HullCamScreen` is built by `build_hullcam_screen.py` (the importer's F6d and F7aFix runs call it): the feed in full
  colour, `pow(saturate(Feed), FeedGamma 2.2)` (the capture is FinalColorLDR), no barrel, posterize, amber or
  scanlines; the channel label, the rounded edge (now a 3 % fade), `PowerOn` and `Roll` as before; x `Brightness` 1.0 x
  `EyeAdaptationInverse`. Parameters Feed, Labels, Channel, PowerOn, Roll, Brightness, FeedGamma, InkUV, StarUV (AmberUV
  is gone; nothing in code set it). `RT_HullCam` is 512 x 384. The docking station's screen slot uses the same material.
  In the open editor: `py "<repo>/Art/FirstPlayable/build_hullcam_screen.py"` (logs `HULLCAM` lines), then save.
- The monitor is 1.25x (`MON_SCALE` in `build_f6d.py`, env `F6D_MON_SCALE`), scaled about its base pivot with its
  `Screen` socket and UCX: cabinet 45 W x 38 H x 33 D, screen 30 x 23, 1038 tris (unchanged). To fit the cone the solver
  now also tries blocks down to Z 40 and aft faces back to X -58 / -64: it placed the screen target at deck (-56, +144),
  the block from X -58 to -5 with its top at Z 40 (was -46 and 52), the base disc (r 8.8) on the block, 3.4 cm inside the
  skin at its nearest; the selector pod re-solved to plate centre (-17, +147, 66), 25 cm over the block top.
- Round 2 (the same day): from the seat the selector was about 12 % aimable, because the launch key's UseZone (24 x 24 x
  16, `PreflightControlBase`) sat on the sight line and E started the launch key. `_sel_solve` now counts the UseZones of
  LaunchKey, GyroToggle and SeatBeltPlate as blockers and fires a 5 x 5 x 5 fan from PilotEye through the selector's
  own UseZone (14 x 14 x 6): at least `SEL_AIM` 90 % must reach it first (past the zones, the monitor, the console, the
  deck meshes and the skin), the pod may not hide any of the cabinet face (`F6D_SEL_FACE`), and it may not cut the
  launch key's own fan (94 % with or without it). Pods up to 50 cm are tried (`F6D_SEL_KMAX`). Result: plate centre
  deck (-20, +143, 84), a 43 cm pod right of the cabinet, 92 % aimable, 1.17 m from the eye, 19 deg from the screen
  centre. Glints 0.07 -> 0.04. In the open editor: `py "<repo>/Art/FirstPlayable/apply_selector_aim.py"` (set
  `SelectorAim`, the console only), then SnapToConsole on FD_HullCamSelector in both levels.
- The glare shield's ends (build_ship.py `_sl_console`): the overhang aft of the hood face (the 2 cm lip and its chrome
  strip) took the cone wall's width at its own X (127 cm at HF X 2200.5) while the hood face's top, 7.5 cm forward,
  stops at 92 (the wall narrows fast there), so each end stuck out as a fin into the side panes. The overhang is now
  clamped to the hood top's width: one flush end face. Re-import set `HullVision` (console + monitor);
  `blender ... build_first_playable.py -- <out> --only HullVision` re-exports just those two.

| Mesh | Tris (budget) | Pivot | Sockets | Collision |
| --- | --- | --- | --- | --- |
| `SM_FlightDeck_Console` (rebuilt) | 1782 | unchanged | + `HullCamMonitor`, `HullCamSelector` | + one hull round the cheek block, + one round the selector pod |
| `SM_FlightDeck_HullCamMonitor` | 1038 (1200) | the swivel's base centre, +X to the viewer, +Z up | `Screen` (the screen centre, +X out; the `SFX_HullCamOn` source) | one box round the cabinet (all 1.25x since 20 Dec 2026) |
| `SM_FlightDeck_HullCamPlate` | 286 | the plate's back centre, +Z out of the face | `Knob` (the knob's axis, +Z out) | none |
| `SM_ShipExt_HullCam` | 420 (500) | `Base` (the foot) | `Lens` (+X along the view: the scene capture goes here) | one box |
| `SM_ShipExt_HullCamBoom` | 156 (200) | the root on the fin's trailing edge | `CamMount` (65 deg down, picture-up forward) | one box |
| `SM_ShipExt_Fin` (rebuilt) | 672 | unchanged | + `HullCam_Tail` (tip, 15 deg down), `HullCamBoom` (trailing edge, Z 570) | unchanged |
| `SM_ShipExt_Wing` (rebuilt) | 168 | unchanged | + `HullCam_Port`, `HullCam_Stbd` (tips, 8 deg up, 10 deg inboard) | unchanged |

- The selector (cockpit walls review 2) stands on a Panel Slate pod on the cheek block's top, right of the screen as the
  pilot sees it: plate centre deck (-14, +141, 81), the pod 28 cm tall, tapering from the plate's back to a 9 x 7 foot.
  The plate faces PilotEye: 47.5 deg left, 20.2 deg down, 1.20 m away (the grab reach is 2 m). The build picks the
  place (`_sel_solve`): the nearest to the screen as seen from PilotEye whose plate, legends and pointer tips are all in
  clear sight past the monitor, the console and the deck instruments, with a clear 5 cm ring round the knob (the
  launch key stands just below it). The pod stays 5.2 cm inside the skin, the plate 3 cm, and none of it hides the
  side or front panes or the screen. On the block's aft face (before) the monitor hid the plate and it sat at knee
  height.
- The knob is `SM_FlightDeck_RadarKnob` (redrawn: a round grip and one pointer fin at +X) on the plate's `Knob` socket
  (+Z out, +X up); its
  detents, turning about the socket's +Z: AUTO +60, 1 DOOR +30, 2 TAIL 0, 3 PORT -30, 4 STBD -60 deg, and since F7a
  5 NOSE -90 (positive turns the pointer to the viewer's left; UE yaw is the negative).
- Lens positions (HF cm, Unreal axes): 1 DOOR (-104, 0, 515) 65 deg down off the boom; 2 TAIL (141, 0, 601) 15 deg down;
  3 PORT (194, -437, 106) and 4 STBD (194, 437, 106), 8 deg up, 10 deg inboard.
- `Textures/Icons/T_UI_HullCamLabels.png`: 128 x 128 since F7a, eight 16 px rows, row = `EHullCamChannel` (AUTO, 1 DOOR,
  2 TAIL, 3 PORT, 4 STBD, 5 NOSE, DOCK, blank), a 5 x 7 pixel font drawn at 2x in Starlight on transparent. Nearest
  filter, no mips. `HCS_HLSL` divides by the row count (8): change both together (Docs/Gotchas.md).
- `RT_HullCam` (`Textures/`): 512 x 384 RGBA8, clamp (160 x 120 before Jake's clear-feed call). The capture code (one `SceneCaptureComponent2D`, 10 Hz, only for a
  client whose player is in the cockpit room) is gameplay-coder's.
- `M_HullCamScreen` (built by `import_to_unreal.py --set F6d`; the original amber look below, replaced by the clear feed
  above on 20 Dec 2026): Unlit, opaque. A Custom node (`HCS_HLSL` in the script;
  checked with fxc ps_5_0) takes the slot's UV, `Feed` (texture object, default RT_HullCam), `Labels` (texture object,
  T_UI_HullCamLabels), `Channel` (0 AUTO .. 5 NOSE, 6 DOCK), `PowerOn` (0 off = Ink; 0-0.3 a dot grows into a line; 0.3-1 the
  line opens into the picture), `Roll` (scrolls the picture up by that fraction for the channel roll) and the three
  palette cells (`InkUV`, `AmberUV`, `StarUV`: Ink, ScopeAmber_Glow, Starlight sampled from T_Palette_BaseColor). It
  does a barrel (k 0.06), the feed's luminance posterized to 5 steps through Ink, Scope Amber and Starlight, scanlines
  (every other of 120 lines at 60 %), the channel label (top left on the undistorted UV, 2 atlas texels a feed pixel, a
  1 px Ink drop shadow), and the rounded-rectangle edge fading to Ink. Output x `Brightness` (1.6) x
  `EyeAdaptationInverse` into Emissive. The code drives `Channel`, `PowerOn` and `Roll` on a dynamic instance.
- Sounds: `Art/Audio/SFX/SFX_HullCamChannel.wav` (0.12 s dial clunk, at the knob) and `SFX_HullCamOn.wav` (0.4 s rising
  hum with a tick, at the monitor's `Screen` socket), both `ATT_SFX_Small` (`Art/Audio/README.md`).

### Checks (from the build log)

- The console with the cheek block stays 5.2 cm inside the cockpit skin; the block alone 5.1 cm (its outboard face
  follows the shell 5.5 cm in, so the orange stripe stays 5 cm in).
- The monitor stays 3.0 cm inside the skin, 10 cm clear of the console's slope, its swivel disc on the block top.
- From PilotEye the cabinet hides none of the side pane and none of the front panes.
- The screen centre is at deck (-46, +143, 75): 62.6 deg left, 25.9 deg down, 1.06 m from PilotEye.
- `LAYOUT SELECTOR`: in the placed preview, 0 of 25 sight lines from PilotEye to the plate face, the five legends and
  the pointer tip at each detent are blocked by the deck (must be 0).

### Departures from the brief

- **The cheek block and monitor moved.** At the brief's place (screen (-22, +151, 80), block top 64) the cockpit cone
  is too narrow: the cabinet came out up to 19 cm through the skin. The build searches outward from the brief's place
  for the nearest one that fits. The result: the block runs X -46 to -5 (brief -40 to -5), its top is at Z 52 (brief
  64), and its outboard face follows the cone 5.5 cm inside. The screen is 62.6 deg left and 25.9 deg down (brief 54 /
  20). The selector plate is on a pod on the block top beside the screen (cockpit walls review 2; see above).
- The cabinet is 36 x 30 (brief 34 x 28) so the plate and knobs fit round a full-size 24 x 18 screen; the bezel is 2.5.
- The uniform collar and cuffs are extra (coordinator's call). In the previews the stand-in's arms are fatter than the
  mannequin's, so the cuff is drawn 1.3x round there (and the collar 1.12x).
- Review 1 (F6d) accepted the monitor placement, the 36 x 30 cabinet and the shared boot shape; the bands fix and the
  narrower tool board (section "F6b" above) are built.

### Import and placement (editor-operator, in order)

1. Run `--set PassengerBoarding` once if `M_Pax_Placeholder` is missing. Then, in the open editor (Python console):
   `py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set F6d`
   It imports 11 new meshes and re-imports 8 in place (with the 104 cm tool board). Read `import_report_F6d.txt` and check:
   - 19 meshes;
   - the suit MIs and RT_HullCam;
   - M_HullCamScreen built;
   - the helmet showing 4 slots, the tether 2.
   The console, fin and wing are in `Lvl_CargoRun`: don't save a stale copy over them.
   After a rebuild of only the shell UCX, the selector pod or the knob, `--set WallsSel` re-imports just
   `SM_Ship_CockpitShell`, `SM_FlightDeck_Console` and `SM_FlightDeck_RadarKnob`.
2. Import `SFX_HullCamChannel.wav` and `SFX_HullCamOn.wav` to `/Game/Audio/SFX`.
3. Hull cameras:
   - attach `SM_ShipExt_HullCam` to the fin's `HullCam_Tail` socket and to the wing's `HullCam_Port` and `HullCam_Stbd` sockets;
   - attach `SM_ShipExt_HullCamBoom` to the fin's `HullCamBoom` socket, and a fourth camera to the boom's `CamMount`.
   Snap each to its socket with a relative transform of zero.
4. In the cockpit:
   - attach `SM_FlightDeck_HullCamMonitor` to the console's `HullCamMonitor` socket;
   - attach `SM_FlightDeck_HullCamPlate` to `HullCamSelector`;
   - attach `SM_FlightDeck_RadarKnob` to the plate's `Knob` socket.
   From the pilot seat, the screen sits low on the left and clears the side pane.
5. Suits (by eye on the mannequin, in a test map):
   - gloves on `hand_l` / `hand_r`;
   - boots on `foot_l` / `foot_r`;
   - knee pads on `calf_l` / `calf_r`;
   - the collar on `neck_01` and the cuffs on `lowerarm_l` / `lowerarm_r`, shown only while not suited.
   Note the offsets for gameplay-coder.
6. For art-director, colour and grey shots:
   - two suited players in different colours;
   - the monitor from the pilot seat, with a feed running.
## Pillbox: the roof Rock-Buster turret (milestone 5, P1-P2; built 18 Dec 2026; not yet imported)

Built by `build_pillbox.py` (exec'd as section 15 of `build_first_playable.py`); spec `Docs/Pillbox_Plan.md`, brief
`Docs/Art/Pillbox_Brief.md` (asset table, pivots, sockets, placement). Rebuild and render only this set with
`--only Pillbox` (writes `Renders/34_Pillbox.png` and `_Gray`); import with `import_to_unreal.py --set Pillbox`.

| Mesh | Tris | Notes |
| --- | --- | --- |
| `SM_Pillbox_Collar` | 1,313 | HF (1500, 0, 370); replaces `SM_ShipExt_PillboxCap` and `SM_Cabin_CeilingHatch` when owned |
| `SM_Pillbox_Bubble` | 4,135 | yaws on the collar's `Bubble` socket; glass on slot 1 (`M_Windshield_Glass`) |
| `SM_Pillbox_Barrel` | 1,016 | twice, at `Barrel_L` / `Barrel_R`; pitches about Y |
| `SM_Pillbox_HeatNeedle`, `_Lamp_Safe_Off/_On`, `_Lamp_Hot_Off/_On` | 18-40 | the grip box; lit ones on `MI_Palette_Lamp` |
| `SM_Pillbox_RopeLadder_Rolled` / `_Down` | 593 / 1,348 | the collar's `LadderTop`; no collision |
| `SM_Pillbox_Bolt` | 404 | Starlight glow zap ring, cosmetic |

Rendered headless with the `bpy` 5.3 module (EEVEE on Mesa llvmpipe, 16 samples) in the cloud session, so the sheet is
a little noisier than the PC renders; the meshes and FBX are the same.

## Docking: the docking station, the DOCK camera and Gibby's Orbital Depot (milestone 4F, F7; built 18 Dec 2026; not yet imported)

Built by `build_docking.py` (exec'd as section 16 of `build_first_playable.py`); spec `Docs/ShipFlightDamage_Plan.md`
"F7 spec: docking from the docking station", brief `Docs/Art/Docking_Brief.md` (asset tables, pivots, sockets,
placement). Rebuild and render only this set with `--only Docking` (writes `Renders/37_Docking.png` and `_Gray`, and
`38_DockCam.png`, the amber DOCK feed at 35, 8 and 1 m with the painted crosshair over it); import with
`import_to_unreal.py --set Docking`.

| Mesh | Tris | Notes |
| --- | --- | --- |
| `SM_DockStation_Panel` | 5,340 | bulkhead A's `Stage9` socket; the screen on slot 1 = `M_HullCamScreen` (matched by slot name) |
| `SM_DockStation_DialNeedle`, `_Stick`, `_Lever` | 48 / 376 / 172 | the panel's `Needle_*`, `Stick`, `Lever` sockets |
| `SM_DockStation_Tile_<Name>_Off/_On` (8 pairs), `_Strike_Off/_On` | 19-189 | the panel's `Tile_*`, `Strike_1..3`; lit ones on `MI_Palette_Lamp` |
| `SM_FlightDeck_DockStnLamp_Off/_On` | 141 | the cockpit repeater, beside the AUTO cap |
| `SM_ShipExt_DockCam` | 474 | aft face, HF (-10, 0, 342), yaw 180; socket `Lens` |
| `SM_Depot_Berth` | 3,426 | the HF origin of a clean dock (the ship's ShipExt transform); no collision. Material slot 1 = `MI_Palette_Lamp` (the importer sets it by index): the lit target face |
| `SM_Depot_BerthLights_On/_Off` | 854 | the berth's `Lights` socket (= its pivot); `_On` on `MI_Palette_Lamp` |
| `SM_Depot_Latch`, `SM_Depot_WaveOffBeacon_On/_Off` | 300 / 34 | the berth's `Latch_L/_R`, `WaveOff_L/_R` |
| `SM_Depot_Station` | 4,984 | the HF origin of a clean dock; within 47.1 m of the ship's pivot |
| `SM_Depot_ApproachGate` | 2,008 | 80 m out on the berth axis, +X toward the station |

**DOCK feed fix (18 Dec 2026).** In flight the sun, at (0.49, -0.41, -0.77), lights the target board from behind (it
faces the ship), and the capture has no shadows or fill, so the board came out black on the feed. The board face is now
a lit sign on the berth's slot 1 (`MI_Palette_Lamp`):
- the disc is `Starlight_Glow`, and the four quadrant ticks `HiVis_Glow`;
- the Ink rings and cross lines stay on slot 0 on top of the disc. Ink has no emissive mask, so they stay dark on the lit
  disc;
- the standoff's Ink cross gets a lit Starlight halo 1.5 cm wide, 3 cm behind it, so it reads on the board and, off
  centre, on black space.

The berth lights were already lamps (`_On` on `MI_Palette_Lamp`). `38_DockCam_Unlit.png` is the worst case: every lamp
and the world light off, only the emissive cells, at 35 m offset and 8 m on centre. Re-import only the berth with
`--set DockFeed`.

Rendered headless with the `bpy` 5.2 module (EEVEE on Mesa llvmpipe) in the cloud session, so the sheets are a little
noisier than the PC renders; the meshes and FBX are the same.

## F7a: damage changes flying (milestone 4F, F7a; built 18 Dec 2026, art-director fixes the same day; F7a set imported headless, the fixes (F7aFix) to import in the editor)

Built by `build_f7a.py` (exec'd as section 17 of `build_first_playable.py`); spec `Docs/ShipFlightDamage_Plan.md` "F7a
spec" (F7a.3-F7a.5, F7a.8), no separate brief (the F6d Hull-O-Vision art and the DOCKING STN tile are the style). Rebuild
with `--only F7a` (also re-exports `SM_ShipExt_NoseCone` for its socket and `SM_FlightDeck_HullCamPlate` for its 5 NOSE
legend; writes `Renders/39_F7a.png` + `_Gray` and `40_F7a_Feeds.png`). The first import was `import_to_unreal.py --set
F7a` headless (all new then); the art-director fixes go in with `--set F7aFix` IN the editor (the meshes are loaded
there), which also re-imports `T_UI_HullCamLabels` (8 rows) and rebuilds `M_HullCamScreen` for it.

| Mesh | Tris | Notes |
| --- | --- | --- |
| `SM_ShipExt_NoseCam` | 630 | 5 NOSE camera: a chrome chin pod hung 15 cm under the nose cone's `HullCam_Nose` socket, the F6d three-barrel turret, a Hull Cream band with SMILE on each side (like the other four cams) and NOSE on its underside; no keel fin (review). Pivot = the mount on the belly, +X the view (level), +Z up. Sockets `Lens`, `Base`. One UCX box |
| `SM_ShipExt_NoseCone` (socket only) | 2,741 | socket `HullCam_Nose` at HF (2490, 0, 9.0), level, +X ahead; geometry unchanged |
| `SM_FlightDeck_ThrottleRedLine` / `_Off` | 84 | the cap bar (below). Lit: `HazardRed_Glow` on `MI_Palette_Lamp` (in `LAMPS`); `_Off`: Panel Slate on `MI_Palette`. Pivot = the quadrant top's arc centre, quadrant (0, 0, -21) cm, built unrotated |
| `SM_FlightDeck_EngineLimitLamp_Off/_On` | 139 | ENGINE / LIMIT tile 15 x 6.75, bar mark; On = `ShuttleOrange_Glow` (caution, cell 21) with an Ink legend; steady |
| `SM_FlightDeck_ThrusterLamp_L_Off/_Amber/_Red`, `_R_...` | 173 / 192 | THRUSTER / LEFT and RIGHT tiles, the arrowhead at the pod's end of the tile; Amber = Dented (`ShuttleOrange_Glow`, Ink legend), Red = Broken (`HazardRed_Glow`, Starlight legend); steady |
| `SM_FX_Puff_Ink` | 120 | the soot puff for `NS_EngineCough`: five Panel Slate icosahedron lobes round an Ink core that shows between them (name kept so nothing else changes) |
| `SM_FlightDeck_HullCamPlate` (build_f6d.py) | 334 | + the 5 NOSE legend and tick at the knob's -90 deg detent (UE yaw +90, `HullCamSelector` DetentYawDeg[5]) |

**The NOSE pod.** Checked in the build (`F7A NOSEVIEW`): from the lens, the nose tip covers 1.6 % of the 70 deg frame (a
sliver at the top centre; 8.6 % with a 12 cm drop, 10.7 % 30 cm further aft). `F7A_NC_X` / `F7A_NC_DROP` move it.

**The lamps** (art-director review). Off is a dark Panel Slate lens with a Regolith legend, as every unlit tile; lit
orange is `ShuttleOrange_Glow` with an Ink legend (Hi-Vis Yellow is "grab me", never a warning); lit red is
`HazardRed_Glow` with a Starlight legend. Legends and marks are 1 mm proud (Docs/Gotchas.md).
- Size: at the DOCKING STN tile's 10 x 4.5 the capitals came to about 11 px from PilotEye at 1080p (the player camera's
  90 deg). At 1.5x (15 x 6.75 cm, cap 1.7; THRUSTER is fitted to 1.5) `F7A LAMPVIEW` measures 16.7-17.7 px, THRUSTER
  14.5 px, and all sight lines from PilotEye clear. `F7A_LAMP_SCALE` changes it.
- Place: two 15 cm tiles do not fit side by side in the 28 cm between the course ball housing and the radar, so they
  stack in one column at deck y 0.29: ENGINE LIMIT, THRUSTER LEFT, THRUSTER RIGHT from the top. Console-local
  placements (UE cm, `rzx(z, x)` as `Tools/Tests/eva/layout_place.py`; these replace the first F7a spots):
  - ENGINE LIMIT: `TF((-3.4, -29.0, 97.0), rzx((-0.9806, 0, 0.1961), (0.1961, 0, 0.9806)))`
  - THRUSTER LEFT: `TF((-5.0, -29.0, 89.0), rzx((-0.9806, 0, 0.1961), (0.1961, 0, 0.9806)))`
  - THRUSTER RIGHT: `TF((-6.6, -29.0, 81.0), rzx((-0.9806, 0, 0.1961), (0.1961, 0, 0.9806)))`
- Gaps (`F7A LAMPCLEAR`): 6.5-7.7 cm to the course ball housing and the radar bezel, 1.4 cm between tiles.
- Grey (`F7A GREY`, the lineup lit like the cockpit): Off 90-102 < Red 116-118 < Orange 150-158 (Rec.709 luma).
  The preview's `MI_Palette_Lamp` stand-in glows at 0.6, not 1.0: at 1.0 under the preview sun Shuttle Orange clipped to
  yellow on the sheet (Unreal's `MI_Palette_Lamp` is exposure-compensated and keeps the hue).

**The red line** (art-director review). One bar 1.5 cm deep across the whole gate face: on both chrome rails 6.8 mm
proud of the arc with a 2 mm Ink outline, and across the slot as a stripe flush on the Ink slot cover (the lever shafts
rise through the slot, so nothing raised is there: `F7A REDLINE shafts` PASS). It carries on down the +Y side as a
radial tick over the IDLE / FULL strip, so the tick stays on the bar's line at any pitch. The mesh is built at its
pivot, unrotated; the code (`AFlightDeckConsole`) attaches it at quadrant (0, 0, -21) cm and pitches it like the lever,
`Lerp(30, -30, f)`, at the lever that gives 105 m/s: f = (105 - 40) / (200 - 40) = 0.406, 5.6 deg (the printed scale
agrees within 1 mm). `_Off` is the same shape in dark Panel Slate: swap the mesh when the cap is off, rather than hiding
it.

**NS_EngineCough** (Niagara, built in the editor like every other `NS_`: `python Tools/Tests/mcp_call.py script
Tools/Tests/fx/f7a_fx_build.py`, then save). It goes in `/Game/Art/FirstPlayable/FX`. One shot at each engine pod's
`Exhaust` socket (`SM_ThrusterPod_Tip`, +X aft out of the nozzle), local space:
- a brief orange flash (0.09 s), the only emissive part;
- 9 soot puffs (`SM_FX_Puff_Ink`: slate lobes on an Ink core) blown aft (150-320 cm/s, drag 2.5, swell to 2.4 then
  shrink, about 1.1 s);
- 2 slate puffs that linger 1.5 s;
- 4 action lines (Ink and plain Starlight).

`User.Size` (default 1, about 1.4 for a long sputter) scales it. The puff mesh kept its name, so a system built before
the fix picks the new shape up on re-import.

**Seen on which camera.** The TAIL camera looks forward along the crown from the fin top, so the pod nozzles are behind
it. The DOOR camera catches the two coughs at its bottom corners (`40_F7a_Feeds.png`).

**Sounds** (`Tools/Audio/synth_sfx.py`, imported headless by `Tools/Audio/import_sfx.py`):
- `SFX_EngineCough`: 2D, volume 0.8;
- `SFX_EngineCatch`: 2D, volume 0.6;
- `SFX_ThrusterRelight`: `ATT_SFX_Large` at the pod, volume 0.9.

## Lounge: shore leave, Gibby's Starview Lounge (passenger stage 13; built 18 Dec 2026; imported headless, all new)

Built by `build_lounge.py` (exec'd as section 18 of `build_first_playable.py`) from `Docs/Art/Brief_Stage13_Lounge.md`.
Rebuild with `--only Lounge` (writes `Renders/41_Lounge.png` + `_Gray`). The asleep sticker is Pillow:
`python Art/FirstPlayable/build_zzz_icon.py` (run it before the Blender build: the sheet's last tile loads it). Import:
`import_to_unreal.py --set Lounge` (49 meshes + `T_Pax_Asleep_Zzz`, report `import_report_Lounge.txt`).

| Mesh | Tris (budget) | Sockets |
| --- | --- | --- |
| `SM_Lounge_Shell_Interior` / `_Exterior` | 780 (5,000) / 216 (2,500) | - (11 UCX on the interior; the exterior has none) |
| `SM_Lounge_Archway` (+ blade sign, starburst; on `MI_Palette_Lamp`) | 2,100 (2,500) | `HornSpeaker_Out` |
| `SM_Lounge_ArchShutter` | 434 (300) | - (one UCX filling the opening) |
| `SM_Lounge_WindowCard` / `SM_Lounge_WindowGlass` (one glass slot) | 841 / 18 | - |
| `SM_Lounge_Telescope` | 952 (1,000) | `Eyepiece`, `Attract` |
| `SM_Lounge_Vending_Fizz` / `_Snax` / `_Sundae` (glass slot 1) | 1,534 / 1,207 / 1,705 (1,300) | `Button`, `Tray`, `Attract` |
| `SM_Lounge_PhotoBooth` + `_Flash_Off` / `_On` | 1,071 / 50 | `Attract`, `Sit`, `Flash` |
| `SM_Lounge_GibbyBoard` | 783 (500) | `Attract` |
| `SM_Lounge_Bench` | 748 (900) | `Sit_1`, `Sit_2`, `Lie`, `Attract_1`, `Attract_2` |
| `SM_Lounge_SputnikLamp` (lamp) / `SM_Lounge_MoonRock` (glass slot 1) / `SM_Lounge_Poster_ShoreLeave` | 552 / 496 / 566 | `Light` (sputnik) |
| `SM_Lounge_HornSpeaker` | 196 (300) | `HornSpeaker` |
| `SM_Lounge_StaffDoor` / `SM_Lounge_Corridor` / `SM_Lounge_CorridorLamp_On` / `_Off` | 472 / 325 / 112 | `Lamp_1`, `Lamp_2` (corridor) |
| `SM_Lounge_SupplyCrate` / `_MoreNapkins` / `_Spoons` / `SM_Lounge_MopBucket` | 192 / 240 / 258 / 274 | - |
| `SM_ShoreLeavePost` | 1,580 (2,500) | `A_Aboard_1.._5`, `A_Clock_1.._3`, `A_ClockWord`, `A_Lamp`, the same with `B_`, `HornCap`, `UsePoint`, `HornSpeaker` |
| `SM_ShoreLeavePost_HornCap` / `_Lamp_Off` / `_Lamp_On` | 202 / 84 / 84 | - |
| `SM_Flip_Card_0`..`_9`, `_Blank`, `_Slash` / `SM_Flip_Word_Aboard`, `_SoulsAboard`, `_Recall`, `_Blank` / `SM_Flip_FlapTop` | 46-80 / 46-226 / 12 | - |
| `SM_Cabin_AboardRepeater` | 108 (300) | `Word`, `Card_1.._5` |

Set total (one of each lounge mesh) 16,284 tris against the brief's about 27,000. Over their own small budgets, all for
text or product rows: the shutter's card, the poster, the three crate stencils, the Fizz cans and the Sundae cones (plus
its OUT OF ORDER card), the BE GIBBY board, the moon rock, the cap and the lamp lens.

**Departures from the brief.** The blade sign is raised to Z 360-520 on a chrome mast (the brief's 300-460 ran through the
lintel plate and the horn speaker); STARVIEW is split into STAR / VIEW (cap 24 cannot fit 110 cm); the BE GIBBY board is
228 tall (the header cannot sit above a 160 face hole at 190); the arch jambs are the full 25 cm band (world Y -195..-170
and 130..155, so the rail ends sit 5 cm inside them, and the depot clock is 17 cm aft of the aft jamb); the glass is 2 cm
into the room (HF Y -1388) with the card at -1408; WindowGlass is a single glass slot; the crates are three meshes; the
mop bucket moved to world (-455, 885) yaw 180 (at the brief's spot the propped leaf left 61 cm of corridor, now 89).

**Checks** (build log `LOUNGE ...`): every attraction point and socket lands on the brief's table; post axis to the
nearest berth geometry 103 cm; blade to the berth 167 cm; grey (tiles lit with 1,400 W sputniks): cream walls 163-197,
carpet 151, planet 218 over walls 188, post head 229 with Ink cards 46, horn cap 98 on collar 180.

**Fix in the shared kit:** `bm_profile_y` now updates normals before ear-clipping its caps (Docs/Gotchas.md). Concave
XZ profiles in other sections change (for the better) on their next rebuild.

**Sounds** (`Tools/Audio/synth_sfx.py`, imported headless by `Tools/Audio/import_sfx.py`): `SFX_ShoreHorn`,
`SFX_HornButton`, `SFX_FlipClack`, `SFX_PaxSnore` (the code loads these four by name), `SFX_LoungeMuzak`,
`SFX_VendingHum`, `SFX_VendingUse`, `SFX_TelescopeCoin`, `SFX_TelescopeTick`, `SFX_PhotoBooth`, `SFX_CorridorTube`,
`SFX_CorridorCrackle`; slots in `Art/Audio/README.md`.

**Review 1 fixes** (art-director, `Docs/Art/Brief_Stage13_Lounge.md`; re-import `--set LoungeFix1`):
- `SM_Lounge_GibbyBoard`: the Panel Slate pilot cap is now the top of the silhouette (crown flaring to 92 wide, Z 172-212,
  Ink visor and band, chrome badge); the ears are r 6, low at the cap band (Z 181, u +-38), half behind the cap; the face
  hole stays at Z 160; the header strip moved up to Z 217-237 (board 238 tall). The "buck teeth" under the face hole was
  the rear strut's top poking 2 cm through the painted face: the strut now ends 3 mm behind it.
- `SM_Lounge_WindowCard`: the Regolith tape seam (6 cm, full height, HF X -540) has ragged ends and two short cross tapes.
- `SM_ShoreLeavePost`: ABOARD (cap 7) and FREE TIME (cap 6) are bold Ink on both faces (ABOARD condensed sideways to fit);
  the ABOARD cards moved 6.4 cm right and the ALL ABOARD lamp moved to the free right end of the clock row (sockets
  `A_/B_Aboard_1..5` and `A_/B_Lamp` moved with them).

## Blowout: the rear door blowout and the rescue (passenger stage 11) and the Recovery Tug (built 18 Dec 2026; imported headless, all new)

Built by `build_blowout.py` (exec'd as section 19 of `build_first_playable.py`) from `Docs/Art/Brief_Stage11_Blowout.md`
(and `EVA_Brief.md` section 21 for the tug). Rebuild with `--only Blowout` (writes `Renders/42_Blowout.png` + `_Gray`;
`BLOWOUT_NORENDER=1` skips the renders). Import: `import_to_unreal.py --set Blowout` (20 meshes, report
`import_report_Blowout.txt`). Sounds: `python Tools/Audio/synth_sfx.py SealHiss BlowoutPop BlowoutRush RingCatch
FloatSqueal BubblePop TugScoop`, then `Tools/Audio/import_sfx.py` with the same names.

| Mesh | Tris (budget) | Sockets |
| --- | --- | --- |
| `SM_SealWarn_DoorHousing` | 504 (500) | `Face` |
| `SM_SealWarn_DoorFace_Off` / `_On` (`_On` on `MI_Palette_Sign`) | 283 (400) | - |
| `SM_SealWarn_Tile_Off` / `_On` (`_On` on `MI_Palette_Lamp`) | 163 (250) | - |
| `SM_SealWarn_TileBracket` | 122 (80) | `Tile` |
| `SM_Airlock_Lens_Red_OffInk` | 67 (100) | - |
| `SM_GrabHandle` (x 24) | 344 (360) | `UsePoint`, `Hand_R`, `Anchor` (UCX box) |
| `SM_LifeRing_Board` | 684 (900) | `Hook`, `UsePoint` (UCX box) |
| `SM_LifeRing` | 832 (1,100) | `HookPoint`, `RopePoint`, `Hand_R`, `Hand_L`, `Catch` (UCX 16-sided disc r 35 x 18) |
| `SM_LifeRing_RopeDrum` / `_ReelPlate` / `_RopeSegment` | 106 (300) / 42 (40) / 80 (80) | - |
| `SM_Float_Bubble` (glass slot 1) | 872 (900) | - |
| `SM_FloatRing_Full` / `_Half` / `_Low` / `_Flat` | 734 (900) | `Whip`, `Valve`, `Hand_L` |
| `SM_FloatRing_Whip` | 40 (60) | `Beacon` (carries the existing `SM_Suit_Beacon_Off` / `_On`) |
| `SM_RecoveryTug` (glass slot 1) | 2,042 (2,500) | `Net`, `Lamp`, `Engine`, `Honk` |

Placement (HF cm -> UE world = (HF Y, -400 - HF X, 35 + HF Z)):
- Door lamp housing: HF (15, 0, 262), world (0, -415, 297), yaw -90 (faces the hold); a face at its `Face` socket.
- Tile bracket: at the CYCLE panel actor's own transform (hold panel world (-200, -440, 168) yaw 0; bulkhead A's twin
  at the ship's `CyclePanel` socket); the tile at the bracket's `Tile` socket (tile centre 27.9 cm over the panel pivot).
- LIFE RING board: pivot HF (300, 191.4, 208), world (191.4, -700, 243), rotation (pitch -16.9, yaw 180, roll 0): its
  standoff rails fit the hold wall's r 200 arc. Ring: `SM_LifeRing` HookPoint on the board's `Hook` socket.
- LIFE RING reel: `SM_TetherReel_WallMount` at HF (232, 200, 95), world (200, -632, 130), yaw 180; at its `Reel` socket
  `SM_TetherReel_Body_Aft` + `SM_LifeRing_RopeDrum` (same transform), the crank, lever (fixed FREE), needle and
  `SM_LifeRing_ReelPlate` at the body's sockets. Rope from the body's `LineExit` to the ring's `RopePoint`.
- Grab handles: Z 140 (world 175), 24 placements printed by the build log (`BLOWOUT PLACE handle ...`).

Departures from the brief: the hook bar sits at board Z +5.2 (not +28) and reaches 22 out (not 14) so the hung ring
(centre Z -10) clears the header and its 18 cm tube fits in the J; the board's standoffs follow the wall arc (the flat
board touches the wall at its ends and stands 8 cm off in the middle); the ring's wraps are at 0/90/180/270 so the
sockets sit on them; the float ring keeps an inner r 25 at every stage (Full is 103 across, tube r 13); the tile
bracket is 122 tris (80) and the housing 504 (500).

Review 1 fixes (`--set BlowoutFix1`, re-imported headless): Low is round in plan, its front third drops 6 and slims to
r 6 with one two-facet crease (30 deg right of the badge); Flat is round in plan, tilted front-down (front 15 below the
back), a 14 x 3 tube with its outer edge drooping 15 deg and a 4-crest wave 2 high; the reel plate is an Ink ring
pictogram (outer r 1.8, stroke 0.6, four ticks); the bracket's tabs hook over the back plate's top corners (12.5 from
the centre) on a cross bar; the door card is 48 x 14, 6 off the housing (cap 4.5 condensed 0.61 / cap 2.4 condensed
0.81: line 1 needs 71 cm at full width); the tug's net bag tapers to a rounded cone. The card is on the reader's right
seen from the hold, which is the PORT side (HF Y -42 to -90, world X -42 to -90): facing aft, starboard is on the left.

## Cabin refit C1: the service bay, jump seats, roundel, ship map, fascia and toilet cubicle (built 18 Dec 2026; new meshes imported headless, the hull and the repair board to import in the editor)

Spec `Docs/ShipLayout_Plan.md` section 19; brief `Docs/Art/Brief_CabinRefit.md`. Code: `build_refit.py` (section 20, exec'd
after `build_blowout.py`) plus the ship changes in `build_ship.py` (`NOSE_DX = 2.00`). Rebuild and render
`43_CabinRefit.png` (+ `_Gray`): `blender -b --factory-startup --python build_first_playable.py -- <out> --only Refit`
(`REFIT_NORENDER=1` skips the sheet). `--only ShipLayout` re-renders 30-33 and 36 with the preview moved.

- **Longer ship.** `SM_ShipExt_Hull` runs to HF X 2050 (bay 1900 has no portholes; sockets `Roundel_Port` / `Roundel_Stbd`
  at HF (1900, +-220, 108), +X out of the hull). The nose cone, cockpit shell and everything on them keep their meshes
  (old frame); they are placed 200 further forward (cone actor at `at_hf(200)`, cockpit at `at_hf(2015)`, bulkhead B at
  `at_hf(2000)`). New `SM_Ship_CabinSegment_Solid` (no portholes, no glass slot) goes at `at_hf(1800)`.
- **Rails** (`ShipLayout_Rails.csv`): the flank lines gain a point at 1800 and end at the cone ring, now 2040; the cone
  ring, spurs and windshield top are the old ones moved +200 exactly. The spine still ends at 1390 (the pillbox cap at
  1500 does not move, so it cannot run on). Rail path worst case 28.87 m (copilot pane), inside the 29 m rule.
- **Reels:** both reels in the Fore pose (`place_reel_at(..., num=k)` keeps the number plates 1 and 2).
- **Jump seat:** `SM_Cockpit_JumpSeat` (back, belt halves, lamp ring, sign housing) + `_Pan` on `PanHinge` (6, 0, 47):
  the hinge is the pan's top back edge, so UE pitch +90 folds it up in front of the back (6-11 from the wall). Lamp
  `_Lamp_Off/_On` on `Lamp`, mini sign `_Fasten_Off/_On` on `Fasten`.
- **Cubicle:** `SM_Cabin_WC_Shell` and `_Loo` share the pivot; `_DoorLeaf` (aft leaf, knob, `Slider`, `Leaf2`) on the
  shell's `DoorHinge`, `_DoorLeaf_Fore` on `Leaf2`; `_Slider_Vacant/_Occupied` on the leaf's `Slider`. Two leaf meshes
  (not one placed twice) so only the aft leaf has the knob.
- **Repair board:** the porthole cut-out is filled and a SHIP MAP plate r 28 sits there (no new sockets).
- Import: `--set CabinRefitNew` (new meshes, headless) and `--set CabinRefit` (`SM_ShipExt_Hull`, `SM_RepairLocker`;
  loaded in the editor, so run it there). `_Lamp_On` uses MI_Palette_Lamp, `_Fasten_On` MI_Palette_Sign.
- **Review 1 fixes** (`--set CabinRefitFix`, in the editor): `_Lamp_On` on `GoGreen_Lamp` (cell 23); the FASTEN legend
  (both faces) Ink at cap 2.0; the sliders in a Panel Slate bezel 1.2 wide (17.4 x 6.4); the map plate's screws sunk
  0.5 mm so no cap lies on the plate face. The SHIP MAP "streaks" were not geometry (no coplanar faces between the board
  front and the plate, which has no back face): the same FBX renders clean at the origin and streaked at X 9 km and
  14 km, so the refit studio moved to X -600 and the map close-up is shot there.
- **Review 2, the reel dials** (`--set ReelDial`, in the editor: `SM_TetherReel_Body`, `_Body_Aft`, `SM_TetherReel_Needle`;
  built by `build_eva.py`, `--only EVA`): the dial plate (32 W x 24 H) now leans toward the operator (+X), 50 deg up from
  horizontal, the face 40 deg above horizontal (`REEL_DIAL_TILT`, `REEL_DIAL_PC`); its top edge is 6.8 off the wall. Face
  r 9, bezel r 10.5, bands 2.0 deep, five ticks 0.8 x 2.5, LINE cap 2.0, no numerals (`_reel_dial`); needle 7 long, hub
  r 1.2. The fairlead and `LineExit` moved out to Y +-20 on a slate arm so the line clears the plate. The `Needle`
  socket keeps its axes (+Z out of the face, +X = 12 o'clock). Check: `check_reel_eye.py` (blender -b --factory-startup
  --python check_reel_eye.py -- <FBX dir> <out dir> 95) renders the reel from the operator eye and measures the bezel's
  on-screen ellipse: `Renders/44_ReelDial_OperatorEye.png`.

## Stage 8: the ticket check and one stowaway (passenger stage 8; built 19 Dec 2026; imported headless, all new)

Brief `Docs/Art/Brief_Stage8_Stowaway.md`. Code: `build_stage8.py` (section 21, exec'd after `build_refit.py`). Rebuild and
render `46_Stage8.png` (+ `_Gray`): `blender -b --factory-startup --python build_first_playable.py -- <out> --only Stage8`
(`STAGE8_NORENDER=1` skips the sheet). The previews use the real passenger mannequin when `<out>/Source/Manny_Simple.fbx`
exists: export it with `export_manny_fbx.py` (read-only commandlet, needs `-AllowCommandletRendering`; Epic content,
keep it out of git). HUD textures: `python build_stage8_textures.py` (Pillow; also `Renders/45_Stage8_HUD.png`).
Sounds: `Tools/Audio/synth_sfx.py` / `import_sfx.py` (TicketPunch, WCDoorRattle, WCDoorBurst, CaseStandUp, StowawayPant,
StowawayScamper).

- **Hook board** `SM_Cabin_PurserHooks`: pivot the board's back face, bottom centre, +X out, UE +Y the door side. Drop
  rods to L-bracket tabs that stop at X -3.5, 6.5 short of bulkhead B, so the open door leaf parks between (`--set
  Stage8Board`, in the editor). Sockets `Home_Punch` (6, 10, 47.4),
  `Home_TicketBook` (6, -10, 47.3), `Card` (6, 0, 21.3), identity rotation. One UCX box (the board). The punch halo is
  traced from the punch hanging with its `Hang` socket on `Home_Punch`. `_OnOrder` (no collision) shares the pivot.
- **Punch** `SM_Tool_TicketPunch`: pivot the boss, +X along the handles (jaw at -X), +Z the throat side. Sockets `Grip`
  (9, 0, 0), `Hang` (the loop), `Die` (+X across the throat). Two UCX boxes. `_Body` (same sockets plus `Lever` at the
  origin) + `_Lever` (the loop handle, its upper jaw and die pin; no UCX) for the squeeze: the lever closes at UE
  pitch +12 relative to `Lever`.
- **Pass** `SM_Pax_BoardingPass` / `_Punched`: 20 x 9 x 0.4, pivot `Grip` at the body end, +X to the stub, `Hole`
  (17, 0, -2.2). One UCX box. The punched one has a real hole (r 1.2, 8 sides).
- **Stowaway props** (no collision, +X forward, +Z up): `SM_Stowaway_CoatSkirt` on `CoatSocket`, `_Collar` on
  `CollarSocket`, `_Shades` on `ShadesSocket`, `SM_Pax_Hat_SnapBrim` on the passenger `HatMesh` (12 deg tilt built in).
  The sockets go on `SKM_Manny_Simple` with `add_stage8_sockets.py` (in the editor; `--dry-run` logs only).
  `MI_Pax_RockDust` is the body tint. The coat's "Y scaled 0.8" is read as depth: 42 wide x 34 deep at the waist.
- **Case** `SM_Stowaway_Case`: pivot the floor between the shoes, +X the front; no collision. `_Case_Open`: pivot the
  floor at the centre of its +X edge (the case's back bottom edge), the halves reach to X -80; spawn at pitch -90 and
  tip to 0. Two UCX boxes. `SM_Stowaway_Newspaper`: pivot the fold centre, +X the masthead side; eyeholes cut through.
- Import: `--set Stage8` (headless; all new assets).
- **Review 1 (coat):** new `SM_Stowaway_CoatTop` on `CoatTopSocket` (spine_03, at the bone): a 16-sided shell lofted 2 cm
  off the mannequin's torso from Z 101 to the neck (`COAT_TOP_PROFILE`, measured by `measure_manny_torso.py` from the
  exported FBX), lapels, 2 x 3 buttons, epaulettes and a storm flap placed by ray casts onto the shell. The skirt is 60
  long, vents only in the lower 25 (front, 8 wide) and 20 (back, 6 wide). The collar is 11 tall, flared to r 15, 0.5
  bevel, smooth, and `CollarSocket` moved up to component Z 157 (on the coat top's neck ring). Review 2 F: the snap-brim's
  crown is 11.8 above the brim (and 2 below it, inside the head), r 10.5 -> 9 rounding over to 7.4 at the top, with
  the front pinch (lower and narrower) and a lengthwise top crease 1.5 deep (`_snapbrim_crown`); the lapel points are
  rounded r 1 (`_fillet`). The stowaway previews show Review 1 D (the
  HatMesh 3 cm forward, 2 lower, pitch -6: `HAT_STOW_*`). Import `--set Stage8Coat`.

## Stage 9: the ticket offer and Express Disembarkation (passenger stage 9; built 19 Dec 2026; new assets imported headless, the board and two sockets in the editor)

Brief `Docs/Art/Brief_Stage9_Lever.md`. Code: `build_stage9.py` (section 22, exec'd after `build_stage8.py`). Rebuild and
render `47_Stage9.png` (+ `_Gray`): `blender -b --factory-startup --python build_first_playable.py -- <out> --only Stage9`
(`STAGE9_NORENDER=1` skips the sheet; the stowaway previews use `Manny_Simple.fbx` as stage 8). Thinking stickers:
`python build_thinking_icons.py` (Pillow; also `Renders/47_Stage9_Thinking.png`). Sounds: `Tools/Audio/synth_sfx.py` /
`import_sfx.py` (ExpressAlarm, InterlockAlarm, GuardFlip, ExpressFwoomp, ExpressJingle, WalkUpFare, PocketPat).

- **Lever panel** `SM_Cabin_ExpressPanel` (80 x 64): pivot the back plate centre on the wall, +X out, +Z up; on bulkhead
  A's `ExpressLever` socket = world (110, -1625, 273) yaw -90. UE-local sockets (cm): `GuardHinge` (7, -24, 21) rot 0
  (the guard opens at pitch +95); `LeverPivot` (8.2, -24, -24) yaw 180 (its +X into the wall, +Y toward the door, so
  pitch +90 fires the lever out toward the reader); `GaugeNeedle` (4.7, 26, -15) and `Lamp_Interlock` (3.6, 4, -14) in
  the kit's lens convention (imported as P 90, Y 180, as the CYCLE panel's lamps); `UsePoint` (22, -24, 9). The brief's
  X +1.6 / +0.6 for the needle and the lamp are read from the back plate's front (X 3). Two UCX boxes (the plate, the gate).
  The needle is `SM_DockStation_DialNeedle` at scale 1.5, angle = 135 - 270 v about its +Z.
- **Guard** `SM_Cabin_ExpressGuard`, **lever** `SM_Cabin_ExpressLever` (no collision): measured travel, panel frame: guard
  shut X 4.5-21.6, v -3..21; open (95) X 5.8-31.1, HF Z 256.5-275.5; lever fired (90) out to X 44.7 at HF Z 212.4-215.6.
- **INTERLOCK** `SM_Express_Interlock_Sealed` / `_Open` (MI_Palette_Lamp) / `_Off` (MI_Palette): 19.5 x 8.25 at the seat.
- **Ticket book** `SM_Tool_TicketBook` (12 x 20 x 3.2): pivot the centre, +X out of the front, +Z up; `Grip` (1.25, 2, -5),
  `Hang` (0, 0, 13.25); one UCX box. The pencil follows the brief's "tip 3 past the inboard edge" (the book's -Y side,
  toward the board centre) at 30 degrees from horizontal (the text's "25 off vertical" can't put a 9 cm stub under the
  band with its tip 3 out; the sketch draws it at about 35).
- **Board** `SM_Cabin_PurserHooks`: `Home_TicketBook` is now the book's own pivot pose (4.6, -10, 35.35) (its `Hang` on hook
  B's rod top, its back 1 cm off the board), as `Home_Punch` is the punch's. `SM_Cabin_PurserHooks_BookHalo` shares the
  board's pivot. Import the board in the editor: `--set Stage9Board` (supersedes `Stage8Board`).
- **Cash wad** `SM_Stowaway_CashWad`: pivot the band centre, +X to the fold, faces +-Y; on `PassHand`. No collision.
  Review 1 C: the face outline rounds into a U at the fold (r 2.5, both corners) and the portrait oval is 3.4 W x 2.6 H.
- **Sockets on loaded meshes:** `ExpressLever` on `SM_Ship_BulkheadA` (25, 110, 238) and `HatTop` on `SM_Float_Bubble`
  (0, 0, 20), both rot 0: `add_stage9_sockets.py` in the editor (no re-import). They are also in `build_ship.py`,
  `build_blowout.py` and the re-exported FBX.
- Import: `--set Stage9` (headless; all new assets and the three stickers).
- Tris: the panel 2,533 and the book 905, against Review 1's raised budgets of 2,600 and 950 (all the text stays).
- Review 1 A/B (the guard read pink, the sign's orange read yellow): the meshes were already on `MI_Palette`
  `HazardRed` / `ShuttleOrange`; the preview lamps sat too close to the panel and clipped it. The panel tiles now use
  `S9_LAMP_BULK` / `S9_LAMP_WALL` lamps at panel height: the guard samples about (234-239, 92-97, 97-101), the swoosh
  (240, 134, 75) beside the dado's (239, 130, 67).

## Mixed runs 14c: the passenger with freight (built 19 Dec 2026; import `--set Stage14c`, both new)

Brief `Docs/Art/Brief_Stage14c_Freight.md`. Code: `build_stage14c.py` (section 23, exec'd after `build_stage9.py`).
Rebuild and render `48_Stage14c.png` (+ `_Gray`): `blender -b --factory-startup --python build_first_playable.py -- <out>
--only Stage14c` (`STAGE14C_NORENDER=1` skips the sheet). The want icon: `python build_mood_icons.py` (also rebuilds
`Renders/08_PassengerMoods_Icons.png`, which now shows 256, 64 and 32 px).

- **Freight label** `SM_Decal_FreightLabel` (1,196 tris, budget 1,200): both labels in one mesh, pivot = C-03's
  (`SM_Crate_Fragile`) pivot, the bottom centre, so it attaches at the identity. Each label is centred at Z 59.5 on
  the +-Y faces in crate()'s icon frames (the +Y copy at R(90, 0, 180), not mirrored), back on the face (Y 35), front
  2 mm off (35.2), rolled 2 degrees; bounds Z 53.3..65.7, clear of the band top (53.2) and the top bevel (66). A
  Starlight card 42 x 11 (r 0.8) with an Ink rule, a Shuttle Orange top stripe, the Ink arrow at u -16.5 (its tip
  sits on the stripe), PROPERTY OF (cap 0.9), MR. VANDERSNOOT (cap 1.8, bold 0.5 mm: the editor round found the
  one-line cap 1.0 owner a blur at 0.8 m), THIS SIDE UP. (cap 2.0, a touch bold) and on its row PLEASE. (cap 1.6,
  slanted, 5 degrees up, two underlines inside the rule). All the kit font (`bm_text`): the brief's typewriter / sign /
  hand-lettered faces are done with size, weight and slant. No collision.
- **Want** `T_Want_CheckCrate` (`sym_checkcrate`, Review 1): the isometric cargo box, Ink hexagon (stroke 64), inner Y
  (32), a Sunset Haze band on both side faces ruled in Ink (12); `clearance()` 70.

## Mixed runs 14d: oversize luggage (built 19 Dec 2026; import `--set Stage14d`, all new)

Brief `Docs/Art/Brief_Stage14d_Oversize.md`. Code: `build_stage14d.py` (section 24, exec'd after `build_stage14c.py`).
Rebuild and render `49_Stage14d_Items.png` / `49_Stage14d_Tag.png` / `49_Stage14d_Fixes.png` (+ `_Gray`; Fixes = Review
1: the tuba from 4 m at eye height, six views, and the damaged canoe's tag): `blender -b --factory-startup --python
build_first_playable.py -- <out> --only Stage14d` (`STAGE14D_NORENDER=1` skips them). Sounds: `Tools/Audio/synth_sfx.py`
(OversizeTubaParp, OversizeClockBong, OversizeCanoeThunk); `--set Stage14d` also imports them through `import_sfx.py`.

All items: pivot at the bottom centre, +X along the length, +Z up. Each `_Damaged` sibling has the same pivot, sockets
and UCX; its crumples are split off and flat-shaded. UE socket positions (cm):
- **Tuba** `SM_Oversize_Tuba` (712 tris; `_Damaged` 924): bell end at -X, the front (clasps, tag) faces UE +Y. `Grip`
  (-15, 0, 77.5); `Tag` (-15, 32.2, 33) under the middle clasp, not on the handle's foot (a tag hanging there sinks 24
  cm into the lid). One convex UCX, 10 sides round, no flat faces. Damaged (Review 1 fix A, reads at 4 m): a crater on
  each upper flank of the bell, about 40 x 25 cm and 7 cm deep, 8 to 9 quads cut and refilled by `_crater()` as a
  28-tri pit (a centre pushed in 7 cm, 7 crease verts, 7 big inner facets); on the upper flank because the Ink belly
  faces the floor and stays dark. The bell-end clasp flipped open, the lid ramping from X -15 to a 6 cm gap from X -45
  over Ink insides and a chrome bell rim (R 22), the handle riding up with the lid and bent 15 degrees toward UE +Y.
  The lid pokes up to 6 cm above the shared UCX at the bell end. Clay check: `49_Stage14d_TubaDamaged_Clay.png`.
- **Clock** `SM_Oversize_Clock` (519; `_Damaged` 627): the face looks UE +Y. `Grip_L` (-23.6, 0, 105) and `Grip_R`
  (23.6, 0, 105), each with its +Y out of its side; `Tag` (23.6, 0, 106.1) on the right loop's top, turned so the tag
  hangs along the side. Two UCX boxes (plinth + trunk 44 x 36 x 145; hood 50 x 40 x 55). Damaged: an Ink zigzag
  crack, 6:30, the pendulum door open 30 degrees, the disc stuck 6 degrees over, a crumpled front-top-right hood corner.
- **Canoe** `SM_Oversize_Canoe` (1,292; `_Damaged` 1,284): 14 stations plus two at X +-10.7 for the crumple, 12
  segments round. `Grip_Bow` (145, 0, 40.8), `Grip_Stern` (-145, 0, 40.8); `Tag` (147, 11.5, 40.8), rotation 0 (Review
  1 fix B): the card hangs plumb, parallel to the UE +Y side, text level, running forward past the bow tip, at least
  1.2 cm clear of the hull; 2 cm ahead of and 2.5 cm outboard of the toggle's end, the closest pivot that clears the
  hull's 12 cm half-beam at X 142. Three convex UCX hulls (thirds). Damaged: a 40 cm crumple 6 cm deep in the UE +Y
  side, the stripe bitten out there, the bow kinked 10 degrees past X 115. The toggles go on after the kink and stay
  put (only the bow cord's stem end follows it), so the T-bar sits on `Grip_Bow` and by the `Tag` socket on both.
- **Tag** `SM_Decal_OversizeTag` (1,304 tris): pivot = the cord loop's top; the 32 x 18 card hangs 6 to 24 cm below
  it in the XZ plane, running +X from the eyelet; both faces printed. Text at curve resolution 2 except GOPHER
  SPACELINES (1). No collision.

## Earth launch E2: Gibby Field (built 20 Dec 2026; not imported yet, import `--set EarthField`, all new)

Brief `Docs/Art/EarthLaunch_DomeTerminal_Brief.md` Part A, plan `Docs/EarthLaunch_Plan.md` (Gibby Field, stage E2).
Code: `build_earthfield.py` (section 25, exec'd after `build_stage14d.py`). Rebuild and render
`50_EarthField_Assets.png` / `50_EarthField_Layout.png` / `51_EarthField_Gear.png` (+ `_Gray`): `blender -b --factory-startup --python
build_first_playable.py -- <out> --only EarthField` (`EARTHFIELD_NORENDER=1` skips them). New palette cells 27
`SignalBlue_Lamp` (held for the CREW OUT lens: no mesh may use it), 28 `Tarmac`, 29 `Fir`, 30 `Canopy`, 31 `Grass`
(all matte 0.8; Review 1 M1): `--set EarthField` re-imports the palette textures. The preview field sits at Blender X
-20 km with the ship at Gate 3 on its gear; the gear studio (a ship on its gear, one 9 m up with it stowed) is beside
the asset row. Review 1 (art-director, in the brief) fixes: M1 matte cells + Grass, M2 the truck's rear bar is chrome,
M3 the landing gear, N1 the taxi line ends at a line-up diamond, N2 no hazard strip on the deck (the door is no ramp).

Pivots and UE sockets (cm; UE = Blender (x, -y, z) x 100):
- **Gate deck** `SM_Field_GateDeck` (1,524 tris): 14 x 18 m, top `GD_H` = 2.2 m over the apron (the hold floor's
  height: keep it equal to E1's apron-to-hold-floor height). Pivot = the deck top at the middle of the ship-side edge,
  +X toward the ship's nose; place it 2 cm behind the rear door threshold. Stairs on UE -Y. Canopy underside 4.6 m
  (back) to 5.4 m (ship edge) over the deck; the ship's fin (Z 3.5-5.8 above the hold floor, X 0-4 m forward of the
  tail lip) stays ahead of it. Sockets (+X = the way each faces): `Board` (-1260, 550, 0) (SM_Gate_DepartureBoard
  faces -Y: add yaw -90 in UE), `Queue` (-250, -360, 0), `BagDrop` (-650, -660, 0), `Pallet_1..4` (-350/-700, 400/700,
  0), `Poster` (-900, -760, 0), `StairsTop` (-1150, -890, 0) and `StairsFoot` (-1150, -1310, -220) yaw -90 (down the
  stairs), `ApronLost` (-600, -1490, -220). 14 UCX: the slab, 7 rail runs (1.15 m high, the door lane 6.4 m open), the
  stairs as a wedge ramp, the canopy slab, 4 posts.
- **Terminal** `SM_Field_Terminal` (397): 70 x 18 x 7 m, not enterable. Pivot = the ground at the middle of the glass
  front, +X out of it. Sockets `GateDeck` (0, -2000, 0) (the deck's back edge; its pivot goes 1400 cm along +X and 220
  up), `Pylon` (300, 3700, 0). UCX: body + both roof slabs.
- **Pylon** `SM_Field_Pylon` (654): 22 m chrome mast leaning 10 degrees toward UE +Y, the sign box 12 x 3.4 x 1.7 m
  at 14.5 m reading GOPHER / SPACELINES both ways, the Starlight starburst. Slot 0 MI_Palette_Sign. UCX: plinth,
  mast, sign.
- **Tower** `SM_Field_Tower` (492): 41 m to the red lamp ball, cab glass at 28-31 m. Pivot = the base. 2 convex UCX.
- **Fuel truck** `SM_Field_FuelTruck` (1,098): 9.5 x 2.6 x 3.5 m, +X = the cab, pivot = the ground under the middle.
  The rear pump cabinet faces -X. Sockets: `PumpRoot` (-460, 0, 0) yaw 180; `HoseReel` (-478, 45, 105), `Holster`
  (-478, -60, 110), `PressureLamp` (-472, -62, 150), `TankReadout` (-467, -5, 170), `PumpReadout` (-467, -5, 152), all
  yaw 180: the heights of AFuelPumpStation's components (90/110/150/165/150 today). 3 UCX boxes.
- **Trees** `SM_Tree_Fir` (26), `SM_Tree_Lollipop` (36): pivot = the trunk base, flat-shaded, no collision. Scatter
  with scale 0.8-1.7 and random yaw.
- **Hills** `SM_Field_Hill_01..04` (180 each): 1.0 / 1.5 / 1.9 / 2.5 km across, 150-240 m high. No collision.
- **Tarmac**: `SM_Field_Runway` (186; 1600 x 45 m, pivot top centre, +X = the takeoff direction, 27 at the -X end,
  socket `Threshold27` (-76000, 0, 0)), `SM_Field_Taxiway` (28; 100 x 23 m, pivot at the -X end, chain or scale X),
  `SM_Field_Taxiway_Corner` (20; a 23 m square with a 12 m fillet), `SM_Field_Apron` (48; 90 x 140 m). All tops at Z 0,
  0.3 m deep, one UCX box each (the corner adds a fillet hull). Pieces butt edge to edge, never overlap: coplanar
  tarmac tops z-fight. Markings 2 cm up, Ink joints every 12 m.
- **Taxi line** `SM_Field_TaxiLine` (10): a 30 m spline-mesh tile along +X, 3 cm up, Signal Blue, a diamond every 5th
  dash. No collision.
- **Stop bar** `SM_Field_StopBar` / `_Clear` (377 each; red / green lamps) and `SM_Field_StopBar_SignLamps` (48, the
  warning sign's 3 corner lamps, to blink). Pivot = the taxiway centreline at the bar, traffic from -X. All three in
  LAMPS. No collision.
- **Edge post** `SM_Field_EdgePost` / `_Down` (43 each): pivot = the base; swap to `_Down` when the ship runs it over.
  No collision.
- **Landing gear** (Review 1 M3; retracts, the coordinator's call). No collision (physics-netcode owns the wheels).
  Pivots at the top hinge, in the hull's HF frame (UE cm, the SM_ShipExt_Hull pivot): `SM_ShipExt_GearNose` (240 tris)
  at (1900, 0, -58), 1.5 m aft of the nose cone's base; `SM_ShipExt_GearMain` (276) at (900, -195, -38) for port and
  mirrored (scale Y -1) at (900, 195, -38) for starboard, about 1 m aft of a centre of mass near X 1000 (physics-netcode
  to confirm). Tyre bottoms exactly 200 below the belly (HF -220). Sockets: nose `Axle_L` (0, -20, -127) and `Axle_R`
  (0, 20, -127); main `Axle_Fwd` (60, 0, -137) and `Axle_Aft` (-60, 0, -137): the mains carry their two wheels in
  tandem on a bogie, because side-by-side twins would stand on edge when folded and poke up into the hull. Wheels spin
  about local Y. `SM_ShipExt_GearWheel` (116): 0.90 m across, 0.25 wide; the nose wheels use it scaled (0.778, 1,
  0.778). `SM_ShipExt_GearWheel_Whitewall` (164): the joke, a hair smaller with a Hull Cream ring on each sidewall, on
  the port main's `Axle_Aft`. Retract: each leg turns 90 degrees about its hinge's X axis, the wheel end toward the
  centreline (the nose leg to starboard): the wheels lie flat under the belly, the doors close under or beside them.
  `gear_check()` prints the clearances: stowed, the highest point is HF -23 (3 cm under the hull); down, the mount
  blocks stop 1 cm short of the belly.

## Earth launch E5: clouds, the sky and the Origin Earth (built 20 Dec 2026, art Review 3 fixes the same day; not imported yet, import `--set EarthSky`, all new)

Brief `Docs/Art/EarthLaunch_DomeTerminal_Brief.md` (Part A cloud rows, Part B the climb), plan `Docs/EarthLaunch_Plan.md`
("The transition", stage E5), `Docs/MotionIllusion_Plan.md` 4.4 (the Origin layer). Code: `build_earthsky.py`
(section 26, exec'd after `build_earthfield.py`). Rebuild and render `52_EarthSky.png` (+ `_Gray`) and
`52_EarthSky_Keyframes.png`: `blender -b --factory-startup --python build_first_playable.py -- <out> --only EarthSky`
(`EARTHSKY_NORENDER=1` skips them); the build also writes `<out>/EarthSky_Keys.csv` (a copy is `EarthSky_Keys.csv` here).
Existing palette cells only (no palette re-import). No mesh has collision.

Sheet `52_EarthSky.png`, left to right, top then bottom: the four puffs; climbing into the cloud deck over Gibby Field
(R+10 sky); fair-weather puffs from the field; the punch shell round the ship (white-out, gear stowed); R+13.5 above
the cloud sea with the Origin Earth big below (R+14 sky: Earth Sky, Sunset Haze band); R+24 the Earth falling away
(Deep Space, Nebula Violet, the thin Sunset Haze band, stars); the Origin Earth from orbit; its launch side and cloud
sea. The sky in the renders is the M_SkyGradient formula below, built as a Blender world.

- **Cumulus puffs** `SM_CloudPuff_01..04` (264 / 292 / 176 / 172 tris): 2-4 lumpy icosahedra squashed to 0.6 tall, cut
  flat, flat-shaded; Starlight tops, a Station Panel base. 45-67 m across, 12-23 m tall: real scale for the cloud deck
  at 1,200-1,600 m (scatter 120-2,700 m round the climb line, scale 1.2-3.6, random yaw: the preview deck is 130 of
  them) and a few high puffs over the field. Pivot = the base under the biggest lump (not the bounds' middle).
  MI_Palette, lit (never emissive: the brief's white comes from the sun).
- **Punch shell** `SM_Cloud_PunchShell` (320): the cloud card round the ship for R+12 to R+13.5, a lumpy Starlight
  ellipsoid 34 x 22 x 20 m with its normals facing in, centred at HF (12.7, 0, 2) m. Pivot = the HF origin (the
  SM_ShipExt_Hull pivot): attach at (0, 0, 0) to the ship exterior. The ship reaches 0.88 of its inner ellipsoid
  (gear stowed, fin, wings and pods included). Actor: Cast Shadow off, Render CustomDepth on, CustomDepth Stencil
  Value 1 (M_PP_WhiteOut whitens only it).
- **Origin Earth** `SM_Origin_Earth` (1,280): a faceted sphere r 10 m, pivot = the centre: Cabin Teal ocean (815
  faces), Earth Sky coastal shallows (100), land mostly Grass (174), some Canopy (76), Fir only on the highlands (15;
  Review 3 N2), Starlight polar caps (100). There is no ocean swatch (the palette's 32 cells are full): Cabin Teal
  stands in (agreed in Review 3). The launch continent faces +Z, so unrotated the ship is over land. Material
  `MI_Planet_Earth` (see "Planet material" below; `MI_Palette_Planet`, the lit M_Toon_Master + RimLight version, is
  retired: at the cabin exposure the sun lit the ocean to 166,231,232 even at RimStrength 0.5).
- **Cloud sea** `SM_Origin_CloudSea` (2,440): thin Starlight rafts that follow the sphere, at most 0.08 m proud with
  sloped sides (Review 3 M3): a dense sea within 30 degrees of the +Z launch point (all the R+13.5 camera sees) and
  loose bands elsewhere. The build prints the visible disc from the two orbit frames (`E5 DISC`): side view ocean 65%,
  land 17%, ice 2%, cloud 17%; launch side ocean 57%, land 17%, ice 3%, cloud 22% (target about 55 / 20 / at most 30).
  Same pivot and transform as the Earth (attach at 0, 0, 0). `MI_Planet_Clouds`. Cast Shadow off on the Origin actor: the
  thin rafts' shadows draw dark cracks across the cloud cap.
- **Scale in game:** the starfield sphere is 75 m in radius, and the Earth must stay inside it (centre distance +
  radius under 75 m). The renders use scale 3.5 (r 35 m) with the centre 39.5 m under the hold floor at R+13.5, and
  scale 1 at 35 m at R+24. If AShipExteriorRoot's Origin numbers want more, scale the starfield sphere up first.
- **Planet material (art Review 4, 20 Dec 2026).** `M_Planet_Unlit` (opaque, UNLIT, built headless by
  `build_planet_material.py`, which `import_to_unreal.py --set EarthSky` also calls): Emissive = (T_Palette_BaseColor(UV)
  x `Brightness` x lerp(`ShadeMin`, 1, saturate(dot(VertexNormalWS, normalize(`LightDir`)))) + Fresnel(`RimExponent`) x
  `RimColour` Earth Sky x `RimStrength`) x EyeAdaptationInverse. No sun or exposure reaches it: each swatch lands near
  its own value (Cabin Teal ocean about 100 grey lit, 55% of that on the far side; Starlight clouds near white). A fixed
  day side, `LightDir` (0.45, -0.35, 0.82) in world. `MI_Planet_Earth`: Brightness 1.0, ShadeMin 0.55, RimStrength
  0.35, RimExponent 4. `MI_Planet_Clouds`: Brightness 1.0, ShadeMin 0.70, RimStrength 0. Tuning, one value at a time:
  ocean under 90 -> Brightness 1.2; over 140 -> 0.85; rim too wide -> RimExponent 6.

**The sky** (editor-built: `build_sky_materials.py`, run in the open editor; keyframes `EarthSky_Keys.csv`, preview
`52_EarthSky_Keyframes.png`, one column per key from Ground to Cruise, elevation -0.15 at the bottom to 1 at the top):
- `M_SkyGradient` (unlit, two-sided, Is Sky): e = |dot(normalize(WorldPosition - ObjectPositionWS), the object's +Z)|;
  sky = lerp(lerp(Horizon, Band, smoothstep(0, BandHeight, e)), Zenith, smoothstep(BandHeight, ZenithHeight, e));
  Emissive = sky x SkyStrength x EyeAdaptationInverse + T_Sky_Stars (UV x8 x4) x StarStrength (4) x StarAlpha.
  Parameters ZenithColour, BandColour, HorizonColour, BandHeight, ZenithHeight (Review 3 M2), StarAlpha,
  StarStrength, SkyStrength (1). The in-between colours in the CSV are gradient stops only: never on a mesh, a light
  or the UI.
  `MI_Sky_Field` (Ground key) on a sky dome round Gibby Field (Ground layer, real scale: past the hills, about 6 km);
  `MI_Sky_Space` (Swap key) replaces M_Starfield on PF_Starfield from R+12.75. Code drives a MID of each from the CSV,
  blending the colours in linear: Ground 0 s, Climb 10, Swap 12.75, Booster 14, Dusk 19, StarsOn 20, Space 24, Cruise
  34 (seconds from rotate). ZenithHeight per key: 1.0, 0.9, 0.9, 0.8, 0.6, 0.5, 0.42, 0.42. Booster (R+14) is blue sky
  over a Sunset Haze glow on the horizon (horizon #FFB4A2, band #B0D8EA, zenith #8ECAE6, BandHeight 0.18; Review 3
  M1). The zenith goes dark first (Dusk), the Sunset Haze band thins as BandHeight falls, the stars come in from R+20
  to R+24, and at R+24 Deep Space fills everything above ZenithHeight 0.42 (sine of the elevation: 25 degrees)
  over a thin violet and pink band.
- `M_PP_WhiteOut` (post process, before tonemapping) + `MI_PP_WhiteOut`: lerp(scene, WhiteColour (Starlight x 0.85) x
  EyeAdaptationInverse, WhiteAlpha x shell), shell = CustomStencil = 1 and SceneDepth >= CustomDepth - 10 cm. The cabin
  hides the shell, so it never whitens (the brief's rule; the plan's full-screen blend would). Needs Project Settings
  > Rendering > Custom Depth-Stencil Pass = Enabled with Stencil. Code runs WhiteAlpha 0 -> 0.85 -> 0 over R+12 to
  R+13.5 (never pure white, never black).

### Import and placement (editor-operator, in order)
1. Run `import_to_unreal.py --set EarthSky` (the usual way). It makes `M_Planet_Unlit`, `MI_Planet_Earth` and
   `MI_Planet_Clouds` and assigns them to SM_Origin_Earth and SM_Origin_CloudSea; everything else gets MI_Palette. Check that the report lists no collision on any of the 7 meshes.
2. Run `build_sky_materials.py` in the editor (`py "<repo>/Art/FirstPlayable/build_sky_materials.py"`) and read its
   `SKY MATERIALS` log: every `links ok` must be True (a False names the pair to wire by hand from the formulas above).
3. Turn on Custom Depth-Stencil Pass = Enabled with Stencil (Project Settings > Rendering > Postprocessing).
4. In Lvl_CargoRun's E2 field: a sphere (engine `Sphere`, scale 12000, so a 6 km radius: the engine Sphere is 100 cm across; also set the height fog FogCutoffDistance to 5,500 m or the fog darkens its lower band) with `MI_Sky_Field`, tagged
   `ShipExterior_Ground`, NoCollision, Cast Shadow off; check that no fog tints it (Gotchas: the fog and the starfield).
   Scatter the cloud deck: about 130 puffs between 1,200 and 1,600 m over the climb line (scale 1.2-3.6, random yaw),
   plus 6-10 at 1,500 m in view of the gate, tagged `ShipExterior_Ground`, NoCollision, Cast Shadow off.
5. Attach SM_Cloud_PunchShell to the ship exterior at (0, 0, 0), hidden, NoCollision, Cast Shadow off, Render
   CustomDepth on, Stencil 1. Put `MI_PP_WhiteOut` in a new unbound PostProcessVolume's blendables (weight 1,
   WhiteAlpha 0).
6. Place SM_Origin_Earth and SM_Origin_CloudSea as one actor (the cloud sea attached at 0, 0, 0), tagged
   `ShipExterior_Origin`, NoCollision, Movable, Cast Shadow off, hidden. physics-netcode wires the show/hide, the scale and the MIDs.
7. Test shot: set WhiteAlpha 0.85 by hand with the shell shown: the view through the windows is white, the cockpit is
   not. Screenshots of the field sky, the white-out and the Earth to art-director.

## Dome terminal T2: the art kit (built 20 Dec 2026; not imported yet, import `--set DomeTerminal`, all new)

Brief `Docs/Art/EarthLaunch_DomeTerminal_Brief.md` Part C, plan `Docs/DomeTerminal_Plan.md` (stage T2), layout =
editor-operator's T1 gray box (`Tools/Tests/dome/t1_place.py`: the dome centre moved to world (0, 3200, 35), so a
straight glass tube now runs from GATE 1 to it). Code: `build_dome.py` (section 27, exec'd after `build_earthsky.py`).
Rebuild and render `53_Dome_Assets.png` / `54_Dome_Layout.png` (+ `_Gray`): `blender -b --factory-startup --python
build_first_playable.py -- <out> --only Dome` (`DOME_NORENDER=1` skips them). The post-build prints every mesh's tris
against the budget, its UCX count, bounds and sockets in UE cm, the arch fit, the tube's end and the lounge cut. The
preview studio sits at Blender Y +20 km: the ship at the berth, the lounge, the gangway, the dome and the far model.

Two frames (UE = Blender (x, -y, z) x 100):
- **Dome frame** (`SM_Dome_Glass`, `_Ribs`, `_Cupola`, `_Floor`, `_Pane14`, `_InfoPylon`): pivot = the dome floor's
  centre, the hull frame's axes (+X toward GATE 1 and the ship). Place at world (0, 3200, 35), yaw -90.
- **Hull frame** (`SM_Gangway_Vault`, `_Tube`, `_Gate1`, `SM_Dock_Backboard`, `SM_Depot_FarModel`): pivot = the HF
  origin, like `SM_Depot_Berth`. Place at the ship exterior transform, world (0, -400, 35), yaw -90.
- Furniture and the arch kit go on sockets (+X = the way each faces, +Z up).

The geodesic: a 3-frequency icosphere cut at its second ring below the equator (105 triangles, 61 nodes, 15 on the
floor), the floor ring snapped flat, r 15 m, 12.75 m high, turned so a symmetric bottom triangle (base 6.16 m, 4.04
up the face, leaning out 3.9 degrees) faces GATE 1. The arches use the bottom triangles at 72 (Lounge, port), -72
(Cargo, starboard) and -144 (Concourse B); PANE 14 is the second-row triangle nearest azimuth 150 (port, far side).

- **Glass** `SM_Dome_Glass` (544 tris / 2,000): 98 panes, each two single-sided faces 12 mm apart, plus the GATE 1
  door group (3 triangles) as glass round the tube's mouth. One slot, M_Windshield_Glass (`GLASS`): glints by vertex
  alpha (import vertex colours Replace, the importer does it) and UV0 U 0.75 (panes U 0.25). Translucency sort
  priority 0. 98 UCX (one thin hull per pane; the door group has none, so the doorway is open).
- **Ribs** `SM_Dome_Ribs` (3,820 / 6,000): chrome 6-sided tubes r 7.5 cm on every edge (the two that cross the tube's
  mouth are cut back to it), slate nodes, slate infill round the three arch openings, ten drop rods to Z 7.6. Sockets
  `Lamp_1..10` at Z 760 (r 927-1,048). No collision.
- **Cupola** `SM_Dome_Cupola` (396 / 600): slate drum, the orange spire to Z 23 m, the Starlight starburst at Z 23.6
  (socket `Beacon`). `LAMPS`. No collision.
- **Floor** `SM_Dome_Floor` (668 / 1,500): 30 cm slab, top Z 0; terrazzo cream, the teal ring r 6-8.5 with 8 orange
  boomerangs, a slate rim. 1 UCX (the slab). Sockets: `Chair_1..10` (r 1,100, +X out to the view; azimuths 27, 45,
  99, 117, 153, 189, 243, 261, 315, 333), `Arch_Gate` (1473, 0, 0), `Arch_Lounge` (455, -1401, 0), `Arch_Cargo`
  (455, 1401, 0), `Arch_Concourse` (-1191, 866, 0) (+X into the dome, pitch 4 = the face's lean), `Look_Board` (450,
  0, 0) yaw 180, `Look_Pane14` (-728, -529, 0) yaw -144.
- **Info pylon** `SM_Dome_InfoPylon` (2,696 / 4,000): walnut plinth r 1.2, chrome column, the four-faced board 1.9 x
  1.9 x 0.7 at Z 2.35-3.05, four PA horns, the atom at Z 6.25. Each face: 3 rows x 26 Ink cards (6 cm pitch, 10 cm
  tall, 11 cm row pitch), and over them a Hull Cream header band (Z 2.885-3.035) with GOPHER SPACELINES in Ink 9.5 cm
  caps, so the board reads from GATE 1 at 15 m (art Review 6 option; the sockets did not move). **Flip board sockets** (for AFlipBoard): `Board_N` (95.4, 0,
  270) yaw 0, `Board_E` (0, 95.4, 270) yaw 90, `Board_S` (-95.4, 0, 270) yaw 180, `Board_W` (0, -95.4, 270) yaw -90:
  each on the card fronts at the middle row's centre, +X out of the face, +Z up. Per row: `Board_<F>_Row1..3` at Z
  281 / 270 / 259. These match AFlipBoard's defaults (RowCount 3, RowSpacingCm 11, FaceOutCm 0.6, 26 chars: the
  cards span 156 cm). Socket `Horn` (0, 0, 215) for ADomeHornSpeaker. 3 UCX (plinth hull, column, board box).
- **Egg chairs** `SM_Dome_EggChair_Orange` / `_Teal` (428 / 500): pivot on the floor under the stem, +X = the sitter's
  facing. Socket `Sit` (8, 0, 55). 2 UCX (seat block, the shell's back).
- **Sputnik lamp** `SM_Dome_SputnikLamp` (300 / 300): pivot = the hang point (the ribs' `Lamp_*` sockets), the globe
  1.15 m down (socket `Light`). `LAMPS`. No collision.
- **Arch kit** (all on the same `Arch_*` socket of `SM_Dome_Floor`): `SM_Dome_Arch` (200; the orange band, inner 3.8 m
  x 3.0 m, 2 UCX legs) on Lounge / Cargo / Concourse (GATE 1's doorway is the tube's mouth, no band);
  `SM_Dome_ArchSign_Gate` / `_Lounge` / `_Concourse` / `_Cargo` (253-322; no collision) on each;
  `SM_Dome_Shutter_OpeningSoon` (226) on Concourse, `SM_Dome_Shutter_Customs` (689, the crooked CLOSED stamp in
  Shuttle Orange: art Review 6 D1, red is danger only) on Cargo,
  `SM_Dome_ArchBack_Lounge` (498, the arrow back through GATE 1) on Lounge; each 1 UCX box over the opening. The brief's
  800 for arch + shutter: Customs is 889 (the stamp and notice text).
- **PANE 14** `SM_Dome_Pane14` (746; art Review 6 capped it at 800: the stars, planet and plaque text are geometry): dome frame, plywood
  painted night inside with a smiling planet, tape on the seams, the plaque PANE 14 ON BACKORDER / THANK YOU FOR YOUR
  PATIENCE; bare plywood and a tape X outside. 1 UCX.
- **Vault** `SM_Gangway_Vault` (1,516 / 2,500): glass semi-ellipse hw 4.10, 5.20 high, hoops at world Y -185 / 165 /
  465 / 605, slate mullions, the end wall at the far rail (glass between the vault and the tube's mouth). Port bay 1
  (over the lounge's archway and blade sign) has no glass below Z 3.68 HF (world 403): a slate apron down to the
  lounge roof's edge instead. Slots MI_Palette + glass (`GLASS_SLOTS`). Sort priority 1. 45 UCX (pane hulls).
- **Tube** `SM_Gangway_Tube` (1,551): glass semi-ellipse hw 2.40, 3.30 high from world Y 605 to the dome's door faces
  (Y 1705-1727; T1's TUBE_END 1714), hoops at 605 / 905 / 1205 / 1505, an orange gasket on the dome; the floor slab
  X -200..200, top Z 35 (world), from the rail to the dome floor's edge, a teal runner and chevrons, chrome handrails.
  Slots MI_Palette + glass. Sort priority 1. 49 UCX (pane hulls + the floor).
- **GATE 1** `SM_Gangway_Gate1` (502 / 800): the orange arch in the far rail (world Y 605), inner X -200..200, apex Z
  3.0 HF; the GATE 1 plate on top (Z 3.24-3.56 HF, both faces); a chrome threshold. 2 UCX legs.
- **DOCK backboard** `SM_Dock_Backboard` (68 / 50, over: a 12-sided disc and two struts): slate disc r 1.2, front face
  HF X -2.72 (world Y -128), centre Z 3.42 HF (the camera axis), struts to the gantry beam. Place it with
  `DK_Depot_Berth` (same transform, Destination layer). No collision.
- **Far model** `SM_Depot_FarModel` (3,280): the Googie saucer the dome stands on (rim r 15.6 under the floor slab,
  30 Signal Blue lit windows below the rim: exterior only), the stalk and the cream pod, the pier truss from the
  berth's stub, the chrome sign pylon on the starboard rim with GIBBY'S / ORBITAL DEPOT both ways. `LAMPS`. No
  collision. It replaces `SM_Depot_Station` (hide that one).

## F6e-3: the Gibby Jets (built 24 Dec 2026; not imported yet, import `--set F6e` with the editor closed)

Brief: `Docs/Art/Brief_F6e_GibbyJets.md`. Build: `blender -b --factory-startup --python build_first_playable.py -- <out> --only F6e`
(`F6E_NORENDER=1` skips the sheets). The backpack is `build_backpack()` / `gj_nozzles()` in `build_eva.py` (shared with the
locker suit, built stowed); the valve, the post-build checks and the sheets are in `build_f6e.py`.

| Asset | Tris (budget) | Notes |
| --- | --- | --- |
| SM_Suit_Backpack | 1769 (1800) | Same name, pivot and sockets TetherPoint, Beacon, Puff, Grab, Number. Two chrome bottles with Shuttle Orange fins, an orange cowl with a teal lip, the GIBBY JETS oval decal and the TETHERED USE ONLY plate, 8 chrome nozzle bells. Sockets Jet_Aft_L/R, Jet_Fwd_L/R, Jet_Up_L/R, Jet_Down_L/R at each bell's mouth, +X = where the gas leaves. L = the wearer's left = UE -Y. |
| SM_SuitLocker_Suit | 2789 | The locker suit carries the pack stowed: no shoulder outriggers or forward nozzles, so it fits its bay (X +-22.9 cm vs the bay's +-25.2). |
| SM_SuitLocker | 1236 | Only its bay halos change (they follow the pack outline). Same sockets. |
| SM_JetValve_Base | 880 (900) | Pivot = the plate's back centre on the wall, +Z out of the wall, +X down. Socket Knob at UE (0, -3, 9). Inside the Use box (X, Y +-13, Z -4..12). |
| SM_JetValve_Knob | 148 (150) | Pivot on its axis; turns about +Z. |

Sounds (Tools/Audio/synth_sfx.py, settings in Tools/Audio/import_sfx.py, imported by the same `--set F6e`): SFX_JetFwipLoop and
SFX_ValveHissLoop loop; SFX_JetFwipStart_01-03, SFX_JetSputter, SFX_JetCutOut, SFX_JetEmptyClick (2D), SFX_JetHoldOn,
SFX_JetHoldOff, SFX_JetLowBeep, SFX_ValveDialTick.

Niagara (NS_GibbyJet with User.Thin for the sputter, NS_GibbyJetCutOut): `fx_f6e_build.py` runs in the OPEN editor through
the NiagaraToolsets bridge (`python Tools/Tests/mcp_call.py script Art/FirstPlayable/fx_f6e_build.py`), like
`Tools/Tests/fx/f6_fx_build.py`. Niagara has no headless authoring API.

Sheets: `Renders/55_GibbyJets_Pack(_Gray).png` (the pack from behind, the side, 3/4 with the nozzle arrows, the decal; 10 m on Deep
Space and on a cream hull; the valve head-on and beside the CYCLE panel), `Renders/56_GibbyJets_FX(_Gray).png` (mock puffs:
forward, strafe right, up, sputter, cut-out, strafe side-on).

Review 1 (24 Dec 2026, imported headless with `--set F6eR1`): J4 Jet_Fwd_L/R aimed 30 deg out and 10 deg down (UE rot
P -10, Y -+30; loc (0.2, -+29.7, 16.0)); J5 the TETHERED USE ONLY plate 16 x 3.6 with the stencil at cap 1.8, bold, condensed
x0.5 across to fit one line; the valve's JET TOP-UP plaque 2 mm proud of the hazard border (top Z 2.2), letters at Z 2.3.
fx_f6e_build.py carries the J1-J3 values, `User.LifeScale` (float, 1: multiplies every life) and kick(), which rewrites one
HLSL input per emitter after the stack is built so the compile is not stale.

## Stage 17 V5: vitals and death look (built 25 Dec 2026; import `--set Vitals`, all new)

Brief: `Docs/Art/Brief_Stage17V5_Vitals.md`. Build: `blender -b --factory-startup --python build_first_playable.py -- <out> --only Vitals`
(`VITALS_NORENDER=1` skips the sheet `Renders/57_Vitals(_Gray).png`). Script: `build_vitals.py`.

| Asset | Tris (budget) | Notes |
| --- | --- | --- |
| SM_Body_Halo | 240 (240) | Flat torus r 14 x 1.6, Starlight_Glow on MI_Palette_Sign (SIGN_FACES). Pivot = ring centre, +Z up |
| SM_FX_DizzyStar | 16 (40) | Four-point Starlight star 7 cm, lit. Faces +-X. Particle mesh of NS_DizzyStars |
| SM_Float_Hood_Crew | 550 (700) | Clear bag on the glass slot (GLASS_SLOTS), ECONOMY - ONE SIZE band, drawstring, orange twist-tie. Pivot as SM_Float_Bubble |
| SM_AirCanister | 864 (900) | Chrome siphon, +X along the bottle to the nozzle, +Z = lever side, pivot = centre of mass. Sockets Grip, Nozzle, Tag. UCX: one capsule hull r 6.5 x 50 |
| SM_AirCanister_EmptyTag | 128 (60) | Over: EMPTY on both faces (the tag swings). Pivot = the string top, hangs -Z, faces +-Y |
| SM_SpareAirRack | 951 (1000) | Pivot = the wall contact at the back centre; the plate stands off the r 200 hold wall by the sagitta (3.3 cm). Sockets Bay_0, Bay_1 (+ aliases Home_CanisterL, Home_CanisterR): +X up, +Z out of the wall = the canister's own frame. One UCX box |

The toe tag (Could) is not built. NS_DizzyStars: `fx_vitals_build.py`, run in the open editor by editor-operator (Niagara
has no headless authoring API). HUD textures: `Art/UI/HUD/build_vitals_hud.py` (Pillow) and `Art/UI/HUD/import_vitals_hud.py`
(headless) into `/Game/UI/HUD`; review sheet `Renders/58_Vitals_HUD(_Gray).png`.

## Reward loop R2: the Hangar and Wish Book look (built 25 Dec 2026; import `--set RewardR2`, all new)

Brief: `Docs/Art/RewardLoop_Brief.md` sections 1-6. Build: `blender -b --factory-startup --python build_first_playable.py -- <out> --only RewardR2`
(`R2_NORENDER=1` skips the sheet `Renders/60_RewardR2(_Gray).png`). Script: `build_reward_r2.py`.

| Asset | Tris (budget) | Pivot, sockets, notes |
| --- | --- | --- |
| SM_WishBook_Lectern | 1098 (1200) | Floor at the front centre, +X toward the reader. Sockets Book (on the 15 deg top), Use. UCX: 2 boxes. Placard text 2 mm proud of the closed board; a cream G coin on its back (Review 1 W3) |
| SM_WishBook_Book | 172 (600) | Cover underside centre, +X toward the reader. Hi-Vis ribbon on the reader's left page, hangs 12 cm over the front |
| SM_WishBook_Tube | 558 (900) | Same pivot as the lectern. Glass slot (GLASS_SLOTS) 1.55-1.95 m; top at 4.9 m (the canopy is 4.75 m at the board). Sockets CapsulePath_0..17 (+X along the travel) |
| SM_WishBook_Capsule | 104 (160) | Centre, +X along the axis |
| SM_GateLever_Post | 684 (700) | Floor centre, +X toward the puller. Sockets Pivot (hinge, axis = Y), Lamp. UCX: 3 boxes |
| SM_GateLever_Handle | 140 (300) | The hinge, shaft +Z. Rest = pitch +35 (away from the puller), pulled = -35 |
| SM_GateLever_Lamp_On | 36 (40) | Go Green on MI_Palette_Lamp (LAMPS), at socket Lamp while the gate is open |
| SM_GateShutter | 184 (400) | Floor centre of the opening, +X toward the deck: roller box with the G badge, guide channels. Sockets Slat_00..19, Sign. UCX: 3 boxes |
| SM_GateShutter_Slat / _SlatPatch | 20 / 44 | One 300 x 12.5 slat (19 of them) and the Panel Slate taped one (slat 07; tape 8 cm wide, 4 mm proud). Width runs along Y |
| SM_GateShutter_Sign | 558 (200) | Over: the 43-letter second line is baked text. Back centre, +X out; attach to slat 10 |
| SM_Decor_LavaLamp | 240 (700) | Shelf back centre at its underside, +X out of the wall. Sockets Blob_0..2 (centres 5 mm inside the bottle: blob motion offset = r(z) - 0.5 cm, scale 0.8-1.0), Sign |
| SM_Decor_LavaBlob | 36 (40) | ShuttleOrange_Glow on MI_Palette_Sign (SIGN_FACES) |
| SM_Decor_Bobblehead_Body | 553 (500) | Base bottom centre, +X toward the pilot. Sockets Head (the spring top), Sign (the mitten's thumb tip). GIBBY on a cream slab 2 mm proud of the puck. The right arm waves an open mitten (flat palm turned 30 deg toward the pilot, thumb out), never a fist with one raised digit |
| SM_Decor_Bobblehead_Head | 494 (300) | Over: Review 1 W2 asked for a 16 x 12 smooth ball. The neck point; the G badge is a coin r 2.4, 2 mm proud of the cut face, no swoosh. Swap for the real Gibby head later |
| SM_FitOut_Sign | 330 (150) | Over: four lines of baked text. The hang point, hangs -Z, +X front |

The whole set as placed (19 slats, 3 blobs) is 5,683 tris (the brief allowed about 7,200). The preview studio sits at Blender Y 1 km
(it was 43 km, where float32 broke small detail in the renders; see Gotchas). NS_FitOutPuff:
`fx_reward_r2_build.py`, which editor-operator runs in the open editor. Panel textures: `Art/UI/WishBook/build_wishbook_ui.py`
(Pillow, 13 textures incl. `T_WB_PriceFlash_Grey`, `T_WB_BankTag`, `T_WB_BankTag_Debt` from Review 1) and
`Art/UI/WishBook/import_wishbook_ui.py` (headless) into `/Game/UI/WishBook`; review sheet
`Renders/59_WishBook_UI(_Gray).png`. DT_Catalogue: `Tools/Data/import_catalogue.py` (needs the C++ row struct).

## Import notes (re-run `import_to_unreal.py` in the editor after rebuilding)

**Socket scale:** the FBX files are in metres (`UnitScaleFactor` 100, every node's scale 1). `convert_scene_unit`
scales the mesh root x100 to reach centimetres, and the legacy importer copies that inherited 100 into every socket's
relative scale. `fix_sockets` resets each socket to scale 1 on every run (the report lists `scale 100->1`), so a
re-import no longer brings it back. An export-side fix would be to write centimetres with the scale baked into the
data (`apply_scale_options='FBX_SCALE_NONE'` plus `bake_space_transform=True`, so `UnitScaleFactor` is 1 and the
importer has nothing to convert), but that rewrites every FBX through Blender's experimental "Apply Transform" path and
needs a full re-export and re-import check first, so the export is left as it is.

**Lamp materials:** slot 0 of `SM_FlightDeck_AutoCap_On`, `SM_FlightDeck_OffCourseLamp_On`,
`SM_Cabin_Seat_CallLampOn` and `SM_Ctrl_Button_Cap_Green` (F3 round 3) gets `MI_Palette_Lamp`; `SM_Cabin_SeatBeltSign_FaceOn` gets `MI_Palette_Sign`. Only a
full or `--set FlightDeck` run (re)builds `MI_Palette_Lamp`; a `--set PassengerMoods` run loads it and falls back to
`MI_Palette` if it does not exist yet.

Import just the asteroid field set (22 meshes plus the console and throttle lever, the palette and radar
textures, `RimLight`, `MI_Palette_Rock`; `M_RadarScope` must be built by hand first). It writes
`import_report_AsteroidField.txt`:

```
py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set AsteroidField
```

Import just the damage zones set (38 meshes; lamps on `MI_Palette_Lamp`; turns on "Used with Niagara Mesh
Particles" on `M_Toon_Master` if it is off). It writes `import_report_DamageZones.txt`:

```
py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set DamageZones
```

Import just the flight deck set (21 meshes; also re-imports the two palette textures for cell 22, adds the
`ExposureCompensate` switch to `M_Toon_Master` if it is missing without touching the rest of its graph, and builds
`MI_Palette_Lamp` and `M_Windshield_Glass`). It writes `import_report_FlightDeck.txt`:

```
py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set FlightDeck
```

Import just the passenger moods set (7 meshes and the 8 icon textures into `Textures/Icons/`: sRGB on,
UserInterface2D (RGBA), mips SimpleAverage, never stream, filter default). It only loads the stage 7 materials and
`MI_Palette`, so it changes nothing that already exists; it writes `import_report_PassengerMoods.txt`:

```
py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set PassengerMoods
```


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
