# Art brief: the airlock and outside repairs (milestone 4F, stage F6)

> **Ship layout redesign (17 Dec 2026):** parts of this brief are superseded by `Docs/Art/ShipLayout_Brief.md` (stages L1-L3: the 26 m symmetrical ship, one rear door, the hold as the airlock, the two-seat cockpit). Each affected section starts with a **Superseded** note; where the two disagree, ShipLayout_Brief wins. Built meshes not named in a note are unchanged.

**For:** pipeline-artist (meshes, textures, placeholder sounds). Also read by gameplay-coder (states, sockets, lamp
logic, FX parameters, the HUD looks), physics-netcode (collision, masses, the hatch opening, rails, the hull shape) and
editor-operator (placement, the rail network, Niagara, exposure outside, the in-game checks).
**From:** art-director, 17 Dec 2026. **Status:** F6a built headless; render Review 1 (17 Dec 2026, end of this brief).
**Spec:** `Docs/EVA_Plan.md`, mostly "The airlock room", "The suit", "Moving outside", "The outside jobs (F6b)", "Adrift
(F6c)" and "Content needed". The outer hull rules are in `Docs/Art/DamageZones_Brief.md` section 9 ("Outer hull (F6)").
**Style:** `Docs/ArtStyle.md`, including the new "EVA (F6)" rules written with this brief, "Damage and repair", "Repairs
(F5)", "Material and shader rules", "Damage lamps", "Brand and voice in the art", "Gibby placeholder".
**Kit conventions:** `Art/FirstPlayable/README.md`, `Docs/Art/DamageZones_Brief.md`, `Docs/Art/InsideRepairs_Brief.md`:
one slot `MI_Palette`, roughness comes with the swatch, Blender metres +Z up, sibling meshes for states, `Asset.socket`
(socket frames as stated, Unreal flips Y; check the import report's socket scale), `bm_text` with `res=3` for short lines,
`badge`, UCX via `Asset.col()`, mesh decals 2 mm proud, mesh particles only, lit lenses on `MI_Palette_Lamp`. Only
differences are written below.
**Golden assets to compare against:** `SM_Hold_Segment` (cream ribbed wall, chrome porthole: the airlock room's look),
`SM_RepairLocker` (shadow board, halos, header sign: the suit locker and the tool board), `SM_Tool_Wrench` and
`SM_Fuel_Nozzle` (1.5x hand tools, Hi-Vis only where the hand goes), `SM_Tool_PatchPlate` (the hull plate is its big
brother), `SM_Zone_WallPanel_Dented` / `_Holed` (the damage look the outside mirrors), `SM_FlightDeck_ThreatBar` and its
lenses (the crew bar is its twin), `SM_FX_Spark`, `SM_FX_Puff_Light`, `SM_FX_Streak` (mesh particles).
**Layout sketch:** `Docs/Art/EVA_Sketch.png` (+ `_Gray`), made by `Docs/Art/eva_sketch.py`: the airlock room in plan
with the hold-side layout, the exterior from above and from the port side with the rail network and its lengths to each
job, the outside tools in colour and as silhouettes, the lamp sets, and the grey value of every swatch used. Not a game
asset.

## What F6 needs, at a glance

| PR | Thing | Assets | Priority |
| --- | --- | --- | --- |
| F6a | Airlock room | `SM_Airlock_Room` (shell), inner door (`_InnerDoor_Frame`, `_Leaf`, `_Wheel`, `_Porthole_Frost_1..3`), outer hatch (`_OuterHatch_Frame`, `_Leaf`), `SM_Airlock_CyclePanel` + `_CycleButton` (placed twice), lens set `SM_Airlock_Lens_*`, `SM_Airlock_PlateRack`, `SM_Tool_HullPlate`, `SM_Airlock_DRing` | Must; Should: `SM_Airlock_HomeLamp_*` |
| F6a | Suit locker and reels | `SM_SuitLocker`, `SM_SuitLocker_Suit`, `SM_TetherReel_Body`, `_Drum`, `_Crank`, `_Lever`, `_Needle` | Must |
| F6a | The suit | `SM_Suit_Helmet`, `SM_Suit_Backpack`, `SM_Suit_ChestBox`, `SM_Suit_ChestLamp_Off/_On`, `SM_Suit_Beacon_Off/_On`, `SM_Suit_Belt`; `SM_Tether_Segment`, `SM_Tether_Hook`; `T_UI_HelmetFrame`; the wrist strip look | Must |
| F6a | Grab rails | `SM_GrabRail_Straight`, `_Tube`, `_Standoff`, `_Corner90`, `_TJunction`, `_EndHoop` | Must |
| F6a | Exterior hull (does not exist yet; the rails need it) | `SM_ShipExt_Hull`, `_Nose`, `_Wing`, `_Fin`, `_AirlockBlister`, `_Nozzle`, `_AntennaMast`; `SM_ThrusterPod_Root`, `_Tip`; `SM_Antenna_Dish`, `SM_Antenna_CableSegment`; `SM_ZoneOut_Plate_Intact` | Must |
| F6a | CREW OUTSIDE lamp | `SM_FlightDeck_CrewBar`, `SM_FlightDeck_CrewLamp_Off/_On`, `SM_FlightDeck_AdriftLamp_Off/_On` | Must |
| F6a | Effects | `NS_SuitPuff`, `NS_CycleHiss`, the porthole frost (meshes) | Must |
| F6b | Tool board and tools | `SM_Airlock_ToolBoard`, `SM_Tool_Mallet`, `SM_Tool_RivetGun`, `SM_Tool_Scraper`, `SM_Tool_PryBar`, `SM_Tool_LanyardCoil`; the wrench exists | Must (mallet, rivet gun, scraper), Should (pry bar) |
| F6b | Outside zone states | `SM_ZoneOut_Plate_Dented`, `SM_ZoneOut_DentCrater`, `SM_ZoneOut_Crumple`, `SM_ZoneOut_Plate_Holed`, `_Patched`; decal set `SM_ZoneOut_Rivet`, `SM_ZoneOut_RivetedPlate`, `SM_ZoneOut_BangedOut` | Must |
| F6b | Parts | `SM_ThrusterPod_KinkCollar`, `_Splint`, `_Bolt`; `SM_Antenna_Wires`, `_Tape`; `SM_ShipExt_Nozzle_Broken`, `SM_ShipExt_NozzleScorch`; sockets added to `SM_Zone_Junk_*` | Must (pods' and dish's Should follow the jobs'); Should: `SM_ZoneOut_Reglazed` |
| F6b | Effects | `NS_RivetSparks`, `NS_RivetDone`, `NS_MalletClang`, `NS_JunkPeel`, `NS_LeakOut` | Must; Should: `NS_PryCreak` |
| F6c | Adrift | Beacon and ADRIFT lens (built in F6a), the wrist strip's beacon state; `SM_RecoveryTug` | Must (lamps); Should (tug mesh) |
| all | Sounds | 41 placeholder SFX in `Tools/Audio/synth_sfx.py`, two PA lines | Must (Should / Could rows marked) |
| all | Palette | **No new cells.** One conditional cell (`SignalBlue_Lamp`, only if the crew lamp fails its test) | - |

Build in this order: **F6a** room, suit, reels, rails and the hull they sit on, the crew lamp; **F6b** tools and
everything the five jobs touch; **F6c** the tug. Each block can be imported and placed on its own.

## Calls made in this brief (Jake away; each is recorded in `Docs/ArtStyle.md` "EVA (F6)" and can be overruled)

> **Superseded (ship layout, 17 Dec 2026):** call 1 (the blister) and call 3 (the EVA station by the door) are replaced: no blister, the rear door is the outer hatch, and the EVA corner is in the cabin (ShipLayout_Brief call 12). Call 2 stands (the door is reused, moved to bulkhead A). Call 16 is replaced: the crew bar sits in the middle of the glare shield, right of the threat bar from the pilot's seat (ShipLayout_Brief section 8).

1. **The airlock is a bolted-on module.** From outside it is a cream blister on the port flank with a seam of chrome
   rivets, a hazard-striped round hatch and an **AIRLOCK (NEW!)** stencil: an aftermarket extra the airline bolted on.
   The joke, and a landmark: "home" is the lump with the striped ring.
2. **The inner door is round-ended, not a circle.** A 100 x 200 cm stadium (the 60s submarine door) with the wheel at its
   middle. A circle that a 192 cm crew capsule can walk through will not fit in a 2 m hold bay. The outer hatch is a true
   circle, 200 cm clear, which a capsule floating through on its axis does pass (checked below).
3. **The suit locker and both tether reels are one "EVA station"** in the bay next to the door (bay -700, port), with a
   reel on each end: suit 1 and reel 1 on the aft end, suit 2 and reel 2 on the fore end. Bay -500 is the door itself;
   there is no room for a locker or reels beside it.
4. **Grab rails are Hi-Vis on a slate track.** Hi-Vis (202 grey) on Hull Cream (235) is only 33 apart; every rail piece
   carries a 10 cm Panel Slate track strip on the hull under it, so the rail reads as a yellow line on a dark underline in
   grey. Cabin Teal bands every 50 cm (the plan's) show speed when you climb.
5. **Only red blinks, outside too.** The plan's amber-blinking chest lamp and blinking blue CREW OUTSIDE lamp become: a
   steady Starlight chest lamp (a light so others see you), a **Hazard Red triangle beacon** on the backpack that blinks
   1 Hz while adrift, and on the console a steady **Signal Blue diamond CREW OUTSIDE** beside a **red ADRIFT triangle**
   that blinks 1 Hz with the buzzer.
6. **Outside tools have their own body colours, never Hull Cream** (the halo colour): mallet Walnut Veneer, rivet gun
   Shuttle Orange, scraper Cabin Teal, pry bar Ink, wrench Chrome. Hi-Vis only on grips.
7. **The rivet gun is a 60s toy ray gun** (fins, rings, a bubble magazine of chrome rivets). The mallet is a giant wooden
   mallet with chrome faces. The scraper is a long-handled windshield squeegee. The pry bar is a classic crowbar.
8. **The hull plate is 1 m with four corner rivets** (the plan's job), not F3's 70 cm plate with twelve. Carried edge-on at
   your side, like a surfboard, so it never covers the view.
9. **Dents flatten in steps by scale, not deformation.** A separate crater (or crumple) mesh is scaled along its normal
   by code: 1.0, 0.8, 0.6, 0.4, 0.2, then the zone swaps to Fixed. A transform, the same on every machine.
10. **Fixed shows how it was fixed.** A riveted zone shows the slate replacement plate outside and `_Riveted` inside (as
    F3); a banged-out dent shows a chalk "OK" ring outside and `_Intact` inside. gameplay-coder needs a `FixedBy` flag.
11. **The broken thruster bends back for real.** The pod and the pylon's tip are one mesh that turns about a `Kink`
    socket: 25 degrees off when Broken, back to 0 over the 3 s pry, with a crumpled collar at the kink that stays (bent back,
    never as good as new). F3 asked for a separate bent mesh; the pry needs the motion.
12. **Lines have one look each:** tether = orange and cream barber-pole twist (reads on space and on the hull); tool
    lanyard = Cabin Teal coiled phone cord; dish cable = slate with Regolith bands; the inside welder cable stays orange with
    Ink bands.
13. **In space nothing falls or rises.** Outside effects have no gravity: sparks fly straight, dust and puffs spread and
    drift, junk tumbles away for ever (until it shrinks out at 4 s).
14. **Air escaping is visible from outside.** A holed zone shows `NS_LeakOut` (two-tone streaks out of the hole): the reason
    the plate will not seat is on screen before you try.
15. **Outside is judged at its own exposure.** The spacewalker's camera must see the hull at its swatch values: Hull Cream
    sunlit 215-235 on screen, never clipped; the shade side at least 110; space still Deep Space (blue highest).
16. **The CREW OUTSIDE bar mirrors the threat bar** on the glare shield, left of centre, and no HUD panel may cover it.

## Where it all goes

> **Superseded (ship layout, 17 Dec 2026):** replaced by ShipLayout_Brief section 13 (inside placement map) and "L2 art". There is no airlock room or AF frame any more; the hold is the airlock.

Two frames, both Blender cm, +Z up, the **same orientation**: **+X toward the nose (world -Y), +Y to starboard (world
+X)**. Port is -Y. (A proper rotation; Unreal flips Y on import as usual: check every placement with the render in 20.4
and a top-down shot in the level.)

- **Hull frame (HF):** origin at the aft bulkhead's outer face, ship centre line, floor level: world (0, -400, 35).
  World (x, y, z) = HF (Y, -400 - X, Z + 35). The interior: hold tunnel X 15 (aft bulkhead inner face) to 1,200 (the flight
  deck's nose wall); walls Y +-200, straight to Z 140, then the 12-facet arc of radius 200 round (Y 0, Z 140) to the crown at
  Z 340; ribs every 200 (X 0, 200, ... 1,200); portholes in every bay centre (X 100, 300, ... 1,100), centre Z 110.
- **Airlock frame (AF):** origin on the **inner door's axis, on the hold wall's inner face, at floor level** = HF (90, -200,
  0) = world (-200, -490, 35). AF = HF - (90, -200, 0). Everything in the airlock room is given in AF.

**The room (AF):** interior X -85 to +125 (2.1 m along the ship: world y -405 to -615), Y -25 to -275 (2.5 m outboard),
Z 0 to 250. Walls 15 thick. The hold's port wall is its inner wall (room face at Y -25). Outboard wall at Y -275 (the
outer hatch). Aft wall at X -85, fore wall at X +125. The plan's "about 2.5 x 2 x 2.4": 2.5 deep, 2.1 long, 2.5 tall, so
a 200 cm round hatch fits.

**Hold side (AF, the port wall, cargo level):**
- **Bay -500 (AF X -90 to +110):** the inner door, centred AF X 0 (world y -490), frame AF X -65 to +65. It replaces this
  bay's porthole (the door has its own). The **hold-side CYCLE panel** at AF X +85 (world y -575), 7 cm clear of the
  -600 rib. The seal lamps on the door frame's top.
- **Bay -700 (AF X +110 to +310):** the **EVA station**: the suit locker body AF X +155 to +265 (world -645 to -755), 135
  tall (under the Hold zone panel, which starts at 140 on the wall arc), reel 1 on its aft end, reel 2 on its fore end,
  each at least 10 cm clear of the -600 and -800 ribs. It covers this bay's porthole (a card says so, section 6). Tie-down
  L1 at world (-80, -650) is 75 cm from its front: keep it.
- The Hold zone's inside panel (bay -700, Z 140-240 on the arc) stays where it is; nothing here may cover it.

**Room walls (AF, seen from inside the room):**

| Wall | What is on it |
| --- | --- |
| Inner (Y -25) | The inner door (X -50 to +50), its room-side seal lamps, the frost on its porthole |
| Outboard (Y -275) | The outer hatch, centred X +20, Z 125, 200 clear, frame ring to r 105 (it fills the wall) |
| Aft (X -85) | The CYCLE panel by the hatch (centre Y -245, Z 120-156); **reserved for stage 9** Y -60 to -200, Z 60-220 (the Express Disembarkation lever, its air gauge and the cheery sign); a stencil above |
| Fore (X +125) | The hull plate rack (Y -40 to -150, floor to Z 110), the tool board above it (Y -35 to -155, Z 125-205), D-rings 1 and 2 by the hatch corner (Y -250, Z 135 and 100); the tether conduit along Z 215 from the inner corner to the D-rings |
| Ceiling | One dome light (the hold's), two vent grilles (the cycle hiss) |
| Floor | Slate grating; a hazard-stripe sill at the hatch |

**The exterior (HF):** section 10, and the rail network in section 9.

## Shared rules

**For every EVA prop and tool**
- **Pivot = where the hand holds; +X = the working direction**, +Z up (the F5 rule). The hull plate and the dish are the
  exceptions: their pivot is their seat point.
- **1.5x where the hand goes**, and a little more outside: a suited glove is fat. Grips r 2.2 or more, handles with 5 cm of
  clearance, rail tube r 2.5.
- **Every outside tool has a `Lanyard` socket** (where the coiled cord clips; +X along the cord's start). The wrench has one
  (F5).
- **Smooth bevels** on manufactured parts, 12-16 segments on curves. Damage geometry is hard-edged and flat-shaded.
- **Collision:** simple UCX (boxes and convex hulls), handles and small bits left out. Masses are the spec's (physics sets
  them as overrides). Bodies thinner than 4 cm get CCD (`Docs/Gotchas.md` "Thin floating collision").
- **In first person** the held tool sits at the bottom of the frame and the job point and the crosshair stay visible. The
  hold offsets below are targets; gameplay-coder sets them.
- **Labels:** the job in two to four words, ALL CAPS; at most one joke line; never on a Hi-Vis part, a lamp or a dial face.

**Outside readability (the backgrounds are Deep Space 24 and Hull Cream 235)**
- Anything that must be found outside reads on **both**: a mid value with a light-dark pattern, or a dark underline. Checked
  per asset below.
- **Lights outside:** one sun (from the nav state, existing) and a fill so the shade side of the hull stays at or above 110
  grey; no black shadow sides (editor-operator, section 20.2).
- **Exposure outside (editor-operator):** the cabin sits near EV100 -4; outside, auto exposure would brighten on dark space
  and clip the hull. A post-process setting on the exterior (the `AShipExteriorVolume`, or the EVA camera while
  `IsOutside`) holds exposure so the hull reads at its swatch from a porthole and from a rail alike. Pass values in 20.2.
- **Effects outside** use the F3 two-tone rule (half Starlight, half Ink), mesh particles on `MI_Palette` /
  `MI_Palette_Lamp`, and **no gravity** (call 13).

## F6a

### 1. The airlock room: `SM_Airlock_Room`

> **Superseded (ship layout, 17 Dec 2026):** dropped. `SM_Airlock_Room` is kept on disk but not placed; its vent grilles return as `SM_Ship_VentGrille` on the hold crown (ShipLayout_Brief "L2 art").

**Purpose:** the small room between the hold and space. It must read as "the dangerous door" from the hold, and as "home"
from outside.
**Style:** the hold's cream ribbed look, tighter and more mechanical: a slate floor grating, chrome trim, a big round
hatch with a hazard-striped ring. 60s submarine meets world's-fair space station.
**Pivot:** AF origin. One mesh for the interior shell (floor, three walls, ceiling, the room face of the inner wall); the
outside of the module is `SM_ShipExt_AirlockBlister` (section 10).

| Part | Build (cm, AF) | Swatch |
| --- | --- | --- |
| Walls | Aft, fore and outboard walls, ceiling; the room face of the inner wall (Y -25) with a 100 x 200 stadium cut at X 0 and the hatch cut on the outboard wall. Two slate ribs 8 wide, 6 proud, on the aft and fore walls at Y -150, floor to ceiling, so the room is "the hold, smaller" | `HullCream`; ribs `PanelSlate` |
| Corner bevel | A 15 cm cove between walls and ceiling (one facet at 45 deg), the 60s molded look | `HullCream` |
| Floor | Grating: a slate slab with 12 Ink slots 3 x 80 across X, between the walls; a 20 cm band at the hatch sill (Y -255 to -275) in **hazard stripe** (Hi-Vis and Ink, 45 deg, 8 cm stripes): moving machinery | `PanelSlate`, `Ink`; stripe |
| Dome light | The hold segment's dome light, at the ceiling centre (X +20, Y -150) | as the hold |
| Vent grilles | Two on the ceiling at (X -40, Y -100) and (X +80, Y -200): chrome bezel 30 x 18, corner r 4, five Ink slots. Sockets `Vent_1`, `Vent_2` (+X = down into the room) | `ChromeTrim`, `Ink` |
| Tether conduit | A slate channel 6 x 6 along the fore wall at Z 215, from the inner wall (Y -25) to Y -250, turning down to the D-ring gland at Z 160 | `PanelSlate` |
| Stencil | Aft wall, Y -60 to -200, Z 228: **AIRLOCK 1** (Ink, cap 9) / **HOLD YOUR BREATH? NOT NECESSARY. PROBABLY.** (Ink, cap 2.2) | `Ink` |

**Sockets:** `Vent_1`, `Vent_2`; `Stage9` at (X -85, Y -130, Z 0), +X into the room (the reserved wall area's floor
centre, for stage 9); `Interior` at the room's centre (X +20, Y -150, Z 125) for the interior volume.
**Collision:** UCX boxes: floor slab (Z -15 to 0, reaching down 15 so nothing sinks through: the Gotchas rule), ceiling,
aft and fore walls, the inner wall in three boxes round the stadium cut, and the outboard wall as **8 convex wedges round
the 200 cm circle** so the circle itself is open (the capsule check is in section 3).
**Tris:** 3,500.
**Grey:** cream walls (235), slate floor (82): the floor is the darkest big shape, the hatch ring the busiest; the hazard
sill (202 / 27) reads from the inner door.
**In game:** from the hold, through the open inner door, the hatch and its striped ring read at once; inside, nothing blocks
a straight walk from the inner door to the hatch sill.

### 2. The inner wheel door: frame, leaf, wheel, porthole and frost

> **Superseded (ship layout, 17 Dec 2026):** kept as built, moved to bulkhead A (`SM_Ship_BulkheadA` socket `InnerDoor`) and turned round so the leaf opens into the cabin (the pressurised side); the AIRLOCK sign is on the cabin face, the frost on the hold side. Rebuild the frame without the arc cheeks (ShipLayout_Brief section 3).

**Purpose:** the seal between the hold and the room. Hold Use 2 s on the wheel to seal or unseal; seen from both sides.
**Style:** a chunky stadium door in a deep chrome-lipped frame, a big Hi-Vis wheel, a porthole at eye height.

**`SM_Airlock_InnerDoor_Frame`** (pivot AF origin; two faces: hold side Y 0 to +8, room side Y -25 to -33):

| Part | Build (cm, AF) | Swatch |
| --- | --- | --- |
| Surround | A stadium ring round the 100 x 200 opening (X -50 to +50, Z 5 to 205, end radius 50), 15 wide, 8 proud on the hold side, 3 on the room side; bevel 2. Where the hold wall arcs in above Z 140 (up to 11 cm), slate cheeks fill the gap between the vertical surround and the wall | `PanelSlate`; lip `ChromeTrim` 1.5 |
| Sill | A raised sill 5 tall across the bottom (Z 0 to 5), hazard-striped on both faces | stripe |
| Hinge | Two chrome barrel hinges on the aft side (X -58), Z 40 and 170, r 3.5 x 14 | `ChromeTrim` |
| Seal lamps | On the surround's top, both faces: a slate housing 26 x 10 x 6 with two lens seats: `Lamp_Safe` (left as read) and `Lamp_Vacuum` (right), 9 cm apart | `PanelSlate` |
| Hold-side sign | Above the lamps on the wall's arc facet (Z 225 to 247): `HullCream` plate 60 x 22, `PanelSlate` lip: **AIRLOCK** (Ink, cap 7.5) / **WIPE YOUR FEET (ON THE WAY BACK IN)** (Ink, cap 1.6) | as stated |

**`SM_Airlock_InnerDoor_Leaf`:** pivot on the hinge axis at floor level (AF X -55, Y +4, Z 0), +X across the door toward
its free edge, +Z up. A stadium 98 x 198 x 8, bevel 2, `HullCream` both faces with a 3 cm `PanelSlate` rim. A porthole at
Z 160 (eye height) centred on the leaf: `ChromeTrim` ring r 18 outer / r 13 inner, glass disc r 13 on material slot 1
(`M_Windshield_Glass`, the glass exception: it shows the room). Wheel boss at Z 105. **Opens into the hold** (pressure holds
it shut while the room is vacuum), hinged aft, 0 to 100 degrees about its +Z.
**`SM_Airlock_InnerDoor_Wheel`:** pivot at the boss centre, +X out of the leaf (toward the hold), spins about +X. A wheel
r 22 (1.5x), rim r 2.2, six spokes, a hub r 5; one mirrored copy on the room face (code spins both). Rim and spokes
`HiVisYellow` (use this), hub `ChromeTrim`. **Code:** 2 s, three turns (1,080 deg), ending in the seal clunk; unseal the
other way.
**`SM_Airlock_Porthole_Frost_1`, `_2`, `_3`:** frost on the room side of the door's porthole glass, 1 mm in front of it,
pivot at the glass centre, +X toward the room. **Exact build in Review 1, fix 3.** Flat 60s six-point snowflake stars and jagged crystal fronds growing from
the rim inward: `_1` a ring of small stars at the rim (covers 25 %), `_2` fronds to half radius (55 %), `_3` all but a
clear middle r 4 (90 %). 60 % `Starlight`, 40 % `EarthSky` (white alone vanishes on the cream leaf behind; the F5 foam
rule). 80 / 120 / 160 tris. **Code:** depressurising shows `_1`, `_2`, `_3` at 30 / 60 / 90 % of the 5 s cycle; they stay
while the hatch is open; repressurising hides them in reverse.
**Sockets on the frame:** `Lamp_Safe_Hold`, `Lamp_Vacuum_Hold`, `Lamp_Safe_Room`, `Lamp_Vacuum_Room` (+Z out of the
face, +X up); `Hinge` (the leaf's pivot); `Wheel_Hold`, `Wheel_Room` (with the leaf shut); `UsePoint_Hold`,
`UsePoint_Room` (the wheel centres, for the prompt).
**Collision:** frame: the surround as four boxes round the opening, the sill box. Leaf: one box 98 x 8 x 198. Wheel: none.
**Tris:** frame 1,500; leaf 900; wheel 400; frost 80-160.
**The seal lamps** (both faces, steady, never blinking):

| State (from the airlock's replicated state) | `Lamp_Safe` | `Lamp_Vacuum` |
| --- | --- | --- |
| Room at pressure (inner door may open) | Go Green circle **on** | off |
| Cycling, or the hatch is open (inner door locked) | off | Hazard Red triangle **on** |
| Unpowered | off | off |

**Grey:** the Hi-Vis wheel (202) on the cream leaf (235) is weak, so the leaf's centre carries a `PanelSlate` disc r 28 under
the wheel: the wheel reads yellow on slate (120 apart), the same trick as the rails. The slate surround (82) frames the door
on the cream hold wall: found from the cargo door end.
**In game:** the door, its wheel and the AIRLOCK sign read from the hold's far end in grey; the wheel spins on both faces;
the frost grows during the cycle and is seen through the porthole from the hold at 3 m; the leaf swings clear of the
twin CYCLE panel.

### 3. The outer hatch: `SM_Airlock_OuterHatch_Frame`, `_Leaf`

> **Superseded (ship layout, 17 Dec 2026):** dropped: the rear cargo door is the outer hatch. The frame and leaf are kept on disk, unused. The home lamp moves to the rear door ring (`SM_ShipExt_RearDoorRing` socket `HomeLamp`).

**Purpose:** the door to space. The biggest round shape in the room, and from outside the striped ring that means "home".
**Pivot (frame):** the hatch centre on the outboard wall's room face, AF (20, -275, 125), +X out of the hatch (toward space,
AF -Y), +Z up.

| Part | Build (cm, hatch frame) | Swatch |
| --- | --- | --- |
| Opening | Circle r 100 (200 clear) through the wall | - |
| Ring, room side | Ring r 100 to 105, 6 proud, bevel 1.5; on it a 3 cm band of **hazard stripe** (moving machinery) | `ChromeTrim` lip, stripe band |
| Ring, outside | On the blister's outer face (X 15 to 21): ring r 100 to 118, the hazard band 8 wide, 16 chrome rivet heads r 1.5 round it | stripe, `ChromeTrim` |
| Locking dogs | Eight slate blocks 8 x 5 x 4 round the room-side ring, which turn 30 deg when the hatch unlocks (one mesh, baked; code does not move them) | `PanelSlate` |
| Hinge | A chrome hinge arm on the fore side (+Y in the hatch frame = toward the nose) | `ChromeTrim` |
| Outside stencil | On the blister above the ring: **AIRLOCK (NEW!)** (Ink, cap 14) / **PLEASE KNOCK** (Ink, cap 4) | `Ink` |

**`SM_Airlock_OuterHatch_Leaf`:** pivot on the hinge axis, +X out (toward space when shut), +Z up. A dished disc r 99 x 12
(convex outward, the 60s bank-vault door), `HullCream` outside with a `ShuttleOrange` ring stripe at r 80-88 and the G
badge r 14 at the centre (badge helper); room side `PanelSlate` with a `ChromeTrim` centre boss r 12. A small porthole r 15
at the top (Could, glass slot). **Opens outward** 0 to 110 deg about the hinge (+Z), so from outside an open hatch stands
off the hull like an open door: the shape you look for when coming home.
**Sockets (frame):** `Hinge`; `Sill` at the bottom of the opening (+X out); `HatchPlane` at the centre (the plane the
exterior volume test uses; +X out); `HomeLamp` on the outside above the ring (+X out); `RailStart` on the outside at the
ring's fore top (where the hatch rail begins, section 9).
**Collision:** frame: none beyond the room's wedges. Leaf: a 12-sided convex disc (shut it closes the opening; open it is a
door you can bump).
**Capsule check (physics-netcode):** the crew capsule (r 34, half-height 96) passes the r 100 circle while upright and
centred: at every height h the capsule's half-width is less than the circle's (at h 90: 19 against 44). The pawn must be
within about 25 cm of the centre line; the hatch rail leads them there. If the EVA modes use a shorter capsule, all the
better.
**Tris:** frame 1,400; leaf 1,200.
**Grey:** the hazard ring (202 / 27 stripes) is the busiest pattern on the ship's exterior: from 20 m outside, in grey, it
is the first thing found. The open leaf (cream face, 235) stands off the cream hull: its slate room side shows when it is
open, which is the "open" read from outside.
**Should: `SM_Airlock_HomeLamp_Off` / `_On`:** a Signal Blue diamond lens (side 12, 1.2 thick) on a slate tab at
`HomeLamp`, lit steady while the hatch is open: the waypoint home for anyone outside. On `MI_Palette_Lamp`; Panel Slate off.
60 tris each.

### 4. The CYCLE panel: `SM_Airlock_CyclePanel`, `SM_Airlock_CycleButton`, the lenses

> **Superseded (ship layout, 17 Dec 2026):** meshes kept. The panel goes on the hold's port wall in bay 100 by the rear door, its twin on bulkhead A's cabin face; it gains a fourth lens seat, LOOSE CARGO, orange, steady (ShipLayout_Brief "L2 art").

**Purpose:** one big button and a three-lamp ladder. Placed twice: in the room by the hatch (aft wall), and on the hold
side by the inner door.
**Pivot:** the back plate's centre on the wall, +X out of the wall, +Z up. The same mesh both places.

| Part | Build (cm, panel frame: u = across, v = up) | Swatch |
| --- | --- | --- |
| Back plate | 24 W x 36 H x 3, corner r 3, bevel 0.8 | `PanelSlate`, `ChromeTrim` lip 1 |
| Face | An `Ink` face 20 x 16 at the top (v +2 to +18) holding the lamp ladder: three lens seats at u -6, v +15 / +10 / +5, each with its legend to the right (u -1 to +9): **SEALED**, **CYCLING**, **OPEN** (`HullCream`, cap 1.6) | `Ink`, `HullCream` |
| Button collar | A `ChromeTrim` collar r 7 x 2 at (0, -8) | `ChromeTrim` |
| Label | A `HullCream` strip 20 x 5 at v -17: **CYCLE** (Ink, cap 3) | as stated |
| Joke | On the back plate's top edge, a taped `HullCream` card 14 x 4 with two `Regolith` tabs: **PRESS ONCE. PATIENCE IS FREE.** (Ink, cap 0.9) | as stated |

**`SM_Airlock_CycleButton`:** pivot at the collar centre, +X out. A mushroom cap r 6 (1.5x), 4 tall, `HiVisYellow`, an Ink
ring at its base. Code: sinks 1.5 cm on press for 0.15 s. 150 tris.
**Lens set** (each a sibling pair at one pivot, the seat centre, +Z out, +X up; `_Off` on `MI_Palette`, `_On` on
`MI_Palette_Lamp`; used here and on the seal lamps):

| Mesh | Shape | Off | On | Means |
| --- | --- | --- | --- | --- |
| `SM_Airlock_Lens_Green_*` | Circle r 2.2, 1.0 thick, bevel 0.3 | `PanelSlate` | `GoGreen_Lamp` | SEALED, ready; seal lamp "safe" |
| `SM_Airlock_Lens_Orange_*` | Rounded box 4.4 x 3.0, corner r 0.6 | `PanelSlate` | `ShuttleOrange_Glow` | CYCLING (caution: steady) |
| `SM_Airlock_Lens_Red_*` | Rounded triangle side 4.6, with an Ink **"!"** 2 mm proud | `PanelSlate` (steady lamp) | `HazardRed_Glow`, "!" `Ink` | OPEN: vacuum; seal lamp "vacuum" |

80 / 80 / 100 tris each. **Logic (gameplay-coder):** inner door unsealed: all off. Sealed and at pressure: SEALED.
Cycling out or in: CYCLING. Hatch open: OPEN. Steady throughout; a refused press plays the buzz and does not change a lamp.
**Sockets:** `Lamp_Sealed`, `Lamp_Cycling`, `Lamp_Open` (+Z out of the face, +X up); `Button` (the collar centre, +X out).
**Collision:** one UCX box round the back plate. **Tris:** panel 900 (most of it text).
**Placement (editor-operator):** room: aft wall at AF (-85, -245, 0), panel centre Z 138 (the button at about Z 130);
hold: the port wall at AF (+85, 0, 0), panel centre Z 133, facing the hold.
**Grey:** the Hi-Vis button (202) on the slate plate (82); the lit lamps on the Ink face (the threat bar rule: the face is
the darkest value, so a lit lens is the brightest thing on it).
**In game (the lamp test):** each lit lens keeps its swatch's strongest channel and is not white at the room's exposure and
at the hold's; SEALED / CYCLING / OPEN are told apart in grey by shape.

### 5. The hull plate rack and the hull plate: `SM_Airlock_PlateRack`, `SM_Tool_HullPlate`

> **Superseded (ship layout, 17 Dec 2026):** meshes kept; the rack and the tool board go on the hold's port wall in bay 100.

**`SM_Airlock_PlateRack`** (fore wall, floor level): pivot at its floor centre against the wall, +X out of the wall, +Z up.
A `PanelSlate` floor tray 110 W x 22 D x 8 H with four slots (chrome divider rods r 0.8, 10 tall, every 5 cm across the
depth), a `HullCream` back panel 110 x 100 (1 off the wall) so slate plates read on it, and a stencil on the tray front:
**HULL PLATES** (`HullCream`, cap 3) / **ONE SIZE FITS MOST** (cap 1.4). Sockets `Home_Plate_1` to `_4`, front to back
(1 taken first), each the plate's seat-point pose leaning back 5 deg. Collision: the tray as one box reaching down to the
floor (no thin shelf), and the back panel box; plates at home 1 cm clear of both. 600 tris.

**`SM_Tool_HullPlate`** (6 kg): the outside fix, F5's patch plate grown up.
**Pivot: the seat point:** the centre of the back, in the plane where the pucks touch the hull. +X out of the front face
(the stencil side), +Z up the plate, +Y across.

| Part | Build (cm, plate frame) | Swatch |
| --- | --- | --- |
| Plate | 100 x 100 x 1.5 (X 1.0 to 2.5), corner r 6, bevel 0.4. Built by **one function** shared with `SM_ZoneOut_RivetedPlate` (section 15) | `PanelSlate` |
| Rivet holes | Four countersunk rings r 3.2 at (y +-42, z +-42), `Ink` centres r 1.6: the four rivet points | `ChromeTrim` rings, `Ink` |
| Stencil | Centred: **REPLACEMENT HULL PLATE** (cap 5) / **FITS MOST SHIPS. MOSTLY.** (cap 2) | `HullCream` |
| Mag pucks | Four discs r 4 x 1.0 (X 0 to 1.0) on the back at (y +-30, z +-30) (the solo mode's "magnetic clamps") | `ChromeTrim` |
| Handles | Two upright bar handles (1.5x) at y +-30: bar r 2.0, 18 long, on posts 4 proud | `HiVisYellow` |

**Sockets:** `Grip_L`, `Grip_R`; `Rivet_1` to `_4` at the hole centres on the front face (+X out), in the order top-left,
top-right, bottom-right, bottom-left as seen from the front.
**Collision:** one UCX box 100 x 100 x 2.5. **Mass 6 kg.** CCD on (2.5 thin). Bounding radius about 72: never goes through
a hole.
**Tris:** 700.
**In hand (call 8):** carried **edge-on at your right side**, like a surfboard: the plate's face parallel to the view
direction, its front edge 15 degrees right of the crosshair, so you see past it. Within 1.5 m of a `PlateSeat_Out` it turns
to face the hull (0.2 s), and in snap range (40 cm, 30 deg) it snaps flush.
**Grey:** slate (82) on the cream hull (235): 153 apart; the cream stencil and Hi-Vis handles (202) read on the slate.

### 6. The EVA station: suit locker and tether reels

> **Superseded (ship layout, 17 Dec 2026):** meshes kept; the layout changes. The suit locker stands on the cabin's port hull wall in bay 1,300; both reels move off the locker ends onto `SM_TetherReel_WallMount` plates on bulkhead A's cabin face, port of the door, under the viewing window (ShipLayout_Brief call 12 and section 13).

**`SM_SuitLocker`** (bay -700, port, floor-standing):
**Purpose:** two suits, found at a glance, and "a suit is missing" read from across the hold.
**Style:** a 60s department-store display cabinet: open front, two bays, each with a cream halo of the suit behind it.
**Pivot:** floor level on the wall face at the cabinet's centre (AF X +210), +X toward the nose (AF +X), +Y out into the hold,
+Z up (the wall frame).

| Part | Build (cm, locker frame) | Swatch |
| --- | --- | --- |
| Cabinet | 110 W (X -55 to +55) x 45 D (Y 0 to 45) x 135 H, corner r 8 on the front edges, bevel 2; open front; a centre divider 3 thick | `WalnutVeneer` sides and top (the 60s cabinet), `PanelSlate` back and divider |
| Halos | On the back of each bay, 1 mm proud: a filled `HullCream` silhouette of the helmet above the backpack in their home pose, 1.2 cm bigger (the F5 halo rule) | `HullCream` |
| Bay numbers | **1** (aft bay) and **2** (fore bay), Ink, cap 14, on cream discs r 9 at the top of each bay's back | `HullCream`, `Ink` |
| Pull bars | One per bay, a horizontal bar r 2.0 x 30 across the bay's front at Z 70 (the Use target) | `HiVisYellow` |
| Header | On the top's front edge, a `HullCream` plate 100 x 14: **SPACE SUITS** (Ink, cap 6) / **ONE SIZE FITS ALL ALIENS.\*** (Ink, cap 1.4) | as stated |
| Small print | On the right side panel, bottom: **\*MOST** (Ink, cap 1.0) | `Ink` |
| Porthole card | A taped `HullCream` card 22 x 9 on the top, against the wall, two `Regolith` tabs: **WINDOW BEHIND LOCKER.** / **VIEW AVAILABLE ON REQUEST.** (Ink, cap 1.2) | as stated |
| Reel mounts | A slate bracket plate 30 x 30 on each end face (X +-55), centred Z 90, for the reels | `PanelSlate` |
| Line conduits | From each reel's line exit, a chrome tube r 1.5 along the cabinet top to the aft end, into the wall at AF X +130, Z 160 (it continues inside the room as the slate conduit, section 1) | `ChromeTrim` |

**`SM_SuitLocker_Suit`:** what hangs in a bay while the suit is home: the helmet on a chrome hook above the backpack, both
in their home pose (the real `SM_Suit_Helmet` and `SM_Suit_Backpack` geometry merged, glass included). Pivot at the bay's
`Home_Suit_n` socket. Shown while the suit is in the locker, hidden while worn. 3,000 tris (merged parts).
**Sockets:** `Home_Suit_1`, `Home_Suit_2` (each bay's back centre, +Y out); `UsePoint_1`, `_2` (the pull bars); `Reel_Aft`,
`Reel_Fore` (the reel mounts' centres, +X along the reel axle, pointing away from the cabinet).
**Collision:** one UCX box round the cabinet. **Tris:** 2,500.
**Grey:** the walnut cabinet (98) on the cream wall (235); in each bay the cream halo against the slate back (82) shows
"present" (the suit covers it: an outline) or "missing" (a full cream shape) from 6 m.

**The tether reels** (one per end of the locker, identical, mirrored by placement):
**Purpose:** let out and reel in a spacewalker. The crank is the "reel them in!" job; the dial says how far out they are.
**Pivot:** the axle centre at the mount face, **+X along the axle, away from the locker**, +Z up.

| Mesh | Build (cm) | Swatch | Moves |
| --- | --- | --- | --- |
| `SM_TetherReel_Body` | Two `ChromeTrim` flanges r 22 x 1.5 at X 2 and X 22; a slate axle housing; a slate dial plate on the top of the frame tilted 30 deg toward the user; the line exit (a chrome fairlead ring r 3) at the top back; stencil **REEL 1** or **REEL 2**: two meshes are not needed, the number is a separate `SM_TetherReel_Number_1` / `_2` plate (Ink on cream, cap 4, 30 tris each) | `ChromeTrim`, `PanelSlate` | - |
| `SM_TetherReel_Drum` | Wound line r 17 x 18 between the flanges: the tether's orange-and-cream twist (section 7) shown as 6 alternating bands; an Ink hub r 5 | `ShuttleOrange`, `HullCream`, `Ink` | Spins about +X: one turn per 107 cm of line (2 pi x 17) |
| `SM_TetherReel_Crank` | A slate arm 22 long from the hub, a knob r 2.5 x 9 at its end, 1.5x | arm `PanelSlate`, knob `HiVisYellow` | Spins about +X while cranked (1 turn per 0.7 s) |
| `SM_TetherReel_Lever` | The LOCK lever on the body's front: a slate arm 16 long, a ball grip r 3, pivoting about its base; up (+40 deg) = FREE, down (-40 deg) = LOCK; the plate behind it reads **FREE** at the top and **LOCK** at the bottom (Ink on cream, cap 2), so the lever points at the word | grip `HiVisYellow`, arm `PanelSlate` | Two positions, 0.15 s throw |
| `SM_TetherReel_Needle` | A tapered Ink needle 4.5 long with a chrome hub, on the dial | `Ink` | `angle = 135 - 270 x (1 - line out / 2,500 cm)`: green at home, red at the end |

**Dial face** (part of the body, face r 6, bezel r 7.5, 1.5x): `HullCream` face, `GoGreen` band at 0-20 % line out (Ink dot:
"they are home"), `HazardRed` band at 88-100 % (Ink triangle: "end of the line"), five Ink ticks, **LINE** (Ink, cap 1.2) under
the hub. Red and green only (the dial rule).
**Sockets (body):** `Needle` (dial hub, +Z out of the face, +X = 12 o'clock); `Crank` (the hub, +X along the axle); `Lever`
(the lever pivot); `LineExit` (the fairlead, +X along the line's way out); `UsePoint_Crank` (the knob at rest);
`UsePoint_Lever`.
**Collision:** one UCX box round the flanges. **Tris:** body 900, drum 300, crank 200, lever 150, needle 30.
**Grey:** the Hi-Vis knob and lever ball on slate; the orange-and-cream drum (145 / 235) turning is the read that "line is
going out".
**In game:** standing at the locker, each reel's dial reads at 1.5 m; the lever's FREE / LOCK reads from the crank position;
the drum is seen turning when the line pays out.

### 7. D-ring, tether and hook: `SM_Airlock_DRing`, `SM_Tether_Segment`, `SM_Tether_Hook`

> **Superseded (ship layout, 17 Dec 2026):** meshes kept; the two D-rings go on the rear door's jambs inside, port and starboard, at Z 135 (ShipLayout_Brief "L2 art").

**`SM_Airlock_DRing`** (two on the fore wall by the hatch, AF (125, -250, 135) and (125, -250, 100), each facing into the
room): pivot at the base plate's centre on the wall, +X out of the wall, +Z up. A `ChromeTrim` base plate r 8 x 1.5 with
four screws; a gland (chrome ring r 3) above it where the line comes out of the wall; a **`HiVisYellow` D-ring** (rod r 1.6,
14 wide, 12 tall, 1.5x) hinged to the plate, hanging down; a number disc r 3.5 (**1** or **2**, Ink on cream) beside it;
over both a `HullCream` card 30 x 9: **CLIP ON** (Ink, cap 3.5) / **THE TETHER IS NOT OPTIONAL.** (Ink, cap 1.0). One
mesh, the number a separate `SM_TetherReel_Number_*` plate (reused). Sockets `Ring` (the D's bottom bar: the hook goes
here), `UsePoint`. No collision. 250 tris.

**`SM_Tether_Segment`:** one metre along +X, pivot at the start (the `SM_Fuel_HoseSegment` convention, drawn by the tether
component with `EHoseMeshAxis::X`). A 10-sided cylinder r 2.0 (1.5x of a real line, so it reads at 15 m) with a **two-tone
barber-pole twist**: two spiral stripes, `ShuttleOrange` and `HullCream`, one full twist per 25 cm. The orange reads on the
cream hull, the cream on space. 80 tris.
**`SM_Tether_Hook`:** the line's end on the suit side and on the D-ring side when clipped: a `ChromeTrim` snap hook
(carabiner) 12 long, gate `Ink`, a short orange-cream boot where it meets the line. Pivot at the hook's eye (where the line
attaches), +X along the hook. Shown at the D-ring's `Ring` while clipped, and at the backpack's `TetherPoint`. 150 tris.
**The cable (physics-netcode):** cosmetic, never collides, drawn from the D-ring's `Ring` to the backpack's
`TetherPoint`; sag with the slack (the hose rule). Inside the room the visible line comes out of the gland; the reel side is
the drum.
**Grey:** the twist reads as a dashed line on both backgrounds; from the windshield at 15 m it is about 2 px wide: the
suit, not the line, is what the pilot finds.

### 8. The suit (attach parts) and what the wearer sees

**Purpose:** a crew member in a suit reads as "the one going outside" across the hold and as a person (round, friendly)
against the stars. Each part attaches to the crew mannequin (`SKM_Manny_Simple` / `SKM_Quinn_Simple`, the placeholder
crew body) at a socket that editor-operator adds (the `HatSocket` method of `Docs/Art/PassengerBoarding_Brief.md`).
**Style (ArtStyle "The crew suit", refs 08 and 09):** an egg-shaped bubble helmet with radio ear discs, a twin-tank
backpack, a chest control box, a utility belt. Hull Cream hard parts, Shuttle Orange stripes, chrome trim, the uniform
underneath.
**Suit identity:** suits are numbered **1** and **2** (big stencils). Player colours are not defined yet (ArtStyle open
question 17); each part has a `PlayerStripe` material-free band built in `CabinTeal` that becomes the player's colour
when that is decided.
> **Superseded (player colours, 17 Dec 2026):** Jake decided per-player suit colours; section 22 says which parts take the
> colour, the swatches and the material instances. The 1 / 2 stencils stay.

| Mesh | Socket on the mannequin (bone) | Build (cm, part frame: +X forward, +Z up) | Swatch | Tris |
| --- | --- | --- | --- | --- |
| `SM_Suit_Helmet` | `HelmetSocket` (`head`) | An egg bubble 40 W x 46 H x 42 D (24 x 12 segments), centred on the head, on material slot 1 (`M_Windshield_Glass`: body opacity 0, glint strips at 0.30 by vertex alpha: two curved strips upper left). A neck ring r 21 x 6 at the bubble's base. Two ear discs r 7 x 3 on the sides, each with a `ChromeTrim` rim and a short antenna stub r 0.6 x 8. A slim crest ridge 3 wide over the top. **1** / **2** on both ear discs (Ink, cap 5) | glass; ring and discs `HullCream`; rims `ChromeTrim`; crest `CabinTeal` (the player stripe) | 1,800 |
| `SM_Suit_Backpack` | `BackpackSocket` (`spine_05`, on the back) | Two tanks r 9 x 48 side by side (16 segments, domed ends) on a back frame 38 W x 52 H x 8; between the tanks at the bottom a jet block 20 x 8 x 10 with four nozzles (cones r 2.5 to 1.5, chrome) pointing back and down at its corners; a **Hi-Vis rescue handle** across the top (bar r 2.0 x 22 on two posts 5 proud: "grab this person"); a big **1** / **2** stencil on the frame between the tank tops (Ink, cap 14); an orange band r 9.2 x 4 round each tank's middle | tanks `HullCream`, frame `PanelSlate`, bands `ShuttleOrange`, nozzles `ChromeTrim`, handle `HiVisYellow`; the frame's side edge `CabinTeal` (stripe) | 1,500 |
| `SM_Suit_Beacon_Off` / `_On` | backpack socket `Beacon` (top centre, between the handle posts) | A triangular prism lens, side 7, 5 deep, pointing up (the danger shape from every side), on a slate base | `_Off` `Ink` (it blinks: a dead bulb); `_On` `HazardRed_Glow` on `MI_Palette_Lamp` | 60 each |
| `SM_Suit_ChestBox` | `ChestSocket` (`spine_05`, front) | A box 24 W x 16 H x 9 D, bevel 2, tilted 20 deg so its top faces up (the wearer would read it); two big chrome knobs r 2.5; a gauge r 3 (Could, cosmetic); the lamp seat at its top centre | `HullCream`, `ChromeTrim`, `CabinTeal` edge (stripe) | 600 |
| `SM_Suit_ChestLamp_Off` / `_On` | chest box socket `Lamp` | A round lens r 3.5 in a chrome bezel r 4.5 | `_Off` `PanelSlate`; `_On` `Starlight_Glow` on `MI_Palette_Lamp` | 60 each |
| `SM_Suit_Belt` | `BeltSocket` (`pelvis`) | A band 6 tall round the waist (r 19 front-to-back 17, 16 segments), a chrome buckle 8 x 6 with a G badge r 2.2, three `ChromeTrim` clip loops (r 2 rings) at left hip, right hip and the back | `CabinTeal` (the ArtStyle trim colour), `ChromeTrim` | 700 |

**Sockets on the parts:** backpack `TetherPoint` (between the tanks at the top, +X backward: the tether hook), `Beacon`,
`Puff` (the jet block centre, +X backward: `NS_SuitPuff`'s origin), `Grab` (the rescue handle); chest box `Lamp` (+X out);
belt `Clip_L`, `Clip_R`, `Clip_Back` (the lanyard ends, +X down).
**Collision:** none on any part (the character capsule is the body). The helmet must not clip the mannequin head at any
template animation: check Manny and Quinn; scale the parts 0.95 on Quinn if needed and say so.
**Owner view:** the wearer never sees their own parts (owner-no-see on all suit meshes, gameplay-coder). The helmet's
presence is the frame overlay below.
**Lamps (gameplay-coder):** chest lamp `_On` steady whenever suited (inside and out: it is a light, not a signal); beacon
`_Off`, and **1 Hz (0.7 s on / 0.3 s off) while the wearer is adrift**, in step with the console's ADRIFT lamp.
**Grey:** the cream helmet ring, tanks and box (235) on the orange uniform (145) and on space (24): the suited figure is the
lightest shape outside the hull; against the cream hull the orange body and slate frame read. The red beacon (95) lit on
Ink: the 1 Hz flip, not its value, is the read (the "red blinks go off to Ink" rule).
**Silhouette test:** a suited crew member side-on, front and back as solid Ink on cream: the egg helmet with ear discs, the
twin tanks and the handle all read; a passenger in a bubble helmet (stage 11) has no tanks, so the two never read alike.

**`T_UI_HelmetFrame`** (Pillow, 1920 x 1080 RGBA, UserInterface2D, shown full-screen to the wearer while suited; the
plan's "vignette with rivets, not a hard mask"). **Superseded by "Helmet view v3" at the end of this brief: no rivets,
no cream band, no ear discs.**
- The helmet's neck ring along the bottom: a `HullCream` arc rising to 9 % of the height at the corners and 3 % at the
  middle, a 6 px `Ink` inner edge, eight `ChromeTrim` rivets (r 9 px with a 3 px Ink rim) spaced along it.
- The ear discs: a `HullCream` half-disc on each side edge at mid-height, 4 % of the width deep, `ChromeTrim` rim.
- Two `Starlight` glint strips at 25 % alpha in the upper left, curved like the helmet's glints (the glass says hello).
- A flat `Ink` band 1.5 % wide round the outer edge with rounded inner corners (r 120 px): the dark rim, flat, no gradient
  (the clean-image rule).
- The middle 80 % of the width and 82 % of the height stays empty. Nothing over the crosshair, the wrist strip or the use
  prompt.

**The wrist strip** (gameplay-coder draws it; the look): a panel bottom-left while suited (left edge 0.015 x width, bottom
0.97 x height, like the pilot panel, which is not shown at the same time; hidden while seated). A `ChromeTrim` 4 px frame
round an `Ink` strip 0.24 x width wide, 0.075 x height tall, corner r 10 px:
- **TETHER** (Starlight caps) and a bar: `HullCream` fill on `PanelSlate` for line out; the last 12 % of the bar is a
  `HazardRed` band with an Ink triangle (the reel dial's red end); the numbers `12/25 m` in Starlight.
- **LOCK** tag: a `HullCream` chip with Ink **LOCKED** when the reel is locked; absent when free.
- **PUFF** and six round pips: `Starlight` filled, `PanelSlate` empty (circles: a count, not a signal).
- **Adrift (F6c):** the TETHER section becomes **BEACON 0:41** in Starlight beside a `HazardRed` triangle chip with an Ink "!",
  the chip blinking 1 Hz with the suit beacon.
- **UNCLIPPING...** / **CLIPPING...** replace TETHER during those holds, with a `HullCream` progress bar.
- Font: the UI placeholder (ArtStyle open question 1). No other colours.

### 9. Grab rails: `SM_GrabRail_*`

> **Superseded (ship layout, 17 Dec 2026):** the pieces and the Review 1 frame and grey rules stand. The network table and the 22 m reach rule are replaced by ShipLayout_Brief section 12: the network starts at the rear door, and every job is within 27 m of rail path from a D-ring (tether 30 m). The arc helper's centre moves to Z 150.

**Purpose:** the safe way round the outside. Found against the stars and the hull mid-chaos, in grey.
**Style:** chunky playground-yellow rails standing off the hull on slate posts, each on a dark slate track, with teal bands
(call 4).
**Pivot and frame (all pieces):** on the hull surface under the rail axis, **+X along the rail, +Z out of the hull**, +Y
across.

| Mesh | Build (cm) | Tris |
| --- | --- | --- |
| `SM_GrabRail_Straight` | Tube r 2.5 (**8 sides**, smooth; was 12, Review 1) from X 0 to 100 at Z 12.5 (10 cm of hand clearance); `CabinTeal` bands 6 wide centred at **X 12.5, 37.5, 62.5 and 87.5** (every 25 cm across joins; was 50, Review 1); **one standoff at X 0** (every 100 cm; was 50); the slate track strip **16 wide** (was 10) x 0.5 under the whole length, 2 mm proud of the hull | 320 |
| `SM_GrabRail_Tube` | The same tube, bands and track, no standoffs: the spline-mesh piece `AGrabRail` bends along its spline | 140 |
| `SM_GrabRail_Standoff` | A `PanelSlate` post r 1.5, from the track to the tube's underside (Z 0.5 to 10), on a `ChromeTrim` foot disc r 4 x 0.8; a slate saddle round the tube | 90 |
| `SM_GrabRail_Corner90` | A 90 deg turn **in the hull plane** (flat areas: wings, the aft face, the blister), bend radius 25 at the tube axis, one standoff at the bend's middle; track follows | 420 |
| `SM_GrabRail_TJunction` | A straight 60 long with a branch 30 long at its middle, joined by a `ChromeTrim` ball r 4.5 (the junction read: "choose here"); standoffs under the ball | 450 |
| `SM_GrabRail_EndHoop` | The end of a spur: the tube bends up and back into a closed hoop r 12 standing off the hull, with a slate end plate 10 x 6 on the track reading **END** (`HullCream`, cap 3) | 300 |

Swatches: tube `HiVisYellow` (use this), bands `CabinTeal`, standoffs and track `PanelSlate`, feet and junction balls
`ChromeTrim`.
**Collision:** none on the meshes. The hull's collision covers bumps; physics-netcode grabs against the spline, not the
mesh.
**Spline use (physics-netcode / editor-operator):** `AGrabRail` draws curved runs (the rings, the hoop, any run round the
hull's arc) with `SM_GrabRail_Tube` as spline meshes, places `SM_GrabRail_Standoff` every 100 cm along the spline (Review 1; was 50), and puts
`_TJunction`, `_Corner90` and `_EndHoop` at junctions and ends. Straight runs may use `_Straight`. The spline sits 12.5 cm off
the hull so the track lies on it.

**The rail network (proposal for editor-operator, HF; lengths are rail path from the D-ring; the 22 m rule):**

| Run | Where (HF) | Serves | Path from the D-ring |
| --- | --- | --- | --- |
| Hatch rail | From the hatch's `RailStart`, over the ring's top and forward along the blister's outboard face to its fore edge (X 230), then onto the port flank | The way out | 0-2.5 m |
| Port flank | On the outer arc at Z 250 (just above the zone plates, which end at Z 240), X 240 to 1,190 (the blister covers the flank aft of X 230) | Hold plate (X 300), CabinPort plate (X 700) | 3.1 m (Hold), 7.1 m (CabinPort) |
| Cross-over hoop | Over the top at X 250, from the port flank to the starboard flank (122 deg of the hull's arc) with a `_TJunction` at the crown | Gets to starboard | 2.5 to 7.4 m |
| Starboard flank | Z 250, X 10 to 1,190 | CabinStarboard plate (X 700) | 12 m |
| Spine | Along the crown (Y 0), X 10 to 1,050 (the mast), branching off the hoop's crown junction | Antenna mast (X 1,050) | 13 m |
| Nose ring | Round the hull's section at X 1,190, just aft of the windshield frame, joining both flanks | The nose | 12 m (port side) to 19.5 m (far side) |
| Windshield sill | Across the nose cone's top, 25 cm under the glass's bottom edge (hidden from `PilotEye` by the frame), from the nose ring's port side to its starboard side | Junk on the glass, the windshield plate | 13-15 m |
| Pod spurs | From each flank at X 750, down the hull's side to the wing root and out along the wing's top to an `_EndHoop` 40 cm short of the pod | Thruster pods | 12 m (port), 17 m (starboard) |
| Nozzle spur | From the spine's aft end down the aft face to an `_EndHoop` beside the nozzle | Nozzle | 8 m |
| Engine bay spur | From the starboard flank's aft end down the aft face's starboard corner to an `_EndHoop` beside the engine bay plate | EngineBay plate | 11 m |

Rules: every outside job point within 60 cm of a rail (DamageZones section 9, rule 6) and within 1.5 m of where you hang;
no rail crosses a `PlateSeat_Out` square (100 x 100) or the glass; no rail in front of a porthole (the flank rails are 1.15 m
above the porthole line). The furthest job (the nose ring's far side) is about 19.5 m: under 22 m. editor-operator measures
the real lengths in the level and reports them.
**Grey:** the rail (202) on its track (82): 120 apart, a yellow line on a dark underline on the cream hull; against space the
rail alone reads (202 against 24).
**In game:** from the open hatch, the hatch rail and the port flank rail are found in grey within 2 s; from the nose ring,
the flank rails lead the eye home; at a junction the chrome ball is seen.

### 10. The exterior hull (built here: the rails, the jobs and the porthole views need it)

> **Superseded (ship layout, 17 Dec 2026):** replaced by ShipLayout_Brief section 11, except `SM_ShipExt_Fin` (placed 10 cm higher), `SM_Antenna_Dish`, the cable and the outer zone plates (re-placed at the new bays, Z 200). `SM_ShipExt_AntennaMast` keeps its geometry, pivot rebuilt at its base, at HF (450, 0, 370). `_Nose`, `_AirlockBlister` and `_Nozzle` retire; `_Hull`, `_Wing` and the thruster pods are rebuilt.

**Purpose:** the shuttle the crew climbs on. It must match the inside (same bays, same zones; DamageZones section 9) and the
Hull Status Board's drawing (thrusters on the wingtips, the antenna on the spine forward of the cabin, the engine at the
tail).
**Style (ArtStyle "The shuttle, from the board"):** a winged 60s shuttle: a cream fuselage with a bulbous nose, delta
wings with pods on the tips, a big swept tail fin, a row of round chrome portholes, an orange livery stripe, stencilled
fleet numbers. Smooth bevels everywhere; facets only on damage.
**Pivot:** HF origin for every `SM_ShipExt_*` piece (they all line up at one actor, `ShipExt`, at world (0, -400, 35)).

| Mesh | Build (cm, HF) | Swatch | Tris |
| --- | --- | --- | --- |
| `SM_ShipExt_Hull` | The fuselage round the tunnel, 20 out from the interior: sides Y +-220 straight from Z -20 (a belly with a 30 cm chine radius) to Z 140, the arc r 220 round (0, 140) to the crown at Z 360; from the tail lip (X -10) to X 1,190. The aft face: a flat bulkhead with the cargo door opening (180 x 230, as `SM_Hold_Bulkhead`) and a slate frame. Porthole rings at every bay (X 300 to 1,100, Z 110, both sides; none at X 100 port, under the blister): chrome ring r 30 round a glass disc on the glass slot where the inside porthole is see-through, else a `DeepSpaceGlass` disc. Panel seams: thin Ink lines (0.6 wide, 2 mm proud) at every rib (X 0, 200, ...), the hull's "plates" | `HullCream`; seams `Ink`; rings `ChromeTrim` | 6,000 |
| Livery | Baked in the hull: a `ShuttleOrange` stripe Z 175 to 205 on both flanks from X 0 to 1,190, sweeping up into the fin; it crosses every outer zone plate (the joke, call 10); the plain-text placeholder **GOPHER SPACELINES** (Ink, cap 22) on each flank at X 850-1,150, Z 225 (the script wordmark is not designed yet); fleet number **GS-112** (Ink, cap 30) on each side of the nose | as stated | in the hull |
| `SM_ShipExt_Nose` | (As built: a flat cab face with a chin bullet, rounded per Review 1, fix 4.) The bullet nose round and under the windshield: it starts at X 1,190 and closes to a rounded tip at about X 1,500, Z 120; the windshield's frame (F1 `FD_NoseBulkhead`, socket `Glass`) sits in its upper slope. **No part of it may cover the glass from `PilotEye`** (pipeline-artist reads the frame from the F1 build and checks the 90 deg view). A chrome trim ring at X 1,190 | `HullCream`, `ChromeTrim` | 1,500 |
| `SM_ShipExt_Wing` (one mesh, mirrored by scale -1 in Y for starboard; check normals) | Delta wing: root along the belly chine from X 300 to 900 at Z 20-40; leading edge swept back to the tip chord X 650-800 at Y -430; 20 thick at the root, 8 at the tip; flat top. Roots below the porthole line (DamageZones section 9 rule 5): from a cabin porthole you look down at the wing and its pod. **NO STEP** stencils (Ink, cap 6) near the tip | `HullCream`, a `ShuttleOrange` leading-edge band 15 wide | 600 |
| `SM_ShipExt_Fin` | A swept fin on the crown from X 0 to 400 at the root to a 120-long tip chord at Z 580; 14 thick, bevel 3. G badge r 40 on both sides (badge helper), **GS-112** under it (Ink, cap 18) | `HullCream`, livery stripe sweeping up the leading edge | 800 |
| `SM_ShipExt_AirlockBlister` | The airlock's outside: a rounded box over the room, HF X -10 to 230, Y -220 to -490, Z -20 to 265, corner radius 35; a seam of 24 `ChromeTrim` rivet heads r 1.5 where it meets the hull (bolted on, call 1); the hatch cut (the frame's outside ring sits in it) | `HullCream`, `ChromeTrim` | 1,500 |
| `SM_ShipExt_Nozzle` | One engine bell on the aft face above the cargo door: a slate collar r 30 on the face at (X 0, Y 0, Z 305), the bell 70 long to X -70, mouth r 50 (16 segments, flared), chrome outside, `Ink` inside the throat. Sockets `Dent` (on the bell's top, +Z out), `Smoke` (the mouth, +X aft), `JobPoint` | `ChromeTrim`, `PanelSlate`, `Ink` | 1,200 |
| `SM_ShipExt_AntennaMast` | On the spine at X 1,050 (forward of the cabin, over the flight deck): a slate base flange r 18 on the crown, a chrome pole r 5 x 100, a chrome cup r 9 x 12 on top with a `ShuttleOrange` key notch 3 wide on its fore side. Socket `DishSeat` (the cup's floor centre, +Z up), `CablePoint` (the cup's side), `JobPoint` | `PanelSlate`, `ChromeTrim`, key `ShuttleOrange` | 400 |
| `SM_ZoneOut_Plate_Intact` | The outer zone plate: an access plate 120 (along the ship) x 100, 1.5 proud of the hull on the outer arc, corner r 6, a 1 cm Ink seam round it and 8 chrome screws; its piece of the orange stripe baked across it at Z 175-205. One mesh for every wall zone (Cabin port and starboard, Hold) and the engine bay (flat on the aft face; the arc curvature over 100 cm is under 6 cm: the plate is built flat on the chord, like the inside panels) | `HullCream`, `ShuttleOrange`, `Ink`, `ChromeTrim` | 300 |

**Outer zone plate placement (HF, centred on the inside panel's `Hole` X, +-10 cm, DamageZones section 9 rule 1):**
CabinPort (700, port, Z 190 on the arc), CabinStarboard (700, starboard), Hold (300, port: its aft edge at X 240 is 10 cm
fore of the blister), EngineBay (the aft face, Y +150, Z 120, starboard of the door: the inside panel is at world (+150,
-415)). Pivot of each plate: its centre on the hull surface, **+Z out of the hull, +X along the ship**. Sockets on every
outer plate: `PlateSeat_Out` (the plate's centre, +Z out: where the hull plate's pivot goes, turned 0 deg), `Hole_Out` (the
50 x 30 hole's centre, +Z out), `JobPoint` (= `PlateSeat_Out`). gameplay-coder's `OuterJob` scene component sits there.

**Thruster pods (F3 made only the board lamps; built here):** `SM_ThrusterPod_Root` and `SM_ThrusterPod_Tip`, both pivoted
at the pylon's root on the wingtip (HF X 725, Y +-430, Z 40), +X forward, +Z up.
- `_Root`: the lower half of the pylon, a slate streamlined strut 16 long x 30 chord x 6 thick, up from the wingtip.
  Socket `Kink` at its top (Z 16). 400 tris.
- `_Tip`: the upper pylon (16 long) and the pod: a bullet capsule 110 long x r 22 along X, centre at (X 25, Z 54): a
  chrome intake ring r 18 at the nose, a `ShuttleOrange` nose cone, a `HullCream` body, a chrome nozzle ring r 16 at the
  back with an `Ink` mouth. The pod carries a big **P** (port) or **S** (starboard) stencil as a separate plate `SM_ThrusterPod_Letter_P` / `_S` (Ink on cream, cap 14, 40 tris), so one pod mesh serves both. Its pivot is
  the `Kink` socket (it turns there). Sockets `Dent` (the pod's top, +Z out), `Smoke` (the nozzle mouth, +X aft), `JobPoint`
  (the pod's inboard side at mid-length, facing the spur), `Splint` (the kink, +X along the pylon). 1,200 tris.
- **Intact:** `_Tip` at 0 deg on `Kink`.
**Antenna dish:** `SM_Antenna_Dish` and `SM_Antenna_CableSegment` are built in F6a (the intact ship shows them); their job is
in section 18.
**Collision (physics-netcode; the spacewalker bumps the hull):** `SM_ShipExt_Hull`: convex pieces (the body in four along X
by its arc, the aft face); nose: one convex hull; wings: one convex hull each; fin: one box; blister: one rounded box hull;
pods: one capsule hull on `_Tip`, one box on `_Root`; mast: a box; nozzle: a convex hull. The rails have none. Hazard rocks
still use the F4 capsule (r 3.2 m): the pods (4.3 m off the axis) and the blister (4.9 m) stick out of it; physics-netcode
widens or adds pod spheres when the hull lands (see "Clashes").
**Grey and exposure:** the cream hull (235) sunlit, shade at or above 110; the orange stripe (145) and the slate tracks (82)
are the hull's dark lines; the portholes (chrome rings on dark discs) a row of rings. The ship from outside reads "cream body,
orange stripe, yellow rails".
**In game:** the exterior seen from a cabin porthole (the wing and pod below), from the hatch, from the nose ring and from 20
m out (adrift): the blister's striped ring, the fin and the rails read in grey. The board's drawing still matches the layout
(engine at the tail, pods on the tips, mast forward on the spine): no board change needed.

### 11. The CREW OUTSIDE bar: `SM_FlightDeck_CrewBar` and its lenses

> **Superseded (ship layout, 17 Dec 2026):** mesh kept; the console socket `CrewBar` moves to deck (-8, -20, 105.4) on the widened console (ShipLayout_Brief section 8).

**Purpose:** the pilot always knows someone is outside (steady blue), and knows at once when someone is adrift (red, 1 Hz,
buzzer).
**Mount:** a new console socket **`CrewBar`** at deck **(-8, +27, 106)**: the threat bar's mirror on the glare shield, 27 cm
left of the centre line. It hides at most the bottom 3 degrees of the windshield, left of centre (pipeline-artist checks the
sightline in the `PilotEye` render, as for the threat bar).
**Housing:** the threat bar's profile (bottom 6 deep, face leaning back 40 deg, 6.4 tall), extruded **18 cm** along Y;
`PanelSlate`, a 0.7 cm `ChromeTrim` bezel, an `Ink` face 16 W x 7 H. Pivot at the front bottom edge's centre, deck axes. One
UCX box. 300 tris.

| Socket | (u, v) on the face | Lens | Look |
| --- | --- | --- | --- |
| `Lamp_CrewOutside` | (-3.5, 0) | `SM_FlightDeck_CrewLamp_*`: a diamond (square on its point) side 5, 1.2 thick, bevel 0.3, with an Ink suited-figure icon (egg helmet, round body, 2.6 tall) 2 mm proud | `_Off` lens `PanelSlate`, icon `HullCream`; `_On` lens **`SignalBlue_Glow` on `MI_Palette_Lamp`**, icon `Ink` |
| `Lamp_Adrift` | (+4.5, 0) | `SM_FlightDeck_AdriftLamp_*`: rounded triangle side 6, with an Ink **"!"**, as the COLLISION lamp | `_Off` `Ink` (it blinks); `_On` `HazardRed_Glow` on `MI_Palette_Lamp`, "!" `Ink` |
| Legends | under each lens, v -2.8 | **CREW OUT** and **ADRIFT** | `HullCream`, cap 1.0, on the Ink face |

100 tris per lens.
**Logic (gameplay-coder):** CREW OUT steady on while anyone is past the hatch (`OutsideTethered` or `Adrift`); ADRIFT 1 Hz
(0.7 / 0.3 s) while anyone is adrift, with `SFX_AdriftBuzzer` in step; both off when the console is unpowered. The pilot
panel line "2 crew outside" stays as specified.
**Lamp test:** `SignalBlue_Glow` on `MI_Palette_Lamp` lit: B highest, R under 120, not white. If it reads pale cyan (the
GoGreen trouble of F3 round 2), append a cell **`SignalBlue_Lamp`** (`#2F6FE0`, satin, emissive) as cell 27 and use it on this
lens only; report both readings. Steady CREW OUT beside blinking ADRIFT: told apart in grey by blink and shape within 2 s.
**HUD:** no HUD panel may cover the crew bar from the seated view (added to ArtStyle "HUD placement for the seated pilot").

### 12. F6a effects

**`NS_SuitPuff`** (one shot at the backpack's `Puff` socket on every suit puff and push-off; `User.Direction` = the gas
direction, the opposite of the puff; no gravity):
- `Gas`: 5 `SM_FX_Puff_Light` and 3 `SM_FX_Puff` (slate, for the cream hull), 180-260 cm/s along `User.Direction` in a 25 deg
  cone, drag 3, scale 0.2 to 0.9 over 0.35 s then to 0 over 0.15 s, spin 120 deg/s. Max 8.
- `Lines`: 2 `SM_FX_Streak` and 2 `SM_FX_Streak_Ink` (two-tone), 400 cm/s, life 0.15 s, velocity-aligned. Max 4.
- Push-off: the same at x1.5 count. Cap 12. Seen in third person; the wearer sees nothing (it is behind them).

**`NS_CycleHiss`** (at `Vent_1` and `Vent_2` while cycling; `User.Mode` 1 = air going out, 2 = air coming in):
- Mode 1: `Streaks` two-tone, 8 per s each, born on a shell r 60-140 round the vent, flying **into** it at 200 cm/s (the
  F3 `NS_Hiss` look), killed within 10 cm. Mode 2: puffs out: 6 `SM_FX_Puff_Light` per s out of the vent at 120 cm/s, scale
  0.3 to 1.2 to 0 over 0.8 s, plus the streaks flying outward. Max 12 a vent.
- **Hatch burst** (one shot at the hatch's `HatchPlane` when it opens): 10 `SM_FX_Puff_Light` and 12 tiny `SM_FX_Spark`
  (Starlight, Ink-backed, scale 0.4: the last of the air freezing) thrown out along +X at 150-300 cm/s, no gravity, life
  1.2 s. Cap 22. The room's air leaving, seen from inside and outside.
- Frost: the porthole meshes (section 2), not particles.

## F6b

### 13. The outside tool board: `SM_Airlock_ToolBoard`

**Purpose:** where every outside job starts, and "who has the rivet gun?" at a glance. The F5 shadow board's sibling.
**Placement:** the fore wall above the plate rack, AF X +125, Y -35 to -155, Z 125-205, facing into the room.
**Pivot:** the board's bottom centre on the wall, +X out of the wall, +Z up.

| Part | Build (cm, board frame) | Swatch |
| --- | --- | --- |
| Board | 120 W x 80 H x 3, corner r 6, bevel 1, 1 off the wall; a 1.5 chrome edge strip | `PanelSlate`, `ChromeTrim` |
| Header | Above it on the wall, 90 x 14: **OUTSIDE TOOLS** (Ink, cap 6) / **HOLD ON TO TOOLS. AND SHIP.** (Ink, cap 1.5); G badge r 5 at the left | `HullCream`, `Ink`, badge |
| Halos | Filled `HullCream` silhouettes 1.2 cm larger than each tool in its home pose, 1 mm proud: mallet, rivet gun, scraper, pry bar, wrench | `HullCream` |
| Hooks | `ChromeTrim` J-hooks and pegs (r 0.8-1.0) under each tool's grip and head | `ChromeTrim` |
| Lanyard pegs | A chrome peg beside each tool where its coiled lanyard hangs when home | `ChromeTrim` |

Layout (as seen from the room, left to right): the scraper lying across the top (its long handle the full width), under it
the mallet (head up), the rivet gun, the pry bar (diagonal), the wrench. Pipeline-artist places the real tool meshes in the
build file and reads the sockets from them, so the halos and the sockets agree.
**Sockets:** `Home_Mallet`, `Home_RivetGun`, `Home_Scraper`, `Home_PryBar`, `Home_Wrench` (each tool's pivot in its home
pose). **Collision:** one UCX box round the board slab; every tool at home 1 cm clear of it. **Tris:** 2,000.
**Grey:** each tool reads by its cream halo on slate (235 against 82); an empty cream shape says which tool is outside.
**Wrench:** the plan lists a wrench on this board; this brief gives it a home and a halo (a second `SM_Tool_Wrench`). If
game-designer decides there is only one wrench on the ship, the halo stays empty with a taped card **WRENCH: SEE REPAIR
KIT** (open question in the report).

### 14. The outside tools and the lanyard

Each with a `Lanyard` socket. Masses are the plan's. Hold offsets are targets.

**`SM_Tool_Mallet` "The Persuader" (2 kg):** a giant carpenter's mallet. Pivot at the grip centre, **+X along the handle
toward the head**, +Z = the striking direction.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Handle | Rounded cylinder r 2.2 from X -22 to +24; the grip sleeve X -22 to -4 (1.5x) | `WalnutVeneer`; grip `HiVisYellow` |
| Head | A barrel r 7.5 x 22 long across the handle's end (along Z), centre X +30, 12 segments, bevel 1 | `WalnutVeneer` |
| Faces | Chrome caps r 7.5 x 2 on both ends of the head (the striking faces), bevel 0.5 | `ChromeTrim` |
| Brand | A burned-in label on the head (Ink, cap 1.6): **THE PERSUADER** | `Ink` |

Sockets `Grip`, `Face` (the +Z face centre, +Z out: where the clang starts), `Lanyard` (the handle's butt). Collision: two
UCX (handle box, head 12-sided hull). Bounding radius about 34. 600 tris.
**In hand:** handle up-right, head above the frame's bottom right; a swing brings the face to the crosshair.

**`SM_Tool_RivetGun` "Pop-Pop Riveteer" (3 kg, battery):** a 60s toy ray gun that rivets (call 7). Pivot at the grip
centre, **+X along the barrel**, +Z up.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Grip | Rounded r 2.6 x 14, tilted back 15 deg | `HiVisYellow` |
| Body | A teardrop 26 long (X -8 to +18), r 7 at its fattest, three fins round its back (8 long, swept) | `ShuttleOrange`; fins `ChromeTrim` |
| Barrel | A tube r 2.0 X +18 to +30 with three chrome rings r 3.2 stepped down, ending in a flared muzzle r 3.5 | `ChromeTrim` |
| Magazine | A tube r 2.5 x 16 along the body's top with six rivet heads showing in a slot (the rivets are the ammo) | `Ink` tube, `ChromeTrim` heads |
| Battery | A fat cylinder r 4 x 10 under the body, ahead of the grip, with a `HullCream` band reading **BATTERY NOT INCLUDED. THIS ONE WAS.** (Ink, cap 0.9) | `Ink`, `HullCream` |
| Trigger | Under the body | `Ink` |

Sockets `Grip`, `Muzzle` (+X out: the rivet's spark origin), `Lanyard` (under the grip's butt). Collision: two UCX (body
and battery hull, barrel box). Bounding radius about 22. 1,400 tris.
**In hand:** muzzle along the view, body at the bottom right; the muzzle about 8 degrees below and right of the crosshair.

**`SM_Tool_Scraper` (1 kg, long handle):** a 60s long-handled windshield squeegee. Pivot at the grip (the handle's back end),
**+X along the handle to the blade**, +Z = the blade's working face normal.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Grip | Sleeve r 2.2 x 16 at the back end (X -8 to +8) | `HiVisYellow` |
| Handle | Tube r 1.6 from X +8 to +95 | `ChromeTrim` |
| Head | A wedge 36 wide (Y) x 9 x 4 at X +95-104, bevel 1 | `CabinTeal` |
| Blade | A rubber blade 36 x 1.2 x 3 along the head's front edge | `Ink` |
| Label | On the head's back: **JUNK-B-GONE** (`HullCream`, cap 1.6) | `HullCream` |

Sockets `Grip`, `Blade` (the blade's middle, +Z out of the working face: the scrape contact), `Lanyard` (the grip's butt).
Collision: two UCX (handle box, head box). CCD on. Bounding radius about 55. 500 tris.
**In hand:** the handle runs from the bottom right toward the middle of the frame; the blade sits below the crosshair at full
reach, so you see what you scrape.

**`SM_Tool_PryBar` (3 kg):** a classic crowbar. Pivot at the grip, **+X toward the hooked claw end**, +Z = the claw's curl.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Shank | Hexagonal bar 3.2 across, X -35 to +30 | `Ink` |
| Grip | Sleeve 4.4 across, X -30 to -8 | `HiVisYellow` |
| Claw | The +X end curls through 150 deg (bend radius 7) into a split claw; the -X end is a flat chisel tip bent 15 deg | `Ink`; both tips `ChromeTrim` (the last 4 cm) |
| Tag | A `HullCream` tag 6 x 3.5 on a split ring at the chisel end: **PRY HERE** / **(NOT HERE)** (Ink, cap 0.9) | as stated |

Sockets `Grip`, `Claw` (the claw tip, +X along the pull), `Lanyard`. Collision: two UCX (shank box, claw hull). CCD on. 400 tris.
**In hand:** claw forward and down, the shank rising from the bottom right; the claw at the pod's edge below the crosshair.

**The wrench:** `SM_Tool_Wrench` as built in F5 (it has `Lanyard`).

**`SM_Tool_LanyardCoil`:** 10 cm along +X, pivot at the start, drawn by a short tether (60 cm, the hose rule) from the tool's
`Lanyard` to a belt clip: a coiled phone cord (call 12): a helix r 1.4 with 4 turns, wire r 0.4, `CabinTeal`, ends as plain
tube so segments join. Stretched by the tether, the coil opens up: good. 96 tris. A tool let go outside dangles on it and
bonks the hull (`SFX_LanyardBonk`).

**Silhouettes (solid Ink on cream, three views each):** mallet = T with a fat head; rivet gun = finned ray gun; scraper = a
long stick with a crossbar; pry bar = a hooked J; wrench = jaw and ring. No two alike from any side.
**Grey:** walnut (98) and teal (104) are close: the mallet and the scraper differ by silhouette (a T against a long stick);
orange (145), Ink (27) and chrome (208) are far apart. Every grip is Hi-Vis (202).

### 15. Riveting: seats, rivets and the decal set

**The rivet job (gameplay-coder / physics-netcode):** the hull plate snaps to the zone's `PlateSeat_Out` (pivot to socket,
0 deg). Each rivet (1.5 s with the gun) adds one `SM_ZoneOut_Rivet` at the plate's `Rivet_n`, with `NS_RivetSparks` at
the gun's `Muzzle` during the 1.5 s. Solo mode: after 2 s the mag pucks hold the plate (`SFX_MagClamps`), no other change.
**At 4 rivets (Fixed), on every machine:** `NS_RivetDone` at the plate centre, the prop hides, the zone shows `_Intact` plus
`SM_ZoneOut_RivetedPlate` at `PlateSeat_Out`. Only the Hi-Vis handles change (a riveted plate is not grabbable), under the
puff (the F5 welded-plate rule).

| Mesh | What | Pivot | Tris |
| --- | --- | --- | --- |
| `SM_ZoneOut_Rivet` | A domed head r 2.5 (1.5x) x 1.4 tall, 12 segments, `ChromeTrim` | Its base centre, +Z out | 40 |
| `SM_ZoneOut_RivetedPlate` | The hull plate from the **same function** (plate, holes, stencil, pucks) with no handles and the four rivets baked; plus an `Ink` stamp outline 16 x 5, turned -6 deg, lower right: **INSPECTED** (cap 2.4); plus a `GoGreen` done sticker r 6 with an Ink check mark at the lower-left corner (F3 round 2's inside sticker, for the same reason: Fixed reads at 6 m) | Its seat point (= the prop's pivot) | 650 |
| `SM_ZoneOut_BangedOut` | A dent that was hammered out (call 10): five flat, slightly irregular `StationPanel` facets 1 mm proud in a 40 x 28 patch round `Hole_Out` (the planished look, no depth), a `Regolith` chalk ring r 24 drawn round them (a hand-drawn loop, 1.2 wide, not quite closed) and a chalk **OK** and a tick (cap 6) beside it | `Hole_Out` | 200 |

The riveted plate covers the stripe where it crosses the zone (the slate plate interrupts the livery: the joke). The inside
shows `_Riveted` for a riveted zone (as F3, unchanged) and `_Intact` for a banged-out one (gameplay-coder: `FixedBy`).

### 16. The outer zone plate states: `SM_ZoneOut_Plate_*`

> **Superseded (ship layout, 17 Dec 2026):** meshes kept; the plates sit at the new bays (Hold port 1,100, CabinPort port 1,500, CabinStarboard starboard 1,700) at Z 200 (ShipLayout_Brief section 10).

All at the outer plate's pivot (section 10), siblings, show one. Hard-edged, flat-shaded damage; the shapes mirror the
inside panels (DamageZones section 9 rule 2).

| State | Mesh(es) | Build | Tris |
| --- | --- | --- | --- |
| Intact | `SM_ZoneOut_Plate_Intact` | section 10 | 300 |
| Dented | `SM_ZoneOut_Plate_Dented` + `SM_ZoneOut_DentCrater` | The plate with a 46 x 32 opening round `Hole_Out`; the crater fills it: a faceted bowl (rim flush with the plate, 6 cm deep at the middle, 10 facets in two rings), the inner 60 % bare `PanelSlate`, two 1 cm `Ink` creases across it, the stripe's piece broken at the bowl's edge. Crater pivot at the rim's centre on the plate surface, +Z out | 350 + 200 |
| Holed | `SM_ZoneOut_Plate_Holed` | The F3 jagged 50 x 30 outline (the inside's, mirrored), seven petals bent **into** the hull (cream outside, slate inside), an `Ink` void behind, Ink creases, two screws gone | 900 |
| Patched | `SM_ZoneOut_Plate_Patched` | `_Holed`, with the slate back of the inside patch plate seen through the hole, 3 cm in, and its weld bead lumps (`ChromeTrim`) visible along the bottom edge: "patched from inside" | 1,000 |
| Fixed (riveted) | `_Intact` + `SM_ZoneOut_RivetedPlate` | section 15 | 950 |
| Fixed (banged out) | `_Intact` + `SM_ZoneOut_BangedOut` | section 15 | 500 |

**Dent steps (call 9, gameplay-coder):** the crater's scale along its +Z is **1.0** when Dented, then **0.8, 0.6, 0.4, 0.2**
after hits 1-4; hit 5 swaps to Fixed (banged out). Replicated as the job progress; every machine scales locally, no
deformation. A hit is a 0.1 s jolt of the crater (+-1 cm), the clang and `NS_MalletClang`.
**`SM_ZoneOut_Crumple`** (dents on parts: pods, the dish, the nose cone, the nozzle): a proud crumpled patch r 15: 9 hard
facets rising 0 to 3 cm, the middle bare `PanelSlate`, two Ink creases, on the part's `Dent` socket, +Z out. The same step
scaling along +Z. One mesh, scaled 0.6 on the dish and the nozzle, 1.0 on the pods and the nose. 150 tris.
**Leak outside (call 14):** while a zone is Holed and not held, `NS_LeakOut` plays at `Hole_Out` (section 20).
**Grey:** Dented: the bare slate bowl (82) in the cream plate (235); Holed: the Ink void (27) with cream petals; Patched: a
slate square in the void; Fixed (riveted): the slate plate (82) on cream, the chrome rivets and the green sticker; banged
out: a faint chalk loop. Each told apart from 4 m on the rail.

### 17. Thruster pods: bend back and bolt

> **Superseded (ship layout, 17 Dec 2026):** the pods are rebuilt as the main engines under the wings (240 long, r 34, Y +-310, nozzle mouth at X -80; ShipLayout_Brief section 11). The bend-and-bolt states, collar, splint and bolts stand, on the new `Kink` socket.

| State | What shows | Build |
| --- | --- | --- |
| Intact | `_Root`, `_Tip` at 0 deg | section 10 |
| Dented | + `SM_ZoneOut_Crumple` at the tip's `Dent` (scale steps as section 16) | - |
| Broken | `_Tip` turned **25 deg** about `Kink` (20 deg outboard and 15 deg down, combined), `SM_ThrusterPod_KinkCollar` at `Kink`, `NS_SmokeWisp` at `Smoke` | - |
| Prying | The tip's angle eases from 25 to 0 over the pry's 3 s (from the replicated progress), with a 1 deg wobble at 4 Hz (the creak); the collar stays; smoke continues | - |
| Bolting | `SM_ThrusterPod_Splint` appears with the first bolt; `SM_ThrusterPod_Bolt` at `Bolt_1`, `_2`, `_3` one per wrench second | - |
| Fixed | Tip at 0, collar, splint, three bolts (repairs keep their history); smoke off | - |

- **`SM_ThrusterPod_KinkCollar`:** a crumpled sleeve round the pylon at the kink: 8 hard facets, two spiky folds, bare
  `PanelSlate` with Ink creases, pivot at `Kink`. 250 tris.
- **`SM_ThrusterPod_Splint`:** a `PanelSlate` strap plate 30 x 10 x 1 wrapped over the kink on the pylon's inboard side, three
  bolt holes; sockets `Bolt_1` to `_3`. Pivot at the tip's `Splint`. 150 tris.
- **`SM_ThrusterPod_Bolt`:** a `ChromeTrim` hex head r 2.2 x 1.2 (1.5x). 40 tris.
**Grey:** a broken pod reads by its angle against the wing's straight edge (silhouette), and by the slate smoke; Fixed reads by
the slate splint on the cream pylon.
**In game:** from a cabin porthole, a broken pod is seen crooked and smoking; the pry visibly turns it back over 3 s on both
screens; no jump when the angle reaches 0.

### 18. The antenna mast and the dish

> **Superseded (ship layout, 17 Dec 2026):** states stand; the mast moves aft to HF (450, 0, 370).

**`SM_Antenna_Dish`** (10 kg, a grabbable prop when Broken; seated otherwise): a 60s radar dish.
**Pivot: the seat point:** the bottom of its spigot, which sits on the mast's `DishSeat`; +Z up the spigot (toward the dish),
+X = the dish's facing direction when seated (forward).

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Spigot | Chrome cylinder r 5 x 14 (Z 0 to 14) with a `ShuttleOrange` key tab 3 x 3 on its fore side (it lines up with the mast's orange notch: match orange to orange) | `ChromeTrim`, `ShuttleOrange` |
| Dish | A parabolic bowl r 40, **20 deep** (was 12, Review 1), 16 x 4 segments, **smooth-shaded**, a `ChromeTrim` rolled rim (torus r 1.5) round the lip, facing +X **tilted 20 deg up on the yoke**, its back centre at Z 24 on a slate yoke | inside `HullCream`, back `ChromeTrim` with six slate ribs |
| Feed | A chrome rod r 1.5 on three **`ChromeTrim`** struts r 0.8 (Ink struts read as clock hands, Review 1) to a feed horn (cone r 5 x 8, `Ink` mouth) 30 in front of the bowl | `ChromeTrim`, `Ink` mouth |
| Handle | A U handle on the bowl's back, bar r 2.0 x 24 on posts 6 proud (1.5x) | `HiVisYellow` |
| Stencil | On a `HullCream` plate 30 x 8 on the bowl's back above the handle: **GIBBY-VISION** (Ink, cap 5) (moved off the inside rim, where the small letters read as a clock's ticks, Review 1); G badge r 4 at the feed's base | `Ink`, badge |

Sockets `Grab` (the handle), `CablePoint` (the spigot's side, the cable's end), `Dent` (the bowl's back, +Z out), `Bolt_1`,
`Bolt_2` (two points on the spigot's collar). Collision: a convex hull of the bowl, a box round the spigot. Mass 10 kg.
1,000 tris (Review 1; was 900).
**`SM_Antenna_CableSegment`:** 1 m along +X, pivot at the start: a slate 8-sided cylinder r 1.2 with two `Regolith` bands 4
wide at X 25 and 75 (reads on the cream hull and, more faintly, on space). 48 tris. The 3 m cable from the mast's
`CablePoint` to the dish's `CablePoint` (physics-netcode, the hose rule).
**States:**

| State | What shows |
| --- | --- |
| Intact | Dish seated on `DishSeat`, cable hidden (short and taut: drawn only when Broken) |
| Dented | + `SM_ZoneOut_Crumple` at the dish's `Dent`, scale 0.6, steps as section 16 |
| Broken | The dish is a physics prop hanging on its 3 m cable; the cup shows **`SM_Antenna_Wires`**: three short cable stubs (two `Ink`, one `ShuttleOrange`), frayed into spiky ends, rising from the cup; `NS_Sparks` (F3) at the cup, small |
| Seated (bolting) | Dish on `DishSeat` (the snap), wires hidden; `SM_ThrusterPod_Bolt` at `Bolt_1`, then `Bolt_2` |
| Fixed | Seated, two bolts, **`SM_Antenna_Tape`**: a `Regolith` tape wrap 5 wide round the spigot's collar (it was taped on, too) |

`SM_Antenna_Wires` 120 tris, pivot `DishSeat`; the bolts reuse `SM_ThrusterPod_Bolt` (no separate `SM_Antenna_Bolt`);
`SM_Antenna_Tape` 80 tris, pivot `DishSeat`.
**In hand:** a 10 kg dish is held by its handle, bowl away from you, at the bottom of the frame with the spigot pointing at the
crosshair, so you aim the spigot into the cup.
**Grey:** the cream bowl (235) on space reads as a bright disc; on the cream hull its chrome back and slate ribs show; the
orange key and notch (145) are the "line it up" read at arm's length.

### 19. The nose and the nozzle

> **Superseded (ship layout, 17 Dec 2026):** the nose states move onto `SM_ShipExt_NoseCone` (the `Dent` on the starboard shoulder, `PlateSeat_Out` / `Hole_Out` / `JobPoint` over the copilot's front pane). The nozzle states retire with the centre engine: EngineBay Scorched outside is `SM_Decal_Scorch_Wall` on the flat engine bay plate (ShipLayout_Brief section 10).

- **Junk (F3 meshes `SM_Zone_Junk_Tray`, `_Tape`, `_Foil`):** add two sockets to each, geometry unchanged: `PeelEdge` (the
  edge the piece hinges on while it is scraped: the tray's bottom edge, the tape's lowest loop, the foil's left edge; +Y
  along the edge) and `ScrapePoint` (the piece's centre on its outer face, +Z out). **Per stroke (gameplay-coder):** the
  piece turns 10 deg about `PeelEdge` away from the glass (a lift you can see), `SFX_Scrape`; on the third stroke it hides and
  `NS_JunkPeel` throws its mesh away (section 20).
- **Nose cone dent:** `SM_ZoneOut_Crumple` at the nose's `Dent` socket (on the cone's top-left, clear of the glass).
- **Nose rivet (plan: same hull plate; Fixed swaps in the clean windshield):** `SM_ShipExt_Nose` gets a socket
  `PlateSeat_Out` over the holed right pane's outside (the F3 `_Shattered` opening at deck (y -90, z 150), on the glass's
  outer face). The plate seats there, four rivets; at Fixed, `NS_RivetDone` covers the swap to clean glass, the plate prop
  hides, and (Should) **`SM_ZoneOut_Reglazed`** shows: a `ChromeTrim` gasket strip 2 wide with 12 rivet heads round the right
  pane's outer frame and a small **REGLAZED** stamp (Ink, cap 2) on the frame below it, so the repair keeps its history
  without blinding the pilot. 300 tris.
- **Nozzle:** Dented = `SM_ZoneOut_Crumple` at `Dent` (scale 0.6). **`SM_ShipExt_Nozzle_Broken`:** the bell with a torn
  segment (two jagged petals bent out, hard facets, an Ink gap) and `NS_SmokeWisp` at `Smoke`. 1,500 tris.
  **`SM_ShipExt_NozzleScorch`:** the F3 `bScorched` look, outside: a two-tone hard-edged scorch shape (Ink core, slate rim)
  1 mm proud round the bell's lip. 100 tris. Cosmetic in F6 (plan).

### 20. F6b effects (no gravity, two-tone, mesh particles; F3 conventions: CPU, fixed bounds, no lights)

**`NS_RivetSparks`** (at the gun's `Muzzle` for the 1.5 s of each rivet):
- `Sparks`: 50/50 `SM_FX_Spark` and `SM_FX_Spark_Orange` (Ink-backed), 20 per s, 120-260 cm/s in a 90 deg cone round the plate
  normal (code sets `User.Normal`), **no gravity, no drag**, life 0.4 s, scale 1.2 to 0. Max 10.
- `Pop`: at the end, one `SM_FX_Spark` at scale 3 for 0.08 s and 2 `SM_FX_Puff` (slate) spreading 40 cm/s. Cap 13.
**`NS_RivetDone`** (one shot at the plate centre at Fixed): 10 `SM_FX_Puff_Light` round the plate's edge thrown outward at 80
cm/s, scale 0.5 to 1.5 to 0 over 0.5 s; 8 sparks. Cap 18. Covers the handles vanishing and the nose's glass swap.
**`NS_MalletClang`** (one shot at the mallet's `Face` on each hit):
- `Chips`: 6 `SM_FX_Shard` (F3), half `HullCream`, half `PanelSlate` (old paint and bare metal), 60-140 cm/s out of the surface
  in a 120 deg cone, no gravity, spin 360 deg/s, life 0.8 s, shrinking over the last 30 %.
- `Ring`: 4 `SM_FX_Puff_Light` in a ring flat on the surface, 50 cm/s outward, life 0.4 s.
- `Star`: one `SM_FX_Spark` at scale 2.5 for 0.06 s (the "clang" flash, once). Cap 11.
**`NS_JunkPeel`** (one shot at the piece's `ScrapePoint` on the third stroke; `User.Mesh` = the junk piece's own mesh, set by
code, or three emitters, one per junk mesh):
- `Piece`: one particle with the junk mesh, 150-250 cm/s away from the glass and 30 % sideways, spin 90-180 deg/s on a random
  axis, no gravity, life 4 s, scale 1 to 0 over the last 0.5 s (it tumbles off into space).
- `Flakes`: 6 tiny `SM_FX_Shard` in the piece's main colour, 60 cm/s, life 1 s. Cap 7.
**`NS_LeakOut`** (at `Hole_Out` while a zone is Holed and not held; also its burst when a plate is blown off):
- `Streaks` (`SM_FX_Streak`) and `Streaks_Ink`, 5 per s each, born at the hole within r 20, flying **out** along +Z at 250-350
  cm/s in a 30 deg cone, velocity-aligned, life 0.5 s. Max 4 each.
- `Ice`: 3 per s tiny `SM_FX_Spark` (Starlight, scale 0.3) with the streaks.
- `User.Burst` = 1 for 1 s (the plate blown off): x3 spawn, x1.5 speed. Max 14.
**`NS_PryCreak`** (Should; at the pod's `Kink` while prying): 2 per s `SM_FX_Shard` (`PanelSlate`) flicking off, 1 per s
`SM_FX_Puff` (slate) spreading. Max 4.
**Budget:** worst case outside on screen (a rivet, a mallet hit, a leak, a peel, two suit puffs, smoke on a pod): under 120
particles, all opaque.

## F6c

### 21. Adrift and the tug

- **Lamps:** the suit beacon (section 8) and the console ADRIFT lamp (section 11), both 1 Hz in step; built in F6a.
- **Wrist strip:** the BEACON state (section 8).
- **`SM_RecoveryTug`** (Should; Must is the honk, the notice and the 10 s wait): the Gopher Recovery Tug #7, seen arriving to
  collect a crew member. A 60s tugboat in space: a round `HullCream` hull 300 long x 200 tall, a `ShuttleOrange` fender ring
  of five chunky tyre bumpers (`Ink`) round its middle, a cabin bubble on top (glass slot) with a dome lamp, a big stencil
  **TUG 7** (Ink, cap 40), the G badge, and the cut-corner kit: a giant **butterfly net** on a telescopic chrome arm at the
  front (a `PanelSlate` hoop r 80, the net as a coarse `Regolith` wire mesh of 24 quads, two-sided). One `Starlight_Glow`
  dome lamp. Pivot at the hull's centre, +X forward. 2,500 tris, no collision (it is scenery; the pickup is a teleport).
  **Motion (gameplay-coder / editor-operator):** it flies in from 60 m along a curve over 8 s, swings the net once round the
  adrift crew member (0.6 s), honks, and leaves; the crew member hides at the swing. Seen by everyone who is looking.
- **Tone (ArtStyle and MissionFlow 4a):** nobody is hurt; the net and the honk are the comedy, the respawn is a shrug.

## F6d: player suit colours and the hull-camera monitor (Jake's calls, 17 Dec 2026)

**From:** art-director, 17 Dec 2026, on branch claude/f6b-outside-jobs. **Status:** brief; nothing built.
**Decided by Jake:** each player's suit has its own colour, picked from **red, yellow, green, blue, purple, white, black and
orange**; the pilot gets a **hull-camera monitor** in the cockpit to watch the spacewalkers. (This replaces the EVA_Plan /
ShipLayout_Plan "no monitor for now".) Everything else here is an art call, listed in "Calls" at the end of this part.
**Sketch:** `Docs/Art/EVA_ColoursCam_Sketch.png` (+ `_Gray`), made by `Docs/Art/eva_colours_cam_sketch.py`. It shows the eight
suits on deep space, on the cream hull (sunlit and shade) and on the hold wall, in colour, in grey and as a deuteranope sees
them, at about 20 m; the swatch strip; the cockpit plan with the monitor; the four hull cameras; and a mock of the feed.

### 22. Player suit colours

**Purpose:** at 20 m, on space, on the hull or in the hold, you can tell which friend is which, and your own colour is with
you in first person. The colour is identity, never a signal: it never blinks or lights up, and it is never a triangle,
circle or diamond.

**The rule that makes it work:** every suit is **two values**. The body takes the player colour; the gloves, boots, knee pads
and the crest's edges take a **trim** that is far from the body in grey (light trim on dark suits, dark trim on light ones).
The cream hard parts (helmet ring, tanks, chest box) stay as built. So a black suit on black space still shows its light
gloves, boots, knees, tanks and helmet ring, and a white suit on the cream hull still shows its Ink gloves, boots and knees.
This is the board's "contrasting gloves, boots and knee pads" (ArtStyle "The crew suit, from the board").

**The swatches** (a new 8-cell strip `T_Palette_Player`, satin 0.5; recorded in ArtStyle "Player suit colours"; none of them
is a reserved swatch):

| Cell | Name (Jake's word) | Hex | Grey | Trim (gloves, boots, knees, crest edge) | Tether twist | Why this one |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | **Jet Black** (black) | `#26262E` | 39 | `Starlight` | Jet Black + `HullCream` | A blue-black, never pure black; satin, so it catches a sheen on space |
| 1 | **Cherry Red** (red) | `#9C2335` | 62 | `Starlight` | Cherry + `HullCream` | Deeper and darker than Hazard Red (`#E63946`, grey 95), so it reads as a colour, not an alarm |
| 2 | **Cobalt Blue** (blue) | `#2E5AAE` | 87 | `Starlight` | Cobalt + `HullCream` | Darker and less electric than Signal Blue (`#3A86FF`, grey 127) |
| 3 | **Grape** (purple) | `#A24D9C` | 101 | `Starlight` | Grape + `HullCream` | Leans plum (red-purple), so it stays apart from Cobalt for colour-blind players |
| 4 | **Avocado** (green) | `#6E8B2F` | 126 | `Ink` | Avocado + `HullCream` | The 60s kitchen green, nowhere near Go Green (`#2EC4B6`, a teal) |
| 5 | **Shuttle Orange** (orange) | `#FF7A2F` | 145 | `CabinTeal` | Orange + `HullCream` (as built) | The company suit and the default; teal trim is the company uniform |
| 6 | **Harvest Gold** (yellow) | `#B89A3E` | 154 | `Ink` | Gold + `HullCream` | The 60s appliance gold: muted and brown, so it never reads as Hi-Vis "grab this" (`#FFC93C`, grey 202) |
| 7 | **Moon White** (white) | `#EEF1F5` | 241 | `Ink` | Moon White + **`Ink`** | Cool white, against the warm Hull Cream; the only suit whose tether pair is Ink (cream on white vanishes) |

- **Value ladder:** 39, 62, 87, 101, 126, 145, 154, 241, against Deep Space 24, the sunlit hull 215-235 and its shade about
  110-150, and the hold's slate dado 82 and cream wall 235. Mid suits (Cobalt to Gold) read on every background by value;
  the four extremes lean on their trim.
- **Colour-blind pairs (deuteranope and protanope simulation):** Shuttle Orange / Harvest Gold / Avocado / Cherry turn into
  olives, and Cobalt / Grape into blues. Their trims differ (Orange's teal against Gold's and Avocado's Ink; Cherry's light
  trim against Avocado's dark), and the names on the HUD chips (below) settle the rest.
- **Default order** when players join before anyone picks: **Shuttle Orange, Cobalt Blue, Moon White, Jet Black**. That spreads
  the values (145, 87, 241, 39) and is safe for every common colour-blindness. Colours are unique per crew.

**What takes the colour** (only while suited; unsuited, the uniform stays Shuttle Orange, see "Calls"):

| Part | What changes | Slot and material |
| --- | --- | --- |
| Crew body (`SKM_Manny_Simple` / `SKM_Quinn_Simple`, third person) | The whole body: the suit | `MI_Suit_<Colour>` on the mesh while suited; back to the uniform material when unsuited |
| First-person arms (`FirstPersonMesh`) | The sleeves you see in your own hands | `MI_Suit_<Colour>` while suited |
| `SM_Suit_Glove_L` / `_R` (**new**, on `hand_l` / `hand_r`) | A chunky 60s gauntlet: a mitten 1.3x the hand, a cuff 12 long, a chrome wrist ring | slot 0 `MI_Palette` (ring `ChromeTrim`, seams `Ink`), slot `PlayerTrim`. Two copies: third person (owner-no-see) and first person on the arms' hand bones (only-owner-see) |
| `SM_Suit_Boot_L` / `_R` (**new**, on `foot_l` / `foot_r`) | A moon boot: a rounded box over the foot, a cuff 18 tall, an Ink sole 2 thick with three tread ribs | slot 0 `MI_Palette` (sole), slot `PlayerTrim` |
| `SM_Suit_KneePad` (**new**, twice, on `calf_l` / `calf_r` at the knee) | A rounded pad 12 x 10 x 3 | slot `PlayerTrim` |
| `SM_Suit_Helmet` (rebuild in place) | The crest ridge widens from 3 to 5 cm, in the player colour with a 1 cm trim edge each side, so it reads from behind and above (the view you get of a friend on the hull) | crest on slot `PlayerColour`, edges on `PlayerTrim` |
| `SM_Suit_Backpack`, `SM_Suit_ChestBox` (rebuild in place) | The faces now built as `CabinTeal` "player stripe" (the frame's side edges, the box's edge) | slot `PlayerColour` |
| `SM_Tether_Segment` (rebuild in place) | The barber-pole twist: the orange bands become the player colour, the cream bands the tether pair | slot `PlayerColour`, slot `TetherPair` |
| `SM_Suit_Belt`, numbers, beacon, chest lamp | No change. The belt stays Cabin Teal (company kit); the **1** / **2** stencils stay (they are the locker bays, not the players) | as built |
| `SM_EVA_HelmetBand_1..4` (PR 25 set, never wired) | Retired: the crest does their job | - |

**Materials for pipeline-artist** (all children of `M_Pax_Placeholder`, which already samples a palette at a constant
`SwatchUV` and has the `PaletteColor` / `PaletteRMA` texture parameters; no change to the main palette's 8 x 4 grid):
- **`T_Palette_Player`** (8 x 1 cells of 16 px, the eight hexes above in cell order) and **`T_Palette_Player_RMA`** (roughness
  0.5, metallic 0 in every cell), built by the palette code beside `T_Palette`, same compression and filtering.
- **Body, 8:** `MI_Suit_JetBlack`, `MI_Suit_CherryRed`, `MI_Suit_CobaltBlue`, `MI_Suit_Grape`, `MI_Suit_Avocado`,
  `MI_Suit_ShuttleOrange`, `MI_Suit_HarvestGold`, `MI_Suit_MoonWhite`: `PaletteColor` = `T_Palette_Player`, `PaletteRMA` =
  `T_Palette_Player_RMA`, `SwatchUV` = ((cell + 0.5) / 8, 0.5). `MI_Crew_Suit` stays as it is (Shuttle Orange).
- **Trim, 4:** `MI_SuitTrim_Starlight`, `MI_SuitTrim_Ink`, `MI_SuitTrim_CabinTeal`, `MI_SuitTrim_HullCream`: the main
  `T_Palette`, `SwatchUV` at those cells.
- The parent needs **Used with Skeletal Mesh** (already on) and **Used with Spline Meshes** (the tether), saved on the asset.
- **Slot names are the contract:** `PlayerColour`, `PlayerTrim`, `TetherPair` (Blender material names; check the import
  report). Code sets the instance by slot name; no dynamic material instances, no vertex colours.
- Tris: glove 250 each, boot 300 each, knee pad 80 each; the helmet, pack, box and tether keep their budgets.

**Data for gameplay-coder** (server picks, clients show): the player's colour index 0-7 lives on the PlayerState, server
authoritative and unique per crew, replicated; on change (and on suiting up or taking the suit off) each client sets the
slots on that character. One table maps index to body MI, trim MI and tether pair MI (the three right-hand columns above).

**Where the colour shows in the HUD and first person:**
- **First person:** your sleeves and your gloves (in your colour and trim) are on screen whenever your hands are, and your
  tether runs out from you in your twist.
- **Wrist strip:** a **chip** at the strip's left end: a rounded square 0.018 x screen height, filled with the body colour,
  a 2 px border in the trim colour (so a Jet Black chip shows on the Ink strip), then the strip as now.
- **HUD crew lines** (the EVA status line "Bob: Rail, tether 12/25 m", the pilot and copilot panel's CREW OUTSIDE names,
  the "still outside" notices): the same chip before each name. **The text stays Starlight / Hull Cream**: never write a
  name in its player colour (red, blue or green text would read as danger, information or safe).
- **The cockpit's CREW OUT lamp stays Signal Blue** (it means "someone is outside", not who).
- **The hull-camera feed is amber and monochrome** (section 23): there the suits show only as their values (light or dark
  body, light or dark trim), which is enough to say "the white one" or "the dark one". Names are on the HUD chips.

**Pass tests:**
- Render `Renders/34_SuitColours.png` (+ `_Gray`): the eight suits front, back and side on a mannequin, on Deep Space, on a
  sunlit and a shaded patch of `SM_ShipExt_Hull`, and in the hold. In grey, every suit's outline is found within 1 s on all
  three (the dark suits by their trim, the white one by its trim), and no two suits of the default four look alike.
- In game (editor-operator, 2-4 players): the four default suits at 20 m on the crown, the flank and in the hold, in colour
  and grey; your own gloves in first person at the cabin's and outside exposure; the HUD chips.
- **Lamp rule:** nothing in a suit is emissive except the chest lamp and the beacon (as built).

### 23. The hull-camera monitor

**Jake's call (20 Dec 2026): a clear feed, slightly bigger.** "I want the hull-o-monitor to be just a little bit bigger
and I want you to remove the visual filter so the picture is more clear." The screen now shows the feed in full colour
with no amber, posterize, scanlines or barrel (it keeps the channel label, the rounded edge, `PowerOn` and `Roll`);
`RT_HullCam` is 512 x 384; the whole set is 1.25x (cabinet 45 W x 38 H, screen 30 x 23) on a cheek block lowered to
Z 40 and run back to deck X -58 so it fits the cone. The docking station's screen shares the material. Where the text
below says amber, posterized, scanlined or 160 x 120, this call overrides it (the capture size and rate are code:
`TTMHullCam::FeedWidth / FeedHeight` and `CaptureHz`).

**Purpose:** the pilot (and only the pilot) can glance at a small 60s TV to see where the spacewalkers are and who is in
trouble. It is a help, not a replacement for the shouting: low resolution, amber, 10 frames a second, and the pilot has to
turn their head to see it.

**Where (deck frame, as `ShipLayout_Brief.md` section 8: +X nose, +Y = port, the pilot's side):** on a new **cheek block** at
the **pilot's left end of the console**, outboard of the launch key, between the console and the port wall:
- The cheek block: deck X -40 to -5, Y +132 to +170, from the floor to Z 64; `PanelSlate` body, a `WalnutVeneer` top inset,
  the orange knee stripe carried round it. It is part of `SM_FlightDeck_Console` (rebuild in place; +250 tris; one more UCX
  box). It must stay 5 cm inside the cockpit shell (the `LAYOUT SKIN` check from ShipLayout Review 1).
- The monitor stands on it, turned to face `PilotEye`: screen centre at about deck (-22, +151, 80), the screen tilted back 20
  degrees. From `PilotEye` it is **54 degrees left, 20 degrees down, 1.2 m away**: a head turn, like the Hull Status Board.
  Its top edge may hide at most the bottom-inner corner of the port side pane (the pane spans 19-49 degrees left, -16 to +12;
  the cabinet top sits at about -14 degrees).
- The **channel selector** on the cheek block's aft face, facing the pilot, at deck (-40, +150, 52): the F4 range knob mesh
  (`SM_FlightDeck_RadarKnob`, Hi-Vis: use this) on a new plate `SM_FlightDeck_HullCamPlate` (a cream plate 14 x 9 with five
  Ink legends at 30 degree detents: **AUTO, 1 DOOR, 2 TAIL, 3 PORT, 4 STBD**).
- New sockets on the console: `HullCamMonitor` (the monitor's base, already turned to face `PilotEye`), `HullCamSelector`.
- Clear of everything already built: the yoke, the launch key (Y +122, on the main slope), the pilot's exit (seat local
  (0, +80, 0), 68 cm aft of the block) and the copilot's half. The copilot does not see it (72 degrees left, past the pilot);
  a copilot repeater is a Could (the same render target on a second screen at `Spare_2`).

**`SM_FlightDeck_HullCamMonitor` (new):** a 60s portable TV.
- Cabinet 34 W x 28 H x 26 D, `HullCream`, corners r 4, bevel 1.5; the back half tapers to 20 x 18 in `PanelSlate` (the tube
  housing); a chrome swivel yoke under it bolted to the block.
- Face: a `ChromeTrim` bezel 3 wide round a **rounded-rectangle screen 24 x 18 (4:3), corner r 3**, domed 1 cm (8 x 6
  segments), on material slot 1 (`M_HullCamScreen`). Two small chrome knobs (r 1.5, cosmetic) on the right of the screen.
- Under the screen, a cream plate: **HULL-O-VISION** (Ink, cap 2.4). On the cabinet top, a taped card (two `Regolith` tabs):
  **KEEP AN EYE ON THEM. / THEY'RE NOT INSURED.** (Ink, cap 1.4 / 1.1).
- Sockets: `Screen` (the screen centre, +X out). One UCX box. **1,200 tris.**
- Grey: the bright amber screen in a chrome bezel on a cream cabinet on a slate block: found from the seat in grey.

**The cameras (`SM_ShipExt_HullCam`, new, four placed; HF cm, +X nose, +Y starboard):** a tiny 60s TV studio camera. A cream
box 20 L x 12 W x 14 H, bevel 2; at the front a chrome lens **turret** (disc r 7 x 2) carrying three lens barrels (r 2.2 x 6
on the axis, r 1.8 x 4 and r 1.5 x 3 off it) with `Ink` glass; a slate pan-tilt yoke on a base plate 16 x 12 with four
rivets; **SMILE** stencilled on each side (Ink, cap 2). Sockets `Lens` (the capture origin, +X along the view) and `Base`.
One UCX box. **500 tris.** `SM_ShipExt_HullCamBoom` (new): a chrome tube r 2.5 x 150 with a diagonal strut and a base flange,
socket `CamMount` at its end. **200 tris.**

| Channel | Where (HF) | Looks at | Covers |
| --- | --- | --- | --- |
| **1 DOOR** | On the boom, off the fin's trailing-edge tip: boom from about (0, 0, 590) aft to (-150, 0, 560) | Down and forward at the aft face's top centre, about 65 degrees down; 80 degree view | The rear door and its ring (walkers going out and coming home), the engine bay plate, both pods |
| **2 TAIL** | The fin's top front corner, about (120, 0, 595) | Forward along the crown, 15 degrees down; 70 degree view | The spine rail, the mast and dish, the pillbox cap, the cockpit roof, the windshield spurs, the nose shoulder's dent |
| **3 PORT** | The port wingtip's leading corner, about (200, -450, 75) | Forward, 10 degrees inboard, 8 degrees up; 70 degree view | The port flank: the Hold and CabinPort plates, the flank rail, the porthole row, the cone's cheek |
| **4 STBD** | The starboard wingtip, mirrored | Mirrored | The CabinStarboard plate, the starboard flank and shoulder |

The windshield jobs need no camera: the pilot sees them through the glass. editor-operator sets the final aim from a test
shot per channel (every job point of that side in frame) and reports it; the camera meshes stay off rails and plate seats.

**What it shows (gameplay-coder):**
- **Selector:** AUTO, then the four channels. **AUTO** (the default) shows, in this order: the camera that sees an **adrift**
  crew member; else the one that sees the crew member with the **most tether out**; else **1 DOOR**. It re-picks at 2 Hz and
  holds a channel at least 2 s before switching. A camera "sees" someone when they are inside its view and nearer than 30 m.
  The knob position is server state, replicated (everyone in the cockpit sees the same channel); AUTO's pick is worked out
  on each client from replicated positions.
- **On and off:** on while the console is powered and anyone is outside (the CREW OUT lamp's condition), or for 20 s after
  someone turns the knob; off otherwise. Switching on: the classic CRT warm-up, a bright horizontal line opening to the full
  picture in 0.35 s; off: the picture collapses to a dot in 0.25 s. A channel change "rolls" the picture (one vertical scroll
  in 0.25 s). No static or snow (the clean-image rule).

**The feed and the screen material (cheap):**
- **One** `SceneCaptureComponent2D` on the monitor's actor, client-side only, not replicated, moved to the chosen camera's
  `Lens` socket before each capture. One render target **`RT_HullCam`, 160 x 120**, captured by hand at **10 Hz** (not every
  frame), and only on a client whose own player is in the cockpit room. Capture show flags trimmed: no dynamic shadows,
  fog, post process, motion blur or bloom. Total: one tiny capture a tenth of a second on one or two machines.
- **`M_HullCamScreen`** (the CRT exception, a sibling of `M_RadarScope`): Unlit, emissive x `EyeAdaptationInverse`. The
  render target's luminance, **posterized to 5 steps**, mapped through Ink to `ScopeAmber_Glow` to Starlight (palette cells
  as material parameters, never hex in the graph); **scanlines**: every other one of the 120 lines at 60 %; a slight barrel
  curve (k = 0.06) and a rounded-rectangle edge fading to Ink in the last 4 %; the channel name top-left from a small atlas
  `T_UI_HullCamLabels` (Pillow: AUTO, 1 DOOR, 2 TAIL, 3 PORT, 4 STBD in Starlight pixel capitals, 128 x 16 each), chosen
  by a scalar; scalars `PowerOn` (the warm-up line and the dot) and `Roll` (the channel roll). Off, the screen is Ink.
- **What reads on it:** at 15 m a walker is about 12 px tall on a 160 x 120 feed: an egg helmet, a body and the chest lamp
  as the brightest dot. Suit colours do not show (amber); light and dark suits do (section 22).

**Sounds (placeholders, `Tools/Audio/synth_sfx.py`):** `SFX_HullCamChannel.wav`, a chunky rotary-dial clunk (a 60s TV
channel knob, 0.12 s), one-shot at the knob; `SFX_HullCamOn.wav`, a soft rising tube hum with a tick at the top (0.4 s),
one-shot at the monitor. Both `ATT_SFX_Small`.

**Pass tests:**
- Render `Renders/35_HullCam.png` (+ `_Gray`): the console with the block, monitor and selector from `PilotEye` (level and
  at -8 degrees) and from the cockpit door; the four cameras on the hull close up; a mock feed frame from each camera.
  Build check `LAYOUT HULLCAM`: the cabinet hides no more than 3 degrees of the port side pane from `PilotEye`, nothing of
  either front pane, and the cheek block is 5 cm or more inside the shell.
- In game: the four channels' frames with a walker at a job point on each; AUTO following an adrift crew member; the screen
  at the cockpit's exposure (amber kept, not white: the lamp test); the cost on the profiler with the feed running.

### Calls (art-director, 17 Dec 2026; Jake can overrule any; ArtStyle open question 19)

1. The eight suit swatches above, each shifted off the reserved colour of the same name (darker red and blue, plum purple,
   avocado green, muted gold, a cool white, a blue-black).
2. Two values per suit: body in the player colour, trim on gloves, boots, knee pads and crest edges (new rigid gloves, boots
   and knee pads, the board's "contrasting gloves, boots and knee pads").
3. The colour shows only while suited; the uniform inside the ship stays Shuttle Orange for everyone. (Superseded by the
   producer's call: the indoor uniform carries the player colour on the collar and cuffs; see Review 1, item 3.)
4. The default order Shuttle Orange, Cobalt Blue, Moon White, Jet Black.
5. Names are never written in their colour; a colour chip goes before the name.
6. The monitor sits on a cheek block at the pilot's left (not on the copilot's half: it is the pilot's, and the copilot's
   half has the F7 approach readout slot and the door and air panel). The copilot repeater is a Could.
7. Four fixed cameras with a selector and an AUTO setting, rather than a camera that flies after a walker: fixed cameras are
   cheaper, read as 60s TV, and let the pilot lose a walker behind the hull (more shouting).
8. Amber, 160 x 120, 10 fps, posterized and scanlined: the CRT rule (amber screens) and the cost rule. **Overruled by
   Jake (20 Dec 2026): clear full colour, 512 x 384, 1.25x set (see the top of this section).**

### Review 1: F6d renders 34-35 (art-director, 17 Dec 2026, build cc990e7)

Reviewed `Renders/34_SuitColours` and `35_HullCam` (colour and `_Gray`), and the tool board shots
`Saved/Shots/F6b/f6b2_board_*.png` and `f6b_board_both.png`. **Verdict: nothing blocks the import.** One fix for the indoor
uniform and one for the tool board come before the in-game art pass; two camera aims are tuned in game.

**What passes:** the eight suits read on space, on the hull and in the hold, in colour and in grey: Jet Black by its light
gloves, boots, knees and tanks on space, Moon White by its Ink trim on the cream hull, the mid suits by value. The crest
reads from behind and the tether twists carry the colours. The
monitor is found from the pilot's seat and from the cockpit door, the selector's legends and Hi-Vis pointer read, the
Hull-O-Vision cabinet is right, and the four feeds are amber, posterized and scanlined with their labels. The seat backs now
carry their cushion colours (ShipLayout Review 1 fix 4).

**Rulings on the four reported deviations:**
1. **Monitor placement** (cheek block X -46 to -5, top at 52; screen centre deck (-46, +143, 75); from `PilotEye` 62.6 deg
   left, 25.9 deg down, 1.06 m): **accepted.** It hides no pane, which is better than the brief, and it stays well inside the
   pilot's look limits (yaw 120). Section 23's numbers are replaced by these.
2. **Cabinet 36 x 30, bezel 2.5:** accepted.
3. **Shuttle Orange collar and cuffs indoors** (the producer's call: the uniform carries the player colour on the collar and
   cuffs): **fix before the in-game art pass.** Rule: the indoor bands are the body colour with trim-colour piping, **except
   when the body colour is the uniform's own (Shuttle Orange): then the bands are solid Cabin Teal (its trim) with Ink
   piping.** Not cream: cream would read as Moon White's white bands. Also widen the bands so they read across the cabin:
   cuffs 8 cm (now about 4), the collar a 6 cm ring. Cobalt's bands (87, Starlight piping) and the orange player's teal
   bands (104, Ink piping) differ in piping as well as hue.
4. **Both boots one mesh shape:** fine (the moon boot is symmetrical).

**Tool board: make it narrower (before the in-game art pass).** Between the hold's portholes at bays 100 and 300 its chrome
edge is about 1 cm from both porthole rings, so the two chrome edges read as touching and the bay looks crammed. Make the
board **104 wide** (about 9 cm clear of each ring) and re-lay the tools inside it; if a tool does not fit, make the board up to 90
tall (moving the header up with it) rather than wider. Halos and `Home_*` sockets move with the tools.

**Wait for the in-game review (editor-operator tunes, art-director judges):**
- **1 DOOR aim:** the feed shows the crown's aft end and a foreshortened aft face; the door is hard to find. Tilt it further
  down (or move the camera lower on the boom) until the door opening fills the lower middle third of the frame.
- **4 STBD aim:** the hull fills half the frame from very close. Turn it about 5 degrees less inboard so the flank runs along
  one side and the CabinStarboard plate is in frame.
- A walker at a job point on each channel (about 12 px tall at 15 m), and AUTO following an adrift crew member.
- The monitor's taped card (KEEP AN EYE ON THEM. / THEY'RE NOT INSURED.) is not visible in the renders: check it is on the
  cabinet top.

## Sounds (placeholders in `Tools/Audio/synth_sfx.py`)

Synthesized like the rest: cheery and cartoony, never horror. Rows go in the `SOUNDS` table; the Audio README regenerates.
**Outside, the suit filters the world (gameplay-coder / editor-operator):** while the local player is past the hatch, every
world sound goes through a low-pass (about 800 Hz) at -12 dB, **except** sounds from things they touch (their own tool, the
rail they hold, their suit, the hull under their hands): those play at full level through a softer low-pass (about 3 kHz),
"clangs through the suit". Their breathing loop plays 2D. Two Sound Classes (`SFX_World`, `SFX_Contact`) and a Sound Mix
pushed while outside do it.

| File | What it is | Goes in | Loop / one-shot | Unreal asset |
| --- | --- | --- | --- | --- |
| `SFX/SFX_DoorWheel.wav` | The inner door's wheel: three ratchety turns, a squeal, a clack at the end | Slot to add (gameplay-coder): at `Wheel_Hold` / `Wheel_Room` during the 2 s seal or unseal. ATT_SFX_Medium | one-shot (2.0 s) | `/Game/Audio/SFX/SFX_DoorWheel` |
| `SFX/SFX_DoorSeal.wav` | The door sealing: a heavy clunk and a rubber "squeak-thup" | Slot to add: at the door when sealed. ATT_SFX_Medium | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_DoorSeal` |
| `SFX/SFX_DoorSwing.wav` | A heavy door swinging on its hinges: a low creak and a soft stop | Slot to add: at the hinge when the leaf opens or shuts. ATT_SFX_Medium | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_DoorSwing` |
| `SFX/SFX_AirlockBuzz.wav` | A refused CYCLE: a short low two-pulse "bzz-bzz", grumpier than the launch key | Slot to add: at the pressed panel on every refusal (INNER DOOR OPEN, CLIP ON FIRST, UNSUITED PERSON, CREW OUTSIDE). ATT_SFX_Small | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_AirlockBuzz` |
| `SFX/SFX_CycleOut.wav` | Depressurising: a pump "chug-chug-chug" under a hiss that rises then thins to silence, a last "tink" of frost | Slot to add: at the room's `Interior` for the 5 s cycle out. ATT_SFX_Large (the hold hears it) | one-shot (5.0 s) | `/Game/Audio/SFX/SFX_CycleOut` |
| `SFX/SFX_CycleIn.wav` | Repressurising: air rushing in, rising in pitch, ending with a cheery "ding" (E6) | Slot to add: at `Interior` for the 5 s cycle in. ATT_SFX_Large | one-shot (5.0 s) | `/Game/Audio/SFX/SFX_CycleIn` |
| `SFX/SFX_HatchOpen.wav` | Eight locking dogs clacking in a row, a seal's "thwuck", a long hinge groan | Slot to add: at the hatch's `Hinge` when it opens. ATT_SFX_Large | one-shot (1.5 s) | `/Game/Audio/SFX/SFX_HatchOpen` |
| `SFX/SFX_HatchClose.wav` | The hatch swinging shut: a groan, a deep "BOOM", the dogs clacking home | Slot to add: at `Hinge` when it shuts. ATT_SFX_Large | one-shot (1.5 s) | `/Game/Audio/SFX/SFX_HatchClose` |
| `SFX/SFX_SuitUp.wav` | A 5 s wiggle into the suit: fabric rustles, a zip, two buckle clicks, the helmet's "clunk" and a seal "pssht" at 4.6 s (no voice) | Slot to add: at the locker while suiting up. ATT_SFX_Medium | one-shot (5.0 s) | `/Game/Audio/SFX/SFX_SuitUp` |
| `SFX/SFX_SuitOff.wav` | The reverse in 3 s: a seal "pop", the helmet lifting, a zip, rustles | Slot to add: at the locker while taking the suit off. ATT_SFX_Medium | one-shot (3.0 s) | `/Game/Audio/SFX/SFX_SuitOff` |
| `SFX/SFX_ClipOn.wav` | A carabiner: "click-clack" and a little spring ring | Slot to add: at the D-ring's `Ring` when someone clips on. ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_ClipOn` |
| `SFX/SFX_Unclip.wav` | The carabiner opening: a "clack" and a bright "ting" (F6c) | Slot to add: at the backpack's `TetherPoint` when the 1.5 s unclip completes. ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_Unclip` |
| `SFX/SFX_ReelRatchet.wav` | The reel cranked: chunky ratchet clicks, 6 a second, lower than the wrench | Slot to add: looping at the reel's `Crank` while cranked, and during the auto reel-in at arrival; set Looping. ATT_SFX_Small | **loop** (0.5 s) | `/Game/Audio/SFX/SFX_ReelRatchet` |
| `SFX/SFX_ReelPayout.wav` | A free-spooling reel: a fast light ticking (Should) | Slot to add: looping at the reel while line pays out, volume with speed; set Looping. ATT_SFX_Small | **loop** (0.5 s) | `/Game/Audio/SFX/SFX_ReelPayout` |
| `SFX/SFX_ReelLever.wav` | The LOCK lever thrown: a detent scrape and a heavy clack | Slot to add: at the reel's `Lever`. ATT_SFX_Small | one-shot (0.35 s) | `/Game/Audio/SFX/SFX_ReelLever` |
| `SFX/SFX_SelfReel.wav` | A small winch motor whirring inside the backpack | Slot to add: looping at the backpack while the wearer self-reels (R); set Looping. ATT_SFX_Small (a contact sound for the wearer) | **loop** (1.0 s) | `/Game/Audio/SFX/SFX_SelfReel` |
| `SFX/SFX_RailGrab.wav` | A glove landing on a rail: a soft padded "thunk" with a faint ring | Slot to add: on the grabbing character when they catch a rail. ATT_SFX_Small (contact) | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_RailGrab` |
| `SFX/SFX_RailHands.wav` | Hand over hand along a rail: rhythmic soft pats and a rubbery squeak (Should) | Slot to add: looping on the character while moving on a rail; set Looping. ATT_SFX_Small (contact) | **loop** (0.6 s) | `/Game/Audio/SFX/SFX_RailHands` |
| `SFX/SFX_PuffJet_01.wav` | A suit puff: a short "pfft" of gas, variant 1 of 3 | Slot to add: at the backpack's `Puff` on every puff and push-off (random variant). ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_PuffJet_01` |
| `SFX/SFX_PuffJet_02.wav` | A suit puff, variant 2 of 3 | as above | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_PuffJet_02` |
| `SFX/SFX_PuffJet_03.wav` | A suit puff, variant 3 of 3 | as above | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_PuffJet_03` |
| `SFX/SFX_PushOff.wav` | A springy "thwup" as you shove off a rail | Slot to add: on the character at push-off, with a puff variant. ATT_SFX_Small (contact) | one-shot (0.4 s) | `/Game/Audio/SFX/SFX_PushOff` |
| `SFX/SFX_GripBreak.wav` | Shaken off the rail: a rubbery "BWANG", a rattle of suit gear, a comic "wheee" slide whistle down (no voice) | Slot to add: on the character at a grip break. ATT_SFX_Medium | one-shot (0.9 s) | `/Game/Audio/SFX/SFX_GripBreak` |
| `SFX/SFX_TetherTwang.wav` | The end of the line: a big elastic "twoing" with a yo-yo wobble | Slot to add: on the character when the tether stops them (the yo-yo). ATT_SFX_Medium | one-shot (0.7 s) | `/Game/Audio/SFX/SFX_TetherTwang` |
| `SFX/SFX_HullBump.wav` | A soft rubbery "bonk" of a suit against the hull | Slot to add: on the character when they bump the hull. ATT_SFX_Small (contact) | one-shot (0.4 s) | `/Game/Audio/SFX/SFX_HullBump` |
| `SFX/SFX_SuitBreath.wav` | Calm breathing in a helmet: a slow in and out through a little valve "tick", filtered, no voice | Slot to add: 2D on the wearer only while outside; set Looping. No attenuation | **loop** (4.0 s) | `/Game/Audio/SFX/SFX_SuitBreath` |
| `SFX/SFX_SuitBreathFast.wav` | Quicker breathing for when you are adrift (F6c) | Slot to add: 2D on the wearer while adrift, in place of SuitBreath; set Looping. No attenuation | **loop** (2.0 s) | `/Game/Audio/SFX/SFX_SuitBreathFast` |
| `SFX/SFX_RadioCrackle_01.wav` | A radio squelch "kssht", variant 1 of 3 (Could) | Slot to add: on voice chat start and end while suited. 2D | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_RadioCrackle_01` |
| `SFX/SFX_RadioCrackle_02.wav` | A radio squelch, variant 2 of 3 (Could) | as above | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_RadioCrackle_02` |
| `SFX/SFX_RadioCrackle_03.wav` | A radio squelch, variant 3 of 3 (Could) | as above | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_RadioCrackle_03` |
| `SFX/SFX_CrewOutBlip.wav` | One soft vibraphone note (C6) as CREW OUT lights (Should) | Slot to add: at the console's `CrewBar` when the lamp turns on. ATT_SFX_Small | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_CrewOutBlip` |
| `SFX/SFX_AdriftBuzzer.wav` | A rasping, cheery two-tone buzzer, 1 s cycle, in step with the ADRIFT lamp (F6c) | Slot to add: looping at `CrewBar` while anyone is adrift; set Looping. ATT_SFX_Medium | **loop** (1.0 s) | `/Game/Audio/SFX/SFX_AdriftBuzzer` |
| `SFX/SFX_BeaconBeep.wav` | The suit beacon: one high "beep" a second (F6c) | Slot to add: looping at the adrift crew member's backpack `Beacon` (and 2D for them at half volume); set Looping. ATT_SFX_Medium | **loop** (1.0 s) | `/Game/Audio/SFX/SFX_BeaconBeep` |
| `SFX/SFX_TugHonk.wav` | The Gopher Recovery Tug: a cheery tugboat horn "BWAAMP-BWAAMP" (F6c; stage 11 reuses it) | Slot to add: at the tug (or the adrift crew member) when it comes. ATT_SFX_Large | one-shot (1.5 s) | `/Game/Audio/SFX/SFX_TugHonk` |
| `SFX/SFX_TugScoop.wav` | A net swish, a "boing", a little motor puttering away (F6c, Should) | Slot to add: at the tug's net at the swing. ATT_SFX_Large | one-shot (2.0 s) | `/Game/Audio/SFX/SFX_TugScoop` |
| `SFX/SFX_MalletClang_01.wav` | The mallet on the hull: a big "CLANG" with a ring, variant 1 of 3 | Slot to add: at the mallet's `Face` on each hit (random variant). ATT_SFX_Medium (contact for the swinger) | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_MalletClang_01` |
| `SFX/SFX_MalletClang_02.wav` | The mallet, variant 2 of 3 | as above | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_MalletClang_02` |
| `SFX/SFX_MalletClang_03.wav` | The mallet, variant 3 of 3 | as above | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_MalletClang_03` |
| `SFX/SFX_PlateSnap.wav` | The hull plate snapping flush: a deep magnetic "THUNK" | Slot to add: at `PlateSeat_Out` when the plate snaps. ATT_SFX_Medium | one-shot (0.4 s) | `/Game/Audio/SFX/SFX_PlateSnap` |
| `SFX/SFX_MagClamps.wav` | Four magnet clamps biting one after another, "clack-clack-clack-clack" | Slot to add: at the plate when solo mode holds it (2 s). ATT_SFX_Small | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_MagClamps` |
| `SFX/SFX_PlateBlownOff.wav` | A hiss burst and a "ploink" as the draft throws the plate off a holed zone | Slot to add: at the plate when it fails to seat. ATT_SFX_Medium | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_PlateBlownOff` |
| `SFX/SFX_RivetGun.wav` | A rivet: a battery motor whine "nnnng", a rattling "brrrt", a final "POP" | Slot to add: at the gun's `Muzzle` for each 1.5 s rivet. ATT_SFX_Medium | one-shot (1.5 s) | `/Game/Audio/SFX/SFX_RivetGun` |
| `SFX/SFX_RivetDone.wav` | The last rivet: a satisfying clank and a cheery "ding" | Slot to add: at the plate at Fixed. ATT_SFX_Medium | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_RivetDone` |
| `SFX/SFX_Scrape.wav` | A rubber blade dragged over glass: a squeaky "squeeeak" | Slot to add: at the junk piece's `ScrapePoint` on each stroke. ATT_SFX_Small | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_Scrape` |
| `SFX/SFX_JunkPeel.wav` | A sticky "thwip" and a fading tumble "whup-whup-whup" | Slot to add: at `ScrapePoint` on the third stroke. ATT_SFX_Small | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_JunkPeel` |
| `SFX/SFX_PryCreak.wav` | Metal groaning while bent back: a slow creak with pitch bends | Slot to add: looping at the pod's `Kink` while pried; set Looping. ATT_SFX_Medium | **loop** (1.0 s) | `/Game/Audio/SFX/SFX_PryCreak` |
| `SFX/SFX_PodClunk.wav` | The pod back in line: a big "KA-THUNK" | Slot to add: at `Kink` when the pry completes. ATT_SFX_Medium | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_PodClunk` |
| `SFX/SFX_DishClunk.wav` | The dish dropping into its cup: a "CHUNK", then a little rising "bloop-bleep" (it is alive) | Slot to add: at `DishSeat` on the snap. ATT_SFX_Medium | one-shot (0.9 s) | `/Game/Audio/SFX/SFX_DishClunk` |
| `SFX/SFX_LanyardBonk_01.wav` | A dangling tool bonking the hull: a hollow "tonk", variant 1 of 2 | Slot to add: at the tool when its dangle hits the hull (at most every 0.4 s). ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_LanyardBonk_01` |
| `SFX/SFX_LanyardBonk_02.wav` | A dangling tool, variant 2 of 2 | as above | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_LanyardBonk_02` |

Reused: `SFX_ButtonPress` (the CYCLE button), `SFX_WrenchRatchet` and `SFX_BoltClunk` (bolting pods and the dish),
`SFX_BoxSparks` (the dish cup's sparks, Small), `SFX_PAChime` (PA lines).
**Volume starts:** CycleOut / CycleIn 0.7, ReelRatchet 0.4, ReelPayout 0.3, SelfReel 0.4, RailHands 0.3, SuitBreath 0.25,
SuitBreathFast 0.3, AdriftBuzzer 0.4, BeaconBeep 0.35, PryCreak 0.5; everything else 1.0. Loudest: the hatch, the tug honk,
the mallet; quietest: breathing, the rail hands, the reel ticking.
**PA lines** (`PAChime` then the subtitle, ArtStyle open question 14), verbatim from the plan:
- At Arrival (nav mode Docking) with anyone outside: "All spacewalkers, return to the ship."
- The first time a hatch opens in a mission: "Gopher Spacelines reminds you: the tether is not optional. It is, however,
  not included."

## Signage and labels

| Where | Instruction (big) | Joke (small) | Colours | Section |
| --- | --- | --- | --- | --- |
| Inner door, hold side | AIRLOCK | WIPE YOUR FEET (ON THE WAY BACK IN) | Ink on cream | 2 |
| Room, aft wall | AIRLOCK 1 | HOLD YOUR BREATH? NOT NECESSARY. PROBABLY. | Ink on cream | 1 |
| CYCLE panel | CYCLE; SEALED / CYCLING / OPEN | PRESS ONCE. PATIENCE IS FREE. (taped card) | Ink on cream; cream on Ink | 4 |
| Plate rack | HULL PLATES | ONE SIZE FITS MOST | cream on slate | 5 |
| Hull plate | REPLACEMENT HULL PLATE | FITS MOST SHIPS. MOSTLY. | cream on slate | 5 |
| Suit locker | SPACE SUITS; 1, 2 | ONE SIZE FITS ALL ALIENS.\* / \*MOST | Ink on cream | 6 |
| Porthole card | WINDOW BEHIND LOCKER. | VIEW AVAILABLE ON REQUEST. | Ink on cream, Regolith tape | 6 |
| Reels | REEL 1 / REEL 2; FREE / LOCK; LINE | - | Ink on cream | 6 |
| D-rings | CLIP ON; 1, 2 | THE TETHER IS NOT OPTIONAL. | Ink on cream | 7 |
| Tool board | OUTSIDE TOOLS + G badge | HOLD ON TO TOOLS. AND SHIP. | Ink on cream | 13 |
| Mallet | THE PERSUADER | - | Ink on walnut | 14 |
| Rivet gun | (battery band) | BATTERY NOT INCLUDED. THIS ONE WAS. | Ink on cream | 14 |
| Scraper | JUNK-B-GONE | - | cream on teal | 14 |
| Pry bar tag | PRY HERE | (NOT HERE) | Ink on cream | 14 |
| Riveted plate | INSPECTED + green done sticker | - | Ink stamp | 15 |
| Banged-out dent | OK + tick (chalk) | - | Regolith on cream | 15 |
| Outer hatch, outside | AIRLOCK (NEW!) | PLEASE KNOCK | Ink on cream | 3 |
| Hull | GOPHER SPACELINES (placeholder), GS-112 | - | Ink on cream | 10 |
| Wings | NO STEP | - | Ink on cream | 10 |
| Rail ends | END | - | cream on slate | 9 |
| Dish | GIBBY-VISION + G badge | - | Ink on cream | 18 |
| Nose window frame (Should) | REGLAZED | - | Ink | 19 |
| Tug | TUG 7 + G badge | (the butterfly net) | Ink on cream | 21 |
| Crew bar | CREW OUT / ADRIFT | - | cream on Ink | 11 |

## Swatches and materials

**No new palette cells** (cells 0-26). Used: `HullCream`, `PanelSlate`, `ShuttleOrange`, `CabinTeal` (rail bands, scraper,
lanyard, belt, the player stripe placeholder), `Ink`, `ChromeTrim`, `WalnutVeneer` (mallet, locker), `Regolith` (tape, chalk,
cable bands, net), `StationPanel` (the banged-out facets), `Starlight` (frost, ice, the chest lamp's glow), `EarthSky` (frost),
`DeepSpaceGlass` (porthole discs). Reserved, meaning only: `HiVisYellow` (rails, the wheel, the CYCLE button, crank knob and
lever ball, pull bars, the D-ring, tool grips, plate and dish handles, the rescue handle: use or grab this); hazard stripe (the
hatch ring and sills: moving machinery); `GoGreen` / `GoGreen_Lamp` (SEALED, seal "safe", the reel dial's home band, the done
sticker); `HazardRed` / `HazardRed_Glow` (OPEN, seal "vacuum", the beacon, ADRIFT, the reel dial's end band, the wrist strip's
end and beacon chips); `SignalBlue_Glow` (CREW OUT, the home lamp: information and the waypoint). Glows: `ShuttleOrange_Glow`
(CYCLING: caution), `Starlight_Glow` (the chest lamp, the tug's dome), sparks as F3.
**Conditional:** `SignalBlue_Lamp` (cell 27, `#2F6FE0`) only if the CREW OUT lens fails its lamp test (section 11).
**Materials:** everything on `MI_Palette`; lit lenses and spark meshes on `MI_Palette_Lamp` (import `LAMPS` += the `_On`
lenses of sections 2, 3, 4, 8, 11); glass on `M_Windshield_Glass` (material slot 1) for the helmet bubble, the inner door's
porthole and the tug's bubble (ArtStyle "EVA (F6)": the glass exception widens to these).

## Pass tests

### 20.1 Renders (pipeline-artist; art-director reviews before anything is placed)

- `Renders/20_EVA_Airlock.png` + `_Gray`: the room from the inner door and from the hatch; the hold side with the door, the
  twin panel and the EVA station; the door shut, open, and the frost steps 1-3 through the porthole from the hold; the hatch
  shut and open from inside and outside; the CYCLE panel with each lamp lit; the seal lamps both states; the locker full,
  with suit 1 out, and empty; a reel at home and at the end of the line, lever FREE and LOCK.
- `Renders/21_EVA_Suit.png` + `_Gray`: a mannequin in the suit, front, side and back, at 1 m and at 15 m on a Deep Space card
  and on a Hull Cream card; the beacon lit and off; the silhouette sheet (suited crew, a bubble-helmet passenger for contrast);
  `T_UI_HelmetFrame` over a 16:9 frame of the hold with the crosshair and the wrist strip mock-up.
- `Renders/22_EVA_Exterior.png` + `_Gray`: the whole ship from above, from the port side and 3/4 front, with the rail network
  (the sketch's lengths printed); from the hatch looking forward along the port flank; from a cabin porthole down at the wing
  and pod; from 20 m out on a Deep Space card; the `PilotEye` 90 deg view with the nose cone, the windshield sill rail and the
  crew bar (nothing on the glass; the crew bar's sightline); the outer plate states side by side with the dent steps 1.0 to
  0.2; the pod intact, broken, mid-pry, fixed; the dish seated, hanging, fixed; the nozzle states.
- `Renders/23_EVA_Tools.png` + `_Gray`: the tool board full and empty; each tool 3/4 and side-on at one scale; the
  silhouette sheet; the hull plate held edge-on in a 90 deg first-person frame with the crosshair, and each tool at its hold
  offset; frozen stills of the suit puff, cycle hiss, hatch burst, rivet sparks, rivet done, mallet clang, junk peel and leak
  out on a cream card and a space card.
- README: every grabbable prop's bounding radius and mass, the rail network's measured lengths once placed.

### 20.2 In game (editor-operator, with F6a/F6b placement and the 2-player tests; colour and grey shots for art-director)

1. **Airlock from the hold:** door, wheel, AIRLOCK sign and the EVA station found from the cargo door end within 2 s, in grey;
   the frost visible through the porthole at 3 m during a cycle; the seal lamps and the twin panel read at 2 m.
2. **Lamp test** (each `_On` lens: strongest channel kept, not white) for SEALED, CYCLING, OPEN, the seal pair, the beacon,
   CREW OUT and ADRIFT, at the room's, the hold's, the deck's and the outside exposure; CREW OUT steady beside ADRIFT blinking,
   told apart in grey within 2 s.
3. **Outside exposure:** from the rail by the hatch and from the nose ring: Hull Cream sunlit 215-235 (not 255), the shade
   side at or above 110, Deep Space blue-highest; the same plate seen from a cabin porthole within 20 grey of the EVA view.
4. **Rails:** from the open hatch, the hatch rail and the port flank read in grey within 2 s; the measured path to every job
   under 22 m (report each); no rail crosses a plate square, a porthole or the glass from `PilotEye`.
5. **Suit:** a suited client seen from the host at 2 m and 15 m (against the hull and against space): egg helmet, tanks, the
   number; the beacon's 1 Hz while adrift; the owner sees only the helmet frame and the wrist strip, nothing over the crosshair.
6. **Jobs:** a dent's five steps visible from the rail; a plate's snap with no jump, rivets one by one, the swap at Fixed
   with no jump over 0.5 cm; a leak's `NS_LeakOut` seen before the plate is tried; the pod turning back over 3 s on both
   screens; the dish's orange key lining up at arm's length; junk lifting per stroke and tumbling away.
7. **Tools:** each tool reads at 3 m against the hull in grey; a dropped tool dangles and bonks; the hull plate carried
   edge-on leaves the crosshair clear.
8. **Hatch capsule check:** a suited pawn floats in and out of the hatch without snagging, at the centre and 20 cm off it.
9. **Budget:** worst case on screen outside (the hull, rails, two suits, a job with effects): report tris and particles.

## Build plan for pipeline-artist

> **Superseded (ship layout, 17 Dec 2026):** item 3's `CrewBar` socket position is replaced (see section 11's note).

1. **New section "12. EVA"** in `build_first_playable.py` (`SECTION = 'EVA'`, `--only EVA`), in three blocks you can export
   apart (`--only EVA --part a|b|c` if that helps): **a** the room set, lenses, panel, rack, hull plate, D-ring, locker and
   suit-on-hook, reels, tether, suit parts, rail kit, the exterior hull set, pods' root and tip, mast, dish and cable, the crew
   bar and lenses; **b** the tool board and tools, lanyard coil, rivet, riveted plate, banged-out decal, outer plate states and
   crater, crumple, pod collar, splint, bolt, antenna wires and tape, nozzle broken and scorch, reglazed (Should); **c** the
   tug (Should). One hull-plate function shared by the prop and the riveted plate.
2. **DamageZones change:** add `PeelEdge` and `ScrapePoint` to the three `SM_Zone_Junk_*` (geometry unchanged); export only
   those FBX (the scratch-folder method in `Docs/Gotchas.md`).
3. **FlightDeck change:** the console socket `CrewBar` at deck (-0.08, +0.27, 1.06); every other socket unchanged.
4. **Textures:** `T_UI_HelmetFrame` (Pillow, beside `build_repair_textures.py`).
5. **Import set `--set EVA`** (`--set EVA_a`, `_b`, `_c` if split): the meshes, `LAMPS` += the `_On` lenses, the glass slot on
   the helmet, the door leaf, the tug and the porthole glass of the hull; socket scale and roll fixed as usual; report
   `import_report_EVA.txt`.
6. **Sounds:** the rows above in `synth_sfx.py`'s `SOUNDS` table; run it; the Audio README regenerates.
7. **Renders** 20-23, then the README section "EVA" (assets, pivots, sockets, frames, state maps, bounding radii and masses,
   Niagara specs for editor-operator, departures). Art-director reviews the renders before editor-operator places anything.

**Budgets (tris):** room 3,500; inner door frame 1,500, leaf 900, wheel 400, frost 80/120/160; hatch frame 1,400, leaf 1,200;
CYCLE panel 900, button 150; lenses 80-100 each; plate rack 600; hull plate 700; D-ring 250; locker 2,500, suit-on-hook 3,000;
reel body 900, drum 300, crank 200, lever 150, needle 30, number 30; tether segment 80, hook 150; helmet 1,800, backpack 1,500,
chest box 600, chest lamp 60, beacon 60, belt 700; rails 90-450; hull 6,000, nose 1,500, wing 600 (x2), fin 800, blister 1,500,
nozzle 1,200 / broken 1,500, mast 400, outer plate 300-1,000, crater 200, crumple 150; pod root 400, tip 1,200, collar 250,
splint 150, bolt 40; dish 900, cable 48 a metre, wires 120, tape 80; crew bar 300 + 4 lenses; tool board 2,000, mallet 600, rivet
gun 1,400, scraper 500, pry bar 400, lanyard 96, rivet 40, riveted plate 650, banged out 200, reglazed 300; tug 2,500.
**Drawn at once:** the exterior with rails (about 40 m of rail) under 22,000; a suited crew member under 5,000; the airlock
room with everything in it under 14,000.

## Notes for the other agents (not pipeline-artist's work)

- **gameplay-coder:** the seal lamp and CYCLE ladder logic (sections 2, 4); the wheel spin (2 s, three turns); the frost
  steps (30 / 60 / 90 % of the cycle); the locker's suit-on-hook show/hide; owner-no-see on the suit parts; the chest lamp and
  the 1 Hz beacon; the crew bar logic and buzzer; the wrist strip and `T_UI_HelmetFrame`; reel needle `135 - 270 x (1 - line /
  2,500)`, drum turn per 107 cm, crank spin, lever positions; the hull plate's three looks (edge-on carry, turn to face, snap)
  and the Fixed swap order (`NS_RivetDone`, hide the prop, `_Intact` + `SM_ZoneOut_RivetedPlate`); the dent steps by crater
  scale (1.0 / 0.8 / 0.6 / 0.4 / 0.2); a **`FixedBy`** value per zone (Rivet, Mallet, Bolt) so the inside shows `_Riveted` or
  `_Intact` and the outside the riveted plate or the banged-out chalk; junk lift 10 deg per stroke then `NS_JunkPeel`; the
  dish and pod state tables (sections 17, 18); `NS_LeakOut` while Holed and not held; sound slots and the outside sound mix;
  the two PA lines; the tug's motion (Should).
- **physics-netcode:** the hatch capsule check (section 3); collision on the exterior pieces (section 10) and the F4 hit
  capsule (the pods and the blister stick out of it); rails grab against the spline (no mesh collision); the tether drawn
  with `SM_Tether_Segment` (axis X) from the D-ring's `Ring` to `TetherPoint`; the lanyard coil (60 cm) from each tool's
  `Lanyard` to a belt clip; the dish cable (3 m) with `SM_Antenna_CableSegment`; the pod's tip turning about `Kink` from the
  replicated pry progress; masses and CCD per prop; the hull plate's turn-to-face and snap.
- **editor-operator:** placement in `Lvl_CargoRun`, folder "Airlock" (room at the AF origin, the EVA station in bay -700, the
  hold-side panel; the `ShipExt` actor at world (0, -400, 35)); the rail network (section 9) and its measured lengths; job
  points at each outer plate's `JobPoint`; the exterior exposure and fill light (20.2 step 3); the Niagara systems of sections
  3, 12 and 20; the mannequin sockets (`HelmetSocket`, `BackpackSocket`, `ChestSocket`, `BeltSocket`); the console's crew bar;
  the 20.2 checks with colour and grey shots. Check that the stage 9 reserved wall area stays empty.

## The joke

The promise: a gleaming airlock with a big round vault hatch, two space suits on display like a department store, a ray
gun that rivets, a mallet called The Persuader, a radar dish called Gibby-Vision. The reality, small and never on a handle,
a lamp or a hole: the airlock is a bolt-on module marked NEW!, the suit locker stands in front of a window, the suits fit all
aliens (most), the tether is not optional but not included, the rivet gun's battery is not included (this one was),
hull plates fit most ships (mostly), a dent fixed with a mallet gets a chalk "OK", the dish goes back on with tape, a fixed
thruster keeps its crumple and a splint, and the Recovery Tug arrives with a butterfly net.

## What to avoid

- Modern space kit: white NASA suits, gold visors, black glass, LED strips, hologram HUDs, glowing suit seams.
- Hi-Vis anywhere but grips, handles, rails, the wheel, the button and the D-ring; Signal Blue on anything but the crew lamp and
  the home lamp; amber or blue lamps that blink.
- Tools in Hull Cream (they vanish into their own halos) or two tools in one colour.
- Realistic damage, soft smoke, glowing smoke, gravity on outside effects, effects that strobe (3 Hz cap).
- A rail across a porthole, a plate square or the windshield; a held tool or plate covering the crosshair or the job.
- A tether that looks like a physics rope (it never wraps or collides).
- Anything on the exterior that is pure black or pure white.

## Clashes with the plan and earlier briefs (and how this brief settles them)

1. **Plan "a round door with a wheel".** A 100 x 200 stadium (call 2): a walkable circle does not fit the 2 m bay.
2. **Plan "chest lamp blinks amber while unclipped"; "CREW OUTSIDE flashing with a buzzer".** Only red lamps blink, and
   orange never does: a steady Starlight chest lamp plus a red triangle beacon at 1 Hz; a steady blue CREW OUT plus a red
   ADRIFT lamp at 1 Hz with the buzzer (call 5).
3. **Plan "suit locker beside the inner door; reel on the hold side of the inner door".** Both in the next bay as one EVA
   station (call 3).
4. **DamageZones section 9 "Fixed: a 70 x 70 plate with 12 rivets matching the inside's 12 tails".** The plan's 1 m plate and
   four rivets (call 8). The inside `_Riveted` tails stay as built; nobody sees both faces at once.
5. **DamageZones section 9 "Bent pod: a different mesh, not a rotation".** The tip turns about a kink with a crumpled collar
   (call 11), because the pry moves it back over 3 s.
6. **DamageZones section 9 "outer plates at the same position".** Kept (+-10 cm); the outer plates are 120 x 100 access
   plates, not copies of the 180 x 103 inside panels, so the Hold plate clears the blister.
7. **DamageZones state map "Fixed = `_Riveted`".** Fixed by mallet shows `_Intact` inside and `_BangedOut` outside; needs a
   `FixedBy` flag (call 10).
8. **Plan "Fixed swaps in the clean windshield" after riveting a hull plate on it.** Kept, covered by `NS_RivetDone`, with a
   riveted gasket (Should) as its history.
9. **F4 hit capsule r 3.2 m, 15 m long.** The pods sit 4.3 m off the axis and the blister 4.9 m; the ship is 15.1 m long
   (tail lip to nose tip). physics-netcode decides whether to widen the capsule or add pod spheres.
10. **Plan "Content needed" cites `Docs/Art/HazardsEVA_Brief.md` for the CREW OUTSIDE lamp.** That file never existed; the
    lamp is section 11 here and the plan's reference now points to this brief.
11. **Plan "Hi-Vis yellow rails with Cabin Teal bands".** Kept, plus the slate track (call 4).
12. **Plan "the wrench" on the outside tool board.** A second wrench's home is built; whether the ship has one is a design
    call (see Open questions).

## Open questions

Recorded in `Docs/ArtStyle.md` "Open questions for Jake" 16 (the F6 art calls above, to overrule) and 17 (player colours: two
suits now exist; until decided they are numbered 1 and 2 and carry a Cabin Teal stripe where the player colour goes).
For game-designer / gameplay-coder, not blocking the build: a second wrench on the outside board or one shared wrench; the
`FixedBy` flag; whether the nose Fixed keeps a riveted gasket (Should) or comes back spotless; whether the tug mesh (F6c
Should) waits for stage 11.

## Review 1: F6a renders (art-director, 17 Dec 2026)

> **Superseded (ship layout, 17 Dec 2026):** fix 1's frame rule stands for every rail on the new network. Fix 4 (round the cab face) is superseded by the new nose cone (ShipLayout_Brief section 11). Fixes 2, 3 (rebuilt for the r 32 hold portholes in L2), 5-10 stand.

Renders `Art/FirstPlayable/Renders/20_EVA_Airlock`, `21_EVA_Suit`, `22_EVA_Exterior` (+ `_Gray`), against this brief and
`Docs/ArtStyle.md`. The values above are already updated to these rulings.

### What passes

- **Airlock room and hold side:** the room reads as "the hold, smaller". The Hi-Vis wheel on its slate disc, the slate
  surround, the hazard sills, the AIRLOCK sign and the walnut EVA station all read in grey from the hold. The plate rack
  (upright plates, Hi-Vis handles) and the D-rings with CLIP ON pass.
- **Outer hatch:** the striped ring with the orange-ringed G leaf is the busiest thing on the exterior; the open leaf
  standing off the blister and the blue home diamond read as "home".
- **CYCLE panel:** SEALED / CYCLING / OPEN are told apart by shape in grey; the taped joke card is in place.
- **Suit:** helmet, ear discs, twin tanks, the big 1 / 2 and the beacon read at 4 m and 15 m on both cards. The silhouette
  sheet passes (suited vs bubble-helmet passenger never alike). The body is a stand-in cone: judge it on the mannequin in game.
- **Exterior:** fin with badge and GS-112, delta wings with NO STEP, pods with their P / S and orange noses, the nozzle, the
  livery stripe and the porthole row read. Crew bar sightline (2.8 deg) passes.
- **Departures accepted:** blister to Z 300, shell-slab collision, the rail route changes (hoop X 430, spine at 100 deg, pod
  spurs X 775, sill rail Z 68, engine bay spur Y +213), one wing mesh, the flat engine bay plate, rack 46 deep with upright
  plates, mirrored reel bodies, CREW OUT diamond 3.8, two-sided frost, no glints on the door glass, the flat cab face (with
  fix 4).
- **Budget (producer's call, agreed):** standoffs every 100 cm. Auto LOD1 at 50 % on `SM_GrabRail_Tube` and
  `_Straight` only, switching at screen size 0.03; **no LOD on `_Standoff`** (28 tris: a 50 % reduction breaks it): give it
  a max draw distance of 2,500 cm instead.

### Fixes for pipeline-artist (ranked)

**Must-fix before the editor import:**

1. **Hatch rail frame bug.** In render 22's "from the hatch forward" tile, below the AIRLOCK stencil, one rail piece is
   turned about 90 deg about its own axis: the slate track stands beside the tube as a raised bar, the standoffs stick out
   sideways, and the upper end is a bare pointed cap. In `eva_rails()` every piece's frame must have +Z = the surface normal
   under it (on the blister's r 35 corner, the fillet's normal), the track flat on the surface 2 mm proud. Every run end that
   is not the D-ring, a junction or a corner ends in `_EndHoop`; no bare tube ends. Add a close-up render of `RailStart`.
2. **Rails in grey.** Measured in the grey render, the sunlit hull is 151 and the tube 129: the shaded tube is no lighter
   than the hull, so the rail only reads where the tube lies over its dark track. At 12.5 cm standoff the tube leaves a
   10 cm track at view angles over about 22 deg. On every rail piece: **track 16 cm wide** (holds to about 33 deg);
   **`CabinTeal` bands every 25 cm** (6 wide, centred at X 12.5, 37.5, 62.5, 87.5 on the 1 m pieces, every 25 cm of arc on
   the curved ones), so the tube is a yellow / teal dash (202 / 97 grey) that reads on cream and on space wherever it
   projects; **tube 8 sides** (was 12) so the extra band loops cost nothing (`_Tube` stays at or under 140 tris). Pass: in the
   grey port-flank close-up and the side view, every rail run is found as a dashed line, including where it crosses the
   orange stripe.
3. **Frost: crystals, not a ring.** Now each stage is one pale annulus with a star-shaped hole, so it reads as a pale ring
   round a dark centre, and the dark star is the shape you see. Rebuild from separate pieces, with glass showing between
   them; the clear middle is round, never a star:
   - `_1` (about 25 %): 6 `Starlight` six-point flakes (outer r 2.2, inner r 0.9) centred at r 10.5 every 60 deg, and 6
     `EarthSky` fronds between them (triangles, base 2.0 on the rim, 3.5 long, pointing at the centre).
   - `_2` (about 55 %): an `EarthSky` film from the rim to r 7.5 whose inner edge is a 12-tooth sawtooth (teeth 2.0 deep),
     the six rim flakes on it, and 6 more `Starlight` flakes r 1.5 at r 7 on the teeth.
   - `_3` (about 90 %): the film to r 4 with a 12-tooth inner edge round a **round** clear middle r 4, 12 flakes r 2.2 at
     r 10.5 and r 7, and 6 flakes r 1.2 at r 5.
   - Flakes sit 0.5 mm in front of the film (`Starlight` 243 on `EarthSky` 189 grey: the frost has a pattern, not a flat
     tone). Two-sided as built. Budget up to 400 tris for `_3`. Re-render the frost tiles with the room behind the glass
     lit (or a Hull Cream card behind it), because that is what the hold sees in game.
4. **Nose: round the cab face.** The flat cab face plus chin bullet reads as a bus or tram front, not the 60s bullet nose
   ("The shuttle, from the board"). Keep the cab face (the windshield stays clear) but: a **fillet r 60, 4 segments**
   where the cab face meets the hull, all round (top, sides and bottom); the chin bullet **blended into the face's lower
   edge** with no step, one continuous rounded lower nose from the sill (Z 68) to the tip (X 1,372, tip radius 25). The
   chrome ring at X 1,190 stays. Re-run `EVA PILOTEYE` (must print 0) and `EVA RAIL`, and move the nose ring and the sill rail
   onto the new surface. Do this before import, because those two rails sit on it.
5. **Dish: a dish, not a clock.** It reads as a flat disc, and the Ink struts and small rim letters read as clock hands
   and ticks. Bowl 20 deep (was 12), smooth-shaded, a `ChromeTrim` rolled rim (torus r 1.5), struts `ChromeTrim` r 0.8,
   feed rod r 1.5, feed horn a cone r 5 x 8 with an `Ink` mouth, the bowl tilted 20 deg up on its yoke (the spigot, `DishSeat`
   contract and sockets unchanged), GIBBY-VISION moved to a `HullCream` plate 30 x 8 on the bowl's back above the handle
   (Ink, cap 5). Budget 1,000. Pass: from the 3/4 front and from the spine rail the bowl's depth shows as a shaded ellipse.

**Can wait for the in-game review:**

6. **Locker halos.** The "suit missing" halo is a plain rounded slab. Make it the suit's real outline (egg helmet over the
   tank pair) offset 1.2 cm, as the F5 halo rule says. "Missing" already reads, so this is polish.
7. **Reel drum and walnut noise.** The drum's bands and the cabinet side show a scribbled noise in render 20. If it is
   preview shadow noise, ignore it; if two band faces overlap (z-fighting), fix the overlap. Check it in game.
8. **Chest box.** Its two chrome knobs read as a pair of eyes on the chest. If players read a second face in game, move
   both knobs to the box's right half at r 2.5 and r 1.8.
9. **In game (editor-operator, brief 20.2):** the helmet frame (neck ring and glints visible, nothing over the crosshair);
   the seal lamps and the twin panel at 2-3 m; exposure outside (Hull Cream 215-235, shade at least 110, space
   blue-highest); the CREW OUT lamp test; the suit on the real mannequin.
10. **PilotEye re-render after F4 merges:** render 22's deck still shows the ON ORDER plates and a blank threat bar
    (this branch has no F4 scope). Check the crew bar beside the real threat bar and the seated HUD placement then.

## Helmet view v3 (art-director, 18 Dec 2026)

Jake: the helmet frame "looks too cartoonish. either remove it or make it look like the actual rim of the helmet". The
fix is to make it the real rim. The cream band, the rivets and the ear discs were graphics drawn on the screen, so the
frame read as a sticker. v3 is what an eye actually sees from inside a bubble helmet: the glass edge darkening in the
corners, the neck ring as a soft dark shape just under the chin, and one faint glint on the glass. All of it is out of
focus, because it sits a few centimetres from the eye.

**Mock-up:** `Docs/Art/HelmetView_v3_Mock.png` (and `_Gray`): the current frame on the left and v3 on the right, over a
bright hold and the open-door starfield. `HelmetView_v3_Mock_Crop.png` is the bottom-left corner at full size.
`HelmetView_v3_Frame.png` is the v3 texture itself, built by `Docs/Art/helmet_view_v3_mock.py`; all the numbers below
are at the top of that script.

**Approach: a better texture, not a mesh on the camera.** Reasons:
- **No parallax to gain.** The helmet moves with the head, and the camera is the eye inside the helmet, so a real rim
  mesh would stay fixed on screen exactly as a texture does.
- **The blur is the look, and a mesh can't do it cheaply.** A mesh 5-15 cm from the eye renders sharp unless
  depth of field is turned on, which also blurs the hands and the tools. A soft-edged mesh needs an opacity texture
  anyway.
- **Real lighting would undo the fix.** In sunlight a lit cream or chrome ring flashes bright, which is the "band on
  the screen" look again, and it would fight the HUD for value contrast.
- **The near plane and the FOV.** The ring sits at or inside the 10 cm near clip, and its screen size would change
  with the FOV and the aspect ratio. The texture is set in screen fractions and holds at 16:9, 16:10 and 21:9.
- **Owner-no-see stays simple.** `SM_Suit_Helmet` stays hidden from its wearer, and there is no second helmet
  to keep in sync with the suit colour.

**Pipeline-artist: `T_UI_HelmetFrame` v3** (edit `Art/FirstPlayable/build_eva_textures.py`; still 1920 x 1080 RGBA,
straight alpha, UserInterface2D, no mips; screen fractions u and v run from -1 to 1 with the centre at 0):
1. **Delete** the Hull Cream neck-ring band, its Ink edge line, the eight rivets and both ear discs.
2. **Glass edge (the vignette):** `Ink`, on the same ellipse as now (semi-axes 1.04 x 1.10). Clear inside r 0.80;
   smoothstep (eased, exponent 1.3) to full strength at r 1.22. Full strength is **92 % alpha, never solid.**
   Measured: top middle 7 %, side middles 18 %, corners 92 %.
3. **Neck ring:** a soft dark hump along the bottom. It is **highest in the middle**, because the front of the ring is
   in front of the chin, and it falls toward the sides.
   - The top edge sits 7.0 % of the height up at the centre and 3.5 % at the side edges:
     `h(u) = 0.070 - 0.035 u^2`.
   - Fill it opaque, then Gaussian-blur only its alpha, **sigma 14 px** (about 36 px from 10 % to 90 %).
   - Colour: `Ink`. The top 40 % of the band shades toward `PanelSlate` by up to 60 %, for the ring's inner face.
   - Measured at the centre (reference `HelmetView_v3_Frame.png`, x 960): 5 % alpha at 0.908 of the height, 50 % at
     0.929, 98 % from 0.956. At 0.905 it is 3 %, at 0.925 it is 40 % (corrected 18 Dec; the first text rounded wrong).
4. **Lip:** a `ChromeTrim` seam 6 px thick, 10 px under the ring's top edge.
   - 45 % alpha at the centre, smoothstepped to nothing by |u| 0.65.
   - Gaussian sigma 7 px.
   - It is the chrome rim of the ring catching light, out of focus. It must stay a soft lift, never a line.
5. **Glints:** two `Starlight` arcs on the visor ellipse, upper left (the two the helmet mesh shows outside).
   - Arc 1: r 0.875, 0.016 wide, from 204 to 232 deg, peak 22 % alpha, sigma 5 px.
   - Arc 2: r 0.905, 0.007 wide, from 210 to 226 deg, peak 14 % alpha, sigma 3 px.
   - Both taper to zero at the ends (sine along the arc).
   - Angles are measured as in the current builder: x = cos, y = sin, with y running down.
6. **Draw order:** ring, lip, vignette, glints. Blur the alpha only (colour fields stay flat) so no fringes come in from
   the transparent middle.
7. **Checks** (replace the current asserts):
   - Alpha is 0 in the middle 60 % x 60 % (kept).
   - Alpha is 0 inside the r 0.80 ellipse above 0.88 of the height. The ring's soft top is the only thing allowed in
     the clear ellipse.
   - Alpha is 0 under the wrist strip: 0.38 to 0.62 of the width, 0.80 to 0.875 of the height.
   - Keep the HUD READ printout.
8. **Palette:** `Ink`, `PanelSlate`, `ChromeTrim` and `Starlight` only. No Hull Cream anywhere, no rivets, no hard
   edge, no straight line.

**Gameplay-coder: `UEvaSuitComponent::DrawHelmetFrame`** (`Source/ToTheMoon/EVA/EvaSuitComponent.cpp`):
- Delete the fallback rivet row (the "brass dots" loop, which is off-palette anyway) and `EvaSuitRivetCount`.
- Keep the fallback edge bands. They only show until the texture loads.
- Fix the comment to "the glass edge, the neck ring and two glints".
- The full-screen tile draw is unchanged.

**Editor-operator:** reimport `T_UI_HelmetFrame` (`import_to_unreal.py --set EVA`). Then take two suited shots at
1920 x 1080 for review:
- one inside the bright hold;
- one outside with the hull's sunlit cream filling the lower half.

**Pass test (art-director):**
- No edge shows a line.
- The ring's top edge can't be pointed to within 20 px.
- The glint is visible only against dark space.
- In grayscale, the TETHER strip and the crosshair keep the strongest contrast on screen.
- Jake's call is the real test: it should read as "I'm in a helmet", not "there is a frame".

## Review: helmet view v3 and the suit colour board, in level (art-director, 18 Dec 2026)

Shots in `Saved/Shots/CabinRefit/`: `r4_helmet_hold_1080`, `r4_helmet_out_1080`, `r4_helmet_out2_1080` (1920 x 1080),
`r4_board_wide_client1`, `r4_board_prompt_both`.

### Helmet view v3: pass
- **No edge shows a line: pass.**
  - Over the sunlit hull (`out2`, x 1100), the luma falls 250, 241, 208, 155, 101, 46, 27 from y 978 to y 1038. That
    is a 60 px ramp with no step.
  - The Chrome Trim lip shows only as a slightly lighter middle in the ramp, as it should.
  - The corners and sides are smooth gradients in all three shots.
- **The ring's top edge can't be pinned within 20 px: pass.** The 10 % to 90 % fall spans about 45 px on the bright hull.
- **The glint only shows against dark: pass.**
  - On the starfield (`out`, `out2`) it is a soft double arc in the upper left that reads as glass.
  - On the cream hold wall (`hold`) it can't be seen.
- **The strongest contrast: pass.**
  - The TETHER strip (and SUIT ON in the hold) is the crispest dark-on-light edge on screen in grayscale.
  - The ring is just as dark, but soft, so the eye goes to the strip.
  - The middle is empty (frame alpha 0).
  - The HUD draws no crosshair today: the use prompt under the centre is the aim cue, and it stays clear.
- **Style checklist:**
  - only Ink, Panel Slate, Chrome Trim and Starlight;
  - no rivets, no cream band, no straight line;
  - it reads as the inside of a helmet, not a frame.
- **Nothing to change.** Optional, only if Jake finds the bottom heavy over a bright hull: drop `RING_MID` to 0.060 and
  `RING_END` to 0.030 (pipeline-artist).

### Suit colour board (`AEvaSuitColourBoard`): fix (2 items)
Placement passes: above the SPACE SUITS cabinet and flush on the leaning wall, where the cabinet's prompt ("change it
on the board above") points.
- Board size and label pass: 50 x 36 cm, SUIT COLOUR in Hull Cream.
- The eight swatches match ArtStyle "Player suit colours" (sampled from the shot: Grape, Cobalt, Cherry, Jet Black,
  Moon White, Harvest Gold, Shuttle Orange, Avocado). Cherry is clearly darker than Hazard Red.
- The prompt "Suit colour: Grape. Change to Avocado" names the colour, which covers colour-blind players.

**A. The card shows the engine's grey checker grid, not a palette surface** (the engine cube's default material).
It reads as a missing asset. Owner: **gameplay-coder.**
- Load `MI_SuitTrim_Ink` onto `Card`. It is a flat palette colour that already exists; load it by soft path and keep
  the cube if it is missing.
- Add one Hull Cream mat behind each tile: the same cube, 10 x 10 cm, 0.5 cm proud of the card, on
  `MI_SuitTrim_HullCream`.
- Why: in grayscale, Jet Black (39) would vanish on an Ink card, and Cobalt (87) on Panel Slate. A cream mat on an Ink
  card separates all eight.
- Later, if Jake wants it dressed: pipeline-artist makes `SM_Cabin_SuitColourBoard` (beveled card, mats, letters) on
  `MI_Palette`. Not needed now.

**B. "Yours" can't be read from the front.** Standing 3 cm out versus 1.5 cm doesn't show head-on, so you can't tell
which tile is you. Owner: **gameplay-coder.** Keep the stand-off depths, and add size:

| Tile | Size | Stand-off |
| --- | --- | --- |
| Yours | 10 x 10 cm | 3.0 cm (mat 12 x 12 cm) |
| Free | 8 x 8 cm | 1.5 cm |
| Worn by someone else | 6 x 6 cm | 0.3 cm |

- Size is shape, not a signal, so the colour rule holds: no lamp, no blink, no triangle, circle or diamond.
- The tile pitch stays 11 cm (12 cm mats on the 11 cm pitch just touch the neighbours; fine).

Re-shot needed: `r4_board_wide` with two players on different colours, so one tile is yours and one is taken.
