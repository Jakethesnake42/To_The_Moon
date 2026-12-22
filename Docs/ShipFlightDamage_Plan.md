# Ship Flight and Damage Plan (fly it, break it, fix it)

**Status (16 Dec 2026): spec only, nothing built.** Owner: game-designer. Numbers: economy-designer. Flight sim,
felt motion, tethers and EVA movement: physics-netcode. Damage state, repairs, cockpit controls: gameplay-coder.
Art: an art-director brief first (see Content).

> **Ship layout pass (Jake, 17 Dec 2026), before F6a ships:** the cockpit becomes its own room with a pilot seat (port)
> and a copilot seat (starboard) and a widened console; the nose is a pointed cone with a slanted windshield; the two
> thrusters move to the tail, under the wings; the hold is the airlock (the rear cargo door is the outer hatch); every
> porthole is bigger and see-through. The eight damage zones, their states and the bill do not change; their places,
> the F4 hit shape, the F5 tool homes and the F6 airlock do. Details: `Docs/ShipLayout_Plan.md` (section 8 lists every
> system). Where this doc gives a place, a pod position or the hit capsule, that doc wins.

Why this exists: Jake shared a gameplay reference video of a co-op airline game (16 Dec 2026) and said it is the
general game we are making. He asked for two things on top of the current docs: **the ship is pilotable**, and
**the ship takes visible damage that the crew repairs both inside and outside**. This plan turns those into
mechanics that fit our rules (co-op first, physics is the game, the ship stays still in the world). We take
mechanics only from the reference, never its names, characters, art or levels.

## What the reference does, and our space version

| Reference (airliner in the sky) | What it gives the players | Our version (Gopher Spacelines shuttle) |
| --- | --- | --- |
| Pilot holds a two-handed yoke in a physical cockpit: fuel, speed and altitude dials, radar, a destination compass, an AUTO button, red and green lamps | Someone has to sit and fly, and can hand off to AUTO to go help | Flight deck with yoke, throttle lever, AUTO button, course ball, radar scope, fuel and hull dials (sections 1-2) |
| Bird flocks and an enemy plane come at the windshield | The pilot has a reason to steer right now | Asteroid fields, debris, micrometeor squalls, and later invented-world hazards (section 4) |
| A monitor above the windshield shows a plane schematic | The crew can see where the damage is at a glance | The Hull Status Board: a 1960s light-up ship outline, one bulb per damage zone (section 3) |
| The plane banks and even flips; the cabin, luggage and passengers tumble | Flying badly is visible and funny for everyone inside | Banking tilts gravity inside the cabin; hard moves shove loose things; a few scripted events do a full roll (section 2) |
| Jagged holes tear open in the cabin wall; luggage and passengers get sucked out | Damage you can see, with a cost you can feel | Damage zones with dent, hole and fire states, shown on both the inside wall and the outer hull (section 3) |
| Crew hammer panels back on, inside | Hands-on repair under pressure | Patch plate plus welder, wrench, smack the sparking panel, extinguisher (section 5) |
| Crew climb out a window onto the wing in a blizzard with an ice axe | Going outside is scary, slow and hilarious | EVA through the airlock: tether, grab rails, mag-boots later; outside-only jobs (section 6) |
| A turret on top of the plane shoots at the enemy plane | A third job during a hazard | Could: a dorsal rock-blaster that breaks up asteroids (section 4) |
| Players fall out and drop through the sky | Failure is a show, not a game over | Already planned: blown out into space, rescue ring, Gopher Recovery Tug (MissionFlow 6d) |
| Coffee, burger trays, seat belts, a pet in a cage, a cargo hold with luggage and a piano | The cabin is busy while all this happens | Already planned (moods, services, cargo, escaped pet event) |
| Ground airport, security, luggage carts, landing on a jungle strip and in snow | Every destination is a new place to land | Already planned (Gibby's Orbital Depot, destination ladder) |
| Names and a speaker icon over each player | Proximity voice | Already a Could in Vision |

**What we already match:** first-person co-op crew of odd non-humans, human passengers with big reactions,
physics props everywhere, services and seat belts, cargo hold chaos, people blown out, an airport at each end,
cheery tone while everything breaks. **What we were missing:** a pilot who really flies, a damage model you can
see from inside and out, and outside repairs as a regular job rather than a rare event.

## The key decision: a pilotable ship that still stays still

The 15 Dec 2026 rule stands: **the shuttle interior never moves as a physics body.** Piloting does not move it.
Instead the pilot flies a **virtual ship state** (the "nav state"), and everything outside is drawn around the
still ship from that state. The crew can't tell the difference, and co-op physics stays as stable as it is today.

How it works (physics-netcode owns the details):

1. **Nav state, server-owned.** A small kinematic sim, not Chaos: position along the route and sideways in the
   flight lane, velocity, attitude (pitch, yaw, roll), angular rates, throttle, fuel. Ticked on the server at a
   fixed rate and replicated at about 20-30 Hz. Clients interpolate it.
2. **The outside moves, the ship doesn't.** One `ShipExterior` root (skybox, stars, planets, the station, hazard
   actors) is placed and rotated every frame from the inverse of the nav state. Turning left rotates the universe
   right. Asteroids live in ship-local coordinates computed from the nav state, so hits are cheap to test.
3. **Felt motion goes through the existing `ShipMotionBridge`.** Nav accelerations and turn rates become
   pseudo-forces on loose physics bodies inside (the same pushes Launch and Docking already use). Banking tilts
   the cabin's gravity vector a little (up to about 25 degrees) so crates and passengers slide to the low side.
   Full rolls happen only in a few scripted events (gravity-generator flicker plus a spin), using character
   custom gravity direction; physics-netcode to confirm it on UE 5.8 before we promise it.
4. **Bodies outside the hull get the same pushes.** EVA crew, a blown-out passenger or a lost crate are real
   bodies next to the still ship, so when the ship "accelerates" they get the opposite push and drift away. That
   is the reason the pilot must fly gently during an EVA.
5. **Pilot input.** The seated pilot sends yoke and throttle to the server (unreliable, about 30 Hz). The ship is
   a heavy 1960s shuttle, so slow response hides the ping. If a client pilot feels too laggy, the pilot's own
   machine may predict the exterior locally later; never the interior physics.
6. **AUTO.** The AUTO button holds course and speed, and flies today's behaviour (Cruise ends on arrival, the
   12 s automatic docking). It never dodges, so hazards hit more often on AUTO. Anyone can leave the seat by
   pressing AUTO first; leaving without it lets the ship drift off course. (F7: the AUTO docking becomes the fallback
   when nobody backs the ship in from the docking station. It costs no fee but it is a gamble: it can bump the ship,
   miss and go around, and three misses fail the mission (Jake's call, 18 Dec 2026). See "F7 spec: docking from the
   docking station".)

What this changes in existing docs: "ship motion" now has a source (the pilot) instead of only scripted shakes.
The first cargo run's flight and docking become what AUTO does, so nothing built so far is thrown away.

## 1. The flight deck

(17 Dec 2026: now a cockpit room with two seats, the throttle, AUTO and the radar on a centre pedestal, and a slanted
windshield. `Docs/ShipLayout_Plan.md` sections 2 and 3.)

- **Hands:** sit in the pilot seat (Use), grab the yoke with both hands, push the throttle lever, punch AUTO,
  flip the lamp test, read the dials. The yoke and throttle move, click and thunk; a jolt can bump the throttle.
- **Objects:** pilot seat, yoke, throttle lever, AUTO button with a lamp, course ball (a 60s attitude ball with a
  "keep the gopher on the line" marker), radar scope, fuel dial, speed dial, hull dial, Hull Status Board above
  the windshield, a real transparent windshield.
- **Goes wrong:** the pilot gets up to help and forgets AUTO; a mug slides into the throttle; the windshield gets
  junk on it and the pilot flies by the course ball and shouted callouts.
- **Friend:** a spotter at the observation bubble or a porthole calls out what the pilot can't see.
- **1 / 2 / 4:** 1: AUTO most of the time, take the yoke for hazards and the docking approach. 2: one flies, one fixes. 4:
  pilot, spotter or gunner, two on repairs and passengers.
- **Authority:** server owns the nav state, who is seated, and AUTO. Clients see the controls move through
  replicated state.

## 2. Flying: what the pilot actually does

Arcade, not a sim (Vision: "no complex flight model").
- **Stay in the lane.** Each leg is a corridor to the destination. Drifting out of it adds time and makes the
  course ball scold you. Leaving it for good is not possible (soft walls push you back, with a shake).
- **Throttle vs fuel.** Faster arrives sooner (time bonus) but burns more fuel (bigger refuel bill) and shakes the
  cabin more (moods drop). This makes throttle a team call.
- **Dodge hazards.** Asteroids and debris in the lane (section 4).
- **Manual docking (rewritten 18 Dec 2026 for Jake's docking monitor).** The ship docks through its one rear door, so
  it backs in. The pilot flies the approach and threads the approach gate (lined up in the windshield reticle), AUTO
  turns the ship tail-first, and whoever mans the **docking station** (a wall monitor by the airlock, fed by a camera
  above the rear door) backs her in with a small stick and an IN / OUT lever. Too fast or off-centre is a bump: a kick
  to everything loose and a dent at the tail (no fee). Nobody at the station: AUTO tries to back her in for free, but
  Gibby's bargain autopilot can bump the ship, miss and go around, and three misses close the berth and fail the mission
  (Jake's call, 18 Dec 2026), so docking by hand is worth learning. Full spec: "F7 spec: docking from the docking
  station".
- **Rough flying is felt.** Hard turns slide crates, spill coffee and tip passengers. Passenger mood already drops
  on rough flying (Vision); this gives it a source.
- **Damage changes the flying** (section 3): a broken thruster pulls the ship to one side, a damaged engine caps
  the throttle, a blinded windshield hides the lane. Full spec: "F7a spec: damage changes flying".

## 3. Visible damage

The ship is split into **damage zones**. Each zone has a state the whole crew can see in three places: on the
inside wall, on the outer hull (seen during EVA and through portholes), and on the Hull Status Board.

| Zone | Inside you see | Outside you see | Effect while damaged |
| --- | --- | --- | --- |
| Nose and windshield | Cracked glass, junk stuck on it | Dented nose cone, junk | Pilot partly blind |
| Cabin, port and starboard | Dented wall, then a torn hole that hisses | Buckled hull plates, a hole | Air leak: draft toward the hole, moods drop, light things and people pulled toward it |
| Cargo hold | Dented wall, popped tie-down rail | Dented plates | Crates come loose |
| Engine bay | Sparking junction box, small fire | Scorched nozzle | Throttle capped, sputters |
| Thrusters, left and right | Warning lamp only | Bent or smoking thruster pod | Ship pulls to one side |
| Antenna and sensor mast | Radar scope full of static | Snapped or bent dish | No radar, no hazard warnings |

(17 Dec 2026: the thruster pods are now under the wings at the tail, not on the wingtips; same zones and states.
`Docs/ShipLayout_Plan.md`.)

States per zone: **Intact, Dented, Holed** (or **Broken** for parts), plus **On fire** for the engine bay and
cabin. A second hit on a dented zone holes it. Damage is shown by swapping low-poly panel meshes and adding decals,
sparks and smoke, never by real-time mesh deformation (cheap, readable, the same on every machine).

**Inside or outside:** each kind of damage says where it can be fixed.
- **Inside only:** wiring and sparking junction boxes, fires, fuel lines, the gravity generator, the toilet.
- **Outside only:** thrusters, the antenna, junk on the windshield, the scorched engine nozzle.
- **Both, in two steps:** a hole. Inside, the crew patches it (stops the air leak, "Patched"). Outside, an EVA crew
  rivets a new hull plate over it ("Fixed"). A patched hole holds for a while but can pop again on the next hit or
  hard manoeuvre. Payout charges less for Patched than Holed, and nothing for Fixed.

**Hull integrity** (the hull dial) is the sum of zone states. The mission never fails: if it reaches zero, the
Gopher Recovery Tug tows the ship in, the run is paid with a big tow fee and a "TOWED" stamp on the results.
(Answers Vision open question 5 for ship damage; lost passengers still follow MissionFlow 6d.)

**After the mission:** unrepaired damage is a repair bill at Payout (by zone and state). The ship starts the next
mission fixed. A hangar where damage carries over is a later idea, not in this plan.

- **Authority:** server owns zone states, hits, repair progress and the hull number. Replicated: one small struct
  per zone. Clients swap meshes and play effects from it.

## 4. Hazards that cause damage

- **Asteroid field** (moved here from MissionFlow 6a, Should to Must): rocks drift through the lane; the radar
  scope and a spotter warn the pilot. Near miss: a shove. Hit: the zone facing the rock takes damage.
- **Micrometeor squall:** a short rattle of small hits, mostly dents, that the pilot can't fully dodge, only
  shorten by flying through fast.
- **Space junk:** sticks to the windshield (Vision event 12), needs an EVA scrape.
- **Docking bump:** backing in too fast or off-centre dents the tail (the engine bay plate, or the engine pod on the side
  you were off). F7 spec.
- **Could: dorsal rock-blaster.** A turret on a hatch above the cabin. A crew member breaks up asteroids ahead
  while the pilot dodges what's left. Gibby-branded and silly, no ship-to-ship combat.
- **Authority:** server spawns hazards from a per-mission seed and resolves hits.

## 5. Inside repairs

As MissionFlow 6b, now driven by the damage zones:
- **Patch a hole (two-person):** hold the patch plate over the hiss while a friend welds it. Solo: magnetic stick
  mode, slower.
- **Sparking junction box:** open it, reseat the fuse with the wrench, or smack it (works half the time).
- **Fire:** extinguisher with recoil.
- **Objects:** repair kit locker, patch plate (4 kg), welder (3 kg, cabled), wrench (1 kg), extinguisher (6 kg),
  duct tape (a quick, weak patch; very Gopher Spacelines).
- **Goes wrong:** the plate drifts toward the hole and plugs it on its own, badly; the welder cable snags; the
  extinguisher sends you down the aisle.

## 6. Outside repairs (EVA)

As MissionFlow 6c, now a regular job instead of a rare event:
- **Getting out:** suit locker and helmet at the airlock, clip a tether to the ring by the door, cycle the airlock
  (inner door shuts, outer door opens).
- **Moving:** grab rails along the hull, hand over hand; a small suit puff for short floats; the tether stops you
  drifting off for good. Mag-boots to walk the hull are a later upgrade.
- **Jobs:** rivet a hull plate over a patched hole (hold, then four rivets), bend the thruster pod back and bolt
  it, re-seat the antenna dish (10 kg), scrape the windshield.
- **The pilot matters:** every turn the pilot makes shoves the EVA crew (section "The key decision", point 4).
  Flying gently, or AUTO with no hazards, keeps them on the hull. Asteroids still come.
- **Friend:** one outside, one inside minding the tether reel and the airlock, the pilot flying gently.
- **1 / 2 / 4:** 1: AUTO holds still, the tether auto-reels. 2: one out, one flying. 4: two out, one on the reel,
  one flying.
- **Goes wrong:** the tether wraps round a thruster; the crew member floats to the end of the line and bounces
  back; someone inside closes the airlock behind them (pranks, with limits).
- **Failure:** a cut or unclipped tether puts the crew member outside (MissionFlow 6d: ring, rescue, tug).
- **Authority:** server owns airlock state, tether attach, who is outside, repair progress. physics-netcode owns
  the tether rope and zero-g suit movement.
- **Shared with milestone 4:** this builds the airlock room and the outside state. Passenger stage 9 (Express
  Disembarkation) later adds the guarded lever to the same airlock, and stage 11's rescue reuses the outside state.

## Build stages (milestone "Fly it, break it, fix it")

Each stage is one PR, tested in 2-player PIE (client as pilot at least once). reviewer-qa reviews each and updates
`Docs/Mechanics.md`.

- **F1. Flight deck and nav state.** *Status: code built and reviewed by reading, not yet compiled or PIE tested
  (see "F1 status and playtest checklist").* Pilot seat, yoke, throttle, AUTO, course ball; server nav state; the exterior
  root moves around the still ship; Cruise ends on arrival distance (AUTO reproduces today's 45 s). Test: the client
  pilots; both screens show the same stars and planet within a ping; AUTO on and off. [physics-netcode nav state
  and exterior; gameplay-coder seat and controls; pipeline-artist yoke, throttle, windshield; editor-operator a
  transparent windshield in `Lvl_CargoRun`]
- **F2. Felt motion.** *Status: code built and reviewed by reading, not yet compiled or PIE tested (see "F2 status,
  API notes and playtest checklist").* Nav accelerations and bank through `ShipMotionBridge` into crates, cart, passengers and
  players; gravity tilt; scripted full roll prototype. Test: a hard left turn slides an unstrapped crate and not a
  strapped one on both screens. [physics-netcode]
- **F3. Damage zones and the Hull Status Board.** *Status: code built and reviewed by reading, not yet compiled or PIE
  tested (see "F3 status and playtest checklist").* Zone states, mesh and decal swaps inside and out, the board, the
  hull dial, the Payout repair bill, the tow rule. Debug `ShipDamage <Zone> <State>`. Test: damage each zone on the
  server, both clients see the same board and walls. [gameplay-coder; pipeline-artist damaged panel variants;
  economy-designer repair prices and tow fee]
- **F4. Asteroid field and radar.** *Status: F4a field and drawing and F4b hits and near misses are built and reviewed
  by reading, not PIE tested (see "F4a/F4b status and playtest checklist"); F4c scope, lamps, mood and junk in progress;
  spec in "F4 spec: asteroid field and radar".*
  Seeded hazards, hits to zones, near-miss shoves, radar scope. [physics-netcode hazards; gameplay-coder scope]
- **F5. Inside repairs.** Patch plate plus welder, junction box, extinguisher, duct tape; air leak draft. [gameplay-
  coder; physics-netcode for the draft and extinguisher recoil] *Status: F5a-F5d code built in DebugGame (17 Dec 2026), reviewed by reading, not placed and not PIE tested
  (see "F5 review and playtest checklist" at the end of this file). Build
  spec: "F5 spec: inside repairs" (F5a tools and the patch, F5b fire, F5c air leak, F5d tape, junction box and rail).*
- **F6. Airlock and EVA.** Suit, tether, airlock cycle, grab rails, outside jobs (rivet plate, thruster, antenna,
  windshield). [physics-netcode tether and suit movement; gameplay-coder jobs; pipeline-artist exterior hull with
  rails and panel variants] **Build spec: `Docs/EVA_Plan.md`** (17 Dec 2026: F6a airlock, suit, tether and moving
  outside; F6b the five outside jobs; F6c adrift and the tug). **The F6a PR waits for the ship layout pass
  (`Docs/ShipLayout_Plan.md`, Jake 17 Dec 2026): the hold becomes the airlock and the rear door its outer hatch.**
- **F7. Damage changes flying, and manual docking.** Thruster pull, throttle cap, blind windshield; the approach gate
  and the windshield reticle, the turnaround, the docking station by the airlock (rear camera monitor, dials, stick
  and lever), bump damage, AUTO's back-in odds (no fee: a bump, a go-around, or three misses and the berth refused).
  [physics-netcode; gameplay-coder] **Docking spec: "F7 spec: docking
  from the docking station"** (18 Dec 2026). **Damage-to-flying spec: "F7a spec: damage changes flying"** (18 Dec 2026:
  pods pull and lean the cabin, a holed engine bay caps the speed and coughs, junk blinds the pilot's side; stages
  F7a-1 to F7a-3).
- **Later (Could):** dorsal rock-blaster, mag-boots, scripted full-roll event, pilot-side exterior prediction. (17 Dec
  2026: the rock-blaster is now Jake's roof pillbox upgrade, milestone 5, `Docs/ShipLayout_Plan.md` section 11.)

**Smallest version worth playtesting:** F1 + F3 + F4 + F5 on the cargo run: one player flies through a short
asteroid field, the other patches the holes, and the Payout shows the repair bill. If dodging and patching at the
same time is funny, the rest follows.

## F1 API (physics-netcode, 16 Dec 2026)

The nav state is built (code in `Source/ToTheMoon/Flight/`). Gameplay code (seat, yoke, throttle, AUTO button,
dials) talks to it only through this API.

**Where it lives:** `UShipNavComponent` on `AToTheMoonGameState` (`UShipNavComponent::Get(WorldContext)` or
`GameState->GetShipNav()`), so it exists on every machine with nothing to place. The game state now replicates at
30 Hz for it.

**Server (the seat and the AUTO button call these from their Use handlers):**
- `bool SetPilot(APawn* Pawn)`: someone sat in the pilot seat. Replaces any previous pilot.
- `void ClearPilot(APawn* Pawn = nullptr)`: they got up (the pawn being destroyed also clears it). The yoke centres,
  the lever stays, AUTO stays as it was: leaving without AUTO lets the ship drift.
- `bool SetAutopilot(bool bOn, AActor* PressedBy)`, `bool ToggleAutopilot(AActor* PressedBy, bool& bOutAutopilotOn)`:
  the AUTO button, anyone may press it. Turning it off is refused (returns false) outside Flight (Parked, Ascent,
  Docking, Docked), where AUTO is forced; it is switched back on when Ascent and Docking start. `ToggleAutopilot` flips
  the server's own wanted state; `GetAutopilotLockedMessage()` gives the [Ship] refusal line for the current mode.
  (As built for F1. F7 changes Docking: AUTO is no longer forced on at Docking start, the pilot may fly the approach,
  and the back-in is flown from the docking station. See "F7 spec: docking from the docking station".)
- `void ReceivePilotInput(APlayerController* From, const FShipPilotInput&)`: called by the RPC below; ignored unless
  From's pawn is the seated pilot.

**The pilot's machine (the seat's input code, every frame while seated):**
- `UShipNavComponent::SendPilotInput(PC, FShipPilotInput{Pitch, Yaw, Roll, Throttle})` (or
  `AToTheMoonPlayerController::SendShipPilotInput`). Pitch +1 = pull back, Yaw +1 = nose right, Roll +1 = bank right,
  each -1..1; Throttle 0..1. Rate-limited to ~30 packets/s and sent as `ServerShipPilotInput` (unreliable, 4 bytes);
  the host applies it directly. Input older than 0.5 s on the server counts as hands off.
- Moving the yoke past 0.35 in flight switches AUTO off (the pilot takes over). While AUTO is on, the throttle lever
  follows AUTO, not the pilot: animate the lever from `GetThrottleLever()`, not from the local input. When the pilot
  sits or AUTO goes off, start the local lever at `GetThrottleLever()`, or the first packet slams the throttle.

**Any side (dials, lamps, animation; smoothed for this frame):** `GetNavMode()` (Parked, Ascent, Flight, Docking,
Docked), `GetSpeedMs()`, `GetThrottle()`, `GetThrottleLever()`, `GetYoke()` (X pitch, Y yaw, Z roll),
`GetAttitude()` (pitch + nose up, yaw + nose right of the route, roll + right wing down), `GetTurnRatesDegS()`,
`GetLaneOffsetM()` and `GetLaneOffsetNormalized()` (+-1 = at the lane wall; for the course ball), `IsInLaneWall()`,
`GetFuelPercent()`, `IsAutopilotOn()` (AUTO lamp), `CanToggleAutopilot()`, `IsOnSchedule()`, `GetPilotPawn()`,
`IsPiloted()`, `GetDistanceToArrivalM()`, `GetSecondsToArrival()`, `GetLegInfo()`.
Events on every machine: `OnAutopilotChanged(bool)`, `OnPilotChanged(APawn*)`, `OnLaneWallBump(float)`.

**How it flies (server, fixed 30 Hz, not Chaos):** throttle sets a target speed between `MinSpeedMs` (40, coasting)
and `MaxSpeedMs` (200); the yoke sets turn rates that follow with a 0.9 s lag (heavy, hides the ping); banking adds a
turn; hands off levels bank and pitch slowly. Off AUTO the rates wobble and a small per-mission yaw bias pulls the ship
off course, so an unattended ship drifts into the lane wall. The lane (120 m half width, 80 m half height) has soft
walls that push back, turn the nose in and shake the screens; hitting one faster than 3 m/s sideways is a bump that
kicks everything loose toward that wall.

**AUTO and mission timing:** entering Cruise, the nav state takes over the director's Cruise auto-advance
(`UMissionDirectorComponent::SuspendAutoAdvance`) and lays a leg of `AutoCruiseSpeedMs` x the Cruise entry's
`AutoAdvanceSeconds` (120 m/s x 45 s cargo, x 120 s passenger). Cruise ends when the ship reaches the end of the leg.
With AUTO on for the whole leg the distance runs on rails, so Cruise lasts exactly as long as before F1. Turning AUTO
off drops the schedule for that leg; AUTO back on steers back to the lane centre at cruise speed. A backstop ends
Cruise at 4x the AUTO time. Launch is a straight climb to cruise speed (AUTO forced), Arrival is the automatic
docking approach timed to the docking brake (AUTO forced), and the ship rests while docked. The HUD's "Arriving at
... in 0:31" comes from the nav state in Cruise.

**Felt motion (F1 minimum):** off AUTO, a felt push over `HardManoeuvreThresholdCmS2` (a full-yoke turn, a throttle
slam) gives one `AShipInteriorVolume::KickAllLoose` the other way; lane wall bumps kick toward the wall, and scraping
along it jolts the cameras. Kicks reach passengers as `Kick` impulses (unbelted seated passengers are thrown, standing
ones may fall). AUTO never kicks. `GetFeltPushShipCmS2()` (server) gives F2 the continuous push.

**The exterior:** `AShipExteriorRoot`, one per level at the ship's pivot with its arrow toward the nose. Every frame
on every machine it re-places tagged actors from the replicated nav state: `ShipExterior_Far` (stars, planets: rotate
only), `ShipExterior_Near` (later hazards: full inverse pose), `ShipExterior_Destination` (the station model: drawn at
the dock stop ahead, shrunk past 35 m so it stays inside the starfield sphere). Layer actors keep their
`ShipExterior_Space` tag, so the launch sequence still hides them on the pad and at the depot.

**Tuning:** `FShipNavTuning` on `UMissionTemplate::FlightTuning` (per contract; class defaults without an asset).
Designer knobs: `AttitudeResponseSeconds` (heaviness), `SpeedResponseSeconds`, `WobbleDegS` and `DriftBiasDegS` (how
much it fights you), `LaneHalfWidthM` and `LaneWallStiffness` (how forgiving the lane is), `AutoCruiseSpeedMs`,
`FeltAccelScale` and `HardManoeuvreThresholdCmS2` (how much the cabin feels it). Fuel is a dial only in F1 (100% at
the pad, 40% for the launch, 35% for a leg on AUTO: arrives at 25%, the refuel's fixed arrival level); the refuel bill
does not read it yet.

**Debug (not in Shipping):** `NavStatus [server]`, `NavAuto [on|off]`, `NavPilot [on|off]` (pilot without a seat),
`NavInput <pitch> <yaw> <roll> [throttle] | off` (holds the yoke on the server). HUD line `Nav Flight AUTO on schedule
| pilot: ... | 120 m/s thr 50% | lane R 0 U 0 m | P 0 Y 0 R 0 | fuel 64% | arrive 0:31 (3.7 km)`, amber when
drifting or in the lane wall. Log category `LogShipNav` (`[Nav]`, `[Exterior]`).

## F3 API (gameplay-coder, 16 Dec 2026)

Damage zones are built (code in `Source/ToTheMoon/Damage/`). F4 hazards, F5/F6 repairs and F7 flying talk to them only
through this API.

**Where it lives:** `UShipDamageComponent` on `AToTheMoonGameState` (`UShipDamageComponent::Get(WorldContext)` or
`GameState->GetShipDamage()`). Replicated: one `FShipZoneNetState` per zone (`State`, `bOnFire`, `bScorched`,
`WorstState`, `JunkMask`, `HitSerial`) and one `FShipDamageStatus` (`Hull`, `HullMax`, `bTowed`, `bBillFrozen`,
`FrozenBill`, `HullAtFreeze`). Zones: `EShipDamageZone` Nose, CabinPort, CabinStarboard, CargoHold, EngineBay,
ThrusterLeft, ThrusterRight, Antenna (the art's Hold / ThrusterPort / ThrusterStarboard). States: `EShipZoneState`
Intact, Dented, Patched (hull zones only), Holed (Broken for parts), Fixed. Numbers: `FShipDamageTuning DamageTuning`
on the mission template (defaults = `Data/Milestone4F_Damage.csv`).

**Server:**
- `EShipZoneState ApplyHit(Zone, EShipHitSeverity Light|Heavy, FName Source)`: Light: Intact/Fixed to Dented, Dented
  or Patched to Holed (a patch pops), Holed stays. Heavy: Holed. Any hit that leaves a cabin or the engine bay Holed and
  not burning rolls `FireChance` (engine 0.5, cabin 0.2). Every burning zone hits one random neighbour (Light) every
  `FireSpreadSeconds` (20).
- `bool SetZoneState(Zone, State, Source)` (F5 Patched, F6 Fixed; refuses Patched on parts), `bool SetZoneOnFire(Zone,
  bOnFire, Source)` (F5 extinguisher; only cabins and engine bay burn), `SetNoseJunk(Mask, Source)` /
  `ClearNoseJunkPiece(Bit, Source)` (F4 junk, F6 scrape; `ShipDamage::JunkTray|JunkTape|JunkFoil`), `RepairAll` (debug).
- Hull = HullMax - the sum of every zone's `HullLoss` (+ `OnFire` while burning). Hull 0 while the mission runs and the
  bill is open: TOWED (latched until the next MissionStart), a [Ship] line to everyone.
- The bill freezes when the nav mode is Docked in Arrival or later (or at Payout via `FreezeBillIfOpen`): "Ship
  repairs" ledger lines (`EMissionFeeCategory::ShipRepairs`), one per damaged zone, "Depot fire crew: <zone>" 300 per
  burning zone, or the single "Recovery tug: tow and yard repairs" 4,500 when TOWED. The depot crew then puts out every
  fire. Later damage or repairs never change the bill. MissionStart resets every zone (the ship starts repaired).

**Any side:** `GetZoneState(Zone)`, `GetHullIntegrity()` / `GetHullIntegrity01()`, `IsTowed()`, `IsBillFrozen()`,
`IsAnyZoneOnFire()`, F5 stub `IsZoneLeakingAir(Zone)` / `GetLeakingZones(Out)` (nose, cabins, hold while Holed; nothing
reads it yet), events `OnZoneChanged(Zone)`, `OnHullChanged(Hull)`, `OnShipTowed()` (fire on every machine).
`AShipDamageZoneActor::FindZoneActor(World, Zone)->GetHoleWorldTransform()` gives the hole point (F4 hit position, F5
draft and patch plate; the engine bay's is the junction box `Sparks` socket).

**Visuals (cosmetic, every machine, not replicated, read the struct each frame):** `AShipWallZoneActor` (CabinPort,
CabinStarboard, CargoHold), `AShipEngineBayZoneActor`, `AShipNoseZoneActor`, `AHullStatusBoard`; the console's hull
dial (`AFlightDeckConsole::HullNeedle`); the pilot panel line "hull N%"; the debug HUD line "Hull 87% | ...". Niagara
systems are optional by name under `/Game/Art/FirstPlayable/FX` (`NS_Hiss`, `NS_Fire_Small`, `NS_Sparks` with user
float `Rate`, `NS_SmokeWisp`, `NS_HitBurst`).

**Payout:** `FRunSummary` gains `bTowed`, `HullPercentAtDocking`, `ShipRepairTotal`; TOWED is never EXEMPLARY; the
results card adds a HULL row and a red TOWED stamp.

**Debug (not in Shipping):** `ShipDamage <Zone> <Intact|Dented|Patched|Holed|Broken|Fixed|Fire|NoFire|Junk
[tray|tape|foil]|NoJunk>`, `ShipHit <Zone> [heavy]`, `ShipRepairAll`, `ShipDamageStatus [server]`. Log category
`LogShipDamage` (`[Damage]`).

## F1 status and playtest checklist (reviewer-qa, 16 Dec 2026)

Status: **F1 code is written (nav state, exterior root, seat, AUTO button, console, controller, HUD), reviewed by
reading only. Not compiled, not placed in a level, not PIE tested.** The flight deck art is not imported yet, so the
first test is with the placeholder boxes or invisible parts. Mechanics are recorded in `Docs/Mechanics.md`
("Ship flying (milestone 4F, stage F1)"). Before testing: close the editor and do a full Editor build (new classes,
header changes in `MissionTemplate.h` and `MissionTypes.h`), then place `AShipExteriorRoot`, `AFlightDeckConsole`
(with `LinkedPilotSeat` and `LinkedAutoButton`), tag the sky, planet and station actors, and set the station and
sky actors to no collision.

**Solo (host only):**
- [ ] Cargo run with nobody in the seat and AUTO untouched: Cruise lasts 45 s (watch the log: `[Nav] Arrival
  distance reached after 45.0x s`), the HUD "Arriving ... in" counts down to 0:00 as it did before, docking and
  unload play as before. Same on a passenger run: 120 s.
- [ ] Sit in the seat (Use). Camera moves to the seat, arms hidden, you can look about. W, A, S, D, Shift, Ctrl,
  the wheel and the mouse buttons do nothing to your body. Space gets you up at a free spot; Use on the AUTO button
  presses it, Use on the wall gets you up.
- [ ] Sit through the whole cargo run with AUTO on: same 45 s, no kicks, stars still, nothing moves in the cabin.
- [ ] In Cruise tap W or A: past a certain deflection AUTO goes off ("takes the yoke"), the ship turns slowly,
  needles and yoke move, the course ball tilts. Press AUTO: it steers back to the lane centre.
- [ ] Fly off course on purpose: the OFF COURSE lamp flashes, the wall pushes back, a hard hit kicks loose crates
  toward the wall and jolts the screen. Throttle to full: speed goes to 200 m/s, Cruise ends early.
- [ ] Fly slowly and crookedly: Cruise ends at the 4x backstop (180 s cargo) with a warning in the log, docking
  still works and does not look broken (speed spike at docking is known).
- [ ] Get up with AUTO off in flight: message "the ship will drift"; the ship slides into the wall without you.
- [ ] Switch AUTO off on the pad (Boarding), then launch. Expect: see review finding 1 (drifts, fast Cruise).
- [ ] `MissionJump Cruise` and `MissionJump Boarding` (or `MissionNext` through every phase): no stuck Cruise, the
  ship snaps back to the pad on Boarding, the station is where it should be at Cargo Unload.
- [ ] Start a second mission straight after Payout while still sitting in the seat: still seated or put out
  cleanly, AUTO is on again, fuel dial full, stars back at the pad view.
- [ ] Results screen at Payout while seated: can you dismiss it and press Ready for the next run (mouse and keys)?

**Two players (client as pilot at least once):**
- [ ] Client sits, flies: yoke and lever on the host's screen move with the client's input, the stars on both
  screens agree within the ping, the host sees the course ball and needles.
- [ ] Both press Use on the seat in the same second: one sits, the other gets the "is in the pilot seat" message
  and keeps walking.
- [ ] The host presses AUTO while the client pilots: the click is heard on both, the client's panel changes, and the
  client's yoke input flips it back off once past 0.35.
- [ ] Client leaves with AUTO off, host presses AUTO: ship recovers. Client sits again: the lever starts where it
  is (no throttle slam).
- [ ] Wall bump while both stand in the cabin: both screens jolt, crates slide the same way, passengers react.
- [ ] Late join: a third player joining mid-Cruise sees the stars moving, the correct pilot in the seat (body at
  the seat, no sit sound) and the same needles.

**With lag (Network Emulation, Average then Bad, plus 2% loss):**
- [ ] Pilot's yoke input still flies (unreliable packets), the ship does not twitch, hands-off fallback after about
  0.5 s of no packets (drops the input, does not freeze the throttle at an odd value).
- [ ] The Cruise end and "Arriving ... in" on the client stay within a second or so of the host; no stars jump when
  the sim snaps (mission start, docking end).
- [ ] The pilot can still get up (Space and Use) at 200 ms; no ghost seat afterwards on either machine.

**Try to break it:**
- [ ] Disconnect the client while seated (alt-F4, or `disconnect`): the seat frees, the ship drifts or flies on AUTO,
  the host can sit; no log errors; no stuck input context on the host.
- [ ] Kill the pilot's pawn or restart the mission while seated; teleport the pilot away (`Teleport`); use `NavPilot`
  from a second player; all end with an empty seat, a restored camera and view limits.
- [ ] Carry a crate or lead a passenger, then try to sit: refused with a message. Sit, then have a passenger
  walk into you or throw a crate at the seat: you stay seated, nothing flies off.
- [ ] Spam Space and Use while sitting down and getting up (client): never two pilots, never a pilot with no seat.
- [ ] Hold W, A and Shift while AUTO is on in Cruise, then release and press AUTO quickly several times.
- [ ] Throw cargo at the yoke and throttle during a turn: nothing gets stuck in the console.
- [ ] Launch and Docking: press the AUTO button (must refuse), hold the yoke over (ignored).
- [ ] `MissionNext` during Docking and at Arrival: no snap of the stars, or one clean snap, never a stuck Docking.
- [ ] Two seats in the level or two exterior roots: warnings, nothing worse (only one is supported).

## F2 status, API notes and playtest checklist (reviewer-qa, 16 Dec 2026)

Status: **F2 code is written (felt sample, push into the interior volume, passenger sway, player drift, camera roll and
rumble, scripted full roll prototype), reviewed by reading only. Not compiled, not PIE tested.** Mechanics are in
`Docs/Mechanics.md` ("Felt motion (milestone 4F, stage F2)"). Header changes (new structs, `ShipInteriorVolume.h` now
includes `ShipNavTypes.h`, new enum value `Sway`, new saved-move fields): close the editor and do a full Editor build.

**API notes (for F3 and later):**
- `ComputeShipFeltSample(State, Tuning)` (ShipNavTypes) gives push (ship frame, cm/s^2), bank and pitch tilt and the
  manoeuvre level; same answer on the server (from `Sim`) and on clients (from `RenderState`). Zero outside Flight.
- `UShipNavComponent`: `GetFeltPushWorldCmS2()`, `GetRenderFeltSample()`, `GetFeltTuning()` (client: replicated copy),
  `GetCameraFeltRollDeg()`, `GetCameraFeltShake()`, `StartScriptedRoll / StopScriptedRoll / GetScriptedRollAngleDeg /
  GetScriptedRollState / GetCabinGravityDirection`, `GetDrawAttitude()` (the exterior uses it).
- `AShipInteriorVolume`: `SetNavFeltMotion(WorldPush, Tuning)` (server, fed every sim step, stale after 0.25 s),
  `NotifyPassengerSway`, `GetActiveNavFeltPush`, `GetNavFeltSlideFactor`. Damage zones (F3) that change flying
  (F7) should add to the felt push through the same call, not a new path.
- Enum `Sway` exists in both `EShipMotionImpulseKind` and `EPaxImpulseKind` (values match: LaunchJolt, DockingBrake,
  DockingClunk, Kick, Sway). Add new kinds at the end of both.
- Movement: `ScaleInputAcceleration` override (drift), roll gravity in `FSavedMove_ToTheMoon` and the move data.

**Review findings (by reading; most severe first):**
1. Roll validation versus latency (`ToTheMoonCharacterMovementComponent.cpp`, `ServerResolveClientRoll`): the client's
   angle is compared with the expected angle at the server's `Now`, not at the move's own time. The error is about the
   one-way delay times the roll rate (peak 67 deg/s on the 8 s roll, 270 deg/s on a 2 s `NavRoll 2`). The 30 degree
   tolerance is passed at about 450 ms one-way (8 s roll) or 110 ms (2 s roll). A refused move uses the server's angle,
   so the client is corrected and the player jerks. Repro: Network Emulation Bad, `NavRoll 2` as client. Fix: compare
   at the move's server time, or scale the tolerance with the rate.
2. Hard-manoeuvre kick now fires on banking alone (`ShipNavComponent.cpp` `UpdateFeltMotion`, threshold 300 cm/s^2 is
   about 72 % bank): every unbelted seated passenger is thrown, standing ones may fall. Intended by the tuning
   comment, but it makes manual flying with a normal bank costly; check in play.
3. `FShipScriptedRollState::Serial` is a uint8: roll 256 fails validation (`Serial != 0`). Debug only.
4. Sitting down during a roll and standing up during it can leave `bUseControllerRotationYaw` true with custom gravity
   (`ApplyRollMoveGravity` only restores it when the roll ends in a non-seated mode). Edge case, resolves at roll end.
5. Pressing AUTO after fast flight: the speed is still above the AUTO target, so a forward push of up to about 0.15 g
   (after the 0.5 scale) shows for a few seconds; only the cart and loose cups move. Not a bug, but "AUTO stays calm"
   is only true once the speed settles.
   Fixes (physics-netcode, 16 Dec 2026, DebugGame build only, .cpp only so no header change): 1. the server accepts
   any angle the roll swept from (now - round trip - 0.15 s) to (now + 0.05 s), plus the 30 degree tolerance, round trip
   capped at 0.6 s; the start/end grace widens by the same window. 2. kept by design call (hard banking costs passengers),
   documented in Mechanics.md. 3. `Serial` skips 0 on the wrap. 4. the roll re-takes its rotation rules every move while
   not seated, and `APilotSeat::ReleasePawnLocally` leaves controller yaw off while the character has custom gravity (the
   roll restores it at its end). 5. AUTO aims the throttle at most (0.8 x CalmG) / (FeltAccelScale x AutoFeltScale) x
   SpeedResponseSeconds away from the current speed (about 10 m/s^2 of change, 0.08 g felt).
6. Prediction checks that came out clean: the drift is only added in `ControlledCharacterMove` (new local moves), the
   server simulates the client's saved acceleration, replays use the saved move; AI passengers are excluded
   (`IsPlayerControlled`), simulated proxies never run it, seated pilots (MOVE_None) are excluded. Move data
   serialization is symmetric; `CanCombineWith` and `IsImportantMove` include the roll fields. Enum values mirror.
   Gravity on bodies is restored on roll end, mission reset (`StopScriptedRoll`), leaving Flight, the volume's
   `EndPlay`, and per body when it leaves the cabin, is held or gets strapped. Shipping guards: `NavRoll` and the
   server command are `#if !UE_BUILD_SHIPPING`. No unity-build name clashes found (new names are prefixed or in
   named namespaces). Could not compile.

**Solo (host only):**
- [ ] Fly a whole cargo run on AUTO: no crate, cup or cart moves, no drift, no camera roll beyond a hair, no rumble.
- [ ] Off AUTO, bank gently (under 10 degrees): nothing moves, you feel nothing. Bank to about 20 degrees: the cart
  creeps, you drift a little downhill, the view leans. Bank to about 30 degrees: an unstrapped crate starts to walk.
  Level out: everything stops within a second or two and sleeps (watch the log line `Felt motion (nav) stopped`).
- [ ] Strap a crate (or clamp the cart) and bank hard: it does not move; the unstrapped one beside it does.
- [ ] Pitch up and down, throttle slam up and down: loose things slide aft and forward; the rumble rises with the slam.
- [ ] Press AUTO right after full-throttle flight: only a short, small push; AUTO then stays quiet.
- [ ] Walk against the drift, with it, and stand still: the drift is slow and steady, never a shove; no jitter.
- [ ] Sit in the pilot seat and bank: you stay put, the camera leans a little, nothing else.
- [ ] `NavRoll`: 8 s roll, crates and the cart fall round the cabin, you fall to the wall then the ceiling and back to
  the floor, the camera follows, the stars roll. After it ends: gravity is normal, you stand upright, nothing floats.
  Try `NavRoll 4 left`, `NavRoll stop` mid-roll, `NavRoll` while on the pad (refused).

**Two players (client moves around, host flies, then swap):**
- [ ] The host banks: both screens show the same crate sliding, the client drifts without rubber-banding (watch for
  `LogNetPlayerMovement` corrections).
- [ ] Client flies, host walks: same.
- [ ] Both walk during a long bank, one with a crate in hand: the held crate moves less; nobody gets stuck.
- [ ] Passengers on a passenger run: standing ones stumble downhill about every 3 s on a hard bank; seated and belted
  ones stay; unbelted seated ones are thrown only by the hard kick.
- [ ] `NavRoll` with both in the cabin: both fall the same way, crates agree on both screens at the end.
- [ ] Late join during a roll: the joiner sees the roll in progress and lands on the floor at the end.

**With lag (Network Emulation Average, then Bad, plus 2 % loss):**
- [ ] Drift and bank walking at 200 ms: no stutter beyond normal.
- [ ] `NavRoll 8` and `NavRoll 2` as the client at 200 ms: look for `[Move] ... scripted roll state refused` in the log
  and for jerking (finding 1).
- [ ] Crates at the end of a roll rest in the same place on both screens.

**Try to break it:**
- [ ] Disconnect the client mid-roll; restart the mission mid-roll; `MissionNext` mid-roll: gravity back to normal,
  nothing floats, host stands upright.
- [ ] Throw a crate out of the airlock-side door or off the ship mid-roll (and during a bank): it falls normally outside.
- [ ] Pick up a crate and drop it during a roll; strap a crate during a roll; carry a passenger during a roll.
- [ ] Jump during a roll and during a hard bank; crouch; walk onto a crate during a bank.
- [ ] Sit in the seat mid-roll and get up mid-roll (finding 4); stand up after the roll ends.
- [ ] Spam `NavRoll` and `NavRoll stop`; run it in the launch and on the pad (must refuse).
- [ ] Hold the yoke over to the limit for 30 s with a cart and ten loose cups in the hold: no body flies out,
  nothing spins up, frame time is steady (the body cap is `MaxPushedBodies`).
- [ ] Press AUTO on and off quickly while banked: no kick spam (cooldown 1.5 s), no log flood.

## F3 status and playtest checklist (reviewer-qa, 16 Dec 2026)

Status: **F3 code is written (damage component on the game state, zone actors, Hull Status Board, hull dial, repair
bill, tow, results card), reviewed by reading only. Not compiled, not placed in a level, not PIE tested.** Mechanics
are in `Docs/Mechanics.md` ("Ship damage zones, Hull Status Board and repair bill (milestone 4F, stage F3)"). Before
testing: close the editor, do a full Editor build (header changes in `MissionTemplate.h`, `MissionTypes.h`,
`PayoutTypes.h`, `ToTheMoonGameState.h`, `ToTheMoonPlayerController.h`, new `Niagara` module in `ToTheMoon.Build.cs`),
then place one `AShipWallZoneActor` per cabin and the hold (set `Zone`), `AShipEngineBayZoneActor`,
`AShipNoseZoneActor` and `AHullStatusBoard` (with their mount actor and socket), and check the hull dial on the
console. First fix: add `#include "Engine/CollisionProfile.h"` to `HullStatusBoard.cpp` and `ShipZoneActors.cpp`.

**Solo (host only, `Lvl_CargoRun`):**
- [ ] `ShipDamageStatus`: eight zones Intact, hull 100/100, bill open, towed no.
- [ ] `ShipDamage CabinPort Dented`, then `Holed`, `Patched`, `Fixed`, `Intact`: the wall, the board lamp (amber, red
  blinking, blue, green) and the console needle follow each one; the draught effect shows only while Holed.
- [ ] Same for `Nose` (crack, shatter and hiss, patch), `EngineBay` (door ajar then open, fuse pops, sparks, smoke,
  scorch stays after `Intact`), `CargoHold`, `ThrusterLeft` (`Patched` is refused with a message), `Antenna`.
- [ ] `ShipDamage EngineBay Fire` and `CabinStarboard Fire`: flames, orange blinking lamp, hull drops 8 and 6 more; a
  fire in the nose or hold is refused. `NoFire`: floor scorch appears, wall scorch stays.
- [ ] `ShipHit Nose` twice: dent then hole, one burst each. `ShipHit EngineBay heavy` several times: about half start a
  fire (look at the `[Damage]` roll lines).
- [ ] Leave a fire alone for 60 s: it hits a neighbour about every 20 s (`ShipDamageStatus` shows "spreads in").
- [ ] Hull maths: hole every zone one by one; the dial reaches 0 exactly when all eight are Holed (D3). At 0 a
  `[Ship] Hull at zero!` line appears for everyone and the HUD/pilot panel say TOWED. `ShipRepairAll` clears it
  (debug only), fixing the zones one by one does not.
- [ ] Run a whole cargo mission with a dented nose, a holed cabin port, a patched hold and a bent antenna: the bill
  freezes as the docking clamps lock (`[Damage] Repair bill frozen` in the log, HUD "bill frozen: N"), Payout shows a
  "Ship repairs" group with one line per zone, the HULL row and the right net. Expected for that set: 100 + 450 + 150
  + 50 = 750.
- [ ] Same run with a fire left burning at the clamps: a "Depot fire crew: <zone>" 300 line, and the fire is out after.
- [ ] Same run TOWED (hole every zone before docking): one "Recovery tug" 4,500 line only, red TOWED stamp, no
  EXEMPLARY, run still reaches Payout and Complete.
- [ ] After the clamps lock, `ShipRepairAll` and `ShipDamage Nose Holed`: the bill and Payout lines do not change.
- [ ] `MissionStart` mid-flight with damage and fire: every zone intact, no fire, bill open, not towed, hull 100, no
  burst replays.

**2 players (host + client):**
- [ ] Every command above run on the host: the client sees the same walls, board, needle and HUD within a ping.
- [ ] Run `ShipDamage` as the client: it works (debug build only) and both screens agree. `ShipDamageStatus` on the
  client and `ShipDamageStatus server` agree line for line.
- [ ] A hit burst plays once on both screens, not twice, and not at all for a client who joins after it.
- [ ] Client joins late (after damage, a fire and a tow): same board, scorch marks and TOWED stamp, no burst, no
  "hull at zero" replay, a correct Payout card.
- [ ] Payout card on the client shows the same HULL row, group and TOWED stamp as the host.

**With lag (200 ms, 5 % loss, `Net PktLag=200 PktLoss=5`):**
- [ ] Spam `ShipHit` on different zones from the host: each zone ends in the same state on the client; the board never
  shows a state the server does not have after 2 s.
- [ ] Hit the same zone twice in under 100 ms: at most one burst per replicated change, never an endless stream.
- [ ] Fire and zone changes in the same second as the docking clamps: the bill matches the server's log.

**Try to break it:**
- [ ] `ShipDamage` with junk input (`ShipDamage`, `ShipDamage Nowhere Holed`, `ShipDamage Nose Banana`, a 500
  character line): a usage message, no crash.
- [ ] Disconnect the client right after a hit and during a fire; rejoin: same state, no stuck effects.
- [ ] Hit all eight zones in one frame (several commands): hull never below 0, TOWED once, one tug message.
- [ ] Hole the hull to 0 before the clamps, then `ShipRepairAll`, then dock: the log and Payout say what the latch
  rule does (the debug command clears TOWED while the bill is open; real repairs must not).
- [ ] `MissionJump Payout` straight from Boarding with damage: the bill freezes at Payout, the lines are in the
  ledger before the card is built, once only.
- [ ] `MissionNext` through Arrival while a fire burns: bill frozen once, fire out, no second freeze at Payout.
- [ ] Restart the mission at the instant of the docking clamps and during Payout: no old bill carries over.
- [ ] Throw a crate and a cup at the hull board and at the popped tie-down (`bUsePoppedTieDown` on): they bounce, the
  board does not move, a crate sitting where the tie-down pops does not shoot out.
- [ ] Packaged build: the five FX systems and all `SM_Zone_*` meshes load (nothing pink or missing); a Shipping build
  has no `ShipDamage` commands.

**Findings from the review (not fixed, see the review report):** missing `Engine/CollisionProfile.h` include in two
.cpp files; the popped tie-down collision can appear inside a crate; the debug RPC has no host-only check; with no nav
component the bill freezes only at Payout (fires keep spreading through unload and shore leave).

## F4 spec: asteroid field and radar (game-designer, 16 Dec 2026)

**Fantasy:** "Folks, we're passing through a scenic asteroid area." The pilot weaves, someone shouts "LEFT, LEFT!" off
the radar, a rock clangs off the hull, the board lights amber, and the crew runs to patch while the next blip flashes.
All numbers are PLACEHOLDERS for playtest; money is economy-designer's. Physics owner: physics-netcode (field, hits,
kicks). gameplay-coder: scope, lamps, klaxon, mood hooks, junk.

### F4.1 Where the field sits

- **New struct `FAsteroidFieldSpec AsteroidField` on `UMissionTemplate`** (category "Mission|Hazards"). `bEnabled`
  defaults to **false**, so code defaults and `DA_Mission_Passenger` keep today's 45 s and 120 s Cruise exactly.
- **Any run type can have one** (cargo, passenger, mixed): it is a contract property. At most one field per leg in F4.
- **Leg length:** when the field is on, the leg is `AutoCruiseSpeedMs x max(Cruise AutoAdvanceSeconds,
  CruiseSecondsWithField)`, with `CruiseSecondsWithField` = **90**. Cargo becomes 90 s (10,800 m); passenger stays 120 s
  (14,400 m). The 4x backstop uses the new length.
- **Placement:** `FieldStartM` **1,200** (10 s into Cruise on AUTO), `FieldLengthM` **2,400** (20 s on AUTO, 12 s at full
  throttle, 60 s at 40 m/s). Cargo leaves about 60 s of Cruise plus the docking approach after the field: room for an EVA.
- **Spawn ("wake"):** the hazard rocks are generated when the ship passes `FieldStartM - FieldSpawnLeadM` (**1,000 m**,
  more than the radar range, so no blip pops in on the scope). Crossers are timed to the ship's speed at that moment, so
  crawling up to the field does not mis-time them (see F4.2).
- **Regression and test path:** debug `NavField on|off|template` overrides the template on the server from the next
  Cruise start (sticks until changed). After F4 passes its 2-player test, editor-operator turns the flag on in
  `DA_Mission_Passenger` and creates a `DA_Mission_Cargo` with it on (assigned in the game mode's `MissionTemplates`);
  scripted tests that check the 45 s / 120 s Cruise call `NavField off` first.

### F4.2 The field

**Nav space:** X metres along the route from the leg start, Y right, Z up, the same frame as the nav state's position and
lane offset. Rocks live only in nav space. The ship never moves (F1): rocks are drawn through the exterior root and hit
tests are done in nav space.

- **Seed:** `FieldSeed = hash(mission random seed, leg index)`; `NavField seed <n>` fixes it. All generation uses one
  `FRandomStream` in a pure function `GenerateAsteroidField(Spec, Seed, WakeShipPos, WakeSpeedMs, CrosserCount)`.
- **Clock:** a rock's position is `P0 + V x (t - WakeServerTime)`, spin the same way. The server uses its sim time; every
  client uses the **ServerTime of the nav render state it is drawing**, so ship and rocks are drawn at the same instant
  and a hit on the server looks like a hit on every screen (both are about 100 ms behind, together).
- **Replicated:** `UAsteroidFieldComponent` on `AToTheMoonGameState` (like nav and damage). One struct
  `FAsteroidFieldNetState`: `Seed`, `State` (None, Planned, Active, Passed), `WakeServerTime`, `WakeShipPos` (X, Y, Z),
  `WakeSpeedMs`, `CrosserCount`, and `Hits` (up to 16 `{RockIndex, ServerTime, Zone, Severity, DirQuantized}`; also
  the "spent" list), plus `DebugRocks` (up to 8 full rock defs, debug only). About 30 bytes at wake, 12 per hit.
  Never per-rock transforms.
- **Two kinds of hazard rock** (all spheres for hits):
  - **Crossers (8; 6 when one player is connected at wake):** the rocks that matter. Each is aimed to cross the ship's
    straight-ahead path from its position at wake (so hugging a lane wall doesn't dodge them all) at a point X_i spread
    over the field, at the time the ship would reach X_i holding `WakeSpeedMs` straight. Its miss distance from the
    ship's axis is drawn uniform in 0..2 x (hull radius + rock radius), so holding course and speed hits **about 50%**
    of them. Drift 6-14 m/s across the lane, direction 70% within 30 degrees of
    horizontal (the lane is wider than tall), the rest any angle. Late crossers start beyond the lane walls.
  - **Drifters (80):** spread through the lane (plus 15 m into the soft wall), drift 0-5 m/s any way. Re-rolled if their
    path comes within hull + rock + 8 m of that straight-ahead path, so AUTO never hits one; a pilot who swerves can.
- **Sizes** (crossers / drifters): **Small** r 1.5 m (4 / 40), **Medium** r 4 m (3 / 28), **Large** r 10 m (1 / 12). Spin
  5-40 deg/s about a random axis. Small rocks shatter when they hit; medium and large bounce off.
- **Density curve:** a trapezoid along X: ramp up over the first 25 % (entry: 2 crossers), flat for 50 % (core: 4),
  ramp down over the last 25 % (exit: 2). Drifters follow the same curve.
- **Decor rocks (Should):** 150 non-colliding rocks r 8-40 m, 140-600 m off the lane centre, from Cruise start to field
  end, slow tumble. They make it look like a field; they never hit and never show on the radar.
- **Drawing:** `AAsteroidFieldActor` spawned locally on every machine (not a replicated actor), tagged
  `ShipExterior_Near` and `ShipExterior_Space`, its local frame = nav space with the origin at `FieldStartM` (keeps the
  numbers small). One `UInstancedStaticMeshComponent` per mesh variant, no collision, no shadows. Each frame, update only
  rocks between 300 m behind and 2,000 m ahead (`BatchUpdateInstancesTransforms`), hide the rest; rocks fade in over 1 s
  at wake. Hit rocks: hidden (small, with `NS_RockShatter`) or drawn on a bounce path from the hit event's direction.
- **Budget:** at most 88 hazard + 150 decor instances, one frame update; server hit tests only on rocks within +-80 m
  in X of the ship. Field state goes to Passed 300 m after the field end (instances cleared), reset on MissionStart.

### F4.3 Hits

- **Hull shape (nav space, ship frame, placeholder until the F6 exterior hull exists):** one capsule along the nose
  axis, **radius 3.2 m** (covers the pods and the mast), **length 15 m**, centre at the cabin middle.
  **(17 Dec 2026, layout pass L4: replaced by a compound shape from the new 26 m exterior, the fuselage, the cone, two
  pods at the tail and the wings, with the zone picked from the contact point and tuned to the shares below.
  `Docs/ShipLayout_Plan.md` section 8.)**
- **Test (server, every 30 Hz sim step):** a swept test of the rock sphere's motion relative to the ship over the step
  against the capsule (at 200 m/s the ship moves 6.7 m a step, so a plain overlap would tunnel). Spent rocks are skipped.
- **Zone from where the rock comes from** (the side it came from takes it; easy to read for the crew):
  1. Relative velocity coming from behind (rare: a slow ship and a fast drifter): **EngineBay**.
  2. Otherwise take the rock centre's offset from the ship's axis at contact, in the ship's cross-section, as a
     fraction rho of (hull radius + rock radius). rho < 0.25: **Nose** (dead on).
  3. Else by the angle around the nose axis: up +-35 degrees **Antenna**; down +-35 degrees **CargoHold** (the belly);
     port or starboard: a seeded roll per rock: **Cabin** on that side 50 %, **Thruster** on that side 40 %,
     **EngineBay** 10 % (it scraped all the way down the side).
  Expected share of hits: Nose about 25 %, Antenna 15, CargoHold 15, each cabin 11, each thruster 9, EngineBay 5.
  `NavFieldStatus` logs the real histogram; economy-designer uses that after the AUTO soak (F4.9).
- **Light or Heavy** (closing speed = relative speed at contact):

  | Rock | Light | Heavy |
  | --- | --- | --- |
  | Small | below 150 m/s | 150 m/s and up (fast flying) |
  | Medium | below 150 m/s | 150 m/s and up (fast flying) |
  | Large | below 80 m/s | 80 m/s and up (cruise speed) |

  (economy-designer, 16 Dec 2026: small rocks were "always Light"; changed so that above 150 m/s every hit is Heavy.
  With small rocks Light, full throttle beat cruise speed on passenger runs, failing F4.13 check 3. See F4.13.)

  So flying fast through the field is a real trade: less time for crossers to reach you, but harder hits. The server
  calls `ShipDamageComponent::ApplyHit(Zone, Severity, "Asteroid")` (fire rolls as in F3).
- **Invulnerability:** 1.5 s after a hit, further contacts do no damage. They still spend the rock and give a
  near-miss-sized kick and a scrape sound ("glancing blow").
- **Felt kick (server, through F2's path):** `AShipInteriorVolume::KickAllLoose` away from the impact side: Light **90
  cm/s** (spread 20), Heavy **160 cm/s** (spread 40). A Nose hit kicks aft. Plus a jolt to the nav state: Light 3 deg/s,
  Heavy 8 deg/s of yaw and roll away from the impact, Heavy also -8 m/s speed. On AUTO the ship recovers by itself;
  the jolt's bank is felt through F2. New enum value **`RockHit`** at the end of both `EShipMotionImpulseKind` and
  `EPaxImpulseKind` (passengers treat it as `Kick`: unbelted seated thrown, standing may fall).
- **Every screen (reliable multicast `MulticastRockHit(RockIndex, Zone, Severity, DirQuantized)`, cosmetic):** camera
  jolt 0.6 Light / 1.0 Heavy (1 = a launch jolt); `CLANG` (Light) or `KA-RUNCH` plus a bell (Heavy), played at the
  zone's hole point (`GetHoleWorldTransform`); the F3 `NS_HitBurst` already plays from `HitSerial`. Late joiners get
  nothing replayed (they read `Hits` for the spent rocks only).

### F4.4 Near misses

- **When:** a rock's closest approach to the hull surface is under **12 m**, no hit, closing speed over 20 m/s. One per
  rock; 1 s cooldown between near misses.
- **Shove:** `KickAllLoose` **40 cm/s** sideways away from the rock (cups and the cart move, crates mostly stay), camera
  jolt 0.25, a whoosh panned to the rock's side (unreliable multicast `MulticastNearMiss(RockIndex, SideQuantized)`).
  New enum value **`NearMiss`** at the end of both enums; passengers treat it as `Sway` (standing ones stumble).
- **Passenger mood:** a near miss is **-1** to every passenger aboard with a "Whoa!" bark from a window seat, counted at
  most 3 times per field (a glancing blow counts as a near miss). A damaging hit is **-2** to everyone aboard (on top of
  any throw or fall). **Should:** "What a ride!": a field with 0 contacts (glancing blows count) and 3+ near misses
  gives **+5** to everyone at the field's end (skill is a show). New mood reasons `NearMiss`, `RockHit`, `ThrillRide`
  in `PassengerManifestComponent`, beside "rough ride". (economy-designer, 16 Dec 2026: were -2 and -5; one mood point
  to all four passengers is worth 20-30 credits in fares, so -2 / -5 made sloppy passenger runs lose money in 45% of
  runs, failing D7 and D15. See F4.13.)

### F4.5 AUTO in the field

**AUTO flies the lane centre at cruise speed and never dodges.** A pilot is needed for a clean run, and AUTO always gets
through. Expected hits per field (the economy sim's guesses, which this design is built to hit):

| Who | Crossers | Hits per field | Of them Heavy |
| --- | --- | --- | --- |
| AUTO, 2-4 players | 8 | about 4.0 (8 x 50 %) | about 0.5 (the large crosser) |
| AUTO, solo | 6 | about 3.0 | about 0.5 |
| Decent pilot, no spotter | 8 | 1.2-1.5 | 0.2 |
| Decent pilot plus a spotter on the scope | 8 | 0.9-1.1 | 0.1 |
| Antenna broken (no radar) | 8 | pilot's rate x 1.4 | |

AUTO with a fixed seed hits the same rocks on the same zones every time: the F4 regression test.

### F4.6 The radar scope

- **Where:** the console's `Slot_Radar` (fits the r 14 recess, `Docs/Art/FlightDeck_Brief.md`), 27 degrees right of
  the pilot's straight ahead, readable by anyone standing behind the seat.
- **Shows:** a top-down, offset-centre scope: the ship glyph 30 % up from the bottom, **900 m ahead, 400 m behind, about
  600 m either side**; the lane walls as two dashed lines (they slide when the ship is off centre); one blip per hazard rock in
  range (size by rock size; a small up or down tick if more than 15 m above or below the ship); junk as a hollow blip.
- **Sweep:** a rotating line, **1.5 s per turn**. A blip is drawn where the rock was when the line last passed and
  fades over the turn (phosphor), so the picture is up to 1.5 s old: watching the window still matters.
- **Warnings (computed locally on every machine from the render state, nothing replicated):** a rock is a threat if
  its predicted closest approach at the current relative velocity is under hull + rock + 4 m. Time to it 8 s or less:
  the amber **ROCK** lamp lights and that blip flashes. 3 s or less: the red **COLLISION** lamp and the klaxon (a cheery
  two-tone "ah-OOO-gah", at the console, heard in the whole cabin). A dodge that clears the path turns them off: the
  pilot hears that it worked. **Should:** four small arrow lamps round the scope (LEFT, RIGHT, HIGH, LOW) show where the
  nearest threat comes from, not which way to steer.
- **Antenna state:** Intact: as above. **Dented:** range 450 m, light static, 20 % of blips skipped per sweep, warnings
  still work. **Broken:** the scope fills with static (random ghost blips), no warnings, lamps dark, klaxon silent. Fixed
  only by EVA (F6), so a broken dish means the rest of the field is flown by eye and by shouting.
- **Spotter (optional role):** anyone can stand at the scope and call out. No seat, no button: it is a voice job.
  **Should:** a range knob on the scope (900 m / 300 m zoom) that anyone can turn, replicated, click on every machine.
- **Build:** `URadarScopeComponent` on the console draws to a 256x256 canvas render target at 30 Hz on every machine;
  material `M_RadarScope` gets the target plus a `Static` 0-1 parameter. Lamps are mesh components on the console.

### F4.7 Space junk on the windshield

- **Chance per field:** 35 % one piece, plus 10 % a second piece (seeded at wake). Junk is Gopher Spacelines' own
  dumped galley trash: a meal tray, a tape strip, a foil sheet (the F3 `JunkTray`, `JunkTape`, `JunkFoil` bits).
- **How:** a junk piece is a crosser aimed at the nose (miss distance up to 1 x hull radius, so AUTO always catches it,
  a dodge avoids it). It never damages: on contact it calls `SetNoseJunk` with its bit, a soft "splat", no kick.
- **Cost:** the windshield view is partly blocked (F3 visual). Removing it is the F6 EVA scrape; the blind-flying
  effect is F7. It has no price in F4 (economy check below).

### F4.8 Micrometeor squall: deferred

Not in F4. It is "a rattle of small hits you can only shorten by flying fast", which needs F7's throttle costs (late
fee, fuel) to be a real choice, and it would muddy the first test of the field. Later it reuses this code: a field of
about 30 Light-only tiny rocks with no radar warning and a rattle sound.

### F4.9 Debug and test plan

**Debug (not in Shipping, server-run like the Nav* commands):** `NavField on|off|template [seed <n>]`;
`NavFieldStatus [server]` (state, seed, rocks in range, hits by zone and severity, near misses, invulnerable, nearest
threat); `NavFieldNow` (wake a field 1,000 m ahead now, in Flight); `NavRock <small|medium|large> [y z] [seconds]` (one
aimed rock arriving in N s, default 5, through `DebugRocks`); `NavJunk [tray|tape|foil]`; `NavFieldGod [on|off]` (hits
logged, no damage); `NavFieldShow` (local debug draw: capsule, lane, closest-approach lines). HUD line `Field core |
rocks 88 (12 in range) | hits 2 (L1 H1) | near 3 | threat 4.2 s`. Log category `LogAsteroidField` (`[Field]`).

**Test (2 players, the client pilots, `Net PktLag=100`):**
- [ ] `NavField off`: cargo Cruise is 45 s, passenger 120 s (regression). `NavField on`: cargo 90 s, field at 10 s.
- [ ] `NavField on seed 42`, AUTO, three runs: the same hit count, zones and order each run, on both screens.
- [ ] Both screens: rocks pass the windshield at the same place; a hit on the server shows the rock touching the hull
  on the client (not 10 m off); the shattered rock is gone on both; a late joiner mid-field sees no spent rocks.
- [ ] Client pilots through with the scope: amber then red lamp then klaxon on a threat; a dodge turns them off; the
  host's scope shows the same blips within a sweep.
- [ ] `ShipDamage Antenna Dented`, then `Broken`: shorter range and static, then full static and no warnings.
- [ ] `NavRock large 0 0 4` at cruise: Heavy Nose hit, windshield shatters, loose things thrown aft on both screens.
  At 40 m/s: Light. `NavRock small 4 0`: near miss, whoosh, cups slide, no damage.
- [ ] Two rocks within 1 s: the second is a glancing blow (no damage).
- [ ] Passenger run: a near miss gives "Whoa!" and -2 (capped at 3), a hit -5 and throws unbelted passengers.
- [ ] `NavJunk`: AUTO catches it, the junk shows on the windshield on both screens, no hull change.
- [ ] Try to break it: `MissionStart` mid-field, `MissionJump Arrival` mid-field, disconnect the pilot mid-field (ship
  drifts, host presses AUTO), `NavFieldNow` twice, 16+ hits in one field (the list stops at 16; extra hits still
  damage, only the drawing of their rocks may differ).
- [ ] Soak: 20 AUTO fields with random seeds, `NavFieldStatus` totals: about 4 hits a field, Heavy about 0.5; send the
  zone histogram to economy-designer.

### F4.10 Server / client split

| Piece | Server | Every machine |
| --- | --- | --- |
| Field plan, wake, seed, crosser count | Decides, replicates `FAsteroidFieldNetState` | Generates the same rocks from it |
| Rock positions | Sim time | Render state's ServerTime; draws instances |
| Hits, zone, severity, invulnerability, near misses | Detects and applies (`ApplyHit`, `SetNoseJunk`, kicks, nav jolt, moods) | Multicast sounds and camera jolt; `Hits` hides spent rocks |
| Radar picture, threat lamps, klaxon | - | Local from render state and the antenna's replicated zone state |
| Range knob (Should) | Owns the setting | Replicated value |

### F4.11 Build stages

1. **F4a Field and drawing** [physics-netcode]: spec on the template, leg length, generator, net state, field actor via
   the exterior root, `NavField`, `NavFieldStatus`, `NavFieldShow`. Test: both screens see the same rocks; 45/90/120 s.
2. **F4b Hits and near misses** [physics-netcode]: swept test, zones, severity, invulnerability, kicks and nav jolt,
   the two enum values, multicasts, `NavRock`, `NavFieldGod`, `NavFieldNow`. Test: seed 42 on AUTO repeats.
3. **F4c Scope, lamps, mood, junk** [gameplay-coder]: radar component and material hookup, lamps, klaxon, antenna
   states, the three mood reasons, junk via `SetNoseJunk`, `NavJunk`, the field-entry PA line. Test: F4.9 scope items.
4. **F4d Art and sound** [art-director brief, then pipeline-artist], in parallel with F4a-c (list below).
5. **F4e Place and test** [editor-operator]: scope in `Slot_Radar`, lamps, both test levels, the 2-player test above.
6. **Numbers** [economy-designer], in parallel: the checks below. Then reviewer-qa reviews and updates `Mechanics.md`.

**Smallest version worth playtesting:** F4a + F4b + the scope blips and the red lamp from F4c, on the cargo run with
grey placeholder spheres for rocks. Decor rocks, arrows, the knob, the thrill bonus and junk can follow.

### F4.12 Art for the art-director brief

- **Rocks:** low-poly, faceted, 3 variants per size: small (r 1.5 m, 20-40 tris), medium (r 4 m, 40-80), large (r 10
  m, 80-150); decor reuses the large ones scaled 1-4x. Dusty warm palette greys with a rim so they read on black
  space and in the windshield at 300 m. Pivot at the centre, no collision.
- **Rock bits:** `NS_RockShatter` (small rocks breaking on the hull, palette chunks), **Should** `NS_FieldDust` (drifting
  grit streaks in the field so speed reads).
- **Junk in flight:** tray, tape strip and foil sheet as small spinning meshes matching the F3 windshield overlays.
- **Radar scope:** bezel `SM_FlightDeck_RadarScope` for the r 14 recess, a domed CRT face with `M_RadarScope` (render
  target, sweep glow, phosphor fade, range rings, the ship glyph, `Static` parameter); the scope colour (phosphor green
  or a Gibby amber) is the art-director's call against the colour bible.
- **Lamps and horn:** ROCK (amber) and COLLISION (red) lamps on the hood by the scope, **Should** four arrow lamps and
  the range knob, **Could** a visible klaxon horn.
- **Sounds (placeholder OK):** klaxon, near-miss whoosh, hit Light clang, Heavy crunch plus bell, glancing scrape, junk
  splat, scope sweep ping, static crackle, Gibby PA "scenic asteroid area" line.

### F4.13 For economy-designer: what to check

1. Re-run `damage_sim.py` with this field: 8 crossers (6 solo), AUTO 50 % per crosser, the zone shares in F4.3 (then
   the soak histogram), Heavy only from the large crosser at cruise speed and from mediums at 150 m/s and up, the field
   at 10-30 s of a 90 s cargo leg. Check D6-D12 still pass for 1, 2 and 4 players.
2. Solo with 6 crossers: is the clean solo cargo crew's EXEMPLARY share still acceptable (D6 solo limit 12)?
3. Flying the field at full throttle (fewer hits, more Heavy) and crawling at 40 m/s (fewest hits, all Light, +40 s):
   neither may beat a decent pilot at cruise speed (D9); say whether crawling needs F7's late fee to stay fair.
4. Mood: near miss -2 (max 3 a field), hit -5 each, "What a ride!" +5 (Should). Price them in fares; check that chasing
   near misses for the +5 has a negative expected value (one extra hit must cost more than the bonus).
5. Junk left on the windshield at the clamps: free (as F3), or a small "windshield cleaning" line?
6. The 1.5 s invulnerability: the sim's double hits on the same rock pass should be dropped.
7. Mark `FireChance.EngineBay` 0.5, `FireChance.Cabin` 0.2 and `FireSpreadSeconds` 20 as confirmed in the CSV (below).

**Answered (economy-designer, 16 Dec 2026; numbers and sim results in `Docs/Economy.md` "F4: the asteroid field",
rows in `Data/Milestone4F_Damage.csv`).** Every D rule passes for 1, 2 and 4 players after these changes:
- Checks 3 and 4 failed as specced, so two spec numbers changed: **small rocks are Heavy from 150 m/s** (F4.3), and
  the moods are **near miss -1, hit -2** (F4.4; "What a ride!" +5 kept).
- **Crawling needs the late fee:** `LateArrivalFee` 150 (20 s grace) moves from F7 into **F4c**.
- **New: hazard pay 150** on any leg with a field ("Asteroid zone hazard pay", F4c).
- **No windshield cleaning fee.** The fire rows are confirmed.
- The F4.9 soak should expect about **3.5 damaging hits plus 0.5 glancing blows** a field on AUTO (Heavy about 0.45),
  not 4 hits: the invulnerability drops about 12% of contacts.

## Content needed (art-director brief first)

- Flight deck: yoke, throttle quadrant, AUTO button, course ball, Hull Status Board (light-up ship outline),
  transparent windshield with a painted reticle (F7: for the approach gate; the final docking is on the docking
  station's monitor). Today the portholes are opaque (see `Docs/Gotchas.md`);
  the windshield and at least two portholes must show the real exterior.
- An exterior hull model of the shuttle around the existing interior, with grab rails, airlock, thruster pods,
  antenna mast, and panel variants: intact, dented, holed, patched, riveted.
- Inside wall panel variants matching the outside ones, junction box, repair kit locker, suit locker, helmet.
- Effects: sparks, smoke, small fire, hiss particles at a hole.
- F4: rocks, junk in flight, radar scope, warning lamps, rock VFX and sounds (list in F4.12).
- F5: repair locker, patch plate, welder, tape, wrench, extinguishers, taped panel, bolted rail, repair VFX and sounds
  (list in F5.19).

## Server / client split

| Piece | Runs on | Clients get |
| --- | --- | --- |
| Nav state sim, AUTO, lane, arrival | Server | Replicated nav state, interpolated; exterior root moved locally from it |
| Pilot input | Seated client sends to server | Yoke and throttle positions replicated for the animation |
| Felt motion pushes | Server (physics bodies) | Replicated movement of the bodies; camera shake from the replicated motion state |
| Hazards and hits | Server, seeded | Seed, wake snapshot and hit list replicated; rocks generated and drawn locally; hit effects as multicast (F4.10) |
| Damage zones, hull, repair progress | Server | One replicated struct per zone; meshes, decals and effects swapped locally |
| Airlock, tether, outside state | Server | Replicated door state, tether rope, outside flag |

## Open questions for Jake

None blocking. Design choices made here on 16 Dec 2026 (change any of them): the mission never fails from damage
(tow instead); the ship starts each mission repaired; banking tilts gravity only a little, full rolls are scripted
events; no ship-to-ship combat.

Calls made while building (main session, 16 Dec 2026): F1 builds one pilot seat on the centre line (the yoke,
course ball and reticle need the pilot in the middle); a fold-down jump seat for a spotter or gunner can come
later with the rock-blaster. The flight deck gets a new low console and a nose wall with the windshield (the old
1.69 m console hood would hide the windshield). See `Docs/Art/FlightDeck_Brief.md`. **(Superseded 17 Dec 2026 by
Jake's layout: pilot seat to port, a copilot seat to starboard, a slanted windshield in a pointed nose, no flat nose
wall; the rock-blaster is the roof pillbox. `Docs/ShipLayout_Plan.md`.)**
- F3 art calls (answers ArtStyle open questions 8-12): the engine bay stays as wall dressing on the aft bulkhead
  (a real engine room can come later); a windshield hole can be patched from inside and the plate blinds that pane
  until the EVA fix; space junk is a separate flag on the nose zone, not a state; no second aft board for now
  (Could later); a Holed hold pops the tie-down rail, and in F5 the crew bolts it back with the wrench.
- F3 economy calls (numbers in `Data/Milestone4F_Damage.csv`, `Docs/Economy.md` "Ship damage"), all accepted:
  the repair bill reads zone states when the docking clamps lock, not at Payout; a leg with an asteroid field
  gets a ~90 s Cruise (set in F4; 45 s leaves no time for an outside repair); dents can also be banged out from
  outside (~15 s, an F6 job); fire: a holed engine bay catches fire 50% of the time, a cabin hole 20%, and a fire
  spreads to a neighbouring zone every 20 s; F7 adds a 150 late-arrival fee after 20 s behind the AUTO schedule;
  the sim thresholds economy-designer loosened are accepted.
- F3 test calls:
  - **Fire and repair are separate jobs.** A fire is its own state, and repairing the wall under it does not put it out.
    - F5's patch tools refuse a zone that is still burning, so the crew must put the fire out first.
    - The debug `ShipDamage <Zone> Intact` leaves a fire burning, which is consistent with this.
  - **The ready button moved** to the starboard hull wall at (200,-445,145) in both levels, so that the engine bay junction box keeps the brief's spot.
    - Its glowing cap was the cyan-white glow seen through the junction box.
  - **The cabin fire now sits 26 cm out from the dado vent,** so its back flames clear the wall.
  - **A lit "Ok" lamp uses its own palette cell, GoGreen_Lamp** (cell 23). The plain GoGreen cell reads cyan once lit.
    - The green button caps use it too: ready, preflight and arrival.
    - The arrival button in direct depot sun reads mint (137,237,205). That is accepted, because the lamp test is meant for cabin light.
- F2 test calls: bags slide off the luggage rack in a hard bank (0.42 g); that is intended chaos. A rack lip or
  cargo net can be a later ship upgrade (milestone 5). A throttle chop alone no longer kicks (fore/aft threshold
  450); running out of fuel coasts the ship gently down to 40 m/s.
- Fuel calls from Jake's dome T1 playtest (coordinator, 22 Dec 2026; physics-netcode built them):
  - **Fuel off the leg.** The leg's budget burns only on the Cruise leg, at its own rate. Before the leg exists, the rate is the template's planned Cruise seconds, never the 45 s fallback. Off the leg, AUTO speed is free; overspeed costs the planned rate x (cube - 1) x 0.24, capped at 20% a minute. A full-throttle 60 s Check costs about 15%.
  - **Dry in Cruise.** The ship coasts at 40 m/s and the leg still ends on its distance. Headless: a 45 s cargo leg ended after 108 s, before its 180 s backstop.
  - **Dry in the docking approach.** The approach's speed floor is 0, so the ship used to stop dead 3.6 km out while the station waited on STAND BY. Now the depot tug takes her: controller Tug, TUG HAS CONTROL, Gibby's PA "Gibby's tug is coming to fetch you." It tows her to the gate on AUTO's profile, then backs her in clean and latches. The fee is "Towed in: out of fuel", 400, Consequences. There is no fee if the hull-zero tow already has her.
  - **Taxi stray hold.** It has hysteresis now: it holds until someone steers (0.1) or opens the lever 0.1 past where it was when the hold engaged, or until AUTO takes over.
- F1 test calls: the course ball reads like a real attitude ball (nose up shows more sky), kept as built. AUTO can
  only be switched off in Flight. The pilot stays seated into the next run after CONTINUE. Follow-ups for F2: reset
  the throttle lever to idle on a new mission (it stayed at 50%), and the placeholder station and planet blow out
  white when close (an art-director call on an exposure-compensated exterior material when real exterior art comes).
- F4 design calls (game-designer, 16 Dec 2026, Jake away; change any of them):
  - **A field is a template flag, off by default.** With it on, Cruise is at least 90 s (cargo 45 to 90, passenger stays
    120); this settles Economy.md's "45 s to 90 s" question. Field 1,200-3,600 m into the leg, one per leg.
  - **AUTO flies the centre and never dodges:** about 4 hits a field on AUTO, 1.2-1.5 for a decent pilot, under 1 with a
    spotter. AUTO always gets through (no tow risk on the starter field).
  - **Only the seed, the wake snapshot and the hit list replicate;** every machine generates and draws the rocks.
  - **The side a rock comes from takes the hit;** fast flying means fewer hits but Heavy ones.
  - **Radar warnings are local and die with the antenna.** A Broken dish means flying by eye and by shouting.
  - **Solo fields have 6 crossers instead of 8;** bigger crews get the same field (the spotter is their edge).
  - **Junk is our own dumped galley trash** and never damages; the micrometeor squall is deferred past F7.
  - **F3 fire proposals confirmed:** engine bay 50 %, cabin 20 %, spread every 20 s.
- F5 design calls (game-designer, 17 Dec 2026, Jake away; change any of them): listed in "F5 spec", F5.21. The two things
  to react to in play (slapstick with no health, the human cork) are in F5.22.

## F4a/F4b API (physics-netcode, 16 Dec 2026)

Status: built, DebugGame compiles; Editor build and 2-player test pending (editor-operator). Code in `Source/ToTheMoon/Hazards/`.

- **Data:** `UMissionTemplate::AsteroidField` (`FAsteroidFieldSpec`, category Mission|Hazards), off by default. On: the
  Cruise leg lasts `max(AutoAdvanceSeconds, CruiseSecondsWithField = 90)` on AUTO. The server sends the spec to clients
  once a mission.
- **`UAsteroidFieldComponent`** on `AToTheMoonGameState` (`UAsteroidFieldComponent::Get(this)`, any side):
  - State: `GetFieldState()` None / Planned / Active / Passed; `GetNetState()` (seed, wake snapshot, hit list, counts
    `HitsLight`, `HitsHeavy`, `Glancing`, `NearMisses`); `GetSpec()`; `GetFieldSectionName()`.
  - Radar (F4c): `GetRadarContacts(Out, AheadM = 900, BehindM = 400, SideM = 600)` returns `FAsteroidRadarContact`
    (rock index, size, kind, `bJunk`, radius, nav position, `RouteRelativeM` for the top-down scope, `ShipFrameM` for
    LEFT / RIGHT / HIGH / LOW lamps, velocities, `TimeToClosestS`, `ClosestGapM`, `TimeToContactS` (-1 = miss),
    `bThreat`). `GetNearestThreat(Out, MaxSeconds = 8)`. Both read this frame's nav render state, so the scope matches
    the rocks on screen. Spent rocks and decor are left out.
  - Events, every machine (cosmetic, at the render time of the contact): `OnFieldStateChanged(State)`,
    `OnRockContact(FAsteroidContactEvent)` (kind Hit / Glancing / Junk, zone, severity, size, junk bit, direction,
    world location), `OnNearMiss(RockIndex, RockDirectionShip)`.
  - Events, server only: `OnFieldMoodEvent(EAsteroidFieldMoodEvent NearMiss | RockHit | ThrillRide, CountThisField)`
    (NearMiss only the first `MaxMoodNearMissesPerField` = 3 of a field; ThrillRide at the field's end with 0 hits and at
    least 3 near misses) and `OnJunkContact(RockIndex, JunkBit)` (bind to `SetNoseJunk`; physics-netcode does not call
    it).
  - HUD: `BuildFieldLine(this, Color)` ("Field core | rocks 88 (12 in range) | hits 2 (L1 H1) | near 3 | threat 4.2 s").
- **Hits (server):** swept per 30 Hz nav step against the hull capsule (`HullRadiusM` 3.2, `HullLengthM` 15 along the
  nose axis at the exterior root's pivot); zone by direction (F4.3), Light / Heavy by size and closing speed,
  `InvulnerabilitySeconds` 1.5 (then Glancing: no damage), `UShipDamageComponent::ApplyHit(Zone, Severity, "Asteroid")`,
  `AShipInteriorVolume::KickAllLooseAs(RockHit, ...)`, camera jolt, `UShipNavComponent::ApplyHazardJolt` (yaw / roll
  3 / 8 deg/s, Heavy -8 m/s). New impulse kinds `EShipMotionImpulseKind::RockHit` (like Kick) and `NearMiss`
  (stumble only).
- **Debug:** `NavField on|off|template [seed n]`, `NavFieldStatus [server]`, `NavFieldShow [on|off]`,
  `NavRock small|medium|large [right up] [seconds]` (offsets of the rock's centre from the nose axis: it hits within
  hull + rock radius, e.g. small within 4.7 m, so `NavRock small 4 0` is a light side hit and `NavRock small 9 0` a near
  miss), `NavFieldGod [on|off]`, `NavFieldNow`. Log category `LogAsteroidField`, lines start with `[Field]`.
- **Replication:** spec about 250 bytes once a mission; wake about 60 bytes; about 16 bytes per hit (max 16); hits
  reliable multicast, near misses unreliable. Late joiners get the wake and the hit list and draw the same field.
- **Review fixes (16 Dec 2026):** small rocks Heavy from `SmallHeavyClosingMs` 150; crossers re-aimed at the ship from
  snapshots at FieldStart - `ReaimLeadM` (400) and every `ReaimEveryM` (800) after (3 per default field, each about
  60 bytes, replicated in `NetState.Aims`, applied on every machine, late-join safe); glancing blows count as near
  misses; invulnerability per severity (a Heavy contact still damages after a Light hit); felt kick = minus the contact
  normal plus `KickAftBlend` (0.35) aft; `[Field] AUTO recovery` and `2 s after the hit` log lines give the lane offset.

## F4a/F4b status and playtest checklist (reviewer-qa, 16 Dec 2026)

Status: **F4a (field, wake, generator, replication, drawing) and F4b (swept hits, zones, severity, invulnerability, kicks,
nav jolt, near misses, debug commands) are written and reviewed by reading only. Nothing was compiled or run in the
review.** The scope, lamps, klaxon, mood hooks and junk on the glass are F4c (gameplay-coder). Mechanics are in
`Docs/Mechanics.md` ("Asteroid field: rocks, hits and near misses"). Before testing: close the editor and do a full
Editor build (header edits in `MissionTemplate.h`, `ToTheMoonGameState.h`, `ToTheMoonPlayerController.h`,
`ShipInteriorVolume.h`, `PassengerPhysicsTypes.h`, `ShipNavComponent.h`, `ShipExteriorRoot.h`). The rock meshes are not
imported yet, so rocks are engine spheres on `MI_Palette`; hit sounds and `NS_RockShatter` are silent until they exist.

**Findings from the review (not fixed; most severe first; each has file and line and a repro):**
1. Small rocks never Heavy. `AsteroidFieldTypes.cpp:525-527` returns Light for Small; F4.3 and the CSV rows
   `Field.HeavyClosingSpeed.Small` (150) say Heavy at 150 m/s and up, and `FAsteroidFieldSpec` has no field for it. Four
   of the eight crossers are small, so at full throttle (200 m/s) most hits stay Light and economy check D9/D17 (full
   throttle must not beat cruise) will fail. Repro: AUTO off, throttle full, `NavRock small 0 0 5` logs `light`; the plan
   expects `HEAVY`. Fix: add `SmallHeavyClosingMs = 150` to the spec, Sanitize and `SeverityForContact`.
2. Crossers are aimed from the wake snapshot, so one sidestep dodges all of them. `AsteroidFieldTypes.cpp:263-267` aims
   each crosser at `WakeShipPos.Y/Z` plus a miss of at most 2 x (hull + rock) (9.4 m small, 14.4 m medium, 26.4 m
   large); the wake is 1,000 m ahead (5 to 8 s of warning). A pilot who moves 27 m or more off that line after the wake
   gets no crosser hit and needs no radar (the 80 drifters, kept clear of the wake line only, then give about 0.4 hits
   by my estimate). That undercuts the "decent pilot 1.2-1.5 hits, spotter under 1" numbers in F4.5 and the D9 check.
   Repro: `NavField on seed 42`, fly manually, steer 5 degrees right for 5 s as soon as `[Field] Wake` appears, level
   off; `NavFieldStatus server` shows 0 hits. Fix options: a second snapshot (re-aim the late crossers at the ship's
   position when it reaches `FieldStart - 400 m`, replicated like the first), or aim the crossers at the lane axis plus
   a spread, or widen the miss.
3. The first hit takes AUTO off its rail and the jolt moves the ship off the axis. `ShipNavComponent.cpp`
   (`ApplyHazardJolt`) sets `bOnSchedule` false and adds 3 / 8 deg/s of yaw and roll rate (decay 0.9 s). My estimate
   (not measured): a Light jolt gives about 2.7 degrees of heading, so about 5 m/s sideways until AUTO steers back; a
   Heavy one about 15 m/s. The crossers after the first hit then meet a ship that is several metres off the axis, so
   AUTO's real hits per field may come out under the sim's 4.0 (the 20-field soak will show it) and the leg ends by
   distance after the 90 s. It stays repeatable for a fixed seed on AUTO (AUTO has no wobble or drift bias), except after
   a host frame hitch: off the rail the ship integrates a fixed 1/30 s per step but the rocks follow server time.
   Repro: `NavField on seed 42`, AUTO, `NavStatus` after the first `[Field] HIT` shows the lateral offset; compare
   the soak average with 4.0. Fix if it matters: apply the jolt to the attitude only (no rail break) or make AUTO's
   recovery stronger, then re-run the soak.
4. Glancing blows do not count as near misses. `AsteroidFieldComponent.cpp:581-587` only raises `Glancing`; F4.4 and the
   CSV (`Delta.NearMiss`) say a glancing blow counts as a near miss for the mood. Repro: two rocks 1 s apart
   (`NavRock medium 0 0 5` then `NavRock small 0 0 6`): the second logs "Glancing blow", `near` on the HUD line stays 0.
5. The felt kick is always aft. `AsteroidFieldComponent.cpp:567-578` uses the rock's travel relative to the ship (the
   ship does 40 to 200 m/s, rocks at most 14), so a side, roof or belly hit kicks loose bodies aft, not away from the
   side (F4.3). The yaw and roll jolt does go away from the side. Repro: `NavRock medium 4 0 5` (starboard hit): crates
   slide aft on both screens, not to port.
6. First draw checks the disk once per rock. `AsteroidFieldActor.cpp:233-251` calls `LoadMeshIfPresent` (up to 3 tries)
   and the material loader for each of about 380 instances, and `Rebuild` runs again on every layout change (each
   `NavRock` changes the key). While the meshes and `MI_Palette_Rock` are not imported each call is a package-exists
   check: about 1,500 in one frame. Repro: `NavFieldNow` with `stat unit`, or spam `NavRock`. Fix: resolve each
   variant and material once per `Rebuild`.
7. Packaged builds with art missing: the fallback sphere and cube are `/Engine/BasicShapes/Sphere` and `Cube` soft
   paths (`AsteroidFieldActor.cpp:91-92`), not in `DirectoriesToAlwaysCook`; if they are not cooked the rocks are
   invisible while still hitting. (`PaperCup.cpp` uses the same pattern.) Add the three `SM_Asteroid_*` meshes (once
   made) and `/Engine/BasicShapes` to the cook list, and check a packaged build.
8. Late joiner may replay the field-entry event. `AsteroidFieldComponent.cpp:105` seeds `ShownState` in `BeginPlay`, but
   if `OnRep_NetState` runs first (line 761) the join fires `OnFieldStateChanged(Active)` mid-field (the F4c PA line
   would replay). Unconfirmed by reading; check in the late-join test.
9. A host hitch longer than 0.25 s makes the contact time wrong. `AsteroidFieldComponent.cpp:408-415` replaces a long
   step by 1/30 s but keeps the old pose, so the hit is still found but its `TimeAfterBase` and sound are up to a
   fraction of a second off the drawn rock. Rare; ignore unless the 200 ms test shows it.
10. Small things: scenery rocks (r up to 40 m at 140 m) can reach inside the lane edge, so a ship at the wall flies
    through one (cosmetic); a small hit shields the Heavy rock that follows within 1.5 s (the window is shared by all
    sizes); the actor is not tagged `ShipExterior_Near` as F4.2 says (right: it places itself, tagging would move it twice);
    `NavField` and the other debug commands work for any client in non-Shipping builds like the other Nav* commands.

**Checked and fine (by reading):** clients cannot create rocks (all debug paths run on the server and are compiled out
of Shipping; the draw actor is local with `bReplicates` false); generation is one pure function of replicated bit-exact
values and seeded streams, spec serial and wake serial are checked before a client generates, a client that gets the wake
first waits for the spec; a rock is spent once (flag set before the hit is resolved) and the sweep is continuous, so no
tunnelling at 200 m/s and no double hit on the same rock; the hit list holds 16 and extra hits still damage; mission
restart, leaving Flight and a new wake all clear the rocks, the hit list and the counters; `LastDamageTime` resets on
MissionStart; the enum values are appended at the end of both impulse enums and the passenger mirror matches; every
file-local name is in a uniquely named namespace (`TTMAsteroidTypesLocal`, `TTMAsteroidFieldLocal`,
`TTMAsteroidActorLocal`), the namespace `AsteroidField` shares a name with two members but is only used outside those
classes; every Shipping guard is in place; cook paths for sounds, materials, meshes and FX are in
`DirectoriesToAlwaysCook`; missing art, sounds and Niagara systems are skipped quietly; with the field off the only change
in the Cruise path is one component lookup per step, so 45 s and 120 s are unchanged (to be confirmed by the first test
line below). Thrill farming: one field a mission, 3 near misses cost -3 (mood) and the bonus is +5 only with no damaging
hit, so a crew can earn it by skimming drifters but not repeat it within a mission.

**Solo (host only, `Lvl_CargoRun`, then `Lvl_PassengerRun`):**
- [ ] `NavField off`: cargo Cruise 45 s, passenger 120 s, no `[Field]` lines except mission start (regression).
- [ ] `NavField on`: cargo `[Nav] Cruise with an asteroid field: AUTO leg 45 s -> 90 s`, `[Field] Planned` at the Cruise
  start, `[Field] Wake` about 2 s later (spawn point 200 m into the leg), 6 crossers (solo), `Field approach/entry/core/exit`
  on the HUD line, `Passed` 300 m after the field end; passenger stays 120 s.
- [ ] `NavFieldShow on`: the capsule, rock spheres and lines; a red line is a rock on a collision course.
- [ ] `NavRock large 0 0 4` at cruise: a Heavy Nose hit, the Nose zone Holed, windshield shatters, loose things slide aft,
  the ship yaws and rolls a little and AUTO corrects it. At 40 m/s (AUTO off, throttle 0): Light. `NavRock small 4 0`: a
  light side hit; `NavRock small 9 0`: a near miss, a whoosh, cups slide, no damage.
- [ ] With full throttle (200 m/s) `NavRock small 0 0 5` and `NavRock medium 0 0 5`: check the severity against finding 1.
- [ ] Two rocks within 1 s (`NavRock medium 0 0 5`, `NavRock small 0 0 6`): the second is a glancing blow, no damage.
- [ ] `NavField on seed 42`, AUTO, three runs: the same rock indexes, zones and order each run; write down the hit counts.
- [ ] Soak: 20 AUTO fields with random seeds (`NavFieldStatus server` after each): about 4 hits a field (3 solo), Heavy
  about 0.5; send the zone histogram and the average to economy-designer. If it is well under, see finding 3.
- [ ] Pilot test: fly the field by eye with `NavFieldShow on`, then sidestep right after the wake (finding 2): how many
  hits? Then fly it normally.
- [ ] `NavFieldGod on`: hits kick and are logged, the hull never changes, `LastDamageTime` still gives glancing blows.
- [ ] Passenger run: a hit throws unbelted seated passengers; a near miss makes standing ones stumble and never throws
  anyone.

**2 players (host + client):**
- [ ] The client is the pilot, `NavField on seed 42`, AUTO off, `Net PktLag=100`: both screens show the rocks at the same
  place passing the windshield; a hit on the server shows the rock touching the hull on the client (not metres off); a
  small rock is gone on both; a medium one bounces away on both.
- [ ] `NavFieldStatus` on the client and `NavFieldStatus server` agree on seed, wake time, hit list and counters.
- [ ] The camera jolt and the loose-body kick land on both screens; the sound plays once per screen about 0.1 s after the
  server's log line; no sound for a hit that happened before the client joined.
- [ ] The client leaves the pilot seat mid-field: the ship carries on (AUTO), hits go on; the host presses AUTO again.
- [ ] Crosser count: with the client connected at the wake there are 8 crossers; start the same run solo: 6.

**With lag (200 ms, 5 % loss, `Net PktLag=200 PktLoss=5`):**
- [ ] Hits and near misses: the hit rock is hidden or bouncing on the client within about 0.3 s of the server's log; a
  dropped near-miss multicast only loses its whoosh, never a rock or a hit; the hit list still ends identical.
- [ ] Spam `NavRock small 0 0 3` ten times: the list and counters match, nothing flickers, no frame hitch above about 30 ms
  at the first draw (finding 6).

**Late join:**
- [ ] Join in the middle of the core: same rocks, spent ones gone, no sounds, no PA replay (finding 8), the HUD line
  matches the host's within a second.
- [ ] Join between the wake and the field start and between the field end and `Passed`: same.

**Try to break it:**
- [ ] `MissionStart` mid-field, `MissionJump Arrival` mid-field, `MissionJump Boarding` from Cruise: rocks vanish on both
  screens, counters zero, the next run's field is new, no stale hit on the next mission's rocks.
- [ ] Disconnect the client right after a hit and mid-field; rejoin: same state, no stuck sounds.
- [ ] `NavFieldNow` twice in a row, and again inside the field: a new field each time, no rock left over, the draw actor
  does not double.
- [ ] Throw cargo and cups at the hull while rocks hit: nothing falls out of the world or tunnels; the kick does not push a
  stuck body further into the hull (`[Ship] KickAllLoose: ... stuck` line).
- [ ] 16 or more contacts in one field (`NavRock` from a hold at 40 m/s, many times): the list stops at 16, extra hits
  still damage, no crash.
- [ ] Hit the same zone four times in a row (Light, Light, Heavy, Light): Dented, Holed, Holed, Holed; the board and the bill
  follow; a fire may start in a cabin or the engine bay (the log shows the roll).
- [ ] Run out of fuel inside the field: the ship coasts, rocks still hit, no crash.
- [ ] Pause the host (breakpoint or `Sleep`) for 1 s mid-field and resume (finding 9): no crash, no double hit.
- [ ] Packaged build (development): the field draws (spheres or real meshes), hits damage, no console commands in
  Shipping (finding 7).

## F4c status and playtest checklist (reviewer-qa, 16 Dec 2026)

Status: **F4c (radar scope, RANGE knob, threat bar, klaxon, PA line, field moods, junk on the glass, hazard pay, late
arrival fee) and the HUD rework (Next step line, bigger prompts, PA subtitle) are written and reviewed by reading only.
Nothing was compiled or run.** Mechanics are in `Docs/Mechanics.md` ("Radar scope, threat bar..." and "HUD rework").
Before testing: close the editor and do a full Editor build (new `RenderCore` dependency in `ToTheMoon.Build.cs`, new
classes, header edits in `FlightDeckConsole.h`, `PayoutTypes.h`, `PassengerTypes.h`, `ToTheMoonHUD.h`,
`ToTheMoonPlayerController.h`). The scope mesh, `M_RadarScope`, threat bar and lens meshes, knob meshes and the radar and
rock sounds are not imported: expect a blank scope and silent lamps until they are; the HUD, moods, pay and fee work
without them.

**Findings from the review (not fixed; most severe first):**
1. Missing assets are looked up on disk every frame. `RadarScopeComponent.cpp:392` calls `EnsureAudio` every tick;
   while `SFX_RockKlaxon` or `SFX_ScopeStatic` is not imported, `ScopeLoadIfPresent` (`:41-58`) runs
   `FPackageName::DoesPackageExist` for each, every frame, on every machine (two disk checks a frame per console). Repro:
   PIE without the sounds, `stat unit` in Flight; or put a log in the helper. Fix: remember a miss and retry every few
   seconds (or once per mission). The same helper is used for the ping and caution sounds and in the field's
   `PlayCosmeticSound` (`AsteroidFieldComponent.cpp:1303-1321`): the first use also does a synchronous load in the middle
   of a field (a hitch at the first rock); preload at Wake or at the scope's BeginPlay.
2. The ping can play several times a turn. `RadarScopeComponent.cpp:381-396`: `bTurnWrapped` compares the sweep turn
   with `LastSweepPos`, which only moves in `PaintSweep` (30 Hz). Every frame between the wrap and the next paint sees a
   wrap again, so at 60 fps the ping plays about twice, at 144 fps up to four or five times, on top of each other.
   Repro: PIE at 120+ fps in Flight with the ping imported, listen at the scope. Fix: keep a separate
   `LastPingTurn` and ping when `FloorToDouble(SweepPos)` changes from it.
3. A bracket tag in a notice is drawn as a key cap. `ToTheMoonHUD.cpp:45-71` (`HudParseSegments`) turns every
   "[...]" of 1-24 characters into a yellow cap, and `DrawNotice` (`:434-452`) sends notices through it. Notices start
   with tags like "[Ship]", "[Cargo]", "[Mission]". Repro: press the Ready button in the wrong phase: the "[Mission]" tag
   shows as a key cap. Fix: parse caps only for the prompt, the Next step line and the pilot panel, not notices.
4. Next step says "AUTO is flying" with nobody flying. `ToTheMoonHUD.cpp:674-677`: with no pilot the line is "Fly: sit in
   the pilot seat ... AUTO is flying" whatever `bAuto` is. Repro: in Cruise, sit in the seat, press AUTO off, stand up
   (the ship drifts), read the line on the other player's screen. Also `:665-668` spells "W/S pitch, A/D bank,
   Shift/Ctrl throttle" and "Stay in the lane" as fixed text (same text as the pilot panel `PilotSeat.cpp:1129`, so a
   rebind would have to change both).
5. The crate count can never complete. `ToTheMoonHUD.cpp:593-613`: "Load all crates (3/4)" counts `bAboard` entries; a
   crate destroyed or lost before launch keeps the count under the total. The line still names the READY button, so a
   player is not stuck, but "all crates" is wrong when a crate is gone. Repro: `Lvl_CargoRun`, push one crate out of
   the world in Boarding, load the rest, read the line.
6. Hazard pay is set when the field is Planned, not when it is flown. `PayoutComponent.cpp:573-576`. A run that leaves
   Flight before the wake (a debug jump, a restart that keeps the mission) still pays 150 and arms the late fee watch. In a
   normal run the field is always flown (the leg cannot end before it), so this only shows in tests. `bFieldLegThisRun`
   also stays true into a second Cruise leg of the same mission (none exists today), where the fee check would then run on
   a leg without a field.
7. Stale comments: `PassengerTypes.h` (`MoodNearMiss`) and `PassengerManifestComponent.cpp:287` say glancing blows give
   no mood. The field counts them as near misses (`AsteroidFieldComponent.cpp:618`, the CSV and Economy.md agree), so the
   code is right and the comments are wrong.
8. Smaller: the knob prompt hard-codes "900 m" / "300 m" (`RadarRangeKnob.cpp`), which is wrong with a dented antenna
   (half range) or a changed `NearRangeFactor`; a client that joins after the knob was turned clicks once at join; the
   scope redraws its target at 30 Hz in every Flight (lane walls scroll) on every machine, even when nobody is near the
   console (skip it unless `Deck.Screen->WasRecentlyRendered()`); `GetNearestThreat` builds a rock list every frame.
   Next step says "Docking: AUTO brings her in" and "press [E] on the AUTO button" without checking whether the pilot can
   toggle AUTO (`CanToggleAutopilot`) or docks by hand.

**Checked and fine (by reading):**
- Late arrival fee: charged once (`bLateArrivalCharged`, reset only at mission start), only after `bFieldLegThisRun`,
  never with the field off (the flag is set only by a Planned or Active field), timer cleared at mission start, on end of
  play and when the leg ends. AUTO through a field: a hit takes AUTO off the rail, but off the rail it flies to the same
  cruise speed (120 m/s, 4 s response); a heavy hit costs 8 m/s, about 0.3 s of distance, so even 5 hits are under 2 s
  against a grace of 20 s plus 5 s a hit. The leg still ends on the distance, so the lateral recovery cannot make it
  later. Crawling (40 m/s) is late, as designed. Server only; the ledger replicates.
- Hazard pay: part of `GrossPay` and `BestPay` (so of the EXEMPLARY ratio), 0 without a field, built fresh from a new
  `FRunSummary` each time (no double pay on a rebuild), shown above "Contract pay".
- Moods: only passengers aboard, not left behind and not removed; per-field cap held twice (the field stops broadcasting
  after 3, the manifest counts 3 and resets when a field goes Active and at mission start); glancing blows count as
  near misses, the damaging hit is -2 and the thrill ride needs no damaging hit; the bark comes from one seated passenger;
  the field's events are server only, the manifest and payout handlers check authority.
- Klaxon and lamps: threats come from the render-state rocks only while the field is Active in Flight, so the klaxon
  stops when the field ends, on leaving Flight, on mission restart, when the rock is hit and with a broken antenna
  (no threat is returned), and `EndPlay` stops both audio components. It only repeats if the wave has Looping ticked.
- Range knob: Use runs on the server through the controller's reach and hold checks, the state is replicated with a turn
  counter, the host clicks from `OnUseCompleted` and clients from the OnRep.
- PA: every machine announces from the replicated Active state; a late joiner more than 3 s after the wake takes the state
  silently (`AsteroidFieldComponent.cpp:837-849`, which also fixes the 4a/4b finding 8); the same line twice in 3 s is
  ignored, and it does not repeat inside one field.
- Render target: created once (UPROPERTY, outer is the component), the MID only when the screen mesh changes, so no leak;
  it is skipped on a dedicated server and when no scope mesh or material exists.
- Next step: built from replicated state only (manifests, checklist, receipt, refuel state, nav render state); the
  READY button text matches the button's phase rule; the depart text matches the launch key rule in Refuel.
- Unity build: all new file-local helpers are in uniquely named namespaces (`TTMHudDrawLocal`, `TTMRadarScopeLocal`,
  `TTMRangeKnobLocal`). Cook: sounds under `/Game/Audio`, materials, meshes under `/Game/Art/FirstPlayable`, the textures
  are hard references of `M_RadarScope`, and `/Engine/BasicShapes` is now in the list.

**Solo (host only):**
- [ ] First look: start a cargo run, read the Next step line at every phase from Boarding to Payout. Do exactly and only
  what it says. It must get you from loading the crates to the READY button, pre-flight, the key, flying, unloading,
  refuelling, departing and the statement without guessing. Then `NextStep off` and `NextStep on`.
- [ ] Stand at the back of the hold: the READY button is on the starboard wall by the engine bay and the line says so.
- [ ] `NavField on`, AUTO, sit at the console: the PA chime, the "scenic asteroid area" subtitle for 8 s, once. Scope: the
  lane walls, blips painted as the sweep passes, brackets on the incoming rocks, the ROCK lamp, then COLLISION with the
  klaxon, the arrow on the side the rock comes from, the klaxon stops when the rock hits or passes.
- [ ] `NavScopeTest on`: the arrow is at the top and the dot at the upper left; ahead is up the screen, a rock to the
  right of the ship (`NavRock small 4 0 6`) is right of the mark.
- [ ] Range knob: turn it FAR to NEAR (click, pointer turns, prompt flips, blips spread out three times more). Turn it again.
- [ ] Antenna: `ShipDamage Antenna Dented`: half range, some blips missing, light static, warnings still come.
  `ShipDamage Antenna Broken`: ghosts, full static, no brackets, the bar dark, no klaxon even for a rock on the nose.
  Break it while the klaxon is sounding: it stops at once.
- [ ] Hazard pay: a run with a field shows "Asteroid zone hazard pay 150" above Contract pay; a run with `NavField off` does not.
  Check the net and the rating against Economy.md (best possible net is 2,650 on a clean field run).
- [ ] Late arrival fee: field run on AUTO with several hits: no fee. Field run flown by hand at 40 m/s (throttle down):
  the fee line appears once, 150, "Late arrival: more than 20 s behind the AUTO schedule", before the Cruise ends.
- [ ] `NavJunk tray` / `tape` / `foil`: the windshield shows the piece, no hull loss, no bill line; clean it from outside later.
- [ ] Passenger run: near misses "Whoa!" and -1 (three at most), a hit -2, a clean field with 3+ near misses "What a ride!" +5;
  check the mood log lines and a cargo run for no mood lines.

**2 players (host + client):**
- [ ] Both screens show the PA subtitle once, the scope sweep at the same angle, the same blips and brackets, the klaxon on
  both. The client turns the RANGE knob: it moves and clicks on the host and the client, and both scopes change scale.
- [ ] The client reads the Next step line through Boarding, Pre-flight and Cruise: same text as the host except
  "You're flying" lines that follow who sits in the seat. The pilot sees "AUTO is flying: press [E] on the AUTO button".
- [ ] The client takes the pilot seat, AUTO off, then both leave the seat: the line must not say "AUTO is flying" (finding 4).
- [ ] Hazard pay and the late fee show once on the host's statement and on the client's.

**With lag (200 ms, 5 % loss):**
- [ ] The klaxon starts within about a second of the host's, the lamps follow the klaxon, the ping does not stutter, the knob
  click plays once per turn on the client, the sweep angle matches within a few degrees.
- [ ] Spam the knob from both machines: the final setting is the same on both, the click count matches the turns.

**Late join:**
- [ ] Join in the middle of the field: no PA chime, no subtitle, the scope shows the field within a sweep, the Next step line
  matches. Join within 3 s of the wake: the PA may play (accepted). Join with the knob on NEAR: the scope is on NEAR.
- [ ] Join during Boarding with half the crates loaded: the count matches the host's.

**Try to break it:**
- [ ] Klaxon never stops: let the field end while the klaxon sounds (`NavRock large 0 0 3` then hit), `MissionJump Arrival`,
  `MissionStart` mid-klaxon, leave the seat, break the antenna, quit to the menu: silence every time, also the static hiss.
- [ ] Spam `NavFieldNow` and `NavRock`: no extra pings, no stuck lamp, no hitch above about 30 ms at the first rock (finding 1).
- [ ] Turn the knob during a COLLISION: the blips jump to the new scale, no stuck bracket.
- [ ] Mood: unbelted passengers during a hit, a passenger carried through a near miss, a run where nobody is aboard yet
  (moods unchanged), a passenger left behind (no mood line).
- [ ] Money: `MissionStart` again after a late fee: no fee carried over; two field runs in a row: hazard pay once each.
  Fly one run with the field on, restart the mission mid-Cruise with the field off (`NavField off`): no hazard pay, no fee.
- [ ] Throw cargo and cups at the console and the knob during a field; stand on the console: nothing falls out, the knob
  still turns with Use from the pilot seat.
- [ ] Shipping or packaged build: the Next step line, prompts and PA subtitle show, no debug lines, `NavScopeTest` and
  `NavJunk` do nothing; missing sounds and meshes cause no log spam (finding 1).
- [ ] Small PIE window and a 4K window: the Next step panel wraps and stays on screen, no panel overlaps the crosshair prompt.

## F4 test calls (main session, 16 Dec 2026)
- **Hit rate stays as built.** The 2-player test measured about 2.0 damaging hits per field on AUTO (0.6 heavy) plus 0.4 glancing, over 5 seeds. The spec expected about 3.5. We keep the density, so AUTO is gentler for the first playable. Economy-designer recalibrates the sims to the measured rate. Retune after Jake's playtest if fields feel too safe.
- **The clean cargo run pays NET 2,850 EXEMPLARY** with the field off, matching Economy.md. The 2,300 quoted after F3 was from a run with fees and is not the reference.
- **Rocks on the client are drawn up to about 100 ms behind at 100 ms lag** (mean gap 1.6 m, p95 4.8 m). This is accepted, because the server decides every hit.
- **Fixes before the F4 merge:**
  - rock shatter FX never activated (spawn path)
  - auto-start ran before PIE clients logged in (solo timer)
  - the crew-aboard hint before the launch key
  - the bags hint during passenger Boarding
  - the pilot-seat wording mismatch
  - NavRock aim at speeds other than 120 m/s
- **Hazard pay drops from 150 to 100 per field leg** (economy-designer recalibration to the measured hit rate; see Economy.md "Recalibrated to the measured field"). The `FPayoutTuning::AsteroidHazardPay` default changes after the round 2 editor test, so it does not collide with that build.
- **Rock shatter chunks keep only the outward part of the rock's velocity**, so chunks never fly into the cabin on head-on hits (main session ruling for the NS_RockShatter setup).
- **Round 2 test (17 Dec):** auto-start, the crew-outside hint, the pilot text, the bags hint, the seated HUD, the prompts, the scope snow and the regression all pass. The shatter plays and cleans up.
  - Open items: chunks sometimes spawn inside the cabin (a spawn-pose timing bug), NavRock aim under turning, rocks still too bright (swatches go to 71675B / 3B332C), and space reads brown through the glass.
  - Main session rulings:
    - The glass body goes to opacity 0.0.
    - The starfield background goes to Deep Space #14172E, not black.
    - The fresh-blip core stays at 0.2, with a few cores at G 186-201 accepted.
    - AsteroidHazardPay is now 100 in C++.

## F4 fix round playtest checklist (reviewer-qa, 17 Dec 2026)

**Solo:**
- [ ] Press Play in the cargo and passenger levels: a run starts about 1 s after the pawn spawns, with the solo timer (Boarding shows 3:45 on the cargo default). A level with no Ready button starts nothing and the Next step line says so.
- [ ] Hold E on READY with all crates aboard (1 s bar), then with one crate outside (amber prompt "N/M crates aboard...", 3 s bar, buzzer). Roll a crate in mid-hold: the bar does not jump. After the Ready, the [Cargo] notice names the forfeited crate and the fee.
- [ ] Sit in the pilot seat: the key lines show for 12 s, then only "[Space]: leave the seat". Toggle AUTO: keys come back for 6 s. The "Leave the pilot seat" prompt never covers the ROCK lamp.
- [ ] `NavRock small 4 0 5`, `NavRock medium 0 0 5`: the shatter chunks start outside the hull on the side the rock touched, not inside the cabin; both sizes at 120 m/s and at 60 m/s.
- [ ] Scope: a bright blip is never dimmed by a dim one drawn over it; brackets stay visible on top of a blip.

**2 players:**
- [ ] Host and client both see the same Boarding timer. Client joins at once after Play: the timer is 3:00 on both. Join late (more than 3:00 into Boarding): see the finding about the instant late fee.
- [ ] Client leaves during Boarding before anything is loaded: the host's timer grows to x1.25 with the elapsed time kept. After the first crate is in the hold, leave and rejoin: the timer does not change.
- [ ] Both see the READY buzzer, the amber prompt and the same hold length; the second player pressing while the first holds uses the first press's hold.
- [ ] Hits: both see the shatter at the same spot of the hull. Hazard pay shows once (100) on both statements.

**With lag (200 ms, 5 % loss):**
- [ ] Contact effects: the shatter still starts outside the hull and within about 0.4 s of the sound; no chunk in the cabin. The READY hold still completes once; the bar does not run past the server's hold by more than the margin.
- [ ] `NavRock` steering at lag: the debug rock path is the same on the client within 2 m (it is steered every step for 1.5 s, so the client sees many small direction changes).

**Late join:**
- [ ] Join during Boarding with crates already loaded: the timer is not touched. Join in the middle of a field: the replicated debug rocks and the scope match the host.

**Try to break it:**
- [ ] Join and leave the client six times in the first 30 s of Boarding: no stuck timer, the log shows one "Crew size changed" line per change, only one late fee at most.
- [ ] Disconnect the client in the same second the Boarding timer would run out, and the host's last crate goes in at the same moment: one late fee at most, no crash, Next step line right.
- [ ] Disconnect the host's partner during the pre-flight signing, the launch, the cruise: no timer changes in those phases (only Boarding rescales).
- [ ] Type `MissionStart` while the auto-start poll is waiting (first second): one mission, not two.
- [ ] Throw crates at the READY button during the hold; hold READY then leave the game from the other player: the buzzer stops, the latched hold clears.
- [ ] Wake the field with 2 players, disconnect one before the wake: 6 crossers instead of 8 (expected).
- [ ] Shipping or packaged build: the Next step line never tells the player to type a command (finding 3 in the review).

## F5 spec: inside repairs (game-designer, 17 Dec 2026)

**Fantasy:** "Somebody hold this!" A rock clangs off the hull, a board lamp blinks red, the cabin starts to whistle and the
cups slide toward the hole. One crew member slaps a patch plate over it, the other drags the welder across on its
too-short cable, sparks fly in both their faces, and the whistle stops. Meanwhile the engine bay is on fire and the
extinguisher is pushing its owner backwards down the aisle.

**Status (17 Dec 2026): F5a, F5b, F5c and F5d are built in C++ (DebugGame), reviewed by reading only; F5e art and F5f
placing and the 2-player test are not done. Stage table: F5a built, F5b built, F5c built, F5d built (rail collision
desync open), F5e not started, F5f not started.** The text below is the original spec. Numbers are PLACEHOLDERS for playtest; money is economy-designer's (F5.20). Owners:
gameplay-coder (tools, Use routing, the jobs, repair state, moods, HUD, PA, debug), physics-netcode (the tool props'
seat-and-pin and cable, the air leak pull on props and players, plugging and loss through a hole, extinguisher recoil and
foam push, the popped rail letting a crate go). Every design call here was made by Claude while Jake was away
**[Claude, 17 Dec 2026]**; change any of them. Read with: "F3 API", the F3 test calls ("Fire and repair are separate
jobs"), `Docs/EVA_Plan.md` (F6 rivets what F5 patches), `Docs/Economy.md` "Ship damage".

### F5.1 What F5 fixes, and the two-step rule

| Damage | Inside job (F5) | Zone after | Outside job (F6) | Zone after |
| --- | --- | --- | --- | --- |
| Cabin port or starboard, hold, nose: Holed | Weld a patch plate (F5.4) | Patched | Rivet a hull plate | Fixed |
| Same | Duct tape (F5.5) | still Holed, **taped** (no leak, 60 s) | Refused (still Holed) | - |
| Engine bay: Holed | Junction box: wrench or smack (F5.6) | Patched | Rivet a hull plate | Fixed |
| Cabin or engine bay on fire | Extinguisher (F5.8) | fire out, state unchanged | - | - |
| Hold: popped tie-down rail (new flag) | Wrench, three bolts (F5.7) | rail back, state unchanged | - | - |
| Any zone Dented; thrusters or antenna Broken; nose junk | Nothing inside | - | Mallet, pry bar, dish, scraper | Fixed / clear |

Rules:
1. **Inside repairs only ever take Holed to Patched.** They never make a zone Fixed and never touch dents (dents are F6's
   mallet job, Economy decision 2). This keeps the inside-outside two-step of section 3 and gives the spacewalker work.
2. **Fire first** (F3 call): every patch job (plate, tape, fuse, smack) refuses a zone that is burning: "Too hot! Put the
   fire out first."
3. **The yard has it after the clamps.** Once the bill is frozen (Docked in Arrival or later), every F5 job refuses: "The
   yard has it now (the bill's already sent)". Leaks and drafts stop too (the depot berth is pressurised). The
   extinguisher still sprays (harmless fun); the depot crew has already put the fires out (F3).
4. **A new hit on a zone resets that zone's job:** weld progress and the fuse step go to zero, any plate on it is knocked
   off (held or not), any tape on it peels.

### F5.2 The tools, and where they live

(17 Dec 2026, layout pass: the locker moves to the cabin's starboard wall, mid-cabin, with the same 8 m rule; the AFT
extinguisher goes by the rear door in the hold, the FORE one on the cockpit bulkhead by the cockpit door.
`Docs/ShipLayout_Plan.md` sections 1 and 8. The world positions below are the old 12 m tube's.)

**Repair locker** (one): an open wall rack with a 60s painted shadow board (an empty outline shows what is out), mid-ship
on the starboard wall (editor-operator: bay y -900 if it is free, else the nearest free bay; rule: every hole point within
8 m in a straight line of the welder's outlet, and every hole point within 1.5 m of a floor spot a player can stand on).
Header "REPAIR KIT", stencil "PROPERTY OF GOPHER SPACELINES. TOOLS ARE COUNTED. (BY GIBBY.)". It holds a rack of 3 patch
plates, the welder on a hook beside its SHIP POWER outlet and cable reel, the duct tape on a peg, the wrench on a peg.

**Extinguishers** (two, on wall brackets): AFT on the starboard wall near the engine bay (about y -480) and FORE on the
port wall at the flight deck door (about y -1350). Fires start at both ends of the ship, so each end has one, and a crew
of four can fight two fires.

| Tool | Mass and size | In the hand | Uses | Home |
| --- | --- | --- | --- | --- |
| Patch plate | 4 kg, 60 x 60 x 1.2 cm (matches the plate baked into `_Patched`) | Lifted, face out where you look | Used up by a weld | Locker rack, 3 |
| Welder ("Spark-O-Matic Jr.") | 3 kg, 45 cm torch, **9 m cable** | Lifted, tip along your view | Unlimited | Locker hook |
| Duct tape ("Gibby-Grip") | 0.5 kg, roll r 7 cm | Lifted | **4 tapings** a roll | Locker peg |
| Wrench | 1 kg, 35 cm, chunky | Lifted | Unlimited | Locker peg (F6's tool board has a second one) |
| Extinguisher | 6 kg, 50 cm tall | Lifted, nozzle along your view | **12 s** of foam | Two brackets |

**Carrying:** tools are ordinary grabbable physics props (`UGrabbableComponent`, the existing grab, drop and throw). A tool
on its hook or bracket is locked until someone grabs it, and the grab unlocks it into their hands (the nozzle's holster
rule). One thing in your hands at a time. A loose tool is a loose body: it slides in a bank, is kicked by rocks and is
pulled by a leak. A player who drops out or is unpossessed lets go of what they hold (existing). **Should:** a tool let go
within 30 cm of its own hook snaps back onto it.

**Reset:** MissionStart puts every tool back on its hook, refills the plates (3), the tape (4) and the extinguishers
(12 s), and replaces lost tools.

**Handoff to F6:** one base class `ARepairTool` (tool kind, home hook, lost-overboard value, reset). F6's outside tools
and lanyards extend it; the wrench is the same class inside and out, so "who has the wrench?" is a real shout.

### F5.3 Use with a tool in your hands

- **Use (E) with a tool in hand works on the thing under the crosshair if it takes that tool**, and the prompt names the
  job ("[E] Weld (hold)"). Each damage zone actor gets a Use box round its hole point (the F3 art brief already asks for
  it); the engine bay's box covers the junction box; the hold's popped rail is its own target.
- **The extinguisher needs no target:** with it in hand, Use always sprays where you look.
- **Wrong tool:** the target still shows, with what it needs ("Needs the wrench", "Hold a patch plate over the hole
  first", "Needs the welder").
- **The welder with no seated plate in front of it** makes a harmless shower of sparks (fun, nothing happens).
- For gameplay-coder: `IUseInteractable::GetUsePromptFor` already reads what the user holds (the cup); the held
  extinguisher can be its own Use target, like the Use redirect on the seated nozzle. Your call how.

### F5.4 Patch a hole: plate plus welder (the two-person job, Must)

1. **Fetch a plate** from the rack and carry it to the hole. It is held face out, where you look.
2. **Seat it:** bring the held plate's centre within **40 cm** of the hole point, facing the wall within **30 degrees**: it
   clunks flat onto the hole (the fuel nozzle's snap). The leak stops at once; the hiss turns into a thin whistle round the
   edge.
3. **Weld it:** a crew member with the welder looks at the seated plate within **1.5 m** and holds Use (continuous). A
   bead creeps round the plate's edge (12 lumps, one every 8 %). At 100 % the plate prop goes, the wall swaps to
   `_Patched` (the same plate, baked in, so the swap is invisible), and the server calls
   `SetZoneState(Zone, Patched, "Weld")`. A big clank.

**Held square or stuck:**
- **Held square:** someone keeps their grab on the seated plate. Weld time **10 s**. The server pins the plate to the hole;
  the holder's hold spring is off while it is seated, so nothing fights. The holder must stay within reach (the existing
  150 cm slip rule); slipping off makes it stuck.
- **Stuck:** nobody holds it, and its "Magna-Corner" magnets keep it on the wall, crooked (4-12 degrees). Weld time
  **20 s** (a crooked edge needs a longer bead). A stuck plate **pops off** on any felt kick (a rock hit or glancing blow,
  a hard-manoeuvre kick, a lane wall bump; not a near miss) unless the weld is at **50 % or more** ("tacked"). It clangs to
  the floor, the leak restarts, and the draft may suck it straight back on (F5.9).
- **So:** two players 10 s; solo: seat it, let go, grab the welder, weld 20 s. A third player cannot speed it up: **one
  welder per ship** (a second welder is a milestone 5 upgrade).
- **Progress stays on the zone** when welding stops (let go, cable yank, plate popped off) and carries on when anyone
  welds again. A hit on that zone resets it (F5.1 rule 4).
- **The cable:** 9 m (`UHoseTetherComponent` from the outlet, the hose rule). Walk past the end and the welder is yanked
  out of your hands and swings back toward the locker. Every hole is within 8 m, so it reaches, just.
- **Arc glare (Should):** anyone looking at the arc from within 3 m gets a white bloom that fades over 1 s (local,
  cosmetic). The holder always does. Stencil on the welder: "EYE PROTECTION RECOMMENDED. NOT INCLUDED."
- **Plates:** 3 on the rack. **Should:** when a welded patch pops (F3: a Light hit on Patched goes to Holed), the plate
  clangs off the wall onto the floor and can be used again ("WARRANTY VOID IF HIT").
- **Refusals:** zone burning (the plate will not seat: "Too hot!"); zone not Holed; the hole plugged by luggage or a person
  ("Something's in the way"). A plate seats over tape (the tape goes when the weld completes). The engine bay has no plate
  job: its "hole" is the junction box.

### F5.5 Duct tape (the quick, weak patch, Must)

- **Hold Use 3 s** on a Holed hole (cabins, hold, nose) with the roll in hand: five strips criss-cross it
  (`SM_Zone_WallPanel_Taped`). One use of the roll's 4.
- **Result:** the zone stays **Holed** with a new **taped** flag: no leak, no draft, no mood drain. The bill and the hull
  dial still count a hole: **the yard does not count tape as a repair.** It cannot be riveted from outside (still Holed,
  F6's rule).
- **It does not last:** at 50 s a loose flap starts to flutter and the hiss creeps back; at **60 s** it peels off with a
  raspberry. Any hit anywhere on the ship, or any felt kick (as F5.4), peels it at once. Re-tape or weld.
- **Why it exists:** it is the crisis tool. Solo with a fire and a hole: tape the hole (3 s), fight the fire, then weld.
  Four players, two holes, one welder: tape one while the other is welded. Taping during an asteroid field is mostly
  wasted (the next rock peels it), which is a nice lesson.
- **Board:** the zone's lamp goes **steady red** (blinking red now means "leaking", F5.10). Bill line: "Cabin, port: hole
  (taped over) 450".

### F5.6 The junction box (engine bay, Must)

A Holed engine bay shows the box door open, the fuse popped, sparks and smoke (F3). Two ways to reset it:
- **Wrench (sure):** with the wrench, hold Use 3 s on the fuse ("Reseat the fuse"): it clicks home and the sparks stop.
  Then Use on the door (instant, any hands, "Shut the box"): it slams. **Patched.**
- **Smack it (quick, "works half the time"):** Use with empty hands or any tool except the wrench on the box body ("Smack
  it", the box's label says DO NOT SMACK). Instant. **50 %:** the fuse jumps home and the door bangs shut: **Patched.**
  **50 %: ZAP:** you are shoved back about 2 m (a 300 cm/s push), drop what you hold, a blue flash, your antennae stand on
  end for 3 s; you cannot smack again for 3 s (anyone else can: "you try!"). The server rolls it from the mission's random
  stream; nothing is predicted.
- **Burning:** both refused. **Dented** box: smacking does nothing ("It's fine. Probably.").
- **Should, the sparks relight it:** a fire put out while the box is still Holed comes back after **30 s** unless the box is
  reset first. One sprays, one resets.
- Money: engine bay Holed 550 becomes Patched 225 (F3 prices); F6 rivets it to Fixed.

### F5.7 The tie-down rail (hold, cargo level, Must)

F3 shows a popped tie-down (`bUsePoppedTieDown`, off by default). F5 makes it real.
- **It pops** on the first hit that leaves the hold Dented or Holed: a new flag `bRailPopped`, separate from the zone
  state. One tie-down point pops (L1 in the cargo level, set on the hold zone actor). **Should:** each further hold hit
  pops one more (L1, then R1, then L2; at most 3).
- **What it does:** a crate strapped to that point comes loose with a twang and a small hop (60 cm/s up; never thrown out
  of the ship) and is a loose crate for the rest of the flight; the point cannot be strapped until it is fixed. The popped
  plate is a bump crates catch on (F3's UCX), **but its collision only turns on for a body once that body no longer
  overlaps it** (fixes the F3 review finding of the plate appearing inside a crate).
- **Fix it:** with the wrench, hold Use 3 s on the popped rail (three bolt clunks, one a second). The floor goes flat, the
  ring turns Hi-Vis again (the F3 brief's "bolt it back" state) and the point can be strapped again (existing 1.5 s strap).
  Refused while a crate sits on it: "Move the crate off the rail".
- **Independent of the hull:** patching or riveting the hold does not fix the rail; bolting the rail does not patch the
  hole. No bill line: the cost is a loose crate denting itself in the next bank and at the docking brake.
- The passenger level has no tie-downs, so no rail.

### F5.8 Fire and the extinguisher (Must)

F3 already has: cabins and the engine bay burn; a burning zone hits a neighbour (Light) every 20 s; extra hull loss while
burning; the depot fire crew (300) at the clamps. F5 adds the extinguisher and makes fire readable.
- **Spray:** with the extinguisher in hand, hold Use (continuous). A foam jet 3 m long, 20 degree cone, from the nozzle
  along your view. **Charge 12 s**, shown by a needle on the can and the held-tool strip. Empty: "pfft" and a sad puff.
- **Putting it out:** the server counts foam seconds while the fire's base (the zone's `Fire` socket) is inside the jet
  with a clear line: **4 s for a cabin, 6 s for the engine bay**. Not sprayed, the count falls back 0.5 s every second (so
  dabbing does not work). At the target: `SetZoneOnFire(Zone, false, "Extinguisher")`, a steam puff, the F3 floor scorch.
  The flames shrink with the count, so the sprayer sees it working.
- **Recoil** (physics-netcode, predicted like F2's drift): while spraying, a push opposite the flat part of your aim,
  **150 cm/s**. Walking toward the fire still gets you there, slower; standing still slides you back down the aisle.
  **Should:** crouching halves it; a crew member standing within 80 cm behind you halves it too (a brace, and a conga
  line).
- **Spread you can see (Should):** the flames grow through three sizes over each 20 s spread clock and the board lamp
  blinks faster in the last 5 s (from the replicated fire start time), so "it's about to spread" is readable.
- **Foam push (Should):** loose bodies in the jet are pushed 60 cm/s away; a passenger in the jet loses 2 mood ("Hey!"), at
  most once every 10 s each; a crew member in it gets a white splat on their screen for 2 s (local).
- **Touching flames (Should):** a player walking into a fire is pushed out about 1 m ("Ow!") and drops what they hold.
  There is no health; nobody is hurt.
- **Fire and moods:** every passenger aboard loses 1 every **4 s** per burning cabin and 1 every **10 s** while the engine bay
  burns (smoke).
- **Could:** foam sprayed on the inside of the windshield leaves a smear that blocks the pilot's view for 15 s;
  unbelted passengers within 3 m of a fire step away from it.

### F5.9 The air leak (physics-netcode for the pushes, gameplay-coder for the state and moods)

**A zone leaks** while it is Holed, not taped, has no plate seated, is not plugged, and the ship is not Docked. Only the
nose, both cabins and the hold can leak (F3's list; the engine bay never does). The server decides; every machine reads it
from replicated state. F3's stubs `IsZoneLeakingAir` / `GetLeakingZones` are wired to this rule.

1. **Burst:** when a zone goes Holed (any cause), 1 s at 3x the steady pull: cups and bags whoosh toward the hole, and a
   small camera jolt (0.3) on every screen.
2. **Steady pull on loose bodies** (server, the door draft's code with one source per hole): toward the hole point, **0.15 g
   at 1 m falling to 0 at 6 m**, speed toward the hole capped at 250 cm/s. A crate (friction 0.8) does not start sliding
   from it alone; cups, bags, tools, plates and the cart do. Held bodies get the existing held share; strapped and secured
   bodies nothing. Several holes add up, capped like the door draft.
3. **At the hole** (server, when a body's centre comes within 30 cm of the hole point):
   - **Small enough to fit** (bounding radius under 20 cm: cups, the tape roll, the wrench): it goes out through the hole
     (the existing lost-overboard path: removed, its value billed, "Lost overboard: wrench").
   - **Too big** (bags, plates, the welder, the extinguisher, crates, the cart): it **plugs** the hole and is pinned
     there (the crates' replicated secured lock). The leak stops while it is there. Grab it to pull it off; it is pulled
     again as soon as you let go. A patch plate that plugs a hole is a seated, stuck plate (F5.4): weld it where it is.
     A passenger's bag plugging a hole costs its owner 5 mood once: "My suitcase is NOT a hull plate!"
4. **Players** (every machine, predicted exactly like F2's drift, in the move's quantized input acceleration): within 6 m,
   a drift toward the hole, **90 cm/s at 1 m falling to 0 at 6 m**, added to F2's drift and capped together at 120 cm/s.
   Walking beats it; standing still slides you to the hole; crouching halves it. The seated pilot is never pulled.
5. **Human cork (Should):** a player who ends up against a leaking hole (capsule within 40 cm of the hole point and not
   walking away) is **corked**: a "thwump", pinned with their back to the hole, the whistle stops. **The leak stops while
   they are there.** They can look, talk and Use, but not walk. Hold Jump 1 s to pop free (a cork "pop"). The ship docking
   or a hit on that zone pops them free too. A real tactic ("sit on it while I get the plate"), paid for with a crew
   member. A plate cannot seat on a corked hole. Passengers are never corked in F5 (Could).
6. **Passengers:** when a hole opens, standing unbelted passengers stumble toward it once (the existing Sway impulse);
   belted ones hold on. **Mood: every passenger aboard loses 1 every 10 s per leaking zone** (the sim's guess). Plugged,
   taped, corked or plated: no drain.
7. **Look and sound:** `NS_Hiss` at the hole (exists), a thin whistle when plugged or plated, a squeaky one when corked.
   **Could:** paper bits streaming toward the hole (local cosmetic); with two or more leaks, Gibby-branded paper-bag oxygen
   masks drop over the seats.
8. **Deterministic enough for co-op:** the pull field has no randomness; plugging and losing a body are server decisions
   replicated by the existing lock and removal; the player drift is predicted from the replicated leak state and the
   fixed hole points. A client learns of a new hole about a ping late, so expect one small correction at the burst.

### F5.10 Zone results: the board, the hull dial and the bill

| What the crew did | Zone after | Board lamp | Hull loss | Bill line when the clamps lock |
| --- | --- | --- | --- | --- |
| Nothing (open hole) | Holed | **Red, blinking** (leaking) | Holed | "Cabin, port: hole 450" |
| Plugged by a bag, a person or a stuck plate | Holed | Red, steady (not leaking) | Holed | Same as Holed |
| Taped | Holed, taped | Red, steady | Holed | "Cabin, port: hole (taped over) 450" |
| Welded plate | Patched | Blue | Patched | "Cabin, port: patched hole 175" |
| Junction box reset | Patched | Blue | Patched | "Engine bay: patched 225" |
| Fire put out | unchanged | The state's colour (orange blinking stops) | Fire loss gone | No fire line |
| Rail bolted back | unchanged | - | - | - |
| Later, F6 rivet | Fixed | Green | 0 | Nothing |

The bill still freezes at the clamps (F3); F5 only adds the "(taped over)" wording. **Results card, funny stats (Should):**
"Holes welded 2 | taped 1 | plugged with luggage 1 | fires out 1 | smacks 3 (1 worked) | tools lost overboard 1".

### F5.11 Failure modes and comedy

| What goes wrong | Why it happens | What it costs |
| --- | --- | --- |
| The plate gets sucked onto the hole on its own, crooked, then rattles off at the next jolt | The draft pulls loose plates; stuck plates pop on kicks under 50 % | Time; a 20 s weld instead of 10 |
| The welder is yanked out of your hand and clonks back into the locker | 9 m cable, straight line | Time |
| The extinguisher sends you backwards down the aisle into a passenger | Recoil | A "Hey!" and time |
| "DO NOT SMACK." Smack. ZAP. | 50 % | 3 s and whatever you were holding |
| The wrench goes out the hole, followed by a cup | Small things fit through | "Lost overboard: wrench" |
| A suitcase plugs the hole and its owner is outraged | Big things plug | 5 mood, and you have to pull it off to weld |
| A crew member becomes the hull | Human cork | One crew member, standing very still |
| The tape gives up with a raspberry just as everyone walks away | 60 s, or the next jolt | The leak is back |
| The fire spreads while two people argue over one extinguisher | 20 s spread clock | Another zone hit, a bigger bill |
| A welded patch pops off at the next rock and clangs across the floor | F3: a Light hit on Patched holes it | Weld it again |

**Gibby's PA** (`UShipPASubsystem`, local on every machine from replicated changes, at most one F5 line every 30 s, none in
the first 3 s after a late join):
- First leak of the run: "Folks, that whistling is just the ship saying hello to space. Please keep your hats, and
  yourselves, away from it."
- First fire of the run: "Gopher Spacelines reminds you that smoking is not permitted in the cabin. That includes the
  cabin."
- First weld of the run: "And that's a genuine Gopher Spacelines Temporary Repair. Warranty void if hit."
- A bag plugs a hole: "Our thanks to the passenger who has kindly volunteered their luggage."
- Tape peels: no PA, just the raspberry and the hiss.

**Labels and stencils:** the locker's "TOOLS ARE COUNTED. (BY GIBBY.)", the plate's "TEMPORARY PATCH / WARRANTY VOID IF
HIT" (exists in the F3 art), the welder's "EYE PROTECTION RECOMMENDED. NOT INCLUDED.", the tape's "GIBBY-GRIP: HOLDS FOR UP
TO A MINUTE OR YOUR TAPE BACK", the extinguisher's "FOR FIRES ONLY. NOT FOR FUN. (MOSTLY.)", the box's "DO NOT SMACK
(WORKS HALF THE TIME)" (exists).

### F5.12 Co-op: 1, 2, 3 and 4 players

| Crew | How it plays |
| --- | --- |
| **1** | AUTO on, then run. Fire first (it spreads), tape a leak if the fire is far, weld solo (seat, let go, weld 20 s). Smack the box if you feel lucky. Slower, never blocked. |
| **2** | One flies, one fixes; between rocks the pilot puts AUTO on and comes back to hold the plate (10 s weld). One sprays while the other resets the junction box before the sparks relight the fire. |
| **3** | Pilot plus a repair pair (holder and welder); or the third fights the fire while the pair welds. |
| **4** | Pilot, spotter, two on repairs. Two holes and one welder: one is welded, the other taped or corked. Two extinguishers, two fires. |

**Join late:** the joiner spawns in crew quarters (existing) and sees every zone, every seated plate, weld bead, tape,
corked player, popped rail and fire size from replicated state; tools are where they lie (replicated physics).
**Drop:** what the leaver held falls (existing); a plate they held on a hole becomes stuck; a weld they were doing stops,
its progress stays; a corked player who leaves unplugs the hole.

### F5.13 Controls (inside, with tools)

| Input | What it does |
| --- | --- |
| Grab (LMB / right trigger) | Take a tool off its hook or bracket, pick up a loose one, let go; pull a bag off a hole |
| Throw (RMB / left trigger) | Throw the tool in hand (existing throw) |
| Use (E), held | With a tool: its job on the target (weld, tape, fuse, bolts) or spray; empty hands: smack the junction box, shut its door |
| Crouch | Halves the leak pull and (Should) the recoil |
| Jump, held 1 s | Pop free when corked (Should) |

### F5.14 UI

- **Use prompts:** "[E] Weld (hold)", "[E] Tape over the hole (3 s)", "[E] Reseat the fuse (3 s)", "[E] Smack it (works
  half the time)", "[E] Shut the box", "[E] Bolt the rail (3 s)", "[E] Spray". Refusals and wrong-tool hints in amber
  (`GetUseWarningFor`). The weld's continuous hold shows the zone's weld percentage as the bar.
- **Held-tool strip** under the crosshair: "Extinguisher 9.5 s", "Tape 3/4", "Welder: cable 6/9 m" (amber past 8 m).
- **Next step line** in Cruise, first match wins: "Fire in the <zone>! Extinguishers: aft wall and flight deck door";
  "Hull breach, <zone>: patch plate and welder in the repair locker (starboard, mid-ship)"; "Engine bay: reset the
  junction box (wrench, or smack it)"; "Tie-down popped in the hold: bolt it back with the wrench".
- **Hull Status Board:** blinking red only while leaking, steady red for a taped or plugged hole (F5.10); (Should) faster
  orange blink in the last 5 s before a spread.
- **Results:** the "(taped over)" bill wording and (Should) the funny stats line.

### F5.15 Server / client split

| Piece | Server | Every machine |
| --- | --- | --- |
| Tools: who holds what, hooks, charge, tape uses, plate count, lost tools | Owns (grab rules as today) | Replicated props and small replicated values; gauge needle, strip |
| Plate seat, held or stuck, pops, weld progress, tape and its timer, fuse step, smack roll and zap, rail flag, foam count | Decides and replicates (new `UShipRepairComponent` on the game state, one `FShipZoneRepairNetState` per zone: plate state and actor, weld %, taped and end time, foam %, plug kind, box step, rail popped) | Bead, tape strips, flame size, rail mesh, prompts, HUD |
| Zone results | `SetZoneState(Patched)`, `SetZoneOnFire(false)` (F3 API) | F3's visuals and board read the zone state |
| Leak state | Decides (rule in F5.9) | Reads the replicated state; hiss and whistle |
| Pull on loose bodies, plugging, lost through a hole, foam push | Server physics (physics-netcode) | Replicated bodies and locks |
| Player drift to a hole, recoil | Server authoritative | Owning client predicts from replicated state (F2 drift path) |
| Corking (Should) | Decides and pins | Replicated; the owner's movement locked |
| Moods (leak, fire, foam, bag plug) | `UPassengerManifestComponent` reasons | Faces and barks, as today |
| PA lines, arc glare, foam splat, zap flash | - | Local, from replicated changes |

F3's `FShipZoneNetState` stays as it is; the bill freeze asks the repair component whether a Holed zone was taped, for the
wording. Tool use goes through the existing Use RPCs (server checks reach, sight, tool, zone state, the bill being open).

### F5.16 Debug (not in Shipping, server-run, like the Ship* commands)

- `RepairStatus [server]`: each tool (where, who holds, charge, uses), each zone's job (plate held or stuck and weld %,
  taped and seconds left, foam %, plug, box step, rail).
- `RepairGive <Plate|Welder|Tape|Wrench|Extinguisher>`: put that tool in the local player's hands.
- `RepairJob <Zone> [weld|tape|box|fire|rail]`: finish that job now, through the same server path as the real job.
- `RepairReset`: every tool home and refilled. `LeakShow [on|off]`: local debug draw of each leak's pull.
- F3's `ShipDamage` gains `Taped`, `NoTape`, `Rail`, `NoRail`.
- HUD line: `Repair | CabinPort Holed: plate held, weld 40% | Nose taped 38 s | EngineBay box: fuse out | Hold rail
  popped | Ext AFT 9.5 s FWD 12 s | tape 3/4 | plates 2/3`. Log category `LogShipRepair` (`[Repair]`).

### F5.17 Test plan (2-player PIE, listen server + 1 client; the client does every job at least once; `Net PktLag=100`)

- [ ] `ShipDamage CabinPort Holed`: both screens show the hole, the blinking red lamp, the hiss; a cup and a bag slide to
  it; the cup goes out ("Lost overboard"), the bag plugs it (lamp goes steady, whistle).
- [ ] Client holds the plate, host welds: seats on both screens, 10 s, Patched, blue lamp, the plate prop gone and the
  `_Patched` panel in its place. Swap roles: the same.
- [ ] Client solo: seat, let go (crooked), weld 20 s. At 30 %, `ShipHit Nose` (a kick): the stuck plate falls and is
  sucked back on; at 60 % another kick: it stays.
- [ ] Walk the welder past 9 m: it leaves the client's hands and swings back on both screens.
- [ ] `ShipDamage CabinPort Fire` with the hole: plate and tape refused ("Too hot!"). Client sprays 4 s: fire out, steam,
  scorch. The client slides back while spraying; walking forward still gets there; the host sees the same slide within a
  ping. Spray in bursts of 1 s on, 2 s off: the fire never goes out.
- [ ] `ShipDamage EngineBay Holed`: wrench 3 s, shut the box: Patched. Again: smack until it works; a zap drops the held
  tool and shoves the smacker on both screens; the 3 s lockout applies only to that player.
- [ ] `ShipDamage Nose Holed`, tape it: steady red, no hiss; wait 60 s: it peels; tape again and `ShipHit CabinStarboard`:
  it peels at once. Weld a plate over tape: Patched.
- [ ] Cargo level: strap a crate on L1, `ShipHit CargoHold`: the crate hops loose, the point refuses a strap; bolt it (3 s);
  strap again. Rail bolting is refused with the crate on it.
- [ ] Standing near a hole without input: the client drifts to it, no rubber-banding at 100 ms; crouched: slower; walking
  away: free. (Should) corked: the whistle stops, Jump 1 s pops free.
- [ ] Passenger run: leak and fire mood ticks in `PaxStatus`; a bag plug gives its owner -5 once; foam on a passenger -2.
- [ ] Clamps lock with one welded, one taped and one open hole and the engine bay on fire: bill lines Patched, "hole
  (taped over)", hole, plus the depot fire crew line; after the clamps every job refuses and leaks stop.
- [ ] Late join mid-weld and mid-fire: the joiner sees the bead, the tape, the flame size and the plugged bag.
- [ ] **Try to break it:** both players grab the last plate; weld from 1.6 m; throw a plate at a hole (it plugs it, which
  is allowed); spray an empty extinguisher; smack a burning box; disconnect while holding a seated plate, while welding
  and while corked; `MissionStart` mid-weld (tools home, progress gone); 16 cups at one hole; a crate dragged onto a hole
  (it plugs; nothing passes through the wall); hit the same zone during a weld (plate off, progress 0).
- [ ] With lag (200 ms, 5 % loss): the weld completes once; a seated plate never shows on the client where the server has
  none after 2 s; the drift and recoil give no corrections over 15 cm.
- [ ] Shipping build: no `Repair*` commands; missing tool meshes and sounds are skipped quietly.

### F5.18 Build stages

1. **F5a Tools and the patch** [gameplay-coder; physics-netcode for the seat-and-pin, stuck pop and cable]: `ARepairTool`,
   the locker and hooks, reset, Use with a held tool, the plate and welder, weld progress, `UShipRepairComponent`,
   prompts, `RepairStatus` / `RepairGive` / `RepairJob`, `LogShipRepair`. Test: the first four F5.17 items with no
   draft (stuck plates hold by magnets alone).
2. **F5b Fire and the extinguisher** [gameplay-coder: foam count, charge, refusals, fire moods; physics-netcode: recoil,
   foam push]. In parallel with F5c. Test: the fire items.
3. **F5c The air leak** [physics-netcode: pull on bodies and players, burst, plugging, loss through a hole, (Should) the
   cork; gameplay-coder: the leak rule wired into `IsZoneLeakingAir`, leak and bag moods, board blink rule, PA]. Test: the
   leak, drift and passenger items.
4. **F5d Tape, junction box and the rail** [gameplay-coder; physics-netcode: the crate's hop off the popped point and the
   rail's no-overlap collision]. After F5a (uses the tool base and Use routing). Test: the tape, box and rail items.
5. **F5e Art and sound** [art-director brief, then pipeline-artist], in parallel from the start (F5.19).
6. **F5f Place and test** [editor-operator]: locker, brackets, Use boxes, `bUsePoppedTieDown` on in `Lvl_CargoRun`, the 8 m
   reach check, both levels, the 2-player test.
7. **Numbers** [economy-designer], in parallel (F5.20). Then reviewer-qa reviews each PR and updates `Docs/Mechanics.md`.

**Smallest version worth playtesting:** F5a + F5b with grey placeholders (a slab plate, a cylinder welder and can), no
draft, on the cargo run with the F4 field on: one flies, one patches and puts out fires, and the Payout shows what they
saved. With F1-F4 that is the plan's "smallest version" of the whole milestone.

### F5.19 Art for the art-director brief

Low poly, palette swatches, sibling meshes for states, Hi-Vis for "grab this" (`Docs/ArtStyle.md`, the F3 brief's
conventions).
- **Repair locker:** open rack with a painted shadow board (tool outlines), 3-plate rack, welder hook, SHIP POWER outlet
  plate and cable reel, two pegs, header and stencil. Collision: one box.
- **Patch plate prop:** must match the plate baked into `SM_Zone_WallPanel_Patched` (60 x 60, PanelSlate, stencil), plus
  four chrome Magna-Corner pucks on the back and a 12-step weld bead (sibling meshes or 12 toggled lumps).
- **Welder "Spark-O-Matic Jr.":** a 60s torch with a chunky grip and a dial, cable look (the fuel hose segment, thinner),
  stencil.
- **Duct tape "Gibby-Grip":** roll with a Gibby badge; `SM_Zone_WallPanel_Taped` (already a Should in the F3 brief) with a
  peeling-flap variant; a taped overlay for the windshield hole.
- **Wrench:** chunky 1.5x, Hi-Vis grip.
- **Extinguisher and bracket:** 60s can with a gauge needle, the "FOR FIRES ONLY" stencil; colour is the art-director's
  call against the colour bible (Hazard Red means danger).
- **Junction box:** the fuse reseat and door slam use the F3 meshes; a zap flash.
- **Popped tie-down:** the bolted-back state (flat, Hi-Vis ring) and three bolts.
- **FX:** weld arc and sparks (`NS_WeldArc`), foam jet (`NS_FoamJet`), foam splat on the floor (mesh decal), steam puff
  (`NS_Steam`), zap (`NS_Zap`), tape peel, (Could) paper bits to a hole, (Could) dropped oxygen masks.
- **Sounds (placeholders OK):** weld buzz loop, arc crackle, plate clunk on seat, magnet clack, plate pop clang, cable yank
  twang, tape rip, tape raspberry peel, wrench ratchet, fuse click, box door slam, smack thud, zap, extinguisher spray
  loop, empty "pfft", fire grow whoomph, steam hiss, plugged-hole whistle, cork thwump and pop, bolt clunks, crate strap
  twang, the four Gibby PA lines.

### F5.20 For economy-designer: numbers to check

1. **Repair times for `damage_sim.py`:** weld 10 s for two (20 person-seconds) or 20 s solo on a stuck plate (about 22 with
   seating and the tool swap), plus the walk to the locker (about 4 s each way); tape 3 s; fuse 3 s plus the door, or
   smack (expected about 3 s); extinguisher 4 s cabin, 6 s engine bay of foam, plus about 4 s to a bracket. Replace
   `PATCH_PS`, `SOLO_PATCH_SLOW` and `FIRE_PS` and re-run D2, D6-D12, D21 for 1, 2 and 4 players.
2. **Tape bills as Holed.** Confirm no new price is needed, and that tape can never beat welding on money (it cannot, by
   design: it only stops the leak, the mood drain and buys time).
3. **Moods:** leak -1 every 10 s per leaking zone to every passenger (the sim's 1.2 a second); burning cabin -1 every 4 s,
   engine bay -1 every 10 s (the sim's 3.0 a second); bag plug -5 to its owner once; foam -2 (at most once every 10 s).
   Price them in fares and check the passenger D rules.
4. **Tools lost overboard** (through a hole or the door) are billed at a declared value. Feel: the tape and the wrench a
   shrug, a plate a small sting, the extinguisher a real cost, the welder painful (and no more welding that run). Set them.
5. **The rail model:** the sim's `HOLD_LOOSE_P` (an unpatched hold hole pops tie-downs at the docking brake) becomes: the
   first hold hit pops one tie-down and frees the crate strapped there until someone bolts it (3 s). Re-model the crate
   damage.
6. **No air fee on cargo runs** (proposal): a leak costs nothing but the bill on a cargo run, so a crew could leave a hole
   until the approach. Say whether the sim shows that beating early patching; if it does, propose a small "cabin air
   top-up" line.
7. **No extinguisher recharge fee** (proposal: never punish fighting a fire). Confirm.
8. **The smack:** 50 % with a 3 s lockout; check it is not faster than the wrench on average for a solo crew.
9. **Plates:** 3 a run. Check no sim run needs more (more than 3 holes welded before the clamps).
10. **Milestone 5 upgrades** to price later: a second welder, better tape (90 s), a third extinguisher.

### F5.21 Design calls (17 Dec 2026, Claude while Jake was away; change any)

1. Inside repairs only take Holed to Patched; dents and parts are outside jobs (F6).
2. Every F5 job refuses a burning zone, and refuses after the bill freezes at the clamps; leaks stop when docked.
3. The patch is the two-person job: held square 10 s, stuck solo 20 s; magnets keep a released plate on the hole; stuck
   plates pop on kicks until 50 % welded; progress stays on the zone; one welder per ship on a 9 m cable from one
   mid-ship locker.
4. Tape keeps the zone Holed (billed and counted as a hole), stops the leak for 60 s or until the next jolt; 4 uses a roll.
5. The junction box: wrench (sure, 3 s) or smack (instant, 50 %, a zap that shoves you and drops your tool). Should: an
   engine bay fire relights 30 s after being put out unless the box is reset.
6. The popped rail is its own flag, frees one strapped crate, and is bolted back with the wrench; its collision waits until
   nothing overlaps it.
7. Two extinguishers, 12 s each, 4 s or 6 s of foam per fire, recoil 150 cm/s; no health anywhere: fire and zaps push and
   make you drop things.
8. The leak pulls loose bodies and players toward the hole; small things go out, big things plug it; a bag plug is
   allowed and offends its owner; (Should) a player can cork a hole.
9. Leak and fire lower passenger moods every few seconds (numbers to economy-designer).
10. New `UShipRepairComponent` on the game state holds all repair state; F3's zone struct is unchanged.

### F5.22 Open questions for Jake

None blocking. To react to when you play it:
- **Slapstick without health:** the junction box zaps you across the floor, fire shoves you out and the extinguisher pushes
  you down the aisle, but nobody is ever hurt or knocked out. Is that the right line, or should a zap stun for a few
  seconds?
- **The human cork** (a crew member pinned to a hole as its plug) is a Should. Keep it, or is it too silly?

## F5 review and playtest checklist (reviewer-qa, 17 Dec 2026, reading only)

Code reviewed by reading: `Repair/`, `Damage/AirLeakComponent`, `Physics/RepairPhysicsComponent`, and the edits listed in
`Docs/Mechanics.md` ("Inside repairs"). Nothing was built or run by the reviewer. This adds to the F5.17 test plan above
(do that first); every box here is new or sharper. Use `Net PktLag=100` for "with lag" unless it says otherwise.

**Before the first PIE (editor-operator)**
- [ ] Full Editor build with the editor closed (header changes with new UPROPERTY and USTRUCT: movement component, crate,
  damage component, mission template, game state). No Live Coding.
- [ ] Place the locker and both brackets, set `bUsePoppedTieDown` on the hold zone actor, check every hole point is within
  8 m of the welder outlet. Log `[Repair] ... hook N: <tool>` six times for the locker and once per bracket.

**Solo**
- [ ] Plate, weld alone: seat (crooked), weld 20 s, Patched, plate gone. Drop the plate near the hook: it snaps back.
- [ ] Hold E on the seated plate with empty hands: it straightens (0.1 s glide); let go: it slips crooked again.
- [ ] Carry the plate to a hole: the carrier keeps their grab and the plate is square (the brace); walk 3 m away: "You let
  go of the plate" and it goes crooked.
- [ ] Extinguisher in hand: E always sprays; you cannot use anything else while it is in your hands (door, seat, strap).
  Note whether that annoys you.
- [ ] Tape a hole, wait out 60 s (it peels, raspberry); tape in the last 10 s (a fresh 60 s). Count 4 uses, the fifth is
  refused ("The roll's empty").
- [ ] Junction box: wrench path, then smack path until a zap. The zap shoves you about 2 m with no rubber-band, drops your
  tool, and you cannot smack for 3 s. Smack a Dented box 20 times quickly (reliable multicast flood: watch the log and ping).
- [ ] Welder past 9 m: slips out of your hands and swings back. With the real mesh (when it lands): the cable end sits at
  the torch's back, not 50 cm behind it.
- [ ] Standing near a leaking hole with no input: you drift toward it, crouched less, free walking away. Jump while corked:
  free in about 1 s, you cannot cork again for 2 s.
- [ ] `RepairJob <Zone> weld|tape|box|fire|rail` each once; `RepairReset` mid-job leaves no hidden tool, no plate on a hole.

**Two players (host and client; the client does every job once, then swap)**
- [ ] Client holds the plate, host welds: both screens show seat, bead and Patched within a ping; swap roles.
- [ ] Client zaps at the box: the client slides back with no snap-back (log `shove N applied on the client's move`, no
  `not applied ... launched by the server` warning). The host sees the same slide.
- [ ] Client sprays: slides back, host sees it within a ping. Host stands right behind the client: the push halves.
- [ ] Rail (the open issue): strap a crate on L1, `ShipHit CargoHold`. Stand one player on and beside the popped plate while
  it turns solid: neither player may be corrected. (Fails today: the solid collision is decided per machine.)
- [ ] Late join during a weld, a fire, a taped hole and a plugged bag: the joiner sees the bead, flames, tape and plug, and
  hears no PA line for 3 s.
- [ ] Both players press Use on the same plate, the same box and the same hole in the same frame: one job runs, nobody is
  stuck in a Use state afterwards.
- [ ] Disconnect the client while welding, while holding a seated plate, while spraying and while corked: the plate goes
  crooked, the can stops draining (check `RepairStatus server`), the hole opens again, nothing crashes.

**With lag (200 ms, 5 % loss, then 300 ms)**
- [ ] The weld finishes once and the zone is Patched once (no second "first weld" PA line, `WeldsThisRun` is 1).
- [ ] A seated plate never shows on the client where the server has none after 2 s.
- [ ] Drift, recoil and a zap give no correction larger than 15 cm. At 300 ms with 10 % loss a zap may fall back to the
  server launch after 1 s (one visible correction, a warning in the log): note how often.
- [ ] Tape peel and the 60 s clock agree on both screens within a ping.

**Try to break it**
- [ ] Throw a plate at a hole, a welder, a wrench, a bag, 16 cups: tools and cups go out or plug, nothing passes through the
  wall, the bill has one "Lost overboard" line per item (no duplicates).
- [ ] Let go of the welder in the leak's pull: it goes out or plugs; if lost, one 500 fee line, replaced next mission.
- [ ] Throw the extinguisher out of the cargo door in space, then land: one fee, the next MissionStart shows it back on its
  bracket, full.
- [ ] Hit the same zone during a weld: plate off, progress 0. Hit a Patched zone: the used plate drops on the floor and is
  usable again.
- [ ] Weld to 99 %, then `ShipDamage <Zone> Fixed` or MissionStart: no plate lost for good, no frozen "welding" bead.
- [ ] Spray a burning zone you cannot reach (wall between): no progress. Spray for 1 s, stop for 2 s, repeat: the fire never
  goes out.
- [ ] Put out an engine bay fire with the fuse still out: it relights after 30 s unless the box is reset first.
- [ ] Hold E on the bolt job with the wrench, then drop it or slide a crate onto the rail: the hold ends, no bolt.
- [ ] Tape, then plate, then a plug at the same hole: each refusal text is the right one, the leak mood clock does not reset
  by taping and re-taping (only a weld resets it).
- [ ] `MissionStart` in the middle of a weld, a fire, a taped hole, a corked player and a held plate: every tool home and
  full, rail normal, moods clock 0, nobody still corked.
- [ ] Clamps lock with one welded, one taped and one open hole and the engine bay burning: bill lines Patched, "hole (taped
  over)", hole, fire crew; afterwards every job refuses and leaks stop. Throw a tool out of the door after the clamps: no
  extra fee.
- [ ] Shipping build: no `Repair*` commands; missing meshes and sounds are skipped quietly.

**Review findings that still need a fix or a decision (ranked in the review report)**
1. Rail collision per machine (blocks the 2-player sign-off): replicate a server-decided flag.
2. Welder cable end offset only fits the placeholder: art must add a `CablePoint` socket.
3. `FinishWeld` uses the plate up before `SetZoneState(Patched)` is known to succeed.
4. Dead recoil code (`ApplyExtinguisherRecoil`, `AExtinguisherTool::GetRecoilVelocity`).
5. Dented-box smack has no cooldown and sends a reliable multicast each press.
6. The held extinguisher takes every Use press (design check in play).

## F5 build calls (main session, 17 Dec 2026)
- **SM_Poster_PatchItUp is accepted at 1,149 tris** (budget 800), with all of the brief's text kept. A busy cabin stays about 13,100 against the 15,000 limit. If the cabin ever runs short, drop the poster footer line first (about 670 tris without it).
- **The rail hop is 120 cm/s** (was 60, which gave a 2 cm hop).
- **The rail collision is decided by the server** (the replicated `bRailSolid`), per the review.

## F5 test calls (main session, 17 Dec 2026, after the 2-player editor test)
- **The docking brake is not a felt kick.** It no longer peels tape or pops a stuck plate. It is a gentle, scripted manoeuvre, and counting it made the "(taped over)" bill line almost unreachable. Rock hits and hard thrust jolts still count.
- **The bill wording stays "open hole (taped over)"** as built. It is clearer than the "hole (taped over)" shown in the tables above.
- **A held tool or prop is never lost overboard.** It is checked again when it is let go. The test lost an extinguisher still in the host's hand at the open cargo door.
- **The zap shove carries the player about 2 m** with a 1.5 s skid window: retested at 195 cm on both machines with 0 corrections, even at 100 ms and 2 % loss. The first build gave about 30 cm because falling braking ate the hop.
  - In the cramped aft hold, a zap usually ends against the doorframe, the cart or a tie-down after about 1 m. **Accepted as slapstick**; the hold layout stays.
- **The Nose seat cone is 55°** (SeatAngleDegNose). A plate seats from a level view down to about 30°. Looking further down, the plate rests on the console, too far from the hole, and no hint shows. The hole is at eye height, so a natural look works; revisit only if playtesters get stuck.
- **Half recoil and half drift when crouched are moot.** The character has no crouch, so bracing is the only way to halve them.
- **Lvl_PassengerRun layout:** PX_GibbyFizz moved to (165,-745,35). There, the AFT extinguisher bracket and the poster sit on the port wall. Seat 3B still partly blocks the locker's welder and plate end; leave it for the cabin layout pass.
- **Deferred to the next playtest:**
  - holding E through a knock-off doesn't resume the weld (press E again)
  - the foam's first-person read
  - steady vs blinking hull lenses
  - white debug boxes seen on the client in the leak shots (source unknown)

## F7 spec: docking from the docking station (game-designer, 18 Dec 2026)

**Status: spec only, nothing built.** Jake's ask (18 Dec 2026): "For when the ship needs to dock with a space station
I'd like for it to be controlled from a monitor here." He circled the blank cabin wall on the cabin face of the
cabin-hold bulkhead, beside the airlock CYCLE twin and the inner door (the AIRLOCK sign). The ship docks through its one
rear door (`Docs/ShipLayout_Plan.md`: the hold is the airlock), so docking means **backing in**, and nobody in the
cockpit can see behind the ship. This replaces the old "line the docking ring up in the windshield reticle" idea. The
other half of F7 (damage changes flying: thruster pull, throttle cap, blind windshield) is not specced here beyond the
docking hooks.

Calls in this section are marked **[Decided by Claude while Jake was away, 18 Dec 2026]**; change any. Numbers marked
PLACEHOLDER are starting values for playtest. The money and the odds are economy-designer's: the source of truth is
the `Docking.*` rows in `Data/Milestone4F_Damage.csv` and `Docs/Economy.md`, "F7: docking from the docking station"
(set 18 Dec 2026); this spec repeats them for reading.

**Revised 18 Dec 2026 for Jake's reply** to the first version of this spec, which billed a 100 "assisted docking" fee
when AUTO backed the ship in: "No fee but instead it's opportunity to fail the mission or damage the ship". So there is
**no AUTO docking fee**. Leaving the back-in to AUTO is a gamble instead: AUTO can bump the ship (damage), miss and go
around (time), and three misses lose the contract (F7D.5a, F7D.5b). Economy-designer retired both docking fees in the
CSV: `AssistedDockingFee` (Jake's call) and `DockingBumpFee` (rule D5: with AUTO free, a 150 bump fee made a clumsy
docker better off walking away from the station). **No docking costs a fee**: a bump, by hand or by AUTO, costs its
hit and its kick.

### F7D.1 The player fantasy

"Left a bit. LEFT. Okay, back... back... STOP." The pilot brings the ship in, then someone at the back of the ship
watches a grainy amber camera and backs a 26 m shuttle into a docking collar, like reversing a camper van into a
parking spot while the whole family shouts. A clean dock is a quiet clunk; a bad one dents the tail, throws the
luggage about and gets an invoice from the station. Leave it to Gibby's bargain autopilot and you get to watch it
fumble on the same grainy screen, hoping it doesn't get waved off a third time.

### F7D.2 How it plays: three legs [Decided by Claude while Jake was away, 18 Dec 2026]

Arrival (nav mode Docking) becomes three legs instead of today's fixed 12 s automatic docking:

1. **Approach (the pilot, cockpit).** Arrival starts with the station ahead (about 1,500 m PLACEHOLDER). The lane
   narrows into a funnel that ends at the **approach gate**, a ring of beacon lights 80 m PLACEHOLDER off the berth.
   The pilot lines the gate up in the windshield reticle (painted on the pilot's front pane) and brings the speed under
   **15 m/s** PLACEHOLDER by the gate; in Docking the throttle's low end reaches 0 (station-keeping) instead of the
   40 m/s cruise floor. AUTO is **no longer forced on** at Docking start: if AUTO is on, AUTO flies the approach exactly
   as it does today (free); if it is off, the pilot flies it. Felt motion (F2) runs as in Flight, so a hard brake slides
   things forward.
   - **Too fast at the gate:** AUTO grabs it and brakes hard: a felt kick toward the nose (like a throttle slam). No fee,
     just the mess.
   - **Never reaching the gate:** 60 s PLACEHOLDER after Arrival starts, the station's approach control (AUTO) flies the
     rest of the approach. No fee.
2. **Turnaround (AUTO, about 8 s PLACEHOLDER).** Past the gate AUTO stops the ship and yaws it 180 degrees, tail to the
   berth, ending about 35 m out (inside the 35 m at which the destination is drawn full size). PA: "Gibby's Patented
   Turnaround! Please keep your arms, legs and luggage inside the vehicle." The felt push stays under `CalmG`, so nothing
   slides; the stars sweep past every porthole. Spacewalkers are already reeled in (existing rule); the airlock closes
   the rear door by the end of the turnaround and anyone still outside is set down in the hold.
3. **Back-in (the docking station).** Control passes to whoever mans the **docking station** by the airlock. They back
   the ship 35 m into the berth's docking collar with the stick and the IN / OUT lever, watching the rear camera.
   Contact (F7D.5) ends the leg; the existing clamp clunk, depot swap and Cargo Unload follow from the contact
   instead of from T+8.

The pilot's hands are off after the turnaround (the yoke is ignored and centres). They can watch the back-in on the
cockpit hull camera monitor (its AUTO channel shows the docking camera during the back-in) and shout, or walk aft to get
ready for the unload.

### F7D.3 The docking station [Decided by Claude while Jake was away, 18 Dec 2026]

**Where:** Jake's circled spot: the cabin face of the cabin-hold bulkhead (bulkhead A), starboard side, outboard of
the CYCLE twin, beside the starboard porthole. About 70 W x 110 H cm of wall, monitor centre at about 1.5 m, controls at
about 1.0 m. It is pressurised (cabin side), next to the door the cargo goes out of, and as far from the cockpit as the
ship allows: the pilot and the docker are 7 m apart and have to shout down the cabin.

**What is on it:**

| Part | What it does |
| --- | --- |
| **Rear camera monitor** (a chunky 60s CRT, about 40 cm) | The feed from a new **DOCK camera** in a small chrome pod above the rear door, looking straight aft along the docking axis. The Hull-O-Vision tech of F6d: one amber, low-resolution scene capture at about 10 fps, rendered only on machines whose player is within 4.5 m of the monitor. A **crosshair and a centre circle are painted on the glass** (a mesh overlay, not drawn into the capture). Whenever the ship is in space it shows the view behind the ship (rocks going away in a field, for fun); on the pad and at the depot it shows the dock. |
| **RANGE dial** | 0-40 m, needle from the replicated nav state. |
| **CLOSING dial** | 0-3 m/s, green to 0.6, amber to 1.5, red above. Needle from the replicated nav state. |
| **Lamps** | **YOU HAVE CONTROL** (steady, with a chime at the hand-off), **ON CENTRE** (green when the offset is within 0.6 m), **TOO FAST** (red, blinks when the closing speed is over 0.6 m/s inside 5 m). Revised 18 Dec for AUTO (F7D.5a, F7D.5b): **AUTO HAS CONTROL**, **WAVE-OFF**, three **strike** lamps and **BERTH CLOSED** (red, blinks). |
| **RCS stick** (2-axis, Hi-Vis knob) | Moves the ship sideways and up / down (translate, no rotation). |
| **IN / HOLD / OUT lever** | Sets the closing speed: OUT backs away at up to 0.5 m/s, HOLD keeps the range, IN up to 3 m/s. It moves in steps you feel (clicks every 0.25 m/s). |
| **Parking beeper** | Beeps faster as the range closes, like a car's parking sensor (a 60s chirp). |

**Manning it:** Use on the station: "Take the docking controls". You stand locked in front of it (the pilot seat's
rules, standing: held in place, camera fixed on the monitor with a little look-around, Space or Use on a non-control to
step away, the server lets you go if you are pushed 60 cm off). One operator at a time; a second gets "[Ship] Zib has
the docking controls." Anyone may man it at any time; the controls only do something in the back-in. Before the
hand-off the lamps read STAND BY and the Next step line says "Docking soon: man the docking station (cabin, by the
airlock)".

**Controls while manned:** W / S / A / D: the stick (A / D sideways, W / S up and down); Shift or Ctrl and the mouse
wheel: the lever (the pilot seat's throttle keys, so nobody learns two schemes); Space: step away. The panel line on the
HUD: "DOCKING | range 12.4 m | closing 0.8 m/s | off 0.4 m left".

**In the cockpit:** a **DOCKING STN** lamp on the console lights blue while the station has control, and the pilot
panel line reads "Docking station has control (Zib)".

### F7D.4 The back-in (physics-netcode tunes)

- The server sims the back-in as a small kinematic state relative to the berth axis: range, sideways and up / down
  offsets, their speeds. Not Chaos; the 30 Hz nav step, as the rest of the nav state.
- **Start:** 35 m out, offsets random within +-3 m PLACEHOLDER (per-mission seed), plus a slow drift (about 0.05 m/s²
  PLACEHOLDER) so letting go of the stick is never free.
- **Stick:** 0.4 m/s² sideways, at most 1 m/s PLACEHOLDER; let go and it damps slowly (a heavy shuttle).
- **Lever:** the closing speed follows the lever with about a 1 s lag (the RCS is weak).
- **Input:** the operator's machine sends stick and lever like the pilot's yoke (`ServerShipPilotInput`'s pattern:
  unreliable, about 30 a second, clamped), applied only if the sender's pawn mans the station. The slow response hides
  the ping.
- **Felt:** the back-in is gentle (under `CalmG`); only a bump is felt.
- **The exterior:** the station is drawn from the nav pose as now; during the back-in it must be full size and in
  front of the DOCK camera.

### F7D.5 Contact, the bump and the fallback [Decided by Claude while Jake was away, 18 Dec 2026]

**Contact** happens when the range reaches 0.
- **Clean:** closing speed at most **0.6 m/s** and offset at most **0.6 m** PLACEHOLDER. The collar's latches catch: the
  existing clamp clunk (its kick and camera jolt, unchanged), the depot swap 1 s later and Cargo Unload 4 s after that.
  Results stat: "Docked by Zib: 0.3 m/s, 0.2 m off. Textbook."
- **Bump:** anything else. The ship bounces back to 8 m PLACEHOLDER out with the lever at HOLD, and:
  - **damage:** a Light hit (Heavy if closing faster than 1.5 m/s) through `ApplyHit(Zone, Severity, "Docking")`:
    **EngineBay** if the offset was 1 m or less (the tail plate meets the collar), else the **Thruster on the side of the
    offset** (the collar clips that engine pod). The fire roll applies as for any hit.
  - **money:** **no fee** (economy-designer, 18 Dec 2026: `DockingBumpFee` retired, rule D5). The bump costs only its
    hit's repair (a Light bump on an intact ship 75-100; a Heavy one 350 for a pod or 550 plus the fire roll for the
    engine bay) and the mess from the kick. "Docking collar scuffed" stays on the results card as flavour, no money.
  - **felt:** every loose body is kicked toward the rear door (90 cm/s Light, 160 Heavy, the F4 rock-hit sizes), every
    screen jolts, unbelted passengers are thrown (the existing `Kick`).
  - Then they try again.
- The bump replaces the old "dent at the nose". The bill still freezes at the clamps, so a bump is always billed.

**AUTO fallback (Jake's call, 18 Dec 2026: no fee; the risk is damage or a failed mission).** AUTO takes the back-in
when:
- nobody mans the station within **15 s** PLACEHOLDER of the turnaround's end (a countdown on the station's lamps and in
  the Next step line), or
- the operator steps away and nobody takes over for 15 s (meanwhile the ship holds: closing speed to 0, drift damped), or
- there is no clean contact **90 s** PLACEHOLDER after the hand-off (a docker who can't do it doesn't stall the run).

AUTO is free, but it is Gibby's bargain autopilot and it does not always get it right: each AUTO attempt is a roll that
ends in a clean dock, a hard dock (a bump that still latches) or a miss and a go-around (F7D.5a). Three misses and the
depot closes the berth: the mission fails (F7D.5b). Anyone who mans the station takes control back at once, even in the
middle of an AUTO attempt or a go-around, so a crew can watch AUTO fumble and then rescue it.

**TOWED** ships are docked by the tug ("TUG HAS CONTROL" on the station). The tug never misses and never bumps (the tow
fee covers it), and a TOWED ship can't be refused.

### F7D.5a AUTO's back-in: the odds [Jake's call, 18 Dec 2026, that AUTO risks damage and failure; the outcomes are Claude's; the numbers are economy-designer's, set 18 Dec 2026]

**What the player sees.** The station lamps read **AUTO HAS CONTROL**, the stick and lever move by themselves, and the
DOCK camera shows AUTO's wobbly line. Each attempt runs from 35 m (about 15 s PLACEHOLDER) and ends one of three ways,
rolled by the server when the attempt starts (per-mission seed, from the zone states at that moment) and then flown so
that it looks like what was rolled (it drifts, over-corrects, comes in hot):

| Outcome | What happens |
| --- | --- |
| **Clean** | The latches catch, exactly as a clean manual contact. |
| **Hard dock (bump)** | Contact too fast or off-centre: **the same bump as a manual one** (F7D.5: the Light or Heavy hit on EngineBay or a pod, the kick toward the rear door, every screen jolts; **no fee**, like any bump): AUTO costs only the damage, the time and the refusal risk. AUTO shoves straight back in and the latches catch on the rebound. PA: "Docked! Firmly." A hard dock ends the docking: no second bump. |
| **Miss (wave-off)** | AUTO drifts wide, the depot waves it off (lamps **WAVE-OFF**, a buzzer, PA: "Gopher shuttle, wave off, go around"), and AUTO brakes and backs out to 35 m for another try: a **go-around of about 20 s** PLACEHOLDER. The brake is a mild kick toward the rear door (about 60 cm/s PLACEHOLDER, under the Light hit's 90; loose cups and crates shuffle aft) [Decided by Claude, 18 Dec 2026: a ship backing in that brakes throws loose things toward the rear door, the same way as a bump; `WaveOffKickCmS` -60]. No damage. A strike lamp lights (1, 2, 3). |

**Odds per attempt** (the source is `Data/Milestone4F_Damage.csv`: `Docking.AutoMissChance`, `Docking.AutoBumpChance`,
`Docking.AutoHeavyShare`, `Docking.AutoHeavyShareDamaged`, `Docking.AutoMaxStrikes`, `Docking.GoAroundSeconds`; set by
economy-designer 18 Dec 2026, raised from this spec's first shape of 15 / 35 for rule D5):

| Ship state at the start of the attempt | Miss chance | Bump chance |
| --- | --- | --- |
| Healthy (the base) | **20 %** | **40 %** |
| Each thruster pod Dented / Broken | +5 / +10 | +5 / +10 |
| Engine bay Holed, or the junction box not reseated (the RCS coughs) | | +15 |
| Antenna Dented / Broken (AUTO homes on the depot's radio beacon) | +5 / **+15** | |
| Nose, cabin, hold, windshield, fires | no effect (AUTO flies by the beacon and the tail sensors) | |

Miss and bump are each capped at **50 %**; the clean chance is what is left (100 - miss - bump, so it can reach 0 on a
wrecked ship). An AUTO hard dock is Heavy **1 time in 2**, or **3 in 4** on a damaged ship (a pod Broken or the engine
bay Holed). It hits the engine bay 60 % of the time and a pod 40 % (a Broken pod takes every pod hit: the ship sags
toward it). A fire a hard dock starts is still burning at the clamps (the latches catch at once), so it is billed.

**What that works out to** (one AUTO docking, attempts until clean, hard dock, or the third miss; matches Economy.md):

| Ship | Clean | Hard dock (one bump) | Berth refused (F7D.5b) | Expected go-arounds |
| --- | --- | --- | --- | --- |
| Healthy (20 / 40) | 50 % | 50 % | 0.8 % | 0.24 |
| Scuffed: one pod Dented, antenna Dented (30 / 45) | 35 % | 63 % | 2.7 % | 0.4 |
| Antenna Broken alone (35 / 40) | 37 % | 59 % | 4.3 % | 0.47 |
| Limping: one pod Broken, engine bay Holed (30 / 50 capped) | 28 % | 70 % | 2.7 % | 0.4 |
| Antenna and one pod Broken (45 / 50) | 8 % | 83 % | 9.1 % | 0.65 |
| Wrecked: both pods and antenna Broken, engine bay Holed (50 / 50 capped) | 0 % | 88 % | 12.5 % | 0.75 |

What the numbers feel like (economy-designer's checks, all passing in the sims):
- **A manned dock is clearly better.** A person never misses and can never get the berth refused (only AUTO's misses
  count); a careful docker docks clean, a clumsy one bumps once or twice while learning. AUTO on a healthy ship
  hard-docks on half its dockings, and half of those are Heavy.
- **A solo player who leaves it to AUTO still mostly gets in, with some damage.** Refusal is 0.8 % on a healthy ship,
  stays under 5 % unless the antenna is Broken and a pod is too (about 9 %), and reaches about 1 in 8 only on a ship
  nobody repaired at all. Solo, AUTO costs about 162-181 a run more than docking by hand, about 7 % of a clean run.
- **AUTO's expected cost on a healthy ship is about 226** (cargo; 233 passenger): the hard dock (50 % x about 400),
  the refusal (0.8 % x about 5,000) and the late fee after two go-arounds (about 3 %). No fee, but a real gamble, and
  it rises steeply with damage. A clumsy docker who bumps once by hand pays about 206, so staying at the station always
  beats walking away from it (rule D5). So "fix the pods and the antenna before arrival" is the second reason (after
  the manual drift in F7D.6) to repair before docking.
- **The misses cost time: the go-around hook (adopted by economy-designer, 18 Dec 2026).** At contact, each AUTO
  go-around adds `Docking.GoAroundSeconds` (20 s) to the time behind the AUTO schedule and
  `UPayoutComponent::CheckLateArrival` checks the late fee again: 150, once a mission, the same grace (20 s plus 5 s per
  damaging field hit), **on every run with a docking**, not only field legs. One go-around alone is never late; two are,
  and so is one on top of a slow field crossing (about 3.5 % of AUTO dockings end late). **Time spent docking by hand
  never counts**, so learning to dock is never punished.

A crew that takes over from AUTO keeps the strikes already lit (taking over doesn't reset them, but a person can't add
any). If the docker then steps away again, AUTO resumes with the strikes it has.

### F7D.5b Berth refused: the failed mission [Jake's call, 18 Dec 2026, that docking can fail the mission; what failing means is Claude's, the money economy-designer's]

**The trigger:** AUTO's **third miss** in one docking. Only AUTO's misses count (a person bumps, never misses), and a
TOWED ship can't be refused (the tug docks it). If the hull reaches 0 during the AUTO attempts (a Heavy hard dock on a
dying ship), TOWED wins: the tug takes over and docks it.

**What happens:**
1. AUTO holds the ship 35 m off. The station's lamps go **BERTH CLOSED** (red, blinking: one of the few red blinkers),
   the beeper stops, and the depot comes over the PA on every machine: "Gibby's Orbital Depot to Gopher shuttle: your
   berth is closed. Your cargo will be returned to sender. Have a nice day." Then Gibby, sheepish, on the cabin PA.
2. After about **6 s** PLACEHOLDER (so everyone hears it and sees the berth lights go out on the DOCK camera), the
   mission ends early: Cargo Unload and any arrival work (shore leave, the depot fuel hose) are skipped and the run goes
   straight to Payout, as when Cargo Unload ends. The results card says the ship was "towed home by the Gopher Recovery
   Tug" as flavour; there is **no tow fee** (the ship isn't broken) unless it was already TOWED, which can't be refused.
3. The repair bill freezes at the refusal (the bill's usual freeze is at the clamps; there are none).

**What "fail the mission" means on the statement** (a failed contract, not a game over: MissionFlow's "the mission
always carries on to the payout" still holds):
- **No contract pay** ("Contract pay: forfeited (berth refused)"). On a run with passengers, no fares: everyone aboard
  is refunded ("Fares refunded: berth refused"). **Hazard pay** for a field leg already flown is still paid.
- **Everything aboard is returned to sender with its existing fine** (economy-designer, 18 Dec 2026, rule D5b); no new
  money line:
  - every crate still aboard is **Undelivered**: its `ForfeitFee` x `UndeliveredFeeMultiplier` 1.0;
  - every bag still aboard: its `ForfeitFee`;
  - every passenger aboard: `LeftAtGateFee` **500** ("returned to sender").
  - Lost and forfeited crates and bags are billed as now. There is no separate "contract lost" line.
- **Why that size:** against a docked run a refused cargo run loses about 5,050 (550 worse than TOWED's 4,500) and a
  passenger run about 6,500 (2,000 worse than TOWED); without the passenger fine a refused passenger run would be no
  worse than a tow. A mixed run loses more still.
- **Fuel, repairs, fires, late fee:** billed as usual (no docking fees exist).
- **The stamp:** a red **BERTH REFUSED** stamp beside Gibby's (like TOWED), and the rating is always **SEE ME**.
- Later, when contracts and reputation exist (milestone 5), a refused berth is the place to hang a reputation loss; not
  in this stage.

### F7D.6 What damage does to docking [Decided by Claude while Jake was away, 18 Dec 2026]

| Zone state | In the approach (pilot) | In the back-in (docking station) | AUTO's back-in (F7D.5a, revised 18 Dec) |
| --- | --- | --- | --- |
| Thruster port or starboard Broken | F7's pull to one side on the yoke | The ship drifts toward the broken side (about 0.15 m/s² PLACEHOLDER) and the stick's push away from it is half strength (that pod's RCS is dead). Dented: half of that | Miss +10 and bump +10 per pod (Dented +5 / +5); a Broken pod takes every pod hit, and AUTO hard docks are Heavy 3 in 4 |
| Engine bay Holed, or the junction box not reseated | F7's throttle cap | The RCS coughs: the stick drops out about a third of the time in 0.3 s blips, with a cough sound | Bump +15 (AUTO coughs into the collar); AUTO hard docks are Heavy 3 in 4 |
| Antenna Broken | Radar dead (F4) | RANGE and CLOSING dials dead (they read the station's beacon by radio). Dock by the camera and the crosshair. Dented: the needles jitter | Miss +15 (AUTO homes on the same beacon). Dented: miss +5 |
| Nose junk or windshield cracked or shattered | The gate is hard to see | No effect: the camera is at the back | No effect |
| TOWED | The tug flies it | The tug docks it | The tug docks it: never a miss, a bump or a refusal |

So a broken ship is harder to dock by hand and much riskier to leave to AUTO, which is one more reason to fix the pods,
the antenna and the engine bay before arrival. A person at the station beats the damage with skill; AUTO just rolls
worse odds.

### F7D.7 Co-op: 1, 2, 3 and 4 players

| Crew | How docking plays |
| --- | --- |
| **1** | Fly the approach or leave it on AUTO, get up during the 8 s turnaround (AUTO is flying), walk 7 m aft to the station inside the 15 s window and back her in yourself. Or stay put and let AUTO try: on a healthy ship it gets in about 6 times in 10 clean and 4 in 10 with a hard dock (a bump); on a damaged ship it bumps more and may be waved off. After a wave-off, walk aft during its 20 s go-around and take over before the third strike. |
| **2** | The pilot flies the approach; the other mans the docking station before the gate and takes the back-in. After the hand-off the pilot watches the cockpit hull camera and shouts "you're drifting left!", or goes aft to unlatch the door the moment the clamps lock. |
| **3** | Pilot, docker, and a third on the cargo: nobody unstraps before the clamps (a bump would throw every crate aft), so they wait by the straps. On passenger runs, they check belts for the bump. |
| **4** | Pilot, docker, a spotter at a hold porthole calling the distance as the berth arms slide past ("five metres!"), one on cargo or passengers. |

**Vision roles:** the docking station sits where the Loadmaster works, so the Loadmaster naturally docks and then
unloads. **Join late** during Arrival: spawn in the cabin (as now) and man the station if it is free. **Drop:** an
operator who leaves frees the station; the 15 s hold and then AUTO cover it (with AUTO's odds, so a drop at the wrong
moment is a risk, not a free pass). Nobody joining or leaving resets AUTO's strikes.

### F7D.8 Build split

**physics-netcode:**
- the approach funnel and the gate test
- the throttle floor in Docking
- the turnaround
- the back-in state and its tuning
- the operator input path
- the contact test, the bump bounce, the kick toward the door and the `ApplyHit` call
- the damage modifiers in F7D.6
- the AUTO back-in and the hold while unmanned: AUTO flies the outcome it was handed (clean, hard dock, miss) so it
  looks right on the DOCK camera; the hard dock's bump and re-latch; the miss's wave-off brake (the mild kick toward the
  nose) and the 20 s go-around back to 35 m; a person taking over mid-attempt picks up the current state smoothly
- full-size drawing of the berth during the back-in
- felt motion in the manual approach

**gameplay-coder:**
- `ADockingStation`: Use to man it, the claim, the standing pose, input mapping, prompts, the HUD panel line
- the monitor: `AHullCamMonitor`'s capture tech on a new `DOCK` mount, local within 4.5 m
- dials, lamps and the beeper, all driven from replicated state
- the hand-off countdowns and the fallback rules (server)
- AUTO's outcome roll (server, per-mission seed, at each attempt's start, from the zone states then; the odds and caps
  from data, F7D.5a), the strike count (replicated) and the lamps AUTO HAS CONTROL, WAVE-OFF, strikes 1-3 and BERTH CLOSED
- the berth refusal (F7D.5b): the hold at 35 m, the PA lines, the early end that skips Cargo Unload and arrival work,
  the bill frozen at the refusal, `FRunSummary` gains `bBerthRefused`; Payout: no contract pay, fares refunded, every
  crate aboard Undelivered (`ForfeitFee` x `UndeliveredFeeMultiplier`), every bag aboard its `ForfeitFee`, every
  passenger aboard `LeftAtGateFee`, hazard pay kept, the BERTH REFUSED stamp, rating SEE ME; TOWED overrides a refusal
- the go-around hook (adopted): at contact, add `Docking.GoAroundSeconds` per AUTO go-around to the time behind the AUTO
  schedule and run `CheckLateArrival` again, on every run with a docking; hand-docking time never counts
- read the `Docking.*` rows from data; `AssistedDockingFee` and `DockingBumpFee` are 0 and retired: bill neither
- the cockpit DOCKING STN lamp and pilot panel line
- the hull camera's AUTO channel showing DOCK during the back-in
- no docking fee lines on the statement; "Docking collar scuffed" as a results-card flavour line with no money
- the arrival sequence running the clunk, depot swap and unload from the contact instead of T+8
- PA, Next step and results lines
- debug commands (not in Shipping): `DockStatus [server]` (also prints AUTO's current odds and strikes), `DockAuto
  [clean|bump|miss]` (AUTO takes over now; the word forces the next attempt's outcome), `DockRefuse` (jump to the berth
  refusal), `DockBump [heavy] [left|right]`, `DockOffset <x> <z>`, `DockGate` (jump to the gate); the existing `DockNow`
  still docks at once

**pipeline-artist:** the content below, from an art-director brief.

**editor-operator:**
- the station at Jake's spot in both test levels
- the DOCK camera pod
- the gate beacons and the berth's collar target on the depot
- the 2-player tests

**economy-designer (done 18 Dec 2026):** both docking fees retired, the `Docking.*` odds rows set, rules D5, D5b, D5c,
D13, D13b, D20 and D28 passing, the refused-berth fines, the go-around hook adopted, the longer Arrival checked (about
59-86 s to the contact). See `Docs/Economy.md`, "F7: docking from the docking station", and For Jake items 56-60.
Re-run the sims once the build's measured AUTO outcomes are in.

### F7 build split and interface (physics-netcode side, 18 Dec 2026)

**Where:** everything is on `UShipNavComponent` (the F1 nav state on the game state, `UShipNavComponent::Get(this)`). The
types are in `Source/ToTheMoon/Flight/ShipDockingTypes.h`. The tuning is `FShipNavTuning::Docking`
(`FShipDockingFlightTuning`), so it is per contract on the mission template with no change to `MissionTemplate.h`, and
it replicates with the rest of the nav tuning (`GetDockingTuning()` on any side). The back-in is part of the nav
snapshot: one 30 Hz state, interpolated on clients, never Chaos.

**Frames.** The **operator frame** is what the docker sees, facing aft at the station and on the DOCK camera:
- X + = the operator's right = the ship's **port** side (`ThrusterLeft`).
- Y + = up.

The stick, the offsets and the bump side all use it. Range is measured tail to collar along the berth axis; contact is
range 0, which is the clean-dock pose: `SM_Depot_Berth`'s pivot at the hull frame origin. Contact does not read
`CollarFace` or any collision.

**Phases** (`EShipDockPhase`, replicated in the snapshot):

| Phase | What it is |
| --- | --- |
| `None` | Not docking (any nav mode but Docking). |
| `Approach` | The pilot or AUTO flies the funnel to the gate. AUTO may be switched off here. |
| `Turnaround` | Past the gate: AUTO stops and yaws tail-first, about 8 s. Ends at 35 m. |
| `BackIn` | The docking station's leg. The controller decides who flies it (below). |
| `Bounce` | After a bump: the ship springs back to 8 m (an AUTO hard dock: about 1.5 m). Input is ignored. |
| `GoAround` | AUTO's miss: the wave-off brake, then back out to 35 m (`GoAroundSeconds`, 20 s). |
| `Latched` | The latches caught. The ship rests at the collar until the nav goes Docked (`CargoUnload`). |

**Controllers** (`EShipDockController`, replicated):

| Controller | Who flies the back-in |
| --- | --- |
| `None` | Nobody: the ship **holds**. The lever goes to HOLD, the drift is damped and the closing speed falls to 0. |
| `Operator` | The pawn manning the station. |
| `Auto` | AUTO flies the plan it was handed. |
| `Tug` | The ship is TOWED. Set **automatically** by physics at the back-in start, or the moment TOWED becomes true. Always clean; nobody can take over. |
| `Refused` | `RefuseBerth()` was called: AUTO backs to 35 m and holds. Nobody can take over. |

**Server: the docking station (gameplay's `ADockingStation` calls these):**
- `bool SetDockOperator(APawn* Pawn)`: someone mans the station. In `BackIn`, `Bounce` or `GoAround` they take control at
  once, from the current motion (no snap). This includes taking it back from AUTO mid-attempt or mid-go-around.
  - Before the back-in it is stored, and they get control when the turnaround ends. A plan AUTO was handed earlier is
    dropped (the later call wins).
  - Returns false (and stores nothing) while the controller is `Tug` or `Refused`, and after an AUTO hard dock's contact
    (the re-latch can't be interrupted, so there is never a second bump).
  - Calling it again with the same pawn takes control back from AUTO (for example after the 90 s fallback).
  - The pawn being destroyed clears it.
- `void ClearDockOperator(APawn* Pawn = nullptr)`: they stepped away (null = whoever). If they had control, the
  controller goes to `None` and the ship holds. Gameplay's 15 s countdown then calls `StartAutoDocking`.
- `void ReceiveDockInput(APawn* From, const FShipDockInput& Input)`: called by the RPC. It is ignored unless From is the
  operator **and** has control. It is clamped and sanitised (NaN becomes 0).

**The operator's machine (the station's input code, every frame while manned):**
- `static bool UShipNavComponent::SendDockInput(APawn* LocalOperator, const FShipDockInput& Input)`.
  - The pilot yoke's pattern: about 30 packets a second (sooner when the input jumps), unreliable, 3 bytes.
  - It goes through `UToTheMoonCharacterMovementComponent::ServerShipDockInput` on the operator's own pawn. No player
    controller change is needed; the host applies it directly.
- `FShipDockInput`:
  - `StickRight` (-1..1, + = the operator's right);
  - `StickUp` (-1..1);
  - `LeverMs`: the closing speed the lever asks for, from -0.5 (full OUT) through 0 (HOLD) to 3 (full IN). The station
    steps it in 0.25 m/s clicks (`LeverStepMs`); the server clamps it.
- When you take control, or after a bump, **start the local lever and stick from `GetDockLeverMs()` and
  `GetDockStick()`**, like the throttle after AUTO.
  - After a bump the server keeps the lever at HOLD until a packet arrives with the lever back at HOLD (within half a
    click). So reset the local lever to HOLD on `OnDockContact` with a bump result.

**Server: AUTO and the berth (gameplay's hand-off rules and outcome roll call these):**
- `bool StartAutoDocking(const FShipDockAutoPlan& Plan, AActor* By)`: AUTO takes the back-in now and flies Plan's outcome.
  - It overrides an operator (the 90 s fallback); the operator stays set but has no control.
  - Called before the back-in (`DockAuto` during the approach), the plan is kept and AUTO starts with it when the
    turnaround ends.
  - Returns false while `Latched`, `Tug` or `Refused`, or outside Docking.
  - `FShipDockAutoPlan` fields:
    - `Outcome`: `Clean`, `HardDock` or `Miss`.
    - `Severity`: `EShipHitSeverity`; hard dock only.
    - `Zone`: `EngineBay`, `ThrusterLeft` or `ThrusterRight`; hard dock only. The roll and the "a Broken pod takes
      every pod hit" rule are yours.
  - The contact is classified as planned whatever the sim drifted to; a mismatch is logged.
- `bool RefuseBerth(AActor* By)`: the third strike. Call it from your `OnDockWaveOff` handler. The go-around still runs,
  then the ship holds at 35 m with controller `Refused`.
- Debug (not in Shipping), for your `Dock*` commands:
  - `bool DebugJumpToGate()`: puts the ship 150 m short of the gate at 12 m/s in Approach.
  - `bool DebugForceBump(EShipHitSeverity Severity, int32 Side)`: a bump now, at the current range. Side is +1 port,
    -1 starboard, 0 the engine bay.
  - `bool DebugSetDockOffset(float RightM, float UpM)`: the back-in offset, in the operator frame.
  - `bool DebugHoldDockInput(bool bHold, const FShipDockInput& Input)`: holds that input on the server as if the operator
    sent it (bHold false lets go). It needs an operator with control (`SetDockOperator`).
  - `DockNow` stays as it is: `DockAtOnce`.
  - Physics' own server console command (host or PIE server, not in Shipping) for testing without the station:
    `ttm.Dock status | gate | operator <player index>|off | input <right> <up> <lever>|off | auto clean|miss|bump [heavy]
    [port|starboard|centre] | refuse | bump [heavy] [port|starboard|centre] | offset <right> <up>`. Each prints the dock
    debug lines to the log (`LogShipNav`, `[Dock]`).

**Any side (dials, lamps, HUD; this frame's smoothed state):**
- `GetDockPhase()`, `GetDockController()`, `GetDockOperator()`. The operator pawn is replicated.
- `GetDockRangeM()`: tail to collar along the berth axis (m). It is -1 outside Turnaround..Latched.
- `GetDockClosingSpeedMs()`: + = toward the berth.
- `GetDockOffsetM()`: FVector2D in the operator frame (m).
- `GetDockStick()`: FVector2D, -1..1, operator frame. AUTO moves it too.
- `GetDockLeverMs()`: the lever setting; AUTO moves it too.
- `IsDockRcsCoughing()`: true during a cough blip (engine bay Holed). Use it for the cough sound and the stick shudder.
- `GetDistanceToGateM()`: approach only, else -1. Use it for the pilot's Next step and the gate lamp.
- `GetDockingTuning()`: the thresholds.
  - ON CENTRE uses `CleanMaxOffsetM` 0.6.
  - TOO FAST uses `CleanMaxClosingMs` 0.6 inside `TooFastRangeM` 5.
  - The dial ranges are 0-40 m and 0-3 m/s.
- `GetLastDockContact()` gives `FShipDockContact`:
  - `Result`: `Clean`, `Bump` or `HardDock`;
  - `ClosingSpeedMs` and `OffsetM`;
  - `Severity` and `Zone` (for a bump);
  - `bByAuto`;
  - `Serial`.
- `CanToggleAutopilot()` is now true in Flight **and** in the Docking approach. AUTO is no longer forced on at Docking
  start. After the gate AUTO is locked on; the refusal line is "[Ship] AUTO has the turnaround."

**Events, on every machine** (server at once; clients from replication, which may be a snapshot late):
- `OnDockPhaseChanged(EShipDockPhase New, EShipDockPhase Old)`:
  - Turnaround start: Gibby's PA and the airlock closing the rear door.
  - BackIn start: the hand-off chime and your 15 s countdown when the controller is `None`.
- `OnDockControllerChanged(EShipDockController New, EShipDockController Old)`: lamps such as YOU HAVE CONTROL, AUTO HAS
  CONTROL and TUG HAS CONTROL.
- `OnDockContact(const FShipDockContact&)`: every touch.
  - **Physics has already applied the bump's `ApplyHit(Zone, Severity, "Docking")`, the kick toward the rear door and
    the screen jolt.** Don't repeat them. Gameplay adds the BONK sound and the results flavour line.
- `OnDockLatched()`: the latches caught. **Start the clamp clunk, the depot swap (1 s) and Cargo Unload (4 s after)
  from here, not from contact.**
  - On a clean contact it fires in the same step as the contact.
  - On an AUTO hard dock it fires on the re-latch, about 4 s after the bump.
- `OnDockWaveOff()`: AUTO's miss. Physics has already applied the mild brake kick (toward the rear door, F7D.5a). Gameplay owns the strike, the lamps,
  the buzzer and the PA.
- Server only, native: `OnDockAutoReady`. A go-around has ended at 35 m and AUTO has no plan.
  - Roll the next attempt and call `StartAutoDocking`.
  - Until you do, AUTO holds there.

**What gameplay changes on its side because of this:**
- `UArrivalSequenceComponent`: run the clunk, depot swap and unload from `OnDockLatched`.
  - **Stop starting the docking brake at T+0.5.** The approach's brake is now felt motion (F2) in a manual approach,
    plus the gate overspeed kick; AUTO's approach stays calm.
  - The 12 s `DockingSeconds` timer must not advance to Cargo Unload any more. Until it stops, it cuts the back-in
    short.
- The level: the `ShipExterior_Destination` actors are now placed **where they stand when the ship is docked tail-first**.
  `SM_Depot_Berth` and `SM_Depot_Station` go at the ship exterior transform. `AShipExteriorRoot::DestinationDockedYawDeg`
  is 180.
- Gate actors get the new tag `ShipExterior_Gate`, placed in the same docked frame, 80 m out along the axis. Each one
  is drawn life size when near and pulled in and shrunk when far, so it stays inside the starfield sphere.

**Level setup for editor-operator (physics' numbers; check them against `Saved/Shots/Docking`):**

The berth collision. The moving copy of the depot (the destination layer) stays **NoCollision**: it is teleported every
frame and is never where the crew is. For walking about at the dock, place a **separate static copy** of the depot
(`SM_Depot_Berth` with its pylons) at the ship exterior transform (world (0,-400,35), yaw -90), tagged nothing, mobility
Static, hidden in game until docked if wanted, and give it these **BlockingVolume** boxes (collision preset `BlockAll`,
or `InvisibleWall` if the pawns should pass physics props). Positions are the box **centre in world space**; sizes are
**half extents** in cm (the BlockingVolume brush is 200 cm, so scale = half extent / 100).

| Box | World centre (cm) | Half extents X, Y, Z (cm) | Yaw | From |
| --- | --- | --- | --- | --- |
| Pylon L | (300, -210, 307.5) | 20, 20, 272.5 | 0 | hull frame (-190, +300), Z 0..545 |
| Pylon R | (-300, -210, 307.5) | 20, 20, 272.5 | 0 | hull frame (-190, -300) |
| Lower arm L | (198, -281.75, 55) | 118, 5, 14 | 35.96 | collar (-51.5, +106, 30) to pylon (-185, +290, 10) |
| Lower arm R | (-198, -281.75, 55) | 118, 5, 14 | 144.04 | the mirror |
| Upper arm L | (197, -281.75, 235) | 118, 6, 16 | 36.26 | head height, Z 185..215 + the tube |
| Upper arm R | (-197, -281.75, 235) | 118, 6, 16 | 143.74 | the mirror |
| Collar wall L | (101, -365.5, 151) | 7, 21, 132 | 0 | hull frame X -13.5..-55.5, Y +94..+108, Z -16..248 |
| Collar wall R | (-101, -365.5, 151) | 7, 21, 132 | 0 | the mirror |

The top beam (Z 445-475) and the collar top (Z 234-248) are above head height: no box. `Dock_Platform` at world
(0,0,35) overlaps the berth; leave its collision as it is and check nobody can stand inside a pylon.

The approach gate. One `SM_Depot_ApproachGate` actor (more for a lit row) tagged **`ShipExterior_Gate`** and
`ShipExterior_Space`, mobility Movable, collision NoCollision, placed in the docked frame 80 m in front of the nose:
world location = the `AShipExteriorRoot` location + (0, -8000, 0), world yaw **90** (+X, the way through, points at
the berth). The root is the nav pivot, at hull frame (15, 0, 1.85) m by default (`Docs/Gotchas.md`), so that is about
world (0, -9900, 220); read the root's real location in the level rather than trusting this. Leave its scale at 1 (the hoop is about 8.2 m in radius; `GateRadiusM` is 8). The exterior root gathers it
by tag (or add it to `GateActors`), shows it with the destination and pulls it in when it is past the draw distance.

**Physics owns (this list is F7D.8's):**
- the funnel and the gate test;
- the throttle floor of 0 in Docking;
- the turnaround;
- the back-in sim, its drift and its damage modifiers (pod drift and weak stick, the engine bay cough);
- contact, the bump, the bounce, the kick and `ApplyHit`;
- AUTO's back-in for each outcome, the wave-off brake and the go-around;
- the take-over;
- the tug;
- the hold;
- the exterior drawing (the berth full size, the gate layer);
- felt motion in the manual approach.

The antenna's dead or jittery dials are gameplay's (read the zone state); physics doesn't change the replicated
numbers.

### F7 fixes after the first 2-player test (physics-netcode, 18 Dec 2026)

**AUTO's approach crossed the gate at 56 m/s (limit 15).**
- Cause: AUTO braked through the throttle. In Docking the throttle's floor is 0, so the speed model can only brake at
  speed / `SpeedResponseSeconds` with the throttle shut (2.5 m/s^2 at 10 m/s). The profile always lagged, and 4 m/s^2
  needed about 2,250 m from 120 m/s.
- Fix:
  - AUTO (and the tug) now fly the brake directly: a constant-deceleration profile to the gate, with feed-forward.
  - `AutoApproachDecelMs2` is now **10** (profile 8 m/s^2). Felt on AUTO that is about 0.06 g, under `CalmG` 0.1, so
    nothing slides.
  - `ApproachStartRangeM` stays 1,500. At Arrival the berth is moved out (logged) only if the Arrival speed can't brake
    to the gate in the room left. A manual arrival at 200 m/s gets about 3,000 m.
  - Sim result: 120 m/s at Arrival, gate crossed at 9.8 m/s, so TOO FAST never fires on AUTO.
- AUTO's time from Arrival to contact (sim):

| Leg | F7 now | Economy.md "The longer Arrival" assumed |
| --- | --- | --- |
| Approach (Arrival to the gate, AUTO) | about 18 s | 12 s |
| Turnaround | 8 s | 8 s |
| Hand-off (the 15 s countdown if nobody mans the station) | 3 s manned / 15 s unmanned | 3 s |
| Back-in by AUTO, clean / Light hard dock / Heavy hard dock | 21 / 16 / 14 s, plus about 4 s re-latch after a hard dock | about 35 s by hand |
| **Unmanned AUTO, clean** | **about 62 s** | about 59 s |
| Clean crew by hand | about 64 s | about 60 s |

  - Economy-designer: about +4 to +6 s per Arrival. Pay per minute moves by under 1 %.
  - The late fee is unaffected: docking time never counts.
- **The "leg 1 s" in the go-around hook is not the docking.** `UPayoutComponent` measures "behind" at Arrival start as
  (Arrival start - leg start - `LegSeconds`). That includes the 1 s In-flight Events phase between Cruise's end and
  Arrival, so one go-around read 21 s against the 20 s grace.
  - The nav leg info now has `LegEndServerTime`.
  - Gameplay: use `LegEndServerTime - LegStartServerTime - LegSeconds` for `LegBehindAtArrival`.
  - On an AUTO leg this is 0.00-0.01 s, so one go-around is 20 s and never late.

**Refusal holes:**
- `SetDockOperator` returns false once `RefuseBerth` was called.
- `RefuseBerth` during a go-around (the third wave-off) or a bounce sets the controller to `Refused` at once, so nobody
  can take over and latch. A refused go-around still runs to 35 m, then holds.

**New: `void ForceDockLatch()`** (server). This is the arrival's 600 s safety net.
- It snaps the ship to the latched pose at the collar from any dock phase and fires `OnDockLatched` once.
- There is no contact, hit or kick.
- It is a no-op outside Docking, once Latched, or after `RefuseBerth`.

**Pod drift was too strong** (ThrusterRight Broken: 0.6 m/s sideways at HOLD; a held stick barely won).
- `BrokenPodDriftMs2` is now **0.07** (Dented: 0.035).
- Against it, the stick toward the good side is 0.4 x `BrokenPodStickScale` 0.5 = **0.2 m/s^2**.
- With the random drift `DriftAccelMs2` 0.05 on top, the worst net push back to centre is 0.08 m/s^2. A careful operator
  holds centre by holding the stick against the drift.
- Hands off, the drift settles at about 0.3 m/s.

**The lever's HOLD on the wire was -0.006 m/s** (the byte scale was 3.5/255), so a ship at HOLD crept outward. The
lever byte is now in 1/64 m/s steps with HOLD and every 0.25 click exact.

**200 ms ping: the operator's own client predicts the back-in [Decided by Claude, 18 Dec 2026].**
- Why: at 200 ms ping the operator saw their stick act about 400 ms late (the round trip plus the 0.1 s interpolation
  delay). Key-driven players overcorrected (+-1.3 m) and bumped 4 times. Slowing the ship enough to hide 400 ms would
  make the back-in dull for everyone else.
- How (cosmetic, operator only, server authoritative):
  - Every input the operator's client sends is kept for 1.5 s.
  - Each frame, on that client only, the newest interpolated snapshot is moved forward by (now + half the ping - the
    snapshot's time), up to 0.75 s. The replay uses the operator's own inputs from that window: the same stick, damping,
    pod and lever-lag model as the server.
  - The DOCK camera view, the dials and the panel's stick and lever all read this state (it is the nav render state).
  - It is recomputed from the newest snapshot every frame, so it reconciles to the server by itself. What the client
    can't know (the random drift, a cough, the server ignoring the lever after a bump) is corrected smoothly within one
    ping.
  - When prediction stops (a bump, the latch, a hand-off) the difference eases out over about 0.2 s, with no snap.
  - The snapshot now also carries the sideways velocity (4 more bytes while docking). `GetDockPredictionLeadSeconds()`
    shows how far ahead it runs; it is also on the dock debug line.
- Not predicted: contact and the bump (server only, so at high ping the BONK comes up to one ping after the view
  touched), and the host (no lag there). Other players see the normal interpolated snapshot.

### F7 build split and interface (gameplay-coder side, 18 Dec 2026)

**Where:** `Source/ToTheMoon/Docking/`. `UDockingControlComponent` on the game state holds the rules;
`ADockingStation` is the panel (a standing `APilotSeat`); `ADockStnLamp` is the cockpit repeater. Gameplay's numbers
are `FDockStationTuning` on the mission template (`DockStationTuning`, the CSV's `Docking.*` rows). They are copied
into a replicated copy at MissionStart. Gameplay only uses the nav's types for anything that reaches the nav
(`FShipDockInput`, `FShipDockAutoPlan`, `FShipDockContact`). The old placeholder link (`IDockingPhysicsLink`) is gone.

**What gameplay calls on the nav (server):**
- `SetDockOperator(Pawn)` and `ClearDockOperator(Pawn)`. The server polls the station's seated pawn at 10 Hz and calls
  them on a change.
  - If the nav has not taken a pawn that is still standing there, it retries once a second. It skips the retry while the
    nav still has them, or during Latched, Tug or Refused.
  - So after the 90 s fallback, the docker has to step away and step back to take control again (one new call).
- `StartAutoDocking(Plan, GameState)` is called when:
  - the 15 s hand-off countdown runs out (nobody has had control yet);
  - the 15 s hold runs out (the docker stepped away);
  - the 90 s manual timeout runs out (the docker keeps the station but loses control);
  - `OnDockAutoReady` fires (after a go-around);
  - someone runs `DockAuto`.
- `RefuseBerth(GameState)` in the wave-off handler on the last strike, unless the ship is TOWED.
- Debug: `DebugForceBump`, `DebugSetDockOffset` and `DebugJumpToGate`, from `DockBump`, `DockOffset` and `DockGate`.

**What gameplay listens to:**
- `OnDockPhaseChanged`, on every machine:
  - Approach to Turnaround plays Gibby's turnaround PA.
  - Leaving GoAround turns WAVE-OFF off.
- `OnDockContact`, server, Bump or HardDock only: counts the bumps for "Docking collar scuffed." and counts the hard
  docks for the "Docked! Firmly." PA.
  - The BONK plays on every machine from `GetLastDockContact().Serial`.
  - Nothing else: physics owns the hit, the kick and the jolt.
- `OnDockLatched`, server:
  - `UDockingControlComponent` records the results line (who docked her, closing speed, offset) and runs the go-around
    late hook.
  - `UArrivalSequenceComponent` starts the clunk at once, then the depot swap (`ExteriorSwitchSeconds - ClampSeconds`,
    1 s) and `AdvancePhase` (`DockingSeconds - ClampSeconds`, 4 s).
- `OnDockWaveOff`, server: strike +1, go-around +1, WAVE-OFF lamp, the buzzer and the depot PA. On the last strike,
  `RefuseBerth`.
- `OnDockAutoReady`, server: rolls the next attempt.

**The AUTO roll (server, F7D.5a):**
- An `FRandomStream` seeded per mission. `DockAuto seed N` fixes the seed.
- Every attempt draws four numbers: the outcome, Heavy, the zone and the side. A forced outcome (`DockAuto
  clean|bump|miss`) replaces only the outcome draw, so it doesn't shift later rolls.
- The odds come from the zone states when the attempt starts. `Severity` and `Zone` are filled for every plan; the nav
  reads them only for a HardDock.

**Arrival in F7 mode:**
- `UArrivalSequenceComponent` switches to back-in mode once it sees the nav's dock phase past None. It checks before the
  T+8 clunk, normally at the first 0.1 s step.
- In back-in mode there is no T+0.5 brake (it is stopped if it was already running) and no T+8 clunk.
- The `DockingSeconds` advance becomes "4 s after the latch".
- A stuck nav is docked anyway at T+600 s, with a warning.
- A nav that never leaves dock phase None (today's stub) runs the old 12 s timeline unchanged.
- The refusal stops the timeline without docking. `DockShip` does nothing once the berth is refused, so the jump to
  Payout leaves the ship out in space.

**What the station reads from the nav (any side):**
- `GetDockPhase` and `GetDockController`, for the lamps through `UDockingControlComponent::GetControl()`.
- `GetDockOperator`.
- `GetDockRangeM`, `GetDockClosingSpeedMs` and `GetDockOffsetM`, for the dials, ON CENTRE and TOO FAST (with the nav's
  `CleanMaxOffsetM`, `CleanMaxClosingMs` and `TooFastRangeM`).
- `GetDockStick` and `GetDockLeverMs`, for the stick and lever meshes when this machine is not the one flying, and to
  seed the local controls on a take-over.
- `IsDockRcsCoughing`: the stick shudders.
- `GetLastDockContact`: the BONK, and the lever back to HOLD after a bump.
- `GetDistanceToGateM`: the pilot line.
- The operator's machine sends `UShipNavComponent::SendDockInput` every frame while it has control, with the lever in
  the nav's `LeverStepMs` clicks between `LeverMinMs` and `LeverMaxMs`.

**Antenna:** gameplay reads the zone itself.
- Broken: the needles drop to rest and the HUD readout says the dials are dead.
- Dented: the needles jitter.
- The replicated numbers are never touched.

### F7D.9 Art needs (for the art-director brief)

- **The docking station** (`SM_DockStation_*`), about 70 x 110 cm, on the bulkhead's cabin face at Jake's spot:
  - the CRT monitor with a chrome bezel and the painted crosshair overlay on its glass
  - RANGE and CLOSING dials (F1 dial family; the CLOSING dial has green, amber and red zones)
  - lamps on `MI_Palette_Lamp`: YOU HAVE CONTROL, ON CENTRE, TOO FAST, and (revised 18 Dec) AUTO HAS CONTROL,
    WAVE-OFF, three strike lamps and BERTH CLOSED (the "only red blinks" rule holds: TOO FAST and BERTH CLOSED blink)
  - the RCS stick with a Hi-Vis knob
  - the IN / HOLD / OUT lever with detents
  - a header **DOCKING CONTROL** and a joke placard, for example "BACK IN SLOWLY. THE STATION IS BIGGER THAN US."
  - sockets for the monitor, the needles, the stick, the lever and the lamps
- **The DOCK camera pod:** a small chrome 60s camera on the aft face above the rear door, looking straight aft (it must
  clear the door's hazard ring and the D-rings).
- **Depot berth:** a docking collar with a high-contrast **target** that reads in low-res amber (a bold cross in
  concentric rings), and a light bar.
- **Approach gate:** two beacon pylons or a ring of lights, readable through the windshield at 300 m.
- **Windshield reticle** (`SM_FlightDeck_DockReticle`, FlightDeck brief section 11): now for lining up the gate, on
  the pilot's front pane.
- **Cockpit:** a DOCKING STN lamp (Signal Blue).
- **Sounds:** RCS puffs (muffled thumps), the parking beeper, the hand-off chime, a bump BONK-crunch, the RCS cough, the
  collar latch (the existing clunk), the turnaround PA; (revised 18 Dec) the wave-off buzzer, the depot's PA voice
  (wave-off and berth closed), AUTO's over-eager RCS (a stutter of puffs).
- **Results card:** a red **BERTH REFUSED** stamp, the TOWED stamp's sibling.
- **The stage 9 lever's reserved spot** was on this side of the bulkhead. The docking station takes Jake's spot; stage
  9's spec re-picks the lever's place.

### F7D.10 Tests (2-player PIE, listen server + 1 client; the client docks at least once; then 200 ms and 2 % loss)

- [ ] Host flies the approach, client mans the station: the hand-off chime and YOU HAVE CONTROL on both screens; the
  client backs in cleanly; clunk, depot, unload; no docking money lines, no strikes.
- [ ] Client comes in at 1 m/s: a bump on both screens, a Light EngineBay hit (Dented on the bill), no fee, loose crates kicked toward
  the door, the ship 8 m out; then a clean dock.
- [ ] 1.5 m off to port: the port pod takes the hit.
- [ ] Nobody at the station: a 15 s countdown, AUTO HAS CONTROL, AUTO backs in; no docking fee on the statement.
- [ ] `DockAuto bump`: a hard dock: the hit, **no bump fee** on the statement, the kick toward the door, then the latches catch without a
  second contact; clunk, depot, unload.
- [ ] `DockAuto miss` twice: WAVE-OFF, the mild kick toward the rear door, the go-around to 35 m, strike lamps 1 and 2 on both
  screens; the client mans the station during the second go-around and docks clean; strikes stay lit, no refusal.
- [ ] `DockAuto miss` three times (or `DockRefuse`): BERTH CLOSED, the depot PA on both machines, about 6 s later Payout
  with no contract pay, hazard pay kept, every crate aboard Undelivered at its forfeit fee ("returned to sender"), no
  tow fee, the BERTH REFUSED stamp, SEE ME. On a passenger run: fares refunded, shore leave skipped, each passenger
  aboard billed `LeftAtGateFee` 500 and each bag aboard its forfeit fee.
- [ ] Go-around hook, no field on the leg: `DockAuto miss` once, then `DockAuto clean`: no late fee. `DockAuto miss`
  twice, then clean: one late fee (150) at contact. Dock by hand slowly (80 s in the back-in): no late fee. A run already
  charged late in Cruise is not charged again.
- [ ] `ShipDamage Antenna Broken` and `ShipDamage ThrusterPort Broken`, then `DockStatus`: the odds read 45 / 50 (miss
  20 + 15 + 10, bump 40 + 10); a forced bump hits the port pod and is Heavy 3 times in 4 over repeated tries.
- [ ] Hull near 0, `DockAuto bump` with a Heavy hit: TOWED, TUG HAS CONTROL, the tug docks; no refusal possible after.
- [ ] Operator steps away mid back-in: the ship holds; someone else takes over within 15 s: AUTO never starts.
- [ ] Too fast at the gate: AUTO brakes hard (a kick), turnaround, back-in.
- [ ] AUTO on all the way with nobody at the station: approach, turnaround and AUTO back-in (about 20-40 s longer than
  today's 12 s docking, plus about 20 s per go-around); run it 10 times on a healthy ship with the log on: the outcomes
  match the odds roughly, and the same seed gives the same outcomes.
- [ ] `ShipDamage ThrusterStarboard Broken`: the back-in drifts to starboard; `ShipDamage Antenna Broken`: dials dead,
  camera fine; `ShipDamage EngineBay Holed`: the stick coughs.
- [ ] Solo: AUTO approach, walk to the station during the turnaround, dock by hand.
- [ ] Lag: the client's stick and lever at 200 ms feel heavy but not jumpy; no snap of the stars at contact.
- [ ] Break it: two players grab the station at once; the operator drops mid back-in; `MissionStart` mid back-in;
  `DockNow` mid back-in or mid go-around; `MissionStart` during the 6 s refusal; a client mans the station in the same
  tick as the third miss (the miss wins, or the take-over wins, but never both); a spacewalker still clipped on at the
  turnaround.

### F7D.11 Calls made (18 Dec 2026, Claude while Jake was away; change any)

1. Docking is three legs: the pilot flies the approach through a gate, AUTO turns the ship tail-first, the docking
   station backs it in. AUTO is no longer forced on at Docking start.
2. The station is a standing post at Jake's spot: a rear camera monitor (the Hull-O-Vision tech, a new DOCK camera),
   RANGE and CLOSING dials, three lamps, a translate stick and an IN / OUT lever, on the pilot seat's keys.
3. **Fallbacks (Jake's call, 18 Dec 2026: "No fee but instead it's opportunity to fail the mission or damage the
   ship").** No AUTO docking fee. AUTO takes the back-in if nobody mans the station for 15 s, the operator leaves for
   15 s, or there is no clean contact 90 s after the hand-off, and each AUTO attempt is a roll: clean, a hard dock (the
   bump's damage and kick, no fee, then it latches) or a miss and a 20 s go-around. The outcomes, the damage modifiers,
   the hard dock that still latches and the 3-strike limit are Claude's (F7D.5a); economy-designer set the numbers
   (miss 20 %, bump 40 %, Heavy 1 in 2 or 3 in 4 damaged, antenna Broken +15; the CSV's `Docking.*` rows). A person can
   take over at any moment. An AUTO approach is free, and so is AUTO braking an overspeed at the gate.
4. Clean contact is at most 0.6 m/s and 0.6 m off. A bump bounces the ship back and costs a hit on the engine bay (or
   the pod on the offset side) and a kick toward the door, **no fee** (economy-designer retired `DockingBumpFee`,
   18 Dec 2026, rule D5). This replaces the dent at the nose.
5. Damage hooks: a broken pod drifts the back-in, a broken engine bay makes the RCS cough, a broken antenna kills the
   dials; the same three zones worsen AUTO's odds (F7D.6). The docking station takes the spot reserved for the stage 9
   lever.
6. **What "fail the mission" means (Jake's call that docking can fail it; the details are Claude's, F7D.5b).** AUTO's
   third miss closes the berth: the run ends early with no contract pay, fares refunded, hazard pay kept, everything
   aboard returned to sender with its existing fine (crates and bags their forfeit fee, passengers `LeftAtGateFee` 500;
   economy-designer's numbers), no tow fee, a BERTH REFUSED stamp and SEE ME. It is a failed contract, not a game over: the
   run still goes to Payout. TOWED overrides it (the tug always docks).
7. **No bump fee, by AUTO or by hand [Decided by Claude, following Jake's "no fee", 18 Dec 2026; the manual half by
   economy-designer, rule D5].** A bump costs only its hit and its kick. AUTO also costs time and the refusal risk.
8. **The go-around hook (adopted by economy-designer, 18 Dec 2026).** At contact, 20 s per AUTO go-around is added and
   the late check runs again, on every run with a docking. Time spent docking by hand never counts.
9. **A refusal wins over a late TOWED [Decided by Claude, 18 Dec 2026, after the retest].** The refusal freezes the
   repair bill, so the hull cannot reach TOWED during the 6 s before Payout (nothing hits the ship at the berth anyway;
   only a debug command can). The refusal's returned-to-sender fines stand. TOWED still overrides a refusal that comes
   while the ship is already towed (the tug never misses). The `FinishRefusal` TOWED re-check stays as a guard.
10. **The DOCK chime plays on the hand-off ("YOU HAVE CONTROL"); the latch keeps the existing clamp clunk**
    [Claude, 18 Dec 2026]. To revisit by ear in a playtest, with the beeper rate and the volumes.

### F7D.12 Open questions for Jake

None blocking. To react to in play:
1. Should the turnaround be the pilot's job (yaw the ship round by hand) instead of AUTO's? The spec gives it to AUTO so
   the hand-off has a clear moment and a solo player has time to walk aft.
2. Is a refused berth the right weight for "fail the mission": no pay and the cargo returned, but still a results screen
   and the next mission? Or should it be harsher (a reputation hit once reputation exists, a fine for the wasted berth)?
3. ~~Should an AUTO hard dock also bill the 150 bump fee?~~ Decided (F7D.11 call 7): no bump fee at all, by AUTO or by
   hand.
4. Is 1 in 8 refusals on a ship nobody repaired the right sting for solo players, or should a solo crew get gentler
   odds (for example 4 strikes)?

## F7a spec: damage changes flying (game-designer, 18 Dec 2026)

**Status: spec only, nothing built.** The other half of F7 (the docking half is "F7 spec: docking from the docking
station" above, being built on `claude/f7-docking`; this section does not change it). It turns the F3 table's "Effect
while damaged" column into flying: a broken pod pulls, a holed engine bay caps the throttle and coughs, junk blinds the
windshield. Everything reuses what is built: the F3 zones and states, the F1 nav sim (`UShipNavComponent`, server,
30 Hz, not Chaos), the F2 felt motion (`KickAllLoose`, the gravity tilt), the F5 junction box, the F6b outside jobs and
the F6d Hull-O-Vision. Calls are marked **[Decided by Claude while Jake was away, 18 Dec 2026]**. Numbers marked
PLACEHOLDER are for physics-netcode to tune; money is economy-designer's.

### F7a.1 The player fantasy

"She's pulling left!" The pilot leans on the yoke with both hands while the whole cabin tilts a little and the coffee
cart rolls slowly to port. A spacewalker straightens the bent pod, it fires up with a bang, and the ship lurches the
other way because the pilot was still holding it over. In the back, the engine coughs every few seconds, everyone
lurches, and someone is smacking a box marked DO NOT SMACK. Each failure has a fix, and the fix lives in someone
else's hands.

### F7a.2 The smallest fun set [Decided by Claude while Jake was away, 18 Dec 2026]

| Zone and state | What changes in flight | Who fixes it, where |
| --- | --- | --- |
| Thruster pod **Broken** (Dented: half) | The ship pulls toward that side; turning away from it is weaker | Spacewalker, F6b pry bar and wrench |
| Both pods Broken | No pull, but every turn is slow and heavy | Two spacewalkers, or one twice |
| Engine bay **Holed**, or **on fire** | Top speed capped below cruise; the engine coughs (sputters) and everyone lurches | Inside, F5.6 junction box (wrench or smack); the fire first |
| Nose: junk, or a taped-over pane | The pilot can't see through part of the glass | Spacewalker, F6b scraper (junk); the tape stays until F6 rivets |
| Antenna | **No new flying effect** (F4's radar static and F7D's docking already cover it) | Spacewalker |

Left out on purpose: Dented engine bay, Dented nose glass (a crack decal only, as built), cabin and hold zones (they
leak and loosen cargo, F5), and any effect on Ascent (the ship always launches fixed). Effects run in **Flight** and in
the Docking **approach** (F7D leg 1); the turnaround and the back-in are F7D's.

### F7a.3 Thruster pull

**What the pilot feels:**
- A Broken pod adds a steady yaw toward its side: about **4 deg/s** PLACEHOLDER (Dented: 2). To fly straight the pilot
  holds the yoke about **35 %** PLACEHOLDER toward the good side (Dented: about 15 %). Let go and the ship curves into the
  lane wall in about **12 s** PLACEHOLDER from the centre (a wall bump, the F1 kick).
- Turning **away** from the broken side is weaker: the turn rate that way is **x0.7** PLACEHOLDER.
- **The lean (the comedy):** since A / D bank and the yaw follows the bank, holding the ship straight means a steady
  bank of about **8 degrees** PLACEHOLDER. Through F2's gravity tilt the whole cabin leans the same way for as long as the
  pod is broken: cups and the coffee cart roll to the low side, unbelted passengers sway, loose crates creep on a slick
  floor. Nothing is thrown; it just slowly ends up on one side.
- **Both pods Broken:** the pulls cancel, but all turn rates are **x0.6** and the response lag goes from 0.9 s to
  **1.4 s** PLACEHOLDER: dodging is like steering a barge.
- **The fix lands:** when a spacewalker finishes the pod (F6b), the pull stops within **0.5 s** with a bang from that
  side. A pilot still holding the yoke over now swings the ship the other way (the F1 hard-manoeuvre kick if they
  overdo it). The THRUSTER lamp goes out and Gibby says "Port thruster back online!" so the pilot hears it coming.

**AUTO:** copes and stays on schedule, but sloppily. It holds the same lean, and it **weaves**: about +-15 m across the
lane with a 6 s period PLACEHOLDER, so the course ball rocks and the cabin sways gently side to side (under `CalmG`,
no kicks: loose carts roll back and forth). A pilot holding a steady line is kinder to the cargo than AUTO, and AUTO
still never dodges. Both pods Broken: AUTO flies at cruise speed with the heavy turns (no change to its line).

**Co-op:** the pilot fights the pull while a spacewalker fixes the pod. That spacewalker feels the ship's turn as a push
(outside bodies get the felt push, F1 point 4), so the pilot is asked to fly gently while holding a turn: the shouting
is the point. Solo: put AUTO on (it copes), go out and fix it.

**Console:** the THRUSTER L and R lamps (the F3 table's "warning lamp only"): amber steady for Dented, red steady for
Broken. The pilot panel line: "Port thruster out: she pulls left."

### F7a.4 Engine bay: throttle cap and sputter

**What the pilot feels** (engine bay **Holed** or **on fire**; Intact, Dented, Patched and Fixed fly normally):
- **Cap:** the top speed is **100 m/s** PLACEHOLDER (AUTO's cruise is 120, full throttle 200). The throttle quadrant gets
  a lit **red line** at the cap and an amber **ENGINE LIMIT** lamp. The lever still moves past the line, but the ship
  goes no faster.
- **Sputter:** every **8-14 s** PLACEHOLDER (server's mission random stream) the engine cuts for **0.5 s**: the speed
  target drops about **20 m/s** for that moment and the felt push gives one `KickAllLoose` **toward the nose** (about
  **60 cm/s** PLACEHOLDER, under the Light hit's 90), then a smaller one aft (about **40**) when it catches. The cough
  and bang sound, a black puff from each pod nozzle (seen from outside and at the corners of the DOOR camera; TAIL looks forward and cannot see the nozzles [Claude, 18 Dec 2026]), the cabin lights dip. Unbelted passengers get
  the existing `Kick`.
- **Past the red line:** with the lever above the cap, the sputters come every **4-7 s** and last **0.8 s**. Pushing a
  sick engine makes it worse, and gains nothing: the pilot's lesson.
- **Reseat the box:** the moment the F5.6 junction box is Patched (wrench, or a lucky smack), the cap and the sputter
  stop, the red line goes dark and the pilot can floor it to catch up on the schedule. A fire put out while the box is
  still Holed keeps the cap (the box, not the fire, is the engine's problem).

**AUTO:** flies at the cap and never pushes past the red line, so it sputters at the normal rate. AUTO is not worse
here: it is the steady option. Sputters kick whoever is flying (they are damage, not manoeuvres, so F1's "AUTO never
kicks" does not cover them). With the cap below 120 m/s AUTO falls behind its own rails (physics-netcode: AUTO flies at
the lower of cruise speed and the cap, and the schedule does not move).

**Co-op:** the classic pair: one smacks the box (50 % ZAP) or fetches the wrench while the pilot nurses the throttle and
calls each cough. Solo: AUTO on, walk aft, smack it.

### F7a.5 Blind windshield

What is built: up to two junk pieces (tray, tape, foil; F4.7) stick on the nose glass, a Holed nose can be taped over
(F5d's taped windshield), and the F6b scraper peels junk off from outside. Being blind is already visual: F7a adds no
fog or shader, only where the junk sits and ways to see round it.

**What the pilot feels:**
- **Junk lands on the pilot's side** [Decided by Claude while Jake was away]: the first piece over the pilot's front
  pane, where the reticle is (so the F7D approach gate is also hard to line up); the second over the pilot's side pane.
  The copilot's pane stays clear. If the built junk placement differs, move the pieces to these spots.
- Rocks come out from behind the junk late: the radar and the spotter matter more.

**Ways to see round it:**
1. **The copilot seat** becomes the eyes: a clear pane and a clear job ("rock, two o'clock, big one!").
2. **Hull-O-Vision NOSE camera** [Decided by Claude while Jake was away]: a fifth mount, **5 NOSE**, in a small chrome
   pod under the nose cone, looking straight ahead (the F6d tech: amber, low-res, about 10 fps, only drawn within
   4.5 m of the monitor, which is on the pilot's console). The selector's AUTO channel shows NOSE in Flight while there
   is junk or tape on the pilot's glass and nobody is outside (a spacewalker still wins the AUTO channel). Flying by a
   grainy TV is worse than a window and better than nothing. The knob still cycles 1-5 by hand.
3. The course ball and the radar were never blind.

**AUTO:** not affected at all (it flies by instruments). So with junk on the glass AUTO is the safe choice, but it still
never dodges. That is the trade-off for a solo player.

**Co-op:** a spacewalker scrapes the junk while the pilot flies gently and the copilot calls the rocks. Solo: AUTO, or
fly by the NOSE camera.

### F7a.6 Co-op: 1, 2, 3 and 4 players

| Crew | How it plays |
| --- | --- |
| **1** | AUTO copes with all three (weaving, capped, blind), so a solo player puts AUTO on and goes to fix things: the box inside first (quick), then a spacewalk for a pod or the junk if there is time before Arrival. |
| **2** | The pilot fights the pull or the cough; the other fixes. The smack-the-box job and the pod job pull them apart: one inside, one outside, nobody at the yoke unless AUTO is on. |
| **3** | Pilot, a fixer inside, a spacewalker or a copilot calling rocks through the clear pane. |
| **4** | Pilot, copilot as the eyes, one on the box and fires, one outside on the pod or the junk. |

**Join late:** flying effects come from the replicated zone states and nav state, so a late joiner feels the lean and
the coughs at once. **Drop:** a pilot who drops leaves the ship as F1 does (AUTO as it was; without AUTO a broken pod
curves it into the wall faster: that is the warning for the crew).

### F7a.7 Money and the late fee (for economy-designer)

- **No new money.** Damage is billed as today (F3 prices). The pull and the coughs cost through what they knock over
  (crate dents, spilled cups, passenger moods) and through time.
- **The cap and the late fee.** The late fee is checked at the end of Cruise on a field leg (20 s grace + 5 s per
  damaging field hit), and again at the contact for AUTO's go-arounds. A capped engine loses time: on the cargo field
  leg, an engine bay holed at the field's entry (1,200 m) and never fixed leaves 9,600 m at 100 m/s instead of 120: about
  **16 s** behind; on the passenger leg about **22 s**. Both are inside the 25 s grace that the hit itself added, so
  **AUTO with a broken engine and nobody fixing it is never late on its own (keeps D20)**, but it has used up the slack:
  a crew that also crawls through the field, or takes a go-around at the dock, is late. Reseating the box quickly and
  flooring it wins the time back. Economy-designer: check this with the sim, and lower the cap's effect (raise the
  PLACEHOLDER cap) rather than add a new grace if D20 breaks.
- **The pull:** AUTO stays on schedule; a pilot fighting the pull may be slower (their choice). No hook.
- **The junk:** no time effect.
- **Sputter kicks:** about 6-10 per minute of capped flight PLACEHOLDER, each a small kick toward the nose: check the
  crate dent and the passenger mood cost in `damage_sim.py` (they should sting a crew who leaves the box for the whole leg,
  about the price of a reseat, not more).

### F7a.8 Build split

**physics-netcode** (most of it, in `UShipNavComponent::StepSim`, server):
- per-zone flying modifiers read from `UShipDamageComponent` each step: the pod yaw bias and the weaker turn away, the
  both-pods turn scale and lag, the speed cap, the sputter timer and its speed dip (mission random stream)
- the felt motion for the sputter (two `KickAllLoose` kicks and the `Kick` to passengers) and the lean through F2's
  gravity tilt; the same pushes reach bodies outside
- AUTO's compensation: hold the lean, the weave, fly at the lower of cruise and the cap
- the fix moment: the pull ends within 0.5 s
- a small replicated `FlyDamage` state (cap on, sputtering now, pull side) for lamps and sounds on every machine
- tuning: a new `FShipFlyDamageTuning` on `FShipNavTuning` (every PLACEHOLDER above)
- debug (not in Shipping, server-run): `NavFlyDamage [server]` (prints the current modifiers: pull deg/s, turn scales,
  cap, next sputter), `NavSputter [long]` (cough now), `NavFlyDamageOff on|off` (turn the effects off for A/B tests).
  States are set with the existing `ShipDamage <Zone> <State>`.

**gameplay-coder:**
- console lamps THRUSTER L / R and ENGINE LIMIT, the throttle quadrant's red line, all from the replicated state
- the pilot panel lines, Gibby's "back online" PA lines, the Next step hints ("Engine coughing: reseat the junction box
  in the engine bay")
- the cough, bang and pod-back-online sounds; the nozzle puff and light dip triggers
- the **5 NOSE** hull camera: a new `AHullCamMount` channel, the selector's 1-5 cycle and the AUTO channel rule
- the junk pieces' spots on the pilot's panes (if the built placement differs)
- the HUD nav debug line gains "pull L 4 | cap 100 | cough 3.2 s"

**pipeline-artist** (from an art-director brief): the NOSE camera pod, the throttle quadrant red line and the ENGINE
LIMIT lamp, `NS_EngineCough` (a black puff at the nozzle), the sounds (cough-bang, thruster relight bang).

**editor-operator:** the NOSE mount in both test levels; the 2-player tests.

**economy-designer:** F7a.7.

**Stages, each testable on its own:**
- **F7a-1 Thruster pull** (physics-netcode; the lamps gameplay-coder): `ShipDamage ThrusterLeft Broken` and fly.
- **F7a-2 Engine cap and sputter** (physics-netcode; lamps, red line, sounds gameplay-coder).
- **F7a-3 Blind windshield** (gameplay-coder; pipeline-artist the pod; editor-operator the mount).
- **Smallest version worth playtesting:** F7a-1 + F7a-2 on a cargo field leg with 2 players: one flies a pulling,
  coughing ship through the rocks while the other smacks the box and then goes out for the pod.

### F7a.9 Tests (2-player PIE, listen server + 1 client; the client pilots at least once; then 200 ms and 2 % loss)

- [ ] `ShipDamage ThrusterLeft Broken`, client pilots: the ship yaws left hands-off and reaches the wall in about 12 s;
  holding about 35 % right flies straight with a steady lean; a cup and the cart roll to the low side on both screens.
- [ ] Turn right vs left at full yoke: the turn away from the broken side is slower. `ThrusterLeft Dented`: half the pull.
- [ ] Both pods Broken: no pull, slow heavy turns.
- [ ] A spacewalker fixes the pod while the pilot holds the yoke over: the bang, the lamp out, the ship swings the other
  way; the spacewalker feels the turn's push while the pull is on.
- [ ] AUTO with a Broken pod: on schedule, the lean, the weave on the course ball, no kicks.
- [ ] `ShipDamage EngineBay Holed`: ENGINE LIMIT lit, the red line, top speed 100 m/s; a cough every 8-14 s with a kick
  toward the nose and a smaller one aft on both screens; past the red line the coughs come faster.
- [ ] Reseat the box with the wrench mid-cough: the cap and the coughs stop at once; floor it.
- [ ] Engine bay on fire and Holed, fire put out, box still Holed: the cap stays.
- [ ] AUTO on a field leg with the engine bay holed at the field's entry and never fixed: Cruise ends inside the grace,
  no late fee (log the seconds behind).
- [ ] `NavJunk tray` then `NavJunk foil`: the pieces cover the pilot's front and side panes, the copilot's pane is clear;
  the hull cam's AUTO channel shows 5 NOSE; with someone outside it shows them instead.
- [ ] Lag: at 200 ms the client pilot's held-over yoke against the pull feels steady; a cough's kick lands the same on
  both machines.
- [ ] Break it: a pod fixed and broken again in the same second; `MissionStart` mid-cough; the pilot leaves the seat with
  AUTO off and a pod Broken; `NavFlyDamageOff on` restores today's flying exactly.

### F7a.10 Calls made (18 Dec 2026, Claude while Jake was away; change any)

1. The smallest set: pods pull (and both broken is sluggish), a holed or burning engine bay caps the speed and coughs,
   junk blinds the pilot's side of the glass. No new effect for the antenna, the cabin, the hold, Dented engine bays or
   cracked glass.
2. The pull's comedy is the lean: flying straight means a steady bank, and the cabin tilts with it (F2).
3. AUTO copes with all three: it weaves with a broken pod (rough on the cargo, on schedule), flies at the cap and never
   past the red line, and ignores junk. It still never dodges.
4. Pushing the lever past the red line makes the engine cough more, never faster.
5. Reseating the junction box ends the cap and the coughs; putting out the fire alone does not.
6. Junk lands on the pilot's side; the copilot's pane stays clear; a fifth hull camera, 5 NOSE, lets the pilot fly by TV.
7. The cap is set so AUTO with an unfixed engine is never late on its own (D20 holds), but it uses up the slack.

### F7a.10a Known limits after the 2-player test (18 Dec 2026)

- The lean (13-15 degrees, 0.22 g sideways) barely moves loose cups (1 cm) or an unsecured cart (15 cm, then stops); a
  secured cart never moves. The "things roll to the low side" comedy is weak. Next tuning pass (physics-netcode): check the
  felt-motion calm threshold and the cup and cart friction against the steady lean. Left for Jake's feel check (F7a.11 Q1).
- The test levels have no cabin point or spot lights, so the cough's light dip has nothing to dim. Art follow-up: add
  cabin ceiling lights tagged `CabinLight`.
- The cough puffs are faint against black space on the DOOR feed.
- Measured: hands-off with a Broken pod reaches the wall in 9.4 s on average, always on the broken side (undamaged 13.7 s,
  random side). The capped AUTO leg ends 12 s (cargo) and 17 s (passenger) behind, no late fee.

### F7a.11 Open questions for Jake

None blocking. To react to in play:
1. Is a whole-flight cabin lean from one broken pod funny, or annoying after a minute? (Fallback: a smaller bank, or the
   pull fixed by yaw alone with no lean.)
2. Is the NOSE camera too much help when the glass is blind, or not enough?
3. Should leaving the engine broken make a crew late on its own (a sharper reason to fix it), instead of only using up
   the slack?

### F7a build split and interface (physics-netcode, 18 Dec 2026)

**The interface (every machine; `Source/ToTheMoon/Flight/ShipFlyDamageTypes.h`, `UShipNavComponent`):**
- `const FShipFlyDamageState& UShipNavComponent::GetFlyDamageState()`: a replicated block of its own (not in the nav
  snapshot), written by the server every step:
  - `bActive` (Flight or the docking approach, and not `NavFlyDamageOff`), `bDebugOff`;
  - `PullSide` (`EShipPullSide` None / Left / Right / Both), `LeftPod` / `RightPod` (`EShipPodFlyState` Working / Dented /
    Broken; Left = port = ThrusterLeft), `PullDegS` (+ = right);
  - `bCapOn` and `CapSpeedMs` (the ENGINE LIMIT lamp and the red line), `CapLeverFraction` (0..1: the lever position
    that asks for the cap, from the min speed in Flight, 0 in the docking approach; 1 without a cap), `bOverRedLine`;
  - `bCoughing`, `CoughSerial`, `bCoughLong`, `CoughServerTime`, `NextCoughServerTime`;
  - `RelightSerial`, `bRelightLeft`, `RelightServerTime`; `bAutoWeave`.
  - The pod and cap fields follow the zone states in every mode (lamps on the pad too); they change the flying only while
    `bActive`.
- Events (`BlueprintAssignable`, fired on the server at once and on clients from the replicated block):
  `OnEngineCough(bool bLong)`, `OnEngineCatch()` (also when a reseat, a mode change or a mission reset ends a cough),
  `OnThrusterBackOnline(bool bLeft)` (only in Flight or the approach, never at a mission reset or the yard). Clients fire
  a cough or a relight only if its server stamp is under 2 s old, so a late joiner replays no old cough, catch or PA;
  `OnFlyDamageChanged()` (a lamp field changed; it does fire for a joiner, to set the lamps).
- `FString BuildFlyDamageSummary()`: "pull L 2.0 | cap 105 | cough 3.2 s | AUTO weave"; the nav HUD line already shows it.
- `const FShipAutoWeavePath& GetAutoWeavePath()` (server): AUTO's scripted path, for the asteroid re-aim.
- Tuning: `FShipNavTuning::FlyDamage` (`FShipFlyDamageTuning`), on the mission template's `FlightTuning`.
- Debug (server, not in Shipping; `AToTheMoonPlayerController` forwards them): `NavFlyDamage [server]`,
  `NavSputter [long]`, `NavFlyDamageOff on|off`. States: `ShipDamage ThrusterLeft Broken`, `ShipDamage EngineBay Holed`.

**Who runs what:** the server's nav sim (30 Hz, `UShipNavComponent::StepSim` then `StepFlight`) reads the zones each
step, applies the pull, the turn scales, the cap and the cough, and flies AUTO's weave. The pose goes out in the nav
snapshot as before (clients interpolate it, so the lean and the weave need nothing new on clients). The cough kicks are
server physics (`AShipInteriorVolume::KickAllLooseAs`, kind `Sway`, with a camera jolt that replicates). Lamps, sounds,
lights, lines and the PA are gameplay-coder's, from the block and events.

**How it flies (the numbers are the knobs below):**
- **Pull:** a yaw bias toward the worse pod (net share = right minus left; Broken 1, Dented 0.5), faded in and out over
  0.4 s (a fix ends the pull inside the spec's 0.5 s). Turning against the pull (yoke and bank turn together) is x0.7.
- **The lean:** while a pod pulls, the bank settles where the yoke holds it (the self-level stays on with the yoke held,
  37 degrees of bank per full yoke), so a part-held yoke is a steady lean. Measured in a sim of the built model:
  - Broken: 36 % yoke flies straight with 13 degrees of bank (0.14 g in the cabin: the cart and cups roll, crates
    stay); hands off, the ship reaches the lane wall in 8.4 s from the centre.
  - Dented: 18 % yoke with 6.5 degrees of bank; hands off, 11.6 s to the wall.
- **Both pods Broken:** no pull, every turn x0.6, response 1.4 s (Dented + Broken: halfway).
- **Cap:** the real throttle (not the lever) is held to the cap, so every machine's felt fore/aft follows it.
- **Cough:** every 8-14 s while capped (4-7 s and 0.8 s with the lever past the red line; a lever pushed past the line
  pulls the next cough in). The speed target dips 20 m/s for the cough (never the speed itself). Kicks: 60 cm/s toward
  the nose at the cut, 40 aft at the catch; passengers `Sway`; not through `NotifyFeltKick`. AUTO coughs too.
- **Reseat:** the cap ends and a running cough stops at once (no catch kick; `OnEngineCatch` still fires). A fire put out
  with the box still Holed keeps the cap.
- **AUTO:**
  - It flies at the lower of cruise and the cap. With the cap under the rail's speed it leaves the rail (logged); the
    schedule does not move.
  - With one pod pulling, in Flight, AUTO flies a scripted path by route distance: a critically damped return to the
    rail plus a ±15 m sine (Broken; Dented half), 6 s a cycle, grown in over one cycle, and a 12 degree lean plus 5
    degrees into each weave turn.
    - On the rail it stays on schedule; off the rail (after a jolt, or capped) it weaves about the centre line.
    - Peak bank 17 degrees x `AutoFeltScale` = 0.09 g: under `CalmG`, so loose bodies stay asleep and nothing is kicked.
    - A rock's jolt restarts the path from the jolted ship with the jolt built in as a smooth swing (about 8 m and
      2.6 degrees for a Heavy hit, gone in a few seconds; `AutoWeaveJoltSeconds`), so it is felt and the path stays
      scripted.
    - A fixed pod gets a return path (no weave) back to the rail.
  - Both pods Broken: no change to its line (the rail, or its normal steering with the heavy turns).
  - In the docking approach AUTO trims the pull out and holds the lean (no weave: it lines up on the gate).
- **Re-aim (Economy D31):** each asteroid re-aim snapshot carries the path and AUTO's speed model
  (`FAsteroidAimSnapshot::Weave`, an `FShipAutoWeaveAim`: one bit when there is no path, 16 floats when there is).
  While it is active, crossers are aimed at the path's offset at their crossing point, timed along the path (the nose
  distance, AUTO's speed easing to its target, the next known cough's dip), on the server and on every client.
  - Every new path (a weave starting, a pod fixed, a re-anchor, a rock's jolt) adds a path-change snapshot
    (`bPathChange`, at most 16 a field): every crosser already turned and still ahead turns again toward the new path.
    So rocks aimed at the old line follow the new one, and neither the weave nor its end is a dodge.
- **Outside bodies:** spacewalkers already get the nav's felt push (`GetFeltPushWorldCmS2`), so the lean that holds a
  pulling ship straight pushes them sideways (0.14 g at a Broken pod). Grip break stays off on AUTO, as before.
- **200 ms:** nothing new on the input path. The held yoke goes out about 30 times a second and the pull is constant, so
  a steady hold flies steady at any ping; input older than 0.5 s still counts as hands off.

**Differences from the spec (physics-netcode calls, 18 Dec 2026; change the knobs if play says otherwise):**
1. **Pull 2 deg/s, not 4.** With F1's yoke (A / D bank, and the yaw follows the bank) a pull of 4 needs about 36
   degrees of bank to hold straight (0.36 g: crates slide, passengers sway). The spec's 35 % yoke and steady lean fit 2.
   - The wall comes in 8.4 s, not 12.
2. **The lean is 13 degrees of bank, not 8.** 8 degrees is only 0.09 g in the cabin, under `CalmG`, so nothing would
   roll. 13 degrees is 0.14 g: the cart and cups roll, crates stay put.
3. **Nothing moves under AUTO.** AUTO's weave stays under `CalmG`, as the spec asks, so the loose carts do not roll back
   and forth: only the course ball and the camera rock. Raise `AutoWeaveBankDeg` to about 8 if the carts should roll.
4. **Economy numbers:** cap 105, passengers `Sway`.

**Tuning (`FShipFlyDamageTuning`, starting values):**

| Knob | Value | What it does |
| --- | --- | --- |
| `PullBrokenDegS` | 2.0 | yaw toward a Broken pod (deg/s) |
| `PodDentedShare` | 0.5 | a Dented pod pulls this share |
| `TurnAwayScale` | 0.7 | turning against the pull |
| `PulledBankDegPerYoke` | 37 | the lean: steady bank per full yoke while a pod pulls (lower = more lean) |
| `BothBrokenTurnScale` | 0.6 | all turns, both pods Broken |
| `BothBrokenResponseSeconds` | 1.4 | turn response, both pods Broken (normally 0.9) |
| `PodShareSlewSeconds` | 0.4 | the pull comes and goes over this |
| `AutoLeanDeg` | 12 | AUTO's steady bank (Broken; Dented half) |
| `AutoWeaveAmplitudeM` | 15 | AUTO's weave half-width (Broken; Dented half) |
| `AutoWeavePeriodSeconds` | 6 | one weave cycle |
| `AutoWeaveBankDeg` | 5 | extra bank into each weave turn |
| `AutoWeaveFadeInCycles` | 1 | the weave grows in over this |
| `AutoWeaveReturnSeconds` | 2 | AUTO's path back to the rail (time constant) |
| `AutoWeaveJoltSeconds` | 1.4 | a rock's jolt swings AUTO's path over about this long (longer = a bigger swing) |
| `EngineCapSpeedMs` | 105 | CSV `Flight.EngineCapSpeedMs` |
| `RedLineMarginMs` | 2 | lever this far above the cap = past the red line |
| `CoughMinSeconds` / `CoughMaxSeconds` | 8 / 14 | CSV `Flight.CoughMinSeconds` / `CoughMaxSeconds` |
| `CoughSeconds` | 0.5 | a cough's length |
| `RedLineCoughMinSeconds` / `RedLineCoughMaxSeconds` / `RedLineCoughSeconds` | 4 / 7 / 0.8 | past the red line |
| `CoughSpeedDipMs` | 20 | CSV `Flight.CoughSpeedDipMs`: the speed target's dip |
| `CoughKickNoseCmS` / `CatchKickAftCmS` | 60 / 40 | the two kicks |
| `CoughKickSpreadCmS` | 8 | random extra per body |
| `CoughCameraJolt` / `CatchCameraJolt` | 0.35 / 0.2 | camera jolt on every screen |
| `bCoughPassengerSway` | true | CSV `Flight.CoughPassengerSway` = 1 |

`NavFlyDamageOff on` makes every modifier neutral: the pull fades out in 0.4 s, AUTO's path returns to the rail, and
from then on the flying is today's bit for bit (scales exactly 1, the pull exactly 0).

### F7a build notes: gameplay-coder side (18 Dec 2026)

Reads physics-netcode's replicated `UShipNavComponent::GetFlyDamageState()` and events; nothing here changes the flying
or the money (no bill line, `CheckLateArrival` untouched).
- **Lamps** (`AFlightDeckConsole`, every machine): THRUSTER LEFT / RIGHT tiles (off, amber Dented, red Broken, steady)
  and ENGINE LIMIT, 1.5x tiles in one column (ENGINE LIMIT on top) on the hood face between the course ball and the
  radar (build_f7a.py's spots; optional console
  sockets `Lamp_ThrusterL`, `Lamp_ThrusterR`, `Lamp_EngineLimit`). The red line sits on the quadrant top's arc centre and
  turns like the lever to where the lever gives the cap (the replicated `CapLeverFraction`, about 0.41 at 105 m/s);
  without a cap, the unlit `SM_FlightDeck_ThrottleRedLine_Off` sits at the top of the scale. The DOCK station's screen
  reads DOCK (label row 6 = `EHullCamChannel::Dock`). Until the tiles are imported, the airlock lenses stand in.
- **Feedback** (`UFlyDamageFeedbackSubsystem`, local on every machine): a cough plays SFX_EngineCough (2D), NS_EngineCough
  at both pods' `Exhaust` sockets (NS_SmokeWisp until imported) and dips the cabin lights to 30 % until the catch
  (SFX_EngineCatch, lights back over 0.4 s). Cabin lights = lights tagged `CabinLight`, else every non-static local light
  inside the hull's box (world X -220..220, Y -2700..-380, Z 0..450), not on a pawn; found once per level. A pod back online: SFX_ThrusterRelight at that pod's nozzle and Gibby's "Port / Starboard thruster back
  online!".
- **Lines:** the pilot and copilot panels add "Port thruster out: she pulls left.", "ENGINE LIMIT 105 m/s: keep the lever
  under the red line.", "PAST THE RED LINE ..." and "Glass blocked: fly by the hull camera (5 NOSE) or AUTO."; the Next
  step says "Engine coughing: reseat the junction box in the engine bay" while the cap is on.
- **5 NOSE:** `EHullCamChannel::Nose = 5` (DOCK moved to 6; enum properties save by name, so placed DOCK mounts keep
  it); the knob cycles AUTO, 1-5. It snaps to the nose cone's `HullCam_Nose`. AUTO picks NOSE in Flight while there is
  junk on the glass and nobody outside is seen by a camera; the monitor stays on then. **Tape does not count** (main
  session's call, 18 Dec 2026): the taped Holed windshield is the copilot's pane, so the pilot still sees out. A placed
  selector with the old 5-entry `DetentYawDeg` steps on by its last spacing for 5 NOSE.
- **Junk spots:** a replicated `FShipZoneNetState::JunkSpots` (2 bits a piece): the server gives each new piece the first
  free spot, the pilot's front pane over the reticle, then the pilot's side pane, then higher on the front pane. Pieces
  keep their spot until scraped. Every machine moves the pieces there (game worlds only).

## Playtest checklist F7 docking (reviewer-qa, 18 Dec 2026, reading only, branch claude/f7-docking at 8211afb)
**Solo (host, one person does pilot and docker in turn):**
- [ ] Fly to Arrival by hand. Approach: the gate distance shows on the pilot panel. Cross the gate under 15 m/s: no brake kick. Cross it too fast: AUTO brakes hard (things slide toward the nose), no fee. Never reach it: AUTO takes the rest after 60 s.
- [ ] Turnaround PA plays, the yoke goes dead and centres. Walk to the docking station: the controls come alive after the turnaround, "YOU HAVE CONTROL" and a chime.
- [ ] Back in clean (under 0.6 m/s, within 0.6 m): latch, clunk, depot swap about 1 s later, unload about 4 s after the latch. The results line reads "Docked by <you>: x m/s, y m off".
- [ ] Back in hard or off centre: a bump, bounce back, control returns when the lever is at HOLD. The collar line says scuffed.
- [ ] Do not man the station: "AUTO in 15 s", then AUTO backs her in. AUTO rolls clean, firm (bump, "Docked! Firmly.") or miss (wave-off, go around, WAVE-OFF lamp, strike 1 of 3).
- [ ] `DockAuto miss` three times (or let AUTO miss three times): BERTH CLOSED, the depot PA, Payout after 6 s with BERTH REFUSED, SEE ME, no contract pay, fares refunded, bags and passengers billed once each, crates undelivered.
- [ ] Use the 90 s manual limit: do not dock in time, AUTO takes over; step away and back to take it back.
- [ ] Debug: `DockStatus`, `DockAuto clean|bump|miss|seed N`, `DockRefuse`, `DockBump`, `DockOffset`, `DockGate`.
**Two players:**
- [ ] Pilot in the cockpit, client at the station: the client's stick and lever move the ship, the pilot sees the same range and closing speed on the panel and the DOCK picture on the cockpit monitor (AUTO channel), and the pilot's yoke does nothing.
- [ ] Client walks away from the station mid back-in: "holding", AUTO in 15 s. Walks back before then: control returns, no jump in speed (the lever starts at the current closing speed).
- [ ] Host takes the station mid AUTO attempt or mid go-around: the take-over is immediate and AUTO's roll is dropped.
- [ ] Client at the station during AUTO's third wave-off: the berth closes anyway (a known 6 s window; see the review notes).
**Lag (`Net PktLag=100 PktLoss=2`):**
- [ ] Back in under lag with 2 percent loss: the ship still answers the stick, lost packets only make it feel soft (input older than 0.5 s counts as hands off). Latch happens once; the results line and fees match on both machines.
- [ ] The needles and the lamps agree between the two screens within about a second; the late-joining client sees the right phase and strike count.
**Try to break it:**
- [ ] Operator disconnects mid back-in: AUTO in 15 s, no frozen ship. Operator disconnects during the 6 s refusal.
- [ ] Mission restart (MissionJump or a new run) in the middle of a back-in or a go-around: nothing stays latched or refused, strikes are 0, the next Arrival starts clean (check that a re-entered Arrival does not skip to "latched").
- [ ] Hull at 0 (TOWED) before or during the back-in: the tug docks it, never a refusal, TOWED stamp on the results.
- [ ] Two people press the station seat at once; a third presses the cockpit monitor knob during the back-in.
- [ ] Hold the lever at full IN into the collar: bump, not a latch; the lever must go back to HOLD before it counts again.
- [ ] Late fee: take two go-arounds with a tight schedule: the late fee appears once, never twice, and not at all if already paid by the timer.
- [ ] Leave the back-in idle for 10 minutes (stuck nav): the safety net docks her, no refusal during the unload afterwards.
- [ ] Packaged build: the four dock sounds are optional; with them missing nothing errors.

### F7a playtest checklist: damage changes flying (reviewer-qa, 18 Dec 2026)
Set states with `ShipDamage <Zone> <State>`, junk with `NavJunk tray|tape|foil`, read the server with `NavFlyDamage`, force a cough with `NavSputter [long]`, A/B with `NavFlyDamageOff on|off`.

**Solo**
- [ ] No damage: fly a whole Cruise by hand and on AUTO. It must feel exactly as before F7a, and `NavFlyDamage` must say "no flying damage". Then `NavFlyDamageOff on` with damage set: the pull ends within 0.4 s, no cap, no cough.
- [ ] Port pod Broken, hands off the yoke: she yaws left about 2 deg/s and settles in a lean. Hold the yoke about 35 % right and she flies straight. Turning left is clearly harder than turning right. Repeat with the starboard pod (mirror), and with a Dented pod (half the pull).
- [ ] Both pods Broken: no pull, turns are slow and heavy. Fix one pod mid-flight: the pull starts and the "back online" bang and Gibby's PA play.
- [ ] Engine bay Holed: the ENGINE LIMIT lamp and the red line come on, coughs every 8 to 14 s (bang, puff on the TAIL camera, lights dip and recover, crates nudge toward the nose then aft). Lever under the red line: only the cough dips. Lever past it: coughs every 4 to 7 s, longer.
- [ ] Put the engine bay on fire and then put the fire out with the box still Holed: the cap stays. Reseat the junction box: lamp and red line go off, coughs stop within a second, full speed again.
- [ ] AUTO with a Broken pod: it weaves about 15 m either way every 6 s, leaning, and arrives. Fix the pod mid-weave: it returns to the rail in about 2 s and the weave stops. AUTO with Dented: half the weave.
- [ ] AUTO with the engine holed and never fixed: it flies at 105, leaves the schedule, and still ends Cruise inside the late-fee grace (rule D29). Then with one go-around at the dock: expect a late fee.
- [ ] Junk on the glass (one, two, three pieces): first over the reticle, second on the pilot's side pane, third higher. The copilot's pane is clear. With nobody outside, the monitor switches itself on to 5 NOSE and the pilot panel says "Glass blocked". Turn the knob through all six positions and back to AUTO; DOCK is never on the knob.
- [ ] Tape a Holed windshield (the open call): check which pane the tape is on, and whether "Glass blocked" and NOSE should show.
- [ ] Docking approach with a pod broken and the engine holed: the pull, cap and a cough in the approach must not make the gate impossible. AUTO trims; it does not weave in the approach.

**Two players (host and client)**
- [ ] The client sees the same lamps, red line, panel lines, cough bang, puffs, light dip and relight PA at the same moments as the host, once each. The client's felt kicks match the host's.
- [ ] Client flies, host fixes: the pull and the cap are felt by the client at once; the host reseating the box ends the coughs on both screens and the lights are never left dim.
- [ ] Client flies AUTO with a Broken pod through an asteroid field: rocks hit or miss the same on both machines (compare `NavField` output and the re-aim log lines "AUTO weave path"). The weave is not a free dodge: the hit rate should be near the rail's.
- [ ] Spacewalker on the hull with the pod Broken and the engine coughing: the walker is not thrown off by the cough kick (the cough should not peel or pop anything outside); the pilot with junk on the glass sees the walker on 5 NOSE only if AUTO is on (a walker in view wins the channel).
- [ ] Late join: join in the middle of a cough, and after a pod relight. The joiner sees the right lamps at once, with no replayed bang, PA or dip.

**Lag (about 150 ms and 3 % loss on the client)**
- [ ] The cough bang and the light dip still come once per cough; the catch always follows; the lights end up at normal brightness.
- [ ] Two quick relights (fix both pods within a second): at least one PA and bang, no errors.
- [ ] The pull and lean on the client look smooth, no snapping when a pod is fixed or broken.

**Try to break it**
- [ ] Mission restart in the middle of a cough, with a pod Broken and junk on the glass: lights back to normal at once, lamps off, no pull, no cap, junk spots cleared with the zone.
- [ ] Break and fix the same pod ten times in 20 s; fix it during the 0.4 s slew.
- [ ] Rock hit during the weave: AUTO flies straight for about 3 s, then starts a new weave; no snap or double jolt.
- [ ] Set `NavSputter long` ten times fast, and `NavSputter` while capped: no stuck dip, no kick storm, the next natural cough is timed from the last.
- [ ] Hold the lever past the red line, then pull it back under during a cough: the cough ends normally and the faster clock stops.
- [ ] Pilot leaves the seat mid-cough and mid-weave; AUTO on and off during a cough: no stuck cap, no stuck lean.
- [ ] Throw a crate at the nose glass with the camera on 5 NOSE; a cargo crate loose in the cabin during a cough: it is nudged, tied crates hold.
- [ ] Packaged build: with `NS_EngineCough` and the three new sounds missing, a cough does not error (stand-in puff, no sound).
