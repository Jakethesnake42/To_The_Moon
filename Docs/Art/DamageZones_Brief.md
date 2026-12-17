# Art brief: damage zones and the Hull Status Board (milestone 4F, stage F3)

> **Ship layout redesign (17 Dec 2026):** parts of this brief are superseded by `Docs/Art/ShipLayout_Brief.md` (stages L1-L3: the 26 m symmetrical ship, one rear door, the hold as the airlock, the two-seat cockpit). Each affected section starts with a **Superseded** note; where the two disagree, ShipLayout_Brief wins. Built meshes not named in a note are unchanged.

**For:** pipeline-artist. **From:** art-director, 16 Dec 2026. **Status:** built and imported; in-engine review round 2
on 16 Dec 2026: seven fixes before the F3 PR (see "Review", "F3 round 2" at the end).
**Spec:** `Docs/ShipFlightDamage_Plan.md` section 3 (visible damage), sections 5-6 (what the repairs will touch), stage
F3 and "Content needed".
**Style:** `Docs/ArtStyle.md` ("Damage and repair", "Material and shader rules", "Emissive lamps keep their hue",
"Gibby placeholder", "Brand and voice in the art"). **Kit conventions:** `Docs/Art/PassengerBoarding_Brief.md` "How to
build it" and `Docs/Art/FlightDeck_Brief.md` (one slot `MI_Palette`, roughness comes with the swatch, Blender metres +Z
up, sibling meshes for states, `Asset.socket`, `bm_text` with `res=3` for short lines, `badge`, UCX via `Asset.col()`,
manifold boolean operands). Only differences are written below.
**Golden assets to compare against:** `SM_Hold_Segment` (the wall these panels sit on: same Hull Cream, slate ribs,
chrome porthole), `SM_FlightDeck_DialFace_Speed` (the hull dial is its sibling), `SM_FlightDeck_AutoCap_On` and
`SM_FlightDeck_OffCourseLamp_On` (lamp look and `MI_Palette_Lamp`), `SM_FlightDeck_DockReticle` (geometry painted on
the glass), `SM_FlightDeck_BlankPlate` (the taped-card joke style).

**The rule for everything here: mesh swaps plus mesh decals, never deformation.** Each damage state is a sibling mesh
with the same pivot; gameplay-coder shows one and hides the rest from the zone's replicated state. "Decals" in this
brief are thin palette meshes 2 mm proud of a surface (like the docking reticle), not projected decals. Effects are
Niagara systems built from tiny low-poly palette meshes, not sprites. Same result on every machine, nothing new in the
material list except one usage flag.

## What F3 needs, at a glance

| Zone (code id) | Inside, by state | Where it sits (both test levels) |
| --- | --- | --- |
| Nose (`Nose`) | Windshield: cracked, shattered, patched; junk overlay | The existing windshield (`FD_NoseBulkhead`, socket `Glass`) |
| Cabin port (`CabinPort`) | Wall panel: intact, dented, holed, patched, riveted; dado vent (fire) | Port wall, bay centre y -1100 |
| Cabin starboard (`CabinStarboard`) | Same set, mirrored by rotation | Starboard wall, bay centre y -1100 |
| Cargo hold (`Hold`) | Wall panel set; popped tie-down (cargo level) | Port wall, bay centre y -700; tie-down L1 |
| Engine bay (`EngineBay`) | Service panel with a junction box: closed, ajar and sparking, burst; fire at its vent | Aft bulkhead, inside face, starboard of the cargo door |
| Thrusters (`ThrusterPort`, `ThrusterStarboard`) | Board lamp only (the plan: "warning lamp only") | - |
| Antenna mast (`Antenna`) | Board lamp only in F3 (F4 adds the radar static) | - |
| All | Hull Status Board lamp; hull dial on the console | `HullBoard` socket on the nose wall; `Slot_HullDial` on the console |

The zone ids are a proposal for gameplay-coder's enum. If the code names them differently, keep this order and rename
the board sockets to match. Port is the pilot's left.

## The level layout these sit in

> **Superseded (ship layout, 17 Dec 2026):** the zone positions are replaced by ShipLayout_Brief section 10 (Hold port bay 1,100, CabinPort port bay 1,500, CabinStarboard starboard bay 1,700, wall panels 10 cm higher) and the placement map in its section 13.

Both `Lvl_CargoRun` and `Lvl_PassengerRun` (measured from `Tools/Tests/preflight/pf_build_level.py`,
`Tools/Tests/passengers/px_build_level.py` and `Tools/Tests/flight/f1_place.py`):
- The ship's axis is world Y. **Aft** = the cargo door bulkhead, inner face y -415, outer face y -400. **Nose** = the
  flight deck nose wall, cabin face y -1600. Floor z 35. Inner walls x -200 (**port**) and x +200 (**starboard**).
- Three `SM_Hold_Segment` tiles: slate ribs every 2 m (y -400, -600, ... -1600), a porthole in the middle of every bay
  (y -500, -700, -900, -1100, -1300, -1500), porthole centre 1.10 m above the floor, ring top at 1.375 m.
- The wall profile (`hold_path()` in the build script): straight to 1.40 m, then a 12-facet half circle of radius 2.0 m
  (15 deg per facet) to the 3.40 m crown. Ribs stand 12 cm proud of the wall.
- Flight deck: y -1360 to -1600 (bay -1500). Cabin seats (passenger level): rows at y -950, -1050, -1150, x +-100.
  LUGGAGE rack x 25-175, y -500 to -700 (passenger level). Tie-downs (cargo level): x +-80 at y -650, -950, -1250.
  Wall items already placed: cargo level Check_Straps (-199, -950, 150), Check_Cart (199, -1180, 150), CartBay
  (199, -1235, 150); passenger level Check_SeatBelts (-199, -1250, 150). Door buttons, latch and door check are on the
  aft bulkhead's port side (x -122 to -170); the fuel port is outside at x +120.

Placement (editor-operator; world, cm, floor z 35). One pivot per bay: every mesh of a wall zone shares it.

| Zone | Level | Pivot | Faces | Clear of |
| --- | --- | --- | --- | --- |
| CabinPort | both | (-200, -1100, 35) | into the ship (+X) | the seat belt check button (bay -1300), seats 1A-2A |
| CabinStarboard | both | (+200, -1100, 35) | into the ship (-X) | Check_Cart at 1.15 m sits below the panel and beside the porthole: fine |
| Hold | both | (-200, -700, 35) | into the ship (+X) | Check_Straps (bay -900), the cart (floor) |
| Hold popped tie-down | cargo only | tie-down L1 (-80, -650, 35) | rail along Y | - |
| EngineBay | both | aft bulkhead inner face, (+150, -415, 35) | toward the nose (-Y) | the door frame ends at x +105; the rack (passenger level) starts at y -500. Placed here 17 Dec 2026; the `ReadyButton` that sat on this spot moved to the starboard hull wall (+200, -445, 145) yaw -90 |
| Nose | both | `FD_NoseBulkhead` socket `Glass` | deck axes | the reticle (F7) in the middle 60 cm |
| Board | both | `FD_NoseBulkhead` socket `HullBoard` | toward the cabin, tilted 15 deg down | - |
| Hull dial | both | console socket `Slot_HullDial` (replaces the blank plate) | panel frame | - |

Check with a top-down and a cabin-eye screenshot; move a pivot along Y to the next bay centre if something already
placed is in the way, never between bays. When the two levels merge (mixed runs, milestone 5) the zones move with the
cabin and hold; every zone piece fits any bay.

## Assets and budgets

| # | Asset | Kind | Budget (tris) |
| --- | --- | --- | --- |
| 1 | `SM_HullBoard` | static board, 8 lamp sockets | 2,000 |
| 2 | `SM_HullBoard_Lens_Off`, `_Ok`, `_Dent`, `_Patch`, `_Hole`, `_Fire` | six-state lens set, one per lamp socket | 120 each |
| 3 | `SM_FlightDeck_DialFace_Hull` | dial face, shares `SM_FlightDeck_DialNeedle` | 700 |
| 4 | `SM_Zone_WallPanel_Intact`, `_Dented`, `_Holed`, `_Patched`, `_Riveted` | five-state wall panel | 400 / 800 / 1,000 / 1,100 / 1,300 |
| 5 | `SM_Zone_DadoVent` | cabin bays only, the fire source | 250 |
| 6 | `SM_Zone_TieDown_Popped` | overlay on one floor tie-down | 400 |
| 7 | `SM_Zone_EngineBayPanel` | static service panel | 1,200 |
| 8 | `SM_Zone_JunctionBox_Body`, `_Door`, `_Fuse` | body + moving door + moving fuse | 900 / 250 / 150 |
| 9 | `SM_Zone_Windshield_Cracked`, `_Shattered`, `_Patched` | glass overlays | 300 / 800 / 700 |
| 10 | `SM_Zone_Junk_Tray`, `_Tape`, `_Foil` | junk on the outer face of the glass | 400 / 300 / 300 |
| 11 | `SM_Decal_Scorch_Wall`, `SM_Decal_Scorch_Floor` | mesh decals | 100 each |
| 12 | `SM_FX_Spark`, `SM_FX_Spark_Orange`, `SM_FX_Flame_Red`, `_Orange`, `_Core`, `SM_FX_Puff`, `SM_FX_Puff_Light`, `SM_FX_Streak`, `SM_FX_Streak_Ink`, `SM_FX_Shard` | Niagara mesh-particle shapes | 8-40 each |
| 13 | `NS_Sparks`, `NS_Fire_Small`, `NS_SmokeWisp`, `NS_Hiss`; Should: `NS_HitBurst` | Niagara systems | see Effects |

Whole F3 set as placed (every sibling of every zone, the board with all six lenses on all eight lamps) stays under
**25,000 tris**; only one sibling per zone draws at a time, so the drawn cost is under 9,000.
Curves: 16 segments on lamp bezels and the dial, 12 on screws, rivets, fuses and cables. Intact parts get the kit's
smooth bevels. **Damage geometry is the exception:** torn and dented metal, cracks and flames are hard-edged, flat-shaded
and spiky (spiky = danger, `Docs/ArtStyle.md` "Damage and repair").

Meshes go in a new section **"9. DAMAGE ZONES"** (`SECTION = 'DamageZones'`, `--only DamageZones`) of
`Art/FirstPlayable/build_first_playable.py`, and an import set `--set DamageZones` in `import_to_unreal.py`.

## Swatches (script key = ArtStyle name)

`HullCream`, `PanelSlate`, `ShuttleOrange`, `CabinTeal`, `Ink`, `ChromeTrim`, `WalnutVeneer`, `Regolith` (tape, the board
outline), `StationPanel` (light smoke, hiss dust), `DeepSpaceGlass` (the view through a hole), `Starlight` (cracks, stars,
whoosh lines). Reserved, meaning only: `HiVisYellow` (the junction box latch and fuse tab: "use this"), `GoGreen` /
`GoGreen_Glow` (lamp: intact), `HazardRed` / `HazardRed_Glow` (lamp: hole or fire, flames, the danger sticker), hazard
stripe (the hot vent's frame). Lamp and flame glows: `ShuttleOrange_Glow` (lamp: dented or patched; flames),
`Starlight_Glow` (sparks, flame cores). `ShuttleOrange_Glow` (cell 21) gets a written role in ArtStyle with this brief.
**One new cell (round 2):** `GoGreen_Lamp` (cell 23, `#1DB07A`), the lit Go Green lens on `MI_Palette_Lamp` (`GoGreen_Glow`
read pale cyan there; see ArtStyle "Emissive lamps keep their hue"). Not used: Signal Blue (nothing here is an objective), Hi-Vis on anything that is not a handle.

Roughness comes with the swatch. Every lit part (`_Glow`) uses **`MI_Palette_Lamp`** (exposure-compensated, see the
Gotchas on emissive: at the cabin's EV100 -4 plain `MI_Palette` glows clip to white).

## 1. The Hull Status Board: `SM_HullBoard`

> **Superseded (ship layout, 17 Dec 2026):** the housing, bezel, face, legend, lenses and card stand. The ship drawing and the lamp sockets are redrawn for the new ship (pointed nose, aft delta wings, pods under them), and the board hangs on `SM_HullBoard_RoofMount` behind the windshield's top (ShipLayout_Brief section 9). The nose wall socket goes with the retired nose bulkhead.

**Purpose:** the plan's "monitor above the windshield": where is the damage, how bad, what to do first. Read at a glance
by the pilot (1.75 m away, a 20 deg look up) and from the cabin (5-6 m), mid-chaos, in colour and in grey.
**Style:** a 1960s light-up mimic board, the kind on a power-station wall: a chrome-bezelled "TV screen" box, a dark face,
a ship drawn as a thin line, one jewel lamp per zone sitting on the drawing. Bulbs, not a screen: no CRT, no glow on the
drawing, no hologram.
**Mount:** `FD_NoseBulkhead` socket `HullBoard`: +Z out toward the cabin (tilted 15 deg down), +X up the board, +Y = the
pilot's left (the FlightDeck panel frame). **Pivot:** back centre (on the slate mount plate). **Size:** 120 W (Y) x 35 H
(X) x 7 D (Z). The mount plate behind it is 124 x 39, so 2 cm of slate shows all round.

Face coordinates below are **(u, v) in cm from the face centre, u to the pilot's right, v up** (local +X = v, local +Y =
-u). The face (inside the bezel) spans u +-57, v +-15.

| Part | Build | Swatch |
| --- | --- | --- |
| Housing | Rounded box 120 x 35 x 7, corner r 6, bevel 1.5 | `PanelSlate` |
| Bezel | Rounded-rectangle ring 2.5 wide round the face, 1 cm proud, bevel 0.6 | `ChromeTrim` |
| Face | 115 x 30, recessed 0.5 behind the bezel | `Ink` (darkest value, so lit lamps are the brightest thing) |
| Ship outline | Line 0.6 wide, 2 mm proud, no bevel. See the drawing below | `Regolith` (mid-light: under the lamps in value, over the face) |
| Header (left) | Badge r 3.5 at (-47.5, +8.5); **HULL** at (-47.5, +1) and **STATUS** at (-47.5, -5), cap 3.2, centred | badge swatches; text `HullCream` |
| Legend (right) | Five rows at v +11, +5.5, 0, -5.5, -11: a flat painted symbol 2.6 across at u +43 (the lens shapes below, plain swatches, **no glow, no bezel**, flush), a word at u +46.5, cap 1.8, left-aligned: **OK, DENT, PATCH, HOLE, FIRE**. Beside HOLE and FIRE, three short `Regolith` ticks (a "blinks" mark) | `GoGreen`, `ShuttleOrange`, `HazardRed`, `Ink`; words `Regolith` |
| Lamp seats | At each zone point: a `ChromeTrim` ring r 2.9 outer, 2.4 inner, 0.6 proud, 16 segs, on a `PanelSlate` disc | as stated |
| **Reality** | On the bezel's lower right corner, outside the face, a `HullCream` card 16 x 5 with two `Regolith` tape tabs, baked Ink (cap 1.4): **"PASSENGERS CAN SEE THIS"** / **"KEEP SMILING"** | as stated |

**The ship drawing** (plan view, **nose up**, port on the pilot's left; it must match the F6 exterior, see "Outer hull"):
- Fuselage: a bullet shape u +-7.5, from a flat tail at v -13.8 to a round nose (half circle r 7.5 from v +6.9, tip v +14.4).
- Delta wings: leading edge from (+-7.5, +3) to (+-34, -5), tip edge to (+-34, -10), trailing edge back to (+-7.5, -9).
- Thruster pods: rounded rectangles 6 x 11, corner r 2.5, centred (+-34, -7.5) on the wingtips.
- Tail fin seen from above: a line on the centre from v -6 to v -13.8.
- Antenna mast: a line from (+5, +8) to (+15, +10.5) and a dish arc (r 3.6, 120 deg, open to the right) round the lamp.

**Lamp sockets** (`Zone_<Id>`, at the lens seat face, +Z out, +X up), with the spacing checked (no two lenses closer than
7.8 cm centre to centre):

| Socket | (u, v) | Why there |
| --- | --- | --- |
| `Zone_Nose` | (0, +11.4) | in the nose |
| `Zone_CabinPort` | (-6.5, +3.8) | on the port wall line, front half |
| `Zone_CabinStarboard` | (+6.5, +3.8) | on the starboard wall line |
| `Zone_Hold` | (0, -3.6) | middle of the back half |
| `Zone_EngineBay` | (0, -11.4) | the tail |
| `Zone_ThrusterPort` | (-34, -7.5) | port wingtip pod |
| `Zone_ThrusterStarboard` | (+34, -7.5) | starboard wingtip pod |
| `Zone_Antenna` | (+17, +10.5) | on the mast's dish |

The lamps on the cabin wall lines and the pods cross the outline; the lamp draws on top. That is the read: "the light is
on the wall".

**Collision:** one UCX box round the housing (a thrown cup bounces off it instead of vanishing into the wall).

### `SM_HullBoard_Lens_*` (the lamp states)

Six sibling meshes, pivot = the lens seat centre (socket `Zone_<Id>`), 1.0 thick, bevel 0.3, sitting **in front of** the
chrome seat (a triangle's corners overhang the ring; that is fine). One set of six on each of the eight sockets; code
shows one.

| Mesh | Shape (on the face) | Lit? | Swatch | Means |
| --- | --- | --- | --- | --- |
| `_Off` | Circle r 2.2 | no | `Ink` (was `PanelSlate`; changed in review: lit Hazard Red and Panel Slate are the same grey) | Board unpowered, or the dark half of a blink |
| `_Ok` | Circle r 2.2 | yes | `GoGreen_Lamp` (was `GoGreen_Glow`; changed in round 2: it read pale cyan) | Intact, or Fixed |
| `_Dent` | Circle r 2.2 with a round bite (r 1.0, centre at 45 deg up-right on the rim) | yes | `ShuttleOrange_Glow` | Dented (and Dented for parts) |
| `_Patch` | Circle r 2.2 with an `Ink` tape cross (two bars 3.6 x 0.6 at +-45 deg) 2 mm proud | lens yes, cross no | `ShuttleOrange_Glow`, `Ink` | Patched inside: holding, needs the outside rivet |
| `_Hole` | Up-pointing triangle, side 5.4, corners r 0.4, with an `Ink` "!" (cap 2.4) 2 mm proud | lens yes, mark no | `HazardRed_Glow`, `Ink` | Holed, or Broken (parts) |
| `_Fire` | Same triangle with an `Ink` flame (a three-tongue teardrop, 2.8 tall) 2 mm proud | lens yes, mark no | `HazardRed_Glow`, `Ink` | On fire (overrides the zone's other state) |

**How it reads without colour:**
- **Steady means holding, blinking means act now.** `_Ok`, `_Dent`, `_Patch` are steady. `_Hole` pulses slowly: **1 Hz,
  0.7 s on (`_Hole`) / 0.3 s off (`_Off`)**. `_Fire` flashes: **2.5 Hz, 0.2 s on (`_Fire`) / 0.2 s off (`_Off`)**. Both under
  3 Hz (photosensitivity). Blink on each machine from its own clock; it does not need to be in sync.
- **Shape:** circle = holding (Go Green's circle), bitten circle = dented, taped circle = patched, triangle = danger
  (Hazard Red's triangle, flashing).
- **Value:** every lit lens is brighter than the Ink face; `_Off` (Ink, the same value as the face: a dead bulb in its
  chrome ring) is darker than any lit lens (the ArtStyle lamp rule). Red is the darkest lit hue in grey, which is why both red states blink and the triangle is the biggest shape.
- Legend marks are never emissive (the FlightDeck lamp rule: Ink on a lit face is a separate proud face).

Lens state from the zone state (gameplay-coder): Intact or Fixed `_Ok`; Dented `_Dent`; Holed or Broken `_Hole` (pulse);
Patched `_Patch`; On fire `_Fire` (flash) on top of anything; board off `_Off`.

## 2. Hull dial: `SM_FlightDeck_DialFace_Hull`

> **Superseded (ship layout, 17 Dec 2026):** the icon is redrawn from the new board outline (ShipLayout_Brief section 9). Nothing else changes.

The third face of the speed and fuel family (`Docs/Art/FlightDeck_Brief.md` section 7): same chrome bezel r 11.5 x 4, cream
face r 9.8, 12 o'clock = local +X, socket `Needle` at (0, 0, 5) for the shared `SM_FlightDeck_DialNeedle`, needle
`angle = 135 - 270 x value` (value = hull integrity 0-1; 1 = intact). Mounts on console socket `Slot_HullDial`
(r 13 recess); editor-operator removes the `SM_FlightDeck_BlankPlate` there (the radar slot keeps its plate until F4).

| Band (share of the sweep) | Paired shape | Legend (baked Ink) | Icon (Ink, 2.5 tall, above the hub) |
| --- | --- | --- | --- |
| `HazardRed` 0-25% | Ink triangle at the band | **HULL** under the hub, cap 1.6; **TOW** at the empty end, cap 1.8 (where the fuel dial has E); nothing at the full end | The board's ship outline, solid, nose up |
| `GoGreen` 85-100% | Ink dot at the band | | |

Nine Ink ticks, no numbers, no Hi-Vis band. "TOW" is information (zero hull = the Gopher Recovery Tug) that happens to be
funny; it is not a new gag.

## 3. Wall zone panel: `SM_Zone_WallPanel_*` (cabin port, cabin starboard, hold)

> **Superseded (ship layout, 17 Dec 2026):** meshes kept; their pivots move to the new bays at Z 10 (the straight wall rises to 150); the dado vent stays at Z 0.

**Purpose:** where a hit shows, where air leaks, where the crew patches. The same five meshes serve all three wall zones.
**Style:** a 60s riveted "hull access panel": a flat rounded-rectangle plate bolted across the curve of the hold wall,
above the porthole. Intact, it looks like ordinary panelling (round screws, slate edge). Damaged, the same outline
bulges, tears and gets patched, so players learn "that panel is where it breaks".

**Frame and pivot** (all five, plus `SM_Zone_DadoVent`): pivot at floor level on the wall's inner face line, at the bay
centre (the porthole's Y). **+X along the ship, +Y into the cabin, +Z up** (Blender). In UE the Y flip makes local -Y point
into the cabin: editor-operator yaws the port panel so it faces +X world and the starboard one so it faces -X world (the
same mesh turned 180 deg). The details that are not symmetric (the label corner) simply swap ends; that is fine.

**Geometry (cm, wall frame):** the wall is straight to z 140, then facets of the radius-200 arc whose centre is at (y 200,
z 140): facet ends at (y 0, z 140), (6.8, 191.8), (26.8, 240). The panel is **flat** and runs along the chord from
(0, 140) to (26.8, 240): 15 deg back from vertical, front face 2.5 in front of the chord, so it faces the cabin and tips
15 deg down toward the crew. Behind the chord the wall bulges out up to 6.9 cm: close it with two end cheeks that follow
the wall facets (no gap visible from the side). **Size: 180 along the ship (x +-90; ribs at x +-92.5) x 103.5 up the
slope.** Its bottom edge sits at z 140, 2.5 cm above the porthole ring's top; its top meets the wall at z 240.

**The hole point** (centre of every dent, hole and patch): 40% up the panel, socket `Hole` at **(0, 13.1, 179.4)**: 1.80 m
above the floor, 20 cm above a standing crew member's eye (160), so the patch is held up and the hole is seen over seat
backs and crate stacks. `Hole`: +X out of the panel face (into the cabin, tipped 15 deg down), +Z up the slope.

| Part (all states unless noted) | Build | Swatch |
| --- | --- | --- |
| Plate | Rounded rectangle 180 x 103.5, corner r 8, 2.5 thick, bevel 1 | `HullCream` |
| Edge lip | 2 cm band round the face, 0.5 proud | `PanelSlate` |
| Screws | 10 domes r 1.5 (12 segs) along the lip: 4 top, 4 bottom, 1 each end | `ChromeTrim` |
| Label | Socket `Label` at (+72, 5.4, 150) (+72 is the reader's left; corrected in review), +X out of the face, +Z up the slope: a TextRender, Ink, cap 4, left-aligned, set per zone (**CABIN PORT**, **CABIN STBD**, **HOLD**) | Ink |

**States:**

| Mesh | What changes | Build |
| --- | --- | --- |
| `_Intact` | Nothing | The table above. No target, no paint at the hole point: the panel must not advertise itself |
| `_Dented` | A hit from outside pushes the plate **into** the cabin | Around `Hole`, a faceted bulge 56 x 38, up to 5 proud, flat-shaded (7-9 big facets, no smooth groups). Two `Ink` crease lines across it (0.5 wide, 2 mm proud). The two screws nearest the bulge are gone (Ink holes r 1.2). The paint is cracked off the bulge's peak: two small `PanelSlate` facets (bare metal) |
| `_Holed` | The bulge tore open; air is leaking | A jagged opening 50 x 30 at `Hole` (12-14 straight-edged zigzags, no curves). Seven petals bent **into** the cabin, 6-12 proud, each a long thin triangle (spiky silhouette from the side): `HullCream` front, `PanelSlate` back and torn edges. Inside the opening, flush with the plate's back: a `DeepSpaceGlass` disc with five `Starlight` star dots (1 cm, square, turned 45 deg). Same missing screws and creases as `_Dented` |
| `_Patched` | The crew welded a plate over it | `_Holed` with the petals hammered back to 3 proud, under a **patch plate 60 x 60** (the F5 prop's size, `Docs/MissionFlow_Plan.md`: 0.6 m square), 1.2 thick, corner r 4, `PanelSlate`, 1.5 off the panel face so it clears the petals, turned 4 deg (hand-fitted). A weld bead round its edge: a chain of small faceted `ChromeTrim` lumps (r 0.8, about every 3 cm). Stencil on the plate, `HullCream`, cap 3.5 and 1.6: **"TEMPORARY PATCH"** / **"WARRANTY VOID IF HIT"**. Two `Regolith` tape strips over one corner (the welder ran out) |
| `_Riveted` | The EVA crew riveted a new plate on outside | `_Patched` without the tape, plus 12 rivet tails through the patch plate on a square 54 x 54 (3 a side plus corners, matching the outside plate's rivet heads, see "Outer hull"): flat-topped `ChromeTrim` stubs r 1.2 x 0.8. One `Ink` stamp, 12 x 4 rounded rectangle outline with **"INSPECTED"** (cap 1.8), turned -6 deg, lower right of the plate |

**F5 note (patch prop):** the baked plate on `_Patched` must match the F5 patch plate prop (size, slate, stencil), so the
swap from "held prop" to "welded panel" is invisible. Gameplay-coder decides whether the prop is removed or snapped to
socket `Hole` at completion. **Should, cheap now:** `SM_Zone_WallPanel_Taped` for F5's duct tape fix: `_Holed` with five
`Regolith` tape strips 6 wide criss-crossed over the opening and the petals, one strip peeling (a loose 8 cm flap).

**Collision:** none on any wall panel mesh (the hold segment's UCX is the wall; petals are above head height). Use targets
for patching are a box on the zone actor round `Hole` (gameplay-coder).

### `SM_Zone_DadoVent` (cabin bays only)

The cabin fire's source: a 60s louvred floor vent in the slate dado under the porthole, so a fire starts somewhere that
makes sense and at floor level (seen by everyone, reachable with the extinguisher). Same pivot as the bay's panel.
- Rounded-rectangle frame 40 x 18, corner r 3, 2 proud, at x 0, centred z 30, `ChromeTrim`. Five horizontal louvres
  (`PanelSlate`, 1.2 tall, tilted 30 deg down) over an `Ink` back.
- Socket `Fire` at (0, 3, 30), +X out of the vent, +Z up.
- Present in every state (intact cabin bays have it too).

### `SM_Zone_TieDown_Popped` (hold zone, cargo level)

The plan's "popped tie-down rail": shown while the hold zone's "crates come loose" effect is on (gameplay-coder's call
which states). Pivot = the floor D-ring position (the `ATieDownPoint`'s location), +X along the rail (the ship axis).
It must completely hide the segment's own ring and rail under it (ring top z 16.1, rail 8 x 3):
- A buckled floor plate: a faceted bulge 40 (X) x 30 (Y), peak 18 tall over the ring, 6-8 facets, flat-shaded, with two
  `Ink` tear lines. `PanelSlate`.
- The torn rail: two chrome stubs 8 x 3 curling up 25 deg out of each end of the bulge, sharp cut ends. `ChromeTrim`.
- The D-ring: a torus r 6 hanging off the peak, tipped 40 deg, **`PanelSlate`, not Hi-Vis** (it is no longer something you
  can use; if F5 adds a "bolt it back" job, it turns Hi-Vis).
- Two loose bolts (r 1, 4 long) lying beside it. `ChromeTrim`.
- **Collision:** one convex UCX over the bulge (crates catch on it; that is the point).

## 4. Engine bay: `SM_Zone_EngineBayPanel` and the junction box

> **Superseded (ship layout, 17 Dec 2026):** inside unchanged. Outside, Scorched is `SM_Decal_Scorch_Wall` on the flat engine bay plate's new `Scorch` socket; the nozzle is gone.

There is no engine room in the levels. The engine bay's inside face is the **aft bulkhead** (the wall nearest the engines),
on the starboard side of the cargo door: a slate service panel carrying the junction box, a cable run and a hot vent.
This is an art placement, not a new room (see open questions).

**`SM_Zone_EngineBayPanel`.** Pivot on the bulkhead's inner face at floor level, the panel's centre. Frame as
`SM_Hold_Bulkhead`: the wall face is local X 0 and the panel stands on the **-X** side (into the ship), +Y along the wall,
+Z up. Place with the bulkhead's own rotation at bulkhead-local Y +-1.50 (starboard: world x +150; check the sign after
the import's Y flip).
**Size:** 70 W x 200 H, back 2.1 off the wall (clears the bulkhead's 2 cm dado and stripe, which it covers), 3 thick,
corner r 6, bevel 1. The wall arc at its outer edge (x 185) is at 216: 16 cm clear.

| Part | Build | Swatch |
| --- | --- | --- |
| Plate | As above | `PanelSlate` |
| Header | **ENGINE BAY** stencil, cap 6, at z 185 | `HullCream` |
| Cable run | A ribbon-cable bundle (three flat cables 4 wide, side by side) from the panel top down to the junction box top, and from the box bottom down to the vent: 60s ribbon motif | `CabinTeal`, `ShuttleOrange`, `Ink` |
| Hot vent | Louvred grille 50 x 25 at z 22, five louvres as the dado vent, framed by a 3 cm **hazard stripe** border (moving or dangerous machinery: this one is hot) | louvres `PanelSlate` on `Ink`; frame `HiVisYellow` + `Ink` 45 deg stripes |
| Bolts | 8 `ChromeTrim` domes r 1.5 round the plate edge | `ChromeTrim` |

Sockets: `JunctionBox` at (-5.1, 0, 130) (box back centre, +Z out of the panel, +X up); `Fire` at (-30, 0, 4) on the floor
in front of the vent, +X up (flames rise), the fire's footprint centre; `Scorch` at the vent face for the wall scorch
decal.
**Collision:** none (2.1 + 3 cm on the wall; the bulkhead UCX covers it).

**`SM_Zone_JunctionBox_Body`.** A 60s fuse box: rounded box 46 W x 56 H x 16 D, corner r 4, bevel 1.5, `PanelSlate`.
Pivot = back centre (socket `JunctionBox`), +Z out, +X up. Visible when the door is open: an `Ink` interior, the ribbon
cables entering top and bottom, a `WalnutVeneer` fuse block with two dummy fuses and one empty seat in the middle
(socket `Fuse`). Two `ChromeTrim` hinge knuckles on the left edge (as the crew faces it). A `HullCream` plate 22 x 7 on
the body's top face edge, baked Ink (cap 1.8 / 1.1): **"DO NOT SMACK"** / **"(WORKS HALF THE TIME)"**. A Hazard Red
danger sticker on the body's right side: triangle side 7 with an Ink lightning bolt (danger, its true meaning).
Sockets: `Door` at the hinge line (left edge, front face), +Z up the hinge; `Fuse` at the empty seat, +Z out;
`Sparks` at the fuse seat, +X out of the box; `Smoke` at the top front seam, +X up.
**Collision:** one UCX box (crates and people bump it).

**`SM_Zone_JunctionBox_Door`.** 44 x 54 x 2, bevel 0.8, `PanelSlate`, pivot on the hinge line (socket `Door`).
**Open = rotation about the hinge, 0 to 110 deg.** A **Hi-Vis latch handle** on the right edge, 12 x 3 x 3 (1.5x): F5 opens
it. No collision.

**`SM_Zone_JunctionBox_Fuse`.** A 1.5x cartridge fuse: `HullCream` ceramic body r 2.2 x 9, `ChromeTrim` end caps r 2.4,
and a `HiVisYellow` pull tab ring (r 1.8) on the outer cap: F5's "reseat the fuse with the wrench". Pivot at the seat
(socket `Fuse`). **Seated = 0; popped = 4 cm out along +Z and tilted 20 deg.** No collision.

**States** (gameplay-coder drives; numbers here are the look):

| Engine bay state | Door | Fuse | Decals | Effects |
| --- | --- | --- | --- | --- |
| Intact | shut | seated | - | - |
| Dented | ajar 30 deg (was 20; round 2) | seated | `SM_Decal_Scorch_Wall` small (scale 0.5) above the box | `NS_Sparks` at `Sparks`, slow |
| Broken | open 70 deg | popped | scorch full size above the box | `NS_Sparks` fast + `NS_SmokeWisp` at `Smoke` |
| On fire | as before | as before | + scorch at the vent and `SM_Decal_Scorch_Floor` (shown when the fire goes out) | + `NS_Fire_Small` at the panel's `Fire` |
| Fixed | shut | seated | scorches stay for the mission (the ship starts the next run repaired) | - |

## 5. Windshield: cracked, shattered, patched, junk

> **Superseded (ship layout, 17 Dec 2026):** the overlays and junk are rebuilt in place for the slanted panes: the hole is on the copilot's front pane, the tray over the reticle on the pilot's, cracks never cross the centre post (ShipLayout_Brief section 10).

All of these attach at `FD_NoseBulkhead` socket `Glass` with zero offset, in **deck axes** (+X toward the nose, +Y = the
pilot's left, +Z up), like `SM_FlightDeck_WindshieldGlass`. The glass plane is local X 0. Panes: centre y +-59, side panes
y +-65 to +-120, all z 98 to 198. Decals don't draw on translucent glass, so cracks are **opaque `MI_Palette` geometry
2 mm in front of the glass** (cabin side, X -0.2), one step behind the reticle (X -0.3). **Keep the middle 60 cm of the centre
pane (y +-30) clear of every crack**: that is where the pilot looks and where the reticle goes in F7.

**Crack stroke (all crack meshes):** straight segments only (zigzag, no curves), 0.6-1.0 wide, `Starlight` with a 0.3 `Ink`
edge on both sides (the reticle's rule: reads on deep space and on the pale depot hull).

| Mesh | Nose state | Build |
| --- | --- | --- |
| `SM_Zone_Windshield_Cracked` | Dented | On the **left side pane** (+Y): an impact chip (ring r 1.5) at (y +92, z 162) and 8 radiating cracks 10-28 long, two of them forking once |
| `SM_Zone_Windshield_Shattered` | Holed | On the **right side pane** (-Y): impact at (y -90, z 150) with a jagged opening r 6 (a ring of 9 Starlight shard triangles pointing in), 10 radial cracks to the pane frame and 3 jagged rings (r 12, 24, 38), the web spilling into the centre pane to y -32 and no further. Socket `Hole` at the opening, +X toward the cabin (the hiss). The pilot is "partly blind" on the right |
| `SM_Zone_Windshield_Patched` | Patched | `_Shattered`, plus a `PanelSlate` plate 40 x 46 (corner r 4, 1 thick, 0.4 in front of the cracks) over the impact, held by four `Regolith` tape strips to the frame, stencil `HullCream` **"TEMPORARY PATCH"** (cap 2.4). Two more tape strips across the cracks in the centre pane's right edge. The right pane is now blind for real: the joke and the cost |

Fixed (after the outside job): back to the plain glass; nothing inside. (The outside job replaces the pane; see open
questions on whether a windshield hole is patchable at all.)

**Junk** (space junk, `Docs/Vision.md` event 12; an overlay that sits on top of any nose state, scraped off in F6): three
separate meshes so the EVA scrape can remove them one at a time. On the **outer** face of the glass, X +0.3 to +9 (inside
the bulkhead's 5 cm reveal and a little beyond). Seen mostly from inside, against stars and against the depot.

| Mesh | Build | Swatch |
| --- | --- | --- |
| `SM_Zone_Junk_Tray` | A Gopher Spacelines in-flight meal tray 40 x 30 (four compartments, a G badge r 3 in one), stuck at a 20 deg tilt over the pilot's sightline, centre (y +5, z 128): it covers the reticle point. The airline's own litter | `CabinTeal` tray, `HullCream` compartments, badge |
| `SM_Zone_Junk_Tape` | A tangle of magnetic recording tape (the 60s reel-to-reel motif): a flat ribbon 3 wide in three loose loops from (y -40, z 180) to (y +30, z 115), with a small empty reel (r 6) caught in it | `WalnutVeneer` ribbon, `ChromeTrim` reel |
| `SM_Zone_Junk_Foil` | A crumpled sheet of foil 50 x 40, 10-14 big flat facets, on the left pane overlapping the centre pane's left edge, centre (y +62, z 130) | `Regolith` |

Together they hide about half the centre pane, including straight ahead. In grey: the tray (dark) reads on the depot, the
foil (light) reads on space. No collision on any of them; F6 gives the scrape job a Use box.

## 6. Mesh decals: `SM_Decal_Scorch_Wall`, `SM_Decal_Scorch_Floor`

Flat palette shapes, 2 mm proud of their surface, two tones, hard edges (no gradients, no noise): a burn reads as a
graphic shape, like a 60s cartoon, not as soot.
- **Wall:** a flame-shaped plume 50 W x 60 H (five pointed tongues at the top), an `Ink` core with a 4 cm `PanelSlate` outer
  band. Pivot at the bottom centre, +X out of the wall, +Z up. Used above the dado vent (cabin fire), above the engine vent
  and above the junction box (scaled 0.5 when only sparking). On the cabin wall it stops under the porthole (top at z 82).
- **Floor:** a 12-sided blob 70 x 45 with a jagged edge, same two tones. Pivot at the centre, +Z up. Shown under a fire
  after it goes out.
No collision. They sit behind the vent and junction box (those are 2 cm proud), so cut no holes for them.

## 7. Effects (Niagara placeholders, low cost)

**Approach:** **mesh particles** with tiny low-poly palette meshes on `MI_Palette` / `MI_Palette_Lamp`, not sprites. That
keeps every colour in the palette, makes smoke a stack of faceted low-poly puffs (on style), avoids translucency and
overdraw, and needs no new material. **`M_Toon_Master` needs "Used with Niagara Mesh Particles" ticked** (the import script
sets it; the lamp instance inherits it). CPU simulation, no collision, no lights by default, fixed bounds, every emitter
capped. If Niagara systems can't be authored headless, editor-operator builds them from these numbers.

**Particle meshes** (pivot at the centre unless stated):

| Mesh | Build | Swatch / material |
| --- | --- | --- |
| `SM_FX_Spark` | Flat four-ray starburst 3 across (8 tris): the 60s starburst motif and spiky. Round 2: plus an `Ink` copy 1.4x, 1 mm behind (16 tris), so it reads on Hull Cream | `Starlight_Glow` + `Ink`, `MI_Palette_Lamp` |
| `SM_FX_Spark_Orange` | Same | `ShuttleOrange_Glow`, `MI_Palette_Lamp` |
| `SM_FX_Flame_Red`, `_Orange`, `_Core` | A faceted three-sided spike, 8 base x 30 tall, pivot at the base, slight curl (8-12 tris) | `HazardRed_Glow`, `ShuttleOrange_Glow`, `Starlight_Glow`; `MI_Palette_Lamp` |
| `SM_FX_Puff` | Icosphere, no subdivision (20 tris), flat-shaded, r 10 | `PanelSlate`, `MI_Palette` (lit) |
| `SM_FX_Puff_Light` | Same | `StationPanel`, `MI_Palette` |
| `SM_FX_Streak` | A flat tapered blade 25 x 1.5, pointed at the front (4 tris): a cartoon "whoosh" line | `Starlight`, `MI_Palette` |
| `SM_FX_Streak_Ink` | Same blade (added in review: Starlight alone vanishes on Hull Cream) | `Ink`, `MI_Palette` |
| `SM_FX_Shard` | A thin triangle 4 a side, 0.5 thick (8 tris) | `HullCream`, `MI_Palette` |

**Systems** (all spawn at a socket, local +X = "out of the surface" unless stated):

| System | Used for | Behaviour | Cap |
| --- | --- | --- | --- |
| `NS_Sparks` | Junction box; user param `Rate` slow / fast | Bursts of 10-16 sparks, every 1.5-3.0 s (slow) or 0.6-1.2 s (fast). 70% `SM_FX_Spark`, 30% `_Orange`. Speed 150-400 cm/s in a 60 deg cone round +X, gravity -980, life 0.35-0.6 s, scale 1 to 0, camera-facing, random roll. Each burst also one 12 cm starburst flash at the socket for 0.08 s | 32 live |
| `NS_Fire_Small` | Cabin (dado vent `Fire`), engine bay (panel `Fire`) | Flames spawn on a disc r 22 (12 per s): 50% `_Orange`, 30% `_Red` round the edge, 20% `_Core` in the middle, standing upright in world Z whatever the socket's facing. Rise (world up) 40-80 cm/s, scale up 0.6 to 1.2 then down to 0 over 0.5-0.8 s, yaw random, a scale flicker (+-15% at 8 Hz). Height 60-80 cm. Smoke: 5 `SM_FX_Puff` per s from 50 cm, rising 60 cm/s, growing r 10 to 30, life 1.5-2.0 s, shrinking to 0 in the last 0.3 s (no fade). Optional warm PointLight (ShuttleOrange, radius 300, no shadows, +-20% flicker), **off by default** | 24 flames + 12 puffs |
| `NS_SmokeWisp` | Broken junction box, later the scorched nozzle (F6) | 4 puffs per s, 70% `SM_FX_Puff`, 30% `_Light`, r 4 to 15, rise 30 cm/s with a slow sideways drift, life 1.5 s, shrink out | 8 |
| `NS_Hiss` | Holed wall panel and shattered windshield (`Hole`) | Whoosh lines **toward** the hole: 30 streaks per s, half `SM_FX_Streak`, half `SM_FX_Streak_Ink` (two emitters, so the lines read on cream walls and on space), born on a ring r 50-70 about 40 cm in front of the hole, flying at 300-500 cm/s to the hole centre, velocity-aligned, shrinking to 0 as they arrive (life about 0.15-0.25 s). Plus 2 `SM_FX_Puff_Light` per s (r 3) swirling in. Reads as "it's sucking" | 14 |
| `NS_HitBurst` (Should) | Any zone taking a hit (multicast) | One shot: a 20 cm starburst flash 0.1 s, 12 sparks, 6 `SM_FX_Shard` (HullCream paint chips) thrown out of +X, 3 puffs | 25 |

Worst case on screen (two fires, two leaks, the junction box): under 150 particles and 3,000 tris, all opaque.
Scalability Low: halve every spawn rate. Fire and sparks colours: never Hi-Vis Yellow (it means "use this"). SFX slots
(crackle, zap, hiss, fire) are a pipeline-artist placeholder job with `Tools/Audio/synth_sfx.py`, not part of this brief's
review.

## 8. State map (for gameplay-coder; what to show per zone)

| Zone | Intact | Dented | Holed / Broken | Patched | Fixed | On fire |
| --- | --- | --- | --- | --- | --- | --- |
| CabinPort / CabinStarboard | `WallPanel_Intact` | `_Dented` | `_Holed` + `NS_Hiss` at `Hole` | `_Patched` | `_Riveted` | + `NS_Fire_Small` at the dado vent's `Fire`; wall and floor scorch after |
| Hold | `WallPanel_Intact` | `_Dented` (+ popped tie-down, cargo level) | `_Holed` + `NS_Hiss` (+ popped tie-down) | `_Patched` | `_Riveted` | - (the plan has no hold fire) |
| EngineBay | box shut | ajar, sparks slow | open, fuse out, sparks fast, wisp | - | shut, scorch stays | + fire at the panel's `Fire` |
| Nose | glass | + `Windshield_Cracked` | + `_Shattered` + `NS_Hiss` (small: scale 0.5) | + `_Patched` | glass | - |
| Nose junk (overlay) | the three junk meshes while junk is on, removed one by one in F6 | | | | | |
| Thrusters, Antenna | board lamp only (F4: the radar scope's static; F6: the outside parts) | | | | | |
| Every zone | board lens per section 1; `NS_HitBurst` at the zone's `Hole` (or the junction box's `Sparks`) on each hit | | | | | |

All siblings of a zone sit on one actor at one pivot; one replicated struct per zone; every machine swaps locally.

## 9. Outer hull (F6): what the outside must match

> **Superseded (ship layout, 17 Dec 2026):** rule 4 is now: thrusters under the wings at the back, the antenna on the crown aft (HF X 450), the engine bay at the tail, the pointed nose ahead, as the redrawn board shows. Rule 5 is now: the wing roots sit low on the flank (top at Z 64, under the porthole rings), so the hold's aft portholes look down on the wings and pods; the nozzle states in rule 3 retire with the centre engine. Rules 1-2, 6-7 stand.

F6 builds the exterior shuttle around this interior. So the inside and the outside always tell the same story:
1. **Same zones, same places.** The exterior hull mesh carries a socket `Zone_<Id>_Out` per wall zone on the **outer face
   of the same bay**: the same ship-axis position as the inside panel's `Hole` (+-10 cm) and facing within 20 deg of the
   same direction. One zone actor drives both sides.
2. **Same state names, same shapes.** Outside plate variants: **Intact** (a flush Hull Cream plate with a seam, the livery
   continuing over it), **Dented** (a faceted crater pushed **in**, a little bare `PanelSlate` showing), **Holed** (the same
   50 x 30 jagged outline, mirrored, petals bent **into** the hull, an `Ink` void behind), **Patched** (the hole, with the
   slate back of the inside patch plate and its weld bead visible at the bottom: "patched from inside"), **Fixed** (a
   **`PanelSlate` replacement plate 70 x 70 on the cream hull** with 12 `ChromeTrim` rivet heads on a 54 x 54 square:
   the same 12 positions as the inside `_Riveted` tails). If the orange livery stripe crosses a zone plate, every outside
   variant carries its piece of stripe except Fixed: the slate plate interrupts the stripe. That is the cut-corner joke,
   seen from every porthole and EVA.
3. **Parts (outside only), each a sibling set at a socket:** nose cone (Intact; Dented: faceted crater + bare slate scuff),
   the windshield's outer face (junk meshes show from outside too; the crack meshes may need an outside copy, since they
   sit on the cabin face), engine nozzle (Intact chrome bell; Scorched = Dented: two-tone scorch mesh decal and a bent
   lip; Broken: a torn bell segment + `NS_SmokeWisp`), thruster pods port and starboard (Intact; Bent: a different mesh
   with a kinked pylon, pod 25 deg off, not a rotation of the intact one; Broken: Bent + smoke), antenna mast (Intact
   mast + dish, the dish a 10 kg grabbable prop per the plan; Bent mast; Snapped stub with the dish gone).
4. **The board must match the exterior.** Thrusters on the wingtips, the antenna on the spine forward of the cabin, the
   engine at the tail, as drawn on the board. If F6's silhouette differs, redraw the board outline and move its sockets
   in the same pass (the board is one cheap mesh).
5. **Seen from inside.** Put the wings' roots below the porthole line (1.10 m) so a crew member at a cabin porthole looks
   down and out at the wing and its thruster pod: "the left thruster is smoking" is visible from inside.
6. **Grab rails** pass within 60 cm of every outside job point (each zone plate, both pods, the mast, the windshield) and
   never cross a plate's rivet square.
7. Same palette, roughness bands, hard-edged damage geometry and mesh-particle effects as here.

## Gibby placeholder rule

Gibby's final design is still open (ArtStyle open question 2). Every "badge" here is the round "G" badge (Shuttle Orange
ring, Hull Cream disc, Ink G, Cabin Teal swoosh), no gopher face, no ears: the board's header (r 3.5) and the meal tray
junk (r 3). Build each as its own part with the `badge` helper so the real Gibby is a one-line swap.

## The joke

The promise: a gleaming chrome mimic board with the airline's badge, neat riveted hull panels, an "ENGINE BAY" stencil.
The reality, all small and never on a lamp, a handle or the hole itself: "PASSENGERS CAN SEE THIS / KEEP SMILING" taped to
the board, "TEMPORARY PATCH / WARRANTY VOID IF HIT", the crooked "INSPECTED" stamp, "DO NOT SMACK (WORKS HALF THE TIME)",
the airline's own meal tray stuck on the windshield, the slate replacement plate breaking the livery outside.
The board card is the flight deck's sixth gag; the deck is now full.

## What to avoid

- Real-time deformation, physics-driven dents, soft-body anything.
- Realistic damage: soot gradients, grime, burn textures, bullet-hole decals, noise masks, photo anything.
- Sprites with soft alpha, translucent smoke, glowing smoke. Smoke is never emissive (it is not a signal).
- Hi-Vis Yellow sparks or flames; red on anything that is not danger; Signal Blue anywhere here.
- A screen or hologram for the board; black glass; greebles on the panels (the screws and rivets are enough).
- Advertising the hole point on intact panels (no targets, no "hit here").
- Text on lit lenses that glows; lamps that only change hue.

## Readability checklist (art-director reviews against this)

- **Grey, from `PilotEye`, looking up 20 deg:** every lamp reads lit or off against the Ink face; circle, bitten circle,
  taped circle and triangle are told apart; the outline is visible but quieter than any lit lamp.
- **Grey, from the cabin (passenger level, standing at y -1100, eye 1.6 m, 5 m from the board):** a red lamp is found within
  a second by its blink (shown as on / off frame pairs in the renders); which zone it is reads from its place on the ship.
- **Lamp pass test** (editor-operator, PIE, `MI_Palette_Lamp`, at the deck's real exposure and while looking at a bright
  planet): `_Ok` centre pixel G highest, R under 120; `_Dent` R highest, G 90-180, B under 100; `_Hole` and `_Fire` R
  highest, G and B under 110; no lit lens with two channels at 250 or more.
- **Wall panels from 6 m, over seat backs and a two-crate stack:** intact looks like plain panelling; dented, holed,
  patched and riveted are told apart in grey by silhouette (bulge, petals, square plate, rivet dots), not by colour.
- **The hole** reads as a hole into space: dark void, spiky petals toward you, whoosh lines going in.
- **Fire** is the strongest value contrast in the room: bright spikes over dark puffs, spiky silhouette.
- **Windshield:** cracked and shattered read on Deep Space and on the pale depot; the middle 60 cm stays clear except
  under junk; the patched pane is visibly blind.
- **Silhouette:** the junction box (box with a hanging door), the popped tie-down (spike in the floor), each junk piece
  (tray, tape loops, foil) as solid black shapes.
- **First person:** the junction box latch and fuse tab are 1.5x and Hi-Vis; the hull dial reads at 90 cm.

## Deliverables

FBX: the meshes in the asset table (36 with the FX shapes; 37 with the Should `_Taped`). The Niagara usage flag on
`M_Toon_Master` (import script). Niagara systems `NS_Sparks`, `NS_Fire_Small`, `NS_SmokeWisp`, `NS_Hiss` (Should:
`NS_HitBurst`) in `/Game/Art/FirstPlayable/FX/`, or the spec handed to editor-operator. Renders:
- `Renders/12_DamageZones.png` + `_Gray`: five hold bays in a row (ribs, porthole, dado vent) with the wall panel in its
  five states; the holed panel close-up at 45 deg (petals in profile); the engine bay panel with the junction box shut,
  ajar, open with the fuse popped; the popped tie-down; the scorch decals; a frozen still of each effect (fire, sparks,
  hiss, wisp) built from the particle meshes.
- `Renders/13_HullBoard.png` + `_Gray`: the board face-on with each lens state on one lamp; a "busy" board (one zone per
  state); blink pairs (on and off frames for `_Hole` and `_Fire`); the board from `PilotEye` (90 deg FOV, looking up 20
  deg) and from the cabin at y -1100, eye 1.6 m; the hull dial at empty, half and full.
- `Renders/14_Windshield_Damage.png` + `_Gray`: from `PilotEye` at -8 deg: cracked, shattered, patched, junk, each on a
  starfield card and on a pale depot card.
README section "Damage zones" (assets, pivots, sockets, sibling sets, the state map, materials), import report. Then
art-director reviews the renders before editor-operator places anything.

## Clashes with `Docs/ArtStyle.md` (and how this brief settles them)

1. **"Smooth-shaded large bevels on manufactured objects."** Damaged metal, cracks and flames are hard-edged and spiky:
   damage is the "danger" shape. Written into ArtStyle ("Damage and repair").
2. **"Decals"** were never defined. Here they are thin palette meshes (no projected decals, no decal material), so they
   stay in the palette and never land on crates or people. Written into ArtStyle.
3. **Effects** had no rule. Mesh particles on the palette materials; one usage flag on the master. Written into ArtStyle.
4. **`ShuttleOrange_Glow`** existed as a cell with no written role. It is now the "damaged but holding" lamp (dent, patch)
   and the flames' middle colour. Shuttle Orange already sits between yellow and red in the mood ramp (Upset), so the
   warning order is the same everywhere: green, orange, red.
5. **Blinking** had no rule. Only red lamps blink; slow (1 Hz) = act now, fast (2.5 Hz) = fire; never above 3 Hz.
6. **The flight deck's five-gag cap** (`FlightDeck_Brief.md`): the board card makes six, and that is the last.

## Notes for the other agents (not pipeline-artist's work)

- **gameplay-coder:** zone actor per section 8 (all siblings at one pivot; show one); board lens per zone with the blink
  rates in section 1; hull dial `angle = 135 - 270 x integrity` (UE yaw `-135 + 270 x integrity`, see Gotchas); junction box
  door 0-110 deg about `Door`, fuse 4 cm out and 20 deg at `Fuse`; effects at the named sockets; the `Label` TextRender per
  wall zone. Socket frames: FX and wall-panel sockets +X out of the surface; board, dial and junction box sockets +Z out
  (the FlightDeck panel frame).
- **editor-operator:** the placement table; the zone pivots share one transform per bay; swap the hull-slot blank plate
  for the hull dial; the lamp pass test; reset every socket's relative scale to 1 after import (Gotchas).

## Open questions

In `Docs/ArtStyle.md` "Open questions for Jake", 8-12: where the engine bay is, whether a windshield hole is patchable,
junk as an overlay flag, a cabin repeater board, and the popped tie-down's states and repair. None blocks the build: the
brief's choices stand until answered, and each answer drops or moves one mesh.

## Review

**[art-director, 16 Dec 2026]** Renders `Art/FirstPlayable/Renders/12_DamageZones`, `13_HullBoard`,
`14_Windshield_Damage` (colour and `_Gray`), README "Damage zones" (37 FBX, about 11,500 tris).

**Verdict: pass with two fixes before import.** The kit is on style: palette only, reserved colours used only for their
meaning, damage spiky and flat-shaded, intact parts smooth, mesh decals and mesh particles only, every joke small and
off the lamps, handles and holes. Both fixes are one-mesh swatch changes; they come before import because the lamp pass
test and the `NS_Hiss` build follow the import straight away.

### Fixes that block import (pipeline-artist)

1. **`SM_HullBoard_Lens_Off`: `PanelSlate` to `Ink`.** In grey the blink is the whole red read, and it fails: on the
   lens bench `_Off` is grey 121 and lit `_Hole` / `_Fire` 148-149, under 30 levels apart, and from the cabin at 5 m the
   on and off frames of the CabinPort and EngineBay lamps are nearly the same grey. Lit Hazard Red is a dark hue (the
   lamp pass test caps G and B at 110, so it stays near 110 in grey in Unreal too) and Panel Slate sits right there. Ink
   (grey 68, the face's value) makes the off frame a dead bulb in its chrome ring and the blink an on/off of the whole
   triangle. Same mesh, same budget; ArtStyle "Damage lamps" updated.
2. **Hiss lines: add `SM_FX_Streak_Ink`** (the `SM_FX_Streak` blade with the Ink cell), and in the README's `NS_Hiss`
   spec split `Streaks` into `Streaks` (Starlight, 15 per s, max 6) and `Streaks_Ink` (Ink, 15 per s, max 6), `Swirl`
   unchanged (max 2, total 14). Starlight on Hull Cream is white on white: in the 45 deg holed close-up the lines are
   invisible in colour and grey, and "whoosh lines going in" is half of the hole's read (the checklist). Half Ink reads
   on the cream walls, half Starlight on space and on the shattered windshield. Add the mesh to the `--set DamageZones`
   import list (38 FBX).

### Departures (README "Departures from the brief")

| # | Ruling |
| --- | --- |
| 1 | Accept. The card at 18 x 6.5 in three lines reads at the pilot's distance; tabs off the letters is right. |
| 2 | Accept. Open backs sit on the mount and the seats; the bezel hides the housing edge. |
| 3 | Accept, and the brief was wrong: facing the wall, the reader's left is wall +X. Brief corrected to (+72, 5.4, 150). editor-operator still checks one label in UE after the Y flip and the yaw. |
| 4 | Accept. The patch plate hides the hole; nothing is lost, 300 tris saved. The 4 cm weld spacing and six-sided rivet tails read the same. |
| 5 | Accept. The two-ring bulge stays within "up to 5 proud" and reads better than one cone. |
| 6 | Accept. TOW in the bottom gap reads at 90 cm. |
| 7 | Accept. The grommet keeps the stencil clean; the extra scorch sockets are welcome. |
| 8 | Accept. Two crossed blades stop a streak going edge-on; 8 tris is nothing. |
| 9 | Accept. The Hi-Vis D-ring follows the plan's F5 bolt-back call (`Docs/ShipFlightDamage_Plan.md` "F3 art calls"), which is the brief's own condition. The 14-point hull doubling as the UCX is fine. |
| 10 | Accept. |

### The three flagged points

- **Hiss streaks over Hull Cream:** fail; fix 2 above.
- **Dent weak from 4 m in preview lighting (clear at 45 deg):** does not block. A dent is the least urgent state and the
  board's bitten orange lamp carries it. In-engine pass: look from 4-6 m under the real cabin lights; if it still reads
  as a faint smudge in grey, pipeline-artist widens the bare `PanelSlate` peak facets from two to about a third of the
  bulge (a dark spot in grey), same tris.
- **Smoke wisp covering the ENGINE BAY header while Broken:** accept as is. The smoke is the signal there, the board names
  the zone, and a smoked-out stencil is on-joke. The one rule: the wisp must not hide the Hi-Vis latch or fuse tab (it
  rises from above the box, so it should not; check it in-engine).

### Checklist results

| Check | Result |
| --- | --- |
| Board from `PilotEye`, grey | Pass: lit vs off, circle / bitten / taped / triangle all apart; outline quieter than the green and orange lamps |
| Board from the cabin at 5 m, grey | **Fail until fix 1**; zone placement on the ship drawing reads |
| Lamp pass test | Not testable in Blender (Go Green clips to cyan there); editor-operator in PIE after import |
| Wall panels from 4 m, grey | Pass for intact, holed, taped (plain panel, dark star, light hash). Patched vs Riveted only differ by the small tape corner at 4 m: in-engine pass, and if they do not separate at 6 m, pipeline-artist takes the rivet tails to r 1.8 (1.5x). The board tells them apart anyway (`_Patch` vs `_Ok`) |
| The hole | Pass for the void, stars and spiky petals; whoosh lines fail until fix 2 |
| Fire | Pass: bright spikes over dark slate puffs on the cream wall, light spikes on the slate dado |
| Windshield | Pass: cracks read on space and on the depot in grey; the middle 60 cm is clear; the patch plate reads as a blind spot; junk covers the sightline |
| Silhouettes | Pass: junction box with its hanging door, the popped tie-down's spike, tray / tape loops / foil |
| First person | Pass: Hi-Vis latch and fuse ring at 1.5x; the hull dial reads at 90 cm |
| Palette and roughness | Pass: no off-palette colour seen; reserved colours only for their meanings (hazard stripe on the hot vent, red sticker, Hi-Vis on the latch, fuse ring and the F5 D-ring) |

### In-engine pass after import (not blocking)

- **editor-operator:** the lamp pass test, plus one grey check: from the cabin at 5 m, lit `_Hole` minus `_Off` at least
  60 grey levels (0-255) at the cabin's real exposure. Shut vs ajar (20 deg) junction box seen from the cabin door in
  Broken / Dented: if they look the same, tell gameplay-coder to open "ajar" to 30 deg (a code value, no mesh change).
  Screenshots for art-director: the six wall states from 4 and 6 m, the busy board from the cabin (both frames), a
  live `NS_Hiss` on a cabin wall.
- **pipeline-artist (only if the screenshots fail):** the dent's bare-slate facets; the riveted panel's rivet tails.

### F3 round 2: in-engine review

**[art-director, 16 Dec 2026]** PIE screenshots at real exposure, `Saved/Screenshots/F3/` (walls at 4 and 6 m and in
place, board from `PilotEye` and the cabin in both blink frames, `NS_Hiss`, fire, sparks and smoke, hull dial, junction
box door 0 / 20 / 30 deg), plus editor-operator's lamp readings. **Verdict: fix items 1-7 before the F3 PR; items 8-11
can wait for a polish pass.** Passing as shot: the board layout and blink, the Dent / Patch / Hole / Fire lamps, the
Intact, Holed and Taped walls (plain panel, dark star with stars and petals, light hash), the junction box silhouette and
Hi-Vis latch, the hull dial bands and HULL legend, palette and roughness everywhere.

**Rulings**
- **Lamp test `_Ok`: fail.** Lit it reads (122-126, 219-221, 208-210): R lifted to 122 and G only 10 over B, a pale cyan,
  and paler and bluer than its own unlit legend dot beside it (21, 142, 107). The tonemapper lifts Go Green's low channel
  about 75 levels, against 30-45 for orange and red, so no exposure value fixes Go Green alone, and lowering
  `MI_Palette_Lamp` would darken the red blink. Fix 1 gives the lit green lens its own cell.
- **Fire / Hole minus Off in grey: pass.** The rule is lit lens pixels against the off frame: 80 measured (95-104 on the
  brightest lens pixels in the cabin pair). The 2-4 px spot (46-57) averages in the Ink "!" and flame marks in the lens
  centre, which are there on purpose. In both colour and grey the 5 m pair reads as a lit triangle against a dead disc.
  Item 10 makes the Fire lens a little brighter on average; it is not needed to pass.
- **Junction box ajar 30 deg: accepted.** 20 deg showed only a hairline; 30 deg shows a dark gap with the fuse block in
  it from the cabin. Brief section 4 updated; pipeline-artist updates the README's "ajar 20" mentions to 30 (code
  already changed).

**Fix before the F3 PR**

| # | Change | Owner |
| --- | --- | --- |
| 1 | **Lit Go Green lamp cell.** Append `('GoGreen_Lamp', '1DB07A', 0.5, 0, 1)` to the end of `SW` as cell 23. Append only, never reorder (every mesh's UVs point at a cell index). `LENS_SW['Ok']` becomes `GoGreen_Lamp` (`SM_HullBoard_Lens_Ok`), and `SM_FlightDeck_AutoCap_On`'s lens becomes `GoGreen_Lamp` as well, so the two green lamps on one deck match. Everything else keeps `GoGreen_Glow`: the fuel port ring, button caps and the belt lamp, which are on `MI_Palette`. The board's legend dot stays unlit `GoGreen`. Rebuild sections 8 and 9, then re-import `--set FlightDeck` (it re-imports the palette textures and the AUTO cap), then `--set DamageZones`. `MI_Palette_Lamp` EmissiveStrength stays 1.0. **Pass:** the lit `_Ok` centre pixel has G highest, R under 120 and B at least 25 under G. If it fails, step the hex to `12A06A` once and report both readings. | pipeline-artist (palette, script); editor-operator re-runs the lamp test |
| 2 | **Dent reads at 4-6 m.** In `SM_Zone_WallPanel_Dented`, every facet of the inner cone (inside the 3.6-proud shoulder ring at 55% radius, about 31 x 21 cm, a third of the bulge) becomes `PanelSlate` (bare metal), instead of two facets. Both Ink creases go from 0.5 to 1.0 wide and run out to the bulge's edge (56 and 38 cm). Same tris. **Target in grey at 6 m:** a mid-dark faceted patch with a light cream rim, clearly not Intact and clearly not the near-black spiky hole. (This is the fallback agreed in round 1; the condition was met.) | pipeline-artist |
| 3 | **Hull dial icon.** At 90 cm the 2.5 cm outline ship reads as a crossed wrench. Replace it with one solid Ink dart: the board's fuselage and delta wings filled as a single polygon, nose up, pods and fin dropped, 3.0 tall x 3.4 wide, same place (centre y +3.6 in `dial_face`). The needle crossing the icon at mid-scale is the dial family's layout (speed and fuel do the same): leave it. | pipeline-artist |
| 4 | **Green glow through the junction box.** Every engine bay shot shows a cyan-white blob clipping at the box's lower right (`jbox_door_*`, `fx_sparks_smoke_*`). By position it is `SM_Hold_Bulkhead`'s baked door-button group: the slate plate 16 x 26 at bulkhead y 1.30, z 1.20, the Hi-Vis cap, and the `GoGreen_Glow` lamp r 2 at z 1.13 on `MI_Palette` 6x (`build_first_playable.py`, the three lines after the header stripes). The working cargo door controls are the `BP_DoorButton` actors on the port side. **editor-operator:** confirm the blob is that group (hide the bulkhead in PIE). **If it is, pipeline-artist** deletes the three parts from `SM_Hold_Bulkhead` (a Hi-Vis button that does nothing breaks the Hi-Vis rule anyway) and re-imports it. Do not move the engine bay panel: no 70 cm slot between the door frame (x 105) and the wall clears x 122-138. If the group turns out to be wired to anything, stop and report. | editor-operator (identify), pipeline-artist (mesh) |
| 5 | **Sparks read on cream.** Mesh: `SM_FX_Spark` and `SM_FX_Spark_Orange` get an `Ink` backing (the same four-ray starburst at 1.4x, 1 mm behind on -X; Ink has no emissive mask, so it stays dark on `MI_Palette_Lamp`), 8 to 16 tris. White glow on Hull Cream is white on white, the same trap as the hiss lines; camera-facing keeps the glow side toward you. Niagara `NS_Sparks`: mesh scale 1 to **2** (6 cm, 8.4 cm with the Ink rim), mix 70/30 to **50/50** (white 5-8 and orange 5-8 per burst, max 16 + 16), `Flash` scale 4 to **5** (15 cm). Rates and the 32 cap are unchanged. | pipeline-artist (meshes), editor-operator (Niagara) |
| 6 | **Hiss lines too faint.** `NS_Hiss` `Streaks` and `Streaks_Ink`: mesh scale **(1.2, 2.5, 2.5)** (blades 30 x 3.75 cm), spawn 15 to **24** per s each, speed 300-500 to **200-300**, lifetime 0.15-0.25 to **0.25-0.35** (the 72 cm path still ends at the hole as they die), max 6 to **8** each. `Swirl` unchanged. System max 18. | editor-operator |
| 7 | **Fire must out-contrast its smoke.** As shot: 3-4 thin flames, almost no red (about 50 red pixels in `fx_fire_live_a`), under a dark smoke column bigger than the fire. `NS_Fire_Small` at the dado vent: attach offset (20, 0, 0) to **(26, 0, 0)** so the r 22 disc and ring sit wholly in front of the wall; check that `Flame_Red` really spawns on its ring. Spawn Orange 6 to **9**, Red 3.6 to **6**, Core 2.4 to **3** per s, caps **12 / 8 / 5**, flame mesh scale **1.5** (12 x 45 cm, 54 cm at the 1.2 peak). `Smoke`: spawn point (0, 0, 50) to **(0, 0, 75)** (above the flame tips), 5 to **4** per s, size curve 1 to 3 becomes **0.8 to 2.0** (r 8 to 20), rise 60 to **80** cm/s, cap 12 to **8**. The engine bay fire gets the same numbers (its offset stays 0). Budget: two fires 66, two leaks 36, sparks 32, wisp 8 = 142, under 150. | editor-operator |

**Can wait (polish pass; do it now only if it costs nothing extra)**

| # | Change | Owner |
| --- | --- | --- |
| 8 | **Patched vs Riveted at 6 m** (needed by F6, when Fixed becomes reachable). At 6 m only the tape corner tells them apart. Rivet tails r 1.2 to **1.8** (agreed in round 1), plus a Go Green "done" sticker on the patch plate's lower-left corner: an unlit `GoGreen` disc r 5 (16 segs) with an Ink check mark (Go Green's own meaning and paired shape; it matches the board's green circle). The Ink INSPECTED stamp stays. Budget for `_Riveted` raised to 1,400 tris. | pipeline-artist |
| 9 | **Hull dial TOW.** It is readable at pilot eye, but it stacks under HULL like one label. Move it beside the empty end (where the fuel dial's E sits, about x -3.5, y -6.0) at cap 2.0 if it fits clear of the red band; otherwise leave it. | pipeline-artist |
| 10 | **Fire lens mark.** The Ink flame on `SM_HullBoard_Lens_Fire` goes from 2.8 to **2.2** tall, centred 0.3 lower, so more lit lens shows at 5 m. | pipeline-artist |
| 11 | **Smoke wisp reads as a rock with snow on it** (overlapping slate and light puffs, `fx_sparks_smoke_*`). `NS_SmokeWisp`: size 0.4 to 1.5 becomes **0.3 to 1.0** (r 3 to 10), rise 30 to **45** cm/s, so the puffs climb as a chain rather than a lump. Keep the 70/30 mix and cap 8. It may still cover ENGINE BAY (accepted in round 1). | editor-operator |

**Round 3 screenshots (editor-operator, after fixes 1-7):** the lamp test readings and the board from `PilotEye` (the
`_Ok` and AUTO lamps next to the legend dot); the Dented wall at 4 and 6 m, colour and grey; the engine bay in Dented
and Broken from the cabin, with sparks over the cream bulkhead; a live fire at the dado vent from 1.5 m and 4 m; a live
`NS_Hiss` at 4 m. Also owed from round 1: the windshield states from `PilotEye` in PIE (cracked, shattered, patched,
junk).

### F3 round 3

**[art-director, 16 Dec 2026]** PIE shots `Saved/Shots/F3/round3/` (colour and `_grey`) plus editor-operator's lamp
readings. **Verdict: F3 ships after one quick fix (R3-1).** No art-director re-review needed: editor-operator's pass
reading closes it.

| Round 2 item | Ruling |
| --- | --- |
| 1 `GoGreen_Lamp` | **Pass.** `_Ok` lit (80-91, 210-218, 164-174), AUTO (78, 216, 169): G highest, R under 120, B about 45 under G. Both read green and brighter than the unlit legend dot (22, 147, 111); `_Ok` and AUTO match |
| 2 Dented wall | **Pass.** At 6 m in grey: a mid-dark faceted patch, light cream rim, creases to the edge; clearly not Intact, clearly not the near-black spiky hole |
| 3 Dial dart | **Pass.** One solid dart at 90 cm; no wrench read |
| 4 Junction box glow | **Pass** for the box (the blob was the ReadyButton, now moved). The moved cap is R3-1 |
| 5 Sparks | **Pass.** Ink-backed stars read on the slate panel and the black box mouth, colour and grey; 50/50 mix shows |
| 6 Hiss | **Pass.** Ink streaks read on cream at 4 m, Starlight ones on the hole |
| 7 Fire | **Pass.** Big orange / red / white spikes in front of the vent; smoke starts above the flame tips and no longer hides the fire. In grey the flames are the lightest shape on the slate dado |
| 11 Wisp | **Pass.** It climbs as a chain; latch and fuse clear (covers ENGINE BAY, accepted round 1) |
| Windshield (owed) | **Pass.** Cracked, shattered, patched and junk all read from `PilotEye`; middle pane clear in cracked / shattered / patched |

**Fix before the F3 PR**

| # | Change | Owner |
| --- | --- | --- |
| R3-1 | **ReadyButton cap: Go Green lamp.** It is the brightest thing in every engine bay frame, cyan-white with a halo on the cream wall, and in grey it out-shines the sparks (`eb_Dented_sparks_b_grey`). Green there means "go", so it follows the lamp rule. Mesh `SM_Ctrl_Button_Cap_Green` (`build_first_playable.py` line 763): its swatch `GoGreen_Glow` to **`GoGreen_Lamp`** (cell 23). Material slot 0 of that mesh to **`MI_Palette_Lamp`** in `import_to_unreal.py` (as for `SM_FlightDeck_AutoCap_On`). Both together: the cell alone on `MI_Palette` 6x still clips. The mesh is shared (`ALaunchReadyButton`, `APreflightCheckButton` signed cap, the arrival button), and every lit green cap should match. Rebuild, re-import that mesh. **Pass:** lit cap centre pixel G highest, R under 120, B at least 25 under G, no halo on the wall. | pipeline-artist (cell, material slot); editor-operator (re-import, one reading) |

**Can wait (polish pass):** round 2 items 8, 9, 10 unchanged, plus:

| # | Change | Owner |
| --- | --- | --- |
| 12 | **Fire smoke at 4 m reads as a stacked rock column** taller than the fire (`fire_live_4m`). `NS_Fire_Small` `Smoke`: give it the wisp's 70/30 slate / light mix and fade the size back down over the last third of life (2.0 to 1.2), so it thins as it rises. Same caps | editor-operator |
