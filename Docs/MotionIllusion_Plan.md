# Motion Illusion Plan: feel the speed through the windows (stages V1-V4)

**Owner:** game-designer (this spec), physics-netcode (sections 4-6, the C++ on the nav render state), pipeline-artist
(the Niagara system, meshes and materials in section 8), art-director (`Docs/Art/` brief for section 8), editor-operator
(placement and the 2-player test).
**Status:** spec written 18 Dec 2026 (Claude, while Jake was away; Jake asked for it, low priority). Not built.
**Depends on:** F1 as built: `UShipNavComponent` (the replicated, interpolated nav render state) and
`AShipExteriorRoot` (the Far / Near / Destination layers). Uses the same depth compression as `AAsteroidFieldActor`.
**Read with:** `Docs/ShipFlightDamage_Plan.md` ("The key decision" and the F1 API), `Docs/ShipLayout_Plan.md` section 4
(see-through portholes), `Docs/Gotchas.md` (the starfield sphere entries), `Docs/ArtStyle.md`.

All numbers are PLACEHOLDERS for playtest unless marked otherwise.

## 1. The problem

Jake (18 Dec 2026): "when flying there should be an illusion of motion of the ship ... when you look out the window you
feel like you are moving."

How flight is faked today (Roadmap decisions of 15 and 16 Dec 2026): the ship never moves. The pilot flies a
server-owned nav state; `AShipExteriorRoot` re-places the outside around the still ship on every machine:

- **Far** (stars, planets, sun): **rotate only**. They are "infinitely" far, so speed never moves them.
- **Near** (asteroids, later route markers): full inverse pose, but the lane is empty except inside an asteroid field.
- **Destination** (the depot): drawn ahead and grows a little as the leg runs down.

So in an ordinary Cruise at 120 m/s the view out of a porthole is a still starfield. Turning shows (the stars wheel),
but going straight does not. Nothing near the ship passes by, and that is what the eye uses to read speed.

## 2. The answer in one line

**Give the eye things that pass close by.** Add a cosmetic "speed dressing" layer around the ship, driven by the nav
render state every machine already has: drifting space dust that streaks past, Gopher Spacelines lane beacons that
whip by like highway lights, a rare roadside billboard, the planet you left shrinking behind you, and sunlight that
sweeps across the cabin when you turn. Nothing new is replicated, nothing touches physics.

## 3. Design calls (Claude, 18 Dec 2026, while Jake was away; change any)

1. **Cosmetic only, every machine, no new replication.** Every cue is computed from `UShipNavComponent`'s render state
   (speed, route distance, lane offset, attitude, turn rates) and the leg info. Two machines show the same beacon at the
   same place within a ping, because positions come from route distance and a seed, not from randomness per machine.
   Dust is allowed to differ per machine (nobody can compare motes).
2. **Real speed, real distances, then depth compression.** Things are placed at their true nav position (life size,
   `NavToWorldScale`), so the angle they sweep across a porthole is honest. Anything beyond 25 m is pulled in along the
   line of sight and shrunk by the same ratio to stay inside the 50 m starfield sphere (the asteroid rule,
   `Docs/Gotchas.md`). One shared helper for both (section 6).
3. **Beacons mark the lane walls.** The beacons sit just outside the flight lane (lane half width 120 m). They are a
   speed cue and a free instrument: drift toward a wall and that side's beacons pass closer and faster.
4. **No fake speed boost for gameplay things.** `DressingSpeedScale` (default 1.0) may exaggerate the dust and beacons
   only. Asteroids and the destination always use the real nav numbers, because hits and arrival depend on them.
5. **The camera never moves to fake speed.** No FOV kick or head bob from speed. Felt motion stays in the existing
   camera roll and rumble. (Motion sickness, and the pilot's camera is already busy.)
6. **Calm when parked.** Dust fades out below 5 m/s and is off while Parked, Docked and on the pad. Beacons and
   billboards exist only in Cruise and In-flight Events (not in Launch or the docking approach).
7. **A "Reduce motion" setting** turns the dust streaks into plain dots and turns off the sun sweep. Default off.
8. **It works from outside too.** A spacewalker on the hull sees the same dust whip past and the beacons go by. That
   sells "the pilot must fly gently during an EVA" (`Docs/EVA_Plan.md`, "Felt motion") without new rules.

## 4. The cues

Ranked by how much speed they sell per hour of work.

### 4.1 Space dust streaks (Must, V1)

- A cloud of small pale motes in a 45 m radius ball round the ship pivot, about 600 at once. Each mote moves at the
  **negative of the ship's velocity in ship space** (forward speed plus lane drift plus the sweep from turning). A mote
  that leaves the ball wraps round to the far side, so the cloud never runs out and never needs spawning per frame.
- **Streaks:** motes are velocity-aligned sprites stretched by speed: length = speed x `StreakSeconds` (0.04 s, so
  4.8 m at 120 m/s), capped at 6 m; plain dots under 20 m/s. Brightness falls with distance; nearest motes are the
  fastest and brightest.
- **Not inside the ship:** motes inside the hull box (HF box round the hull plus 0.5 m) are killed and respawn on the
  ball's surface. A mote is never seen in the cabin, and the hull hides the rest from inside.
- Fades in over 2 s above 5 m/s, out when slowing below it.
- At cruise, about 3-6 streaks cross a cabin porthole each second; at full throttle (200 m/s) they get longer and denser.
  That is the main "we are moving" feeling.
- In an asteroid field the F4 Should `NS_FieldDust` (grit streaks) becomes this system with a higher density and a
  warm grey tint: one system, two presets.

### 4.2 Lane beacons (Must, V2)

- **Gopher Spacelines lane beacons:** striped Shuttle Orange and Hull Cream buoys, about 3 m tall, with a rotating warm-white
  Starlight lamp on top (the only light), one on each lane wall every 400 m, the two sides staggered by 200 m, at 150 m from the lane
  centre and the lane's height. At 120 m/s a beacon passes every 1.7 s (alternating sides): one every 3.3 s past each
  side's portholes, and a "runway lights" pair of rows converging ahead through the windshield.
- Placement is pure arithmetic from route distance: beacon k stands at route distance k x 400 (port) and
  k x 400 + 200 (starboard). Draw only the ones from 600 m behind to 2.5 km ahead (about 14). A small per-beacon tilt and
  lamp phase from a hash of (leg seed, k) so they don't look stamped.
- Drifting toward the port wall: the port beacons now pass at 40 m instead of 150 m, sweep across the porthole
  4 times faster and loom big. That is the lane warning a pilot reads out of the corner of the eye.
- Every 5th beacon carries a distance plate: "DEPOT 3 KM" (the leg's destination short name and the remaining distance,
  rounded to 0.5 km), readable through the windshield.

### 4.3 Roadside billboards (Should, V3)

- The satire hook: 1960s highway billboards in space. One every 1.5 km on alternating sides at 220 m, facing the
  oncoming ship. Text from a short list, picked by hash of (leg seed, index), never twice in a row:
  "GIBBY'S ORBITAL DEPOT - FREE COFFEE* (*COFFEE NOT INCLUDED)", "YOU ARE NOW LEAVING EARTH. COME BACK SOON!",
  "GOPHER SPACELINES - WE'LL GET YOU THERE (EVENTUALLY)", "LAST GAS FOR 380,000 KM", "SEE THE CRATERS! NEXT EXIT",
  "BUCKLE UP, BUCKAROO!". Destination-specific lines come later with the destination ladder.
- A billboard is a flat low-poly board on two struts with a few light bulbs; passengers at a window seat may bark at it
  (Could, `Docs/PassengerRuns_Plan.md` mood barks: "Ooh, coffee!").
- The text table lives in `Data/Billboards.csv` (id, text, min leg, destination tag), so the game designer adds jokes
  without code.

### 4.4 The planet you left (Must, V1)

- New exterior layer tag **`ShipExterior_Origin`**: the body you launched from (Earth on today's runs). It starts big
  under the ship and behind it at lift-off and shrinks with route distance (apparent size ~ 1 / (distance + R0)), while
  turning with the Far layer like the stars. Seen from the rear portholes and the hold's portholes, it is the
  "we have come a long way" cue that the destination growing ahead already gives the cockpit.
- Placed by `AShipExteriorRoot` as a fourth layer (section 5): rotate like Far, then scale and pull in from the route
  distance. One placed actor per level, NoCollision, Movable, inside the starfield sphere.

### 4.5 The sun sweep (Should, V3)

- Tag the level's sun (directional light) `ShipExterior_Far`, Movable, so turning the ship turns the sunlight. Shafts
  through the portholes then slide across the cabin floor and walls when the pilot turns, and the cockpit floods with
  light when the nose swings toward the sun. Cheap and very readable from inside.
- editor-operator checks shadow cost with the light Movable in both test levels (a dynamic directional light with
  porthole shadows). If it costs more than 1 ms on Jake's PC, fall back to a fake: a light-function or a few spot
  "porthole beams" moved by the same rotation.

### 4.6 Cabin tells (Should, V3)

Inside the cabin, small things that react to the felt push you already compute (`GetRenderFeltSample`), every machine:

- **Gibby bobblehead** on the pilot's console: head bobs on a spring, nods hard on throttle changes and jolts.
- **A hanging Gopher Spacelines air freshener** (pine-tree shape, gopher face) from the windshield frame: swings
  toward the felt push like a pendulum (a damped spring, 1.2 s period).
- **Seat belt buckles and cabin straps** swing a little in the felt push (Could).
- **Engine hum** pitch and volume follow throttle (Should; a sound cue per machine from the replicated throttle).

These are cosmetic springs per machine, not physics bodies (no replication, no cost to co-op physics).

### 4.7 Climb-out at launch (Could, V4)

**Replaced 18 Dec 2026** by the Earth launch (`Docs/EarthLaunch_Plan.md`, stage E5: the real climb from the runway, the
cloud white-out and the sky fade). V4 is dropped. If V1 is not built when E5 starts, E5 builds the Origin layer below.

Today the exterior switches from the home dock to space at lift-off in one frame. A Could: during the 12 s Launch, a
low-poly cloud deck and the curve of the Earth drop away below the ship, and the sky behind the portholes fades from
sky blue to Deep Space `#14172E` (a sky sphere colour parameter on the same timer). Clouds are a Near-style
dressing layer driven by the launch timer (`ULaunchSequenceComponent`), not by the nav state. Out of scope until the
first four stages are in and liked.

## 5. How it fits the code (physics-netcode)

- **New actor `AShipSpeedDressing`** (`Source/ToTheMoon/Flight/`), one per level, placed next to `AShipExteriorRoot`.
  Not replicated. Ticks after the exterior root (tick prerequisite) on every machine. Holds:
  - the dust Niagara component (`NS_SpeedDust`), attached to the ship pivot. It sets user parameters each frame:
    `ShipVelocityLocal` (cm/s, ship space, from speed, lane rates and turn rates x `DressingSpeedScale`),
    `TurnRatesDegS`, `DustAlpha` (the fade), `StreakSeconds`, `HullBoxExtent`, `Density` (preset).
  - beacon and billboard pools: `UInstancedStaticMeshComponent` per mesh (beacon body, beacon lamp, billboard board),
    plus a small pool of `UTextRenderComponent` (or a material text atlas) for plates and billboards. No collision, no
    shadows.
  - reads only `UShipNavComponent::GetRenderState()`, `GetLegInfo()`, `GetDrawAttitude()` and the leg seed.
- **Wrap in Niagara, not C++.** The dust is a GPU sprite emitter with a scratch module: Position -= Velocity x dt;
  wrap anything outside the 45 m ball to the opposite side; kill inside the hull box (respawn on the ball surface).
  pipeline-artist builds it; physics-netcode only sets the parameters.
- **`AShipExteriorRoot` gets the Origin layer** (tag `ShipExterior_Origin`, `OriginActors`): rotate like Far, then
  pulled in and scaled from the route distance. `OriginStartDistanceCm`, `OriginShrinkPerKm` on the root.
- **Shared depth compression.** Move the asteroid field's "pull in along the line of sight and shrink" maths into one
  static helper (for example `ShipExterior::CompressToSphere(LocalPos, TrueDistanceCm, MaxDrawDistanceCm, OutPos,
  OutScale)`), used by `AAsteroidFieldActor` and `AShipSpeedDressing`. Behaviour of the rocks must not change.
- **Tuning struct `FShipSpeedDressingTuning`** on the dressing actor (later the mission template if contracts want
  different skies): `DustCount`, `DustRadiusM`, `StreakSeconds`, `StreakMaxM`, `DustFadeSpeedMs`,
  `DressingSpeedScale`, `BeaconSpacingM`, `BeaconLateralM`, `BillboardSpacingM`, `BillboardLateralM`, `DrawAheadM`,
  `DrawBehindM`, `bSunSweep`.
- **Settings:** a "Reduce motion" bool in the game user settings (dust as dots, no sun sweep). Console variable
  `ttm.SpeedDressing 0|1` for testing, `ttm.SpeedDressing.Debug 1` draws the beacon slots and the hull box.
- **Which side runs it:** every machine, cosmetic. The server does nothing new. Dedicated servers (none planned) would
  skip it.
- **Performance budget:** under 0.3 ms game thread and 0.3 ms GPU on Jake's PC at 4 players. Dust is GPU sprites;
  beacons are about 20 instances.

## 6. Coordinates and numbers

| Knob | Default | Why |
| --- | --- | --- |
| Dust ball radius | 45 m | Inside the 50 m starfield sphere |
| Dust count | 600 (field preset 1,500) | 3-6 streaks a second per porthole at cruise |
| Streak length | speed x 0.04 s, max 6 m | Long enough to read as speed, short enough not to look like warp |
| Dust fade | in above 5 m/s over 2 s | Calm when parked and docked |
| Beacon spacing | 400 m per side, staggered 200 m | One past a porthole every 3.3 s at 120 m/s |
| Beacon lateral | 150 m (lane half width 120 m + 30 m) | Marks the lane wall |
| Billboard spacing | 1.5 km, alternating, 220 m out | About one every 12 s at cruise: a treat, not noise |
| Draw window | 600 m behind to 2.5 km ahead | Converging rows through the windshield |
| True-size distance | 25 m, max draw 45 m | The asteroid field's numbers |
| `DressingSpeedScale` | 1.0 | Exaggerate only if 120 m/s reads slow in playtest |

## 7. Stages

| Stage | What | Who | Size |
| --- | --- | --- | --- |
| **V1** | `AShipSpeedDressing` with the dust (`NS_SpeedDust`, the fade, the hull box), the Origin layer on `AShipExteriorRoot`, the shared compression helper, the debug cvar. Placed in both test levels. | physics-netcode (C++), pipeline-artist (Niagara), editor-operator (place, test) | 1 PR |
| **V2** | Lane beacons with distance plates (`SM_LaneBeacon`, `M_BeaconLamp`). | physics-netcode, pipeline-artist, editor-operator | 1 PR |
| **V3** | Billboards and `Data/Billboards.csv`, the sun sweep (with the shadow cost check), the cabin tells (bobblehead, air freshener, engine hum), the "Reduce motion" setting. | gameplay-coder (cabin tells, setting), physics-netcode (billboards), pipeline-artist, editor-operator | 1-2 PRs |
| **V4** (Could) | Climb-out at launch: clouds, Earth curve, sky fade. | physics-netcode, pipeline-artist | later |

**Smallest version worth playtesting:** V1 alone (dust plus the shrinking Earth). If the crew says "we're moving" with
just that, V2-V3 are polish and can wait behind milestone 4F.

**Where in the roadmap:** after the 4F ship layout pass and F6 (the windows have to be real glass first, ShipLayout
section 4). Low priority (Jake). It can slot in any time a physics-netcode slot is free, because it touches only new
files plus small additions to `AShipExteriorRoot` and the asteroid field's compression code.

## 8. Art (brief for the art-director, then pipeline-artist)

- **Dust motes:** pale Starlight `#FFF6D8` sprites at low opacity, additive, no texture beyond a soft dot. Streaks are
  the same sprite stretched. Field preset: warm grey grit.
- **Lane beacon `SM_LaneBeacon`:** about 3 m, a 60s traffic-cone-meets-buoy: striped Shuttle Orange and Hull Cream bands,
  a chrome cap, a rotating Starlight `#FFF6D8` lamp (emissive, 1.2 s turn; not amber, which sits
  next to the reserved Hi-Vis Yellow, and not blue, which means a waypoint), 40-80 tris for the body. Distance plate: a Hull Cream board
  with black stencil letters, bolted on crooked.
- **Billboard `SM_SpaceBillboard`:** 8 x 4 m board on two struts, 8 bulbs on the top edge (two dead), Gibby in the
  corner. Text by material text or a few baked boards. The 1960s roadside sign look from `Docs/ArtStyle.md`.
- **Bobblehead and air freshener:** small props for the cockpit (Gibby bobblehead about 12 cm, pine-tree freshener
  with a gopher face).
- **Origin planet:** reuse the planet in the levels; if none, a low-poly blue-and-white Earth with flat-shaded cloud
  bands.
- Everything must read against Deep Space `#14172E` in grayscale (value before hue, `Docs/ArtStyle.md`).

## 9. Test (editor-operator, then reviewer-qa)

2-player PIE (listen server plus one client, 100 ms emulated lag), cargo run:

- [ ] Parked on the pad and docked at the depot: no dust, no beacons. Lift-off: dust fades in as speed rises.
- [ ] Cruise on AUTO: from a cabin porthole streaks pass steadily; both machines see beacons pass the same porthole
  within 0.2 s of each other (screenshot pair).
- [ ] Pilot yaws hard left: dust and beacons sweep right; the sun patch slides across the floor on both machines.
- [ ] Drift to the port lane wall: port beacons pass close and fast.
- [ ] No mote is ever visible inside the cabin, hold, cockpit or airlock (walk the ship looking for them).
- [ ] A spacewalker on the hull sees the dust stream past; nothing collides with them.
- [ ] Asteroid field: rocks behave exactly as before (same hits, same radar) after the compression helper refactor.
- [ ] "Reduce motion" on: dots, no streaks, no sun sweep.
- [ ] `stat unit` and `stat niagara` within the section 5 budget with 4 players.
