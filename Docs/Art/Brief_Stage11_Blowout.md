# Art brief: passenger stage 11, the rear door blowout and the rescue

**From:** art-director, 18 Dec 2026, on branch `claude/passenger-stage11`. **Status:** brief; nothing built.
**For:** pipeline-artist (meshes, sounds, FX), with notes for gameplay-coder, physics-netcode and editor-operator.
**Spec:** `Docs/PassengerExtras_Plan.md` section 4 (stage 11, its Content list) and section 7 (grab handles).
**Sketch:** `Docs/Art/Stage11_Blowout_Sketch.png` (+ `_Gray`), made by `Docs/Art/stage11_blowout_sketch.py`: the plan
of the hold and cabin with the 24 handles and the SEAL WARNING spots, the hold's starboard wall with the LIFE RING
station, and the float ring's four stages on space.
**Style rules:** `Docs/ArtStyle.md`, "Blowout and rescue (stage 11)" (new) and the blink rule. No new palette cells.
**Golden assets to compare against:** `SM_Airlock_CyclePanel` and the airlock lens set (lamps), the docking annunciator
tiles (`SM_DockStation_Tile_*`, the tile recipe), `SM_TetherReel_*` (the reel), `SM_Tether_Segment` (the rope),
`SM_Suit_Helmet` (the bubble must not look like it), `SM_Suit_Beacon_*` (reused on the float ring).

## 0. The idea in one line

The airline's promise is a cheery safety kit (a big yellow LIFE RING on a board, a complimentary orange float with a
party-balloon bubble); the reality is that the kit exists because the back door blows off. The kit itself works and looks
trustworthy: **no gags on handles, rings, lamps or the reel.** The jokes live on the stencils, the deflating float, the
waving floaters and the tug's butterfly net.

## 1. What is already built (reuse, do not rebuild)

| Need | Built asset | Stage 11 use |
| --- | --- | --- |
| Red triangle lens | `SM_Airlock_Lens_Red_Off` / `_On` (side 4.6, Ink "!") | The DOORS & AIR REAR DOOR row blinks it (plus a new Ink off-state, section 2c) |
| Annunciator tile | `build_docking.py` `dk_tile_set(..., mark='tri', blink=True)` | The SEAL WARNING tile, at 1.5x (section 2b) |
| Beacon | `SM_Suit_Beacon_Off` / `_On` (Ink off, `HazardRed_Glow` on, blinks 1 Hz) | On the float ring's whip (section 5) |
| Reel | `SM_TetherReel_Body`, `_Crank`, `_Lever`, `_Needle`, `SM_TetherReel_WallMount` | The LIFE RING reel (section 4), with a new drum and plate |
| Rope | `SM_Tether_Segment` recipe (1 m, 10-sided r 2.0, two-tone twist) | New colourway `SM_LifeRing_RopeSegment` |
| Tug | **Not built.** `SM_RecoveryTug` is briefed in `EVA_Brief.md` section 21 (F6c, Should); no FBX, no `SFX_TugScoop` | Brief unchanged; see section 6 |
| Tug honk | `SFX_TugHonk.wav` (built, `UOutsideStateComponent::TugHonkSound`) | Reused as is |
| Reel clicks | `SFX_ReelRatchet.wav` (built) | Reused at the LIFE RING reel |
| Steady draft | `SFX_DraftWind.wav` (built, no slot yet) | The steady draft after the burst (stage 11 wires it) |
| Door burst FX | `NS_HatchBurst` (built for the old outer hatch) | One shot at the rear door at the burst |
| Seal hiss FX | `NS_Hiss` (built, whistle mode) | Two jets at the rear door seal during the warning |
| Puffs | `NS_SuitPuff`, `SFX_PuffJet_01-03` (built) | Unsuited crew's 3 puffs, from the float ring's valve |

## 2. SEAL WARNING lamps

One look in three sizes: a **Hazard Red triangle with an Ink "!" and the legend SEAL WARNING**, blinking **1 Hz** ("act
now", the ArtStyle blink rule) for the 3 s warning, on-phase first (0.5 s on, 0.5 s off, so three flashes). **Off is
Ink** (a blinking red lamp goes dark to Ink). After the warning the lamps go **off** (the burst is happening; the
existing door lamps then say "open"). Every machine drives them from the replicated blowout phase.

### 2a. The rear door lamp: `SM_SealWarn_DoorHousing`, `SM_SealWarn_DoorFace_Off` / `_On`

The big one, on the **aft bulkhead's inner face above the rear door**, read from the whole hold and down the aisle from
bulkhead A (12 m).

| Part | Build (cm; pivot = the housing's back centre on the wall, +X out of the wall into the hold, +Z up) | Swatch |
| --- | --- | --- |
| Housing | A rounded box 72 W x 28 H x 8 deep, corner r 5, bevel 1; a 1.5 `ChromeTrim` lip round the front; four chrome screw heads | `PanelSlate`, `ChromeTrim` |
| Face (sibling pair, 0.5 proud of the housing front) | An inset 66 x 22: at the left a rounded triangle lens, side 16, pointing up, with an Ink **"!"** 3 mm proud; at the right the legend **SEAL** / **WARNING** (two lines, cap 6.5, condensed 0.8 allowed) | `_Off`: lens `Ink`, legend face `Ink`, letters `PanelSlate` (readable up close when dark). `_On`: lens and legend face `HazardRed_Glow` on `MI_Palette_Lamp` (Review 3; was `MI_Palette_Sign`), letters and "!" `Ink` |
| Card (part of the housing mesh) | A taped `HullCream` card 48 x 14 to the right of the housing, two `Regolith` tape tabs: **IF FLASHING, HOLD ON** / **(TO ANYTHING BOLTED DOWN)** (Ink, cap 4.5 / 2.4; Review 1) | as stated |

**Sockets:** `Face` (the face pivot, +X out), `Hiss_L`, `Hiss_R` are NOT on this mesh (see 7).
**Collision:** none (above head height). **Tris:** housing 500 (with the card), each face 400.
**Placement (editor-operator):** HF (15, 0, 262), world **(0, -415, 297)**, facing into the hold (world -Y). The door's
top is HF Z 230; the housing's bottom edge sits 18 cm above it. Clear of the tether conduit, which runs down the
bulkhead's sides to the D-rings.
**Grey:** the slate housing (82) frames it on the cream bulkhead (235); lit, the red face is the brightest thing inside
the housing (the threat bar rule: the off face is the darkest value).

### 2b. The CYCLE panel tile: `SM_SealWarn_Tile_Off` / `_On`, `SM_SealWarn_TileBracket`

The docking annunciator tile recipe (`dk_tile_set`, mark `tri`, `blink=True`) at **1.5x**: **19.5 x 8.25 cm**, legend
**SEAL / WARNING**, `_On` `HazardRed_Glow` with an Ink legend, `_Off` an Ink lens with a Panel Slate legend (the
recipe's blink variant). Pivot and axes as the recipe (+Z out of the face, +X up). 250 tris each.
**`SM_SealWarn_TileBracket`:** a `PanelSlate` frame 22 x 10.5 x 2 with a chrome lip, two tabs that hook over the CYCLE
panel's back plate top edge (so it reads as bolted on later, cut-corner kit). Socket `Tile` (the tile seat). 80 tris,
no collision.
**Placement:** on **both CYCLE panels** (`SM_Airlock_CyclePanel`), centred above the panel, the tile's centre **7 cm
above the panel's highest point** (above the taped PATIENCE card; never covering it or the lamp ladder).
- Hold panel (port wall, bay 100; actor at world (-200, -440, 168), top about world Z 199): tile centre about world
  **(-197, -440, 206)**, facing the hold (world +X).
- Twin (bulkhead A cabin face, Y +88): about world **(88, -1625, 206)**, facing the cabin (world -Y). Clear of the AIRLOCK
  sign (Y within ±30, Z 225+) and of the stage 9 spot (Y +110 to +195).

### 2c. The cockpit: the DOORS & AIR REAR DOOR lens

During the warning the panel's **REAR DOOR** row shows the **red triangle blinking 1 Hz** (the door is about to open;
after the burst the row shows red steady as built: "open"). The built `SM_Airlock_Lens_Red_Off` is Panel Slate (the
steady off), so add **`SM_Airlock_Lens_Red_OffInk`**: the same lens with the body on `Ink` (100 tris), shown for the
blink's off phase only.
**Should:** a `SM_SealWarn_Tile` on its bracket on the DOORS & AIR plate's top edge (above the header), if
editor-operator finds it does not cover the windshield or the glare shield from either seat. If it does, the lens
blink alone is enough (the plan's Content line says "DOORS & AIR lens").

## 3. Grab handles: `SM_GrabHandle` (24 placed)

**Purpose:** "hold on!" Hold Use to hang on through the burst. Must read as **grab this** from 2 m in first person in a
panic, on cream walls and slate ribs alike, and never be mistaken for decoration.
**Style:** a 60s bus-and-subway grab bar: a chrome loop on two round standoffs, a Hi-Vis rubber grip sleeve, mounted on a
slate backing plate (the rails trick: yellow reads on slate, not on cream).

| Part | Build (cm; pivot = the plate's back centre on the wall, +X out of the wall, +Z up) | Swatch |
| --- | --- | --- |
| Plate | 10 W x 46 H x 1.5, corner r 4, bevel 0.5; two chrome screw heads at the ends | `PanelSlate` |
| Loop | A rounded-rectangle loop in the X-Z plane: two standoffs r 2.2 from the plate to 8 out, joined by the grip bar, 36 between standoff centres (Z -18 to +18), bend r 4; bar r 2.2 (1.5x of a real 3 cm bar); 12 sides | `ChromeTrim` |
| Sleeve | Over the middle 24 of the bar (Z -12 to +12), r 2.6, with three Ink grooves 0.4 wide | `HiVisYellow`, `Ink` |

**Sockets:** `UsePoint` (the sleeve centre, +X out: the prompt and the Use trace target), `Hand_R` (the sleeve centre,
+Z along the bar: the first-person hand pose and third-person IK), `Anchor` (the plate centre on the wall).
**Collision:** one UCX box round the loop and plate, 10 x 11 x 46; it only needs to block the Use (Visibility) trace;
pawns can ignore it (gameplay-coder sets the profile on `AGrabHandle`).
**Tris:** 360. 24 instances: 8,640 (instanced or not, either is fine).
**Grey:** the sleeve (202) on the slate plate (82) is the read; the chrome (208) frames it. On cream walls the plate is
what makes it visible (the handle never sits straight on cream).
**No gags:** no OUT OF ORDER card on any handle (a handle that lies breaks the mechanic).

### Placement (editor-operator; Z 140 = world Z 175; world = (HF Y, -400 - HF X, 35 + HF Z))

| Where | HF (X, Y) | World (X, Y) | Facing | Notes |
| --- | --- | --- | --- | --- |
| Rear door, port | (15, -112) | (-112, -415) | into the hold | On the aft bulkhead's inner face beside the port jamb (the D-ring is on the jamb itself, Z 135). Nudge outboard up to Y -130 to clear the door button and latch lever |
| Rear door, starboard | (15, +112) | (112, -415) | into the hold | Beside the starboard jamb; nudge up to Y +130 to clear the engine bay panel |
| Hold rib 200, both | (200, ±188) | (±188, -600) | inboard | On the rib's inner face (ribs are 12 proud) |
| Hold rib 400, port | (400, -188) | (-188, -800) | inboard | |
| Hold bay 300, starboard | (385, +200) | (200, -785) | inboard | **On the wall, not rib 400:** the luggage rack (bay 500, HF X 402-598) sits against rib 400's forward side. If the rack measures clear of the rib, use the rib |
| Hold rib 600, port | (600, -188) | (-188, -1000) | inboard | |
| Hold bay 700, starboard | (615, +200) | (200, -1015) | inboard | On the wall, for the same rack reason |
| Hold rib 800, both | (800, ±188) | (±188, -1200) | inboard | |
| Hold rib 1000, both | (1000, ±188) | (±188, -1400) | inboard | Port: clear of the Hold zone panel set (bay 1,100); slide aft up to 20 if needed |
| Hold bay 1,100, both | (1170, ±200) | (±200, -1570) | inboard | On the wall 30 aft of bulkhead A. If the Hold zone panel set covers the port spot, move it to bulkhead A's hold face at Y -170 |
| Bulkhead A hold face, both | (1200, ±70) | (±70, -1600) | aft (world +Y) | Beside the inner door surround (outer edge Y ±65 at this height) |
| Bulkhead A cabin face, both | (1225, ±70) | (±70, -1625) | forward (world -Y) | Starboard: the CYCLE twin starts at Y +76, keep 1 cm clear. Port: reel 2's mount starts at Y -79. **The leaf opens into the cabin:** on the hinge side, check the leaf at 100 degrees clears the handle; if not, move it outboard of the leaf's open position |
| Cabin wall, aft end, both | (1250, ±200) | (±200, -1650) | inboard | Port: clear of the suit locker (from X 1,270) |
| Cabin rib 1,400, both | (1400, ±188) | (±188, -1800) | inboard | |
| Cabin rib 1,600, both | (1600, ±188) | (±188, -2000) | inboard | Port: clear of the reserved toilet cubicle (bay 1,700); starboard: clear of the repair locker (bay 1,500) |

That is 2 + 12 + 4 + 6 = **24**. The plan places the cabin six "at each seat row"; ribs 1,400 and 1,600 and the aft wall
spot cover the three rows (seats in bays 1,300 to 1,700) within 1 m. editor-operator may move any cabin handle up to
60 cm along the wall to sit level with a row, as long as it stays clear of the lockers, zone panels and the toilet.
Every spot in the hold and cabin is within about 2 m of a handle with these spots (sketch).

## 4. The LIFE RING station

**Where: moved from the plan's spot.** The plan's HF (180, +190, 110) is exactly where the built **AFT extinguisher**
hangs (bracket at world (200, -565), HF X 142-188, floor to Z 159), between the bay 100 porthole and rib 200. The station
goes **one bay forward, bay 300, starboard**: the board on the wall above the porthole, the reel between rib 200 and the
porthole. It is 3 m from the door plane (the plan said 1.8 m); still one walk from the doorway, and bay 100 keeps its
READY button and extinguisher uncluttered. (Calls, item 1.)

### 4a. `SM_LifeRing_Board`

| Part | Build (cm; pivot = the board's back centre, +X out of the board, +Z up the board) | Swatch |
| --- | --- | --- |
| Board | 84 W x 112 H x 3, corner r 6, bevel 1; a `ChromeTrim` lip 1.5 | `PanelSlate` |
| Header | A `HullCream` strip 80 x 24 at the top (Z +32 to +56): **LIFE RING** (Ink, cap 8) / **IN CASE OF PASSENGER** (Ink, cap 3.2) | as stated |
| Hook | A `ChromeTrim` J-hook from a round boss r 4 under the header, at Z +28: a bar r 1.8 out 14, turned up 6 | `ChromeTrim` |
| Halo | Behind where the ring hangs, 1 mm proud: a `HullCream` ring silhouette 1.2 cm bigger than the ring (the F5 halo rule: an empty hook shows where it goes) | `HullCream` |
| Standoffs | Two slate rails behind the board, filling the gap to the curved wall (about 8 cm at top and bottom, 0 at the middle) | `PanelSlate` |

**Sockets:** `Hook` (the hook's seat: the ring's `HookPoint` goes here; +X out, +Z up), `UsePoint` (the ring's centre
when hung, for the Grab prompt).
**Collision:** one UCX box round the board (3 thick). **Tris:** 900 (most of it text).
**Placement:** board centre HF (300, +191, 208), world **(191, -700, 243)**, on the hold wall's arc facet: the wall
leans in above Z 150, so the board is pitched to the wall's tangent at its centre, about **17 degrees** (its face looks a
little down at the reader: good for reading from 3 m). Board bottom Z 152 (the porthole's ring tops out at Z 148), top
Z 264.

### 4b. `SM_LifeRing` (the thrown ring, `ALifeRing`, 2 kg)

| Part | Build (cm; pivot = the ring's centre, +Z along the ring's axis, +X "up" when it hangs on the hook) | Swatch |
| --- | --- | --- |
| Tube | A torus, outer r 35 (the plan's 70 cm), tube r 9, 24 x 8 segments, smooth (manufactured) | `HiVisYellow` |
| Wraps | Four bands 6 wide wrapping the tube at 0, 90, 180, 270 degrees (Review 1) | `PanelSlate` |
| Grab line | Four rope swags round the outside, between the wraps, r 1.5, 6 sides, sagging 5 | `HullCream` |

**Why yellow:** it is a tool you grab and throw (Hi-Vis = grab, use). The float ring the floaters wear is Shuttle Orange
(airline issue). Two rings in one shot (a floater catching the thrown ring) must never read alike: yellow and slate
against orange and cream. **No text on the ring.**
**Sockets:** `HookPoint` (the inner top when hung: (+17, 0, 0), +X up), `RopePoint` (on the 0-degree wrap's outside, +X
out radially: the rope's end), `Hand_R` / `Hand_L` (the 90 / 270 degree wraps, for the carried pose), `Catch` (the pivot,
for the 120 cm catch test).
**Collision:** one UCX: a 16-sided disc r 35 x 18 thick (convex; it bounces and lies flat; the hole does not need
collision). physics-netcode may swap in their own shape.
**Tris:** 1,100.
**Grey:** yellow (202) on the slate board (82); in space, 202 on about 25. The slate wraps break the ring up so it reads
as a ring and not a disc.

### 4c. The reel: built parts plus `SM_LifeRing_RopeDrum`, `SM_LifeRing_ReelPlate`

Reuse `SM_TetherReel_WallMount`, `SM_TetherReel_Body`, `_Crank`, `_Lever`, `_Needle` as built (the EVA corner's family:
one reel language on the ship). New:
- **`SM_LifeRing_RopeDrum`:** `SM_TetherReel_Drum`'s build (r 17 x 18, 6 bands, Ink hub r 5) with the bands
  `HullCream` and `PanelSlate` (the rope). 300 tris. Spins one turn per 107 cm of rope.
- **`SM_LifeRing_ReelPlate`:** at the number plate's seat: **RING** (Ink on `HullCream`, cap 4). 40 tris.
- The lever is placed fixed at FREE (the rope pays out freely on a throw; the reel only reels in). No code.
- The dial's needle uses the built tether reel's code formula with **1,500 cm** of rope (Review 1, the reel needle):
  `yaw = -135 + 270 x (1 - rope out / 1,500)`.
**Placement:** the mount on the wall between rib 200 and the bay 300 porthole, reel centre HF (232, +200, 95), world
**(200, -632, 130)**, axle out of the wall (world -X). The reel's flanges (r 22) clear the rib's grab handle (rib X
196-204) and the porthole ring (from X 260) by about 6 cm each side.
**Use:** hold Use on the crank (`UsePoint_Crank`): the crank spins (1 turn per 0.7 s, as built) while the rope comes in
at 150 cm/s.

### 4d. `SM_LifeRing_RopeSegment`

`SM_Tether_Segment`'s build exactly (1 m along +X, pivot at the start, 10-sided r 2.0, two spiral stripes, one twist per
25 cm) in **`HullCream` and `PanelSlate`**. The cream reads on space, the slate on the cream hull and walls. Never orange
(orange-and-cream is the suit tether: a ring rope must not look like a crew member's lifeline). 80 tris. Drawn from the
reel's `LineExit` to the ring's `RopePoint`; while hung, it hangs slack from the reel up to the ring (about 1.2 m).

## 5. The floaters: bubble helmet and float ring

Ejected passengers and unsuited crew get both at once, on every machine, from replicated state; they come off when the
person is rescued or collected (a small cream puff, `SM_FX_Puff_Light`, and the bubble sound).

### 5a. `SM_Float_Bubble` (the complimentary bubble)

| Part | Build (cm; pivot = the bubble's centre on the head, +X forward, +Z up) | Swatch |
| --- | --- | --- |
| Bubble | A **sphere** r 22, 24 x 12 segments, on material slot 1 (`M_Windshield_Glass`, glint strips by vertex alpha as the suit helmet) | glass |
| Collar | A ring at the base, r 20 x 7, a `HullCream` band 2 wide round its middle | `ShuttleOrange`, `HullCream` |
| Knot | At the crown: a lumpy party-balloon knot r 3, 3 tall, two little tails | `HullCream` |

**Not the crew helmet:** a round ball with a knot, no ear discs, no tanks (the crew suit is an egg with ear discs and a
backpack). The silhouette test is in ArtStyle. **Sockets:** none. **Collision:** none. **Tris:** 900.
**Attach:** at `HelmetSocket` (the `head` bone; the socket the suit helmet uses). Add the same socket to the passenger
mesh if it is missing (editor-operator); the bubble must not clip the head in the drift, wave or spin poses.
**Owner view:** owner-no-see on the bubble (as the suit helmet). The wearer does see their own float ring when they look
down: it is their timer.

### 5b. `SM_FloatRing_Full`, `_Half`, `_Low`, `_Flat` (the worn float)

A kid's swim ring at the waist, deflating in four steps over the 45 s. Sibling meshes at one pivot (the ring's centre,
+Z = the wearer's up, +X forward); code shows one.

| Mesh | Shown (seconds left of 45) | Build (cm) |
| --- | --- | --- |
| `_Full` | 45 to 30 | Torus inner r 25, tube r 13 (outer r 51, 102 across; Review 1), 24 x 8, round and plump |
| `_Half` | 30 to 15 | Tube r 10, the front sagging 4 down, two soft dents |
| `_Low` | 15 to 5 | Tube r 7, a fold at the front, the back riding up 3 |
| `_Flat` | 5 to 0, and the 10 s tug wait | Tube flattened to 14 x 3, hanging like a limp skirt, the front 15 down |

All four: `ShuttleOrange` tube with **four `HullCream` bands** 8 wide (at 45, 135, 225, 315 degrees), the **G badge**
placeholder (orange ring, cream disc, Ink G, teal swoosh; no gopher face) on a cream disc r 6 at the front, and a
`ChromeTrim` valve stub r 1.5 at the back-left. The steps read in silhouette (fat, slimmer, droopy, flat), which is the
far read; the HUD marker (5d) is the exact one. Flat facets are wrong here: it is a manufactured inflatable, so smooth.
**Sockets (on each stage, moved with its shape):** `Whip` (the back, at the top of the tube, +Z along the whip), `Valve`
(the valve stub, +X out: the leak puff and unsuited crew's puffs), `Hand_L` (the top of the tube at the left front, for
the one-hand-on-the-ring pose).
**Tris:** 900 each. **Collision:** none.
**Attach:** a new socket `FloatRingSocket` on the `pelvis` bone (both crew and passenger meshes), the ring's centre at
the navel line. Inner r 25 clears the mannequin hips; one arm waves, the other rests a hand on the ring (`Hand_L`) so no
arm passes through it.

### 5c. The beacon: `SM_FloatRing_Whip` + the built suit beacon

A chrome whip from the ring's `Whip` socket, r 1.0 x 50, leaning back 10 degrees; its tip socket `Beacon` carries the
built `SM_Suit_Beacon_Off` / `_On`, **blinking 1 Hz** (the suit beacon's rule: someone is adrift, act now). The tip sits
above shoulder height so the slow spin rarely hides it. On the later stages the whip leans further (the `Whip` socket
tilts back 20 / 30 / 40 degrees on `_Half` / `_Low` / `_Flat`): the droop is part of the comedy. 60 tris.
**Why:** against the starfield the orange ring (145) and cream bands (235) carry the shape at short range; at 20 m and
beyond, and on the dark side of the ship, the blinking red triangle is the read. No other light, and no glow on the ring
(emissive is for signals only).

### 5d. The HUD marker over the person (gameplay-coder, UMG)

The F6c wrist strip's look: **FLOAT 0:32** in `Starlight` digits (the UI kit font) on an `Ink` pill (so it reads on the
cream hull and on space), with a `HazardRed` triangle chip and an Ink "!" at the left, blinking 1 Hz in step with the
beacon. When the timer runs out and the tug is called, it becomes **TUG 0:10** with a `ShuttleOrange` square chip,
steady (caution: a fee is coming), counting down the 10 s. Size, stacking and the name: see Review 3, item 4
(they replace this paragraph's first sizing). If an off-screen pointer is used, it is the existing adrift crew
pointer's look (F6c), not a new colour. Never Signal Blue here (the person is not an objective marker; the chip is the alarm).

### 5e. Motion and pose (gameplay-coder / physics-netcode, the look only)

Drift as the plan (30 cm/s aft, a 15 degree spread); spin slowly, about one turn per 8 s about the long axis with a
little tumble; one arm waving (a slow side-to-side wave, about 1 per second), the other hand on the ring. Passengers who
catch the thrown ring hold it in front with both hands (`Hand_R` / `Hand_L`) and stop waving. Nobody goes limp, flails
in panic or covers their face: they are having a mildly surprising day out.

## 6. The recovery tug

`SM_RecoveryTug` is **not built** (F6c built the honk, the notice and the 10 s wait; the mesh was a Should). Its brief
stands as written in `Docs/Art/EVA_Brief.md` section 21 (TUG 7, the cream round hull, the orange tyre fender ring, the
bubble cabin, the butterfly net on a telescopic arm, one `Starlight_Glow` dome lamp, 2,500 tris). No new tug brief.
**Recommendation (producer's call):** build it with stage 11. A floating passenger is outside for up to 55 s with the
pilot watching on the aft hull camera and the crew at the portholes; the net swing is the punchline of the whole event.
Without it the person just vanishes. Stage 11 adds one thing: the net hoop (r 80) swings round a floater with their
float ring on (102 across): the floater hides at the swing (as for crew), so no fit check is needed.
`SFX_TugScoop.wav` (EVA_Brief, F6c, Should) also not built: build it with the mesh.

## 7. FX (reuse first)

- **Warning, 3 s:** two `NS_Hiss` (whistle mode) at the rear door seal's top corners, HF (15, ±80, 220), world
  (±80, -415, 255), jetting inward and down, small. editor-operator adds two scene points on the door actor (not sockets
  on the lamp).
- **Burst:** `NS_HatchBurst` one shot at the rear door plane (built for the old outer hatch; the rear door is the hatch
  now), direction out (world +Y). Existing draft and lost-overboard bits do the rest.
- **Float leak (Should):** at each stage swap, one small `NS_SuitPuff` (cream) at the ring's `Valve`. Unsuited crew's 3
  puffs per 10 s use `NS_SuitPuff` at `Valve` as well (the ring "toots" them along).
- **3 Hz cap** as ArtStyle: nothing here switches brightness faster than the 1 Hz blinks.

## 8. Sounds (placeholders in `Tools/Audio/synth_sfx.py`; the Audio README table format)

| File | What it is | Goes in | Loop / one-shot | Unreal asset |
| --- | --- | --- | --- | --- |
| `SFX/SFX_SealHiss.wav` (new) | The rear door seal giving way: a thin hiss rising (filtered noise sweeping 2 to 6 kHz), two rubbery squeaks at 1.2 s and 2.4 s, cut dead at 3.0 s (the pop covers it). Volume 0.7 | Slot to add: at the rear door, warning start. ATT_SFX_Large | one-shot (3.0 s) | `/Game/Audio/SFX/SFX_SealHiss` |
| `SFX/SFX_BlowoutPop.wav` (new) | A huge cartoon cork "THWOOMP" (a 60 Hz thump with a bright pop on top) and the door's clang, a short metal rattle. Volume 1.0. The pre-flight pop (`Consequence`) keeps `SFX_HoldDoorBang` | Slot to add: at the rear door, burst start. ATT_SFX_Large | one-shot (1.0 s) | `/Game/Audio/SFX/SFX_BlowoutPop` |
| `SFX/SFX_BlowoutRush.wav` (new) | The air leaving: a roaring vacuum-cleaner rush at full from the start, pitch rising as it thins, ending in a comic draining "shloooop" at 2.7 s, then silence. Volume 0.6; if the inner door was sealed before the burst, the cabin hears it low-passed (800 Hz) at 0.3 | Slot to add: 2D ship-wide bed at burst start (like DraftWind) | one-shot (3.0 s) | `/Game/Audio/SFX/SFX_BlowoutRush` |
| `SFX/SFX_DraftWind.wav` (built) | The steady draft through the open door | Wire its slot now: loop while the steady draft is on after the burst | loop | `/Game/Audio/SFX/SFX_DraftWind` |
| `SFX/SFX_RingCatch.wav` (new) | The catch: a rubbery "WHUMP" (a soft 110 Hz thud) with a squeaky rubber "boing" tail. Volume 0.7 | Slot to add: at the ring when a floater grabs it. ATT_SFX_Medium | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_RingCatch` |
| `SFX/SFX_ReelRatchet.wav` (built) | Chunky ratchet clicks | Slot to add on `ALifeRingReel`: loop at `Crank` while held. Volume 0.4 | loop | `/Game/Audio/SFX/SFX_ReelRatchet` |
| `SFX/SFX_TugHonk.wav` (built) | The tug's double honk | Reused: the floater's timer runs out | one-shot | `/Game/Audio/SFX/SFX_TugHonk` |
| `SFX/SFX_FloatSqueal.wav` (new, Should) | A balloon neck squealing "pfweee", short and a little sad. Volume 0.4 | Slot to add: at the ring's `Valve` at each stage swap (3 per float). ATT_SFX_Medium | one-shot (0.7 s) | `/Game/Audio/SFX/SFX_FloatSqueal` |
| `SFX/SFX_BubblePop.wav` (new, Should) | A bubblegum "plip" as the bubble and ring appear; the same played at 0.8 pitch when they go | Slot to add: at the person. ATT_SFX_Medium | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_BubblePop` |

The PA line and the forced seat belt sign use what is built (the PA chime, the sign's lamp).

## 9. Tone review (the plan asks the art-director to check it)

- **PA:** "Please remain seated with your seat belt fastened. Which it already is. Right?" **Pass:** cheery, the joke is
  the airline's hope, nobody is blamed or hurt.
- **Floaters:** a bubble with a balloon knot, a branded swim ring, a wave, a slow spin, a squeaky deflate, a tug with a
  butterfly net. **Pass** as briefed. Rules for whoever animates or writes lines: no limp bodies, no gasping or choking,
  no panic flailing, no "lost in space" drama music; a towed passenger is Furious (a mood icon), not hurt.
- **Signage:** LIFE RING / IN CASE OF PASSENGER and IF FLASHING, HOLD ON / (TO ANYTHING BOLTED DOWN): the voice rule
  (caps, short, the joke in the second line). Pass.
- **No likeness:** the bubble, ring, tug and Gibby badge are generic period kit; no existing character, mascot or game
  look. The tug is a generic 60s tugboat.

## 10. Budgets, grey targets and in-game checks

| Asset | Tris |
| --- | --- |
| `SM_SealWarn_DoorHousing` / `_DoorFace_Off` / `_On` | 500 / 400 / 400 |
| `SM_SealWarn_Tile_Off` / `_On`, `SM_SealWarn_TileBracket` | 250 / 250, 80 |
| `SM_Airlock_Lens_Red_OffInk` | 100 |
| `SM_GrabHandle` | 360 (x 24) |
| `SM_LifeRing_Board`, `SM_LifeRing`, `SM_LifeRing_RopeDrum`, `SM_LifeRing_ReelPlate`, `SM_LifeRing_RopeSegment` | 900, 1,100, 300, 40, 80 |
| `SM_Float_Bubble`, `SM_FloatRing_Full` / `_Half` / `_Low` / `_Flat`, `SM_FloatRing_Whip` | 900, 900 each, 60 |

All on `MI_Palette` unless stated; roughness by cell (chrome 0.2, Ink and cream as their cells); glass on slot 1.

**In-game checks (editor-operator, screenshots in colour and grey):**
1. From bulkhead A looking aft during the warning: the door lamp's lit face is the brightest thing on the aft wall; the
   lit red keeps its red (not white) at the hold's exposure (the lamp test).
2. Each CYCLE tile from 1.5 m: SEAL WARNING legible lit and unlit; the PATIENCE card still visible.
3. A handle from 2 m in first person, on a rib and on a cream wall: the yellow sleeve on slate is the first thing seen.
4. The LIFE RING station from the rear doorway (3 m): the header reads; the ring's yellow is the strongest value on the
   board; the empty hook shows its halo.
5. A floater at 5, 10 and 15 m behind the door, seen from the doorway and on the aft hull camera feed: the ring (orange
   about 145, cream 235) against space at or under 40; the beacon visible blinking; the stage swap visible at 10 m.
6. The pilot's view: the DOORS & AIR REAR DOOR lens blinking red to Ink, from the pilot seat.

## 11. Notes for the other agents

- **gameplay-coder:** lamps are sibling-mesh swaps from the replicated blowout phase (1 Hz, on-phase first, off = the
  `_Off` / `_OffInk` meshes); the REAR DOOR row uses `_OffInk` only while blinking. The float stage index from the
  replicated float timer (45-30-15-5 s left), the whip socket per stage, the HUD marker (5d), the bubble and ring attach
  and detach, owner-no-see on the bubble only. Sound slots as section 8. The lever on the LIFE RING reel is fixed at
  FREE; the needle uses 1,500 cm.
- **physics-netcode:** the ring's collision is a convex disc r 35 x 18; the cosmetic rope uses
  `SM_LifeRing_RopeSegment` with the hose pattern; the catch test can use the ring's `Catch` socket (its centre).
- **editor-operator:** placements in sections 2, 3 and 4 (world coordinates given; the hold wall's arc above Z 150 means
  the board is pitched about 17 degrees); add `HelmetSocket` and `FloatRingSocket` to the passenger mesh if missing and
  `FloatRingSocket` to the crew mesh; the two hiss points on the rear door; the checks in section 10. Report any
  handle you had to move more than 20 cm and why.
- **Plan note for the producer:** the LIFE RING station's spot in `PassengerExtras_Plan.md` section 4 ("about HF (180,
  +190, 110)") is the AFT extinguisher's spot; this brief moves it to bay 300 (HF (300, +191, 208) board, (232, +200, 95)
  reel). The plan text could carry a short correction note.

## 12. Calls made here (art-director, 18 Dec 2026; ArtStyle open question 21)

1. The LIFE RING station moves to bay 300 starboard (the plan's spot is the AFT extinguisher); 3 m from the door, not
   1.8 m.
2. The thrown LIFE RING is Hi-Vis Yellow with slate wraps (a tool); the worn float ring is Shuttle Orange with cream
   bands and the G badge (airline issue).
3. The bubble is a round ball with a balloon knot and an orange collar, never the crew's egg helmet.
4. The float deflates in four sibling meshes (45-30-15-5 s); the beacon is the built suit beacon on a chrome whip that
   droops as the ring empties.
5. SEAL WARNING blinks 1 Hz (act now), off to Ink, for the 3 s warning only; three sizes (door housing, 1.5x annunciator
   tile on both CYCLE panels, the REAR DOOR lens in the cockpit, the tile there a Should).
6. Grab handles: chrome loop, Hi-Vis sleeve, slate plate; starboard rib 400 and 600 handles go on the wall beside the
   luggage rack; cabin handles on ribs 1,400 and 1,600 and the aft wall, movable 60 cm to match a seat row.
7. Safety kit carries no gags; the jokes are on stencils, cards, the float and the tug.
8. The tug mesh is recommended for stage 11 (producer's call, not Jake's).

## Review 1: renders 42 (art-director, 18 Dec 2026)

Sheet `Art/FirstPlayable/Renders/42_Blowout.png` (+ `_Gray`), 11 tiles; deviations as listed in the README's Blowout
section. Grey in space: float orange 181, cream band 254, space 24 (targets 140+ against 40 or less: met).

**Verdict: pass with four small mesh fixes (pipeline-artist).** None blocks import; all four can go in one rebuild.

### What passes
- **Handles:** chrome loop, yellow sleeve, slate plate read first on ribs and on cream walls, in colour and in grey.
  The starboard handle beside the rack, on the wall forward of rib 400, is where the brief put it.
- **LIFE RING station:** the board on the arc facet, the header (LIFE RING / IN CASE OF PASSENGER) legible from the door
  tile, the cream halo behind the empty hook, the yellow ring with slate wraps as the strongest value on the board, the
  cream-and-slate rope (clearly not the orange-and-cream tether), the reel family matching the EVA corner.
- **The thrown ring and the float ring never read alike** (yellow and slate against orange and cream), also in grey.
- **SEAL WARNING:** the door housing, the 1.5x tiles on both panels, the lens set with its Ink off state: shapes and
  legends right; off states read as dark bulbs.
- **Floaters:** round bubbles with the orange collar and knot (nothing like the crew's egg helmet), the whip beacons
  above the shoulders, the orange ring the strongest shape on space at both distances; at 14 m the rings and red tips
  still read. Tone: comic, nobody hurt.
- **The tug:** cream round hull, orange fender with Ink tyres, bubble cabin, dome lamp, TUG 7, the badge, the net
  round a floater: the brief's silhouette and the right joke.

### Deviations
1. **Hook at board Z +5.2, 22 out:** accepted (the ring hangs clear under the header and its 18 thick tube needs the
   reach). The `Hook` socket and the hung `UsePoint` move with it.
2. **Standoffs follow the wall arc:** accepted (better than straight rails).
3. **Wraps at 0 / 90 / 180 / 270:** accepted; the brief contradicted itself (wraps at 45s, hand sockets "at the 90 / 270
   wraps"). Brief corrected.
4. **Float ring inner r 25, Full 102 across:** accepted; my outer r 38 did not fit tube r 13 with inner r 25. A big swim
   ring is the better read at range, and the tug's net (hoop 160 across) still swallows it. Brief corrected.
5. **RING plate at cap 1.3:** **fix** (item C below). Text under 2 cm on a prop is unreadable at arm's length.
6. **OffInk "!" in Panel Slate:** accepted. An Ink "!" on an Ink lens would vanish; the slate mark matches the tile's off
   legend.
7. **Tri overruns** (bracket 110 / 80, housing 504 / 500, plate 41 / 40): accepted.
8. **Tug without collision:** as briefed (scenery; the pickup is a teleport).

### Fixes (pipeline-artist)
- **A. Low stage: lose the pinch.** The front V reads as a pinch (or a heart) in plan. Keep the ring round from above;
  instead the front third of the tube drops 6 and slims to r 6, with one soft crease of two facets across the tube at
  the front. The back stays at r 7.
- **B. Flat stage: limp, not twisted.** Remove the twist. Keep it round in plan, the whole hoop tilted about 20 degrees
  front-down (front 15 below the back), the tube flattened to 14 x 3, and a slow wave along the outer edge (4 crests,
  2 high) for the crinkle. It must read as "deflated and hanging on the hips", not "broken and falling off".
- **C. RING plate:** replace the text with a pictogram: an Ink ring outline (outer r 1.8, stroke 0.6) with four short
  wrap ticks, centred on the plate. Reads at 1.5 m; the board above already says LIFE RING.
- **D. CYCLE tile bracket tabs:** the two tabs land on the taped PATIENCE card and hide its ends. Move them out to the
  back plate's corners (at least 8 from the centre each side; the card is 14 wide), so the card shows whole.
- **E. Door card (your doubt): yes, enlarge it** to 48 x 14 with cap 4.5 / 2.4 (brief corrected). It teaches the handle
  rule, so it must read from the middle of the hold. editor-operator checks it clears the tether conduit on the
  port side of the bulkhead (the card spans HF Y -42 to -90, world X -42 to -90: "right of the housing" as read from
  inside the hold, facing aft, is port; corrected in Review 2).

### Can wait for in-level lighting (editor-operator, brief section 10)
- The hold tiles saturate near the preview lamps, so grey values there are not evidence. In particular the lit
  `HazardRed_Glow` faces render salmon pink here: the in-level lamp test (check 1, 2 and 6) must show them red, not pink
  or white, at the hold's and the cockpit's exposure. If they wash out, lower `MI_Palette_Sign`'s exposure compensation
  on these faces (editor-operator), not the swatch.
- The door lamp from bulkhead A at 12 m is small in tile 1; check 1 decides it in-level. If the lit face is not the
  brightest thing on the aft wall there, report back before changing the mesh.

### Optional (no action needed)
- The tug's net bag reads a little like a cage. If the tug is touched again, taper the bag to a rounded point behind
  the hoop (a cone, not a cylinder) so it reads as a butterfly net.

### The reel needle (physics-netcode's question): use the built formula
Use the built tether reel's code formula, `yaw = -135 + 270 x (1 - rope out / rope length)` with length 1,500. Both
reels share the body and its dial face, so the needle must move the same way on both: on the green band at home, on the
red band at the end of the rope. The brief's `135 - 270 x ...` was copied from `EVA_Brief.md`, which states the angle in
the mesh's own frame; the code's UE yaw runs the other way. Brief corrected. Check by eye once: needle on green with the
ring on its hook.

## Review 2: renders 42, fixes A to E (art-director, 18 Dec 2026)

Sheet `Art/FirstPlayable/Renders/42_Blowout.png` (+ `_Gray`), now 12 tiles. **Verdict: pass. Nothing left for
pipeline-artist on stage 11.**

- **A. Low stage:** the pinch is gone; the ring is round from above with a soft front sag. The crease 30 degrees off the
  centre line so it misses the G badge: accepted (the badge must stay whole).
- **B. Flat stage:** limp, round and untwisted; it reads as deflated on the hips. A tilt of about 13 degrees instead of
  20: accepted. The front 15 below the back is the number that matters, and on a 102 cm ring that is 13 degrees; my 20
  did not fit my own drop.
- **C. RING plate:** the ring pictogram with wrap ticks reads beside the built REEL legend at the dial. Pass.
- **D. CYCLE bracket:** the legs now stand outside the PATIENCE card; the card shows whole (the grey strips on it are its
  own tape tabs). Pass, on both panels.
- **E. Door card:** IF FLASHING, HOLD ON / (TO ANYTHING BOLTED DOWN) reads at the larger size. The cream card on the
  cream bulkhead shows only by its tape tabs: accepted, the words are the read. **Side corrected:** the card is to the
  right of the housing as seen from inside the hold facing aft, which is **port**, HF Y -42 to -90, world X -42 to -90.
  Review 1 said +42 to +90 (a handedness slip); the text above is corrected. editor-operator checks the card against the
  **port** tether conduit and the door button and latch lever below it.
- **Tug net (optional item):** the bag now tapers to a point behind the hoop and reads as a butterfly net. Pass.
- **Still open for the level (editor-operator, brief section 10):** the lamp test (lit red stays red, not salmon pink or
  white, at the hold's and cockpit's exposure), the door lamp from bulkhead A at 12 m, and the floaters on the aft hull
  camera.
- **For when the cabin refit lands (`Docs/ShipLayout_Plan.md` section 19 on master):** the handle table in section 3
  gains three handles (rib 1,800 both sides, bulkhead B's cabin face port), 27 in all; the "clear of the toilet cubicle
  (bay 1,700)" note on rib 1,600 drops. Apply it with the refit, not now.

## Review 3 (in level): stage 11 level check (art-director, 18 Dec 2026)

Shots in `Saved/Shots/Stage11/`: `s11_G_doorlamp_on_forced_both.png`, `s11_F_floaters_*`, `s11_J_joiner_view_*`.
**Passed in level:** handles from 2 m, the LIFE RING station from 3 m, the DOORS & AIR lens. **Fails: the door lamp,
and two floater reads.**

### 1. Door lamp: yes, switch the lit face to `MI_Palette_Lamp` (my brief's error)

The brief put `SM_SealWarn_DoorFace_On` on `MI_Palette_Sign`. That rule predates `MI_Palette_Lamp`: at the hold's
exposure the 1.5x sign strength clips Hazard Red to salmon (249 / 102 / 100) and lifts the lettering to white. ArtStyle
already says every lamp whose colour carries meaning goes on `MI_Palette_Lamp`, and the tiles and lens that pass are on
it. Your proposal is the fix. No bigger lamp, no stronger emissive, no new instance, no light.
- **editor-operator (now, in the editor):** on the asset `SM_SealWarn_DoorFace_On`, set material slot 0 to
  `MI_Palette_Lamp`; save. `_Off` and the housing stay on `MI_Palette`.
- **pipeline-artist (import script):** in `Art/FirstPlayable/import_to_unreal.py`, move `SM_SealWarn_DoorFace_On` from
  `SIGN_FACES` to `LAMPS`, so a re-import keeps it. Check the letters and the "!" sit on the Ink cell (4), not a glow cell.
- **Pass numbers (re-shoot the same two views, lamp forced on):**
  - 3 m: the lit face's median within R 200 or more, G 80 or less, B 90 or less (the swatch is 230 / 57 / 70); the
    letters and "!" each channel 60 or less; the `_Off` face 40 or less.
  - 12 m from bulkhead A: the face reads red, not pink: median R 170 or more and R at least 100 above G. It does **not**
    have to be brighter than the ceiling lights; a white light always wins on value. The red hue, the blink and the slate
    frame are the read.
- **Fallback, only if 12 m still fails after the swap:** pipeline-artist scales the housing and face 1.25x (housing 90 x
  35, face 82 x 27, lens side 20, cap 8); same placement, bottom edge still 18 above the door.
- ArtStyle "Two emissive strengths" now says it outright: `MI_Palette_Sign` is only for neutral lit faces (Starlight,
  like the FASTEN SEAT BELTS sign); a lit face in a reserved colour goes on `MI_Palette_Lamp`, text or not.

### 2. The bubble at the Flat stage

In `s11_F_floaters_flat_server.png` the head is bare: no glints, and no orange collar either. The collar is opaque, so
this is not the glass being too clear: **the bubble is not drawn**. editor-operator confirms with the same shot at the
Full stage (same spot, same angle) and the bubble component's visibility at Flat on both machines. Likely a code slip
(gameplay-coder): the stage swap must toggle only the four `SM_FloatRing_*` meshes and move the whip; the bubble stays
from ejection until rescue or pickup. No art change.

### 3. Floaters lining up at 11-16 m (a drift-number recommendation for the producer)

From the doorway, ejected people drift straight down the door axis and stack behind each other, so from 11 m only the
front one reads. For the art read they need about 1.5 m between them sideways at 15 m (6 degrees apart or more).
**Recommendation:** a random yaw spread of ±20 degrees off dead aft (not 15 in total) plus ±10 degrees of pitch, and
each person keeps their sideways position across the doorway at the moment they cross the door plane. That is the
plan's drift number (`PassengerExtras_Plan.md` section 4, "a 15 degree random spread"), so it is the producer's and
physics-netcode's call; nothing else in the art depends on it.

### 4. HUD markers (gameplay-coder): smaller, stacked, one label per person

They dominate at 11-16 m: each person carries two labels (the passenger seat tag "NAME (1A) NO BELT" and the FLOAT
pill), at a fixed size while the body shrinks.
- **One label outside:** hide the passenger seat and belt tag while the person is outside. The pill shows the surname
  and the time: **PLOOM 0:41** (the red chip says "adrift"; the word FLOAT is not needed). Crew: their player name. The
  TUG pill: **PLOOM TUG 0:10** with the orange chip.
- **Size:** pill height 22 px at 1080p up to 6 m, shrinking linearly to 16 px at 15 m, never under 16. Text in the pill
  at 70 % of its height.
- **Opacity:** pill 100 % up to 8 m, 70 % beyond; the red chip always 100 % and blinking.
- **Anchor:** 30 cm above the top of the bubble in world space, so the pill never covers the body or the ring.
- **Stacking:** where two pills' screen boxes overlap, the farther one moves up by its height plus 2 px (repeat for a
  third), so they never sit on top of each other.
- Debug text (the cyan status block in the joiner view) is not part of this; it is off in Shipping.

### Review 3, addendum: the door lamp on `MI_Palette_Lamp` (art-director, 18 Dec 2026)

Re-shot after the swap (`s11_RI_lamp_on_server.png`, `s11_RI_lamp12_on_client1.png`): lit face (255, 118, 107) at 3 m,
letters (114, 56, 49), off face (55, 49, 39), 12 m (246, 126, 118).

**Verdict: accepted as it is. No further change, no child material.** My 3 m numbers in item 1 were the swatch's own
values, which no emissive survives in the hold's exposure; they were the wrong bar. The bar is ArtStyle's lamp test (the
lit pixel keeps its swatch's strongest channel and is not white), and this face passes it with room: R leads G by 137
and B by 148. In the shot it reads red on its slate frame, the letters are dark and legible, and it blinks.
- **Letters:** (114, 56, 49) is not a glow cell. A glow-cell letter would measure like the face (255, 118, 107); these
  sit at about half of it. That is the red bleeding into thin strokes at 3 m (anti-aliasing and bloom). In grey they sit
  about 78 levels under the face (luma 68 against 146), so they read.
- **Off face:** (55, 49, 39) is the Ink cell lit by the hold's bright ceiling. It is an unlit surface, so it can't get
  lower, and the on/off flip is about 95 levels of luma. That is the read the blink needs.
- **Why not a dimmer child instance (`MI_Palette_Lamp_SealRed`):** it would split the lamp language. This would be the
  only red lamp on its own strength, and the next agent would have to know about it. It would also dim the 12 m read,
  which is the one that matters, to fix a 3 m number nobody sees as wrong.
- **Corrected pass numbers for any lit Hazard Red face on `MI_Palette_Lamp`** (replacing item 1's 3 m line):
  - Lit face: R 230 or more, with G and B each at least 100 under R.
  - Letters or icon: luma at least 50 under the lit face's luma.
  - Off face: luma 60 or less.
  - 12 m: R 170 or more and R at least 100 over G (unchanged).
- Nothing for editor-operator or pipeline-artist. The import script change (`SM_SealWarn_DoorFace_On` in `LAMPS`) still
  stands so a re-import keeps the swap.
