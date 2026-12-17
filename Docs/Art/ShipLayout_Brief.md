# Art brief: the ship layout redesign (stages L1 and L3)

**For:** pipeline-artist (meshes, sockets, collision, placeholder sounds). Also read by editor-operator (placement in both
test levels, sightline and reach checks, exposure), gameplay-coder (sockets, seat eye points, the copilot seat, the door,
the lamps), physics-netcode (collision hulls for the new F4 hit shape, the rail splines, the tether reach).
**From:** art-director, 17 Dec 2026. **Status:** brief; nothing built.
**Spec:** `Docs/ShipLayout_Plan.md` (all of it; sections 1-4 and 13 are the art). Stage L2 (the hold is the airlock) is
mostly code; its art is listed in "L2 art" below so the shell is built ready for it.
**Style:** `Docs/ArtStyle.md`, including the new "Ship layout (L1-L3)" rules written with this brief, "The shuttle, from
the board", "Cockpit", "Damage and repair", "EVA (F6)", "Material and shader rules".
**Kit conventions:** `Art/FirstPlayable/README.md` and the earlier briefs: one slot `MI_Palette`, roughness comes with the
swatch, Blender metres +Z up (sizes here are cm), sibling meshes for states at one pivot, `Asset.socket` (Unreal flips Y:
check the import report's socket scale), `bm_text` with `res=3`, `badge`, UCX via `Asset.col()`, mesh decals 2 mm proud,
lit lenses on `MI_Palette_Lamp`, glass on slot 1 `M_Windshield_Glass`. Only differences are written below.
**Golden assets to compare against:** `SM_Hold_Segment` (the tube, ribs, porthole: the new segments are its children),
`SM_FlightDeck_Console` and `SM_FlightDeck_PilotSeat` (the cockpit look, chrome and walnut), `SM_ShipExt_Hull` and
`SM_ShipExt_Fin` (the exterior finish and livery), `SM_HullBoard` (the board family), `SM_GrabRail_*` (Review 1 build),
`SM_Airlock_InnerDoor_*` (reused as built).
**Layout sketch:** `Docs/Art/ShipLayout_Sketch.png` (+ `_Gray`), made by `Docs/Art/ship_layout_sketch.py`: the ship in
plan (rooms, doors, what sits on each wall), the side elevation with the nose profile and the rails, the rear view, the
cockpit in plan and in section with both eye points and the sightlines, the redrawn Hull Status Board, and the grey value of
every swatch used. Not a game asset.

## Decided by Jake (17 Dec 2026; this brief treats them as fixed)

One door at the back; the hold is the airlock; two engines only, under the wings at the back (no centre engine); bigger
windows you can see out of; the cockpit is its own room with a copilot seat; the pilot dashboard stays mostly the same,
widened for two; **pilot on the left (port)**; **no copilot yoke**; **a plain cockpit door**; a pointed NASA-shuttle nose
with **a rounded shuttle-style point** and a slanted windshield; a capped roof mount for the later pillbox blaster, which
is **bought from the shop**; loose crates are **warned, not refused**.

## What L1 and L3 need, at a glance

| Stage | Thing | Assets (new unless "rebuild") | Priority |
| --- | --- | --- | --- |
| L1 | Tube and portholes | `SM_Ship_HoldSegment` (4 m), `SM_Ship_CabinSegment` (2 m), glass portholes | Must; Should: `SM_Ship_CabinSegment_Twin` |
| L1 | Bulkheads | `SM_Ship_AftBulkhead`, `SM_Ship_BulkheadA` (+ the built inner door, moved), `SM_Ship_BulkheadB` (opening only) | Must |
| L1 | Cockpit | `SM_Ship_CockpitShell`, `SM_FlightDeck_WindshieldGlass` (rebuild), `SM_FlightDeck_DockReticle` (rebuild), `SM_FlightDeck_Console` (rebuild, wider, with the pedestal) | Must |
| L1 | Board | `SM_HullBoard` (rebuild: new drawing and sockets), `SM_HullBoard_RoofMount`, `SM_FlightDeck_DialFace_Hull` (rebuild: new icon) | Must |
| L1 | Damage zones that moved | windshield overlays and junk (rebuild for the slanted panes); wall zones and engine bay reuse their meshes at new pivots | Must |
| L1 | Exterior | `SM_ShipExt_Hull` (rebuild), `SM_ShipExt_NoseCone`, `SM_ShipExt_Wing` (rebuild), `SM_ThrusterPod_Root` / `_Tip` (rebuild), `SM_ShipExt_AntennaMast` (rebuild pivot), `SM_ShipExt_RearDoorRing`, `SM_ShipExt_PillboxCap`, `SM_Cabin_CeilingHatch` | Must |
| L1 | Rails | the existing `SM_GrabRail_*` pieces on a new network | Must |
| L1 | EVA corner | `SM_TetherReel_WallMount` (the reels leave the locker ends) | Must |
| L3 | Copilot | `SM_FlightDeck_CopilotSeat` | Must |
| L3 | Cockpit door | `SM_CockpitDoor_Leaf` | Must |
| L3 | Door and air panel | `SM_FlightDeck_DoorAirPanel` (reuses the airlock lens set) | Should |
| L3 | Sounds | `SFX_CockpitDoorSlide`, `SFX_CockpitDoorKnock` | Must |
| all | Palette | **No new cells** | - |

Build order: the tube and bulkheads, the cockpit shell with the glass and the console (the sightline check needs all three),
the exterior and the rails, the board, the zone overlays; then L3.

## Calls made in this brief (art-director; recorded in ArtStyle "Ship layout (L1-L3)"; Jake can overrule any)

1. **The straight wall rises from 140 to 150 cm for the whole ship** (crown 350 inside, 370 outside). The plan allowed it;
   the 76 cm porthole ring needs it, because the wall zone panels start where the wall starts to curve. The arc keeps its
   radius, so every mesh built for the arc (the zone panels, their sockets, the outer plates, the rails' `arc()`) fits
   unchanged, placed 10 cm higher.
2. **Portholes: 64 cm of real glass in a 76 cm chrome ring, centre 108 cm** above the floor, every bay, both sides. The
   opaque `DeepSpaceGlass` disc leaves the ship.
3. **The nose droops to a rounded point near floor level** (tip centre Z 30, radius 25). A tip near the centre line (the
   plan's "a little below") would rise into the pilot's view: from a seated eye at 122 cm the nose must stay under the line
   10 degrees below level, or it hides the bottom of the docking reticle. That is the real shuttle's look (the windshield
   on top, the nose sloping away under it).
4. **Front panes 90 W x 100 along the slope** (the plan's 70 tall pane only reaches 19 degrees above level at a 50 degree
   slant; 100 reaches 27, so the glass fills the upper view). Side panes 60 x 50 as planned.
5. **The glare shield slopes down 10 degrees toward the glass** (106 at the lip, 96 at the front), so the whole reticle ring
   sits on visible glass.
6. **The hood row:** the pilot keeps FUEL (outboard), SPEED and the course BALL on the pilot's axis; the RADAR sits in the
   middle; the HULL dial moves right of the radar, readable from both seats. The F1 row did not fit beside a centred radar.
7. **The threat bar and the crew bar sit side by side in the middle of the glare shield**, each between 15 and 47 degrees
   from either seat's straight ahead.
8. **The Hull Status Board hangs from the roof just behind the glass top**, on a wedge mount, face tilted 30 degrees down.
   From the cockpit door it is straight ahead; each seat looks about 36 degrees up and 57 degrees toward the middle (a
   deliberate look, not a glance). See "Clashes".
9. **The copilot seat is the pilot seat with Cabin Teal cushions** (orange = captain, read from the door) and its own card.
   No yoke: a taped card on the copilot's knee panel says **DUAL CONTROLS / OPTIONAL EXTRA**.
10. **Seats 116 cm apart** (deck y +-58, the plan's "about 110"): the pedestal between them and the inner armrests need it.
11. **Cabin zones on different bays:** CabinPort at port bay 1,500, CabinStarboard at starboard bay 1,700. The repair locker
    holds starboard bay 1,500, and a hole right above the welder would make that zone free.
12. **The EVA corner:** the suit locker on the cabin's port hull wall in bay 1,300 (its "WINDOW BEHIND LOCKER" card comes
    true again); both reels on wall mounts on bulkhead A's cabin face, port of the door, under the viewing window. The
    plan's locker with a reel on each end does not fit the 135 cm of bulkhead beside the door.
13. **The inner door is reused as built** (100 x 200 clear, not the plan's 110: a 68 cm crew or passenger capsule passes),
    turned round so it opens into the cabin (the pressurised side now). Bulkhead A is 25 thick (the frame's depth).
14. **Wings and pods:** wings root low on the flank (top at 64, under the porthole rings) from X 40 to 790; pods 240 long,
    **radius 34** (the plan's 40 would hang the pods 20 cm under the belly), under each wing at Y +-310, nozzle mouth at
    X -80, their back half out behind the trailing edge so the hold's portholes and the rails see them.
15. **The rear door is "home":** a hazard band and a crooked row of chrome rivets round it, **AIRLOCK / CARGO** above it,
    the blue home lamp over that, and a taped **NOW WITH AIRLOCK!** starburst sticker beside it (the bolted-on joke).
16. **The pillbox cap says FUTURE OPTION / SOLD SEPARATELY**; the ceiling hatch inside has a taped **NOT YET** card.
17. **The cabin is the promise, the hold the reality:** cabin ribs cream with chrome caps, a walnut dado, an orange aisle
    runner; the hold keeps slate ribs and tie-down rails.
18. **Names:** meshes used by `Lvl_CargoBoarding` (left as it is) are never rebuilt in place; the new shell pieces get new
    `SM_Ship_*` names. Meshes only the two rebuilt levels use (console, board, glass, zone overlays, exterior) are rebuilt
    in place, so code and zone actors keep their asset paths.

## Frames and units

- **HF (hull frame), the frame for everything in this brief unless a table says "deck":** cm, origin at the aft bulkhead's
  outer face, centre line, floor level; **+X toward the nose, +Y starboard, +Z up** (the EVA README's Unreal-axes frame).
  Port is -Y; the pilot is on the port side. World (both test levels) = **(HF Y, -400 - HF X, HF Z + 35)**, yaw -90.
- **Deck frame (the console only, as in `FlightDeck_Brief.md`):** origin = the console's floor centre, **+X nose, +Y = port
  (the pilot's side), +Z up**, the F1 build script's convention. **Deck origin = HF (2,210, 0, 0).** HF = (2,210 + deck X,
  -deck Y, deck Z). Every console table gives deck values; the eye points are given in both.
- **Eye points:** `PilotEye` deck (-90, +58, 122) = HF (2,120, -58, 122). `CopilotEye` deck (-90, -58, 122) = HF (2,120,
  +58, 122). Every sightline below is checked from both, 90 degree horizontal FOV, 16:9, level and at the default -8
  degree pitch.

## The ship, nose to tail

| Section | HF X | Inside (cm) | Notes |
| --- | --- | --- | --- |
| Engine pods | -80 to 160 | - | under the wings at Y +-310 |
| Aft bulkhead and rear door | 0 to 15 | door 180 x 230 (as built) | the outer hatch; door controls port, engine bay panel starboard (as built) |
| Hold = the airlock | 15 to 1,200 | 4 m wide, crown 350; bays 100 ... 1,100 | three `SM_Ship_HoldSegment` (X 0, 400, 800); every cargo placement as built |
| Bulkhead A | 1,200 (hold face) to 1,225 (cabin face) | inner door 100 x 200 on the centre line | the pressure bulkhead |
| Cabin | 1,225 to 1,800 | bays 1,300, 1,500, 1,700 | three `SM_Ship_CabinSegment` (X 1,200, 1,400, 1,600; the first tile's aft 25 cm sits inside bulkhead A) |
| Bulkhead B | 1,800 to 1,815 | door 100 x 200 on the centre line | the cockpit door |
| Cockpit | 1,815 to 2,250 (console front) | tube to 1,950, then the roof slopes down to the glass | `SM_Ship_CockpitShell` |
| Windshield | sill line X 2,268, top edge X 2,191 | two front, two side panes | in the cockpit shell |
| Nose cone | 1,850 to the tip at 2,545 | - | `SM_ShipExt_NoseCone` |

Overall 26.25 m from the pod mouths to the tip (world y -2,945 at the tip: editor-operator checks nothing in either level
sits there), 4.4 m across the hull, 9.0 m across the wings.

## Shared rules for the shell

**The tube profile (every segment, both bulkheads' outlines, the cockpit to X 1,950):** inside, walls at Y +-200 straight
from the floor (Z 0) to **Z 150**, then the 12-facet arc of radius 200 round (Y 0, Z 150) to the crown at **Z 350**. Outside
(`SM_ShipExt_Hull`): Y +-220 straight from Z 10 to 150, a belly chine r 30 down to the flat belly at **Z -20**, the arc r 220
round (0, 150) to the crown at **Z 370**. The rail helper becomes `arc(x, a) = HF (x, -+220 cos a, 150 + 220 sin a)` (the
EVA build's function with the centre at 150).

**Portholes (all of them):**

| Part | Build (cm, porthole frame: +X out of the wall, centre at Z 108 on the bay centre) | Swatch |
| --- | --- | --- |
| Cut | Circle r 32 through the 20 cm hull, lined with a `PanelSlate` reveal (12 segments a quarter: 48 round) | `PanelSlate` |
| Inside ring | r 32 to 38, 3 proud of the wall, bevel 1, 8 chrome screw heads r 1 | `ChromeTrim` |
| Glass | Disc r 32 on slot 1 (`M_Windshield_Glass`), 6 cm into the reveal from the inside face; glints: two parallel diagonal strips (4 and 1.5 wide, 22 and 14 long) in the upper left, vertex alpha 1, the rest 0 | glass |
| Outside ring | On the hull: r 32 to 38, 2 proud, bevel 1 (part of `SM_ShipExt_Hull`; the hull's own glass is not needed, the inside glass is seen through the reveal) | `ChromeTrim` |

- Ring top at Z 146: 4 cm under the arc's start (150), where the zone panels begin.
- A seated passenger (eye about 117) looks straight out; a standing crew member (eye 160) looks out and down.
- **Exposure:** the view through a porthole reads at the outside's swatch values (EVA call 15 applies to porthole views).
- No porthole cracks in this pass (plan section 4).
- The **frost** for the hold portholes (L2, the pump-down) is a later rebuild of the F6a frost recipe at r 32; see "L2 art".

**Grey:** the chrome ring (208) on Hull Cream (235) is weak, so the slate reveal (82) inside the ring is what makes a porthole
read as a dark ring with a bright view in it, from inside and from outside.

**Collision (all shell pieces):** UCX boxes and convex slabs, as `SM_Hold_Segment`; the floor slab reaches 15 cm down
(nothing sinks through: `Docs/Gotchas.md`); porthole reveals have none (the wall slab spans them, and the glass needs no
collision of its own: nothing reaches it through 20 cm of reveal).

## L1. The new shell

### 1. Hold segment: `SM_Ship_HoldSegment` (4 m)

`SM_Hold_Segment` rebuilt as a new mesh with the new profile and glass portholes; everything else as built (slate ribs at
local X 0 and 200 and 400, the floor with its tie-down rails and Hi-Vis D-rings, the slate dado 0-60 and the orange stripe
60-75, dome lights at the crown). Portholes at local X 100 and 300, both walls. Pivot: floor centre of the -X end (as
`SM_Hold_Segment`). Placed at HF X 0, 400, 800. **Tris 7,000. Collision** as `SM_Hold_Segment`, walls following the new
profile. `SM_Hold_Segment_Airlock` (the F6a port door cut) retires.

### 2. Aft bulkhead: `SM_Ship_AftBulkhead`

`SM_Hold_Bulkhead` with the new outline (straight to 150). Same door opening 180 x 230, header, stripe band, the existing
`SM_Hold_DoorLeaf` unchanged. Every placement on its faces stays at its world position (door controls, the CARGO DOOR check,
the engine bay panel, the fuel port). Pivot and frame as `SM_Hold_Bulkhead`; placed at HF (0, 0, 0) with the old one's
rotation. **Tris 1,500.**

### 3. Bulkhead A: `SM_Ship_BulkheadA` (the door to the stars)

**Purpose:** the pressure wall between cabin and hold. From the cabin it reads as "the way to the hold, and outside";
from the hold, as "back inside".
**Pivot:** floor centre of the hold face, HF (1,200, 0, 0), +X toward the nose (the cabin), +Z up. The wall spans X 0 to
25 (HF 1,200 to 1,225).

| Part | Build (cm, local: X 0 hold face, X 25 cabin face; Y as HF) | Swatch |
| --- | --- | --- |
| Wall | The tube outline, 25 thick, with the 100 x 200 stadium cut (Y -50 to +50, Z 5 to 205, end radius 50) on the centre line, and the viewing window cut | `HullCream` |
| Dado, cabin face | `WalnutVeneer` 0-60, `ShuttleOrange` stripe 60-75, 2 proud (the cabin's finish) | as stated |
| Dado, hold face | `PanelSlate` 0-60, `ShuttleOrange` 60-75 (the hold's finish) | as stated |
| Viewing window | Round, glass r 35 (70 across, the plan), centre Y -121, Z 165; a `ChromeTrim` ring r 35 to 42 on both faces, 3 proud, 10 screw heads; a slate reveal; glass on slot 1, 4 cm from the cabin face, glints as the portholes | as stated |
| Reel mounts | Two slate plates 30 x 30 x 2 on the cabin face at Y -94 and Y -150, centre Z 95 | `PanelSlate` |
| CYCLE twin pad | A slate pad 30 x 42 x 1 on the cabin face at Y +88, centre Z 133 (where the L2 panel goes; empty in L1) | `PanelSlate` |
| Stage 9 spot | Cabin face, Y +110 to +195, Z 60 to 220: nothing built; keep clear | - |

**Sockets:** `InnerDoor` = the built `SM_Airlock_InnerDoor_Frame`'s pivot pose: on the stadium's axis at floor level,
**turned so the frame's old hold face looks at the cabin** (the leaf now opens into the cabin, the pressurised side, so the
hold's vacuum holds it shut; its AIRLOCK / WIPE YOUR FEET sign is on the cabin face; the frost grows on the hold side of its
porthole). `Reel_1` (Y -150), `Reel_2` (Y -94): the mount centres, +X out of the cabin face (the reel axle). `CyclePanel`
(the pad centre, +X out). `Stage9` (Y +152, Z 0 on the cabin face, +X out). `ViewWindow` (the window centre).
**The built frame:** rebuild `SM_Airlock_InnerDoor_Frame` from its own function with the **arc cheeks off** (it now sits on a
flat wall; the cheeks were for the hold's curve). Leaf, wheel and frost meshes unchanged.
**Collision:** boxes round the stadium (as the built frame does), a thin box filling the window at its glass.
**Tris:** 2,000 (+ the built door).
**Grey:** the slate door surround (82) and the wheel's slate disc on the cream wall read from the cockpit door and from the
rear door (12 m); the window is a second dark ring beside it.

### 4. Cabin segment: `SM_Ship_CabinSegment` (2 m, one bay)

**Purpose:** the passengers' room and, on cargo runs, the crew's. The promise: warmer than the hold.
**Pivot:** floor centre of the -X end; ribs at local X 0 (hidden in bulkhead A on the first tile) and the next tile's X 0.

| Part | Build | Swatch |
| --- | --- | --- |
| Shell | The tube profile, 200 long | `HullCream` |
| Ribs | 8 wide, 12 proud (as the hold's) but **cream with a 2 cm `ChromeTrim` cap strip** on their inner face | `HullCream`, `ChromeTrim` |
| Dado | `WalnutVeneer` 0-60, `ShuttleOrange` stripe 60-75 | as stated |
| Floor | `PanelSlate`; an aisle runner 100 wide down the centre (Y -50 to +50), `ShuttleOrange` with 4 cm `CabinTeal` edge stripes, 0.5 proud | as stated |
| Portholes | One each side at local X 100 (the bay centre), the shared porthole spec | as stated |
| Lights | Two small dome lights on the crown at local X 50 and 150 (the bay centre stays free for the pillbox hatch on the 1,500 tile) | as the hold's |

**Should: `SM_Ship_CabinSegment_Twin`:** the same with two portholes each side at local X 50 and 150 (instead of one at
100), so every seat row at 1 m pitch has a window. Use it on bays 1,500 and 1,700 if seats line up with them; bay 1,300 (the
EVA corner) keeps the single.
**Collision:** as the hold segment, no tie-down rails. **Tris** 3,800 (`_Twin` 4,600).

### 5. Bulkhead B: `SM_Ship_BulkheadB` (the cockpit door frame)

**Pivot:** floor centre of the cabin face, HF (1,800, 0, 0), +X toward the nose. 15 thick (X 0 to 15).

| Part | Build (cm, local) | Swatch |
| --- | --- | --- |
| Wall | The tube outline, 15 thick, with a 100 x 200 opening (Y -50 to +50, Z 0 to 200), top corners r 20 (a 60s rounded doorway) | `HullCream` |
| Dado, cabin face | Walnut 0-60, orange 60-75; the cockpit face plain cream with a slate kick band 0-20 | as stated |
| Frame | A `ChromeTrim` rounded-rectangle ring round the opening on the cabin face, 5 wide, 2 proud | `ChromeTrim` |
| Door track | A slate header channel 12 tall across the cabin face above the opening, from Y -55 to +165 (the leaf slides starboard into it), Z 200-212 | `PanelSlate` |
| Sign | Above the track, centred over the opening, a `HullCream` plate 64 x 16, slate lip: **FLIGHT DECK** (Ink, cap 6) / **CREW ONLY. KNOCK, WE'LL PRETEND WE DIDN'T HEAR.** (Ink, cap 1.3) | as stated |
| Extinguisher spot | Cabin face, Y -120, Z 100: keep clear for the FORE bracket (F5) | - |

**Sockets:** `DoorLeaf` (the leaf's shut pose: opening centre line, floor, on the cabin face 1 cm proud, +Y = the slide
direction, starboard); `Fore_Extinguisher` (Y -120, Z 100, +X out of the cabin face); `CrewQuarters` (a stand point on the
cabin floor 80 aft of the opening, +X toward the nose: the spawn point).
**Keep clear on the cabin face:** Y +50 to +165, Z 0 to 212 (where the open leaf sits).
**Collision:** boxes round the opening. **Tris:** 1,500. In L1 the opening is open; the leaf is L3.

### 6. Cockpit shell: `SM_Ship_CockpitShell`

**Purpose:** a room of its own, ahead of bulkhead B, that ends in the slanted windshield. From the door it reads as "the
cockpit": two seats, the console, the sky.
**Style:** the cabin's finish (cream, walnut dado, chrome-capped ribs) in the tube part; from X 1,950 the roof sweeps down
in one smooth curve to the windshield. Smooth bevels; 24 segments round the roof curve.
**Pivot:** HF (1,815, 0, 0), HF axes. One mesh: floor, walls, roof, the windshield frame, the side panes' frames, the kick
panel under the glass.

**Inside stations (HF; centre-line roof Z and half-width at Z 100; the floor stays at Z 0 to the console):**

| HF X | Roof (centre line, inside) | Half-width at Z 100 | What is there |
| --- | --- | --- | --- |
| 1,815 to 1,950 | 350 (the tube) | 200 | standing room behind the seats; rib with chrome cap at 1,900 |
| 2,050 | 290 | 198 | the roof curve starts falling |
| 2,120 | 222 | 194 | the eye points (Z 122): 100 cm of headroom over a seated eye |
| 2,191 | 158 (the glass top) | 186 | the roof meets the windshield's top frame; from here it **is** the glass's plane |
| 2,250 | 105 (on the glass) | 172 | the console front face |
| 2,268 | 94 (the glass sill) | 168 | under the sill a slate kick panel closes the front from the floor to the sill |

The roof between 2,191 and about 2,100 continues the glass's own slope (40 degrees above horizontal) so the top frame and the
roof read as one surface, then rounds into the flat crown by X 1,950.

**The windshield (frame part of this mesh; glass in section 7):**
- **Glass plane of the front panes:** through the sill line (X 2,268, Z 94), rising aft at **40 degrees above horizontal**
  (50 from vertical) to the top edge at (X 2,191.4, Z 158.3): 100 along the slope.
- **Front panes:** two, **90 wide** each, Y -95 to -5 (pilot, port) and +5 to +95 (copilot, starboard), 100 along the slope,
  corners r 12 (the 60s TV-screen corner).
- **Centre post:** 10 wide (Y -5 to +5), `ChromeTrim` inside, the full slope length.
- **Side panes:** two, **60 along the slope x 50**, on the cheeks outboard of the front panes, sharing a 6 wide chrome
  mullion with them (inner edge at Y +-101). Each is flat, facing out, up and forward (normal about (0.40, -+0.70, 0.59)),
  corners r 10. From `PilotEye` the port side pane covers about 19 to 49 degrees left, 16 below to 12 above level (as built; Review 1): the
  pilot looks out and down at the nose and the port shoulder. Pipeline-artist fits them to the cone and reports the angles.
- **Frame:** a `ChromeTrim` ring 6 wide round each pane on the inside, 2.5 proud, bevel 1; a `PanelSlate` reveal 4 deep;
  16 chrome rivet domes r 1 along the front panes' top frame (60s hardware, no greebles).
- **Kick panel:** `PanelSlate`, from the floor to the sill, X 2,262 to 2,268: closes the 12 cm gap ahead of the console.

**Other parts:**

| Part | Build | Swatch |
| --- | --- | --- |
| Dado | Walnut 0-60, orange stripe 60-75 on the side walls from 1,815 to the console | as stated |
| Floor | `PanelSlate` with the orange runner (as the cabin) from the door to the seats | as stated |
| Side portholes (Should) | One each side at X 1,900 (the shared spec), behind the seats: the crew standing there sees out | as stated |
| Dome light | One on the crown at X 1,880 | as the hold's |
| Board mount spot | The roof on the centre line, X 2,140 to 2,180: keep clear for `SM_HullBoard_RoofMount` (section 9) | - |

**Sockets:** `Glass` at HF (2,268, 0, 94), **deck axes, no tilt** (the windshield glass, the reticle, every overlay and the
junk use it as their pivot, so they are authored in one frame); `Console` at HF (2,210, 0, 0) (the console's pivot);
`BoardMount` on the roof at HF (2,160, 0, roof), +Z down out of the roof; `Pane_Pilot`, `Pane_Copilot` (each front pane's
centre on the glass plane, +Z out of the glass toward the cabin, +X up the slope: for the F5 inside plate seat and checks).
**Collision:** floor slab; wall and roof convex slabs; **one thin UCX box at each pane's glass plane** (four; blocks crew and
props, as F1); the kick panel box.
**Tris:** 6,000.
**Grey:** from the door the bright glass (space) framed by the chrome and slate frame is the brightest shape; the walnut dado
and the slate console are the dark base.

### 7. Windshield glass and the docking reticle (rebuild in place)

**`SM_FlightDeck_WindshieldGlass`:** four flat single-sided panes (normals toward the cabin) filling the frame in section 6,
pivot at `Glass`, deck axes. `M_Windshield_Glass` on slot 0 as built (body opacity, glints by vertex alpha). **Glints:** two
parallel strips in the **upper outer corner** of each front pane and the upper corner of each side pane (5 and 2 wide, 35 and
25 long); never inside the middle 60 cm of either front pane. **Tris 300.**

**`SM_FlightDeck_DockReticle`:** painted on the **pilot's** front pane (F7), 3 mm in front of the glass's cabin face, pivot at
`Glass`, deck axes. **Centre where the level ray from `PilotEye` meets the glass: HF (2,235.7, -58, 122)**, 43.5 up the slope
from the sill. Because the pane leans back, the ring is painted as an **ellipse 40 across by 62 along the slope** so it looks
round from `PilotEye` (foreshortened by cos 50). Ticks at 3 and 9 o'clock 10 long; the 12 o'clock tick 15 along the slope
(10 seen); **no 6 o'clock tick** (it would fall off the bottom of the visible glass). Stroke, colours and the **LINE UP HERE /
(APPROX.)** card as F1 (the card below-left of the ring, outside it, on the glass). Placed hidden until F7. **Tris 400.**
**Check (render 32):** from `PilotEye` the ring is round within 5 %, and its whole outline is on visible glass (above the
glare shield edge, which hides the glass below 10.7 degrees under level).

### 8. The console, widened for two: `SM_FlightDeck_Console` (rebuild in place)

**Purpose:** the F1 console, the same look and controls, wide enough for two seats and shaped to the cone. The pilot's half
keeps its row; the shared things move to the middle; the copilot's half is mostly "on order".
**Pivot:** floor centre, deck frame (+Y = port), placed at the shell's `Console` socket (HF 2,210, 0, 0).

**Plan shape:** 260 wide at the knee face (deck X -40, y +-130), the full width to X 0, then the outer ends angle in to **190
wide at the front** (X +40, y +-95), so the front corners stay under the front panes and inside the cone (5 cm clear of the
shell everywhere; pipeline-artist checks).
**Profile (XZ):** as F1 (knee face, the 22 degree main slope, the hood face leaning back 11 degrees from (-8, 74) to (-2,
104), the cream lip at (-11, 106)), except the **glare shield top slopes down 10 degrees** from the lip (Z 106) to the front
edge (X +40, Z 96).
**Finish:** as F1 (slate body, walnut knee and slope panels, orange knee stripe, slate hood face, cream lip, chrome strip,
the GOPHER SPACELINES plaque now centred on the knee face at y 0).

**The centre pedestal (part of this mesh):** a box between the seats from the knee face aft, deck X -45 to -100, **y +-12**,
top sloping from Z 72 (front) to 66 (aft), bevel 1.5, slate body, walnut top inset, a chrome strip along each top edge.
The seats' inner armrests clear it by 3 cm.

**Sockets (deck frame; "panel frame" = +Z out of the surface toward the user, +X up the surface; "deck axes" = no tilt):**

| Socket | Position (deck) | Frame | What goes there | Was (F1) |
| --- | --- | --- | --- | --- |
| `PilotSeat` | (-108, +58, 0) | deck axes | `SM_FlightDeck_PilotSeat` (unchanged mesh) | (-108, 0, 0) |
| `CopilotSeat` | (-108, -58, 0) | deck axes | `SM_FlightDeck_CopilotSeat` (L3) | new |
| `YokePivot` | (-55, +58, 0) | deck axes | yoke column (unchanged) | (-55, 0, 0) |
| `CourseBall` | (+6, +58, 89) | deck axes | ball housing, ball, marker | (+6, 0, 89) |
| `Dial_Speed` | hood, y +89, z 89 | panel | speed dial | y +42 |
| `Dial_Fuel` | hood, y +117, z 89 | panel | fuel dial (now the pilot's outboard end) | y -82 |
| `Slot_Radar` | hood, y 0, z 89 | panel | the F4 radar scope (r 14 recess) | y -44 |
| `Slot_HullDial` | hood, y -36, z 89 | panel | the hull dial (right of the radar; both seats) | y +82 |
| `Slot_CopilotDial` | hood, y -72, z 89 | panel | `SM_FlightDeck_BlankPlate` (F7's approach speed readout later) | new |
| `RadarKnob` | main slope, y 0, halfway up | panel | the F4 RANGE knob and plate | F4 |
| `LaunchKey` | slope, y +122, halfway up | panel | launch key | y +88 |
| `GyroToggle` | slope, y +106, 8 up the slope | panel | gyro toggle | y +72 |
| `SeatBeltPlate` | slope, y +92, 6 down the slope | panel | belt switch, plate, lens | y +58 |
| `Throttle` | pedestal top, (-62, +4, 71) | panel (the top) | throttle quadrant and lever; travel along deck X | slope y -36 |
| `Auto` | pedestal top, (-88, 0, 67) | panel (the top) | AUTO base and cap: reached from both seats and by anyone standing behind | slope y +34 |
| `ThreatBar` | (-8, +12, 105.4) | deck axes (a slate wedge under the housing takes the 10 deg slope) | F4 threat bar | (-8, -27, 106) |
| `CrewBar` | (-8, -20, 105.4) | deck axes (same wedge) | F6a crew bar | (-8, +27, 106) |
| `DoorAirPanel` | copilot slope, y -72, halfway up | panel | L3 Should | new |
| `Spare_1`, `Spare_2` | copilot slope, y -40 and y -104, halfway up | panel | empty | y -66, -88 |
| `CopilotCard` | copilot knee face, y -58, z 35 | panel | the DUAL CONTROLS card (part of the mesh) | new |

**Hood row, read from `PilotEye`:** FUEL 37 degrees left, SPEED 22 left, BALL straight ahead and below, RADAR 34 right, HULL
48 right. From `CopilotEye`: the blank slot ahead, HULL 14 left, RADAR 34 left. **Gaps:** at least 4 cm between bezels
(ball bezel r 15, dial bezels r 11.5, radar r 15).
**Bars, read from the seats:** threat bar 19-38 degrees right of the pilot, 32-47 left of the copilot; crew bar 19-30 left of
the copilot, 38-48 right of the pilot. Both sit on the glare shield, outside both seats' middle zones.
**The copilot's card (part of the mesh, the joke):** a `HullCream` card 22 x 8 taped (two `Regolith` tabs) on the knee panel
in front of the copilot: **DUAL CONTROLS** (Ink, cap 2.4) / **OPTIONAL EXTRA. ASK AT THE DESK.** (Ink, cap 1.2).
**Collision:** as F1 (three UCX 2 cm under every panel surface: knee block, slope wedge, hood block), following the new plan
shape, plus one box for the pedestal 2 cm under its top. Controls stick out above all of them.
**Tris:** 3,500 (the F1 2,500 plus the width and the pedestal).
**Checks (render 32):** the gyro toggle, belt plate and launch key at least 15 cm apart; the yoke's horns clear the belt plate
at full roll; the throttle grip does not cover the radar from either eye; from `PilotEye` level, nothing of the console
rises above the glare shield lip line except the two bars.

### 9. Hull Status Board: `SM_HullBoard` (rebuild in place), `SM_HullBoard_RoofMount`, the hull dial icon

**The housing, bezel, face, header, legend, lens seats, lens set, reality card and size (120 x 35 x 7) are unchanged.** What
changes is the ship drawing, the lamp sockets and the mount.

**`SM_HullBoard_RoofMount`:** a `PanelSlate` wedge, 124 x 39 footprint on the roof at the shell's `BoardMount`, filling
the angle between the roof (50 degrees from vertical there) and the board's back (**30 degrees from vertical**, facing aft
and down); two `ChromeTrim` drop straps 4 wide at each end. Socket `HullBoard` at the board's back centre: +Z out of the
face (aft and 30 degrees down), +X up the board, +Y = the pilot's left (port). Collision: one box. **Tris 200.**
**Where:** the board's face centre lands at about HF (2,158, 0, 173); its lower edge at least 10 cm above the sightline from
either eye to the glass's top edge (so it never hides glass), its top at least 1 cm under the roof.
**Read from:** the cockpit door (HF 1,815, standing eye 160): straight ahead, 3.4 m, 28 degrees off its face. Each seat:
about 36 up, 57 toward the middle, 0.9 m, 46 degrees off its face.

**The new ship drawing** (plan view, nose up, port on the left, `Regolith` line 0.6 wide, 2 mm proud; face coordinates (u, v)
cm from the face centre as before, u to the right, v up; the face spans u +-57, v +-15). Not to scale: the fuselage is
drawn wide so the cabin lamps fit.
- **Fuselage:** u +-7.5, from a flat tail at v -13.8, straight sides to v +5, then an ogive closing to a rounded point
  (radius 1.5) at v +14.4.
- **Bulkhead lines** (rooms): two short lines across the fuselage at v -0.5 (bulkhead A) and v +6.1 (bulkhead B), 0.4 wide.
- **Delta wings (aft):** leading edge from (+-7.5, -2) to (+-30, -11), tip edge to (+-30, -13.5), trailing edge back to
  (+-7.5, -13.5).
- **Engine pods:** rounded rectangles 5 x 9, corner r 2.2, centred (+-16, -10), drawn over the wings.
- **Tail fin:** a line on the centre from v -9.5 to -13.8.
- **Antenna mast:** a line from (0, -8.8) to (+3.6, -4.8), and the dish arc (r 3.6, 120 degrees, open to the right) round
  the lamp.
- **Pillbox:** not drawn until bought (milestone 5 adds a small circle at (0, +3.8)).

| Socket | (u, v) | Why there |
| --- | --- | --- |
| `Zone_Nose` | (0, +10.8) | the windshield, in the nose |
| `Zone_CabinPort` | (-6.5, +3.8) | port wall line, between the bulkheads |
| `Zone_CabinStarboard` | (+6.5, +3.8) | starboard wall line |
| `Zone_Hold` | (-6.5, -4.2) | port wall line, just aft of bulkhead A (the panel is at port bay 1,100) |
| `Zone_EngineBay` | (0, -12.2) | the tail |
| `Zone_ThrusterPort` | (-16, -10) | port pod |
| `Zone_ThrusterStarboard` | (+16, -10) | starboard pod |
| `Zone_Antenna` | (+3.6, -4.8) | on the dish |

Closest pairs (all at least 7.8 cm, the F3 rule): CabinPort-Hold 8.0, Antenna-EngineBay 8.2, CabinStarboard-Antenna 9.1.
**`SM_FlightDeck_DialFace_Hull` (rebuild in place):** its Ink icon ("the board's ship outline, solid, nose up") is redrawn
from the new outline: pointed nose, aft wings, pods. Nothing else changes.

### 10. Damage zones that moved: where every state goes

Every zone keeps its id, its states and its meshes' names. The wall zones' meshes are unchanged; they move. The windshield
overlays are rebuilt for the slanted panes. **Wall zone meshes go 10 cm higher** (call 1): their pivot Z is 10 (the panel
sits on the same arc, 10 up); the cabin's `SM_Zone_DadoVent` stays at pivot Z 0 (it is on the straight dado).

| Zone | Inside: meshes (states) | Inside pivot, HF (world) | Outside: meshes | Outside pivot, HF |
| --- | --- | --- | --- | --- |
| CabinPort | `SM_Zone_WallPanel_Intact`, `_Dented`, `_Holed`, `_Patched`, `_Riveted`, `_Taped`; `SM_Zone_DadoVent` | (1,500, -200, 10), faces +Y (world (-200, -1,900, 45)); vent at Z 0 | `SM_ZoneOut_Plate_*` set, crater, decals (EVA 15-16) | (1,500, -214.2, 200), +Z out of the hull |
| CabinStarboard | the same set, turned 180 | (1,700, +200, 10) (world (+200, -2,100, 45)); vent at Z 0 | the same | (1,700, +214.2, 200) |
| Hold | the wall panel set; `SM_Zone_TieDown_Popped` | (1,100, -200, 10) (world (-200, -1,500, 45)); popped tie-down on the port tie-down at HF (850, -80, 0) (world (-80, -1,250, 35)) | the same | (1,100, -214.2, 200) |
| EngineBay | panel, junction box, fuse (unchanged) | aft bulkhead as built (world (+150, -415, 35)) | `SM_ZoneOut_Plate_Intact_Flat` as built at (-10, 158, 120); **Scorched:** `SM_Decal_Scorch_Wall` at a new socket `Scorch` on the flat plate (scale 0.8; replaces the retired nozzle scorch) | as built |
| Nose | `SM_Zone_Windshield_Cracked`, `_Shattered`, `_Patched`, `_Taped`; junk `SM_Zone_Junk_Tray`, `_Tape`, `_Foil` (all rebuilt in place, below) | shell socket `Glass` (deck axes) | `SM_ShipExt_NoseCone` sockets `Dent`, `PlateSeat_Out`, `Hole_Out`, `JobPoint`; `SM_ZoneOut_Crumple` at `Dent`; `SM_ZoneOut_Reglazed` (Should) rebuilt for the copilot's pane | on the cone (section 11) |
| ThrusterPort / Starboard | board lamp only | - | `SM_ThrusterPod_Root` / `_Tip` (rebuilt, section 11), `_KinkCollar`, `_Splint`, `_Bolt`, `SM_ZoneOut_Crumple` at the tip's `Dent` | pylon root on each wing |
| Antenna | board lamp only | - | `SM_ShipExt_AntennaMast` (rebuilt pivot), `SM_Antenna_Dish`, cable (unchanged) | (450, 0, 370) on the crown |

**Windshield overlays (rebuild in place; all at `Glass`, deck axes; opaque `MI_Palette` geometry 2 mm in front of the
glass's cabin face, following the slanted plane; the crack stroke rule as F3: straight segments, `Starlight` with 0.3 `Ink`
edges):**
- **The hole is on the copilot's front pane** (plan call 14): impact at the copilot pane's point 55 up the slope, 45
  outboard of the post: HF (2,226, +50, 129). Nothing ever crosses the centre post onto the pilot's pane, and nothing
  touches the side panes except where stated.
- `_Cracked` (Dented): on the copilot's pane round the future hole point: a chip ring r 1.5 and 8 radiating cracks 10-28
  long, two forking once. **300 tris.**
- `_Shattered` (Holed): at the same point, a jagged opening r 6 (9 shard triangles pointing in), 10 radial cracks to the
  pane's frame, 3 jagged rings (r 12, 24, 38 measured on the glass), the web stopping at the centre post and at the side
  mullion. Sockets `Hole` (the opening, +X toward the cabin) and `PatchSeat` (the F5 welded plate's pose over the opening,
  turned 4 degrees, on the slanted plane). **800 tris.**
- `_Patched`: `_Shattered` with the F5 welded plate baked at `PatchSeat` (the shared plate function). The copilot's pane is
  now mostly blind: the cost, and the copilot gets the draught in the face. **1,300 tris.**
- `_Taped`: the F5 tape hash over the opening, `Flap` socket. **600 tris.**
- **Junk** (outer face, X +0.3 to +9 along the outer normal, on the front panes; sockets `PeelEdge`, `ScrapePoint` as F6b):
  `_Tray` on the **pilot's** pane over the reticle point (it is the junk that matters), `_Tape` looping across the centre
  post from one pane to the other, `_Foil` on the copilot's pane's lower half. Geometry unchanged, re-posed onto the slope.
- **Outside copies (F6b, for the spacewalker):** the outer face of the copilot's pane shows `_Cracked` and `_Shattered`
  mirrored onto the outside (2 mm out). `PlateSeat_Out` / `Hole_Out` sit over the same point on the outer face, +Z out
  along the pane's outer normal. `SM_ZoneOut_Reglazed` becomes a chrome gasket round the copilot's front pane with 12 rivets
  and the **REGLAZED** stamp on the frame below it.

### 11. The exterior

All `SM_ShipExt_*` pieces keep the HF origin as their pivot (one actor `ShipExt` at world (0, -400, 35), yaw -90), except
the moved parts that now carry their own pivots (stated). Finish as built: Hull Cream, smooth bevels, Ink seams at every rib,
chrome porthole rings, the orange livery.

**`SM_ShipExt_Hull` (rebuild in place):** the tube outside (the shared profile) from the tail lip (X -10) to X 1,850. The
aft face: flat, the door opening 180 x 230 with a slate frame (as built); porthole rings at every bay both sides (hold X 100
to 1,100, cabin 1,300, 1,500, 1,700; cockpit 1,900 if the Should portholes are built); no blister cut, no hatch. Panel seams
(Ink 0.6, 2 mm proud) at every rib. Sockets `Zone_<Id>_Out` for the three wall zones at the outside pivots in section 10.
**Livery (baked):** the `ShuttleOrange` stripe Z 185 to 215 on both flanks from X 0 to 1,850, sweeping up into the fin at the
tail (as built, 10 higher) and continuing onto the cone (below). **GOPHER SPACELINES** (Ink, cap 22) on each flank over the
hold, X 300 to 900, Z 235 (clear of every zone plate), built to read correctly on both sides.
**Collision:** convex slabs as built (the body in pieces along X, the aft face round the door). **Tris 6,000.**

**`SM_ShipExt_NoseCone` (new; `SM_ShipExt_Nose` retires):** pivot HF origin; X 1,850 to the tip.

| HF X | Top (centre line, outside) | Bottom | Half-width (widest) | What happens there |
| --- | --- | --- | --- | --- |
| 1,850 | 370 | -20 | 220 | joins the hull, seamless, a chrome trim ring 3 wide |
| 1,950 | 362 | -20 | 220 | the shoulder starts |
| 2,050 | 300 | -20 | 218 | |
| 2,120 | 241 | -19 | 214 | |
| 2,191 | 172 (the windshield's top frame) | -16 | 206 | |
| 2,275 | 100 (the sill frame) | -10 | 190 | the windshield sits on the slope between 2,191 and 2,275 |
| 2,350 | 82 | -4 | 160 | |
| 2,400 | 74 | 0 | 125 | |
| 2,450 | 66 | 5 | 85 | |
| 2,500 | 57 | 10 | 45 | |
| 2,545 | tip | | | a rounded point: sphere r 25 centred (2,520, 0, 30) |

- Each station's section is a rounded superellipse through its top, bottom and half-width, widest at 45 % of its height,
  flattening forward (exponent 2.5 at 1,950 to 2.0 at the tip). 24 segments round, 20 stations along: it must read as one
  smooth shuttle nose, no facets (smooth bevels on manufactured surfaces).
- **The sightline rule:** forward of the sill, inside each pilot's middle zone (Y -28 to -88 for the pilot, mirrored for the
  copilot), the cone's surface stays under the line 10 degrees below level from the eye. Seen from `PilotEye` the cone
  shows as a cream "bonnet" at the bottom of the view, below the reticle.
- The windshield openings cut through it (the frame and glass are in the cockpit shell); outside, a `ChromeTrim` frame 4
  wide round each pane, 2 proud.
- **Livery:** the orange stripe follows each cheek down and forward under the side panes, narrowing from 30 to 12 wide, and
  ends in a point at about (2,500, -+40, 35): a speed line into the tip. **GS-112** (Ink, cap 26) on each cheek below the side
  pane, clear of the stripe and of the rails.
- **Sockets:** `Dent` on the starboard shoulder within 40 cm of the windshield spur (about (2,060, +150, 230), +Z out);
  `PlateSeat_Out`, `Hole_Out`, `JobPoint` over the copilot pane's hole point on the outer face (section 10).
- **Collision:** three convex hulls (shoulder 1,850-2,191; windshield section 2,191-2,350; tip 2,350-2,545). **Tris 3,000.**

**`SM_ShipExt_Wing` (rebuild in place; both wings, one mesh, as built):** delta wings rooted low on each flank, **root X 40
to 790 at Z 42 to 64** (the top under the porthole rings' bottom at 70), the leading edge swept back to a **tip chord X 40
to 200 at Y +-450**, the trailing edge straight across at X 40; 22 thick at the root, 8 at the tip, flat top, **6 degrees
dihedral**. Orange leading-edge band 15 wide; **NO STEP** (Ink, cap 6) near each tip. A cabin porthole no longer sees the
wing; the hold's portholes look down on it. Collision: one convex hull each. **Tris 1,200.**

**Engine pods (rebuild in place): `SM_ThrusterPod_Root`, `SM_ThrusterPod_Tip`, letters unchanged.** The main engines now.
- **Where:** pod axis along X at **Y +-310, Z 4**, from the nozzle mouth at **X -80** to the nose at X 160; pylon chord X 60 to
  140 hanging from the wing's underside (about Z 52 there) to the pod's top (Z 38).
- **Pivot of both:** the pylon's root on the wing underside, HF (100, +-310, 52), +X forward, +Z up (starboard placed with
  scale (1, -1, 1), as built).
- `_Root`: the pylon's upper half, a slate streamlined strut 80 chord x 8 thick, Z 52 down to the **`Kink` at Z 45**. 300 tris.
- `_Tip`: the lower pylon and the pod, pivot at `Kink`: a bullet body **240 long, r 34**, `HullCream`, a chrome intake ring r 28
  and a `ShuttleOrange` nose cone at the front, an orange band r 34.5 x 6 at the middle, and at the back a **flared chrome
  nozzle bell** (from r 26 at X -40 to a mouth r 32 at X -80, 16 segments) with an `Ink` throat. 1,400 tris.
- **Sockets on `_Tip`:** `Dent` (the pod's top, +Z out), `Smoke` (the nozzle mouth, +X aft), `Exhaust` (the same, for a
  later engine flame), `JobPoint` (the pod's inboard side at mid-length, X 40, facing inboard), `Splint` (the kink, +X along the
  pylon), `Letter` (outboard side, mid-length).
- **Broken (F6b, as EVA section 17):** `_Tip` turned 25 degrees about `Kink` (20 outboard, 15 nose down), collar at `Kink`.
- **Pod bottom at Z -30** (10 under the belly, world z 5): editor-operator checks the pods and the nozzles clear the dock
  deck, the home pad and the depot berth in both levels before anything else is placed.
- Collision: one capsule hull on `_Tip`, one box on `_Root`.

**`SM_ShipExt_Fin` (unchanged):** placed 10 higher (the crown is 370).
**`SM_ShipExt_AntennaMast` (rebuild: pivot at its base flange's centre, geometry unchanged):** placed on the crown at **HF
(450, 0, 370)**, 50 ahead of the fin's root. `SM_Antenna_Dish` and the cable unchanged.
**Retired from F6a (files kept, unused):** `SM_ShipExt_AirlockBlister`, `SM_ShipExt_Nose`, `SM_ShipExt_Nozzle` (and F6b's
`_Nozzle_Broken`, `_NozzleScorch`), `SM_Airlock_Room`, `SM_Airlock_OuterHatch_Frame`, `_Leaf`, `SM_Hold_Segment_Airlock`.

**`SM_ShipExt_RearDoorRing` (new): the door is home.** Pivot HF origin (on the aft face, X 0); everything 2 mm to 2 cm proud.

| Part | Build (HF, on the aft face) | Swatch |
| --- | --- | --- |
| Hazard band | 12 wide round the door's sides and top (Y +-90 to +-102, and Z 230 to 242), 45 degree stripes 8 wide | `HiVisYellow`, `Ink` (moving machinery) |
| Rivets | A rough row of 22 chrome domes r 1.5 just outside the band, spacing 18 to 24, three of them crooked (1 cm off the line): the bolted-on airlock | `ChromeTrim` |
| Stencil | Centred above, Z 268 to 300: **AIRLOCK / CARGO** (Ink, cap 14) | `Ink` |
| Home lamp seat | A slate tab at (0, 0, 318) for the built `SM_Airlock_HomeLamp_Off` / `_On` (Signal Blue diamond, lit steady while the door is open in flight: L2 logic) | `PanelSlate` |
| Sticker | Port of the door at (0, -165, 150): a `ShuttleOrange` 12-point starburst r 24 with **NOW WITH** (cap 4) / **AIRLOCK!** (cap 8) in Ink, taped on with two `Regolith` tabs, one corner lifting 4 degrees | as stated |

Sockets: `HomeLamp` (+X aft, out of the face), `DoorPlane` (the door opening's centre on the aft face, +X aft: L2's hatch
plane). No collision. **Tris 1,200.**
**Grey:** the hazard band (202 / 27) is the busiest pattern on the exterior: from 20 m out, in grey, it is the first thing
found, as the old hatch ring was.

**`SM_ShipExt_PillboxCap` and `SM_Cabin_CeilingHatch` (new, capped now):**
- Cap: on the crown at **HF (1,500, 0, 370)**, pivot at its centre on the hull, +Z out. A shallow domed plate r 80, 8 high,
  `HullCream`, a `ChromeTrim` rim r 80 to 84 with 16 bolt heads, a `PanelSlate` band r 60 to 70 carrying **FUTURE OPTION**
  (HullCream, cap 7) round its front half and **SOLD SEPARATELY** (cap 4) round its back half. Collision: one 12-sided
  convex hull. 600 tris.
- Hatch: inside on the cabin crown at HF (1,500, 0, 350), pivot at its centre, +Z down: a round slate hatch r 45 in a chrome
  ring r 45 to 50, four slate dogs, a taped `HullCream` card 22 x 8 across it: **ROCK-BUSTER TURRET** (Ink, cap 2) / **NOT YET.
  SEE SALES.** (Ink, cap 1.6). No collision (above head height). 500 tris.

### 12. Grab rails: the new network

Pieces unchanged (`SM_GrabRail_*` as built in Review 1: 8-sided tube, teal bands every 25 cm, slate track 16 wide,
standoffs every 100 cm, `_TJunction`, `_Corner90`, `_EndHoop`). The frame rule from EVA Review 1 fix 1 stands for every run:
the track flat on the surface under it, +Z = the surface normal, every bare end an `_EndHoop`.

**Reach:** every outside job point within **80 cm** of a rail (Review 1; was 60), and within **27 m of rail path from the D-ring** used (the
tether is 30 m). Both D-rings are inside the rear door's jambs (L2), so every path starts at the door.

| Run | Where (HF) | Serves | Path from the nearer D-ring (from the other) |
| --- | --- | --- | --- |
| Door arch | On the aft face round the door: legs at Y +-118 from Z 195 (end hoops; above the engine bay plate) up to Z 255; the top rail at Z 255 from Y -213 to +213 | the way out; the home landmark | 0-2.5 m |
| Edge drops | Down the aft face's outer edges at Y +-213 from the top rail to Z 30, round the lower aft corner onto the side wall to an end hoop at (15, +-232, 20) under the wing root | EngineBay plate (55 cm from the starboard drop); the pods (the hoop is 53 cm from each pod's `JobPoint`) | engine bay 3.5 m; pods 5 m |
| Flanks | `arc(10..1,840, 30)` both sides (Z 260; zone plates end under 250, the wordmark under 246, portholes under 146) | Hold (1,100 port), CabinPort (1,500), CabinStarboard (1,700) | 13.4, 17.4, 19.4 m |
| Cross-over hoop | Over the top at X 430, a 30 to 150, a `_TJunction` at a 100 | gets to the other side; the mast | 9.6 m to the mast |
| Spine | `arc(430..1,390, 100)` (Y +38, beside the fin-free crown), an end hoop at X 1,390, 30 short of the pillbox cap's rim | antenna mast (X 450, 40 cm), the pillbox mount (later) | 19 m |
| Cone ring | Round the hull at X 1,840, a 30 to 150, joining both flanks | the front crossing | 20.8 m |
| Windshield spurs | From each flank / cone ring junction at X 1,840, diagonally up and forward over the cone's shoulder to the windshield's outer top corners at about (2,185, +-110, 178) | the nose `Dent`; the way to the glass | 24.6 m |
| Windshield top rail | Across the roof just behind the glass's top frame, X about 2,180, Y -110 to +110, joined to both spurs by `_TJunction`s | both front panes (each pane's middle is 52 cm from it), the junk, the copilot pane's plate seat | 25.1 m (26.1 from the other D-ring) |

Total about 78 m (the F6a network was 64 m).
**Rules:** no rail crosses a `PlateSeat_Out` square (100 x 100), a porthole, the glass, the GOPHER SPACELINES wordmark or the
pillbox cap; no rail in front of a porthole. **None is visible from either eye point through the front panes** (the top rail
sits behind the glass's top edge, under the roof line from inside; the spurs run on the shoulder above the side panes).
The edge drops' tracks may tuck up to 5 cm under the engine bay plate's edge (accepted in EVA Review 1).
**Budget:** about 78 `_Tube` pieces, 78 standoffs, 9 junctions, 6 end hoops: about 19,000 tris at LOD0; the Review 1 LOD call
(LOD1 50 % on `_Tube` and `_Straight` at screen size 0.03; standoffs max draw distance 2,500) applies.
**editor-operator** measures the real path lengths in the level and reports them against the table; if the copilot pane
comes out over 27 m from the far D-ring, shorten the spurs' route over the shoulder before anything else.

### 13. Inside placement map (editor-operator; move an item along its wall if it clashes, never between rooms)

| Room, wall | Item | HF (world) |
| --- | --- | --- |
| Hold, aft bulkhead inner face | rear door; port of it the door button, latch lever, CARGO DOOR check; starboard the engine bay panel and junction box | as built |
| Hold, port wall bay 100 | (L2) CYCLE panel, plate rack, outside tool board | about X 60 to 180 |
| Hold, starboard wall bay 100 | READY button (as built), AFT extinguisher between the porthole ring and the X 200 rib | (200, -445, 145) world; extinguisher about X 160 |
| Hold, floor | six tie-downs, Check_Straps, Check_Cart, CartBay | as built |
| Hold, port wall bay 1,100 | the Hold zone panel set | (1,100, -200, 10) |
| Hold, crown | (L2) two vent grilles; the tether conduit from bulkhead A to the door frame | - |
| Bulkhead A, both faces | inner door (frame turned, leaf opens into the cabin), seal lamps, AIRLOCK sign on the cabin face | `InnerDoor` socket |
| Bulkhead A, cabin face, port | **the EVA corner:** reel 2 at `Reel_2` (Y -94), reel 1 at `Reel_1` (Y -150), each on a `SM_TetherReel_WallMount`; the viewing window above them | socket poses |
| Cabin, port wall bay 1,300 | **the suit locker** along the wall, X 1,270 to 1,380 (the porthole behind it; its card is true) | wall frame at X 1,325 |
| Bulkhead A, cabin face, starboard | (L2) CYCLE twin at `CyclePanel`; the stage 9 spot (Y +110 to +195) kept clear | socket poses |
| Cabin, port bay 1,500 | CabinPort zone (panel above, dado vent below) | section 10 |
| Cabin, starboard bay 1,500 | repair locker (F5) | wall frame at X 1,500 |
| Cabin, starboard bay 1,700 | CabinStarboard zone | section 10 |
| Cabin, port bay 1,700 | reserved: the stage 8 toilet cubicle | - |
| Cabin, crown 1,500 | the pillbox ceiling hatch | (1,500, 0, 350) |
| Cabin, floor | seat rows (passenger level), FASTEN SEAT BELTS sign, SEAT BELTS check: clear of the EVA corner (X 1,225 to 1,400 port) and of every zone's dado vent | game-designer / editor-operator |
| Bulkhead B, cabin face | FORE extinguisher at `Fore_Extinguisher`; the door's slide zone clear; CrewQuarters at its socket | socket poses |
| Cockpit | console at `Console`; pilot seat (and in L3 the copilot seat) at the console's sockets; the board on its roof mount | sections 8-9 |

**`SM_TetherReel_WallMount` (new):** a `PanelSlate` plate 30 x 30 x 2 with four chrome screws and a slate standoff boss r 8 x
4, so the built reel body (its `Reel_*` pose: +X along the axle, away from the mount) sits on a wall as it sat on the
locker's end. Socket `Reel` (the boss face centre, +X out). 80 tris. The reel lines go into the wall at the mount (the
chrome conduits on the locker top are not needed; the line runs inside bulkhead A to the hold crown conduit).

## L3. The copilot seat and the cockpit door

### 14. `SM_FlightDeck_CopilotSeat`

**Purpose:** the second chair: "eyes and hands for the pilot". It must read as a seat for crew (not a passenger seat) and as
"not the captain's" from the door.
**Build:** `SM_FlightDeck_PilotSeat`'s geometry, **mirrored** (its short armrest on the left, toward the pedestal), with:
- cushions **`CabinTeal`** (the pilot's are `ShuttleOrange`); the tuck seams as the pilot's;
- the card on the shell back: **CO-PILOT** / **ALSO WHOEVER** (Ink, cap 1.4) on a taped `HullCream` card 12 x 6, two
  `Regolith` tabs; no tape on the cushion (it is barely used);
- the badge on the headrest as the pilot's.
**Pivot and sockets:** as the pilot seat. `SitPoint` (5, 0, 47); **`CopilotEye` (18, 0, 122)** local = deck (-90, -58, 122) =
HF (2,120, +58, 122), faces +X; `ExitPoint` (0, -80, 0) (the copilot's right, outboard to starboard).
**Collision:** 2 UCX as the pilot seat. **Tris 2,500.**
**Seated look (gameplay-coder):** both seats get the same look limits; they must reach the board (about 57 degrees toward the
middle, 36 up), so **yaw at least +-80, pitch -45 to +50**. Default pitch -8 as F1.
**Silhouette and grey:** the two seats side by side from the door: the orange (145 grey) and teal (104) cushions are 41 apart
in grey and the CAPTAIN / CO-PILOT cards differ: in colour the captain's chair is found at once.

### 15. `SM_CockpitDoor_Leaf`

**Purpose:** a plain crew door. Passengers knock on it; the crew slides it.
**Build:** a rounded-rectangle leaf **104 W x 204 H x 5**, top corners r 22 (it covers the opening's r 20 corners), bevel 1;
`HullCream` both faces, a `PanelSlate` kick plate 0-30 and a 4 cm `ShuttleOrange` band at Z 120-124 on both faces (the
cabin's stripe, carried across). A round porthole at **Z 155** centred: glass r 15 on slot 1 (`M_Windshield_Glass`, the
passengers peek in), chrome ring r 15 to 20 both faces. A **recessed pull** on both faces at the leading edge (Y -42, Z 100):
a `HiVisYellow` vertical bar r 2 x 22 in a slate pocket (use this: crew only, but it is the thing you grab). On the cabin
face under the porthole, a small `HullCream` plate 24 x 7: **PLEASE KNOCK** (Ink, cap 3).
**Pivot:** the leaf's bottom centre on its cabin face, at bulkhead B's `DoorLeaf` socket. **Slides +Y (starboard) 105 cm** in
0.6 s (code; kinematic like the cargo door leaf); open at mission start.
**Sockets:** `UsePoint_Cabin`, `UsePoint_Cockpit` (the pulls); `Knock` (the leaf's centre at Z 140 on the cabin face, +X
toward the cabin: where a dawdling passenger's knock sound plays).
**Collision:** one box 104 x 5 x 204. **Tris 700.**
**Grey:** the slate kick plate and the porthole's dark ring read the door shut from the cabin's aft end; open, the cockpit's
bright glass shows through the opening.

### 16. Should: `SM_FlightDeck_DoorAirPanel`

The hold-as-airlock read from the front, on the copilot's half at `DoorAirPanel`. The CYCLE panel's family: a `PanelSlate`
back plate 34 W x 22 H x 2, corner r 3, chrome lip; an `Ink` face 30 x 18 with four rows, each a lens seat at the left and
its legend (`HullCream`, cap 1.5); the built airlock lens set (`SM_Airlock_Lens_Green` / `_Orange` / `_Red`, `_Off` on
`MI_Palette`, `_On` on `MI_Palette_Lamp`). All steady; nothing here blinks.

| Row | Sockets (one lens shows) | Green circle | Orange box (caution) | Red triangle |
| --- | --- | --- | --- | --- |
| REAR DOOR | `Lamp_Rear` | shut and latched | shut, not latched | open |
| INNER DOOR | `Lamp_Inner` | sealed | - | - (off while open: the normal state) |
| HOLD | `Lamp_Hold` | air | cycling | vacuum |
| LOOSE CARGO | `Lamp_Loose` | - | lit while anything loose is in the hold | - |

Pivot: the back plate's centre, panel frame. A small header on the plate's top: **DOORS & AIR** (Ink on cream, cap 2). No
collision. **Tris 900** (most of it text). Each row's state from replicated state (gameplay-coder); the three lenses of a row
share one seat (show one).

### 17. L3 sounds (placeholders in `Tools/Audio/synth_sfx.py`; the Audio README table format)

| File | What it is | Goes in | Loop / one-shot | Unreal asset |
| --- | --- | --- | --- | --- |
| `SFX_CockpitDoorSlide.wav` | 0.6 s: a soft pneumatic "pssh" (filtered noise, 0.25 s) under a rolling slide (low rumble 90 Hz), ending in a rubbery "thup" | the leaf, on open and close | one-shot | `ATT_SFX_Medium` |
| `SFX_CockpitDoorKnock.wav` | three cheery knuckle raps on a hollow metal door (short 280 Hz resonant thuds, 0.15 s apart), the third a little louder | the leaf's `Knock` | one-shot | `ATT_SFX_Medium` |

## L2 art (the hold is the airlock: built with L2, listed so L1's shell is ready)

- **CYCLE panel:** `SM_Airlock_CyclePanel` gets a **fourth lens seat, LOOSE CARGO** (an orange box lens, steady) under OPEN:
  the face grows from 16 to 21 tall, the back plate from 36 to 42; new socket `Lamp_Loose`. Placed by the rear door (hold,
  port wall bay 100, within 1.5 m of the door frame) and as the twin at bulkhead A's `CyclePanel`.
- **D-rings** (`SM_Airlock_DRing`, unchanged): **D-ring 1 on the port jamb, D-ring 2 on the starboard jamb** of the rear
  door, inside, at Z 135, facing across the opening; their CLIP ON card baked into a small cream plate beside each.
- **Tether conduit:** a `PanelSlate` channel 6 x 6 along the hold's crown from bulkhead A to the door frame, down the inside
  of the aft bulkhead to each D-ring's gland (a new mesh `SM_Ship_TetherConduit`, or the rail-style spline: pipeline-artist's
  choice). Cosmetic.
- **Plate rack and outside tool board:** on the hold's port wall in bay 100 (the rack on the floor, the board above it).
- **Vent grilles:** the airlock room's two grilles (`Vent_1`, `Vent_2` look) as a separate mesh `SM_Ship_VentGrille`, placed
  twice on the hold's crown (bays 300 and 900): the cycle hiss.
- **Frost:** `SM_Ship_Porthole_Frost_1..3`, the F6a recipe (Review 1 fix 3) rebuilt for the r 32 hold porthole glass (18
  flakes on the rim, round clear middle r 10), on the inside face of the hold portholes, shown during the pump-down.
- **Home lamp:** the built `SM_Airlock_HomeLamp_*` at the rear door ring's `HomeLamp`.

## What this replaces in the earlier briefs

| Brief, section | Status after this brief |
| --- | --- |
| `EVA_Brief.md` calls 1, 2 (outer hatch), 3, 16; "Where it all goes" (AF, the room, the hold-side bays) | Superseded: no blister, no room, the rear door is the hatch; the EVA station is the cabin's EVA corner; the crew bar sits in the middle of the glare shield |
| `EVA_Brief.md` 1 (room), 3 (outer hatch) | Dropped (files kept). The home lamp moves to the rear door ring |
| `EVA_Brief.md` 2 (inner door) | Kept as built; moves to bulkhead A, turned to open into the cabin; frame rebuilt without the arc cheeks |
| `EVA_Brief.md` 4 (CYCLE panel), 5 (rack, hull plate), 7 (D-ring, tether, hook), 8 (suit), 12 (FX) | Kept; placement moves (L2 art above); the panel gains LOOSE CARGO |
| `EVA_Brief.md` 6 (EVA station) | Meshes kept; the locker goes on the cabin's port wall, the reels on wall mounts on bulkhead A |
| `EVA_Brief.md` 9 (rails) | Pieces kept; the network table and the 22 m rule are replaced by section 12 here (27 m) |
| `EVA_Brief.md` 10 (exterior) | Replaced except the fin, the dish, the cable and the zone plate meshes; the mast keeps its geometry and moves aft |
| `EVA_Brief.md` 11 (crew bar) | Mesh kept; the `CrewBar` socket moves (section 8) |
| `EVA_Brief.md` 16-19 (F6b states, pods, mast, nose and nozzle) | Kept, with the new positions; the pods are bigger and hang under the wings; the nozzle states retire (EngineBay Scorched goes on its flat plate); the nose plate seat is on the copilot's pane |
| `EVA_Brief.md` Review 1 fix 1 (hatch rail) and fix 4 (cab face nose) | Fix 1's frame rule stands for every rail; fix 4 is superseded by the nose cone |
| `FlightDeck_Brief.md` layout sketch, sightline checks, 1 (seat placement), 2 (console), 4-5 (throttle, AUTO places), 9 (nose bulkhead), 10 (glass), 11 (reticle), clash 1 | Superseded by sections 6-8 here. Seat, yoke, throttle, AUTO, ball, dial meshes unchanged |
| `DamageZones_Brief.md` "The level layout", 1 (board drawing, sockets, mount), 5 (windshield overlays), 9 rules 4-5 | Superseded by sections 9-11 here. Lens set, wall panels, engine bay, decals, FX, state map unchanged |
| `AsteroidField_Brief.md` sockets `ThreatBar`, `Slot_Radar` | Moved (section 8); the scope and bar meshes unchanged |

## Pass tests

### Renders (pipeline-artist; art-director reviews before anything is placed)

- `Renders/30_Ship_Exterior.png` (+ `_Gray`): side, top, rear and 3/4 front views; the rail network drawn; the pods at 0 and
  25 degrees; the door ring close-up; the pillbox cap close-up.
- `Renders/31_Ship_Interior.png` (+ `_Gray`): the hold from the rear door looking forward (bulkhead A and its window at the
  end); the cabin from bulkhead A looking forward (the cockpit door); the EVA corner; the cockpit from the door.
- `Renders/32_Ship_SeatEyes.png` (+ `_Gray`): from `PilotEye` and `CopilotEye`, level and at -8 degrees, 90 degree FOV,
  16:9, a starfield card outside and a pale card (the depot) in a third shot; the reticle placed; then each seat looking at
  the board.
- `Renders/33_Ship_Zones.png` (+ `_Gray`): the windshield states from both eyes; the three wall zones at their new bays; the
  new board drawing with each lens state on each socket.
- Build prints: `LAYOUT PILOTEYE` (samples of the cone, the rails, the board or a frame inside the pilot's middle zone: must
  be 0; same for `LAYOUT COPILOTEYE` on the copilot's pane), `LAYOUT RAIL` (path length to each job point from each D-ring;
  all at or under 2,700), `LAYOUT REACH` (each job point's distance to the nearest rail: all at or under 80).

### In game (editor-operator, with the L1 tests: colour and grey shots for art-director)

- Look out of every porthole in both levels: the outside reads at its swatches (Hull Cream sunlit 215-235, shade at least
  110, space blue-highest); the pods and their smoke are seen from the hold's aft portholes.
- From each seat: the glass fills the upper view; the reticle is round and on visible glass; the board reads when looked at.
- From the cockpit door: the board, both seats (which is the captain's) and the glass read at once.
- The bars and every lamp pass the lamp test at the cockpit's exposure, looking at the panel and looking out at a planet.
- Top-down shot of each level with the ship: nothing pokes through the shell; the tip and the pods clear the level.

## Budgets

Interior shell drawn at once (three hold, three cabin segments, three bulkheads, the cockpit shell, the console and its
controls, two seats, the board): about 52,000 tris. Exterior (hull, cone, wings, pods, fin, mast and dish, ring, cap, zone
plates): about 17,000, plus the rails about 19,000 at LOD0. Only one of the two is mostly on screen at a time.

## Build plan for pipeline-artist

1. A new section **"12. SHIP LAYOUT"** (`SECTION = 'ShipLayout'`, `--only ShipLayout`) in `build_first_playable.py` (or a
   `build_ship.py` beside `build_eva.py`; your call), import set `--set ShipLayout`.
2. The shared profile and porthole functions first; the segments and bulkheads from them.
3. The cockpit shell, the glass and the console together; render 32 and the `LAYOUT PILOTEYE` check before the exterior.
4. The cone (its sightline check), hull, wings, pods, ring, cap; then the rails with `LAYOUT RAIL` / `LAYOUT REACH`.
5. The board, the dial icon, the windshield overlays and junk.
6. L3: the copilot seat, the door leaf, the (Should) door and air panel, the two sounds.
7. README section "Ship layout" (assets, pivots, sockets, frames, departures) and the import report; renders 30-33.

## The joke

The promise: a sleek cream dart with a pointed nose, a big picture windshield, a walnut-and-chrome cockpit for two, an
orange aisle runner. The reality, small and never on a grip, a lamp or a dial: the copilot's **DUAL CONTROLS / OPTIONAL
EXTRA** card where the yoke should be, **CO-PILOT / ALSO WHOEVER**, the **NOW WITH AIRLOCK!** sticker on a cargo door, the
crooked rivets round it, **FUTURE OPTION / SOLD SEPARATELY** on the roof, the **NOT YET. SEE SALES.** hatch, the **CREW ONLY.
KNOCK, WE'LL PRETEND WE DIDN'T HEAR.** door, and the suit locker still parked in front of a window. Eight small gags over a
26 m ship; don't add more.

## What to avoid

- A sharp rocket point or a needle nose: it is a rounded shuttle point (Jake). No flat cab face (ArtStyle).
- Modern sci-fi: no black glass, no tinted or mirrored windshield, no glowing frame lines, no greebles on the nose or the
  pods. The glass is clear with cartoon glints.
- Anything in either seat's middle zone: rails, the post's glints, junk except the tray, the board, the bars.
- Hi-Vis on anything that is not a grip, a pull, a rail or the moving-machinery band.
- Red on the ship's skin outside the danger signs (the NO STEP and the stencils are Ink).
- A second livery colour: the orange stripe is the only one.
- Teal anywhere it would read as Go Green: the copilot cushions are Cabin Teal on a cream shell, never a lit surface.

## Clashes with the plan (and how this brief settles them)

1. **The board's place.** The plan hangs it "from the cockpit ceiling above the centre post". With a 50 degree windshield
   the only ceiling above the glass is right over the seats, so each seat looks about 36 up and 57 toward the middle. Kept,
   because the copilot's job is to read it and the door sees it straight on. The pilot keeps the HULL dial 48 degrees right.
   If playtests show solo pilots never look, the fallback is a narrower board standing on the glare shield's centre (it
   would hide the inner edge of both front panes): a call for Jake (open question 18).
2. **Bulkhead A at 1,200-1,230 and a 110 wide inner door.** Built at 1,200-1,225 with the built 100 wide door (call 13).
   editor-operator checks the NavMesh through it; if it fails, the frame is rebuilt at 110 from its own function.
3. **The EVA station "port of the door, a reel on each end".** It does not fit (135 cm of wall); the EVA corner (call 12)
   keeps the reels on the pressurised side, under the viewing window, which is what the plan wanted.
4. **The luggage rack in the aft starboard corner of the cabin (bay 1,300).** The 2.0 x 1.5 m rack would cover the CYCLE twin
   and the stage 9 spot on bulkhead A, and anywhere further forward on the starboard side covers the repair locker (bay
   1,500) or the CabinStarboard dado vent (bay 1,700). Not settled here: game-designer and editor-operator pick a spot (a
   smaller rack, or the rack on the port side forward of the EVA corner with the seats shifted). Flagged in the report.
5. **Pods r 40, mouth at X -80.** Built r 34 (call 14). If the nozzles hit the dock deck, the pods move forward until the
   mouth is at X 0; the art accepts that.
6. **"Tip a little below the centre line."** It droops to near floor level (call 3); otherwise the nose hides the reticle.
7. **Windshield front panes 90 x 70.** Built 90 x 100 along the slope (call 4).
8. **Seats "about 110 apart".** 116 (call 10).
9. **Rail path lengths.** The plan's rough numbers (pods 3 m, windshield about 26 m) become 5 m and 25.1 m (26.1 from the far
   D-ring); the pillbox mount is 19 m, not 17 (the fin keeps the spine off the crown aft of X 400).

## Open questions

Added to `Docs/ArtStyle.md` as open question 18 (the layout art calls, any can be overruled); none blocks the build. For
game-designer and editor-operator, not Jake: the luggage rack's place (clash 4); the seat rows' X positions in the cabin (the
Should twin portholes line up with rows at 1 m pitch only if the rows sit at bay centre +-50).

## Review 1: renders 30-33 (art-director, 17 Dec 2026, build 8987b46)

Reviewed `Art/FirstPlayable/Renders/30_ShipExterior`, `31_ShipInterior`, `32_SeatEyes`, `33_ShipZones` (colour and `_Gray`)
against this brief and ArtStyle. **Verdict: fix four things before the editor import; the rest passes or waits for the
in-game review.**

### What passes
- The plan view reads as a shuttle: pointed nose, aft delta wings, pods under them, the fin. The rear door is home: the
  hazard band is the busiest pattern on the exterior in grey, AIRLOCK / CARGO, the blue lamp and the NOW WITH AIRLOCK!
  sticker all read.
- The hold to bulkhead A, the cabin to the cockpit door (walnut dado, orange runner, chrome-capped ribs: the promise against
  the hold's slate), the ceiling hatch and its NOT YET card, the DOORS & AIR panel.
- From the cockpit door: the board straight ahead and readable, the drawing (nose up, wings, pods) and its lamps clear.
- The reticle: round from `PilotEye` and fully on visible glass. The windshield states on the copilot's pane, the outside
  copy, the junk split (tray on the pilot's pane, foil on the copilot's), the wall zone panels above the new portholes.
- Rails read as a yellow-teal dash in grey on the hull and against space.

### Must fix before the editor import (pipeline-artist, ranked)
1. **The chrome rod across the cockpit.** In every seat view of render 32 and in 31's copilot tile, a thick chrome cylinder
   runs across the whole console at glare-lip height, floating over the hood row: it covers the tops of FUEL and SPEED from
   `PilotEye` and reads as a handrail across the windshield. If it is the glare-lip trim, make it a flush strip 1 cm proud on
   the lip's front edge, following the 10 degree slope, with the cream lip under it; if it is anything else, remove it. Pass:
   from both eyes every hood bezel is whole, and only the two bars stand between the hood row and the glass.
2. **The cockpit shell pokes through the cone.** Outside, a walnut-brown wedge shows under GS-112 on both lower cheeks
   (render 30, side and three-quarter tiles); inside, the cockpit's dado has a ragged, torn top edge (31, cockpit from the
   door). The shell's straight walls at Y +-200 reach the floor, but the cone's superellipse is narrower than that near the
   belly. Fix one side, your choice: keep the hull's lower section (straight side down to Z 10, the r 30 chine, the belly at
   -20) in the cone back to X 2,120 and blend forward of it, or taper the shell's lower walls to stay inside the cone. Add a
   build check `LAYOUT SKIN`: no cockpit shell or console vertex within 5 cm of the cone's skin or outside it. While in the
   cone, smooth the orange stripe where it turns down at X 1,850: it steps in a sawtooth now.
3. **The AIRLOCK sign on the inner door's cabin face is nearly blank:** thin pale letters on cream (in grey the word
   vanishes). `Ink` letters at the weight of the other signs (the FLIGHT DECK sign is right), cap 8.
4. **The two seats look the same from the door.** From behind, both are cream shells with the G badge, so the captain's chair
   is not found at once (call 9). Carry the cushion colour round the back: a band 6 cm tall across the top of each shell back
   and the headrest's rear pad in the cushion's swatch (`ShuttleOrange` pilot, `CabinTeal` copilot), and put the
   CO-PILOT / ALSO WHOEVER card where it shows from the door (the shell back, centre, below the badge). Same change on the
   pilot seat (rebuild in place; sockets unchanged).

### Rulings on the three reported misses (no rework)
- **Rail reach 67 cm (plates) and 71-76 cm (windshield):** accepted. Not a look problem: the rails stay clear of the plates,
  glass and wordmark, and the job spec allows work within 1.5 m of where you hang. My 52 cm for the panes was wrong for 100 cm
  panes. The rule in section 12 is now **within 80 cm of a rail**, 27 m of path unchanged.
- **Side pane 19-49 degrees left of `PilotEye`:** accepted, and better than the brief: it continues the front pane's view past
  one mullion instead of leaving a gap. Section 6's "about 40 to 75 degrees" is replaced by this.
- **Budgets** (`_Taped` 688 / 600, `SM_ShipExt_PillboxCap` 619 / 600, `SM_TetherReel_WallMount` 88 / 80): accepted.

### The other departures (README "Ship layout")
All accepted: no cockpit portholes (Should), the 12 cm pane reveal, the board at HF (2,150, 171), the console tweaks, the
DOORS & AIR plate at 26, `SM_ZoneOut_Reglazed` not rebuilt (Should, later), the cone's 32 x 33 segments, GS-112 aft of the
side pane, no stripe sweep into the fin, the cross-over at X 420.

### Waits for the in-game review (editor-operator shots; art-director judges)
5. The nose from the rails, the dock and the pad: in the three-quarter render the long drooped point reads a little like a
   beak. If it does in game too, a fuller tip (radius 25 to 35, tip centre Z 30 to 40) is the first change; the -10 degree
   sightline rule still holds.
6. The side silhouette: the low, thin wings vanish side-on (expected). Judge the ship from the dock and the depot; the fin and
   pods must still say "shuttle".
7. Porthole views: the glass reads grey-white from inside in the renders; in game the outside must be seen through every
   porthole at its swatch values (brief "Shared rules"), and the pods and their smoke from the hold's aft portholes.
8. The suit locker in front of the cabin's port porthole at bay 1,300 (not placed in render 31) and the luggage rack's new
   place (plan section 17).
9. The board from each seat at the game's FOV and exposure; the lamp test for the bars and every lamp, looking at the panel
   and out at a planet.
10. The grey square floating ahead of the nose in render 30's side tile: confirm it is a render card (the seat-eye "depot"
    card), not part of any exported mesh.
