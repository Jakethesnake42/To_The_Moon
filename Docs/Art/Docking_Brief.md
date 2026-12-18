# Art brief: docking from the docking station (milestone 4F, stage F7)

**For:** pipeline-artist (built), editor-operator (import and placement), gameplay-coder / physics-netcode (sockets,
states, the DOCK capture). **From:** art-director, 18 Dec 2026 (Claude, while Jake was away; change any call).
**Status:** built headless (`Art/FirstPlayable/build_docking.py`, Blender 5.2 `bpy`) and previewed; **not imported** (the
PC editor belongs to the ship work). Import with `import_to_unreal.py --set Docking` (run FlightDeck once before it for
`MI_Palette_Lamp`, and F6d for `M_HullCamScreen`).
**Spec:** `Docs/ShipFlightDamage_Plan.md`, "F7 spec: docking from the docking station" (F7D.2-F7D.9; on the
`claude/f6d-suits-hullcam` branch until it merges). **Jake's ask (18 Dec 2026):** "For when the ship needs to dock with a
space station I'd like for it to be controlled from a monitor here" (the blank cabin wall beside the airlock CYCLE
panel), and "No fee but instead it's opportunity to fail the mission or damage the ship".
**Style:** `Docs/ArtStyle.md` (orbit station palette: Station Panel, Signal Blue lights, Deep Space; reserved colours;
the lamp rules; 60s shape language). **Kit conventions:** as `Docs/Art/ShipLayout_Brief.md` (one `MI_Palette` slot, the
screen on slot 1, Blender metres +Z up, +Y = port; sibling meshes for lamp states; sockets).
**Previews:** `Art/FirstPlayable/Renders/37_Docking.png` (+ `_Gray`) and `38_DockCam.png` (the amber DOCK feed).

## The look in one line

Reversing a camper van into a 60s motel carport: a grainy amber TV by the airlock, two chunky dials and a stick, and on
the station a lit carport gantry with a big bullseye that only lines up when you are dead centre.

## Calls (overrule any)

1. **The berth is an open carport, not a sealed tunnel.** The depot deck is open (the level's `SM_Dock_Platform`, the
   fuel hose, the unload bays), so the "docking collar" is a door-shaped ring with a rubber seal that the aft face backs
   into, carried on arms from a gantry 1.9 m behind it. Crews walk through the ring onto the deck; the fuel port
   (HF Y +120) stays outside it with 12 cm to spare.
2. **The target is a standoff target on the DOCK camera's axis.** The camera sits above the door (HF Z 342), so the
   target hangs from the gantry at the same height, not on the collar: a Hull Cream disc r 90 with Ink rings and thin
   cross lines, and 50 cm in front of it a bold Ink cross on a chrome post. Off-centre, the cross slides off the centre
   ring (parallax); on centre, it sits in it. Black on white is what survives the 160 x 120 amber posterize.
3. **The painted crosshair on the glass is Starlight with an Ink edge** (a grease-pencil line with a shadow), so it reads
   over both the black of space and the bright target. A centre circle r 3, ticks every 2.5 cm and four corner brackets
   (the berth fills them at about 1.5 m).
4. **Lamps follow the warning order.** STAND BY Starlight (neutral); YOU HAVE CONTROL Signal Blue diamond (the cockpit's
   DOCKING STN lamp is the same blue, so "the docking station has it" is one colour at both ends); AUTO HAS CONTROL, TUG
   HAS CONTROL and WAVE-OFF caution orange squares, steady; ON CENTRE Go Green circle; TOO FAST and BERTH CLOSED Hazard
   Red triangles that blink (off = Ink); the three strike lamps steady red triangles (off = Panel Slate).
5. **The dials are the F1 family at 0.56 scale** (r 6.4 cm), so they match the cockpit: RANGE 0-40 m with an orange
   band under 5 m (where TOO FAST applies); CLOSING 0-3 m/s green to 0.6, orange to 1.5, red above.
6. **The screen is the Hull-O-Vision screen.** Slot 1 is named `M_HullCamScreen`, so the importer puts the F6d screen
   material on it; the code feeds it a DOCK capture (160 x 120, FOV 40 deg horizontal) as it does the hull cameras.
7. **The station sits below the berth's starboard quarter** so the camera's axis looks past it into space: the target
   never has the station behind it. A Googie flying saucer with a glass dome, an orange spire with a starburst, the
   GIBBY'S / ORBITAL DEPOT boomerang sign and Signal Blue windows (the orbit station palette).
8. **The approach gate is a ring of Signal Blue diamonds** (Signal Blue = the waypoint), 16 m across: 3 deg at 300 m,
   it fills the windshield reticle at about 45 m.
9. **Jokes:** OBJECTS ON SCREEN ARE CLOSER THAN THEY APPEAR under the screen; BACK IN SLOWLY. / THE STATION IS BIGGER
   THAN US. taped under the ledge; the BEEP-O-MATIC parking beeper; GATE / SLOW TO 15; GOPHER ONLY on the gantry.
10. **No new palette cells.**

## What was made

### 1. Frames

- **HF** as the ship layout brief: cm, +X nose, +Y starboard, +Z up, origin on the aft bulkhead's floor centre. The aft
  face is at HF X -10 (the contact plane).
- **The depot pieces are built at a clean dock:** pivot = the ship's HF origin when docked. Place `SM_Depot_Berth`,
  `SM_Depot_BerthLights_*` and `SM_Depot_Station` at the ship's ShipExt transform (world (0, -400, 35), yaw -90 in both
  test levels) and they line up with the ship, the door and the camera with no offsets. In flight the Destination layer
  moves them all together. The FBX import flips Y like every kit mesh; the HF numbers below are Unreal's.
- **The docking station's pivot is bulkhead A's `Stage9` socket** (the cabin face at floor level, HF Y +152): +X out of
  the wall, +Y the reader's right, +Z up.

### 2. The docking station (`SM_DockStation_*`), on bulkhead A at Jake's spot

| Mesh | What | Pivot / sockets |
| --- | --- | --- |
| `SM_DockStation_Panel` | Slate wall panel 70 x 114 (Z 88-202, HF Y 117-187, so 9.5 cm outboard of the CYCLE pad and 13 cm inside the side wall); header DOCKING CONTROL with a Gibby badge; the wall CRT (Hull Cream cabinet 40 x 34 x 15 deep, screen centre Z 160, cabinet bottom Z 141 so the lamp rows stay in view from the operator's eye, a slate visor, chrome bezel, screen 30 x 22.5 domed 1 cm on slot 1, the painted crosshair, the joke plate, two knobs); RANGE and CLOSING dials either side; eight annunciator seats in two rows (Z 128.5 and 122); STRIKES with three cups; BEEP-O-MATIC grille; the walnut-topped ledge at Z 93-100 with the stick boot and the lever quadrant (14 detent ticks, IN / HOLD / OUT); the taped card on the wall under the panel (Z 80-86). 5,340 tris, one UCX box. | `Stage9`. Sockets `Screen` (+X out), `Needle_Range`, `Needle_Closing` (+Z out, +X up), `Tile_<Name>` x 8, `Strike_1..3` (+Z out, +X up), `Stick`, `Lever`, `Beeper`, `Operator` (feet, 62 cm out, facing the wall), `OperatorEye` (Z 164, looking at the screen) |
| `SM_DockStation_DialNeedle` | Ink blade 5 cm, chrome hub | value v = rotation about local Z, angle = 135 - 270 v; RANGE v = range / 40 m, CLOSING v = speed / 3 m/s |
| `SM_DockStation_Stick` | Chrome shaft 8 cm, Hi-Vis ball knob, Ink thumb ring | the boot top; tilt up to 18 deg about local X (sideways) and Y (up / down) |
| `SM_DockStation_Lever` | Chrome arm 10 cm, Hi-Vis T handle (the detent ticks on the walnut sit under the handle's path) | the hinge under the quadrant; rotation about local Y: 0 = HOLD, 3.5 deg per 0.25 m/s click, IN negative (toward the wall) to -42 deg at 3 m/s, OUT positive to +7 deg at 0.5 m/s |
| `SM_DockStation_Tile_<Name>_Off` / `_On` | 13 x 5.5 annunciator tiles: StandBy, YouHaveControl, AutoHasControl, TugHasControl, OnCentre, TooFast, WaveOff, BerthClosed (colours: call 4). Off tiles show the legend in Regolith so a new docker can read them unlit. | the seat centre, +Z out, +X up (the kit's lens convention) |
| `SM_DockStation_Strike_Off` / `_On` | Triangle lens side 3.2, Ink "!" when lit | as the tiles; placed three times |
| `SM_FlightDeck_DockStnLamp_Off` / `_On` | The cockpit repeater: a 10 x 4.5 DOCKING / STN tile, Signal Blue | as the tiles; editor-operator seats it on the pedestal beside the AUTO cap |

### 3. The DOCK camera (`SM_ShipExt_DockCam`)

A small chrome 60s reversing camera: slate mount plate 18 x 14, chrome bullet r 6.5, a slate sun visor, an Ink lens hood
and glass with a glint, DOCK on both sides, a Hi-Vis tally dot. **Place at HF (-10, 0, 342) on the aft face, yaw 180**
(+X = the view, straight aft). It clears the home lamp (top Z 326.5) by 8.5 cm, and everything else on the aft face by far.
Socket `Lens` (the capture origin, +X along the view, +Z picture up) is 20.5 cm aft of the plate. 474 tris, one UCX box.
The capture: 160 x 120, **FOV 40 deg horizontal** (the hull cameras' tech; the narrower lens gives the target 12 px at
35 m).

### 4. Berth 3 (`SM_Depot_Berth` and its parts)

| Part | Build (HF cm, a clean dock) |
| --- | --- |
| Collar ring | Door-shaped: opening Y +-94, Z -2 to 234 (the door is +-90, 0 to 230); outside Y +-108, Z -16 to 248 (6 cm under the arch's top rail, 12 cm inside the fuel port). Ink rubber seal face at X -13.5 (3.5 cm off the aft face, which has the slate door frame at -13), chrome lip, Station Panel body 42 deep with a Hi-Vis / Ink hazard band (moving machinery: the latches), four Ink dock bumpers, a slate sill plate with a Hi-Vis edge. |
| Latches | `SM_Depot_Latch` x 2 at sockets `Latch_L` / `Latch_R` (Z 120 on the collar's sides): striped hook arms. Open = 75 deg about local Y, latched = 0. Swing them with the clamp clunk. |
| Arms | Two chrome tubes each side from the collar to the pylons (Z 190-210 and 10-30). |
| Gantry | Two tapered Googie pylons (Station Panel, orange caps) at Y +-300, X -190, from a lower beam under the deck (Z -160) to the top beam at Z 445-475 (slate, chrome edges). BERTH 3 and GOPHER ONLY boards on top of the beam. It clears the 1 DOOR hull camera on the fin boom (about X -150, Z 505 and up) by 25 cm. |
| Target | Hung from the beam on two chrome hangers: front face X -172, centre Y 0, **Z 342 = the DOCK camera's axis**. Hull Cream disc r 90 in a slate rim; Ink rings r 82-90, 48-54 and 16-21; Ink cross lines 3.6 wide between the inner and outer rings; four Hi-Vis quadrant ticks. The standoff: a chrome post 50 cm toward the ship with a bold Ink cross (44 x 8 arms). Sockets `Target`, `Standoff`. |
| View check (post-build) | The collar top never hides the board: from 35 m the board is clear above Z 244, from 8 m above Z 229 (board bottom 252). |
| Lights | `SM_Depot_BerthLights_On` / `_Off` at the berth's `Lights` socket (= the HF origin): nine 14 cm lenses across the beam front (Z 460; the centre one a Signal Blue diamond on the axis, the rest Starlight) and seven up each pylon's front (Z 60-420). On = `MI_Palette_Lamp`. BERTH CLOSED swaps to `_Off`: "see the berth lights go out on the DOCK camera". |
| Wave-off | `SM_Depot_WaveOffBeacon_On` / `_Off` at `WaveOff_L` / `_R` on the pylon tops: red triangle beacons facing the ship, blinking 2 Hz through a wave-off and the refusal (off = Ink). |
| Collar face | Socket `CollarFace`: the seal's centre at the contact plane. |

No collision on any depot mesh: they are Destination scenery and move in flight (`AShipExteriorRoot`). The level's deck
keeps the walking collision. If the ring or the pylons stand where crates or people go, editor-operator adds blocking
volumes on the depot exterior (`ShipExterior_Depot`).
**Placement check for editor-operator:** the ring's sill plate sits at Z -1 (just under the ship's floor) and the pylons
and lower beam reach Z -160; check them against `SM_Dock_Platform` and the depot props (pump, clock, departure board)
in both levels before anything else.

### 5. The station (`SM_Depot_Station`)

A Googie flying saucer r 7 m centred HF (-1700, +1500, -700), below the berth's starboard quarter: Station Panel top, slate underside, chrome rim, 28 lit Signal
Blue windows; a Deep Space Glass dome with eight chrome ribs; an orange spire to a Starlight starburst 16 m up; the
GIBBY'S / ORBITAL DEPOT boomerang sign on the spire (both faces); a Gibby badge r 1.25 on the rim facing the approach; a
stalk to a lower pod with three orange fins; two solar paddles; a dish antenna; the pier truss from the berth's pier
stub to the rim. 4,984 tris. Its farthest corner is 47.1 m from the ship's pivot (inside the 50 m starfield sphere; if a
level's sphere is smaller, scale the station about the berth, never the berth).

### 6. The approach gate (`SM_Depot_ApproachGate`)

A slate hoop r 8 m with chrome joints, eight beacon pods with Signal Blue glow diamonds 90 cm across on both faces, four
Hi-Vis / Ink chevron plates pointing in, and a GATE / SLOW TO 15 board on top. Pivot = the gate centre, +X the way
through toward the station, the hoop in the YZ plane. 2,008 tris. Place it 80 m out on the berth axis (F7D.2), in the Near
layer or with the destination, as physics-netcode draws the approach.

## Sounds (not made here)

The spec's list stands: RCS puffs, the parking beeper (BEEP-O-MATIC), the hand-off chime, the bump BONK-crunch, the RCS
cough, the collar latch (the existing clunk), the wave-off buzzer, the depot PA, AUTO's stutter of puffs. They go in
`Tools/Audio/synth_sfx.py` with the F7 build.

## Review checklist (art-director, on the preview sheets)

- [ ] 37 tile 1-3: the depot reads as Gibby's (Googie saucer, orange spire, sign) and the berth reads as "back in here".
- [ ] 37 tile 4-6: the docking station reads from the operator's spot: screen first, then the two dials, then the lamps;
      the lit YOU HAVE CONTROL (blue) and ON CENTRE (green) are told apart in grey by their shapes.
- [ ] 38: at 35 m the gantry lights frame the target; at 8 m the standoff cross is visibly off the centre ring when the
      ship is 0.9 m off; on centre it sits in it; at 1 m the cross fills the centre.
- [ ] Grey sheet: the target is the highest-contrast thing on the berth; the station never sits behind it.
