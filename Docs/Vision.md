# Vision

**Status: DRAFT for Jake to react to.** Nothing here is decided until Jake says so. Anything marked "option" or
listed under Open questions is a choice waiting on Jake.

**Decided by Jake (15 Dec 2026):**
- The game is about **both passengers and cargo**: the mission you pick decides which (or both).
- **Look:** 1960s retro-future, built **low poly**. See `Docs/ArtStyle.md`.
- **Camera:** **first person**.
- **Voice:** a satirical, cheery 1960s space airline that cuts every corner.
- **Mission order:** cargo runs first, then passenger runs, then mixed runs.
- **Destinations have attractions** that passengers visit for a while; then the crew has to round them up and get
  them back on board.
- **Crew look:** simple, stylized alien men and women.
- **Passengers:** humans only. Alien crew, human passengers.
- **Cockpit:** simple but tactile: few controls, each one physical and satisfying (see Cockpit).
- **Cabin:** one cabin that gets nicer over time through upgrades (no separate classes).
- **Airline:** Gopher Spacelines. **Mascot:** Gibbous the gopher, "Gibby" for short.
- **Planets:** big and dramatic in the sky, not to scale. Each destination is a limited area or level, not a
  whole planet.
- **Rewards:** completed missions unlock cosmetics and ship upgrades.
- **Company colors:** orange and teal.

## The pitch

To the Moon is a stylized co-op physics game for 1-4 friends who are the crew of a space shuttle for hire. NPC
passengers book trips and clients ship cargo, and the crew has to get it all there: board and strap in passengers,
stack and tie down cargo, launch, keep the shuttle
flying through things going wrong, and land somewhere new. The first trip is a hop into orbit. Then the Moon. Then
Mars. Then planets that don't exist, each stranger than the last. The ship rattles, luggage floats free, a passenger
wanders into the airlock, the toilet breaks at the worst moment. Nobody can fix it alone. Every safe arrival earns
money and reputation, which buy a better shuttle and unlock the next, more dangerous destination.

## Pillars

1. **Friends are the crew.** The best moments need two people at once: one holds the leak shut while one welds it,
   one flies while one calls out the gauges. Solo is possible, never optimal.
2. **Wobbly physics is the comedy.** Things that should stay put don't. Passengers, luggage, tools and the ship
   itself are physics objects, and the funny failures come from them, not from scripted gags.
3. **The payload is precious and it fights back.** Passengers have needs and moods; cargo tips, slides and
   breaks. Keeping people happy (and inside the ship) and freight in one piece is the job, and the arrival
   report is the scoreboard.
4. **Every flight tells a story.** Random events and disturbances mean no two trips play the same. The crew should
   leave every flight with something to laugh about.
5. **Stylized and readable.** Chunky shapes, bold colours, clear silhouettes. In chaos you can always tell what is
   broken, who is upset and what to grab.
6. **Mostly co-op, a little bit treacherous (Jake, 19 Dec 2026).** The job is shared, but anyone can bean a friend
   with a suitcase or unhook their tether, some players carry a secret dossier (a smuggled bomb, gun or alien, a
   Saboteur, a Foil), and space can kill you. Death is short and funny: you spectate until the payout and are back for
   the next flight.

## Player fantasy

"We're a scrappy, underqualified shuttle crew who somehow keep getting people to the stars." The fantasy is
competence through chaos: a flight that falls apart in five places at once and still lands, with every passenger
alive and mostly unharmed, and the crew shouting about it afterwards.

## Mission types

The contract board decides what each flight carries. Same ship, same crew stations, different kind of chaos.

- **Passenger runs:** NPCs with needs and moods. The chaos is people: unbuckling, panicking, wandering.
- **Cargo runs:** crates, barrels, fragile and odd-shaped freight (a statue, a live animal crate, a crate of
  eggs). The chaos is stacking, tie-downs and shifting loads. The Loadmaster station leads here.
- **Mixed runs:** both at once, usually the best-paying and the most chaotic (a passenger's oversized luggage, a
  VIP travelling with their freight).

They unlock in that order: cargo runs teach moving, stacking and flying; passenger runs add people; mixed
runs combine both. Later destinations can favour one type (a mining moon wants equipment, a resort world wants tourists).

## Core loop

The full phase-by-phase design (with timers, co-op roles and failure states) is in `Docs/MissionFlow_Plan.md`.
Cargo runs skip the passenger phases; passenger runs skip the cargo unload; mixed runs do both.

1. **Mission prep (hangar / pad).** Pick a contract from the board (passenger, cargo or mixed; destination,
   load size, special requests). Stock supplies (food, oxygen canisters, spare parts). Optional: buy or fit upgrades.
2. **Boarding (timed).** Before the launch window closes: load and strap cargo, take and stow luggage, board and
   seat passengers.
3. **Pre-flight checks.** The crew works a physical checklist around the ship. Skipped checks come back as
   problems in flight.
4. **Launch.** A short, tense sequence: checklist, ignition, the shake of ascent. Loose things fall over; badly
   strapped passengers get thrown around.
5. **Flight.** The main part of the mission. Check boarding passes and deal with stowaways, serve passengers and
   keep their moods up, keep systems running, and handle random events and disturbances as they come (asteroids,
   repairs, EVA, recovering anyone blown out of the ship). Length grows with destination.
6. **Arrival.** Dock or land at the destination. Some destinations have their own landing hazard.
   - **Cargo unload (cargo and mixed runs):** unload the freight before the client's dock slot runs out.
   - **Shore leave (passenger and mixed runs):** passengers spread out to the destination's attraction for a set
     time. When the timer runs out (or the departure window closes), the crew has to find them, pry them away and
     herd or carry them back aboard. Stragglers cost money; losing one is a disaster.
7. **Refuel.** At the destination, drag the fuel hose to the ship, plug it in and pump before leaving. (The ship
   starts each mission already fuelled by the ground crew; there is no hose job at home.)
8. **Payout.** There is no played return flight: once the arrival work is done and the ship is refuelled, the
   mission cuts straight to the payout. Timers are soft: running late or missing a criterion docks a fee, it
   never ends the mission. Pay is based on passengers delivered, their mood on arrival, luggage and cargo intact,
   speed, and any special requests met. Damage and losses cost money. A short results screen with funny stats
   ("passengers who left via airlock: 0, nearly 1"). If side gigs are on, each player's secret dossier (a smuggled
   bomb, gun or alien, a Saboteur or a Foil) and every death are revealed here. Since 19 Dec 2026 the crew no longer
   always wins or loses together: crew members can die and spectate, a gig gone wrong can wreck the ship, and the
   Saboteur is paid for empty seats (`Docs/MissionFlow_Plan.md` section 11, `Docs/Vitals_Plan.md`,
   `Docs/SideGigs_Plan.md`).
9. **Upgrade.** Mission rewards unlock cosmetics and ship upgrades; money buys repairs, upgrades, new rooms
   and crew tools. Reputation unlocks new
   destinations and bigger contracts. Back to step 1.

## Crew roles

Roles are jobs, not classes: anyone can do anything, but stations are spread around the ship so one person can't
be everywhere. Suggested stations:

- **Pilot:** flies the shuttle, dodges hazards, handles launch and landing.
- **Engineer:** reactor/engines, fuel lines, power routing, repairs with tools.
- **Steward:** passenger care: food, seatbelts, calming, toilets, catching runaway passengers.
- **Loadmaster:** luggage and supplies, securing loose objects, keeping weight balanced.

How it scales:

- **1 player:** Autopilot handles steady flight; the player runs between stations. Fewer passengers and fewer
  simultaneous events. Should feel like a frantic solo shift, not the intended way to play.
- **2 players:** The natural split is "flight deck" (pilot + engineer) and "cabin" (steward + loadmaster). Two-person
  jobs force them to come together at key moments.
- **3-4 players:** Each takes a station. More passengers and more overlapping events, so the crew has to talk.
  Events that need two people at once happen more often.
- **Join late / drop out:** A player who joins mid-flight spawns in the crew quarters and can take any station.
  If someone drops, their station goes on autopilot-lite (slow, poor at fixing things) and event rate scales down.
  The mission never fails just because someone left.

## Cockpit: simple but tactile

The Pilot station should feel like working a real 60s machine without needing a manual.
- **Few controls, all physical.** A throttle lever, a control yoke or stick, a handful of big toggle switches and
  push buttons, a launch key. Each one moves, clicks and thunks when grabbed and used in first person.
- **Gauges you read at a glance:** big analog dials with color zones (fuel, heat, hull, speed), warning lamps
  that light up and buzz.
- **Launch checklist as a ritual:** flip the switches in order, turn the key, push the throttle; the cabin shakes.
- **Physics touches the cockpit too:** a loose mug rolls across the console, a jolt bumps the throttle, a broken
  switch needs a smack.
- No menus or complex flight model. Depth comes from doing simple things while the ship falls apart.
- **The ship is really flown (Jake, 16 Dec 2026).** Yoke and throttle steer the shuttle through a flight lane:
  dodge hazards, trade speed for fuel, dock by hand. An AUTO button holds course (it never dodges) so the pilot can
  leave the seat. The ship still stays still in the world; the outside moves around it. See
  `Docs/ShipFlightDamage_Plan.md`.
- **Hull Status Board:** a light-up ship outline above the windshield shows every damaged zone.

## Ship damage and repairs (Jake, 16 Dec 2026)

Damage is visible: hits dent, hole, scorch and set fire to zones of the ship, shown on the inside wall, on the
outer hull and on the Hull Status Board. Some damage is fixed inside (wiring, fires, patching a hole), some only
outside on an EVA (thrusters, antenna, windshield junk, riveting a new plate over a patched hole). Damage changes
the flying (a broken thruster pulls to one side). Unrepaired damage is a repair bill at payout; the mission never
fails from damage, the tug tows you in instead (damage does make AUTO docking riskier, and AUTO can get the berth
refused: F7). Full spec: `Docs/ShipFlightDamage_Plan.md`.

## NPC passengers

Passengers are **humans only** (the crew are aliens; the contrast is part of the joke).


Passengers are the heart of the game. Each one is a physics body (a ragdoll-ish, wobbly character, light enough
to be carried, heavy enough to knock things over).

- **Needs:** seated and belted during launch and landing, food, toilet, oxygen/temperature, entertainment, calm.
- **Mood:** a simple meter shown above their head (face icon). Unmet needs, rough flying and scary events lower it.
  Mood on arrival drives pay and reviews.
- **Types (examples):** nervous first-timer (panics easily), sleepy tourist (wanders when bored), VIP (big tip,
  big demands), family with a kid (the kid unbuckles), scientist with fragile equipment, pet owner (the pet escapes).
- **Why physics makes them funny:**
  - Unbelted passengers bounce around on launch and turbulence.
  - In zero-g they float off and have to be towed back to their seat.
  - Panicked passengers run and bump into crew, knocking tools out of hands.
  - Crew can pick passengers up and carry them, which they hate (mood drops) but sometimes it's needed.
  - A passenger near an open hatch is a real danger the whole crew rushes to fix.
- **Failure:** losing a passenger (out the airlock, left behind) is a big penalty but not game over by default
  (see Open questions).

## Destination ladder

Planets are shown big and dramatic in the sky, never at real scale. Landing at a destination loads a **limited
area or level** (a landing pad, the attraction and the streets around it), not a whole explorable planet.


Each step adds one new hazard on top of everything before it.

| # | Destination | Hook | New hazard | Attraction (shore leave) |
| --- | --- | --- | --- | --- |
| 1 | Low orbit | The tutorial joyride: up, look at the view, come back down. | Launch shake and the first zero-g moment. | None, it's a fly-by. A viewing window and a gift cart on board. |
| 1b | Gibby's Orbital Depot | A rusty company space station: the first real delivery stop (first playable). | Docking: line up with the dock while the cargo shifts. | None for cargo runs; a vending-machine lounge later. Station cargo dock and fuel hose. |
| 2 | The Moon | First real landing on another body. | Low-gravity landing and a long flight that needs food and toilets. | The Lunar Bounce House: low-g trampolines where passengers bounce off in every direction. |
| 3 | Mars | A long-haul trip with a dusty arrival. | Dust storms on approach (low visibility, sand in the vents). | Olympus Mini-Golf and a rover ride; passengers wander off down the canyon. |
| 4 | Bramblewick | A ringed giant's moon where tourists come for the view of the rings. | Debris field: rocks dent the hull and cause leaks. | Ring-viewing deck with coin telescopes; passengers drift out onto the debris. |
| 5 | Thimble | A tiny, fast-spinning planet you can walk around in a minute. | Shifting gravity: "down" changes during approach and landing. | Walk-around-the-planet trail; passengers vanish over the horizon in 30 seconds. |
| 6 | Gloamhollow | A misty swamp world with glowing plants and a famous spa. | Magnetic storms that drag metal objects (tools, luggage, the crew's boots) to one side. | The glowing spa: passengers fall asleep in the mud pools and must be carried. |
| 7 | Cinderlow | A volcanic resort planet, very hot, very popular. | Heat: overheating systems and small fires on board. | Lava-side hot springs and a souvenir shop; passengers wander too close to the edge. |
| 8 | The Teacup | A water world where the landing pad floats on a giant ocean. | Sloshing: the pad tilts with the waves; land on a moving target. | Floating beach club; passengers swim off and must be fished out. |

Attractions are where the passenger chaos happens on the ground: each needs things passengers interact with
(rides, pools, shops, views) and a way for them to get lost, stuck or carried off. Cargo runs skip shore leave but
may have a client loading dock with its own quirk.

Orbit, Moon and Mars are the "real" first act. The invented worlds are a pool; we can pick 3-5 for the first
release.

## Random events and in-flight disturbances

Each event names what breaks physically and who fixes it. "Two-person" means it can't be fully fixed alone.

1. **Turbulence / micrometeor shake:** the cabin rocks; loose luggage slides and unbelted passengers tumble.
   *Fix:* Pilot steadies; Steward re-belts; Loadmaster re-secures.
2. **Hull leak:** air hisses out; light objects (and passengers) drift toward the hole. *Fix (two-person):* one holds
   a patch plate in place, the other welds it.
3. **Fuel line burst:** fuel sprays, floor gets slippery, engines sputter. *Fix:* Engineer clamps the line; someone
   mops or vents the spill before crew slip into things.
4. **Gravity generator flicker:** gravity cuts in and out; everything floats, then drops. *Fix:* Engineer resets it;
   others catch passengers and fragile luggage before the drop.
5. **Runaway passenger:** a bored or scared passenger heads for the cargo bay or airlock. *Fix:* Steward chases,
   grabs and carries them back; Pilot can lock doors from the bridge.
6. **Toilet malfunction:** the toilet backs up or blasts off its mount in zero-g. Morale drops fast nearby.
   *Fix:* Engineer repairs; Steward handles the queue of upset passengers.
7. **Cargo hold shift:** heavy luggage slides to one side and the ship starts to tilt and drift off course.
   *Fix (two-person):* Pilot counter-steers while Loadmaster re-stacks and straps cargo.
8. **Power surge:** lights flicker, doors jam, panels spark. *Fix:* Engineer reroutes power at a junction box
   while someone else manually opens a jammed door.
9. **Small fire:** a panel catches fire; smoke spreads and panics passengers. *Fix:* grab an extinguisher (with
   real recoil in zero-g); Steward moves passengers away.
10. **Escaped pet:** a passenger's pet gets loose and bounces around knocking things over. *Fix:* anyone can catch
    it; it's fast and slippery; the owner's mood tanks until it's back.
11. **Engine stall on approach:** thrust cuts out near the destination. *Fix (two-person):* one restarts with a
    hand crank or button sequence while the other reads out the steps from the manual.
12. **Space junk on the windshield:** debris sticks to the viewport and blinds the pilot. *Fix:* someone goes out
    on a tether (EVA) to scrape it off while the Pilot flies blind on instruments and callouts.
13. **Passenger medical moment:** a passenger feels space-sick and needs a bag, water and a lie down.
    *Fix:* Steward; gets messy if someone flies rough.

Events should stack: the fun is two of these at once.

## Tone

**Decided:** a satirical, cheery 1960s space airline that cuts every corner. Chirpy jingles and announcements play
while the hull leaks. Upsell signs, a smiling mascot on every poster, safety cards that are clearly wrong, and
passengers who leave passive-aggressive reviews. The company's ads promise the future; the shuttle delivers duct
tape. The physics comedy and the corporate comedy feed each other.

## Business and progression hooks

No numbers here; economy-designer owns them. What each should feel like:

- **Contracts:** a board of jobs with destination, passenger count, special requests and a payout. Harder or
  stranger requests should feel clearly worth the risk.
- **Payout:** delivered passengers, mood on arrival, luggage intact, time, special requests. A great flight should
  feel generous; a messy-but-successful one should still pay something.
- **Costs:** fuel, supplies, repairs after damage, fines for lost luggage or passengers. Damage should sting but
  not bankrupt the crew in one go.
- **Reputation:** reviews from passengers raise or lower reputation. Reputation unlocks destinations and VIP
  contracts.
- **Upgrades:** better engines and fuel tanks (range), stronger hull, more seats, comfort rooms (lounge, better
  toilet), crew tools (better welder, grab tool, mag-boots), automation (auto-belts, robot helpers). Each upgrade
  should remove one kind of chaos but never all of it.
- **Mission rewards:** finishing missions (and special requests) unlocks cosmetics and ship upgrades, so every
  run gives the crew something new to show off or try.
- **Cabin upgrades:** one cabin that visibly improves (seats, carpet, bar, lounge corner) as the company grows.
- **Cosmetics:** ship paint, crew outfits, alien crew customisation, cabin decor. Pure fun, a good money sink.
- **Cargo contracts:** a full mission type alongside passengers (see Mission types). Pay rewards freight
  delivered intact and on time; fragile and awkward freight pays more.

## Scope

**Must (first playable)**
- One shuttle interior with 3-4 stations and seats for a few passengers.
- First-person crew movement, pick up / carry / drop / throw physics objects.
- Cargo runs first: crates, tie-down straps and a client loading dock. Passenger runs follow as the next stage.
- (Next stage) Passengers who board, sit, belt in, have 2-3 needs and a mood meter, and can be knocked around.
- Launch to the orbital station with a simple flight phase (the ship stays still in the world; the sky moves and forces shake the cabin).
- (Milestone 4F) A pilotable ship with AUTO, visible damage zones, inside repairs and EVA outside repairs, asteroid hazards.
- 3-4 events: turbulence, hull leak (two-person), gravity flicker, shifting load (runaway passenger once passengers arrive).
- 2-player listen server co-op.
- A simple results screen with pay.

**Should**
- Moon and Mars destinations with their hazards.
- Contract board, money, a handful of upgrades, reputation.
- 6-8 more events; 3-4 passenger types.
- Join late / drop out handling; 4-player support.
- Stylized art pass and basic audio.

**Could**
- 3-5 invented worlds.
- EVA beyond the repair jobs (mag-boots hull walking, a dorsal rock-blaster turret).
- Pets, VIPs, multi-stop routes.
- Ship customisation and cosmetics.
- Proximity voice chat, ship intercom.
- Building or extending the ship layout.

**Smallest playtestable slice:** two players, one small shuttle, a cargo run. Load and strap down a stack of
mixed crates (one fragile), launch to orbit, survive two random events (one being the two-person hull leak),
deliver to a station dock. Score: crates delivered intact. If this is funny with two friends, the game works.
The next slice adds four passengers and one attraction with a shore-leave round-up.

## Open questions for Jake

1. **Passengers per flight:** a handful (4-8) you know individually, or a crowd (20+) you manage in bulk?
2. ~~**Launch:**~~ Answered 18 Dec 2026: every mission starts on Earth. The crew boards at a sunny ground station
   (Gibby Field), the pilot taxis to a runway and takes off, and the ship climbs into space with no loading screen.
   Space stations greet you with a glass dome terminal. Specs: `Docs/EarthLaunch_Plan.md`, `Docs/DomeTerminal_Plan.md`.
3. **The ship:** does the crew build or assemble the shuttle, or is it a fixed shuttle that gets upgraded (new
   rooms, parts)? Or one shuttle early and a choice of shuttles later?
4. ~~**Piloting:**~~ Answered 16 Dec 2026: real manual flying (lane, hazards, throttle, manual docking) with an
   AUTO button for solo play and for leaving the seat.
5. **Failure rules:** can a mission fail outright (ship destroyed, all passengers lost), or does it always end and
   just pay less? What happens if a passenger is lost? *Partly answered 18 Dec 2026:* docking can fail a mission (Jake:
   "No fee but instead it's opportunity to fail the mission or damage the ship"). If AUTO is left to back the ship in and
   is waved off three times, the depot refuses the berth: no pay, the cargo is returned, but the run still ends at the
   results screen (`Docs/ShipFlightDamage_Plan.md`, F7D.5b). *19 Dec 2026:* players can die (vitals); if the whole crew
   dies the mission ends at once, towed home with a TOTAL LOSS stamp. Passengers can die from the side gig threats
   (`Docs/Vitals_Plan.md`, open questions in `Docs/MissionFlow_Plan.md`). Ship destroyed is still open.
6. **Mission length:** roughly how long should a flight be (5 minutes? 20?) and should later destinations be much
   longer?
7. **Real places vs invented:** after Mars, is it all invented planets, or do real ones (Jupiter's moons, Saturn)
   appear too?
8. **Solo play:** is solo a supported mode (with autopilot help), or strictly co-op?
9. **Persistence:** one company save per group, shared progress, or per player?
10. **Shore leave length:** how long should passengers roam an attraction before the round-up (a couple of
   minutes? until a departure timer?), and can the crew leave early?
