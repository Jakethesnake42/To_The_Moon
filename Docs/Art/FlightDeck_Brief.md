# Art brief: flight deck (milestone 4F, stage F1)

> **Ship layout redesign (17 Dec 2026):** parts of this brief are superseded by `Docs/Art/ShipLayout_Brief.md` (stages L1-L3: the 26 m symmetrical ship, one rear door, the hold as the airlock, the two-seat cockpit). Each affected section starts with a **Superseded** note; where the two disagree, ShipLayout_Brief wins. Built meshes not named in a note are unchanged.

**For:** pipeline-artist. **From:** art-director, 16 Dec 2026. **Status:** built; Review 1 (end of file): pass with one
fix before import.
**Spec:** `Docs/ShipFlightDamage_Plan.md` section 1 (flight deck), section 2 (flying), stage F1 and "Content needed".
**Style:** `Docs/ArtStyle.md` ("Cockpit: simple but tactile", "Material and shader rules", "Emissive lamps keep their
hue", "Gibby placeholder"). **Kit conventions:** `Docs/Art/PassengerBoarding_Brief.md` "How to build it" (one slot
`MI_Palette`, roughness comes with the swatch, Blender metres +Z up, sibling meshes for states, `Asset.socket`, `bm_text`,
`badge`, UCX via `Asset.col()`). Everything there applies here; only differences are written below.
**Golden assets to compare against:** `SM_Cockpit_Console` and the `SM_Ctrl_*` family (`Renders/05_Cockpit.png`: the
control look, chrome bezels, chunky Hi-Vis grips), `SM_Ctrl_SeatBeltPlate` (label plates), `SM_Cabin_Seat` (seat finish
and badge), `SM_Hold_Bulkhead` (wall profile, stripe band).

**F1 only.** The Hull Status Board, the hull dial (F3) and the radar scope (F4) are not built here. Their places on the
console and the nose wall are reserved (blank plates and sockets), so F3 and F4 only swap meshes.

## Why there is a new console and a nose wall

The plan asks for a yoke, throttle, AUTO, course ball, dials and a windshield. Two things in the current kit block that:
1. **`SM_Cockpit_Console` hides the windshield.** Its instrument hood stands to 1.69 m. A seated pilot's eye is about
   1.22 m, so the hood fills the view where the windshield must be. The flight deck needs a low console (top at 1.06 m)
   with the instruments in a row under a glare shield, like a 60s airliner.
2. **There is no wall to hold the windshield.** The hold's nose end needs an end wall with a window opening.

So this brief adds `SM_FlightDeck_Console` and `SM_FlightDeck_NoseBulkhead`. The old console and the floor stick
(`SM_Ctrl_Stick`) stay in the kit but leave the flight deck. The yoke replaces the stick. The existing controls that
gameplay already uses (launch key, gyro toggle, seat belt switch and plate) are reused unchanged on the new console's
left wing. Editor-operator moves them; their Blueprints don't change.

## Frame, units and axes

- **Sizes in cm** in this brief. The build script works in metres: divide by 100.
- **Deck frame** = `SM_FlightDeck_Console`'s pivot: floor centre of the console footprint. **+X toward the nose**
  (the pilot faces +X), **+Z up**, **+Y = the pilot's left**. In Unreal, flip the sign of Y (the pilot's left is UE -Y),
  as everywhere in the kit.
- Every position in the tables is in the deck frame unless it says "local".
- **Mount sockets** for controls on a panel: +Z out of the panel toward the pilot, +X up the panel (toward the glare
  shield), the same frame as `SM_Ctrl_SeatBeltPlate`. The two exceptions (course ball, yoke) use plain deck axes and
  say so.
- **Design eye point** (seated pilot camera) = **(-90, 0, 122)**. Every sightline in this brief is checked from it. It
  is a socket on the seat (`PilotEye`). gameplay-coder puts the seated camera there and switches head bob off while
  seated, or the painted reticle (F7) stops lining up.

## Layout sketch (console from the pilot's seat)

> **Superseded (ship layout, 17 Dec 2026):** the console layout is replaced by ShipLayout_Brief section 8 and its sketch (two seats, the centre pedestal, the new hood row). The seat-eye sightline checks are replaced by ShipLayout_Brief section 7 and render 32.

```
 nose wall (x +50 .. +65)          [ HULL STATUS BOARD, F3: 120 x 35, z 206-241, tilted 15 deg down ]
                 .------------------------------------------------------------------------.
                 |   side pane      |          centre pane  (reticle F7)   |    side pane   |   windshield
                 |                  |                 (+)                  |                |   240 x 100,
                 |                  |                                      |                |   z 98-198
                 '------------------------------------------------------------------------'   mullions y +/-62
 glare shield  ==============================================================================  top z 106
 hood face     ( HULL  )   ( SPEED )      ((  COURSE BALL  ))    (  RADAR  )   ( FUEL )         centres z 89
 (z 74-104)     F3 blank     dial           Gibby on the line       F4 blank      dial
                y +82        y +42             y 0                  y -44         y -82
 main slope     launch key  gyro  belt plate   [AUTO]          |yoke|   [THROTTLE]   spare   spare
 (z 60-74)       y +88      y +72   y +60      y +34           y 0       y -36       y -66   y -88
                \___________ left wing ____/              column from          \___ right wing ___/
                                                          the floor
 knee face     walnut panel, orange stripe                                        (z 0-60)
                                       ( PILOT SEAT, pivot (-108, 0, 0) )
```

Side section (pilot on the left, nose on the right):

```
 eye (-90,122) o                                                    | glass x +60
                 \  sightline over the lip, 11 deg down             |
                  \___________________________ glare shield z 106 __|  sill z 98 (a thin chrome strip shows)
          yoke    |  hood face (instruments, z 74-104, leans back 11 deg)
          horns   |_____ main slope (22 deg) from (-40, 60) to (-8, 74)
          z 100 / |
          hub 88  | knee face x -40           console nose face x +40, 10 cm gap to the wall
   seat     column|
   (-108)   pivot (-55, 0, 0) on the floor
```

**Why this layout.** The windshield takes the whole upper view, so the pilot flies by looking out. The course ball sits
dead centre under the windshield, so a glance down finds it. Speed and the radar sit beside it (what changes fast);
fuel and hull sit at the ends (what changes slowly). AUTO is on the left, where a crew member standing beside the seat
can also reach it (the plan: anyone presses AUTO before leaving). The throttle is under the right hand. The left wing
keeps the pre-flight controls together, at least 15 cm apart, as the belt switch brief asked.

**Sightline checks (from the eye point, 90 deg horizontal FOV, 16:9):**
- Looking level, the glare shield lip is 11 deg below centre. Above it a thin strip of chrome sill shows, then
  windshield up to about 28 deg (the frame's top edge sits at the top of the view). The Hull Status Board (F3) is above the glass: look up about 20 deg.
- The instrument row is 15 to 29 deg below centre: in the lower part of the frame when level, in the middle at the
  default seated look-down. **gameplay-coder: default seated camera pitch -8 deg.**
- The yoke horn tips are at about 32 deg down: just out of frame when level, in frame at -8 deg. They never cover the
  instrument row (the row is higher in the view than the horns at every lateral angle).
- The course ball is straight ahead and below, at 0 deg left/right. Speed is 26 deg to the left, radar 27 deg right, fuel
  and hull about 44 deg (glance).

## Assets

| # | Asset | Kind | Budget (tris) |
| --- | --- | --- | --- |
| 1 | `SM_FlightDeck_PilotSeat` | static, Use target (sit) | 2,500 |
| 2 | `SM_FlightDeck_Console` | static, holds every control by socket | 2,500 |
| 3 | `SM_FlightDeck_YokeColumn`, `SM_FlightDeck_YokeWheel` | moving visuals (pitch, roll) | 600 + 1,200 |
| 4 | `SM_FlightDeck_ThrottleQuadrant`, `SM_FlightDeck_ThrottleLever` | static housing + moving lever | 900 + 400 |
| 5 | `SM_FlightDeck_AutoBase`, `SM_FlightDeck_AutoCap_Off`, `SM_FlightDeck_AutoCap_On` | base + two-state cap that sinks | 500 + 300 each |
| 6 | `SM_FlightDeck_CourseBallHousing`, `SM_FlightDeck_CourseBall`, `SM_FlightDeck_CourseBallMarker`, `SM_FlightDeck_OffCourseLamp_Off` / `_On` | housing + rotating ball + fixed marker + two-state lamp | 700 + 1,000 + 300 + 60 each |
| 7 | `SM_FlightDeck_DialFace_Speed`, `SM_FlightDeck_DialFace_Fuel`, `SM_FlightDeck_DialNeedle` | dial faces + one shared needle | 700 each + 60 |
| 8 | `SM_FlightDeck_BlankPlate` | F3/F4 placeholder cover | 450 (Review 1) |
| 9 | `SM_FlightDeck_NoseBulkhead` | static end wall with the windshield frame | 2,200 |
| 10 | `SM_FlightDeck_WindshieldGlass` | transparent panes (own material) | 200 |
| 11 | `SM_FlightDeck_DockReticle` | painted reticle, separate mesh for F7 | 400 |

Whole deck (with the reused left-wing controls) stays under **18,000 tris**. Curves: 16 segments on dial bezels, the
ball housing and the seat shell, 24 on the course ball (it rotates, so it must stay round from every angle), 12 on
grips and shafts. Smooth-shaded bevels on everything (all manufactured). No flat-faceted parts here.

Meshes go in a new section **"8. FLIGHT DECK"** (`SECTION = 'FlightDeck'`) of `Art/FirstPlayable/build_first_playable.py`
(`--only FlightDeck`), and an import set `--set FlightDeck` in `import_to_unreal.py`.

## Swatches (script key = ArtStyle name)

`HullCream`, `PanelSlate`, `ShuttleOrange`, `CabinTeal`, `Ink`, `ChromeTrim`, `WalnutVeneer`, `Starlight`, `Regolith`,
and **`EarthSky` (new palette cell)**: Earth Sky `#8ECAE6`, already in ArtStyle ("Space and sky"), now also the course
ball's upper half. Add it to `Textures/T_Palette_BaseColor.png` and `Palette.csv` as index 22 (U 0.8125, V 0.625),
satin 0.5, not metal, no emissive; `T_Palette_RMA.png` gets the matching cell.
Reserved, meaning only: `HiVisYellow` (grips, the AUTO collar: "use this"), `GoGreen` / `GoGreen_Glow` (AUTO engaged,
"safe to leave the seat"; the docking band on the speed dial), `HazardRed` / `HazardRed_Glow` (overspeed band, low fuel
band, the OFF COURSE lamp). Not used: Signal Blue (nothing here is an objective; the depot's docking collar will carry
it in F7).

Roughness comes with the swatch: Ink, Starlight, Regolith matte 0.8; ChromeTrim shiny 0.2 metal; everything else satin
0.5. The glass is the one exception (its own material, shiny 0.2).

## 1. `SM_FlightDeck_PilotSeat`

> **Superseded (ship layout, 17 Dec 2026):** mesh kept. The seat moves to deck (-108, +58, 0) (the pilot is on the left); `PilotEye` is deck (-90, +58, 122). L3 adds its teal sibling `SM_FlightDeck_CopilotSeat` at deck (-108, -58, 0).

**Purpose:** the captain's chair. Sit (Use), fly, get up. It's the promise: the best seat on the ship, in the airline's
orange, with its badge.
**Shape:** round (people, friendly). A 60s molded bucket seat with egg-chair wings at the head (refs 15, 16), on a
chrome pedestal.
**Pivot:** floor centre, the pilot faces +X. **Placed at deck (-108, 0, 0)**, socket `PilotSeat` on the console.
**Size:** 72 W x 74 D x 128 H. Pan top at 47 (the same height as `SM_Cabin_Seat`, so the seated pose carries over).
Back tilted 12 deg.

| Part | Build | Swatch |
| --- | --- | --- |
| Pedestal | Disc r 30 x 3 on the floor, then a column r 9 to the pan underside | disc `PanelSlate`, column `ChromeTrim` |
| Shell | Bucket: pan 66 x 62, back 66 W x 78 H, sides curving up to 12 cm, bevel 4. Headrest wings: the back's top 30 cm flares to 72 W and curls 8 cm forward (egg chair) | `HullCream` |
| Cushions | Pan and back pads 3 cm proud of the shell, 4 cm inset from its edge, bevel 2.5. Two horizontal tuck seams (Ink 0.6 cm grooves) on the back | `ShuttleOrange` |
| Armrests | Short pads 26 x 7 x 5 at z 65, on chrome stalks from the shell sides. The right one ends 10 cm short of the pan front (the throttle reach reads) | pad `PanelSlate`, stalk `ChromeTrim` |
| Badge | Gibby placeholder "G" badge r 6 on the back of the headrest (seen by the crew behind), and a small one r 4 on the front of the headrest centre | badge swatches |
| Chrome trim | 1.5 cm strip around the shell's front edge | `ChromeTrim` |
| **Reality** | One split in the pan cushion's front edge, taped with two crossed `Regolith` tape strips (12 x 3 each). On the shell back, under the badge, a small `HullCream` card 12 x 6, two `Regolith` tape tabs, baked Ink (cap 1.4): **"CAPTAIN"** / **"OR WHOEVER"** | as stated |

**Sockets:** `SitPoint` (5, 0, 47) faces +X (pelvis). `PilotEye` (18, 0, 122) local = deck (-90, 0, 122), faces +X.
`ExitPoint` (0, 80, 0): the stand point on the pilot's left, clear of the console wing.
**Collision:** 2 UCX like `SM_Cabin_Seat`: pan block 72 x 74 x 47 (floor to pan top), back box on the 12 deg tilt. No
collision on armrests and wings.
**Silhouette:** must not read as a passenger seat from the cabin: taller, winged head, single pedestal (passenger seats
have four legs and no wings).

## 2. `SM_FlightDeck_Console`

> **Superseded (ship layout, 17 Dec 2026):** rebuilt in place, 260 wide with a centre pedestal, the glare shield sloping 10 deg down toward the glass, and new socket positions (ShipLayout_Brief section 8). The look, profile and finish stand.

**Purpose:** holds every flight control at the right place. Square (structure), with the warm 60s living-room finish:
walnut panels, chrome trim, cream glare shield edge.
**Pivot:** floor centre of the footprint. **Size:** 200 W (Y +/-100) x 80 D (X -40 to +40) x 106 H.

**Profile (XZ, extruded along Y):** floor (-40, 0) up the knee face to (-40, 60); main slope to (-8, 74) (22 deg);
hood face to (-2, 104) (leans back 11 deg); glare shield lip (-11, 106) overhanging the hood face 3 cm, flat to
(+40, 106); nose face down to (+40, 0). The nose face stands 10 cm off the nose wall (editor-operator keeps the gap;
nothing goes in it).

| Part | Build | Swatch |
| --- | --- | --- |
| Body | The profile prism, bevel 1.5 | `PanelSlate` |
| Knee face | Inset panel 180 x 44, 1 cm proud, bevel 1. A 5 cm stripe at z 50-55 across it | panel `WalnutVeneer`, stripe `ShuttleOrange` |
| Main slope | Inset panel 192 x 32, 1 cm proud | `WalnutVeneer` |
| Hood face | Stays `PanelSlate` (dials read best on a mid-dark face). A 1 cm `ChromeTrim` strip along its bottom edge | as stated |
| Glare shield | Top surface stays `PanelSlate`. A 3 cm round-nosed lip along the pilot edge | lip `HullCream` |
| Plaque | Centre of the knee face, 30 x 6 chrome plate, baked Ink (cap 2.4) **"GOPHER SPACELINES"**, a "G" badge r 3.5 at its left | `ChromeTrim`, Ink |
| Instrument cut-outs | Round recesses in the hood face, 1.5 deep, at the socket positions below: r 13 for the dials, r 16 for the ball and the radar slot | `Ink` recess floor |

**Sockets** (all on the console, positions in the deck frame):

| Socket | Position | Frame | What goes there |
| --- | --- | --- | --- |
| `PilotSeat` | (-108, 0, 0) | deck axes | `SM_FlightDeck_PilotSeat` |
| `YokePivot` | (-55, 0, 0) | deck axes | `SM_FlightDeck_YokeColumn` (on the floor in front of the console) |
| `CourseBall` | (+6, 0, 89) | **deck axes, no tilt** | housing, ball, marker (the ball centre) |
| `Dial_Speed` | hood face, y +42, z 89 | panel frame | `SM_FlightDeck_DialFace_Speed` + needle |
| `Dial_Fuel` | hood face, y -82, z 89 | panel frame | `SM_FlightDeck_DialFace_Fuel` + needle |
| `Slot_HullDial` | hood face, y +82, z 89 | panel frame | F1: `SM_FlightDeck_BlankPlate`. F3: the hull dial |
| `Slot_Radar` | hood face, y -44, z 89 | panel frame | F1: `SM_FlightDeck_BlankPlate` (big). F4: the radar scope |
| `Auto` | slope, y +34, halfway up | panel frame | AUTO base and cap |
| `Throttle` | slope, y -36, halfway up | panel frame | throttle quadrant and lever |
| `LaunchKey` | slope, y +88, halfway up | panel frame | existing `SM_Ctrl_LaunchKey_Base` + key |
| `GyroToggle` | slope, y +72, 8 cm up the slope | panel frame | existing `SM_Ctrl_Toggle_Base` + arm |
| `SeatBeltPlate` | slope, y +58, 6 cm down the slope | panel frame | existing `SM_Ctrl_SeatBeltPlate` + toggle + lens |
| `Spare_1`, `Spare_2` | slope, y -66 and y -88, halfway up | panel frame | empty in F1 (lamp test, F5/F7 controls) |

Check in the render that the gyro toggle, the belt plate and the launch key are at least 15 cm apart centre to centre;
move them along the wing if the plate is too wide.

**Collision** (see the Gotcha on the old console: one big box hid the controls from the Use trace): 3 UCX that stay
2 cm **under** every panel surface, so controls stick out above them:
- knee block X -40 to +40, Z 0 to 58;
- slope wedge, a convex hull following the main slope 2 cm below it;
- hood block X -4 to +40, Z 58 to 106.

## 3. Yoke: `SM_FlightDeck_YokeColumn` and `SM_FlightDeck_YokeWheel`

> **Superseded (ship layout, 17 Dec 2026):** meshes kept; `YokePivot` moves to deck (-55, +58, 0). No copilot yoke (Jake, 17 Dec 2026).

**Purpose:** the pilot's two-handed control. It must look like the thing you hold to fly, read from the cabin door
("someone is flying"), and move a lot so other crew can see the pilot's input.
**Style:** a 60s airliner ram's-horn yoke on a floor column. Round grips (friendly), chunky.

**Column** (`SM_FlightDeck_YokeColumn`): pivot at the floor boot = socket `YokePivot`, deck axes.
**Pitch = rotation about local Y**: pull back (top toward the pilot) = nose up. Range **-12 deg (pulled back) to
+10 deg (pushed forward)**. At +10 the column clears the knee face by 4 cm; check it in the render.

| Part | Build | Swatch |
| --- | --- | --- |
| Floor plate | Disc r 14 x 2 | `PanelSlate` |
| Boot | Bellows: 4 stacked rings tapering r 10 to r 6, 18 tall | `Ink` |
| Column | Tube r 3.5 from the boot straight up to z 82, then a short fork cap to the hub mount at z 88 | `PanelSlate`, a 2 cm `ChromeTrim` collar at z 82 |

Socket **`Wheel`** at the hub mount, local **(0, 0, 88)** (the wheel hub centre, deck (-55, 0, 88) at neutral), frame:
+X toward the nose. The wheel hangs from it. Don't move the hub toward the pilot: at 35 cm from the eye it is already
close, and closer puts the horns in the face.

**Wheel** (`SM_FlightDeck_YokeWheel`): pivot at the hub centre. **Roll = rotation about local X**, range **+/-40 deg**
(right wing down = turn the wheel clockwise as the pilot sees it; gameplay-coder checks the sign once in UE).

| Part | Build | Swatch |
| --- | --- | --- |
| Hub | Cylinder r 6 x 5 facing the pilot (-X) | `ChromeTrim` |
| Badge | "G" badge r 4.5 on the hub face, toward the pilot | badge swatches |
| Crossbar | A U: a bar 34 wide at hub height, ends curving up 12 cm into horns. Rounded section 4 x 3.5 | `PanelSlate` |
| Grips | On each horn, a capsule r 2.5 x 12 (1.5x), centred at y +/-17, top at z 100 (deck, at neutral) | `HiVisYellow` |
| Grip caps | Small dome r 2.8 on each horn tip | `ChromeTrim` |
| Thumb button | On the left horn, a tiny round button r 1 (detail only, does nothing) | `Ink` (not red: nothing on the yoke is a warning) |

**Sockets on the wheel:** `Grip_L` (0, +17, 6), `Grip_R` (0, -17, 6), +X toward the nose: for gameplay-coder's hand IK.
**Collision:** the column gets one UCX box (r 10 footprint, boot to elbow) so bags and crates stop against it. The wheel
has none (it would snag props as it rolls). Use target: the seat, not the yoke (the yoke is flown from the seat).

## 4. Throttle: `SM_FlightDeck_ThrottleQuadrant` and `SM_FlightDeck_ThrottleLever`

> **Superseded (ship layout, 17 Dec 2026):** meshes kept; the quadrant moves onto the centre pedestal's top at deck (-62, +4, 71), travel along deck X.

**Purpose:** speed vs fuel, a team call (plan section 2). It must show its position from across the deck: idle, cruise
or full.
**Mount:** socket `Throttle`, panel frame (+X up the slope toward the nose, +Z out of the panel).

**Quadrant** (housing), pivot = the centre of its base on the panel:

| Part | Build | Swatch |
| --- | --- | --- |
| Housing | Box 14 W (Y) x 34 L (X) x 9 H, top edge rounded into an arc (radius 30 about the lever pivot), bevel 2 | `PanelSlate` |
| Top plate | Chrome arc plate on the housing top with a 3 cm slot along X | `ChromeTrim`, slot `Ink` |
| Bands | Along the left edge of the slot (pilot's left, +Y), on the arc: **`GoGreen` 0-15%** with a small Ink dot (slow: the docking speed), no band 15-85%, **`HazardRed` 85-100%** with a small Ink triangle at its end | as stated |
| Labels | A `HullCream` strip 30 x 3 along the housing's left side face (readable from the seat), baked Ink **IDLE** at the back end and **FULL** at the front end (cap 1.8) | strip `HullCream`, text `Ink` |

**Lever**, pivot = **local (0, 0, 5)** on the quadrant (the arc centre, 5 cm under the housing top's centre line). Socket
`LeverPivot` on the quadrant at that point.
**Throttle = rotation about local Y.** **Idle = -30 deg** (leaning toward the pilot), **full = +30 deg** (toward the nose).
Twin levers, ganged, one mesh:

| Part | Build | Swatch |
| --- | --- | --- |
| Shafts | Two rods r 0.9, 4 cm apart in Y, from the pivot up 24 cm | `ChromeTrim` |
| Crossbar grip | Capsule r 2.25 x 16 (1.5x) across the shaft tops, along Y | `HiVisYellow` |
| End caps | Discs r 2.4 on the grip ends | `ChromeTrim` |

**Collision:** the quadrant gets one UCX box (a mug that slides across the slope stops against it; the plan's "a mug
slides into the throttle"). The lever has none.

## 5. AUTO button: `SM_FlightDeck_AutoBase`, `SM_FlightDeck_AutoCap_Off` / `_On`

> **Superseded (ship layout, 17 Dec 2026):** meshes kept; it moves to the pedestal's aft end, deck (-88, 0, 67), reachable from both seats.

**Purpose:** "the ship flies itself, you can get up." The most important lamp on the deck: anyone walking past must see
at a glance whether AUTO is on. Pressed by the pilot and by crew standing beside the seat.
**Mount:** socket `Auto`, panel frame.
**Form:** a 60s square illuminated push button, big (1.5x): a square cap in a Hi-Vis collar, with its legend on the cap.

**Base**, pivot = base centre on the panel:

| Part | Build | Swatch |
| --- | --- | --- |
| Plinth | Rounded box 18 x 16 x 1.5, bevel 0.5 | `PanelSlate` |
| Collar | Square ring 13 x 13 outer, 10 x 10 inner, 2.5 tall, bevel 0.6: "press here" | `HiVisYellow` |
| Placard | Below the collar (toward the pilot, -X), a `HullCream` strip 16 x 4, Ink baked **"AUTOPILOT"** (cap 1.6) and under it, smaller, **"(MOSTLY)"** (cap 0.9) | as stated |

**Caps** (sibling pair, same pivot = base centre; editor-operator shows one, hides the other):
- Square cap 9 x 9 x 4 tall above the plinth, bevel 1.5 (soft). Legend **"AUTO"** baked on the top face, Ink, cap 2.4, as a
  separate face 2 mm proud (never on the glow).
- `_Off`: cap `PanelSlate`, legend `HullCream` (dark off, so the lit cap is the bright one; see Review 1, fix 1).
- `_On`: cap `GoGreen_Glow`, material **`MI_Palette_Lamp`** (see the emissive rule below).

**Movement:** the cap sinks along local -Z. A press dips 1.5 cm and comes back; **engaged = latched in 1.0 cm**. So AUTO on
is shown three ways: green, bright (value), and sunk (shape). Colour is never the only read.
**Collision:** none (the console UCX sits under it). The Use target is the base's component; give it a 13 x 13 x 5 Use
box in the Blueprint if the trace misses (gameplay-coder / editor-operator).

## 6. Course ball

> **Superseded (ship layout, 17 Dec 2026):** meshes kept; `CourseBall` moves to deck (+6, +58, 89), on the pilot's axis.

**Purpose:** a 60s attitude ball (the classic "8-ball" instrument): it shows pitch, roll and where the lane is. The game
calls it "keep the gopher on the line": a fixed gopher badge in front of a turning ball; fly so the badge sits on the
orange line.
**Mount:** socket `CourseBall`, **deck axes (no tilt)**, at the ball centre.

**Housing** (`SM_FlightDeck_CourseBallHousing`), pivot = the ball centre:

| Part | Build | Swatch |
| --- | --- | --- |
| Cup | A deep bowl behind the ball, open toward the pilot, r 15.5 | `Ink` (inside) |
| Bezel | Ring r 15 outer, 13 inner, 2.5 thick, 16 segs, on the hood face, leaning back 11 deg with it | `ChromeTrim` |
| Lamp mount | A 3 cm `PanelSlate` tab on the bezel top for the OFF COURSE lamp; socket `OffCourseLamp` on it, +Z toward the pilot | `PanelSlate` |

**Ball** (`SM_FlightDeck_CourseBall`), pivot = sphere centre, authored in deck axes (+X nose, +Z up, the pilot sees its
-X side). **r 13, UV sphere 24 x 16.** Code sets its relative rotation from the nav state (pitch, roll, and yaw for
lane offset). It must read from any rotation, so the back is marked too.

| Part | Build | Swatch |
| --- | --- | --- |
| Upper half ("up") | Hemisphere z > 0 | `EarthSky` |
| Lower half ("down") | Hemisphere z < 0 | `WalnutVeneer` |
| Horizon | Band 1.2 wide round the equator, 2 mm proud | `Ink` |
| Pitch ticks | Short Ink bars (4 cm at +/-30 and +/-60, 2 cm at +/-15 and +/-45) on the front and back meridians. No numbers | `Ink` |
| **The line** | A stripe 2.5 wide round the full vertical great circle through the front and back (the XZ plane), with 0.4 Ink edges both sides, 2 mm proud | `ShuttleOrange`, edges `Ink` |

Value check: sky (light) vs walnut (dark) is the attitude read in grayscale; the Ink edges carry the orange line on
both halves (orange alone is close in value to Earth Sky).

**Marker** (`SM_FlightDeck_CourseBallMarker`), fixed, pivot = ball centre (attach at the same socket, zero offset). It
floats 1 cm in front of the ball surface, at the centre:
- **The gopher:** Gibby placeholder "G" badge r 3 (orange ring, cream disc, Ink G, teal swoosh), facing the pilot. **No
  gopher face, no ears** until Gibby is final (ArtStyle rule). Keep the badge a separate part in the script so it is a
  one-line swap later.
- **Wings:** two flat bars 5 x 1.2 left and right of the badge, `ShuttleOrange` with Ink edges (the classic fixed
  "aircraft" symbol).
- Thin `ChromeTrim` support arm from the bezel bottom up to the badge (it must look held, not floating).

**OFF COURSE lamp** (`SM_FlightDeck_OffCourseLamp_Off` / `_On`): pivot = base centre at `OffCourseLamp`. A rounded
**triangle** lens, 4.5 per side, 1.2 thick (the triangle is Hazard Red's paired shape). `_Off` `PanelSlate`; `_On`
`HazardRed_Glow` on `MI_Palette_Lamp`. Code flashes it when the ship leaves the lane ("the course ball scolds you").

## 7. Speed and fuel dials

> **Superseded (ship layout, 17 Dec 2026):** meshes kept; SPEED at hood y +89, FUEL at y +117 (the pilot's outboard end).

**Purpose:** read by needle angle and colour band, never by numbers (ArtStyle).
**Faces** (`SM_FlightDeck_DialFace_Speed`, `_Fuel`): same build as `SM_Ctrl_Dial_Face` (`ChromeTrim` bezel r 11.5 x 4,
`HullCream` face r 9.8), but with **12 o'clock = local +X** (up the panel) and the new bands below. Pivot = face back
centre, +Z out. The hub centre is at local (0, 0, 5): socket `Needle` there.

**Needle** (`SM_FlightDeck_DialNeedle`, shared): `Ink` tapered blade 8.8 long from the pivot, 1.6 wide at the root,
0.5 at the tip, plus a `ChromeTrim` hub cap r 1.4. **Points along local +X at rotation 0** (12 o'clock = half). **Value
= rotation about local +Z:** empty = **+135 deg** (7:30), full = **-135 deg** (4:30), so `angle = 135 - 270 x value`.
Check once in UE that 0 points at 7:30 (the Y flip can reverse the sign).

Sweep: 270 deg, 9 Ink ticks (as the old dial), bands on the outer ring (r 6.8 to 9.2) as below. Only red and green bands:
**no Hi-Vis caution band** (Hi-Vis means "use this", see Clashes).

| Face | Bands (as a share of the sweep) | Paired shape | Legend (baked Ink) | Icon (Ink, 2.5 tall, above the hub) |
| --- | --- | --- | --- | --- |
| Speed | `GoGreen` 0-15% (slow enough to dock, used in F7); `HazardRed` 80-100% (overspeed: shakes the cabin, burns fuel) | Ink dot at the green band, Ink triangle at the red band | **SPEED** under the hub, cap 1.6 | A chunky rocket in profile, pointing right |
| Fuel | `HazardRed` 0-20% (low) | Ink triangle at the red band | **FUEL** under the hub, cap 1.6; **E** at the empty end, **F** at the full end, cap 1.8 | A fuel drop |

The hull dial (F3) will be a third face of this family (`_Hull`, a ship outline icon, red at the low end).

## 8. `SM_FlightDeck_BlankPlate` (F3 and F4 slots)

**Purpose:** fill the hull dial and radar holes until F3 and F4. The airline's cut corners on show.
A `PanelSlate` disc r 13 (hull slot) and the same mesh scaled 1.25 for the radar slot (editor-operator scales it), 1 cm
thick, four `ChromeTrim` screw heads r 0.6. A `HullCream` card 14 x 7 taped across it (two `Regolith` tabs), baked Ink
(cap 1.4): **"INSTRUMENT"** / **"ON ORDER"**. Pivot = back centre, +Z out, +X up. No collision.

## 9. `SM_FlightDeck_NoseBulkhead` (windshield frame)

> **Superseded (ship layout, 17 Dec 2026):** retired. The windshield frame is part of `SM_Ship_CockpitShell` (ShipLayout_Brief section 6); the mesh stays on disk, unplaced.

**Purpose:** the nose end wall of the hold, with the windshield. The first time the crew see space from inside, so the
frame should feel like the "big picture window" of a 60s ad.
**Pivot:** floor centre, the wall spans **X 0 to +15**, the cabin side is the X 0 face (pointing -X). **Placed at deck
x +50.** Same outline as `SM_Hold_Bulkhead` (the hold's `region`: 400 wide, walls to 140, arc to 340), so it closes the
tunnel like the door wall does at the other end.

| Part | Build | Swatch |
| --- | --- | --- |
| Wall | The region, 15 thick, with the window opening cut out | `HullCream` |
| Dado and stripe | Like the door wall: `PanelSlate` 0-60, `ShuttleOrange` 60-75, 2 cm proud on the cabin face, running to the walls | as stated |
| **Opening** | A rounded rectangle ("TV screen" window): **240 W (Y +/-120) x 100 H (Z 98 to 198)**, corner radius 20 | - |
| Mullions | Two vertical bars 6 wide at Y +/-62, the full wall depth | `ChromeTrim` |
| Frame | A 6 cm `ChromeTrim` rounded-rectangle ring round the opening on the cabin face, 2.5 proud, bevel 1. A 3 cm `PanelSlate` reveal on the opening's inner sides | as stated |
| Board mount | Above the window: a `PanelSlate` plate 124 x 39, 1 cm proud, centred at (0, 0, 224), tilted 15 deg down toward the cabin. Empty in F1 | `PanelSlate` |
| Rivets | A row of 12 `ChromeTrim` domes r 1 along the frame's top and bottom (60s hardware, no greebles) | `ChromeTrim` |

**Sockets:** `Glass` (10, 0, 0), deck-aligned: where the glass mesh goes (the glass sits 10 cm into the 15 cm wall, so the
frame reads deep). `HullBoard` at the board plate's centre, +Z out toward the cabin (tilted), +X up: F3's Hull Status
Board (120 x 35) goes here. `Reticle` (9.7, 0, 122) for F7 (see section 11).
**Collision:** UCX boxes for the wall around the opening (like `SM_Hold_Bulkhead`), plus **one thin UCX box filling the
opening at the glass plane** (blocks crew and props; the glass mesh itself has none).
**Seen from outside:** the exterior hull (a later brief) wraps this; for now the wall's outer face is plain `HullCream`.

## 10. `SM_FlightDeck_WindshieldGlass`

> **Superseded (ship layout, 17 Dec 2026):** rebuilt in place for the slanted windshield: two front panes 90 x 100 either side of a 10 cm post, two side panes 60 x 50 (ShipLayout_Brief sections 6-7).

**The one transparent material in the kit** (like the CRT, an exception to the one-master rule). Make
**`M_Windshield_Glass`** (translucent, Surface Forward Shading) and assign it to slot 0 of this mesh only.

- Three flat panes filling the opening between frame and mullions, at socket `Glass`, single-sided, normals toward the
  cabin.
- **Look target:** the exterior keeps its colours. Base colour `Starlight`, **opacity 0.06**, roughness 0.2, specular 0.5,
  no refraction, no tint, no depth fade. The glass is read from its frame and its glints, not from a tint.
- **Glints:** in the upper outer corner of each side pane and the upper-left of the centre pane, two parallel diagonal
  strips (5 and 2 wide, 35 and 25 long, 45 deg), as separate faces with **vertex colour alpha 1** (alpha 0 elsewhere).
  The material lerps opacity 0.06 to 0.30 by vertex alpha. Classic cartoon glass. Keep them out of the middle 60 cm of the
  centre pane (that is where the hazards and the docking ring are).
- Not the `DeepSpaceGlass` swatch: that is the opaque porthole fill. The portholes get this same glass later (plan
  "Content needed": two portholes must show the exterior); not in this brief.

## 11. `SM_FlightDeck_DockReticle` (for F7)

> **Superseded (ship layout, 17 Dec 2026):** rebuilt in place: painted on the pilot's front pane as an ellipse 40 x 62 that looks round from `PilotEye`, centred at HF (2,235.7, -58, 122), no 6 o'clock tick (ShipLayout_Brief section 7).

**Purpose:** manual docking: line the depot's docking ring up inside the reticle and come in slow. Build it now, so F7
only places it. **Editor-operator places it hidden in F1** (or doesn't place it) so F1 testers don't read it as a
feature.

- **Painted on the glass:** opaque geometry in `MI_Palette`, 3 mm in front of the glass's cabin face (decals don't
  draw on translucent surfaces, so no decal).
- **Centre on the pilot's line of sight:** where the ray from `PilotEye` along +X meets the glass: deck (+59.7, 0, 122),
  i.e. socket `Reticle` on the bulkhead at local (9.7, 0, 122). If gameplay-coder moves the seated camera, the reticle
  moves with it (same height as the eye).
- **Shape:** a ring 40 across, stroke 1.5 (24 segments; vary the stroke 1.3 to 1.7 round the ring so it looks
  hand-painted), four ticks 10 long outside it at 12, 3, 6 and 9 o'clock, a gap in the centre (no dot: you look through
  it at the ring).
- **Colour:** `ShuttleOrange` with a 0.4 `Ink` edge on both sides of every stroke. It must read on deep space (dark) and
  on the depot's pale Station Panel hull; the Ink edge carries it on the light one.
- **The joke:** a `HullCream` card 14 x 5 taped (one `Regolith` tab) to the glass below-left of the ring, outside the
  ring, baked Ink (cap 1.3): **"LINE UP HERE"** / **"(APPROX.)"**. The reticle itself is accurate.
- The depot's docking collar must fill the ring at the right stand-off distance: a sizing note for the F7 brief.

## Emissive rule for the flight deck (read this before building any lamp)

**The trap** (`Docs/Gotchas.md`, editor-operator): the cabin's auto exposure sits near EV100 -4, so `M_Toon_Master`
emissive clips to white at almost any strength. The call lamp's Signal Blue, even on `MI_Palette_Sign` (1.5x), read
248,255,255 in game. A fixed exposure doesn't fix it without darkening the cabin. With the windshield in, the exposure
will also swing every time the pilot looks at a bright planet.

**How to build every lamp on the deck (AUTO on, OFF COURSE on):**
1. **Material: exposure-compensated emissive.** Add a static switch `ExposureCompensate` (default **off**) to
   `M_Toon_Master`. When on, the emissive term is multiplied by an `EyeAdaptationInverse` node, as `M_PaxIcon` does.
   Make one new instance **`MI_Palette_Lamp`** (switch on, EmissiveStrength **1.0** to start). Existing instances keep the
   switch off, so nothing already built changes. The lamp then shows its swatch's own colour, a little brighter than the
   lit panel around it, at any exposure. Tune EmissiveStrength in PIE between 0.6 and 2.0; one value for the whole deck.
2. **Value and shape too.** Every lamp flips dark to bright (Panel Slate or Hull Cream off, glow on) and pairs its hue
   with a shape: AUTO latches in and is square with a legend, OFF COURSE is a triangle. A player who can't tell green
   from red still reads both.
3. **Legends never glow.** Text on a lit face is a separate Ink face 2 mm proud, in slot 0 like the rest, with no emissive
   mask.
4. **No bloom, no coloured lights needed.** Don't rely on bloom to say "on". A small warm PointLight per lamp is optional
   and off by default.
5. **Pass test** (editor-operator, PIE, at the deck's real exposure, looking at the panel and again while looking out at
   a bright planet): the centre pixel of the lit AUTO cap has G as its highest channel and R under 150; the lit OFF COURSE
   triangle has R highest and G and B under 120; no lit lens has two channels at 250 or more. Shots in colour and grey.

`import_to_unreal.py`: add a `LAMPS` set like `SIGN_FACES` (`SM_FlightDeck_AutoCap_On`, `SM_FlightDeck_OffCourseLamp_On`)
that gets `MI_Palette_Lamp` on slot 0. Recommended follow-up (not F1): move `SM_Cabin_Seat_CallLampOn`,
`SM_Cabin_Seat_BeltBuckled`'s lamp and `SM_Ctrl_IndicatorLens_On` to `MI_Palette_Lamp`; that should close stage 12's open
call-lamp hue fix (review 2, fix 6).

## Gibby placeholder rule

Gibby's final design is still open (ArtStyle open question 2). Everywhere this brief says "badge" it means the round "G"
badge: Shuttle Orange ring, Hull Cream disc, Ink G, Cabin Teal swoosh, no gopher face, no ears. That covers the yoke
hub, the seat, the console plaque and the course ball's "gopher". Build each badge as its own part in the script (the
`badge` helper), so the real Gibby is a one-line swap. The course ball marker is the place most likely to get the real
Gibby head later: keep its badge within r 3 so a head of that size fits between the wings.

## The joke on the flight deck

The promise: orange captain's chair with its badge, walnut and chrome, a "GOPHER SPACELINES" plaque, a big picture
window. The reality, small and never on a control's grip or legend: tape on the captain's cushion, "CAPTAIN / OR
WHOEVER", "AUTOPILOT (MOSTLY)", two instruments "ON ORDER", "LINE UP HERE (APPROX.)". Five gags; don't add more, the deck
must stay readable mid-chaos.

## Notes for the other agents (not pipeline-artist's work)

- **gameplay-coder:** seated camera at `PilotEye`, default pitch -8 deg, no head bob while seated; hand IK to `Grip_L` /
  `Grip_R`; yoke pitch -12 to **+6** deg (Review 1) and roll +/-40 deg; throttle -30 to +30 deg; AUTO cap latched at -1.0 cm; needle
  `angle = 135 - 270 x value`. Check each sign once in UE.
- **editor-operator:** place the set from the console's sockets; console nose face 10 cm off the nose wall; old console
  and floor stick removed from the deck; launch key, gyro toggle and belt plate moved to the left-wing sockets. In the
  flight deck's post-process, narrow the auto-exposure range (min and max brightness within about 1 EV of the cabin's
  current value) so the cabin doesn't go dark when the pilot looks at a planet; check the lamp pass test after. The
  exterior through the glass needs the fog fix from the Gotchas (fog tags).

## Readability checklist (art-director reviews against this)

- From the cabin door (about 6 m), in grayscale: the yoke's Hi-Vis grips, the AUTO cap (lit or not) and the pilot seat
  read; you can tell whether someone is in the seat and whether AUTO is on.
- From `PilotEye`, level and at -8 deg: the windshield fills the upper view with no console in it; the course ball,
  speed and fuel read without moving the camera; the yoke never covers an instrument.
- The course ball at any rotation: up from down (light over dark) and the orange line with its Ink edges are clear; the
  gopher badge reads as the fixed thing.
- Needle position readable on both dials at 90 cm; empty, half and full obvious without numbers.
- The throttle's position (idle, middle, full) reads from beside the seat.
- AUTO on vs off: three reads (hue, value, sunk), and the pass test above.
- Silhouette: the pilot seat, yoke and throttle each read as a solid black shape; the pilot seat is not a passenger seat.
- The glass: you see space clearly through it, and still know it is glass (frame, glints).

## Deliverables

FBX: the 21 meshes in the asset table. Palette: `EarthSky` cell 22 in both palette textures and `Palette.csv`.
Materials: `M_Windshield_Glass`, the `ExposureCompensate` switch on `M_Toon_Master`, `MI_Palette_Lamp` (headless, in
`import_to_unreal.py`). Renders:
- `Renders/10_FlightDeck.png` + `_Gray`: 3/4 overview of the whole deck in a hold segment with the nose wall; close-ups of
  the yoke at both pitch limits and both roll limits, the throttle at idle / cruise / full, AUTO off and on, the course
  ball at three attitudes (level; nose up 20 and roll 30; rolled 90), the OFF COURSE lamp off and on, both dials at empty,
  half and full, the reticle placed.
- `Renders/11_FlightDeck_PilotEye.png` + `_Gray`: camera at `PilotEye`, 90 deg horizontal FOV, 16:9, once level and once
  at -8 deg, with a starfield card behind the glass and a pale card (the depot hull) behind it in a third shot. A grey-box
  seated stand-in only if it helps; never exported.
README section "Flight deck" (assets, pivots, sockets, two-state pairs, materials) and the import report. Then
art-director reviews the renders before editor-operator places anything.

## Clashes with `Docs/ArtStyle.md` (and how this brief settles them)

> **Superseded (ship layout, 17 Dec 2026):** clash 1 is settled by Jake (17 Dec 2026): two seats, the pilot on the left, a centre pedestal; the reticle and the course ball move onto the pilot's axis.

1. **"Two seats, one central console stack"** (ArtStyle cockpit). F1 builds one centred pilot seat: one person flies,
   and the reticle and the course ball need the pilot on the centre line. A second seat (co-pilot, spotter or gunner) can
   go behind or beside it later. Added to ArtStyle as an open question for Jake.
2. **"A stick or yoke"**: the plan chose the yoke; the floor stick leaves the deck.
3. **Hi-Vis Yellow as a "caution" band on dials.** The old `SM_Ctrl_Dial_Face` and `SM_Ctrl_Lever_Base` use a yellow
   zone, but Hi-Vis means "use this". New dials and the throttle use only red and green bands. Restyle the old two when
   they are next touched (low priority, nothing on the new deck uses them).
4. **"Two emissive strengths, no others."** The Gotcha shows both clip under the cabin's exposure. ArtStyle now has a
   third, exposure-compensated lamp instance (`MI_Palette_Lamp`) and says lamps that must keep their hue use it.
5. **"One master material."** The windshield needs real transparency: `M_Windshield_Glass` is the second exception after
   the CRT screen.
6. **Earth Sky on a mesh.** Earth Sky was a sky colour only; it is now also the course ball's "up" half and gets a palette
   cell. Added to ArtStyle with that role.

## Review 1 (art-director, 16 Dec 2026): pass with one fix before import

Renders: `Renders/10_FlightDeck.png` + `_Gray`, `Renders/11_FlightDeck_PilotEye.png` + `_Gray`; README "Flight deck".
Where a ruling below differs from the brief text above, the ruling wins.

**Verdict:** the kit passes the style checklist (palette only, reserved colours for their meaning, round seat and grips,
square console, chrome and walnut, no modern sci-fi, 1.5x grips). From `PilotEye` the windshield fills the upper view,
the ball, speed and fuel read in the lower band, and the yoke horns stay below the instrument row at -8. The ball reads
light over dark at all three attitudes in grey. **One fix blocks the import**, because it changes an FBX.

### Fix before import (pipeline-artist)

1. **AUTO off cap: `PanelSlate`, legend `HullCream`.** In the grey sheet the lit cap (232) is darker than the off cap
   (245): the brief's Hull Cream off cap breaks the ArtStyle lamp rule (dark off, bright on), so from the cabin door a
   colour-blind player can't tell AUTO on from off except by the 1 cm sink. Rebuild `SM_FlightDeck_AutoCap_Off` with a
   `PanelSlate` cap and a `HullCream` legend (same 2 mm proud face, same pivot and size); `_On` is unchanged. Re-render
   the AUTO off / on close-up and the cabin-door view, colour and grey. (My brief's error, not the build's.)

### Rulings on the departures (all accepted, no rework)

1. **Ball well and radar recess r 14, blank plate 1.1x on the radar slot.** Accepted: the hood face is too short for
   r 16, and the r 15 bezel still covers the well. F4's radar scope must fit an r 14 recess (note for the F4 brief).
2. **OFF COURSE lamp at the bezel's 10 o'clock.** Accepted: it is visible from `PilotEye`, and dark off / red on.
3. **Throttle slot 6 cm wide.** Accepted: it has to pass both shafts.
4. **Reticle 6 o'clock tick 2.3 cm, card left of the ring at z 1.06.** Accepted for F1 (placed hidden). The ring and its
   centre are what matter; the short tick reads as part of the hand-painted look. Revisit in F7 only if docking tests
   want a full-length bottom tick.
5. **Yoke pitch -12..+6.** Accepted: 4.6 cm clearance at +6 beats moving the hub toward the face. gameplay-coder uses
   -12..+6 (the note above is updated).
6. **Throttle grip over the lower right of the radar slot from `PilotEye`** (at level too, not only at -8). Accepted for
   F1: it covers a blank plate. **Carried to F4:** before the scope goes in, either move `Throttle` lower on the slope or
   to y -40, or keep the scope's working area in its upper left; the F4 brief decides.

**BlankPlate 419 tris vs 250:** accepted, the overage is the joke card's text and the whole deck is about 12,000 of
18,000. The budget for this mesh is now 450.

**Not blocking, for editor-operator in PIE:** the Blender preview of the lit AUTO cap clips to (80, 255, 254), two
channels at 250+. That is the 1.0x preview, not the UE material; the lamp pass test in PIE with `MI_Palette_Lamp`
decides, and EmissiveStrength is tuned there.
