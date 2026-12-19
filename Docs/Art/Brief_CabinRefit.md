# Art brief: the cabin refit (jump seats, roundel, ship map, galley stencil, toilet cubicle)

**From:** art-director, 18 Dec 2026. **Status:** brief; nothing built. For after passenger stage 11.
**For:** pipeline-artist (meshes), with placement notes for editor-operator.
**Spec:** `Docs/ShipLayout_Plan.md` section 19 (on master, PR 43): cabin HF X 1,230 to 2,000, bulkhead B at 2,000 to
2,015, the new solid bay 1,900. World = (HF Y, -400 - HF X, 35 + HF Z).
**Style:** `Docs/ArtStyle.md`. Cabin finish: cream walls, walnut dado 0-60, orange band 60-75, chrome-capped ribs.
Bulkhead B's cockpit face: plain cream, slate kick band 0-20. No new palette cells.
**Golden assets:** `SM_Cabin_Seat` (belt lamp, badge), `SM_FlightDeck_PilotSeat` / copilot seat (seat height, EyePoint),
`SM_RepairLocker` (the board), `SM_Ship_BulkheadB` (its sign and plate style), the G badge helper.

## 1. Cockpit jump seat: `SM_Cockpit_JumpSeat`, `SM_Cockpit_JumpSeat_Pan`

A 60s airliner crew jump seat, two placed, on bulkhead B's cockpit face either side of the door, facing the nose.
Folded, it is a flat slate panel with a yellow pull tab; down, a cream seat with a teal back.

**`SM_Cockpit_JumpSeat`** (the fixed back). Pivot: on the wall face at floor level under the seat's centre line,
**+X out of the wall (toward the nose), +Y to the sitter's left, +Z up**.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Back frame | 50 W x 80 H x 2, Z 40 to 120, corner r 5, bevel 0.8, `ChromeTrim` lip 1 | `PanelSlate` |
| Back cushion | 44 W x 56 H x 4 on the frame, Z 56 to 112, two horizontal tufting grooves | `CabinTeal` |
| Head plate | Above the cushion, Z 113 to 120: **CREW ONLY** (Ink on a `HullCream` plate 30 x 6, cap 3.5) | as stated |
| Hinge brackets | Two `ChromeTrim` barrel hinges r 2 x 8 at Y ±18, axis along Y at X 6, Z 42 | `ChromeTrim` |
| Belt lamp | A dome r 5 (1.5x, the passenger seat rule) on the frame's top edge, at Y +18 | separate meshes, below |

**`SM_Cockpit_JumpSeat_Pan`** (the moving part). Pivot: on the hinge axis, at the pan's back edge centre, X 6, Z 42.
At rotation 0 the pan is **down**: 46 W x 42 D x 5 (X 6 to 48), top at **Z 47**. Folded is +90 degrees about Y (up
against the back).

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Pan | 46 x 42 x 5, corner r 4, bevel 1; top cushion 42 x 38 x 2 | `HullCream` shell, `CabinTeal` cushion |
| Underside | A `PanelSlate` skin with two stencil lines (seen when folded): **PLEASE RETURN SEAT TO** / **THE UPRIGHT POSITION** (Ink on a `HullCream` plate 34 x 9, cap 2.6 / 2.6). The joke: it only reads when the seat is already upright | as stated |
| Pull tab | On the pan's front edge, centred: a tab 12 W x 4 x 1.5 that becomes the top of the folded seat, **PULL** (Ink, cap 1.6) | `HiVisYellow` (use this) |
| Lap belt | Two strap halves 5 wide hanging off the pan's sides to 15 below its top, each with a chrome buckle half 6 x 4 | `ShuttleOrange`, `ChromeTrim` |

Folded depth from the wall: about 12 (the back 6 plus the pan's 5 thickness and the tab). Down, it reaches X 48 (HF
about 2,063), clear of the walk line from the door (world X ±50) to the pilot seats.

**`SM_Cockpit_JumpSeat_Lamp_Off` / `_On`** (sibling pair at the back's `Lamp` socket, 60 tris each): the passenger
seat's belt lamp: `_Off` `PanelSlate`, `_On` `GoGreen_Lamp` (cell 23) on `MI_Palette_Lamp` (belted = safe; Review 1). Steady.
**Should: `SM_Cockpit_JumpSeat_Fasten_Off` / `_On`** (at socket `Fasten`, 80 tris each): a mini FASTEN SEAT BELTS sign
14 x 5 above the back (Z 128), the cabin sign's look: `_On` face `Starlight_Glow` with Ink belt icon and **FASTEN**,
`_Off` `PanelSlate` with `StationPanel` icon. Driven by the console seat belt switch.

**Sockets (on the back):** `SitPoint` (X 27, Y 0, Z 47: the pan's top centre when down), `EyePoint` (X 30, Z 47 plus
the copilot seat's EyePoint height above its cushion; editor-operator matches), `UsePoint` (the pull tab when folded:
X 9, Z 90; and the pan centre when down), `Lamp`, `Fasten`, `PanHinge` (the pan's pivot), `ExitPoint` (X 75, Y 0, Z 0).
**Collision:** back: one box 50 x 6 x 80. Pan: one box 46 x 42 x 5 (moves with it; no pawn block needed while folded).
**Tris:** back 650, pan 450 (with stencils and belt), lamps 60 each: about 1,220.
**Grey:** folded, the slate pan (82) with the yellow tab (202) on the cream wall (235): "a thing to pull". Down, the cream
pan and the teal back (104) read as a seat; the lit green dome tells belted from across the cockpit.
**Placement (editor-operator):** `JS_JumpSeat_Port` and `JS_JumpSeat_Stbd`: pivots on bulkhead B's cockpit face at
world **(±120, -2,415, 35)**, yaw -90 (facing the nose); the pan centres land at about world Y -2,442 (the plan's
-2,440). Check the seated view: the windshield and the Hull Status Board in view at ±110 yaw.

## 2. The Gibby roundel on the flanks: `SM_ShipExt_Roundel`

Bay 1,900 has no portholes; each flank gets the **G badge as a roundel**. **Art call: on the porthole line, not above
the stripe.** Above the stripe (Z 220 to 280) it would sit under the flank rail at Z 260 (no rail may cross livery or
wordmarks). On the porthole line it continues the row of round windows as a deliberate "and here is Gibby", which is
what the plan wants.

- **Build:** the badge helper at **r 30** (60 across): `ShuttleOrange` outer ring r 30 to 24, `HullCream` disc r 24,
  Ink **G** (cap 26), the `CabinTeal` swoosh under it, and an **Ink rim** r 30 to 31.5 (the plan's Ink ring) so it reads
  on the cream hull. No gopher face (ArtStyle question 2). Flat decal 0.3 thick, conformed to the hull's curve.
- **Pivot:** the disc centre on its back face, +X out of the hull, +Z up. 120 tris. No collision.
- **Placement:** sockets `Roundel_Port` / `Roundel_Stbd` on `SM_ShipExt_Hull` (rebuilt for the longer tube): centre
  HF (1,900, ±220, 108), world about **(±220, -2,300, 143)**, the same Z as the porthole centres. The rib seams at HF
  1,800 and 2,000 stay clear by 70. Mirror the port one so the G reads correctly from outside on both flanks.
- **Grey:** the Ink rim and the cream disc (27 / 235) carry it on the cream hull; the orange ring (145) reads as livery.
- Fleet number: stays where it is (GS-112 on the cheeks and the fin). Not here.

## 3. The SHIP MAP plate on the repair board: `SM_RepairLocker` re-export

The board loses its porthole cut-out at (x 0, z 110): fill it with the board's slate (3 thick, flush with the board),
then mount the plate there. Everything else on the board stays.

- **Plate:** a `HullCream` disc **r 28** (the plan's r 30 would touch the board's top edge at z 140), centre (x 0, z 110),
  1 thick, 0.5 proud, a `ChromeTrim` rim 1.5 wide, four chrome screw heads.
- **Header (top arc of the plate):** **SHIP MAP** (Ink, cap 3.5). **Footer:** **YOU ARE HERE** (Ink, cap 3) /
  **(APPROXIMATELY)** (Ink, cap 1.8).
- **Map:** the ship in plan view, 44 long, Ink line 0.6: the tube, the cone, the wings, the three rooms split by the
  two bulkheads, labels **HOLD**, **CABIN**, **FLIGHT DECK** (Ink, cap 1.6). **Nose to the right** as you stand at the
  board (on the port wall facing port, the nose is on your right), so the map matches the ship.
- **YOU ARE HERE: a `SignalBlue` diamond** (information is Signal Blue, its shape the diamond), 3 across, on the repair
  kit's spot (port wall, the forward end of the cabin). **Art call:** the plan said "a red dot"; Hazard Red is reserved
  for danger.
- Two tiny `ShuttleOrange` squares on the map at the AFT and FORE extinguisher spots (Could; skip if it crowds).
- **Tris:** plus about 400 on the board. No new sockets.
- **Mirror check:** on the port wall the board's local +X points aft (the plan), so the plate's map is drawn for that
  frame: build it facing out of the board and read it in the render from the cabin side.

## 4. The REFRESHMENT & RELIEF CENTRE fascia: `SM_Cabin_GalleyFascia`

Over the Gibby Fizz cabinet and the toilet cubicle, starboard, bay 1,900 (HF 1,810 to 1,995).

- **Wording (art-director's final word):** **REFRESHMENT & RELIEF CENTRE** (cap 7, condensed to 0.75 if needed) /
  **(PLEASE DO NOT MIX THEM UP)** (cap 3). The voice rule: caps, short, the joke in the second line.
- **Build:** a fascia board **180 W x 30 H x 3**, corner r 4, `CabinTeal` with a `ChromeTrim` lip; letters `HullCream`
  (the plan's "cream stencil"; cream on the cream wall would not read, so it sits on teal); the G badge r 8 at the left
  end. Pivot: the board's back centre, +X out (toward the aisle), +Z up.
- **Mount:** in the plane of the cubicle's door face (world X about +108), facing the aisle (port), bottom at Z 212.
  The forward half sits on the cubicle's top edge; the aft half hangs on two `ChromeTrim` drop rods r 1 from the hull
  arc above the galley. The wall arcs in above Z 150, so it cannot go flat on the wall over the cubicle.
- **Placement:** board centre about world **(108, -2,302, 262)** (HF (1,902, +108, 227)). Clear of the FASTEN SEAT
  BELTS sign over the door (world X within ±50).
- **Tris:** 450 (text). No collision.

## 5. The toilet cubicle: `SM_Cabin_WC_Shell`, `_DoorLeaf`, `_Slider_Vacant` / `_Occupied`, `_Loo`

Stage 8's cubicle, now in the starboard forward corner (plan 19.2): footprint **90 x 90**, HF X 1,905 to 1,995, world X
+110 to +200. Its forward side is bulkhead B, its outboard side the hull; the shell is the other two walls and a roof.

| Mesh | Build (cm; pivot = floor at the cubicle's inboard aft corner, +X toward the nose, +Y outboard, +Z up) | Swatch | Tris |
| --- | --- | --- | --- |
| `SM_Cabin_WC_Shell` | Aft wall (90 long) and inboard wall (90 long) 4 thick, 205 tall; the inboard wall has a 62 x 192 door opening centred; a roof at Z 205 meeting the hull arc (its outboard edge trimmed to the arc); a walnut dado band 0-60 and the orange band 60-75 continuing the cabin's; chrome edge trims | `HullCream`, `WalnutVeneer`, `ShuttleOrange`, `ChromeTrim` | 800 |
| `SM_Cabin_WC_DoorLeaf` (placed twice: a bifold) | A leaf 30 W x 190 H x 3, corner r 2, a `ChromeTrim` piano hinge on one edge; a slate kick plate 0-20; on the aft leaf a slate pull knob r 2.5 at Z 100 | `HullCream`, `PanelSlate`, `ChromeTrim` | 150 each |
| `SM_Cabin_WC_Slider_Vacant` / `_Occupied` | A `PanelSlate` bezel 18 x 6, 1.2 wide (1.5x; Review 1, was chrome) on the aft leaf at Z 145, a window 15 x 4: **VACANT** (Ink on `HullCream`, cap 2.6) / **OCCUPIED** (`HullCream` on `Ink`, cap 2.6) | as stated | 60 each |
| `SM_Cabin_WC_Loo` (Should) | Seen when the door bursts open: a chrome bowl on a plinth, a cream lid, and a taped card on the back wall **PLEASE DO NOT FLUSH** / **DURING LAUNCH** (Ink, cap 3 / 2) | `ChromeTrim`, `HullCream` | 400 |

- **Slider colours, art call:** dark OCCUPIED against light VACANT (Ink and cream), not the usual red and green: red is
  danger and green is safe/done in the bible, and an occupied toilet is neither. It flips value, so it reads from 2 m
  in grey; it is stage 8's clue ("OCCUPIED and nobody is missing").
- **The door:** a bifold, two leaves on a top track; code folds the aft leaf about the aft jamb and the second leaf
  about the first's edge (or simply rattles both for the 1 s stowaway rattle, then folds open).
- **Sockets (shell):** `DoorHinge` (the aft jamb, floor), `Slider` (the slider seat on the shut aft leaf, +X out toward
  the aisle), `UsePoint` (the door centre at Z 110, toward the aisle), `StowawaySpot` (the floor centre inside),
  `ExitPoint` (60 into the aisle from the door).
- **Collision:** the shell as boxes (walls, roof); each leaf one box.
- **Placement:** pivot at world about **(110, -2,305, 35)**, yaw -90 (local +X to the nose, world -Y; local +Y
  outboard, world +X). The plan's spot (155, -2,350) is the footprint's centre. The purser's hooks go on bulkhead B
  between the door frame and the cubicle (world X +65 to +105); keep that strip clear.
- **Grey:** the cream box with its walnut dado reads as cabin furniture, not cargo; the slider is the only dark-light
  flip on it.

## 6. Notes

- **`SM_Ship_CabinSegment_Solid`** (the new bay; pipeline-artist, from the plan's placement table): the cabin segment
  without porthole cut-outs, same ribs, dado and finish; nothing else is new inside.
- **Grab handles:** the stage 11 brief's section 3 gains three handles when this lands (rib 1,800 both sides, bulkhead
  B's cabin face port at world (-180, -2,385)), 27 in all. On rib 1,800 port, clear the repair board's aft end; on
  starboard, the Gibby Fizz cabinet.
- **Budget for the refit:** jump seats 2 x 1,220, roundels 2 x 120, map plate 400, fascia 450, cubicle about 1,620
  (with the Should loo): about 5,200 tris.
- **Art calls made here (overrule any; to go into `Docs/ArtStyle.md` open questions when the refit lands):** the roundel
  on the porthole line (the flank rail rules out "just above the stripe"); the YOU ARE HERE mark a Signal Blue diamond,
  not a red dot; the slider Ink and cream, not red and green; the fascia teal with cream letters and the wording
  REFRESHMENT & RELIEF CENTRE / (PLEASE DO NOT MIX THEM UP); the jump seat's upright-position stencil on the pan's
  underside.
- **Checks (editor-operator, after the build):** from the cockpit door, both folded jump seats read as "pull here"; a
  seated crew member's view takes in the windshield and the Hull Status Board; from the cabin's aft end, the fascia's
  first line reads; the roundel from the F7 berth camera and the flank hull camera; the map from 1.5 m at the board.

## Review 1: renders 43 and the 2 m longer ship (art-director, 18 Dec 2026)

Sheets: `Art/FirstPlayable/Renders/43_CabinRefit.png` (+ `_Gray`), 12 tiles; re-renders `30_ShipExterior`,
`31_ShipInterior`, `32_SeatEyes`, `33_ShipZones`, `36_DashCulled` (+ `_Gray`).

**Verdict: pass with four small fixes (pipeline-artist).** None blocks the build thread; all go in one re-export.

### What passes
- **Roundel:** orange ring, cream disc, Ink G, teal swoosh and the Ink rim, on the porthole line in the blank bay: it
  reads as livery, not a missing window, also in grey. (Recheck shot: show the other flank too, so the mirrored G is
  seen reading right.)
- **SHIP MAP:** nose to the right, the three rooms, SHIP MAP / YOU ARE HERE / (APPROXIMATELY), and the Signal Blue
  diamond on the forward port end of the cabin, where the kit is. The board keeps its tools, halos and header.
- **Jump seats:** folded, a slate panel with the yellow PULL tab and the upright-position stencil (the joke reads);
  down, a cream pan and teal back that read as a seat; CREW ONLY legible; from the cockpit both flank the door and the
  walk line stays clear.
- **Galley and WC:** the cubicle continues the cabin's dado and band, so it reads as furniture; the fascia (teal,
  cream letters, badge, drop rods) reads from the aisle; the Gibby Fizz sits clear of the door.
- **Re-renders of the longer ship:** the extra bay keeps the stripe, seams, rails and rib rhythm; the interior,
  zones, seat eyes and dash views show no regressions from the move.

### Departures
1. **Pan hinge at Z 47:** accepted, as long as the pan's top stays at Z 47 when down (`SitPoint` unchanged).
2. **Belt lamp on the sitter's left:** that is the brief (Y +18, +Y = the sitter's left). Fine.
3. **Two cubicle door leaf meshes:** accepted.
4. **Lap belt halves on the back, not the pan:** accepted. Real jump seats belt to the frame, and the halves don't
   swing with the pan.
5. **Tri overruns from lettering** (fascia 934 / 450, back 759 / 650, pan 563 / 450): accepted. The refit stays near
   its 5,200 total, and text is what those pieces are for.

### Fixes (pipeline-artist)
- **A. Jump seat lamp:** the lit dome renders cyan. My brief's error: on `MI_Palette_Lamp` a Go Green lens uses
  **`GoGreen_Lamp` (cell 23)**, not `GoGreen_Glow` (ArtStyle). Move `_Lamp_On` to cell 23, and put
  `SM_Cockpit_JumpSeat_Lamp_On` in `LAMPS` in `import_to_unreal.py`. (The passenger seats' belt lamps also read cyan; they are
  the existing "Follow-up: add SM_Cabin_Seat_BeltBuckled" in that file, not part of this fix.)
- **B. Mini FASTEN sign, `_On`:** the lit face loses the word FASTEN; only the icon shows. Put the legend on the Ink
  cell (4), cap 2.0 (was smaller), and the lit face on `MI_Palette_Sign` (a neutral Starlight face, the cabin sign's
  rule) so it does not bloom over the letters.
- **C. WC slider:** VACANT shows as loose text; the chrome bezel vanishes on the cream leaf. Make the bezel
  `PanelSlate`, 1.2 wide, round both windows (brief corrected), so VACANT reads as a slider window and OCCUPIED as the
  same window gone dark.
- **D. SHIP MAP close-up streaks:** fine vertical streaks run across the slate board and the cream plate. Check for
  coplanar faces: the slate fill disc against the board's front face, or the plate's back against the board. Weld the
  fill into the board's front (one face, no disc on top of it) and delete the plate's back face, keeping it 0.5 proud.
  If nothing is coplanar, it is the preview renderer's shadow; editor-operator confirms in the level shot at 1.5 m.

## Review 2: in level, and the EVA reel dials (art-director, 18 Dec 2026)

Shots in `Saved/Shots/CabinRefit/`.

### 1. The reel dials: fix (pipeline-artist), the one thing Jake named

**Why they still don't read:** the dial plate on `SM_TetherReel_Body` leans 30 degrees **sideways**, along the wall
(`build_eva.py`: `nz = (0, Hs * 0.5, 0.866)`, local +Y). That was right when the reels hung on the locker's two ends and
the operator stood beside them. On bulkhead A the operator stands **in front**, out along the axle (+X), so both dials
show their edge-on side to the eye. Giving both reels the same pose (plan 19.4) made them match but did not turn them
toward the operator. Reel 1 looks worse only because it sits further off to the side of the usual standing spot.

**The fix, one rebuild of the body (both reels, and the LIFE RING reel, which shares it):**
- **Turn the tilt axis:** the dial plate leans toward **+X** (out of the wall, toward the operator), about the local Y
  axis, with no sideways lean. Operator eye 165 cm, standing about 70 cm out from the wall; the dial centre is about
  Z 128 and 14 cm out. The eye is then about 38 degrees above the dial, so **tilt the plate 50 degrees up from
  horizontal**, its top edge toward the wall, so its face points 40 degrees above horizontal, straight at the eye.
  Keep the plate's top edge at least 6 cm off the wall, clear of the viewing window's ring (bottom at Z 123, 3 proud).
- **Bigger face:** dial face r 6 -> **r 9**, bezel r 7.5 -> **r 10.5**; plate about 24 x 24. Needle 4.5 -> **7** long
  (`SM_TetherReel_Needle` rebuilt to match), hub r 1.2. Green band (0-20 % out) and red band (88-100 %) **2.0 deep**
  radially; five Ink ticks 0.8 wide, 2.5 long; **LINE** cap 1.2 -> **2.0**. The `Needle` socket moves with the face.
- **No numerals.** The dial has never had numbers: it is a fraction gauge (green = home, red = end of the line, five
  ticks at quarters), and that is all it needs to say at a glance. The exact metres are on the wrist strip and the HUD
  ("TETHER 26/32 m"). Numerals would also be wrong on the LIFE RING reel, which shares the body on a 15 m rope.
- **So the 32 m tether needs no art change:** the needle already reads line out over line length from code
  (`yaw = -135 + 270 x (1 - out / length)`), so it is at red at 32 m as it was at 30. (`EVA_Brief.md`'s "2,500" text is
  stale, as the plan says.)
- **Pass (editor-operator, after re-import):** from the operator spot in front of each reel (eye 165, 70 cm out), the dial
  face looks round, not a sliver (its short axis at least 75 % of its long axis on screen), and the needle's position
  against the green band, the ticks and the red band reads in a 1080p screenshot for both reels, with a spacewalker 10 m
  out. Same check at the LIFE RING reel from the hold aisle.

### 2. The rest, in level
- **Cabin forward (`r_cabin_fwd`):** pass. Rows, the 86 cm aisle, the runner, the fascia and the cockpit door read; the
  new bay looks like it was always there.
- **Service bay (`r_servicebay`):** pass. The cubicle carries the cabin's dado and band, and the Gibby Fizz sits clear
  of the cubicle door and the aisle.
- **SHIP MAP at 1.5 m (`r_shipmap_150cm`):** pass. SHIP MAP, the rooms, the blue diamond and YOU ARE HERE /
  (APPROXIMATELY) all read. No streaks in level, so Review 1 fix D was the preview renderer; pipeline-artist only
  needs to check for coplanar faces if they rebuild the board anyway.
- **Jump seats from the pilot (`r_jumpseats_pilot`):** pass. Folded: CREW ONLY, the stencil and the yellow PULL tab
  read through the door; the seated crew member's lamp reads green. (Review 1 fixes A and B still apply if not done.)
- **Roundel (`r_roundel_outside`):** **not judged; re-shoot.** The shot frames the CabinStarboard zone plate (bay 1,700),
  not bay 1,900. editor-operator: frame bay 1,900 on each flank from 4 to 6 m (the berth camera or a hull walk), both
  sides, so the mirrored G is seen reading right.
