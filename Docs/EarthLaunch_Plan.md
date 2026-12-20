# Earth Launch Plan: board on Earth, taxi to the runway, climb to space with no loading screen (stages E1-E6)

**Status (18 Dec 2026): spec only, nothing built.** Owner: game-designer. Moved up by Jake (20 Dec 2026): next for the
build thread right after mixed runs stage 14d merges (the cabin refit it waited on is merged, PR 46); see `Docs/Roadmap.md`, milestone 4E.
The space station end of the trip (the glass dome terminal) is its own plan: `Docs/DomeTerminal_Plan.md`.

Decisions are marked **[Jake, 18 Dec 2026]**. Every other call was made by Claude while Jake was away and is marked
**[Claude, 18 Dec 2026]**; change any. Numbers are placeholders: forces and tuning are physics-netcode's, money is
economy-designer's, the look is art-director's.

Read with: `Docs/MissionFlow_Plan.md` (phases 1-3), `Docs/ShipFlightDamage_Plan.md` ("The key decision", "F1 API"),
`Docs/PreflightChecks_Plan.md` (the launch key, the consequences), `Docs/PassengerRuns_Plan.md` (the gate),
`Docs/MotionIllusion_Plan.md` (the Origin layer, V1, and the climb-out, V4, which this plan replaces),
`Docs/ArtStyle.md` (Launch base palette, "Earth launch and the dome terminal").

Concept art (rendered low-poly sketches, not final art):
- `Docs/Art/EarthLaunch_Field_Concept.png`: Gibby Field, the boarding station on a sunny day.
- `Docs/Art/EarthLaunch_Ascent_Concept.png`: the four beats of the climb, runway to space.
- Source: `Docs/Art/earth_launch_concepts.html` (three.js scene; render notes at the top of the brief).

## What Jake asked for [Jake, 18 Dec 2026]

1. **Every mission starts on an Earth-like planet.** Cargo and passengers board at a station on the ground.
2. **The pilot drives the ship onto a runway and launches it into space.**
3. **No loading screen.** A smooth visual transition from the ground into space, then the flight to the destination.
4. **The boarding station can be simple and low poly,** but lit like a sunny day on Earth, with very basic trees in the
   distance.
5. (The other half of the ask, the glass dome terminal at the space station, is in `Docs/DomeTerminal_Plan.md`.)

This answers `Docs/Vision.md` open question 2 (launch from the ground or start in orbit): **from the ground.**

## Goal and player fantasy

"We're an airline." The crew loads up at a sunny little 60s airfield, the pilot trundles the shuttle out along the
taxiway like a bus driver who's late, lines up on the runway, floors it, and the whole crew watches the trees fall away,
the sky go from blue to pink to black, and the stars come out, all without the game ever stopping. Then it's the same
space trip as today.

Why it's fun and not just a cutscene:
- **The pilot has a real driving job.** Taxiing is easy to do badly: turns too fast, cut a corner onto the grass,
  forget to stop at the red bar. The cabin feels every bit of it.
- **The cabin is already in chaos.** Taxi turns and braking slide whatever wasn't strapped, the takeoff roll throws it
  aft, the climb tilts the floor. The pre-flight checks now have three moments to bite instead of one.
- **It's a show.** The climb out is the best view in the game, and every crew member gets it out of a window.

## The key rule still holds: the ship never moves

The 15 Dec 2026 rule stands (`Docs/Roadmap.md`, Decisions): **the shuttle interior never moves as a physics body.**
On the ground we do exactly what flight already does: the pilot drives a server-owned nav state, and **the airfield
moves around the still ship.** Taxi forward and the runway slides back under the nose; turn left and the field turns
right. Felt motion goes through `ShipMotionBridge` as it does in flight. So no new physics replication, no moving
platform, and co-op stays as stable as today. **[Claude, 18 Dec 2026]**

What this means in practice:
- The airfield (ground, taxiway, runway, terminal, trees, sun) is one exterior layer, `ShipExterior_Ground`, attached to
  one root that `AShipExteriorRoot` places from the nav state's ground pose (2D position and heading, then altitude in
  the climb). One transform per frame, not hundreds.
- The sun turns with the field, so shadows sweep across the cabin when the ship turns on the taxiway (the "sun sweep"
  from `Docs/MotionIllusion_Plan.md` 4.5 comes for free here).
- Nobody walks on the field while it moves: the doors are shut and the boarding gate is closed before the ship rolls
  (see "Off-block" below), so moving collision never meets a player.

## The mission at a glance, new version

| # | Phase (director) | What happens | Nav mode | Exterior |
| --- | --- | --- | --- | --- |
| 1 | Boarding | At Gate 3 on Gibby Field: load crates, board passengers, bags | Parked | HomeDock (the field, walkable) |
| 2 | Pre-flight Checks | As today, at the gate. The launch key now starts the engines | Parked | HomeDock |
| 3a | Launch: off-block and taxi | Gate closes, the pilot taxis along the blue line to the hold-short bar | **Taxi** (new) | **Ground** (new) |
| 3b | Launch: hold short, line up | Wait for "Gibby Ground" clearance, roll onto the runway, line up | Taxi | Ground |
| 3c | Launch: takeoff roll | Full throttle, rumble, rotate at speed | **TakeoffRoll** (new) | Ground |
| 3d | Launch: climb | Nose up, the field drops away, cloud puffs stream past | **Climb** (new) | Ground |
| 3e | Launch: cloud punch and ascent | A white-out hides the swap; booster kick; the sky fades to Deep Space | Ascent | Space |
| 4+ | Ticket check, Cruise, Events, Arrival... | Unchanged | Flight, Docking, Docked | Space, Depot |

The director keeps one Launch phase (no new phase in the enum, so the run-type tables, debug jumps and HUD keep working).
The sub-steps are nav modes and a replicated `ELaunchStep` on `ULaunchSequenceComponent`. The nav state takes over the
Launch auto-advance the same way it takes over Cruise (`SuspendAutoAdvance`): Launch ends when Ascent ends.
**[Claude, 18 Dec 2026]**

Time budget (AUTO from off-block, placeholders): taxi 45 s, hold short 3-8 s, line-up 8 s, roll 16 s, climb 12 s,
punch and ascent 14 s. About 1:45 in all, against 12 s today. A pilot who drives well saves about 15 s of taxi. The
mission gets about 1:30 longer; Boarding and Pre-flight keep their timers. economy-designer to check pacing against the
cargo run's 45 s Cruise (a launch longer than the flight is fine: the launch is the show, Cruise is the job).

## Gibby Field: the boarding station

Name: **Gibby Field**, Gopher Spacelines' home spaceport, "on Earth (or somewhere very like it)". The invented worlds
stay invented; Earth is Earth-ish on purpose so we never owe anyone a correct coastline. **[Claude, 18 Dec 2026]**

Layout (top view; real scale; the ship's pivot stays where it is in the test levels):

```
        trees / hills ring (300 m - 1.5 km out)                      trees
   ----------------------------------------------------------------------------
   ============================== RUNWAY 27 (1,600 m x 45 m) ========== >>> takeoff
                                         |  RED STOP BAR (hold short)
                                         |
                                         |  TAXIWAY A (blue diamond line)
          terminal (boomerang roof)      |
        +--------------------------+      |
        |  GATE 3 deck  <== SHIP ===+======+  (the line leaves the gate, turns twice)
        +--------------------------+
           cargo dock   bag drop   fuel truck            control tower (Googie saucer top)
```

What is there (Must unless marked):
- **Gate 3, the boarding deck:** a raised deck at the hold floor's height (so crates roll straight in), under a teal
  canopy with an orange fascia. It holds everything the home dock holds today: the departure board, the passenger
  queue, the BAG DROP mat, the client's crates on their pallets, the Ready to Launch button just inside the hold door.
  Stairs down to the apron (Should: a crate tipped off the deck is "lost on the apron").
- **The fuel truck** stands where the dock pump stands today, its hose to the fuel port. "Hose still plugged" is still a
  check; the rip now happens at off-block (see below).
- **The terminal:** a low Googie building with a boomerang roof, a glass front and a tilted pylon with a starburst and
  the GOPHER SPACELINES sign. Set dressing; not enterable in E1-E6 (a Could: walk in to the check-in desk).
- **The apron, taxiway A and runway 27:** flat tarmac (`Tarmac`, a new palette cell), Starlight runway markings, a
  Signal Blue dashed guide line with a diamond every fifth dash (the waypoint colour), Hull Cream edge posts with Ink
  bands, a red stop bar at the hold short.
- **The control tower** with a saucer cab: the voice of "Gibby Ground".
- **The ring of trees:** two shapes only, a fir cone and a lollipop blob on a walnut trunk, scattered 300 m to 1.5 km
  out, clumped near the buildings, never on the runway line. Beyond them, low faceted hills fading into the fog.
- **Sky and light: a sunny day.** One sun about 55 degrees up, warm Starlight white, soft shadows; Earth Sky overhead
  fading to a pale horizon; light height fog. A few low-poly cumulus puffs high up (they become the cloud deck in the
  climb). The lighting rig is the "Launch base (Earth)" preset in `Docs/ArtStyle.md`.
- **Set dressing (Should, pick three):** a windsock (orange), a water tower with a G, a FOLLOW ME car parked by the
  taxiway, a baggage tug, a row of runway approach lights, a cow-free pasture fence.

Scale and draw distance: real metres. The field is about 3 x 3 km; trees are instanced (two meshes, a few hundred
instances); the hills are a handful of big faceted meshes. Everything in this layer is Movable (it moves), so it is lit
dynamically. Budget: under 1 ms GPU at 4 players on Jake's PC; the field only draws until the cloud punch.

## Off-block: the moment the gate closes

The launch key (Pre-flight) now reads **"Start engines"**. Holding it as today ends Pre-flight Checks (the checklist
snapshot is unchanged) and starts Launch with **off-block**: **[Claude, 18 Dec 2026]**
- The rear door closes by itself if it is open and the gate's boarding bridge pulls back. (A door left unlatched is
  still unlatched: the checks keep their teeth.)
- **Everything that today happens at lift-off for the people and bags left behind now happens at off-block:** passengers
  outside are left at the gate, bags outside are lost luggage, forfeited crates are removed. It is the same code moved
  earlier (`Boarding closes` and `Lift-off` in `Docs/Mechanics.md`).
- **Crew outside at off-block** are driven aboard by the ground crew in the baggage tug: teleported to the crew quarters
  with the existing ground-crew sweep, fee "Baggage tug ride" (economy-designer; the old "Taxi fee: small and silly" in
  `Docs/PreflightChecks_Plan.md` finally gets its taxi). Could, later: a crew member outside can chase the ship and jump
  in through the rear door while it still taxis slowly, if the door was left open.
- **Hose still plugged** rips off at off-block (the fuel truck lurches, the hose whips, fee as today).
- The exterior switches HomeDock to **Ground**: the field stays visible but loses collision for walkers, the pawn wall
  comes on at the door, and "lost overboard" now means "lost on the runway".

## Taxi (the pilot drives)

The pilot sits at the existing flight deck; no new controls. **[Claude, 18 Dec 2026]**
- **Throttle** = engine power; the ship creeps at idle (2 m/s) and taxis up to **15 m/s** (fast for a taxi; it's a
  cheap airline). The throttle at zero with the yoke pulled back is the brake (a "BRAKE" lamp lights).
- **Yoke left and right** steers the nose wheel (turn radius about 25 m at walking pace, wider when fast). Pitch and roll
  do nothing on the ground.
- **The blue line** runs from the gate to the hold-short bar with two 90-degree turns, about 400 m. The course ball
  becomes a taxi guide in Taxi mode: its "line" shows how far off the centreline the nose wheel is.
- **Taxiway edges:** off the tarmac the gear hits grass. Speed is capped to 5 m/s, the cabin rumbles and bumps
  (small jolts on every loose body), and the bill gets "Mowed the infield" once (fee, economy-designer). AUTO, if pressed,
  steers back onto the line.
- **Edge posts and signs** knock over when the ship's footprint crosses them (cosmetic swap, a clunk, fee per post,
  capped). The check is 2D in nav space, like the asteroid hits: no physics.
- **Felt motion:** acceleration and braking push loose bodies fore and aft; turns push them outward (speed squared over
  radius); tarmac seams give a tiny regular tick (every 12 m) that makes speed readable in the cabin. A turn taken at
  full speed is a hard manoeuvre: one `KickAllLoose` outward, like a full-yoke turn in flight.
- **Who stands:** the seat belt sign is lit from Boarding to the end of Launch, as today. Passengers standing in the
  aisle stumble on hard braking and fall in fast turns (the existing reactions to motion impulses).
- **AUTO taxi:** on by default when nobody sits in the pilot seat, as AUTO is in flight. It follows the line at 6 m/s
  (was 8; see the decision under E1),
  stops at the bar, waits for clearance, and lines up. It never mows the infield but it is slow, so a crew that leaves
  it to AUTO spends about 13 s more (77 s, against 64 s for a scripted pilot at full throttle). The pilot takes over by moving the yoke past 0.35, as in flight.

### Hold short and the clearance (the co-op beat)

- The red stop bar (Hazard Red lamps, flashing triangle sign beside it) marks the hold short. The ship should stop
  before it.
- **"Gibby Ground"** (the tower) clears the ship 3-8 s after it stops at the bar: a PA line on the cockpit speaker and a
  flip of the bar from red to Go Green. **[Claude, 18 Dec 2026]**
- **Who hears it:** the copilot's side of the console has the radio handset and a lamp; the clearance plays on the
  cockpit speaker for everyone in the cockpit, and on a solo run the pilot's placard shows CLEARED. So a copilot (or a
  crew member in a cockpit jump seat) is the natural "Cleared! Go go go" caller.
- **Crossing the bar before clearance** is a runway incursion: Gibby Ground scolds the crew, a fee, and (Should) a crop
  duster roars low over the runway ahead so everyone gets the point. It never stops the run.
- Should: the copilot's taxi chart. Each contract's clearance names a route ("taxi via Alpha, Charlie"); taxiway letters
  are on signs at the junctions. A wrong turn means a longer loop back. Must is one fixed route.

## Takeoff roll and rotate

- **Line up:** past the bar the line curves onto the runway centreline. Lined up within 3 m and 5 degrees, the
  THROTTLE UP lamp lights.
- **Roll:** full throttle. The engines spool for 2 s (the existing Engineer gauge callout from `MissionFlow_Plan.md`
  phase 3 lives here now), then the ship accelerates at about 5 m/s squared. **The felt push aft is the old Launch
  push**: loose crates slide aft, the cart is kicked at roll + 2 s, every screen shakes, runway seams tick faster and
  faster.
- **Rotate:** at 80 m/s the ROTATE lamp lights and the pilot pulls back on the yoke. The nose lifts, the ticking stops,
  and the cabin floor tilts nose-up (cabin gravity tilt, up to 15 degrees: crates and bags slide aft along the floor).
- **Late rotate:** if the pilot hasn't pulled back by the last 300 m, AUTO rotates hard: a big jolt, everything loose
  bounces, "Rough rotation" mood hit like a gyro-off launch. No fee: the lesson is the jolt.
- **Door open on the roll** (the old "door open at lift-off" consequence): the rear door was left open or pops open on
  the roll; loose things slide aft and out onto the runway. Lost crates and bags are billed as lost overboard.
- **Abort (Could):** throttle to zero before rotate brakes hard (big forward lurch), taxi back to the bar. Not in E1-E6.

## Climb

- **Nav mode Climb:** the pilot holds the nose in a green climb band on the attitude ball (pitch about 20-30 degrees).
  Too steep: a stall buzzer, a shudder, the nose drops by itself. Too shallow: the climb is slower and the punch is
  later. AUTO flies the band exactly. Roll and yaw are damped hard; the pilot can't steer off the heading (the field is
  scenery, not a level to fly around). **[Claude, 18 Dec 2026]**
- **Altitude** is a nav value (0 to 1,500 m in about 12 s on AUTO). The Ground root moves the field down and back by it,
  at real scale: the gate, the terminal and the trees drop away under the wings and shrink toward the horizon. Fog
  thickens with altitude so the field softens rather than pops.
- **The cloud deck:** low-poly cumulus puffs between 1,200 and 1,600 m, a dressing layer driven by altitude (not by the
  nav position, so it's the same for every crew). They stream past the portholes in the last few seconds of the climb.
- **Felt motion:** a steady aft push (climb acceleration) and the nose-up floor tilt. Banking is damped, so no side
  slides.

## The transition: ground to space with no loading screen

The whole trip, from Gate 3 to the station, is **one persistent level**. Nothing travels; no map loads. Two tricks keep
it seamless. **[Jake, 18 Dec 2026: no loading screen; how is Claude's call, 18 Dec 2026]**

1. **Everything needed is already loaded before the ship moves.** The field (`ShipExterior_Ground`) and the space layers
   (stars, planets, the Origin Earth, the destination) are all in memory from Boarding. When destinations become
   separate sub-levels, the mission's destination sub-level is streamed in (hidden) during Boarding, never during the
   flight. The field's sub-level is streamed out after the punch, in Cruise, when a hitch can't be seen (and garbage
   collection is deferred until the ship is in Cruise).
2. **A cloud white-out hides the one moment where the scale changes.** The field is real scale; space is drawn small
   (the 50 m starfield sphere, the compressed planets). They never share a frame: the switch happens while every window
   is white.

The beats (times from rotate, AUTO; the concept sheet shows them as panels 1-4):

| Time | What every window shows | What the code does |
| --- | --- | --- |
| R+0 | The runway falls away; trees and the terminal drop under the wings | Nav mode Climb; Ground root moves down by altitude |
| R+0 to R+10 | Fog thickens, the sky overhead deepens a little, the field shrinks | Sky gradient driven by altitude; height fog density up |
| R+10 to R+12 | Cloud puffs stream past, thicker and thicker | Cloud layer by altitude |
| **R+12 to R+13.5** | **White-out:** cloud fills every window and the windshield | A post-process white blend on every machine (0 to 0.85 to 0 over 1.5 s) and a cloud card around the ship |
| **R+12.75 (peak white)** | (nothing visible changes) | **The swap:** exterior Ground to Space; field hidden and collision off; Space layers shown; the sky sphere starts at Earth Sky; the Origin Earth is shown big below the ship with a cloud sea on it; stars at alpha 0; nav mode Ascent |
| R+13.5 | Bright blue sky above a sea of cloud on a curving Earth | Origin layer at its launch size (`OriginStartDistanceCm`) |
| R+14 | **Booster kick:** a bang, a big shove aft, every screen shakes | The old 12 s Launch shake starts here (same tuning, `ShipMotionBridge`) |
| R+14 to R+24 | Sky fades from the zenith down: Earth Sky to Sunset Haze at the horizon band to Deep Space. The curve of Earth grows, with an Earth Sky rim glow | Sky sphere colour parameters on the ascent timer; Origin layer pulls away |
| R+20 | Stars fade in | Starfield alpha on the same timer |
| R+24 to R+26 | Shake settles; a Gibby PA line ("Welcome to space. Please keep your seat belts fastened until the captain has stopped screaming.") | Launch ends; Cruise (or Ticket Check) starts; V1's Origin shrink takes over |

Why a white-out and not a fade to black: black is a loading screen in every player's head; white is weather. It is also
fast (1.5 s), it happens at the most exciting moment, and the ship's own interior never goes white (only the glass and
the open-door view), so players can watch the crates fly about through it.

The sun: on the ground it is the field's sun (turns with the field). At the swap the space sun takes its direction from
the field's sun at that moment, so the shadows in the cabin don't jump. **[Claude, 18 Dec 2026]**

The Origin Earth: this is the `ShipExterior_Origin` layer from `Docs/MotionIllusion_Plan.md` 4.4 (stage V1). If V1 is not
built by E5, **E5 builds the Origin layer** and V1 only adds the dust. MotionIllusion's V4 (climb-out at launch) is
replaced by this plan.

Late joiners and respawns during Launch: they spawn in the crew quarters (as after lift-off today) and see whatever the
replicated nav state says (the field at its altitude, or space). A late joiner arriving during the white-out sees the
white-out from its current alpha; nobody needs to load anything.

## The pre-flight consequences, re-timed

| Item | Today (lift-off) | Now |
| --- | --- | --- |
| Hose still plugged | Ripped at lift-off | Ripped at **off-block** (the fuel truck lurches) |
| Door open | Open to space at lift-off | Things slide out on the **takeoff roll** (lost on the runway); after the punch, open to space as today |
| Door shut but unlatched | Pops 8 s into Cruise | Unchanged |
| Cart not clamped | Kicked aft at T+2 s | Kicked aft at **roll + 2 s**, and it rolls about on taxi turns |
| Loose crates ("Load shifted") | Measured at the end of Launch | Unchanged (more time to shift) |
| Gyro off (rough ride) | Launch at double intensity | The **roll and the booster kick** at double intensity |
| Seat belts | Thrown on launch jolts | Also on hard taxi braking, fast turns and a late rotate |

The results line (`Checks skipped: N | consequences: N | fixed in flight: N`) still appears after Launch ends.

## Co-op roles in the launch

| Players | Who does what |
| --- | --- |
| 1 | The pilot drives (or presses AUTO and runs back to catch the cart). The placard shows the clearance. |
| 2 | Pilot drives; the other sits in the copilot seat calling the clearance, or rides in the cabin catching what slides. |
| 3-4 | Pilot, copilot on the radio, one or two in the cabin and hold: the turns and the roll are when straps get tested. |

## Server and client

- **Server:** the nav state in its new modes (Taxi, TakeoffRoll, Climb; ground pose, altitude), the launch step, the
  clearance timer, the fees, the edge-post knock list, the off-block bookkeeping, felt motion to loose bodies.
- **Replicated:** the nav state (already at 30 Hz on the game state: add the 2D ground pose, heading and altitude, about
  12 bytes), `ELaunchStep`, the stop bar state, knocked posts (a bitmask), the white-out start time (server time, so
  every machine fades on the same clock).
- **Every machine (cosmetic, from replicated values):** placing the Ground root, the cloud layer, the sky gradient, the
  white-out, the star fade, the gear wheels spinning, the sun direction. Late joiners rebuild it all from the
  replicated values.
- **The pilot's machine:** may predict the Ground root locally from its own input later (as flight may), never the
  interior physics.

## Debug (not in Shipping)

`LaunchStep [offblock|taxi|hold|lineup|roll|climb|punch|ascent]` (jump), `TaxiStatus` (line offset, speed, fees),
`TaxiClear` (instant clearance), `TaxiAuto`, `NavAltitude <m>`, `Whiteout` (play the white-out alone), `SkyAscent <0-1>`
(scrub the sky fade), `ttm.Ground.Debug 1` (draw the taxi line, the footprint and the posts). `LaunchNow` keeps working:
it skips straight to the punch.

## Test plan (editor-operator, 2-player PIE, listen server + 1 client, `Net PktLag=100`)

1. Board at Gate 3 as today (crates and passengers); the client loads half.
2. Start engines with one crew member still on the apron: they are driven aboard, the fee is on the bill.
3. The client pilots the taxi: both screens show the field turning the same way within a ping; the sun's shadows sweep
   through the cabin on the turns.
4. Cut a corner onto the grass: rumble, speed cap, one fee. Knock a post: it falls on both screens.
5. Cross the bar before clearance once: incursion line and fee.
6. Leave the cart unclamped: it rolls on the turns and is kicked on the roll.
7. Rotate late on one run (AUTO rotates hard), on time on another.
8. Through the climb and the punch: no frame where the field and space are both visible; no hitch over 50 ms (stat unit);
   the white-out starts within 100 ms on both machines.
9. A third player joins mid-climb and again mid-ascent: they see the right sky.
10. Screenshots for art-director: the gate from the apron, the cockpit view on the taxiway, the climb at R+6, the white-out
    peak, R+20.

## Build stages

Each stage is small enough to test alone. Owners in brackets; editor-operator wires up and tests every stage;
reviewer-qa reviews and updates `Docs/Mechanics.md` after each.

- **E1. The ground layer and the gray-box field.** `ShipExterior_Ground` layer and root on `AShipExteriorRoot`; the
  exterior state Ground; nav mode Taxi with the 2D ground pose (throttle, steering, brake), AUTO taxi along a spline;
  a gray-box field (tarmac boxes, the line, the bar, a few tree cubes) in both test levels. Off-block moves the lift-off
  bookkeeping. [physics-netcode: nav and layer; gameplay-coder: off-block, the launch key's new label; editor-operator]
  **E1 gameplay code, as built (gameplay-coder, 20 Dec 2026).** All of it runs on the server in `ULaunchSequenceComponent`.
  Clients see it through its replicated state: `bLiftedOff`, the new `bTookOff`, `LaunchStep` and `Exterior`.
  - **Off-block** is the old lift-off, still at the start of Launch, in this order:
    1. the checklist snapshot;
    2. the hose rip;
    3. the ground crew sweep (forfeits, loose cargo, bags);
    4. crew outside ride the baggage tug to the crew quarters;
    5. the loose crates' start points (STRAPS);
    6. the rear door shuts by itself;
    7. exterior **Ground** and step **Taxi**.

    Passengers outside are left behind at off-block, because the passenger manifest follows `HasLiftedOff`.
  - **Takeoff** happens when the server nav first reaches Ascent, Flight, Docking or Docked. The flight check polls for it at 4 Hz. It brings:
    - the gyro rough ride;
    - the door-open consequence (the unlatched pop still waits for Cruise);
    - the cart kick at +2 s;
    - the old shake and its Launch timer;
    - exterior **Space** and step **Ascent**.

    It also comes at once in three cases: there is no nav state; `LaunchNow` was used; a debug jump left Launch first.
  - **[Claude, 20 Dec 2026] The Launch timer starts at the takeoff, not at off-block.** Started at off-block, it would end the phase mid-taxi.
  - **[Claude, 20 Dec 2026] The straps start points are taken at off-block**, so the taxi turns count toward "Load shifted". They are still measured when Launch ends by any route.
  - **[Claude, 20 Dec 2026] The door shuts at off-block but is never latched.** The Door check still bites: a shut but unlatched door pops 8 s into Cruise.
  - **[Claude, 20 Dec 2026] The baggage tug reuses the ground crew shuttle fee** (`GroundCrewShuttleFee` on the template). The ledger line is "Baggage tug ride: <name>". There is no new data field. The fee is **200 per player**, the built value (economy a2493c7; the plan's 100 was the old placeholder). economy-designer can split it later.
  - **[Claude, 20 Dec 2026] Exterior Ground.**
    - Actors tagged `ShipExterior_Ground` are shown with collision at HomeDock, so the gate deck stays walkable.
    - At Ground they are shown with no collision; at Space and Depot they are hidden.
    - The tag is checked before `ShipExterior_Dock`. A gate deck tagged with both stays in view as the ship pulls away; dock-only actors (the bridge) vanish at off-block.
    - The pawn wall is on at Ground and in Space.
    - Lost overboard is checked at Ground ("lost on the runway"). The draft stays space-only.
    - `Ground` is appended last in `EShipExterior`.
  - **[Claude, 20 Dec 2026] `ELaunchStep`** (None, Taxi, HoldShort, LineUp, TakeoffRoll, Climb, Punch, Ascent) lives in `Preflight/LaunchSequenceTypes.h`. E1 sets only Taxi and Ascent. From E3 the nav calls `ULaunchSequenceComponent::SetLaunchStep(ELaunchStep, const TCHAR* Why)`, which never sets or passes Ascent.
  - **Wording.** The launch key reads "Start engines" ("Start engines with N unsigned (3 s)"). In Launch, the Next step line says who is taxiing (you, a crew member, AUTO or nobody) until the takeoff, then "Hold on! Lift-off."
  - **Open hook (closed by 57a69fc: `ServerSkipGround` exists) (physics-netcode):** `LaunchNow` takes off at once on the gameplay side, but the nav still taxis. Wanted: `UShipNavComponent::ServerSkipGround(const TCHAR* Why)` to jump Taxi to Ascent. The call site has a TODO in `ULaunchSequenceComponent::Liftoff`.
  - **[Claude, 20 Dec 2026] AUTO taxi speed 6 m/s** (`FShipTaxiTuning::AutoSpeedMs`, was 8; Economy.md item 96). At 8 m/s AUTO's 67 s tied a human pilot, so flying the taxi earned nothing. At 6 m/s AUTO takes 77 s in the headless test; a scripted pilot at full throttle (15 m/s, with a hard stop on the way) takes 64 s. The economy sims already pass at 6.
  - **[Claude, 20 Dec 2026] AUTO rejoin and the stray hold (physics-netcode, editor round fix).**
    - AUTO more than `AutoRejoinCrossM` (6 m) off the line, or facing more than 60 deg off it, drives back at most `AutoRejoinSpeedMs` (4 m/s). It aims 40 m along the line past the nearest point ahead of the ship's furthest progress, turning round at full lock if she faces away. It never heads for a point behind that progress (10 m slack) or before the line's start. Before this, AUTO once followed the line's backward extension 223 m behind the gate and drove back through the terminal area.
    - Nobody steering (AUTO off, the yoke centred and the lever at idle, or no pilot input) more than `StrayHoldCrossM` (30 m) off the line: the nose wheel centres and she brakes to a stop until someone touches the yoke or the lever. The panel says so.
    - Taking the yoke from AUTO with a small sideways tap holds AUTO's nose wheel for up to 0.6 s, so the tap does not swing the nose. The hold lets go at once when the yoke centres or goes past 0.5 (deliberate steering). The AUTO button never holds.
    - The taxi always ends: if AUTO, once the backstop has handed it the taxi for good, still has not lined up by the hard limit, the nav skips the rest of the ground (`ServerSkipGround`, logged as a warning). The hard limit's clock starts at the backstop and is sized for what AUTO still has to drive: (distance left along the line + 2 x distance off it + 60 m) / `AutoSpeedMs` x 1.5 + 60 s. That is 174 s from the gate, so a pilot who dawdles until the backstop is not cut off mid-field. AUTO's rejoin aim runs on past the line's end along the runway and stays at least 30 m from the mains, so it cannot circle it; AUTO may line up anywhere along the runway past the end.
    - Lined up now counts anywhere from 3 m short of the line's end to 150 m past it (was 40), so AUTO back from a rejoin can straighten up on the runway.

  **E1 playtest checklist (reviewer-qa, 20 Dec 2026; run after the editor round).**
  - Solo: start engines with everything signed. The gate door shuts, the field stays, the ship taxis on AUTO to the red stop bar and the climb follows. Take the yoke at the start: you steer and brake; let go and press AUTO: it carries on. Leave the seat: AUTO takes over. Do nothing for two minutes: the backstop ends the taxi.
  - Solo: `LaunchNow` from Boarding and from the checklist (no door fee with an armed unlatched door, no stuck taxi), `MissionNext` during the taxi, `ttm.Taxi skip`, `ttm.Taxi start` on a level with no Launch phase.
  - 2 players: the client sits in the pilot seat and drives; both screens show the field turning the same way. The host stands on the ramp at "Start engines": the tug takes them aboard once and bills "Baggage tug ride". A third join (late) mid-taxi sees the field in the right place, hears no old shake, and is not stuck outside.
  - Lag (`Net PktLag=100`, then 200 with loss): the field does not jump or snap at the moment the Taxi ends; the pilot's steering feels late but steady; the nose wheel and line readout on the client match the server within a ping.
  - Break it: stand in the doorway or leave a crate in it when the engines start; throw cargo out of the door during the taxi (lost on the runway, one fee); disconnect the pilot mid-taxi (AUTO takes over); disconnect the host's partner at off-block; press the launch key twice and spam the AUTO button; unlatch the door and press `LaunchNow`; die or respawn during the taxi (spawn at the crew quarters, inside); drive off the line to the grass (the field has no grass rule until E3); brake to a stop short of the end and wait.
- **E2. Gibby Field art.** The gate deck and canopy, the terminal, the tower, the fuel truck, trees (two meshes, instanced),
  hills, runway markings, the sunny rig preset. The departure board, bag drop and crates move onto the gate deck.
  [art-director brief exists: `Docs/Art/EarthLaunch_DomeTerminal_Brief.md`; pipeline-artist; editor-operator]
  **E2 art built offline (20 Dec 2026):** 21 field meshes plus landing gear (`build_earthfield.py`, FBX in
  `Art/FirstPlayable/FBX/`, renders `50_*` and `51_*`), passed art-director Review 1 with its fixes; not imported yet.
  **[Claude, 20 Dec 2026] The gear retracts after takeoff:** each leg folds 90 degrees about its top hinge (mains
  inward, nose to starboard) in the Climb, with a felt clunk; it drops again before landing on Earth if that ever
  exists. The apron-to-hold-floor height is 2.2 m (`GD_H`); E1's ground layer must match it.
- **E3. Taxi gameplay.** The line offset on the course ball, grass and fees, edge posts, the hold-short bar and Gibby
  Ground's clearance, the incursion, felt motion on the ground (pushes, seam ticks, turn kicks), passengers reacting.
  [physics-netcode: felt motion; gameplay-coder: clearance, fees, lamps, PA lines; economy-designer: fees]
  **Fee numbers for the E3 build (economy, 20 Dec 2026; rows in `Data/Milestone3_Economy.csv`):** `MowedInfieldFee` 50
  once, `RunwayFurnitureFeePerPost` 40 with `RunwayFurnitureMaxPosts` 3, `RunwayIncursionFee` 150 once; category Other.
  The four fees are fields on `FPreflightConsequenceFees`, set on the run's template.
  **E3 gameplay code, as built (gameplay-coder, 20 Dec 2026).** `UGibbyGroundComponent` on the game state
  (`Preflight/GibbyGroundComponent.h/.cpp`).
  - **Server.** It listens to the nav's `OnTaxiEvent`.
    - **Stopped at the bar:** it clears the ship 3-8 s later (`SetTakeoffClearance(true)` plus the radio line).
    - **Crossed the bar uncleared:** "Runway incursion" (150) once, and the scolding.
    - **First wheel on the grass:** "Mowed the infield" (50) once a run.
    - **Each edge post:** "Runway furniture: edge post N" (40), at most 3 billed; every hit gets a line.
    - **Fees:** all are billed in phase Launch, category Other.
    - **Stray hold:** it polls `GetTaxiStats().StrayHoldCount` at 2 Hz. No nav event was needed.
  - **Replicated.** The `bCleared` and `bIncursion` flags, plus a PA counter and the last line, so every machine plays each line once. Late joiners hear nothing old.
  - **Every machine.** The stop bar meshes are found by mesh name or by actor tag:
    - `SM_Field_StopBar` (tag `StopBarRed`) is shown until cleared;
    - `SM_Field_StopBar_Clear` (tag `StopBarGreen`) is shown after;
    - `SM_Field_StopBar_SignLamps` (tag `StopBarBlink`) blinks at 0.8 s while red.

    This sets component visibility, so the exterior switch's actor hiding still wins in space.
  - **Debug.** `ttm.GibbyGround [status|clear]`; `clear` is the plan's `TaxiClear`.
  - **Review fixes (20 Dec 2026).**
    - **The nav's backstop clearance.** It is mirrored from `HasTakeoffClearance()`: the bar goes green and the whole crew hears "Oh, go on then: cleared for takeoff".
    - **PA lines.** They replicate as a ring of the last 4 lines with a sequence number. Each machine shows every line it missed, oldest first, 3.2 s apart.
    - **Late joiners.** A joiner takes its first update as the baseline and never hears old lines.
    - **The stray-hold line.** It plays at most once per 30 s (`StrayHoldPACooldownSeconds`).
  - **[Claude, 20 Dec 2026] AUTO can pay taxi fees.** If AUTO, after a pilot's swerve, drives back across grass or posts on its way to the line, the fees stand: the pilot caused them.
  - **E3 editor round fixes (gameplay-coder, 20 Dec 2026).**
    - **The cockpit radio** skips the docking station and the crew jump seats (they are APilotSeats too), so only the pilot's and copilot's seats count.
    - **[Claude, 20 Dec 2026] Standing passengers on the ground.** From off-block to the takeoff, grass bumps, seam ticks and the roll and climb rattle (gyro on) never make anyone stumble. Only a hard brake or turn does: a Sway at the hard-stop level (`GroundStumbleMinSwayStrength` 1), or a Kick of 0.5 or more. Each passenger stumbles at most once per `GroundStumbleCooldownSeconds` (3 s). Before this, the grass drained 4 passengers from Uneasy 47 to Furious 0 in 60 s.
    - **AUTO overrun** (CrossedHoldShort index 2, provisional until physics-netcode confirms): no incursion fee. Gibby says "Bit of a skid past the bar there. We'll let that one slide."
    - **Edge posts:** the log and the fee now give the same 1-based number.
  - **[Claude, 20 Dec 2026] The clearance radio line is heard only in the cockpit.** That means the seated pilot, and anyone within 6 m of a flight-deck seat (`CockpitRadioRadiusCm`). Everyone sees the bar turn green. On a solo run the Next step line says "CLEARED"; in co-op it does not, so the copilot gets to call it. Every other line plays for the whole crew.
  - **[Claude, 20 Dec 2026] Passengers on the ground.** From off-block to the takeoff, a `Kick` impulse weaker than `ThrowMinJoltStrength` (0.5) is ignored: grass bumps and seam ticks are only a rattle. A stronger kick (a hard turn kick) throws unbelted seated passengers and may knock standing ones over. A throw counts for SEAT BELTS ("Passenger thrown from seat") as a launch throw does. A hard brake or turn push (`Sway`) makes standing passengers stumble, as in flight.
  - **[Claude, 20 Dec 2026] Next step lines.** HoldShort:
    - for the pilot: "Hold short at the red bar until Gibby Ground clears you...";
    - for the others: "Holding short for Gibby Ground's clearance: listen to the cockpit radio and call it out".

    LineUp:
    - for the pilot, flying by hand: "Line up on the runway centreline and stop...";
    - otherwise: "Lining up on runway 27. Hold on to anything loose!"

  **E3 nav side, as built (physics-netcode, 20 Dec 2026).** Server sim in `Flight/ShipNavTaxi.cpp`; knobs in `FShipTaxiTuning`.
  - **Interface.** `OnTaxiEvent(ETaxiEvent, Index)` (server): EnteredGrass, LeftGrass, HitEdgePost(post), StoppedAtHoldShort,
    CrossedHoldShort(1 cleared, 0 incursion), LinedUp. `GetTaxiAlongM`, `GetHoldShortAlongM`, `IsOnGrass` (any side);
    `SetTakeoffClearance`, `HasTakeoffClearance`, `IsHoldingShort` (server); `GetKnockedEdgePosts` (replicated). The nav sets
    the launch step HoldShort (stopped at the bar) and LineUp (past it).
  - **Hold short.** Uncleared, AUTO stops the nose wheel `HoldShortAutoGapM` (1 m) before the bar (it lands about 0.5 m
    short) and waits. Stopped (under 0.3 m/s) within `HoldShortStopWindowM` (15 m) of the bar uncleared = StoppedAtHoldShort,
    once per taxi. No tower (no `UGibbyGroundComponent` on the game state): the nav clears itself 3 s later; the backstop clears it too.
    **[Claude, 20 Dec 2026] AUTO always stops at the bar if it physically can:** back on late (the 2P overrun: off the
    grass at full throttle, AUTO on about 13-18 m short), it brakes as hard as it takes, up to the full brake (3 m/s^2;
    the cabin feels it and loose things get the hard-stop kick). If even that can't stop it, the crossing is
    `CrossedHoldShort` **2 (AUTO overrun: no incursion fee, a mild Gibby line)**; AUTO stops as soon as it can past the
    bar, waits 3 s (or the clearance, or the pilot's yoke), then lines up.
    **[Claude, 20 Dec 2026, E4 2P fix]** Between the two, AUTO brakes firmly (up to 1.26 m/s^2, under the line the cabin
    feels) as soon as the gentle profile can't make its stop point, so an early takeover reaches the bar slowly. The hard
    stop stays at the pilot's own full brake (3 m/s^2): AUTO never out-brakes the pilot. On at 8.3-8.7 m/s 10 m out
    (v^2/6 = 11.5-12.6 m), no brake stops her: index 2, stopped 1.5-2.6 m past the bar (headless fast83 / fast87).
    **[Coordinator design call, 20 Dec 2026]** Keep the 3 m/s^2 cap: a takeover at top speed about 10 m out may end as
    an index 2 overrun under 3 m, with no fee.
  - **Grass.** Any wheel (nose, either main at +-1.95 m) off `AShipExteriorRoot::TarmacRectsM` (E2 apron, taxiway A,
    runway 27). Speed bogs to `GrassMaxSpeedMs` 5 at `GrassDecelMs2` 2; LeftGrass after 0.5 s all on the tarmac. The
    `bOnGrass` bit rides in the nav snapshot.
  - **Edge posts.** A wheel within `EdgePostHitRadiusM` 1.2 m: once per post per mission, replicated `KnockedEdgePosts`,
    every machine swaps to `SM_Field_EdgePost_Down` (gray box: the post turns red). Stood up again at the mission reset.
  - **Felt motion on the ground.** The ground's acceleration (braking, turns) through `SetNavFeltMotion` x
    `GroundFeltScale` 1 (AUTO capped under CalmG: it moves nothing). A hard turn or stop over `TurnKickG` 0.22 by the
    pilot: one `KickAllLoose` (45-60 cm/s, Kick strength 0.56-0.75: throws the unbelted). Seam camera ticks every
    `SeamSpacingM` 12 (`SeamJolt` 0.12); grass bumps every ~`GrassBumpSeconds` 0.7 (vertical `GrassBumpKickCmS` 25,
    strength 0). Standing passengers sway over `PassengerSwayG`. Players are not pushed on the ground (limit).

  **E3 playtest checklist (reviewer-qa, 20 Dec 2026; after the editor round).**
  - Solo: AUTO stops at the bar, the lamps blink red, 3 to 8 s later the bar goes green and AUTO lines up; no fee. Drive by hand: stop 5 m short, wait, then cross. Cross without waiting: one "Runway incursion" 150 and no green bar. Put a wheel on the grass: speed drops to 5 m/s, one "Mowed the infield" 50 however often you return. Knock 4 edge posts: three bills of 40, four PA lines, all four lie down.
  - 2 players: the copilot sits in the cockpit and hears the clearance, the other in the hold does not, both see the bar turn green. The client pilots and knocks a post: both screens show it down. A late join after a knocked post sees it down and hears no old line. Hard turn with an unbelted passenger and a loose crate: both are thrown once.
  - Lag (`Net PktLag=100` and 200 with loss): the lamp change and the post swap arrive within a ping, no line plays twice.
  - Break it: `LaunchNow` and `MissionNext` while holding short (no late clearance PA, nothing billed); disconnect the pilot at the bar; wait 120 s at the bar with a silent tower; stop 20 m short of the bar (outside the window) and cross; spam the AUTO button at the bar; start a second mission and check the posts stand and the fees can bill again.
- **E4. Takeoff roll, rotate and climb.** Nav modes TakeoffRoll and Climb, the roll push (the old Launch push moved
  here), rotate, late rotate, the floor tilt, the climb band, altitude driving the Ground root, consequences re-timed.
  [physics-netcode; gameplay-coder for the consequence timing]

  **E4 nav side, as built (physics-netcode, 20 Dec 2026).** Server sim in `Flight/ShipNavTakeoff.cpp`; knobs in
  `FShipTakeoffTuning` (`FShipNavTuning::Takeoff`, per mission template).
  - **Flow.** Taxi LinedUp -> nav `TakeoffRoll` (THROTTLE UP lamp) -> lift-off -> nav `Climb` -> `ClimbTopAltitudeM`
    (1,500 m) -> nav `Ascent`. **[Claude, 20 Dec 2026] Ascent comes at the top of the climb**, so gameplay's takeoff
    (exterior Space, the booster shake, the Launch timer) still fires on the first Ascent, now the moment E5's white-out
    peaks. LaunchNow / `ServerSkipGround` from the roll or the climb goes straight to Ascent. The nav sets the launch
    steps TakeoffRoll (throttle up), Climb (lift-off) and Punch (`ClimbPunchAltitudeM` 1,200 m, the cloud deck).
  - **Roll.** The lever spools the engines (`ThrottleSlewPerSecond` 0.5: 2 s to full), then `RollAccelMs2` 5 x throttle;
    idle coasts at 1.5. The nose wheel holds the runway centreline (the taxi line's end, its last heading). AUTO throws
    the throttle up `AutoRollDelaySeconds` 1.5 after lining up; nobody does it for `RollWaitSeconds` 30 s (or the roll goes
    nowhere for 60 s): AUTO for good.
  - **Rotate.** ROTATE lamp at `RotateSpeedMs` 80. Pulling back (from 72 m/s) lifts the nose about the mains at up to
    `RotatePitchRateDegS` 4 (AUTO 3), at most `GroundMaxPitchDeg` 10 on the wheels (tail strike about 12); lift-off at
    `LiftOffPitchDeg` 7. AUTO: off about 840 m down the runway at about 92 m/s, 21 s after the throttle up.
  - **Late rotate.** Rolling with `LateRotateRunwayM` 300 m of runway left (the centreline walked to the tarmac's end:
    about 1,425 m from the line-up point; 1,400 without tarmac rects): AUTO takes over for good and yanks the nose up at
    12 deg/s, one `KickAllLoose` of `LateRotateKickCmS` 120 aft-and-up (strength 1.5: throws the unbelted), camera 2.5.
  - **Climb.** Speed + `ClimbAccelMs2` 35 x throttle to `ClimbMaxSpeedMs` 450 (scenery numbers); altitude rises at speed x
    sin(pitch), the field slides back at speed x cos(pitch). The band `ClimbBandMinDeg` 20 to `ClimbBandMaxDeg` 30, AUTO
    holds `ClimbAutoPitchDeg` 25 (lift-off to 1,500 m in about 12.6 s). Over 30: the speed bleeds and the cabin shudders
    (small rattles, strength 0.3); over 36 (`StallMarginDeg` 6): the stall, the nose drops by itself at 8 deg/s until back
    in the band. Never under 5 deg or 40 m/s; roll and yaw locked. Not at the top 40 s after lift-off: AUTO for good.
  - **The field.** `AShipExteriorRoot::ComputeGroundLayerTransform` takes the altitude and the nose-up: the field turns
    about the mains' contact point (the tail goes down on the rotate) and drops by the altitude. Every machine draws it
    from the replicated state (`AltitudeM` rides in the ground block, 5 cm steps; the pitch is the attitude).
  - **The cabin.** The push aft `RollFeltAftG` 0.35 x throttle on the roll, `ClimbFeltAftG` 0.15 in the climb, plus the
    floor tilt (pitch x `FloorTiltShare` 0.6, at most `MaxFloorTiltDeg` 15, so 6 deg on the wheels): about 0.45 g on the
    roll, 0.41 g in the climb, on AUTO too (crates and bags slide aft; standing passengers sway). Clients get the same
    sample for the player drift. The volume's launch shake (jolts and camera, its own push off) runs from the throttle up,
    renewed every 3.5 s, at `RollShakeIntensity` 0.5 / `ClimbShakeIntensity` 0.4 x `SetLaunchRoughness` (gyro off = 2);
    the booster's shake at Ascent replaces it. Seam camera ticks on the roll speed up with the speed (at most every 0.15 s).
  - **The gear.** The E2G_ legs on the hull (found by mesh) fold 90 degrees from `GearUpStartAltitudeM` 15 to
    `GearUpEndAltitudeM` 70 (mains inward, nose to starboard; every machine from the altitude), up from then until the
    mission reset. The clunk at the top: camera `GearClunkJolt` 0.6 and a 20 cm/s hop (strength 0.25).
  - **Interface for gameplay.** `OnTaxiEvent` gains RollStarted, RotateSpeed, Rotated (1 in time, 0 late), LiftOff,
    GearUp, Stall (1 starts, 0 ends). `SetLaunchRoughness(float)` (server; before or at RollStarted). Any side:
    `IsGroundLaunch`, `GetAltitudeM`, `IsThrottleUpLampOn`, `IsRotateLampOn`, `GetClimbBandState` (-1/0/1/2),
    `GetGearRetract`, `GetTakeoffTuning`; server `GetTakeoffStats`.
  - **Timeline on AUTO, measured headless 20 Dec** (R = the pull at rotate speed, 17.0 s after the throttle up): lift-off
    R+2.3 (91.9 m/s, 846 m rolled, 582 m of runway left), gear up R+4.5, Punch (1,200 m) R+13.0, Ascent (1,500 m) R+14.6
    (climb 12.3 s, 83 % in the band, felt max 0.42 g). Same at 30/60/120 Hz. E5 keys the white-out to the altitude (Punch to
    the top is 1.6 s on AUTO), not to a clock, so a slow climb by hand still peaks at the swap.
  - **Where she punches the clouds** (the mains over the field, m): AUTO (3667, -323) at Punch, (4319, -323) at the top;
    the runway heading is +X along y = -322.5, so the cloud deck belongs about 3.7 km down the runway's line, 1.2 km up.
    By hand it varies with the pitch: (3315, -323) after a stall, (4033, -323) after a late rotate.
  - **Gear fold, checked headless:** the leg bounds move from hull Y -199/+199 to -132/+132 (mains inward) and the nose
    from Y 0 to +47 (starboard), z -101 to -42 (up into the hull).
  - **[Art Review 5, E6] Gear up = hidden.** No wheel wells and no gear-door meshes: once the retract reaches fully up, the
    legs and their wheels are hidden on every machine; the moment it is under fully up (lowering, or the reset to the gate)
    they show again. Derived from `GetGearRetract()` (the replicated mode and altitude), so a late joiner gets it too.
    Headless: every climbing case checks all gear parts shown at the taxi's start and all hidden at the end.
  **E4 gameplay side, as built (gameplay-coder, 20 Dec 2026).** All of it is on the server unless marked.
  - **The roll consequences.** `ULaunchSequenceComponent` binds the nav's `OnTaxiEvent`. At RollStarted it resolves the gyro, the door and the cart, once (`ResolveRollConsequences`):
    - **Gyro off:** "Rough ride" fee and `SetLaunchRoughness(2)`.
    - **Door open:** "Cargo door open on the takeoff roll" (the door-open fee).
    - **Shut but unlatched door:** pops in Cruise as before.
    - **Cart:** the kick comes 2 s into the roll, from the ground flight check.

    Without a roll, the takeoff resolves them instead: LaunchNow, a level without a ground layer, or a jump.
  - **Kept at the takeoff (Ascent):** exterior Space, step Ascent, the Launch timer, and the booster shake (doubled with the gyro off). An open door gets the draft from here: "open to space".
  - **Lost on the runway, lost in the climb.** From off-block to lift-off, anything that leaves the hull is billed "Lost on the runway: X" ("Lost luggage: X (on the runway)"). From lift-off to the takeoff at Ascent, it is "Lost in the climb: X" ("Lost luggage: X (in the climb)"). Lift-off is the nav's LiftOff event, or above 5 m as a backstop. Both cost the same as overboard.
  - **Late rotate** (Rotated 0): `MoodRoughRotation` -10 to everyone aboard, once, no fee.
  - **[Claude, 20 Dec 2026] Passengers on the roll and in the climb.** With the gyro on, the nav's launch shake (LaunchJolt) between off-block and the takeoff throws nobody from a seat and makes nobody stumble (superseded by the E3 editor round fix: standing passengers stumble only on a hard brake or turn). With the gyro off (the rough ride) it throws and knocks down as the old launch did. The booster's shake after the takeoff is unchanged. Weak kicks still do nothing on the ground; the late-rotate kick (strength 1.5) throws the unbelted.
  - **E4 2P round fixes (gameplay-coder, 20 Dec 2026).**
    - **The roll's and the climb's steady push** is the nav's felt-motion Sway, about every 3 s. With the gyro on, it no longer makes standing passengers stumble during the TakeoffRoll, Climb and Punch steps. With the gyro off, it still does. Hard events are unchanged: the late rotate, the stall, the booster.
    - **[Claude, 20 Dec 2026] A jump out of Launch before RollStarted** (MissionNext during the taxi) resolves the roll consequences as LaunchNow does, once each:
      - gyro off: the rough ride, 200;
      - cart unclamped: the kick at the takeoff + 2 s, then 200 if it runs away;
      - door open: 300.
      
      Before, it read as "no Launch" and settled everything quietly. A jump from before off-block (the pre-flight straight to Cruise) still bills nothing.
    - **The taxi fees** (mowed, edge posts, incursion) are recorded under the Consequences category ("Checklist consequences"), not Other, which logged a missing-category warning. `Docs/Economy.md` says Other; economy-designer should update it.
  - **[Claude, 20 Dec 2026] The cargo door controls.** In the climb they count as in space (the EVA airlock owns the door at 1 km up); on the takeoff roll they do not. The EVA airlock has its own refusals: "No cycling on the taxiway", "on the takeoff roll", "in the climb". The lever says "Not during launch".
  - **Lines.** Each plays for the whole crew unless marked; the stall horn is cockpit only, at most once per 10 s.
    - Gibby Ground at RollStarted: "Rolling! Have a lovely flight, and do write."
    - Gibby PA at LiftOff and at GearUp.
    - The stall horn: "STALL! STALL! Nose down into the green band!"
  - **Next step lines (each player's HUD).**
    - **TakeoffRoll:** "THROTTLE UP" / "ROTATE" from the nav's lamps.
    - **Climb:** the climb band state ("too steep", "too shallow", "STALL").
    - **Punch:** "Into the clouds! Hold on!"
    - **Not the pilot, or AUTO flying:** a hold-on line.

  **E4 playtest checklist (reviewer-qa, 20 Dec 2026; after the headless and editor rounds).**
  - Solo: AUTO lines up, the THROTTLE UP lamp is lit, 1.5 s later she rolls; ROTATE lights at 80 m/s; AUTO rotates, lifts off, holds the band, the gear folds from 15 to 70 m with one clunk, Ascent at 1,500 m. Fly it by hand: throttle up, pull at the lamp, hold 20 to 30 deg; pull to 40 deg and hear the horn, let go and see the nose drop. Never touch the throttle for 30 s (AUTO takes the roll). Pull back too early (under 72 m/s): nothing happens.
  - Late rotate: roll but never pull; at 300 m left AUTO yanks her off, unbelted passengers are thrown and every passenger aboard loses 10 mood, no fee.
  - Consequences: gyro off, door open, cart unclamped, one at a time: each bills once, at the throttle up (cart 2 s later), not twice at the takeoff. `LaunchNow` with each armed: billed once at the takeoff. `MissionNext` during the taxi, the roll and the climb: each bills once; the nav lands in Cruise (see the known limit for the roll and climb).
  - 2 players: the client pilots the roll; both screens see the field drop and tilt smoothly, the gear fold and the stall horn only in the cockpit. A late join mid-climb sees the gear in the right state and the field at the right height, and hears no old PA.
  - Lag (`Net PktLag=100` and 200): no jump of the field on lift-off or at Ascent that shows on screen; the pitch matches the floor tilt within a ping.
  - Break it: open the cargo door and throw cargo out on the roll (billed "Lost on the runway"); unbuckle everyone before the late rotate; spam the AUTO button on the roll; disconnect the pilot on the roll and in the climb; try EVA cycling on the taxi, roll and climb (refused with a line); a crate on the floor at the rotate (slides aft).
- **E5. The sky transition.** Cloud layer, the white-out, the swap at peak white, the sky gradient and star fade, the
  booster kick, the Origin Earth hand-off (builds the Origin layer if V1 hasn't), streaming rules (destination loaded in
  Boarding, field unloaded in Cruise). [physics-netcode: timeline and layers; pipeline-artist: clouds, sky material,
  Origin Earth with cloud sea; editor-operator: the hitch test]

  **E5 sky side, as built (physics-netcode, 20 Dec 2026; code written with the editor open, headless checks not run
  yet).** `AShipExteriorRoot` (`Flight/ShipExteriorSky.cpp`; knobs in `FShipSkyTuning`, the root's `Sky`). Every
  machine draws it from the replicated state only: the nav's `AltitudeM` and mode, `FShipNavLegInfo::AscentStartServerTime`
  (new, replicated with the leg info) and the launch sequence's exterior. No RPCs; a dedicated server skips it.
  - **Found in the level, not wired by hand:** the field dome (a ground layer mesh in `M_SkyGradient`), the starfield (tag
    `ShipSky_Starfield`, else the mesh in `M_Starfield`; it wears a MID of `Sky.SpaceSkyMaterial`, else of the dome's
    material, from BeginPlay: it is hidden until the swap anyway), the white-out (the post-process volume whose
    blendables hold an `M_PP_WhiteOut` instance; swapped for a MID), the punch shell (tag `ShipSky_PunchShell`, else the
    actor showing `SM_Cloud_PunchShell`), the Origin Earth (tag `ShipExterior_Origin` or `OriginActors`). The log line
    `[Sky] E5 pieces:` lists what was found, and every fog or light not tagged `ShipExterior_Ground` (those stay on in space).
  - **The white-out.** `WhiteAlpha` 0 at the Punch (`ClimbPunchAltitudeM` 1,200 m) rising with the altitude to
    `WhitePeakAlpha` 0.85 at the top (`ClimbTopAltitudeM`), never falling in the climb; held at the peak in Ascent until
    this machine's exterior turns Space; the frame it does, the white is set to the peak (so a skip off the runway or
    LaunchNow at the gate flashes white instead of popping), then eased out (smoothstep) over `WhiteFadeOutSeconds`
    1.25. The shell shows while the white is above 0. A late joiner picks the fade up from the server clock (usually
    over by then).
  - **The sky keys** (`EarthSky_Keys.csv`, baked into the code so the cook needs no data file; change both together).
    The field dome runs Ground, Climb, Swap **by altitude**; the starfield runs Swap, Booster, Dusk, StarsOn, Space,
    Cruise **by the time since Ascent** (server clock: art seconds = 12.75 + that, so Booster lands at Ascent + 1.25,
    Space at + 11.25, Cruise at + 21.25; no Ascent this mission, e.g. a debug jump: the Cruise key). The altitude
    mapping: the art's 0 s is lift-off (0 m; the taxi and the roll stay on the Ground key), its 12 s is the Punch (1,200
    m, the white-out starts), its 12.75 s the top (1,500 m, the swap); below the Punch the art's seconds follow AUTO's
    measured time since lift-off scaled by 12 / 10.76, so the Climb key (10 s) lands at about 870 m. A slow climb by
    hand walks the same colours at the same heights, and always peaks at the swap. SkyStrength 1, StarStrength 4.
  - **The Origin Earth.** Shown from the swap until the docking (Docking, Docked, the depot: hidden). It is sized by
    the sine of its angular radius: `OriginStartRadiusShare` 0.886 at the swap (the art's r 35 m at 39.5 m), shrinking
    as share / (1 + km x `OriginShrinkPerKm` 2.1) with the route distance (about 0.29 at 1 km, the art's R+24 frame;
    never under `OriginMinRadiusShare` 0.02), straight below in the route frame at the swap and swinging to
    `OriginCruiseAftDeg` 60 toward the tail as it shrinks; turned with the universe like the stars, its launch continent
    (+Z) facing the ship. It is always fitted: centre distance (`OriginStartDistanceCm` 3,950, less if needed) + radius
    <= the starfield's radius (read from its bounds, else `StarfieldRadiusCm` 7,500) - `OriginFitMarginCm` 100. So the
    starfield needs no rescale.
  - **The field's fog and lights.** The launch sequence's switch hides whole actors, and the engine adds no fog, light,
    sky light or sky atmosphere to the scene for a hidden actor (checked in the 5.8 source: `ShouldRender` reads the
    owner's hidden flag, and hiding re-creates the render state). So tagging the field's `ExponentialHeightFog`, sun and
    sky light `ShipExterior_Ground` is enough; no code change. Tagged Ground they also join the ground layer: they move
    with the field (the sun turns with it, the fog drops away) and the root makes them Movable at BeginPlay (logged; set
    it in the level). The test counts frames where one is still shown in space.
  - **The booster's kick** moves to Ascent + `FShipTakeoffTuning::BoosterDelaySeconds` 1.25 after a climb
    (`GetLegInfo().bAscentFromClimb`); gameplay delays `StartLaunchShake` by it (their file).
  - **The field exposure** (gameplay's `FieldExposureTarget`): `AShipExteriorRoot::GetFieldExposureOverride(Weight)` is
    true from the swap until the white has cleared, with the weight going 1 -> 0 on the white's own curve; and
    `IsWhiteOutActive()`.
  - **Headless (TaxiTest, `taxi_headless.sh`):** every climbing case checks the pieces were found, the white never fell
    in the climb and peaked at >= 0.8; launch and launchnow also check the swap under a white of >= 0.8, the white gone 3
    s after the ground, the Origin shown and inside the starfield sphere, and no Ground fog or light left on in space.
  - **Not done here:** the field fog thickening with the altitude, the space sun taking the field sun's direction at the
    swap, and streaming the field out in Cruise.
  - **E5 gameplay hooks (gameplay-coder, 20 Dec 2026).**
    - **The booster shake.** After a climb, `ULaunchSequenceComponent::StartLaunch` lights it `BoosterDelaySeconds` (1.25 s) after the takeoff. The delay is a server timer, and the shake starts only if the same Launch is still running. The Launch timer and `LaunchSeconds` grow by the same delay. `LaunchStartServerTime` stays at the takeoff, and the gyro-off doubling still applies. Without a climb (LaunchNow, debug jumps) the shake starts at once.
    - **The field exposure.** `FieldExposureTarget` follows `GetFieldExposureOverride` at once while it is true. The ease chain keeps running while `IsWhiteOutActive()`. Every machine runs it (local, cosmetic).

  **E5 playtest checklist (reviewer-qa, 20 Dec 2026; the 2P round).**
  - Solo: fly the climb by hand and by AUTO. The sky bluer at 870 m, the white creeps in from 1,200 m, peaks at 1,500 m, and clears in about a second with the stars and the Origin Earth below the ship. Nothing white inside the cabin, only through the windows. Hold the nose low (slow climb): the white still peaks at the swap, not before. The booster's bang lands as the window clears. Then Cruise: the sky goes orange, dusk, stars, space.
  - 2 players: both screens swap within a ping of each other; the client pilots the climb. A third joins mid-climb, in Ascent, and in Cruise: no white flash in Cruise, the right sky, the Origin Earth in place. The field's fog and sun are gone in space on every machine; the exposure does not pop.
  - Lag (`Net PktLag=100` and 200 with loss): the white never drops back during the ramp, the swap is under the white, no frame with field and stars together, no hitch over 50 ms (`stat unit`) at the swap and at the first frame of PIE.
  - Jumps: `LaunchNow` (one white flash, no climb, the shake at once), `MissionNext` during the taxi, the roll and the climb (white flash, Cruise sky straight away, nothing left white), a jump back to Boarding after Cruise (the gate, the field dome back to the day sky, the Origin hidden, exposure snapped).
  - Break it: `MissionNext` the instant the climb ends (the booster must not light after the Launch has ended); disconnect the pilot at the swap; pause (listen host) in the white-out and unpause; start a second mission straight after a first and check the white is 0 and the dome is blue; look for untagged fog or lights in the startup log.
- **E6. Review and polish.** 2-player and 4-player test, art review against the brief, the Mechanics entry, the
  Gotchas. [reviewer-qa, art-director]
  - **E6 round fix (gameplay-coder, 20 Dec 2026).** A debug jump back to Boarding, Pre-flight or None after the gate (for example `MissionJump Boarding` from Cruise) now resets the launch sequence as MissionStart does. This runs on the server; the reset exterior replicates, so every machine's field, sky, white-out, Origin and exposure follow it.
    - The exterior goes back to HomeDock, and `bLiftedOff`/`bTookOff` clear.
    - The shake stops and the timers clear.
    - Gibby Ground forgets the taxi: the clearance, the incursion and the fee flags reset (`ServerResetRun`).
    - Nothing is billed for the abandoned flight.
    - The nav parks itself on the pad in its own phase handler.
    - The passenger manifest resets as at MissionStart, in its own phase handler. The roster respawns and the per-flight state (lift-off, rough ride, moods seen) clears. On a jump into Boarding, boarding opens again for the new roster.
    - **[Claude, 20 Dec 2026] A debug jump back to Boarding or Pre-flight after the gate restarts the mission.** `MissionJump Boarding` or `MissionJump PreflightChecks` after off-block takes the exact `MissionStart` path for the current run type, in `ServerMissionJump`. That path does everything a MissionStart does:
      - the door opens for boarding;
      - the luggage and bags are respawned;
      - the fees and the checklist are cleared;
      - every component runs its own reset.
      
      A jump to Pre-flight then moves on to Pre-flight. The per-component resets above stay as backstops for other `JumpToPhase` callers. The 2P recheck found what they missed: the door shut, the old bags, the closed luggage manifest and the 370 of old fees.
  - **E6 round fix, nav side (physics-netcode, 20 Dec 2026).**
    - The nav's jump back to None, Boarding or Pre-flight now runs the full MissionStart reset (`ResetForNewMission`), keeping only the fuel (a jump is not a refuel). Nothing of the abandoned flight carries over: the leg, the Ascent clock, the takeoff clearance, the taxi and takeoff stats, the knocked edge posts, and the gyro-off run's roughness 2.
    - It resets only when something from a flight is left over. A new mission's Boarding (MissionStart has already reset everything) is not reset twice, so the drift bias is not rolled again.
    - The headless case `cruise0` checks the jump: the nav is parked, fresh and has the same fuel.
  - **E6 follow-up: "Cruise always ends at 45 s at throttle 0" (physics-netcode, 20 Dec 2026).** This was not the E4 throttle rework.
    - The test seated the server pawn in the pilot seat, then sent `NavAuto off` and `NavInput 0 0 0 0`. The seat sends its own lever every frame, and that lever was still at AUTO's 50 % (120 m/s), so it overwrote the debug throttle 0. The ship held AUTO speed and reached the leg's distance on time.
    - A real pilot who pulls the lever to 0 always slowed down. Fix: a held `NavInput` now wins over the seated pilot's packets until `NavInput off` or the pilot leaves the seat. After `NavInput off` the seat's own lever takes over again.
    - Headless case `cruise0`: LaunchNow, AUTO off and `NavInput 0 0 0 0` one second into the leg, and seat packets at AUTO's lever every frame. 55 s in, the leg is still running at 40 m/s with 2,653 of 5,400 m flown. Without the fix it ends at 44 s at 120 m/s.

  **E6 sign-off (reviewer-qa, 20 Dec 2026).** E1 to E5 passed their 2-player editor rounds; the 4-player run of the whole launch passed on 4 machines (crates within 0.6 cm, gear hides at about 69 m everywhere, NET 2,850). The break-it cases pass except C5 (a jump back to Boarding after the gate), fixed in 0c987b8; recheck pending. Code review of the E6 commits found no blockers. Open before the PR is called finished: the C5 recheck; check the 388 ms (first swap) and 400 ms (depot) hitches in a packaged build; the jump-back nav reset (knocked posts, launch roughness). Mechanics.md has the E1 to E6 sections and known limits.

Order: E1 then E2 and E3 in parallel (different files), then E4, then E5, then E6. E5 can start its art (clouds, sky
material) during E3.

## For economy-designer: numbers to set and check

New fees (all PLACEHOLDER, small and silly; none should beat a pre-flight consequence, so checks stay worth doing):
"Baggage tug ride" (crew outside at off-block) 100, "Mowed the infield" 50 once, "Runway furniture" 40 per post capped at
3, "Runway incursion" 200 once. No new pay. Check the longer Launch against Boarding and Pre-flight timers and the
dock-slot pacing, and whether "By the book" should also need a clean taxi (my call: no, keep it about the checklist).

**Done [economy, 20 Dec 2026]** (`Docs/Economy.md`, "Earth launch: the taxi fees and the longer launch"; rows in
`Data/Milestone3_Economy.csv`):
- **Fees:** `MowedInfieldFee` 50 once, `RunwayFurnitureFeePerPost` 40 with `RunwayFurnitureMaxPosts` 3, and
  `RunwayIncursionFee` **150** once (not 200, so every taxi fee stays under the cheapest consequence, 200). Category
  Other. The worst possible taxi (320) is under the hose rip (400).
- **Baggage tug ride:** `GroundCrewShuttleFee` stays **200 per player**. That is the built value; 100 was the old
  placeholder.
- **Timing:** a run gets about 1.9 min longer (68 s AUTO taxi plus hold, line-up, roll, climb and punch). No timer
  spans the taxi, so Boarding, Pre-flight, the dock clock and the leg's lateness do not move. Pay a minute drops for
  every run type alike, and M2 holds (clean pair: mixed 200, cargo 179, passenger 147).
- **"By the book":** no clean-taxi condition. AUTO always taxis clean, so a condition would pay crews to stop flying.
- **Sims:** racing the taxi (flat out, jumping the clearance) loses 249 a run and 9 a minute (new rule M16). AUTO ties a
  pilot (about 4 s slower, no fees). Every sim passes.

## Open questions for Jake (defaults chosen; change any)

1. **The field's name.** Default: Gibby Field, "on Earth (or somewhere very like it)".
2. **Taxi length.** Default: one short route (about 400 m, two turns) so the launch stays under 2 minutes. Longer routes
   and the copilot's taxi chart are a Should.
3. **Does the pilot fly the climb?** Default: yes, inside a forgiving climb band; AUTO flies it otherwise. The punch and
   the ascent are always on AUTO.
4. **Do we ever land back on Earth?** Default: no (no played return flight stays, per 15 Dec 2026). The Teacup and other
   planet destinations may reuse the taxi and runway code later for landings.
