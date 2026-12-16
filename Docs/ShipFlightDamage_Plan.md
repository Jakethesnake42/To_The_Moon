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

- **F1. Flight deck and nav state.** Pilot seat, yoke, throttle, AUTO, course ball; server nav state; the exterior
  root moves around the still ship; Cruise ends on arrival distance (AUTO reproduces today's 45 s). Test: the client
  pilots; both screens show the same stars and planet within a ping; AUTO on and off. [physics-netcode nav state
  and exterior; gameplay-coder seat and controls; pipeline-artist yoke, throttle, windshield; editor-operator a
  transparent windshield in `Lvl_CargoRun`]
- **F2. Felt motion.** Nav accelerations and bank through `ShipMotionBridge` into crates, cart, passengers and
  players; gravity tilt; scripted full roll prototype. Test: a hard left turn slides an unstrapped crate and not a
  strapped one on both screens. [physics-netcode]
- **F3. Damage zones and the Hull Status Board.** Zone states, mesh and decal swaps inside and out, the board, the
  hull dial, the Payout repair bill, the tow rule. Debug `ShipDamage <Zone> <State>`. Test: damage each zone on the
  server, both clients see the same board and walls. [gameplay-coder; pipeline-artist damaged panel variants;
  economy-designer repair prices and tow fee]
- **F4. Asteroid field and radar.** Seeded hazards, hits to zones, near-miss shoves, radar scope. [physics-netcode
  hazards; gameplay-coder scope]
- **F5. Inside repairs.** Patch plate plus welder, junction box, extinguisher, duct tape; air leak draft. [gameplay-
  coder; physics-netcode for the draft and extinguisher recoil]
- **F6. Airlock and EVA.** Suit, tether, airlock cycle, grab rails, outside jobs (rivet plate, thruster, antenna,
  windshield). [physics-netcode tether and suit movement; gameplay-coder jobs; pipeline-artist exterior hull with
  rails and panel variants]
- **F7. Damage changes flying, and manual docking.** Thruster pull, throttle cap, blind windshield; docking reticle
  and bump damage, AUTO docking fee. [physics-netcode; gameplay-coder]
- **Later (Could):** dorsal rock-blaster, mag-boots, scripted full-roll event, pilot-side exterior prediction.

**Smallest version worth playtesting:** F1 + F3 + F4 + F5 on the cargo run: one player flies through a short
asteroid field, the other patches the holes, and the Payout shows the repair bill. If dodging and patching at the
same time is funny, the rest follows.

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
