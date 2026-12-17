# Art brief: inside repairs (milestone 4F, stage F5)

**For:** pipeline-artist (meshes, textures, placeholder sounds). Also read by gameplay-coder (states, needles, sockets,
FX parameters), physics-netcode (collision, mass, centre of mass, which props fit through a hole) and editor-operator
(Niagara, placement, the in-game checks).
**From:** art-director, 17 Dec 2026. **Status:** brief, nothing built.
**Spec:** `Docs/ShipFlightDamage_Plan.md` "F5 spec: inside repairs", mostly F5.2 (tools), F5.4-F5.9 (the jobs), F5.11
(labels and PA) and F5.19 (the art list).
**Style:** `Docs/ArtStyle.md`: "Damage and repair" (including the new "Repairs (F5)" rules written with this brief),
"Material and shader rules", "Damage lamps", "Brand and voice in the art", "Gibby placeholder".
**Kit conventions:** `Art/FirstPlayable/README.md`, `Docs/Art/DamageZones_Brief.md` and `Docs/Art/FlightDeck_Brief.md`:
one slot `MI_Palette`, roughness comes with the swatch, Blender metres +Z up, sibling meshes for states, `Asset.socket`
(socket frames as stated, Unreal flips Y), `bm_text` with `res=3` for short lines, `badge`, UCX via `Asset.col()`, mesh
decals 2 mm proud, mesh particles only. Only differences are written below.
**Golden assets to compare against:** `SM_Fuel_Nozzle` (a 1.5x hand tool: Hi-Vis grip, chunky bevels), `SM_Bag_Suitcase`
(a grabbable prop: one UCX, Hi-Vis handle), `SM_Zone_WallPanel_Patched` (the plate the prop must match), `SM_Zone_JunctionBox_*`,
`SM_Zone_TieDown_Popped`, `SM_HullBoard_Lens_Hole`, `SM_FX_Spark` and `SM_FX_Puff` (mesh particles).
**Layout sketch:** `Docs/Art/InsideRepairs_Sketch.png` (+ `_Gray`), made by `Docs/Art/inside_repairs_sketch.py`: the
locker's front elevation, the five tools in colour and as silhouettes, the new steady lens, foam and zap colours, and the
grey value of every swatch used. Not a game asset.

## What F5 needs, at a glance

| Thing | Assets | Priority |
| --- | --- | --- |
| Repair locker | `SM_RepairLocker`, `SM_RepairLocker_Reel` | Must |
| Patch plate | `SM_Tool_PatchPlate`, `SM_Tool_PatchPlate_Bead_01`..`_12`; rebuilt `SM_Zone_WallPanel_Patched`; `PatchSeat` socket on every wall panel and windshield overlay; rebuilt `SM_Zone_Windshield_Patched` | Must |
| Welder | `SM_Tool_Welder`, `SM_Tool_Welder_Needle`, `SM_Tool_WelderCable`; `NS_WeldArc`, `NS_WeldDone` | Must |
| Duct tape | `SM_Tool_TapeRoll`, `_Low`, `_Empty`; rebuilt `SM_Zone_WallPanel_Taped`; `SM_Zone_TapeFlap`; `SM_Zone_Windshield_Taped`; `SM_FX_TapeStrip`; `NS_TapePeel` | Must |
| Wrench | `SM_Tool_Wrench` | Must |
| Extinguisher | `SM_Tool_Extinguisher`, `SM_Tool_Extinguisher_Needle`, `SM_Tool_ExtinguisherBracket`; `SM_FX_Puff_Foam`, `SM_FX_Puff_FoamBlue`; `NS_FoamJet`, `NS_Steam`; `User.Size` on `NS_Fire_Small` | Must; Should: `SM_Decal_FoamSplat_Floor`, `T_UI_FoamSplat` |
| Junction box | F3 meshes reused; `SM_FX_Bolt`; `NS_Zap` | Must; Should: `NS_SmackPuff`, `NS_ZapFrizz`; Could: `SM_Zone_ZapCard` |
| Popped tie-down | `SM_Zone_TieDown_Bolted` | Must |
| Air leak | `NS_Draft`; `User.Mode` whistle emitter on `NS_Hiss` | Must; Could: `SM_FX_Paper`, `NS_PaperBits`, `SM_Cabin_OxygenBag` |
| Hull board | `SM_HullBoard_Lens_HoleHeld` (steady red: a held hole) | Must |
| Signage | All baked into the meshes above; Should: `SM_Poster_PatchItUp` | |
| Sounds | 31 placeholder SFX in `Tools/Audio/synth_sfx.py`, four PA lines | Must (Should rows marked) |
| Palette | **No new cells.** Everything uses cells 0-25 | - |

## Calls made in this brief (Jake away; each is recorded in `Docs/ArtStyle.md` and can be overruled)

1. **The extinguisher is Shuttle Orange, not red.** Hazard Red means danger, fire and alarm; the extinguisher is the
   fix, a tool you grab. Orange is the airline's own colour (this is a Gopher Spacelines branded can), it sits next to red
   so the "fire extinguisher" instinct still fires, and the classic can silhouette (tall can, carry handle, horn) does
   the rest. Its wall sign carries a small Hazard Red flame triangle, because that sign is about fire.
2. **Every tool has its own body colour, and Hi-Vis only where the hand goes.** Plate slate, welder teal, tape Regolith
   grey, wrench chrome, extinguisher orange: "who has the welder?" is answered across the cabin by colour and by
   silhouette. Each tool carries Hi-Vis on its grip or handles only (the fuel nozzle's rule).
3. **The shadow board is slate with cream halos.** Each tool hangs on a filled Hull Cream silhouette 1.2 cm bigger than
   the tool: with the tool home it is a cream outline round it (it pops off the dark board, like a cartoon outline);
   with the tool out it is an empty cream shape that says "the welder is missing".
4. **Electricity is white, never blue.** The plan's "blue flash" on a zap would be Signal Blue (reserved: information,
   objectives) or a new blue next to it. Zaps and the weld arc are Starlight glow with zigzag lightning bolts (the 60s
   cartoon bolt, as on the junction box's danger sticker), Ink-backed so they read on cream.
5. **Foam is white and pale blue.** Starlight and Earth Sky lit puffs (Earth Sky's role widens to "cold and foam"). White
   alone vanishes on the cream walls, exactly the F3 hiss-line trap; the pale blue reads on cream, the white on slate,
   and blue against fire says "this puts it out".
6. **No brightness flashing above 3 Hz anywhere,** effects and screen overlays included (the lamp rule, widened). The weld
   arc "crackles" by size and rotation, never by switching on and off; the arc glare fires at most once every 4 s per
   viewer; the zap flash is a single 0.1 s flash.
7. **A held hole gets a steady lens of its own:** `SM_HullBoard_Lens_HoleHeld`, the red triangle with an Ink tape bar
   instead of the "!". Blinking `_Hole` = leaking (act now), steady `_HoleHeld` = taped or plugged (held, for now).
8. **The welded patch looks exactly like the plate you carried.** The prop seats on a new `PatchSeat` socket (the baked
   plate's own transform); a crooked stuck plate snaps square on the final clank; `_Patched` loses its two tape strips
   (the weld now goes all the way round). The prop's Hi-Vis handles vanish under the weld-done puff, because a welded
   plate is no longer something you can grab.
9. **The windshield's patch becomes the standard plate.** F5 welds the same 60 cm prop on the shattered pane, so
   `SM_Zone_Windshield_Patched` is rebuilt with it (the F3 40 x 46 taped plate retires).
10. **When tape peels, it goes out the hole.** The strips pop off and are sucked into the hole: the joke, and a clear "the
    leak is back".
11. **The popped tie-down's D-ring stays Hi-Vis** (as built in F3): it is the wrench's use target. Popped vs fixed reads by
    shape: the spike in the floor goes flat, with a bolted splice plate.

## Shared rules for the five tools

- **Pivot = where the hand holds; +X = the working direction** (what points where you look), +Z up, like `SM_Fuel_Nozzle`.
  The plate is the one exception (its pivot is its seat, see section 2).
- **1.5x where the hand goes:** grips, handles, levers and dials at 1.5x; the overall sizes are the spec's (they already
  include it).
- **Smooth bevels** (manufactured), 12-16 segments on curves, 12 on screws and pucks. No damage geometry on the tools.
- **Collision:** simple UCX (boxes and convex hulls), handles and small bits left out. Masses below are the spec's; physics
  sets them as mass overrides. Bodies thinner than 4 cm get CCD (physics-netcode; `Docs/Gotchas.md` "Thin floating collision").
- **Fits through a hole** (spec F5.9: bounding radius under 20 cm goes out, over plugs). As built, the tape (7) and the
  wrench (17.5) must fit; the plate (43), welder (about 24) and extinguisher (about 28) must plug. Pipeline-artist prints
  each tool's bounding radius from the pivot's bounds centre in the README; the wrench must stay at or under 18.
- **In first person** the held tool sits at the bottom of the frame: the crosshair and the thing being worked on stay
  visible (see each tool's "In hand"). Gameplay-coder sets the hold offset per tool; the numbers here are the target.
- **Labels:** each tool carries its name and at most one joke line, never on a Hi-Vis part and never on a dial face.

## 1. The repair locker: `SM_RepairLocker`, `SM_RepairLocker_Reel`

**Purpose:** where every inside repair starts ("patch plate and welder in the repair locker, starboard, mid-ship"). Found
from anywhere in the cabin in a glance; what is missing is read at a glance too.
**Style:** a 60s workshop shadow board: a slate board with a chrome edge, each tool on its cream silhouette, a cream
header sign above, a plate rack below. The board is built round the hold's porthole (somebody sawed a hole in it).
**Frame and pivot:** the wall frame of `DamageZones_Brief.md` section 3: pivot at floor level on the wall's inner face at the
bay centre (the porthole's axis), **+X along the ship, +Y into the cabin, +Z up**. Placed like `CabinStarboard`'s panel
(yaw -90 on the starboard wall; check that the board faces into the ship). With that yaw, local **+X points to the nose**,
and seen from the cabin **+X is on the viewer's left** (the sketch is drawn that way). The welder and its outlet are on the
+X (nose) end, so the cable reaches the windshield.
**Placement (editor-operator):** starboard wall, bay **y -900** (both levels): world (+200, -900, 35). Clear of the seat rows
(x +100, y -950 on the passenger level: the seat's outer edge is 50 cm from the board) and of `Check_Cart` (bay -1100).
The 8 m rule (F5.2) by my measure: from `CableOutlet` (about world (+195, -979, 109)) CabinPort's hole is 4.1 m, Hold's
4.8 m, CabinStarboard's 1.6 m and the windshield hole about 6.3 m, all inside 8 m. If the outlet ends up on the aft end
(a flipped placement), the windshield is 7.9 m: too close to the limit, so mirror the build instead. editor-operator
confirms in the level.

| Part | Build (cm, wall frame) | Swatch |
| --- | --- | --- |
| Board | x -90 to +90, z 10 to 140, 3 thick, 1 off the wall (y 1-4), corner r 6, bevel 1. A 1.5 wide strip round the front edge, 0.5 proud | `PanelSlate`; strip `ChromeTrim` |
| Porthole cut-out | Circle r 31 through the board at (x 0, z 110), round the hold's porthole ring (outer r 27.5). If the ring sits behind the board's front face, the cut edge gets a 1 cm `ChromeTrim` lip so the hole looks deliberate | - |
| Header sign | On the wall's first arc facet (tilted back 7.5 deg), z 145 to 167: `HullCream` plate 110 x 22 x 1.5, corner r 4, `PanelSlate` 1.5 lip. G badge r 7 at x +45 (the reader's left). **REPAIR KIT** (Ink, cap 9) and under it **TOOLS ARE COUNTED. (BY GIBBY.)** (Ink, cap 2.4) | as stated |
| Plate rack | A `HullCream` back panel x +-35, z 14 to 74, 0.5 proud of the board (so three slate plates read on it). A `PanelSlate` tray x +-37, y 4 to 22, z 10 to 16, with a `ChromeTrim` front lip; three `ChromeTrim` divider rods r 0.6, 8 tall. Stencil **PATCH PLATES** (`HullCream`, cap 3) on the tray front. The plates stand in it, leaning back 6 deg, front face (stencil, handles) to the cabin | as stated |
| Power outlet | `HullCream` plate 14 W x 18 H, corner r 2, at x +79, z 62 to 80, 0.5 proud: a chunky round socket (`ChromeTrim` ring r 3.5, `Ink` r 2.6) at z 74, **SHIP** / **POWER** (Ink, cap 1.8) under it | as stated |
| Welder hooks | Two `ChromeTrim` J-hooks (rod r 0.8, 8 tall, 5 out) at x +80 and +58, z 114 to 122. The welder lies across them, tip toward -X (the porthole), grip down | `ChromeTrim` |
| Wrench pegs | Two `ChromeTrim` pegs r 0.9 x 4 at x -52, z 104 and 128: the wrench hangs upright, jaw up, ring end on the lower peg | `ChromeTrim` |
| Tape peg | One `ChromeTrim` peg r 3 x 7 (fits the roll's core) at x -74, z 122 | `ChromeTrim` |
| Tape card | `HullCream` card 18 x 12 at x -75, z 98 to 110: **GIBBY-GRIP** (Ink, cap 2.0) / "HOLDS FOR UP TO A MINUTE" / "OR YOUR TAPE BACK" (Ink, cap 1.0) | as stated |
| Halos | A filled `HullCream` silhouette 1.2 cm larger than each tool, in its home pose, 1 mm proud of the board: welder, wrench, tape (a circle r 8.2) | `HullCream` |
| Spare welder | A welder halo with no welder (x -40 to -85, z 35 to 66), with a taped card over it: `HullCream` 28 x 10, **SPARE WELDER** (cap 2.0) / **ON ORDER** (cap 3.0), Ink; two `Regolith` tape tabs | as stated |
| Property stencil | **PROPERTY OF** / **GOPHER SPACELINES**, `HullCream`, cap 2.0, bottom left as read (x +63, z 13 to 20) | `HullCream` |

**`SM_RepairLocker_Reel`** (Should spin, Must exist): a cable drum at socket `Reel` (x +60, z 38). `ChromeTrim` flanges r 16 x 1, a drum of
wound cable r 13 x 8 in `ShuttleOrange` with six `Ink` groove rings, an `Ink` hub r 4, a `PanelSlate` crank arm with an
`Ink` knob (not Hi-Vis: nobody uses it). Pivot at the axle on the board face, +X along the axle (out of the board).
Gameplay-coder may turn it about +X by the cable paid out: one turn per 82 cm (2 pi x 13).

**Sockets** (+X out of the board into the cabin, +Z up, unless stated):

| Socket | Where | What goes there |
| --- | --- | --- |
| `Home_Plate_1`, `_2`, `_3` | The three rack slots, front to back (1 is taken first) | `SM_Tool_PatchPlate` pivot (its seat point, section 2), +X = the plate's front, leaning back 6 deg |
| `Home_Welder` | The welder's grip on the hooks (about x +70, z 103, y 9) | `SM_Tool_Welder` pivot |
| `Home_Wrench` | About x -52, z 116 | `SM_Tool_Wrench` pivot |
| `Home_Tape` | On the peg, x -74, z 122, y 7.5 | `SM_Tool_TapeRoll` pivot; the roll's +X (badge side) out of the board |
| `CableOutlet` | The outlet's socket centre | `UHoseTetherComponent` anchor (9 m) |
| `Reel` | x +60, z 38, on the board face | `SM_RepairLocker_Reel` |

Pipeline-artist sets every `Home_*` socket by placing the real tool mesh in the build file and reading its pivot, so the
halos and the sockets agree.

**Collision:** **two** UCX boxes (the spec says one; see "Clashes"): the board slab (x +-90, y 0 to 4, z 10 to 140) and the
plate tray (x +-37, y 4 to 22, z 10 to 16). Every tool in its home pose stays at least 1 cm clear of both, so a tool that
unlocks never starts inside a collider. Header, outlet, hooks, pegs and reel: none.
**Tris:** 2,500 (most of it baked text); reel 300.
**Grey:** the slate board (82) on the cream wall (235) is the strongest dark shape on the starboard wall, so it is found
from the cabin door. On the board every tool reads by its cream halo (235 against 82); the slate plates (82) read on the
cream rack back. Header: Ink on cream.
**In game (editor-operator):**
- From the cargo door end and from the flight deck door, colour and grey: the locker is found within 2 s; REPAIR KIT
  reads at 6 m.
- All tools home: each sits on its halo (an even cream rim, no tool floating off its outline by more than 1 cm). Take the
  welder and the wrench out: the empty cream shapes read from 4 m.
- No tool jumps when grabbed or when it snaps back (Should: the 30 cm snap-home).
- Cable home: the short loop from the outlet to the welder hangs clear of the board, not through it.

## 2. The patch plate: `SM_Tool_PatchPlate` (crooked and welded)

**Purpose:** the inside fix for a hole. Carried by one crew member, held on the hole (or left stuck there by its magnets)
and welded by another. Must look identical to the plate baked into `SM_Zone_WallPanel_Patched`.
**Shape:** square = structure: a flat slate square with soft corners and two Hi-Vis carry handles.
**Pivot: the seat point:** the centre of the plate's back, in the plane where the pucks touch the wall. +X out of the front
face (the stencil side: toward the cabin when seated, toward the holder when carried), +Z up the plate, +Y across. So when
seated, pivot = the wall's `PatchSeat` socket and nothing needs an offset.

| Part | Build (cm, plate frame) | Swatch |
| --- | --- | --- |
| Plate | 60 (Y) x 60 (Z) x 1.2 (X 1.5 to 2.7), corner r 4, bevel 0.3. Built by the **same function** as the plate in `_Patched` and `_Riveted` | `PanelSlate` |
| Stencil | On the front, centred: **TEMPORARY PATCH** (cap 3.5) / **WARRANTY VOID IF HIT** (cap 1.6), as in `_Patched` | `HullCream` |
| Magna-Corner pucks | Four discs r 3 x 1.5 (X 0 to 1.5) on the back at (y +-25, z +-25), 12 segments | `ChromeTrim` |
| Carry handles | Two upright bar handles (1.5x) at y +-25: bar r 1.5, 14 long (z -7 to +7) on two posts 3 proud (X 2.7 to 5.7), rounded | `HiVisYellow` |

**Weld bead (12 progress meshes):** `SM_Tool_PatchPlate_Bead_01` to `_12`, all at the plate's pivot. Together they are the
`_Patched` bead (faceted `ChromeTrim` lumps r 0.8 about every 4 cm round the plate's edge, about 58 lumps), cut into 12
runs of about 5 lumps each, in order from the **bottom-left corner along the bottom edge** and counter-clockwise as seen
from the front (the bead starts where the holder's hands aren't). Same lump positions as `_Patched`, built by the same
function. Code shows `_n` when the zone's weld progress reaches n / 12. The 50 % "tacked" point is six runs: the bottom
and right edges.
**Sockets:** `Grip_L`, `Grip_R` at the handle bars (+X out of the front); `Bead_01` to `Bead_12` at the leading end of each
run, +X out of the front (where the arc sits while that run is being laid).
**Collision:** one UCX box 60 x 60 x 2.7 (X 0 to 2.7: plate and pucks; handles left out). **Mass 4 kg.** CCD on (2.7 cm thin).
Bounding radius about 43: it plugs a hole, never goes out.
**Tris:** 600 for the prop; 60 per bead run (720 for all twelve).

**The three looks:**

| Look | What it is | How |
| --- | --- | --- |
| **Held square** | A crew member holds it on the hole | The server pins the prop at the wall's `PatchSeat` exactly (gameplay-coder / physics-netcode). It is already in the baked plate's pose |
| **Crooked (stuck)** | Let go: the magnets keep it on the hole, crooked | The prop at `PatchSeat`, then turned 4-12 degrees about its +X (the seat normal), the angle from the mission's random stream, replicated. Under 50 % welded it falls off on any felt kick (spec F5.4). (Should) a near miss gives it a 0.3 s rattle, 2 mm at 6 Hz, so "that was close" shows |
| **Welded** | 100 %: the wall shows `_Patched` | Order on every machine: a crooked plate first snaps square to `PatchSeat` over 0.12 s (the big clank), then `NS_WeldDone` fires at the plate centre, then the prop hides and the zone shows `_Patched`. Only the Hi-Vis handles and the last bead run change, hidden by the puff |

**Changes to the F3 meshes (pipeline-artist, section 9):**
- `SM_Zone_WallPanel_Patched`: **remove the two `Regolith` tape strips** (the weld now goes all the way round). Nothing else
  changes. `_Riveted` already has no tape.
- **New socket `PatchSeat` on every `SM_Zone_WallPanel_*`** (all six including `_Taped`, same transform): the pose of the
  baked patch plate's back-centre in `_Patched` (the hole point on the plate face, turned 4 degrees), +X out of the panel
  into the cabin, +Z up the slope then turned 4 degrees about +X. Read it from the `_Patched` build, do not retype it.
- `SM_Zone_Windshield_Patched` **rebuilt** (call 9): `_Shattered` with the standard plate (the same function: plate, pucks,
  stencil, full bead; no handles) seated at a new socket `PatchSeat` over the opening at deck (y -90, z 150), on the
  cabin side of the glass, its back touching the crack meshes (X -0.3, cabin side), +X toward the cabin, turned 4
  degrees. The 60 cm plate spans y -60 to -120: it rests on the mullion and the outer frame. The F3 40 x 46 plate and its
  four tapes go; keep the two tapes across the centre-pane cracks at the right edge (they were there before the patch).
  The middle 60 cm of the centre pane stays clear. `PatchSeat` also goes on `SM_Zone_Windshield_Shattered` and
  `SM_Zone_Windshield_Taped`. Budget 1,300.

**Grey:** the slate plate (82) on the cream panel (235): 153 apart; on the open hole the plate is lighter than the void
(82 against about 25). Hi-Vis handles (202) on slate: 120. Chrome bead (208) on slate: 126.
**In hand:** carried face toward you (stencil and handles to the camera, pucks to the world). Target hold offset: the
plate's top edge about 5 degrees under the crosshair, centred, so the player sees the hole they are aiming at over it.
Seating at the hole lifts it into place.
**In game (editor-operator):**
- One frame before and after 100 % (held square, then crooked): nothing moves except the handles, the last bead run and
  the puff. Any jump of the plate or the stencil over 0.5 cm is a fail (fix `PatchSeat`, not the meshes).
- Stuck at 4 and at 12 degrees, seen from 3 m: visibly crooked against the panel's square edge lip.
- The bead's steps read from 1.5 m; at 50 % the bottom and right edges are beaded.
- On the shattered windshield: the welded plate covers the opening, the reticle area is clear, the pane is blind.
- Grey: the plate reads on the panel and on the void; the handles read on the plate.

## 3. The welder "Spark-O-Matic Jr.": `SM_Tool_Welder`, `_Needle`, `SM_Tool_WelderCable`

**Purpose:** the second half of the patch, on a 9 m cable from the locker (spec F5.4). The cable is the comedy: it is
always a little too short.
**Style:** a 60s kitchen appliance that welds: a teal molded body like a stand mixer, a pistol grip, a chrome gooseneck
torch, a round dial on top. Round body (friendly), a pointed tip (the arc is the danger).
**Pivot:** the grip centre. **+X along the torch** (where you look), +Z up. Overall about 45 cm, butt to tip.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Grip | Rounded cylinder r 4.2 x 18 (1.5x, the fuel nozzle's grip), tilted back 15 deg, z -11 to +6 | `HiVisYellow` |
| Body | Molded capsule-box 22 long (x -11 to +11) x 11 wide x 13 tall (z 4 to 17), bevel 3 | `CabinTeal` |
| Stripe | Band 2 wide round the body at z 9 to 11 | `ShuttleOrange` |
| Name plates | Both sides, 9 x 2.5: **SPARK-O-MATIC JR.** (cap 1.1) | `ChromeTrim` plate, `Ink` text |
| Stencil band | Top rear of the body (x -10 to 0), where the holder looks down at it: **EYE PROTECTION RECOMMENDED.** / **NOT INCLUDED.** (cap 1.0 / 1.2) | `HullCream` band, `Ink` text |
| Dial | Top front, its face tilted 30 deg back toward the holder's eye: bezel r 4.5 (1.5x), face r 3.6. `HazardRed` band 0-11 % with an Ink triangle (the last metre of cable), `GoGreen` band 50-100 % with an Ink dot (the dial rule: red and green only), five Ink ticks, **CABLE** (Ink, cap 0.8) under the hub | `ChromeTrim`, `HullCream`, as stated |
| Torch | Gooseneck tube r 1.4 from the body front, curving 25 deg down, then an insulator cone (r 2.2 to 1.0, 5 long) and a tip r 0.8 x 1.5 | tube and tip `ChromeTrim`, cone `Ink` |
| Trigger | Under the body, in front of the grip | `Ink` |
| Strain relief | Collar r 2 x 4 at the body's back (x -14, z 11); the cable leaves along -X | `Ink` |

**`SM_Tool_Welder_Needle`:** a tapered Ink needle 3.2 long with a chrome hub cap r 0.5, at socket `Needle`, turning about its
+Z. Angle as the dial family: **`angle = 135 - 270 x slack`**, slack = (900 - cable length in cm) / 900 (1 = coiled at
home, 0 = at the end; UE yaw `-135 + 270 x slack`, see the hull dial note in `Docs/Gotchas.md`). 30 tris.
**`SM_Tool_WelderCable`:** one metre along +X, pivot at the start (the `SM_Fuel_HoseSegment` convention, so
`UHoseTetherComponent` draws it with `EHoseMeshAxis::X`): `ShuttleOrange` 8-sided cylinder r 1.4, one `Ink` band 3 cm wide
(r 1.55) at x 50, so its sag and length read on the floor. 50 tris. The 60s orange extension cord.
**Sockets:** `Grip` (the pivot); `Tip` at the torch tip, +X along the torch (the arc and spark shower without a plate, the
glare origin); `CablePoint` at the strain relief, +X pointing out the back (the tether's hose point); `Needle` at the dial
hub, +Z out of the face, +X = 12 o'clock.
**Collision:** two UCX: a box round the body and grip (x -14 to +11, y +-5.5, z -11 to +17) and a box along the gooseneck
(about 25 x 4 x 6, following the bend). **Mass 3 kg**, centre of mass in the body. Bounding radius about 24: plugs.
**Tris:** 1,200, needle 30, cable segment 50.
**Grey:** teal body (104) on the cream wall (235): 131; on the slate board the cream halo does the work. Orange cable (145) on
the slate floor (82): 63; on teal carpet (104) only 41, which is why the cable carries Ink bands. Ink needle on the cream face.
**In hand:** the torch points along the view, the body sits at the bottom right with the dial and stencil facing the eye.
Target: the tip about 10 degrees below and right of the crosshair at full reach, so the arc and the bead are seen past it.
**In game:** the dial reads from the eye (needle in the red at 8.5 m, in the green near the locker); the cable reads on
the floor of both levels in grey; walking past 9 m, the welder swings back toward the locker with the cable visibly taut.

### Weld effects

**`NS_WeldArc`** (at the active `Bead_n` socket of a seated plate while someone welds; at the welder's `Tip` when there is
no plate in front, with `User.Shower` = 1):
- `Core`: one `SM_FX_Spark` (Ink-backed, `Starlight_Glow`) at scale 4 (12 cm), camera-facing, a new random roll every frame
  and a scale jitter of +-20 %. It never switches off and on: the crackle is shape, not brightness (call 6).
- `Sparks`: 50/50 `SM_FX_Spark` and `SM_FX_Spark_Orange`, 25 per s, 150-350 cm/s in a 70 degree cone round +X, gravity
  -980, life 0.3-0.5 s, scale 1.5 to 0. Max 16.
- `Fume`: `SM_FX_Puff` (slate), 3 per s, r 2 to 8, rising 40 cm/s, life 1.0 s. Max 4.
- Optional light, **off by default:** Starlight point light, radius 250, no shadows, intensity jitter at most +-10 %, never off.
- `User.Shower` = 1 (welding nothing): no core, sparks at 40 per s from `Tip`: the harmless shower.
- Cap 22.

**`NS_WeldDone`** (one shot at the plate centre at 100 %): `Ring`: 10 `SM_FX_Puff_Light` round the plate edge, thrown
outward at 80 cm/s, scale 0.5 to 1.5 to 0 over 0.5 s; `Flash`: one `SM_FX_Spark` at scale 8, 0.08 s; `Sparks`: 12 (50/50).
Cap 23. It covers the handles vanishing and the crooked plate's snap.

**Arc glare (gameplay-coder, local, Should):** a flat `Starlight` full-screen overlay, 35 % at its peak, falling to 0 over
1 s, when the viewer first looks at a live arc within 3 m; not again for that viewer for 4 s while they keep looking;
off with the reduced-shake option. Never a pulse.

## 4. Duct tape "Gibby-Grip": the roll and tape on a hole

### `SM_Tool_TapeRoll`, `_Low`, `_Empty` (sibling meshes, one pivot)

**Purpose:** the crisis tool: four quick, weak patches a roll. Small enough to go out a hole (it should).
**Pivot:** the roll's centre. **+X along the roll's axis** (the badge side is +X), +Z up.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Tape | Annulus r 3.8 to 7.0 (full), 5 wide, 16 segments, flat sides, small bevel | `Regolith` |
| Core | Tube r 3.3 to 3.8, 5 wide (the grab cue: it is where your fingers go) | `HiVisYellow` |
| Core inside | r 3.3 bore | `PanelSlate` |
| Tail | A loose end 5 wide x 6 long hanging off the outer face, two-sided | `Regolith` |
| Print (+X side) | G badge r 1.4 at the top of the annulus; **GIBBY-GRIP** (Ink, cap 1.1) along the bottom chord | badge swatches, `Ink` |

| Mesh | Shows when | Change | Tris |
| --- | --- | --- | --- |
| `SM_Tool_TapeRoll` | 4-2 tapings left | as above | 400 |
| `SM_Tool_TapeRoll_Low` | 1 left | tape annulus to r 5.5 | 350 |
| `SM_Tool_TapeRoll_Empty` | 0 left | the core only, with the tail stuck to it | 150 |

**Collision:** one UCX convex cylinder (12 sides) per sibling matching its own outer radius (7 / 5.5 / 3.8) x 5. **Mass
0.5 kg.** It rolls on its edge in a bank, on purpose. Bounding radius 7 (full): it goes out a hole. physics-netcode: the
sibling swap happens on a use, while the roll is held.
**Grey:** Regolith tape (192) on the slate board (82): 110; the Hi-Vis core (202) reads in its middle. On a cream wall the
roll is a mid-light ring on near-white: the halo is not needed there.
**In hand:** badge side to the camera, bottom right of the frame; the hole under the crosshair stays clear.

### Tape on a hole

- **`SM_Zone_WallPanel_Taped` (rebuilt):** as built (petals 1.2 proud under five 6 cm `Regolith` strips in a hash), but the
  baked 8 cm flap is **removed** and becomes `SM_Zone_TapeFlap` at a new socket `Flap` (the root of that strip's loose
  end). Add `PatchSeat` (section 2). Budget 700.
- **`SM_Zone_TapeFlap`:** the loose end of a strip, 6 wide x 8 long x 0.2, two-sided, `Regolith`. Pivot on the hinge line
  (where it leaves the panel), +X along the flap toward its free end, +Z out of the panel. Code: resting at 20 degrees
  lifted about its +Y; after 50 s (spec F5.5: "a loose flap starts to flutter") it flutters between 15 and 55 degrees on a
  random 4-6 Hz wobble while the whistle creeps back. 12 tris, no collision.
- **`SM_Zone_Windshield_Taped`** (new, the plan's "taped overlay for the windshield hole"): `_Shattered`, plus five
  `Regolith` strips 5 wide and 22-30 long criss-crossed over the opening at deck (y -90, z 150), all inside the right side
  pane (y -66 to -119): none on the centre pane. Strips sit 0.2 in front of the crack meshes (cabin side). Sockets `Hole`
  (as `_Shattered`), `PatchSeat`, `Flap` (on the fifth strip). Budget 600.

**State map (gameplay-coder):** wall zones taped show `_Taped` + `SM_Zone_TapeFlap` at `Flap`; the nose taped shows
`_Taped` (windshield) + the flap. The board lens is `_HoleHeld` (section 10). Taping progress (the 3 s hold) is the prompt
bar and five `TapeRip` sounds, one every 0.6 s; the panel swaps at 3 s. (Should, later: five strip meshes that appear
one at a time; not in this pass.)

**`SM_FX_TapeStrip`:** a `Regolith` strip 6 x 25 bent into three flat segments (a curl), two-sided, 12 tris.
**`NS_TapePeel`** (one shot at `Hole` when tape peels, at 60 s or on any jolt): `Strips`: 5 `SM_FX_TapeStrip` from a ring
r 15, 100-180 cm/s out of the surface (+X) and sideways, spinning 180-360 degrees/s; after 0.25 s a point attraction to
the socket origin (strength about 1,200) pulls them back **into the hole**; each dies within 8 cm of the origin or at
1.2 s, shrinking 1 to 0.6. `Puffs`: 2 `SM_FX_Puff_Light`. Cap 7. Scale 0.7 on the windshield. The zone swaps back to
`_Holed` at the start of the effect.
**Grey:** Regolith tape (192) over the dark void reads as a light hash (passed in F3 round 2). The flap lifts out of the
panel's outline in profile.
**In game:** at 50 s the flap's flutter is seen from 3 m; at 60 s the strips fly off and into the hole, visibly; the
windshield tape leaves the middle of the centre pane clear from `PilotEye`.

## 5. The wrench: `SM_Tool_Wrench`

**Purpose:** sure but slow (fuse 3 s, rail bolts 3 s), shared with F6 outside ("who has the wrench?"), and small enough to
go out a hole ("Lost overboard: wrench").
**Style:** a chunky 60s combination wrench at 1.5x: a box-end ring and an open jaw in chrome, the middle dipped in Hi-Vis.
Reads as "wrench" from any side.
**Pivot:** the grip centre. **+X toward the open jaw**, the wrench lying flat in XY, +Z out of its flat face.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Shank | x -17.5 to +17.5 overall, 3.6 wide x 2.4 thick, rounded edges | `ChromeTrim` |
| Grip | Dipped sleeve x -12 to +6, 4.4 x 3.0, rounded | `HiVisYellow` |
| Open jaw | x +10 to +17.5, 7.5 wide, opening 3.2, turned 15 deg (the classic offset) | `ChromeTrim` |
| Ring end | Ring r 3.4 outer / 1.8 inner at x -15, 12-sided bore | `ChromeTrim`, bore `PanelSlate` |
| Tag | A split ring through the ring end and a `HullCream` tag 6 x 3.5 x 0.3 hanging **along** the handle (not past the end): **IF FOUND** / **RETURN TO GIBBY** (Ink, cap 0.9) | `ChromeTrim`, `HullCream`, `Ink` |

**Sockets:** `Grip`; `Jaw` at the jaw's mouth, +X out of it; `Lanyard` at the ring (F6 clips its lanyard there).
**Collision:** two UCX boxes: shank and grip (35 x 4.4 x 3.0) and the jaw head (7.5 x 7.5 x 2.4). **Mass 1 kg.** CCD on.
Bounding radius at most 18 including the tag: it must go out a hole.
**Tris:** 500.
**Grey:** chrome (208) and Hi-Vis (202) are close in grey: the wrench reads by silhouette and the cream halo on the board,
and on the slate floor (82) as a light shape. Silhouette: the jaw notch and the ring must both show from the side.
**In hand:** jaw forward along the view, bottom right; the tag visible but small.
**In game:** reads as a wrench on the floor at 4 m in grey; it fits through a hole (the server's radius test) and the
plate, welder and extinguisher do not.

## 6. The extinguishers: `SM_Tool_Extinguisher`, `_Needle`, `SM_Tool_ExtinguisherBracket`

**Purpose:** the fire fix: 12 s of foam, a needle that runs down, recoil that pushes you down the aisle. Two on the walls.
**Style:** a 60s Gopher Spacelines branded can: tall `ShuttleOrange` cylinder with a chrome dome and valve head, a cream
label band reading FIRE, a Hi-Vis carry handle and squeeze lever, a rigid chrome pipe to a black horn (call 1).
**Pivot:** the carry handle's grip centre. **+X = the horn's direction** (the jet), +Z up. The can hangs below the grip.

| Part | Build (cm, from the grip) | Swatch |
| --- | --- | --- |
| Can | Cylinder r 9, z -46 to -8, bevelled foot, 16 segments, a 2 cm foot ring at the bottom | `ShuttleOrange`; foot ring `ChromeTrim` |
| Dome and valve head | Dome r 9 to the valve head, z -8 to -1; valve head 8 x 8 x 7 | `ChromeTrim` |
| Label band | z -30 to -14 all round: **FIRE** (Ink, cap 6) on the +X and -X faces; on the -X face (toward the holder) under it **FOR FIRES ONLY.** / **NOT FOR FUN. (MOSTLY.)** (cap 1.4); G badge r 3 on the +X face | `HullCream`, `Ink` |
| Carry handle | Bar 12 long, r 1.6 (1.5x), z 0 to +3 (the pivot is its centre) | `HiVisYellow` |
| Squeeze lever | A bar above the handle, hinged at the back, rising 15 deg to the front | `HiVisYellow` |
| Pipe and horn | A rigid chrome pipe r 1.2 out of the valve head forward, then bending 30 deg down; a horn (cone 14 long, mouth r 5) pointing +X, mouth at about (+30, 0, -16) | pipe `ChromeTrim`, horn `Ink` |
| Gauge | On the valve head's -X face, tilted 45 deg up toward the holder: bezel r 3.5 (1.5x), face r 2.8, `HazardRed` 0-20 % (Ink triangle), `GoGreen` 85-100 % (Ink dot), Ink ticks | `ChromeTrim`, `HullCream` |

**`SM_Tool_Extinguisher_Needle`:** Ink needle 2.4 long with a chrome hub, at socket `Gauge`, about its +Z; `angle = 135 -
270 x charge / 12 s`. 30 tris.
**Sockets:** `Grip`; `Nozzle` at the horn mouth, +X along the jet (the jet, the "pfft", the recoil direction); `Gauge` at
the gauge hub, +Z out of the face, +X = 12 o'clock.
**Collision:** three UCX: a 12-sided convex cylinder r 9 from z -46 to -6, a box round the valve head and handle (x -6 to
+6, y +-4, z -8 to +5), a convex hull of the horn (8 points). **Mass 6 kg**, centre of mass low in the can (about z -28:
physics-netcode sets the offset so it hangs straight when held and lands near upright). Bounding radius about 28: plugs.
**Tris:** 1,400, needle 30.
**Grey:** orange (145) on the cream wall (235): 90; on its slate back plate (82): 63. The cream band with the Ink FIRE is the
strongest contrast on it and reads at 6 m. The Ink horn reads on everything.
**In hand:** the can below the frame's bottom right, the horn mouth in view pointing at the crosshair, the gauge visible
below the crosshair (the -X face, FIRE and the joke line face the holder).

### `SM_Tool_ExtinguisherBracket`

**Pivot:** on the wall's inner face at floor level, on the bracket's centre line; wall frame (+X along the ship, +Y into
the cabin, +Z up). One mesh, placed twice.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Back plate | 26 W x 62 H x 1.5, z 28 to 90, corner r 4, 1 off the wall | `PanelSlate` |
| Halo | The can's side silhouette (in its home pose), 1.2 larger, filled, 1 mm proud: an empty bracket says "something goes here" | `HullCream` |
| Foot cup | Ring r 10 x 4, z 28 to 32 | `ChromeTrim` |
| Clamp band | A C-band r 9.6, 3 tall at z 60, open 120 deg toward the cabin, on two slate arms | `ChromeTrim`, `PanelSlate` |
| Sign | `HullCream` 30 x 28 x 1 at z 96 to 124, `PanelSlate` 1.5 lip: an Ink extinguisher icon (the can's side silhouette, 10 tall) at the left; a small `HazardRed` flame triangle (side 6, Ink flame) at the top right (fire: its meaning); **FIRE** (Ink, cap 4.5) / **EXTINGUISHER** (cap 2.4); at the bottom **PLEASE RETURN AFTER FIRE** (cap 1.2) | as stated |

**Socket:** `Home_Extinguisher`: the can's grip pivot with its foot in the cup (about z 76, y 12.5), the can's +X along the
wall (+X wall frame) so the horn points along the wall, not into the aisle.
**Collision:** one UCX box round the back plate and foot cup (x +-13, y 0 to 3, z 28 to 90), clear of the racked can. The
sign has none.
**Tris:** 700.
**Placement (editor-operator; changes the spec's positions, see "Clashes"):** AFT on the starboard wall at about **y -565**
(between the y -500 porthole and the y -600 rib; the spec's y -480 lands on the porthole ring and beside the `ReadyButton`
at (+200, -445, 145)); FORE on the port wall at about **y -1365** (between the -1300 porthole and the -1400 rib, at the flight
deck door). Keep 5 cm clear of every porthole ring, rib and button. Both levels.
**In game:** both brackets are found from the cabin middle in colour and grey (orange can on cream, the sign above); the
halo shows when the can is out; FIRE reads at 6 m.

### Foam, steam and the fire's size

**`SM_FX_Puff_Foam`** (`Starlight`) and **`SM_FX_Puff_FoamBlue`** (`EarthSky`): the `SM_FX_Puff` icosahedron (r 10, flat
facets, 20 tris) on lit `MI_Palette`, so each puff shows a light and a shaded side (call 5).

**`NS_FoamJet`** (at `Nozzle`, while spraying; `User.Pressure` 0-1, set by code):
- `Foam`: 60 % `_Foam`, 40 % `_FoamBlue`, 40 per s x Pressure, 550-700 cm/s x Pressure along +X in a 20 degree cone (the
  spec's jet), drag 2.0 so they stop at about 3 m at full pressure, gravity -150, scale 0.15 to 1.0 (r 1.5 to 10) over
  the first 60 % of life and to 0 over the last 15 %, life 0.55-0.7 s, spin 90 degrees/s. Max 30.
- `Core`: `SM_FX_Streak` 15 per s at 700 cm/s, life 0.12 s, velocity-aligned, scale 1.2. Max 3.
- Code: Pressure 1.0 until the last 2 s of charge, then down to 0.4 (the jet visibly shortens); empty: 0.15 for 0.4 s,
  then off (the sad "pfft" droop).
- Cap 33.

**`NS_Steam`** (one shot at the fire's `Fire` socket, world up, when a fire goes out): 12 puffs, 70 % `SM_FX_Puff_Foam`,
30 % `SM_FX_Puff_Light`, rising 90-140 cm/s, spreading 30 cm/s, scale 0.3 to 2.0 to 0 over 1.2-1.6 s, spinning. Cap 12.
Light steam against the fire's dark slate smoke: the value change says "it's out".

**`NS_Fire_Small` gets `User.Size`** (editor-operator; default 1.0): multiplies every flame emitter's spawn rate and mesh
scale and the smoke's spawn height. Spread clock thirds (Should, spec F5.8): **0.75, 1.0, 1.3**. Foam shrinks it: Size x
(1 - 0.7 x foam fraction), never under 0.3, so the sprayer sees it working. One `FireWhoomph` each time it grows.

**`SM_Decal_FoamSplat_Floor`** (Should): a lumpy blob 60 x 40 of 10-12 rounded lobes, `Starlight` with three `EarthSky`
inner blobs, 2 mm proud, pivot at its centre, +Z up, 80 tris. Local cosmetic: one where the jet meets the floor (at most
every 0.5 s, at most 6 in the ship, the oldest removed), and one over a put-out fire's `Fire` socket (1 mm over the F3
floor scorch). Each lives 20 s, then shrinks to 0 over 2 s.

**`T_UI_FoamSplat`** (Should; Pillow, 512 x 512 RGBA, UserInterface2D): three lumpy `Starlight` blobs with `EarthSky`
inner shading and a 6 px `Ink` outline, hugging the lower-left and upper-right corners; the middle 50 % of the frame stays
empty (the crosshair). Gameplay-coder shows it 2 s on a crew member hit by foam, shrinking out over the last 0.4 s.

**Grey:** foam on the cream wall: the blue puffs (191) and the shaded sides of the white ones read against 235; on slate
and teal the white puffs (246) read. Foam against fire: pale and cold against bright orange spikes. Steam (light) against
smoke (82): clearly different.
**In game:** a 4 s spray at a cabin fire from 2.5 m, colour and grey: the jet reads on the cream wall and the dado; the
flames shrink while spraying; steam rises at "out"; the empty "pfft" droops.

## 7. The junction box: smack and zap

The F3 meshes do the work (`SM_Zone_JunctionBox_Body`, `_Door`, `_Fuse`). What F5 adds is motion (gameplay-coder) and two
small effects.
- **Fuse reseat (wrench, 3 s):** the fuse moves home from popped (+4, tilted 20) to seated over the 3 s, in three steps in
  time with the `WrenchRatchet`, ending on `FuseClick`; the sparks stop at once.
- **Shut the box:** the door swings from open to 0 in 0.12 s with a 3 degree bounce back; `BoxDoorSlam`.
- **Every smack:** the box body shakes +-0.4 cm for 0.2 s; `SmackThud`. On a Dented box nothing else ("It's fine.
  Probably.").
- **Smack works (50 %):** the fuse jumps home (0.1 s), the door bangs shut, the sparks stop; (Should) `NS_SmackPuff`:
  4 `SM_FX_Puff_Light` out of the `Smoke` seam at 60 cm/s, life 0.5 s.
- **ZAP (50 %):** `NS_Zap` at the box's `Sparks` socket, and the smacker is shoved back (physics, spec F5.6).

**`SM_FX_Bolt`:** a flat 60s zigzag lightning bolt 12 cm long (the danger sticker's bolt, three kinks), `Starlight_Glow` on
`MI_Palette_Lamp`, with an `Ink` copy at 1.4x 1 mm behind (the spark rule: reads on cream). 24 tris.
**`NS_Zap`** (one shot): `Flash`: one `SM_FX_Spark` at scale 10 (30 cm), 0.1 s, once. `Bolts`: 8 `SM_FX_Bolt` placed at
random points along the first 60 % of the line from the socket to `User.Target` (code: the smacker's chest, world space),
random roll, scale 1-1.6, life 0.15-0.25 s, no motion. `Sparks`: 16 (50/50) out of +X at 200-450 cm/s, gravity. `Smoke`:
3 `SM_FX_Puff` rising. Cap 28. Starlight, never blue (call 4).
**`NS_ZapFrizz`** (Should): attached to the zapped crew member's head for 3 s, seen by the others (not by the owner, who has
the shove): 3 `SM_FX_Bolt` at scale 0.4 popping round the helmet, 3 per s, life 0.25 s. The plan's "antennae stand on end"
needs the crew character's head rig; it is noted for the crew character brief, not built here.
**`SM_Zone_ZapCard`** (Could): a `HullCream` card 20 x 8 with two `Regolith` tape tabs on the engine bay panel left of the
ribbon cables, above the box: **DAYS SINCE LAST ZAP** (Ink, cap 1.4) and a big **0** (cap 4). 150 tris. It never changes.
**Grey:** the bolts are white with Ink rims: they read on the cream bulkhead and in the dark box mouth (as the F3 sparks).
**In game:** a zap from the cabin side and from the smacker's own view: one flash, bolts toward the smacker, nothing
flashing after; a working smack: the door and fuse snap home and the sparks stop in the same frame.

## 8. The popped tie-down: `SM_Zone_TieDown_Bolted`

F3's `SM_Zone_TieDown_Popped` (buckled spike, torn rail, Hi-Vis D-ring) stays as the popped state (call 11). New: the
bolted-back state, shown after the 3 s wrench job, at the same pivot (the D-ring position, +X along the rail).
- A `PanelSlate` splice plate 44 (X) x 12 (Y) x 1, lying on the rail (z 3 to 4), with a 14 x 12 slot in its middle where
  the segment's own D-ring stands (the ring and its strap must stay free).
- Three `ChromeTrim` hex bolt heads (r 2.2, 1.5x, 1.2 tall, 6-sided) at x -16, +9 and +16 (two on one side: a stripped
  hole, hand-fitted).
- The segment's own rail and Hi-Vis ring show again (the popped overlay hides). Nothing covers the ring.
- No collision (flush on the rail; the segment's UCX is the floor). 300 tris (budget).
**State (gameplay-coder):** `bRailPopped` true: `_Popped`; bolted back: `_Bolted` for the rest of the mission (repairs show
their history); `MissionStart`: neither.
**During the job:** three `BoltClunk`s one a second, each with a 1 cm jolt of the popped mesh (code). No bolt meshes move.
**Grey:** the popped spike (a tall dark shape in the floor) against the flat bolted plate: told apart at 4 m by silhouette.
**In game:** popped and bolted from 4 m, colour and grey; the strap attaches to the ring with `_Bolted` showing; the crate's
hop off the popped point looks like a hop, not a launch.

## 9. The air leak: draft streaks and the whistle

F3's `NS_Hiss` (whoosh lines going into the hole) stays. F5 adds the draft you can see across the cabin, and a whistle
look for a held hole.

**`NS_Draft`** (at the zone's `Hole` socket while the zone leaks):
- `Streaks` (`SM_FX_Streak`, Starlight) and `Streaks_Ink` (`SM_FX_Streak_Ink`): the F3 two-tone rule. 6 per s each, born on
  a shell r 150-450 cm in front of the hole (a 70 degree cone round +X), flying to the socket origin at 150-250 cm/s
  ("Add Velocity from Point", negative), velocity-aligned, mesh scale (1.0, 2.0, 2.0), scale 0 to 1 over the first 20 % of
  life. Killed within 60 cm of the origin (where `NS_Hiss` takes over) or at 2.5 s. Max 8 each.
- `User.Burst` (code: 1 for the first second of a new hole, then 0): spawn x3 and speed x2 (the spec's burst).
- Deactivate the moment the leak stops (plugged, taped, plated, corked, docked).
- Reads as "the air is going that way": the lines show the 6 m pull, and where they converge is the hole.

**`NS_Hiss` gets `User.Mode`** (editor-operator; default 1): **1** open leak (as now); **2** whistle: only a new emitter
`EdgeWhistle`, 4 + 4 two-tone streaks per s born on a ring r 38-42 cm round the socket axis, 8 cm out, flying inward at
120 cm/s, life 0.12 s, scale 0.6: thin lines dying at the edge of a seated plate (r about 30) or a bag; **0** off.
Mode 2 for: a seated plate not yet welded, a plugged hole (bag, stuck plate), a corked player, and tape after 50 s.
Max 8 for `EdgeWhistle`.

**Could:** `SM_FX_Paper` (a `HullCream` card 5 x 4 with one Ink line, two-sided, 4 tris) and `NS_PaperBits` (local
cosmetic: 2 per s from random points 2-5 m from the hole, tumbling 360 degrees/s, drawn into the hole, killed at it; max
6). **Could:** `SM_Cabin_OxygenBag`, the paper-bag oxygen mask that drops with two or more leaks: a `HullCream` paper bag 18
x 12 x 24 with a G badge and **BREATHE NORMALLY.** (Ink, cap 1.6) on a 60 cm `Regolith` cord, pivot at the cord top, 300
tris, no collision. Not reviewed until it is scheduled.

**Grey:** the Ink half of the draft reads on the cream walls and seats, the Starlight half on the slate floor and the void;
whistle lines are short and few: a held hole must look calmer than an open one.
**In game:** standing 3 m from a holed panel, colour and grey: the draft lines are seen converging on the hole; a seated
plate shows thin lines at its edge only; tape before 50 s shows nothing; a new hole's first second is visibly busier.

## 10. Hull Status Board: `SM_HullBoard_Lens_HoleHeld`

The plan (F5.5, F5.10, F5.14): blinking red only while leaking; steady red for a taped or plugged hole. A steady red
triangle with a "!" would say "act now" in shape while saying "held" in blink, so the held hole gets its own lens (call 7).
- Same as `SM_HullBoard_Lens_Hole` (triangle side 5.4, `HazardRed_Glow` on `MI_Palette_Lamp`, 1.0 thick, bevel 0.3) with
  an `Ink` **tape bar** 3.6 x 0.8 across the triangle's middle (2 mm proud, never glowing) instead of the "!". It echoes
  the `_Patch` lens's tape cross: "held with tape". **Steady.** 120 tris (budget).
- Lens from the zone (gameplay-coder): Holed and leaking `_Hole` (1 Hz); Holed and taped or plugged (bag, stuck plate,
  corked, a seated plate before the weld ends) `_HoleHeld`, steady; Patched `_Patch`; on fire `_Fire` on top of all of
  them, as now. No legend row on the board for it (the board's legend is full); it is learnt in play.
- **The fire lamp does not speed up before a spread.** It is red `_Fire` at 2.5 Hz already and the cap is 3 Hz; the spread
  warning is the flame size (`User.Size`) and the `FireWhoomph`. See "Clashes" 1.
**In game (the lamp test):** `_HoleHeld` lit: R highest, G and B under 110 (as `_Hole`); from the cabin at 5 m a blinking
`_Hole` and a steady `_HoleHeld` side by side are told apart in grey within 2 s.

## 11. Decals, labels and Gibby signage

Signage voice (`Docs/ArtStyle.md` "Brand and voice"): the job in two to four words, ALL CAPS; the joke on a small second
line, never on a Hi-Vis part, a lamp, a dial or the hole. Every badge is the "G" placeholder made with `badge` (one-line
swap when Gibby is final). All baked Ink or cream mesh text, `res=3` for short lines.

| Where | Instruction (big) | Joke (small) | Colours | Section |
| --- | --- | --- | --- | --- |
| Locker header | REPAIR KIT + G badge | TOOLS ARE COUNTED. (BY GIBBY.) | Ink on cream | 1 |
| Locker board | PROPERTY OF GOPHER SPACELINES | - | cream on slate | 1 |
| Plate rack | PATCH PLATES | - | cream on slate | 1 |
| Outlet | SHIP POWER | - | Ink on cream | 1 |
| Tape card | GIBBY-GRIP | HOLDS FOR UP TO A MINUTE OR YOUR TAPE BACK | Ink on cream | 1 |
| Spare welder card | SPARE WELDER | ON ORDER (the second welder is a milestone 5 upgrade: the card goes when it is bought) | Ink on cream, Regolith tape | 1 |
| Patch plate (exists) | TEMPORARY PATCH | WARRANTY VOID IF HIT | cream on slate | 2 |
| Welder | SPARK-O-MATIC JR. | EYE PROTECTION RECOMMENDED. NOT INCLUDED. | Ink on chrome; Ink on cream | 3 |
| Tape roll | GIBBY-GRIP + G badge | - | Ink on Regolith | 4 |
| Wrench tag | IF FOUND | RETURN TO GIBBY | Ink on cream | 5 |
| Extinguisher | FIRE + G badge | FOR FIRES ONLY. NOT FOR FUN. (MOSTLY.) | Ink on cream | 6 |
| Extinguisher sign | FIRE EXTINGUISHER + red flame triangle | PLEASE RETURN AFTER FIRE | Ink on cream | 6 |
| Junction box (exists) | DO NOT SMACK | (WORKS HALF THE TIME) | Ink on cream | - |
| Zap card (Could) | DAYS SINCE LAST ZAP | 0 | Ink on cream | 7 |
| Oxygen bag (Could) | BREATHE NORMALLY. + G badge | - | Ink on cream | 9 |

### `SM_Poster_PatchItUp` (Should): the promise, and a tutorial

A 60s safety poster that teaches the two-person patch. `HullCream` card 50 x 70 in a 2 cm `ChromeTrim` frame, built from
flat palette shapes (no texture):
- Headline **HOLE? NO PROBLEM!** (Ink, cap 5) across the top.
- The picture: a cream wall with an Ink jagged star (five Starlight dots in it), a slate square tilted over it, and two
  round, friendly crew figures in `ShuttleOrange` suits with `HullCream` bubble helmets: one holds the plate, one holds a
  teal welder with a Starlight starburst at its tip. The G badge (r 5) in the bottom right with a thumbs-up line beside it.
- Steps (Ink, cap 2.6): **1. HOLD THE PLATE  2. WELD  3. SMILE**; small line (cap 1.2): "Temporary repairs. Permanent
  smiles. Gopher Spacelines."
- No reserved colours (no Hi-Vis, red, green or blue on a poster). Pivot at the bottom centre of the back, +Y out of the wall
  (wall frame). 800 tris, no collision.
- Placement (editor-operator): starboard wall, the bay aft of the locker (y -700), between the porthole ring and the y -800
  rib (about y -765), bottom at z 70, top at 140.

## 12. Sounds (placeholders in `Tools/Audio/synth_sfx.py`)

Synthesized like the rest of the kit: cheery and cartoony, never horror or pain. Names go in the `SOUNDS` table as
`SFX_<Name>.wav` with the slot in the last column; attenuation `ATT_SFX_Small / _Medium / _Large`. The first three rows are
F3 debt (the F3 brief asked for them and they are not in the table yet): make them only if they still do not exist.

| Sound | Length | What it is | Where, attenuation | Who plays it |
| --- | --- | --- | --- | --- |
| `LeakHiss` | 2.0 s loop | Air rushing out: band-passed noise 2-6 kHz with a slow 0.5 Hz swell and a low rumble | Zone `Hole`, Medium | gameplay-coder, while leaking (F3 debt) |
| `FireCrackle` | 2.0 s loop | Campfire crackle with soft "fwoo" gusts | Zone `Fire`, Medium; volume with `User.Size` | gameplay-coder (F3 debt) |
| `BoxSparks` | 1.5 s loop | Electric crackle and spits | Junction box `Sparks`, Small | gameplay-coder (F3 debt) |
| `LeakBurst` (Should) | 1.0 s | The first second of a hole: a big "FWOOOSH" falling in pitch into the hiss | Zone `Hole`, Large | gameplay-coder, the burst |
| `PlugWhistle` | 1.5 s loop | A thin, slightly wavering whistle (about 2.2 kHz), like a kettle almost boiling | Zone `Hole`, Small | gameplay-coder: plugged, plate seated, tape after 50 s |
| `CorkWhistle` (Should) | 1.0 s loop | A squeaky, rubbery whistle with comic wobble | Zone `Hole`, Small | gameplay-coder, corked |
| `CorkThwump` (Should) | 0.4 s | A suction-cup "thwump" | The corked player, Medium | gameplay-coder |
| `CorkPop` (Should) | 0.3 s | A champagne-cork "pop" | Same, Medium | gameplay-coder |
| `PlateClunk` | 0.5 s | A metal plate slapped flat on a wall: thunk and a short ring | Plate, Medium | gameplay-coder, plate seats |
| `MagnetClack` | 0.25 s | Two fast clacks (the magnets grabbing) | Plate, Small | gameplay-coder, let go: stuck |
| `PlatePopClang` | 1.0 s | Plate pops off: a "ploink", then two clanging bounces on the floor | Plate, Medium | gameplay-coder / physics-netcode |
| `WeldBuzz` | 1.0 s loop | Arc hum: a 120 Hz buzzy square tone under fizzing noise, steady | Welder `Tip`, Medium | gameplay-coder, while welding |
| `WeldCrackle` | 0.3 s, 4 variants | Arc crackle pops | Welder `Tip`, Small | gameplay-coder, random every 0.3-0.8 s over the buzz; alone for the spark shower |
| `WeldDone` | 1.2 s | The big "KA-CLANK" and a short cooling tick-tick | Plate, Large | gameplay-coder, 100 % |
| `CableYank` | 0.8 s | A cable twanging taut, a whip, then a distant clonk | Welder, Medium | gameplay-coder, the yank |
| `TapeRip` | 0.5 s, 3 variants | Duct tape pulled off the roll, "zzzrip" | The hole, Small | gameplay-coder, every 0.6 s while taping |
| `TapeFlutter` (Should) | 1.0 s loop | A loose flap fluttering "brrrt" in a draft | The flap, Small | gameplay-coder, 50-60 s |
| `TapePeel` | 1.0 s | A rude raspberry "pbbbt" and a rip, then a little "fwip" as the strips go out | The hole, Medium | gameplay-coder, the peel |
| `WrenchRatchet` | 0.5 s loop | Ratchet clicks, 8 per second | The target, Small | gameplay-coder, fuse and rail jobs |
| `FuseClick` | 0.3 s | A fuse snapping home: click-thunk and a hum starting | Junction box, Small | gameplay-coder |
| `BoxDoorSlam` | 0.4 s | A small steel door slammed, a rattle | Junction box, Medium | gameplay-coder |
| `SmackThud` | 0.3 s | A palm on a metal box: hollow "BONK" | Junction box, Medium | gameplay-coder, every smack |
| `Zap` | 0.9 s | "BZZT-POW" and a cartoon spring "boing" as you fly back | Junction box, Large | gameplay-coder |
| `BoltClunk` | 0.3 s | A bolt run home, one heavy clunk | The rail, Small | gameplay-coder, three in 3 s |
| `StrapTwang` | 0.6 s | A strap snapping loose with a twang and a crate hop thump | The tie-down, Medium | physics-netcode / gameplay-coder, rail pops |
| `ExtinguisherSpray` | 1.0 s loop | Pressurised foam "FSSHHH" with a wet sputter | `Nozzle`, Medium | gameplay-coder, while spraying |
| `ExtinguisherEmpty` | 0.6 s | A weak "pfft" and a sad wheeze | `Nozzle`, Small | gameplay-coder |
| `FireWhoomph` | 0.8 s | A fire growing a size: a soft "WHOOMPH" | Zone `Fire`, Medium | gameplay-coder, each size step |
| `SteamHiss` | 1.2 s | A fire going out: sizzle into a long "tssss" | Zone `Fire`, Medium | gameplay-coder |
| `FoamSplat` (Should) | 0.3 s | Foam hitting someone: "splut" | The person, Small | gameplay-coder |
| `LostOverboard` (Should) | 0.8 s | A rising slide-whistle "fwooop" and a tiny distant "plink" | The hole, Medium | gameplay-coder, a body goes out |

**PA lines** (`PAChime` then the subtitle, until Gibby's voice is decided: ArtStyle open question 14), verbatim from F5.11:
- First leak: "Folks, that whistling is just the ship saying hello to space. Please keep your hats, and yourselves, away
  from it."
- First fire: "Gopher Spacelines reminds you that smoking is not permitted in the cabin. That includes the cabin."
- First weld: "And that's a genuine Gopher Spacelines Temporary Repair. Warranty void if hit."
- A bag plugs a hole: "Our thanks to the passenger who has kindly volunteered their luggage."

**Mix:** the zap, the weld clank and the leak burst are the loudest; the whistles and the ratchet the quietest. Loops: hiss,
crackle, sparks, the whistles, weld buzz, ratchet, spray, flutter. Never a loop on a one-shot event.

## 13. Swatches and materials

**No new palette cells.** Used: `HullCream`, `PanelSlate`, `ShuttleOrange`, `CabinTeal`, `Ink`, `ChromeTrim`, `Regolith`
(tape), `StationPanel` (light puffs), `Starlight` (foam, streaks, paper), `EarthSky` (foam: its role widens, ArtStyle),
`DeepSpaceGlass` (the windshield void, existing). Reserved, meaning only: `HiVisYellow` (grips, handles, the tape core, the
lever: use this), `HazardRed` (the dial and gauge empty bands, the sign's flame triangle: danger, fire), `HazardRed_Glow`
(`_HoleHeld`: a hole), `GoGreen` (the full end of the welder dial and the extinguisher gauge). Glows: `Starlight_Glow`
(arc core, bolts, sparks), `ShuttleOrange_Glow` (sparks). **Not used:** Signal Blue (nothing here is an objective), any
blue glow.
**Materials:** everything on `MI_Palette`; `SM_FX_Bolt`, the sparks and the lit lens on `MI_Palette_Lamp` (import `LAMPS`).
Nothing new.

## 14. Pass tests

### 14.1 Renders (pipeline-artist; art-director reviews before anything is placed)

- `Renders/18_InsideRepairs.png` + `_Gray`: the locker face-on, full and with every tool out; each tool 3/4 lit and side-on
  at a common scale; the silhouette sheet (each tool as solid Ink on Hull Cream from three sides: front, side, top); the
  patch plate held square, crooked at 4 and 12 degrees, and bead at 25 / 50 / 100 % next to `_Patched` (the swap pair);
  the windshield shattered / taped / patched from `PilotEye`; the tape roll siblings; `_Taped` with the flap at rest and
  lifted; the tie-down popped next to bolted; the extinguisher in its bracket and the empty bracket; the new lens beside
  `_Hole`; frozen stills of the weld arc, weld-done puff, foam jet (on a cream card and a slate card), steam, zap, tape peel,
  draft lines.
- `Renders/19_InsideRepairs_InHand.png` + `_Gray`: a 90 degree first-person camera at eye height with each tool at the
  target hold offset (sections 2-6), the crosshair drawn: the plate below the crosshair, the welder's dial readable, the
  extinguisher's horn and gauge in view.
- README: every tool's bounding radius from its bounds centre (tape and wrench under 18; plate, welder, extinguisher over 20).

### 14.2 In game (editor-operator, with the F5f placement and the F5.17 2-player test; colour and grey shots for art-director)

1. **Locker:** found from both ends of the cabin within 2 s; halos even; empty shapes read with the tools out; nothing
   jumps on grab or snap-home.
2. **Plate:** the swap pair (one frame before and after 100 %, held and crooked): no jump over 0.5 cm; crooked visible at
   3 m; bead steps at 1.5 m; the plate reads on the panel and on the void in grey; held, the hole is visible over it.
3. **Welder:** dial readable in hand at 1 m and 8.5 m of cable; the cable reads on the slate floor and the teal carpet in grey;
   the yank swing reads on the server and the client; the arc never flashes (frame-step a 2 s capture: no frame-to-frame
   brightness jumps over 40 grey on the arc pixel); the glare fires once, then not again for 4 s.
4. **Tape:** taping and the flap at 50 s from 3 m; the peel strips go into the hole; windshield tape leaves the centre pane
   clear from `PilotEye`; the roll siblings swap at 1 and 0 left.
5. **Wrench:** reads on the floor at 4 m in grey; it goes out a hole; plate, welder and extinguisher plug.
6. **Extinguisher:** both brackets found from the cabin middle; FIRE reads at 6 m; gauge readable in hand; the jet reads on
   cream and slate in grey; flames shrink while spraying; steam at "out"; the empty "pfft".
7. **Junction box:** a working smack and a zap, from the cabin and from the smacker's view: single flash, bolts toward the
   smacker; the box closed and quiet after a working smack.
8. **Tie-down:** popped vs bolted from 4 m in grey; the strap reaches the ring with `_Bolted` on.
9. **Leak:** draft lines from 3 m converge on the hole; a held hole shows only thin edge lines; the first second is busier.
10. **Board:** the lamp test for `_HoleHeld` (R highest, G and B under 110, no channel pair at 250); `_Hole` blinking beside
    `_HoleHeld` steady, from 5 m in grey, told apart within 2 s.
11. **Budget:** worst case on screen (two fires, two leaks with drafts, a weld, a foam jet, a zap): under 250 particles and
    4,000 particle tris, all opaque; report the count.

## 15. Build plan for pipeline-artist

1. **New section "11. INSIDE REPAIRS"** in `build_first_playable.py` (`SECTION = 'InsideRepairs'`, `--only InsideRepairs`):
   the locker and reel, the five tools and their siblings, needles, cable segment, bead runs, the extinguisher bracket,
   `SM_Zone_TapeFlap`, `SM_Zone_Windshield_Taped`, `SM_Zone_TieDown_Bolted`, `SM_HullBoard_Lens_HoleHeld`, the new FX meshes
   (`SM_FX_Puff_Foam`, `_FoamBlue`, `SM_FX_Bolt`, `SM_FX_TapeStrip`), Should: `SM_Decal_FoamSplat_Floor`,
   `SM_Poster_PatchItUp`; Could: `SM_FX_Paper`, `SM_Zone_ZapCard`, `SM_Cabin_OxygenBag`. One patch-plate function shared by
   the prop, the bead runs, `_Patched`, `_Riveted` and the windshield patch.
2. **Section 9 changes (DamageZones):** `_Patched` without the tape; `_Taped` without its baked flap plus socket `Flap`;
   `PatchSeat` on all six wall panels and on the windshield `_Shattered`; `_Patched` windshield rebuilt. Export only those
   FBX (the scratch-folder method in `Docs/Gotchas.md`: the rest of section 9 keeps its bytes).
3. **Textures (Should):** `T_UI_FoamSplat` with Pillow (a small script beside `build_radar_textures.py`).
4. **Import set `--set InsideRepairs`** in `import_to_unreal.py`: the new meshes, the re-exported DamageZones meshes,
   `LAMPS` += `SM_FX_Bolt`, `SM_HullBoard_Lens_HoleHeld`; socket scale and roll fixed as usual; report
   `import_report_InsideRepairs.txt`.
5. **Sounds:** the rows in section 12 in `synth_sfx.py`'s `SOUNDS` table, run it, the Audio README regenerates.
6. **Renders** 18 and 19 (section 14.1), then the README section "Inside repairs" (assets, pivots, sockets, siblings, state
   map, bounding radii, Niagara specs for editor-operator, departures). Art-director reviews the renders before
   editor-operator places anything.

**Budgets:** locker 2,500 + reel 300; plate 600 + 12 x 60 beads; welder 1,200, needle 30, cable 50 a metre; tape 400 / 350 /
150, flap 12; wrench 500; extinguisher 1,400, needle 30, bracket 700; windshield taped 600, patched 1,300; wall `_Taped` 700;
bolted 300; lens 120; FX meshes 4-24; foam splat 80; poster 800. Drawn at once in a busy cabin (locker, two brackets, all
tools, two patched zones, effects): under 15,000.

## 16. Notes for the other agents (not pipeline-artist's work)

- **gameplay-coder:** home sockets on the locker and bracket; the plate's three looks and the swap order (section 2:
  snap square 0.12 s, `NS_WeldDone`, hide the prop, show `_Patched`); bead run n at weld n / 12; `NS_WeldArc` at the active
  `Bead_n` (or `Tip` with `User.Shower`); the arc glare rule; needles (`135 - 270 x value`: welder slack, extinguisher
  charge / 12); `NS_FoamJet` `User.Pressure`; `NS_Fire_Small` `User.Size`; tape siblings by uses left; the flap's rest and
  flutter; `NS_TapePeel` then `_Holed`; `NS_Hiss` `User.Mode` and `NS_Draft` (`User.Burst`) from the leak state; the
  `_HoleHeld` lens rule (section 10); junction box motions and `NS_Zap` `User.Target`; `_Bolted` after the rail job; the
  sound slots in section 12; target hold offsets per tool.
- **physics-netcode:** the UCX, masses, centres of mass and CCD per tool (sections 2-6); bounding radii (tape and wrench go
  out, the rest plug; check the wrench's measured radius against the 20 cm test); the locker's two collision boxes and the
  tools' 1 cm clearance on unlock; the tape roll's mesh swap while held; the welder cable is `SM_Tool_WelderCable` on
  `UHoseTetherComponent` (axis X, 900 cm) from `CableOutlet` to `CablePoint`.
- **editor-operator:** placement (locker bay y -900 starboard; brackets at about y -565 starboard and y -1365 port; poster
  y -765 starboard); the Niagara systems from sections 3, 4, 6, 7 and 9 (the F3 conventions: CPU, fixed bounds, no lights by
  default, mesh renderer, Scalability Low halves rates; `NS_Hiss` and `NS_Fire_Small` get their user parameters); the
  checks in 14.2 with colour and grey shots.

## The joke

The promise: a proper 60s shadow board where every tool is counted (by Gibby), a gleaming teal Spark-O-Matic Jr., a
branded orange extinguisher, a cheerful poster that makes hull breaches look like a three-step hobby. The reality, small
and never on a handle, a lamp or the hole: a shadow board with a porthole sawn through it, a SPARE WELDER outline with an
ON ORDER card, a welding torch whose eye protection is not included, tape that "holds for up to a minute" and then leaves
through the hole it was covering, a wrench tagged for its inevitable trip overboard, and DO NOT SMACK (WORKS HALF THE TIME).

## What to avoid

- Red extinguishers or red tools; Hi-Vis anywhere but where the hand goes; blue sparks, blue zaps or blue anything.
- Translucent foam, soft sprites, smoke that glows; foam in pure white only.
- Anything that strobes: arc, zap, glare, flutter of light. Size and rotation may jitter; brightness may not flash over 3 Hz.
- A held tool that covers the crosshair or the thing being repaired.
- Realistic welding (blue-white glare textures, slag, burn marks on the plate), modern power tools (battery packs, black
  plastic, LEDs, touch screens).
- A tool that changes size when its sibling swaps (beyond the tape getting thinner), or a plate that jumps when welded.
- Jokes on Hi-Vis parts, on dial faces, on lamps or over the hole.

## Clashes with the plan and `Docs/ArtStyle.md` (and how this brief settles them)

1. **Plan F5.10 "orange blinking stops" and F5.14 "faster orange blink in the last 5 s before a spread".** The fire lamp is
   the red `_Fire` triangle at 2.5 Hz (F3), and `ShuttleOrange_Glow` never blinks. It cannot go faster usefully under the
   3 Hz cap, so the spread warning is the flame growth (three sizes) and the `FireWhoomph`; the lamp keeps 2.5 Hz.
2. **Plan F5.6 "a blue flash".** Starlight flash and bolts (call 4): Signal Blue is reserved.
3. **Plan F5.7 "the ring turns Hi-Vis again".** The popped ring is already Hi-Vis (F3 departure 9, accepted): it is the
   wrench's use target. Popped vs fixed reads by shape (call 11).
4. **Plan F5.19 locker "Collision: one box".** Two boxes (board slab, plate tray) so no hung tool starts inside a
   collider when it unlocks.
5. **Plan F5.4 "the swap is invisible".** Nearly: the prop's Hi-Vis handles go at 100 % (a welded plate is not grabbable),
   under `NS_WeldDone`; `_Patched` loses its F3 tape strips; a crooked plate snaps square first (call 8).
6. **F3 windshield patch (40 x 46, taped).** Replaced by the standard welded plate (call 9).
7. **Plan F5.2 extinguisher AFT at y -480.** That spot is on the y -500 porthole's ring and beside the moved `ReadyButton`;
   moved to about y -565. FORE stays near the flight deck door (about y -1365).
8. **Plan F5.4 arc glare and ArtStyle "Blinking".** The blink rule covered lamps only; it now covers every effect and
   screen overlay (call 6), so the glare has a 4 s lockout.
9. **ArtStyle: `EarthSky` is "the course ball's up half" and the launch sky.** It also becomes foam (call 5); no new cell.

## Open questions

Recorded in `Docs/ArtStyle.md` "Open questions for Jake" 15: the F5 art calls above (orange extinguisher, white zaps,
white-and-blue foam, a held-hole lens, the welded windshield plate, tape going out the hole, the poster) for Jake to
overrule. The crew's "antennae stand on end" after a zap waits for the crew character's head rig (no crew model exists
yet); `NS_ZapFrizz` stands in. None blocks the build.
