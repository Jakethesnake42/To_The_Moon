# Ship Flight and Damage Plan (fly it, break it, fix it)

**Status (16 Dec 2026): spec only, nothing built.** Owner: game-designer. Numbers: economy-designer. Flight sim,
felt motion, tethers and EVA movement: physics-netcode. Damage state, repairs, cockpit controls: gameplay-coder.
Art: an art-director brief first (see Content).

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
   pressing AUTO first; leaving without it lets the ship drift off course.

What this changes in existing docs: "ship motion" now has a source (the pilot) instead of only scripted shakes.
The first cargo run's flight and docking become what AUTO does, so nothing built so far is thrown away.

## 1. The flight deck

- **Hands:** sit in the pilot seat (Use), grab the yoke with both hands, push the throttle lever, punch AUTO,
  flip the lamp test, read the dials. The yoke and throttle move, click and thunk; a jolt can bump the throttle.
- **Objects:** pilot seat, yoke, throttle lever, AUTO button with a lamp, course ball (a 60s attitude ball with a
  "keep the gopher on the line" marker), radar scope, fuel dial, speed dial, hull dial, Hull Status Board above
  the windshield, a real transparent windshield.
- **Goes wrong:** the pilot gets up to help and forgets AUTO; a mug slides into the throttle; the windshield gets
  junk on it and the pilot flies by the course ball and shouted callouts.
- **Friend:** a spotter at the observation bubble or a porthole calls out what the pilot can't see.
- **1 / 2 / 4:** 1: AUTO most of the time, take the yoke for hazards and docking. 2: one flies, one fixes. 4:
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
- **Manual docking.** Line the docking ring up with the reticle painted on the windshield and come in slow. Too fast
  is a bump: a kick to everything loose and a dent at the nose. AUTO docking stays as the fallback (it costs a
  small "assisted docking" fee from the station so manual docking is worth learning).
- **Rough flying is felt.** Hard turns slide crates, spill coffee and tip passengers. Passenger mood already drops
  on rough flying (Vision); this gives it a source.
- **Damage changes the flying** (section 3): a broken thruster pulls the ship to one side, a damaged engine caps
  the throttle, a blinded windshield hides the lane.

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
- **Docking bump:** manual docking too fast dents the nose.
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
  coder; physics-netcode for the draft and extinguisher recoil]
- **F6. Airlock and EVA.** Suit, tether, airlock cycle, grab rails, outside jobs (rivet plate, thruster, antenna,
  windshield). [physics-netcode tether and suit movement; gameplay-coder jobs; pipeline-artist exterior hull with
  rails and panel variants] **Build spec: `Docs/EVA_Plan.md`** (17 Dec 2026: F6a airlock, suit, tether and moving
  outside; F6b the five outside jobs; F6c adrift and the tug).
- **F7. Damage changes flying, and manual docking.** Thruster pull, throttle cap, blind windshield; docking reticle
  and bump damage, AUTO docking fee. [physics-netcode; gameplay-coder]
- **Later (Could):** dorsal rock-blaster, mag-boots, scripted full-roll event, pilot-side exterior prediction.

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
  transparent windshield with a painted docking reticle. Today the portholes are opaque (see `Docs/Gotchas.md`);
  the windshield and at least two portholes must show the real exterior.
- An exterior hull model of the shuttle around the existing interior, with grab rails, airlock, thruster pods,
  antenna mast, and panel variants: intact, dented, holed, patched, riveted.
- Inside wall panel variants matching the outside ones, junction box, repair kit locker, suit locker, helmet.
- Effects: sparks, smoke, small fire, hiss particles at a hole.
- F4: rocks, junk in flight, radar scope, warning lamps, rock VFX and sounds (list in F4.12).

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
1.69 m console hood would hide the windshield). See `Docs/Art/FlightDeck_Brief.md`.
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
