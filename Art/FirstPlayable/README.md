# First-playable placeholder kit (cargo run)

**Status: placeholders, imported into Unreal under `/Game/Art/FirstPlayable/` (15 Dec 2026).** Built headless in Blender 5.2 from `build_first_playable.py`
against `Docs/ArtStyle.md`. Covers what the first playable cargo run needs: crates, the cargo hold, Gibby's Orbital
Depot dock, the fuel hose and the cockpit controls. Previews are in `Renders/`.

Rebuild everything (FBX, textures, .blend, renders) in about a minute:

```
"C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup --python Art/FirstPlayable/build_first_playable.py -- Art/FirstPlayable
```

Add `--only PassengerBoarding` (or `--only PassengerMoods`, `--only FlightDeck`) after the folder to export FBX and render previews for that section only (the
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
| SM_FlightDeck_AutoCap_Off / _On | Soft square cap 9 x 9 x 4 with an AUTO legend 2 mm proud. Off: Panel Slate cap, Hull Cream legend (dark off, Review 1). On: Go Green glow (`MI_Palette_Lamp`), Ink legend | Same pivot as the base; sinks along local -Z: press 1.5 cm, engaged latched at 1.0 cm | 157 each (300) | none |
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
its swatch's hue at any exposure). `SM_FlightDeck_WindshieldGlass` uses `M_Windshield_Glass` (translucent, Surface
ForwardShading, Starlight, opacity lerp(0.06, 0.30, vertex alpha), roughness 0.2, specular 0.5, no refraction). Everything
else uses `MI_Palette`. In the Blender previews the lamps render at 1.0x glow and the glass with the same opacity rule.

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

## Import notes (re-run `import_to_unreal.py` in the editor after rebuilding)

**Socket scale:** the FBX files are in metres (`UnitScaleFactor` 100, every node's scale 1). `convert_scene_unit`
scales the mesh root x100 to reach centimetres, and the legacy importer copies that inherited 100 into every socket's
relative scale. `fix_sockets` resets each socket to scale 1 on every run (the report lists `scale 100->1`), so a
re-import no longer brings it back. An export-side fix would be to write centimetres with the scale baked into the
data (`apply_scale_options='FBX_SCALE_NONE'` plus `bake_space_transform=True`, so `UnitScaleFactor` is 1 and the
importer has nothing to convert), but that rewrites every FBX through Blender's experimental "Apply Transform" path and
needs a full re-export and re-import check first, so the export is left as it is.

**Lamp materials:** slot 0 of `SM_FlightDeck_AutoCap_On`, `SM_FlightDeck_OffCourseLamp_On` and
`SM_Cabin_Seat_CallLampOn` gets `MI_Palette_Lamp`; `SM_Cabin_SeatBeltSign_FaceOn` gets `MI_Palette_Sign`. Only a
full or `--set FlightDeck` run (re)builds `MI_Palette_Lamp`; a `--set PassengerMoods` run loads it and falls back to
`MI_Palette` if it does not exist yet.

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
