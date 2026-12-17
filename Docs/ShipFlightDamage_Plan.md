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
- **F4. Asteroid field and radar.** Seeded hazards, hits to zones, near-miss shoves, radar scope. [physics-netcode
  hazards; gameplay-coder scope]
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

## Content needed (art-director brief first)

- Flight deck: yoke, throttle quadrant, AUTO button, course ball, Hull Status Board (light-up ship outline),
  transparent windshield with a painted docking reticle. Today the portholes are opaque (see `Docs/Gotchas.md`);
  the windshield and at least two portholes must show the real exterior.
- An exterior hull model of the shuttle around the existing interior, with grab rails, airlock, thruster pods,
  antenna mast, and panel variants: intact, dented, holed, patched, riveted.
- Inside wall panel variants matching the outside ones, junction box, repair kit locker, suit locker, helmet.
- Effects: sparks, smoke, small fire, hiss particles at a hole.

## Server / client split

| Piece | Runs on | Clients get |
| --- | --- | --- |
| Nav state sim, AUTO, lane, arrival | Server | Replicated nav state, interpolated; exterior root moved locally from it |
| Pilot input | Seated client sends to server | Yoke and throttle positions replicated for the animation |
| Felt motion pushes | Server (physics bodies) | Replicated movement of the bodies; camera shake from the replicated motion state |
| Hazards and hits | Server, seeded | Hazard actors replicated; hit effects as multicast |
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
