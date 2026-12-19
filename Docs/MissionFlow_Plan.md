# Mission Flow Plan

**Status: DRAFT, updated with Jake's answers (15 Dec 2026).** Built from Jake's mission-phase notes and his answers
to the first round of open questions (return trip, timers, stowaways, rescues, side gigs, catching saboteurs). Nothing
here is built yet. Anything under Open questions is still waiting on Jake. Numbers are left to economy-designer; physics tuning to
physics-netcode. Read with `Docs/Vision.md` (Core loop, Crew roles, NPC passengers, Random events).

**Update (18 Dec 2026, Jake): every mission starts on Earth.** The crew boards at Gibby Field (a sunny, low-poly Earth
airfield with trees in the distance), the pilot taxis to the runway and takes off, and the ship climbs into space with no
loading screen. At a space station the main terminal is a retro-future glass dome. Phases 1-3 and 7 below are updated;
the full specs are `Docs/EarthLaunch_Plan.md` (stages E1-E6) and `Docs/DomeTerminal_Plan.md` (stages T1-T4).

**Update (19 Dec 2026, Jake): side gigs, pranks and death redesigned.** Pranks are no longer a catch-and-reward
system, just rough-housing (knock friends out with thrown luggage, unhook their tethers). Side gigs are smuggling
(a bomb, a gun, a dangerous alien, with a snooze job), a Saboteur and a Foil, handed out as dossiers in the lockers.
Players can die (vitals) and spectate. The old rule "the crew wins or loses together" and the Gibby Hotline are
dropped. Section 11 and build stages 17-22 are rewritten; specs `Docs/Vitals_Plan.md` and `Docs/SideGigs_Plan.md`.

## Goal and player fantasy

Turn every mission into a short, readable sequence of phases, each with its own physical job and its own way of
going wrong: board, check, launch, sort out the stowaways, keep the passengers sweet, survive whatever happens,
unload or herd the tourists back aboard, refuel with a hose that fights back, and get paid.

The fantasy: "We're the cheapest crew Gopher Spacelines could find, working a checklist written by someone
who has never been to space. Every step is a small disaster, and we still make the departure window."

The phase structure also gives the game its rhythm: calm, busy, scary, calm. Players always know what phase they
are in and what the next deadline is.

## The mission at a glance

| # | Phase | Cargo run | Passenger run | Mixed run |
| --- | --- | --- | --- | --- |
| 1 | Boarding (timed, pre-launch) | Load cargo from the dock | Board passengers, stow luggage | Both, split crew |
| 2 | Pre-flight checks | Yes (cargo checks) | Yes (cabin checks) | Yes (all checks) |
| 3 | Launch (taxi, takeoff, climb to space) | Yes | Yes | Yes |
| 4 | Boarding-pass check (in flight) | Crate inspection only (stowaways hide in crates) | Yes, full ticket check | Yes, both |
| 5 | Cruise: in-flight services and moods | Skipped (no passengers); quiet stretch for re-strapping cargo | Yes | Yes |
| 6 | In-flight events | Some missions | Some missions | Some missions |
| 7 | Arrival and landing | Yes | Yes | Yes |
| 8a | Cargo unload under a timer | Yes | Skipped | Yes |
| 8b | Shore leave, then round-up | Skipped | Yes | Yes |
| 9 | Refuel (physics hose) | Yes | Yes | Yes |
| 10 | Payout (no played return flight) | Yes | Yes | Yes |

Phases 4-6 overlap in practice: events can fire during the ticket check or the drinks round. That overlap is the
fun. The phase list is what the mission director (server) steps through; events are layered on top.

**Run-type notes**
- **Cargo runs** (unlocked first) are the shortest: boarding is loading, the cruise is a quiet stretch with events,
  and arrival is a timed unload. The only "passenger" content is the odd stowaway in a crate.
- **Passenger runs** add the ticket check, services, moods, shore leave and round-up. Luggage is the only cargo.
- **Mixed runs** do everything and force the crew to split at arrival: some unload, some herd. Best pay, most chaos.
- **Low orbit (destination 1)** has no landing: phases 7-9 collapse to a fly-by, then the mission cuts to the payout.
  The ship is refuelled at the home pad by the ground crew off-screen (a line on the bill), so there is no hose job
  on low-orbit runs.
- **Orbital station (Gibby's Orbital Depot) is the first-playable destination (Jake's call, 15 Dec 2026).** Cargo runs
  dock at the station: phase 7 is docking, 8a is the timed unload onto the station dock, and 9 is the station's fuel
  hose. The low-orbit fly-by above stays as a later tutorial joyride.

**Timers are soft (Jake's call).** No timer and no missed criterion ends the mission. When a timer runs out or a
mission criterion isn't met, the crew is docked a fee and the results get worse; the mission always carries on to
the payout. In this doc a "mission failure" means a fee and a worse result, never a game over. (18 Dec 2026, Jake: docking
can fail the mission. A refused berth, after AUTO is waved off three times, ends the run early with no pay; it still
goes to the payout, so it is a failed contract, not a game over. `Docs/ShipFlightDamage_Plan.md`, F7D.5b.)

**No played return flight (Jake's call).** Once the arrival work is done (cargo unloaded, or passengers rounded up
and loaded back aboard) and the ship is refuelled, the mission cuts straight to the payout. There is no hose
refuelling at the home pad; the ship always starts a mission already fuelled by the ground crew.

## How it plays, phase by phase

Each phase lists: hands (what the player physically does), objects, what goes wrong, why it needs a friend,
scaling for 1/2/4 players, authority, failure and cost, and scope.

Authority shorthand: "Server" means the server owns the state and decides outcomes; clients send requests
(grab, press, plug in) and see the result through replication.

### 1. Boarding (timed, pre-launch)

A flip-board departure sign at the gate counts down to the launch window. Before it runs out the crew must get
everything and everyone aboard. **Where (18 Dec 2026):** Gate 3 at Gibby Field, a raised deck at the hold floor's height
beside a Googie terminal on a sunny Earth airfield (`Docs/EarthLaunch_Plan.md`, "Gibby Field").

- **Hands:** take bags from passengers at the ramp, drop them on the luggage scale, sling them into the hold or the
  overhead bins. Walk (or steer, or carry) passengers to their seats and buckle them. On cargo runs: hand-truck,
  carry and stack crates from the client dock into the hold, then strap them down.
- **Objects:** suitcases (5-25 kg, carry-on to trunk size), luggage scale (fixed), hand truck (20 kg, wheeled),
  cargo crates (10-200 kg, 0.5-1.5 m), seat belts (per seat, click-to-buckle), passengers (ragdoll-ish, roughly
  60-90 kg, carryable but slow).
- **Goes wrong:** a trunk bursts open on the ramp and socks go everywhere; a passenger sits in the wrong seat and
  refuses to move; the kid unbuckles the moment you walk away; a crate tumbles down the ramp. A suspicious
  cardboard box with legs shuffles up the ramp behind a tour group (a stowaway).
- **Friend:** one works the ramp (bags, tickets), one works the cabin (seating, belts). Heavy crates are two-person
  carries.
- **1 / 2 / 4 players:** 1: fewer passengers, longer window, passengers find their own seats slowly. 2: ramp and
  cabin. 4: ramp, cabin, hold, and one spare to chase the passenger who wandered into the cockpit.
- **Join late / drop:** a late joiner spawns at the gate. A drop extends the window a little.
- **Authority:** Server owns the countdown, seat assignments, belt state and the hold manifest.
- **Failure and cost:** missing the window means a late-departure fee and a mood drop; the launch still happens.
  Anyone not aboard at launch is left behind (refund for a passenger; a forfeited crate for cargo). Overweight bags can be
  charged a fee (in tone: the airline loves a fee).
- **Scope:** Must (cargo loading under a timer for milestone 3; passenger boarding for milestone 4).

### 2. Pre-flight checks

The Pilot reads a checklist from a clipboard over the intercom. Each item is a physical thing somewhere in the ship.
The crew does it and confirms by stamping their station's check light (a big push button that lights green).

- **Hands:** latch the cargo door (heavy lever), tug every tie-down strap to check tension, close and lock the
  overhead bins, stow the galley cart (push it into its bay, flip the clamp), check every belt, top up the oxygen
  tank (swap a canister), flip the cockpit switches in order, cross-check the doors.
- **Objects:** checklist clipboard (0.5 kg, can be dropped and lost), station check buttons (fixed), cargo door lever
  (fixed, stiff), galley cart (about 60 kg, wheeled), oxygen canisters (8 kg, rolls), cockpit toggles (fixed).
- **Goes wrong:** the clipboard gets dropped and slides under a seat; someone says "check" without checking. Every
  skipped or faked item seeds a matching problem in flight: an unlatched cargo door pops open mid-cruise, an
  unclamped galley cart rolls down the aisle at launch, an open bin rains suitcases. Checks are the crew's own
  insurance, and the game remembers who skipped which.
- **Friend:** call and response. One reads, the others do. Two items need two people at once (the cargo door
  lever plus the latch pin).
- **1 / 2 / 4 players:** 1: shorter list, no two-person items, checklist on a wall panel instead of the intercom.
  2: one reads and does the cockpit items, the other runs the cabin and hold. 4: one item per station each.
- **Join late / drop:** items assigned to a dropped player go back into the shared list.
- **Authority:** Server owns which items are done, skipped or faked, and which in-flight problems they seed.
- **Failure and cost:** no direct cost. Skipped checks raise the chance (or guarantee) of a specific event later.
  The results screen lists "checks skipped: 3, consequences: 3".
- **Scope:** Must (4-6 items, one seeded consequence each). Should: two-person items. Could: checklist variants per
  destination.

### 3. Launch

**Rewritten 18 Dec 2026 (Jake): taxi, takeoff and a climb to space with no loading screen.** The launch key now starts
the engines; the gate closes (off-block: anyone or anything outside is left behind, crew are driven aboard for a fee);
the pilot taxis along a blue guide line to the runway's hold-short bar, waits for "Gibby Ground" to clear the ship, lines
up, rolls, rotates and climbs. The airfield moves around the still ship (the 15 Dec rule holds). A cloud white-out hides
the switch from the real-scale field to space; then a booster kick and the sky fades to Deep Space. Launch lasts about
1:45 instead of 12 s. Full spec, the re-timed checklist consequences and stages E1-E6: `Docs/EarthLaunch_Plan.md`. The
original ritual below still holds inside it (switches, key, throttle through the shake).

Already described in Vision (Cockpit). The ritual: switches in order, turn the launch key, push the throttle,
the cabin shakes.

- **Hands:** Pilot flips switches and turns the key, holds the throttle steady through the shake. Others are
  belted into jump seats and grab anything that comes loose.
- **Objects:** launch key, throttle lever, toggles (all fixed). Anything not strapped becomes a projectile.
- **Goes wrong:** the galley cart from the skipped check; a suitcase in the aisle; a passenger who unbuckled to
  fetch a sandwich.
- **Friend:** an Engineer callout ("pressure green... green... go!") with a gauge the Pilot can't see from their
  seat; a second hand on a stuck switch.
- **1 / 2 / 4 players:** 1: the gauge is visible from the pilot seat. 2 and 4: gauge callout; extra crew are on
  catching duty.
- **Join late / drop:** late joiners wait in the crew quarters seat until launch ends.
- **Authority:** Server owns launch state and ship motion (physics-netcode owns how it replicates).
- **Failure and cost:** a fumbled launch (throttle let go) is a rough ride: everything loose flies, moods drop,
  fragile cargo may break. No outright fail.
- **Scope:** Must.

### 4. Boarding-pass check (in flight)

Once the seatbelt sign goes off, the cabin crew walks the aisle and checks tickets. Somewhere on board there may be
a stowaway (some missions, never the first few).

- **Hands:** pick up the ticket punch, go seat to seat. The passenger holds out a paper boarding pass; you take it,
  look at it (name, seat, a little photo), compare it with the manifest clipboard, and punch it. Search
  hiding spots: open overhead bins, rattle the toilet door, knock on crates in the hold (a crate that knocks back
  is a giveaway).
- **Objects:** boarding passes (paper, near weightless, flutters in zero-g), ticket punch (0.3 kg), manifest
  clipboard (0.5 kg), crates and bins (as above). Stowaway (a human passenger without a ticket, same body as a
  passenger).
- **Stowaway tells:** no ticket; a fake ticket (crayon, a cereal-box coupon, a ticket for a different airline's
  name that's clearly made up); a "passenger" who is two kids in one trench coat; a crate with breathing holes; a
  person in the luggage rack pretending to be a suitcase.
- **Goes wrong:** the stowaway bolts when found and runs laps around the cabin; a real passenger lost their ticket
  and looks guilty; the manifest drifts off in zero-g; you punch the wrong ticket and a paying passenger now looks
  like a stowaway.
- **Friend:** one reads names off the manifest (from the purser's desk or over the intercom), one checks the
  seats. Catching a running stowaway is a two-person corner job.
- **1 / 2 / 4 players:** 1: at most one stowaway, who doesn't run. 2: reader and checker. 4: two checkers sweep
  from both ends, so the stowaway has nowhere to run.
- **Join late / drop:** no special handling; the check carries on.
- **Authority:** Server decides who is a stowaway, owns ticket state and the "verified" flag per passenger. Clients
  only see the ticket as a prop.
- **Failure and cost:** a missed stowaway is found at arrival by destination security: a fine and a reputation
  ding. A caught stowaway is offered a ticket and either buys one or goes out the airlock (section 4a).
  Mis-identifying a paying passenger is covered below.
- **Scope:** Must (ticket check and one hiding stowaway, passenger runs). Should: crate stowaways on cargo runs,
  fake-ticket variants. Could: stowaway types with special behaviours.

### 4a. Caught stowaways: buy a ticket, or Express Disembarkation

Jake's idea. Once caught, a stowaway is first offered a ticket. Most buy one. The ones who refuse go to the airlock
and get "Express Disembarkation", as the sign above the airlock door calls it.

**The ticket offer (main path)**
1. Corner the stowaway and hold out the walk-up fare ticket book (use on the stowaway).
2. The stowaway thinks about it (pats pockets, a short comic beat). The server rolls a tuned chance. Starting
   point: about 80% buy a ticket, about 20% refuse. economy-designer and playtests tune it, and it can vary by
   stowaway type. The odds are never shown to players: no number, no "likely to pay" look, no tell (Jake's call).
   Every offer is a gamble.
3. **Buys:** they pay the walk-up fare (it goes into the payout), the crew punches a "walk-up fare" ticket and seats
   and belts them. From then on they are an ordinary paying passenger with a mood and wants.
4. **Refuses:** they fold their arms (or bolt). They have to be jettisoned: steps below.

**Jettison (when the stowaway refuses)**
1. Carry or herd the stowaway into the airlock (they struggle; carrying is slow; they grab the door frame).
2. Close the inner door. It has a big wheel to spin (a few turns).
3. Pull the Express Disembarkation lever, a big red lever under a flip-up guard. Hold it for a two-second count.
4. The outer door blows. The stowaway pops out with a comic *fwoomp*, a Gopher Spacelines bubble helmet snaps over
   their head and an orange inflatable ring pops round their middle. They sail away waving their fist (or
   cheerfully waving, or still eating a sandwich), getting smaller against the planet.
5. A results-screen line later reports their fate: "Picked up by Gopher Recovery Tug #7. Invoiced for the tow."

**The airline cut corners on the airlock.** The inner-door interlock is "on order". If the inner door isn't
fully sealed when the lever is pulled, the whole cabin decompresses for a few seconds: wind toward the airlock,
everything loose slides and floats that way. Unbelted passengers, loose luggage and unbelted or unanchored crew
get sucked out too. The outer door auto-shuts after a moment (Gibby's voice: "Thank you for flying with us!").
Anyone who went out is now floating outside (see Recovery in section 6d).

**Anyone can go out the airlock (Jake's call).** Stowaways, paying passengers and crew can all end up outside,
on purpose or through the faulty interlock. Rescuing them yourself (life ring, net gun or EVA, section 6d) earns the
crew a rescue bonus, but only if they went out by accident (see "No jettison farming" below). If nobody rescues them in time, the Gopher Recovery Tug picks them up: nobody is lost for good,
but the tug charges a fee and there is no bonus.

**Crew can jettison anybody on purpose (Jake's call)**, crewmates included. Putting a crewmate in the airlock and
pulling the lever is an ordinary action, not a prank, so the prank limits in section 11 don't apply to it. It stays
inside the co-op rules because the victim is never out for long: they float outside, can puff back with the suit
thruster or be reeled in, and the tug returns them otherwise. The cost lands on the team (the tug fee, a pair of
hands missing for a while), and a crewmate thrown out with the lever never earns a rescue bonus.

**No jettison farming (Jake's call: "we can't just spam jettisoning people out for easy payouts").** Every
jettison must lose the crew money overall, for passengers, stowaways and crew alike. The rules:
1. **No rescue bonus for lever victims.** Anyone who leaves the ship because someone pulled the Express
   Disembarkation lever (whoever was in the airlock, plus anyone sucked out by the faulty interlock) earns no rescue
   bonus when reeled back in. Rescuing them only cuts the penalty. The rescue bonus pays only for people thrown out
   by in-flight events the crew didn't trigger (a hull breach, a popped cargo door, an asteroid hit). The server
   tags each person outside with what put them there, so this check is exact.
2. **One stowaway bounty per stowaway.** The bounty pays once, and only for a stowaway who refused the ticket.
   Reeling them back in and throwing them out again pays nothing. Each mission decides how many stowaways there
   are, so the total bounty has a fixed ceiling.
3. **A wrongly jettisoned passenger is always a loss.** A refund plus a reputation hit. A rescue cuts the penalty
   but never to zero and never into profit.
4. **Air isn't free.** Every lever cycle bills an "airlock recharge" fee at payout, and it gets bigger with each
   cycle in the same mission. After each cycle the air tanks take about a minute to refill (a gauge by the lever
   creeps back to green), so the lever can't be pulled again right away.
5. **The cabin is watching.** Every jettison drops the mood of the passengers who saw it, and that stacks, so a crew
   that keeps doing it pays for it in the biggest number on the bill: arrival mood.
6. **Balance check:** economy-designer's sim must show that any chain of jettisons and rescues, of any person, in
   any order, ends below doing nothing. The only jettison that should feel like a win is the bounty for a stowaway
   who refused a ticket, and even that is less than the fare they would have paid.

**Consequences**
- **Stowaway buys a ticket:** walk-up fare added to the payout. No mood cost.
- **Refusing stowaway jettisoned:** small bounty from HQ (the airline loves this). No reputation cost. Nearby
  passengers get a small mood hit (they saw that), unless they are the sort that cheers. Reeling them back in
  earns nothing extra (no farming rule 2): they're just a grumpy stowaway again.
- **Stowaway jettisoned without being offered a ticket:** allowed (the crew can skip the offer), but no fare and a
  smaller bounty, so the offer is always worth the few seconds.
- **Paying passenger jettisoned by mistake:** full refund, a big reputation hit, a furious review read out on the
  results screen. They also get the bubble helmet and are recoverable: a crew rescue cuts the penalty to a small one
  but never pays a bonus (no farming rule 3; they're still furious). Their ticket turns up in their other coat pocket on the
  results screen.
- **Crew blown out:** if not belted or holding a grab handle when the cabin decompresses, crew go too. They float
  outside with a bubble helmet and can try to puff back with a tiny suit thruster while friends throw a line. Not
  dead, never out of the game for long. Reeling them back in saves the tow fee; it pays a (smaller) rescue bonus
  only if an in-flight event threw them out, never the lever.
- **Cargo and luggage blown out:** lost unless retrieved on an EVA. Costs the item's value.
- **Cut:** locking the stowaway in the supply closet for arrival security (replaced by the ticket offer; Could at
  most).

**Tone risk and how to keep it light.** Throwing a person into space is dark if played straight. Rules:
- Nobody is ever harmed on screen. Every ejected person gets the bubble helmet and float ring automatically,
  animates as fine (annoyed, embarrassed, or waving), and is either rescued by the crew or picked up off-screen by
  the tug. The results
  screen confirms they are OK and gives them a gag line ("Stowaway, 34: Now a Gopher Spacelines frequent
  flyer").
- Played as airline satire, not cruelty: the lever is a corporate product ("Express Disembarkation, a
  Gopher Spacelines exclusive!"), with a jingle, a printed safety card and a cheery voice-over.
- Slapstick physics, not violence: a soft *fwoomp*, cartoon wind lines, a cork-pop sound, the stowaway spinning
  away like a beach ball. No gasping, no suffocation, no bodies.
- The real joke is on the crew: the airlock is faulty, so the crew risks blowing themselves out too.
- art-director should review the animation and audio against this list before it ships.

**Authority:** Server owns the ticket roll and its result, airlock door states, the lever, decompression force and
who gets ejected. The pull toward the airlock is applied on the server (physics-netcode owns how it replicates).
**Scope:** Must (ticket offer with the tuned buy chance, walk-up fare, stowaway into airlock, lever, eject with
helmet, tug pickup line with fee, refund/rep cost if wrong). Should: faulty-interlock cabin decompression, rescue
bonus (needs 6d). Could: lock-in-closet option.

### 5. Cruise: in-flight services and passenger moods

The calm stretch between disasters. Passengers show what they want; the crew serves them.

- **Hands:** push the galley cart down the aisle, pour coffee from a pot into cups (tilt to pour, overfill spills),
  hand out meal trays, toss pillows and blankets, hand a sick bag to the green-faced one, put a slide reel into
  the projector for the in-flight show, sell duty-free from the cart (Gibby plushies, Moon rock paperweights).
  Optional: someone performs the safety demonstration in the aisle with the life-ring prop.
- **Objects:** galley cart (about 60 kg, wheeled, brakes), coffee pot (1.5 kg, liquid sloshes), cups (0.2 kg),
  meal trays (0.8 kg, lid pops off), pillows and blankets (light, soft), sick bags, slide projector (fixed) and
  slide reels (0.5 kg), duty-free items (0.2-2 kg).
- **Passenger moods (from Vision):** each passenger shows a face icon (Delighted, Fine, Grumpy, Furious) and a want
  bubble (drink, food, blanket, entertainment, toilet, calm). Serving the right thing lifts mood; the wrong thing
  does a little; nothing lets it slide. Rough flying, events and seeing someone jettisoned lower it. Furious
  passengers act out: unbuckle, spam the call button, wander toward the airlock, or demand a manager.
- **Goes wrong:** turbulence sends the cart rolling down the aisle with the brake off; coffee goes everywhere in
  zero-g as floating blobs; the wrong tray goes to the vegetarian VIP; a pillow fight starts; the slide reel is
  upside down and the projector shows Gibby on his head.
- **Friend:** one steers and brakes the cart while the other serves both sides of the aisle; one keeps the flying
  smooth while the cabin crew pours.
- **1 / 2 / 4 players:** 1: autopilot flies, fewer passengers, wants come slower. 2: one flies, one serves (the
  pilot can leave the seat when it's calm). 4: two on the cart, one on the show and the sick bags, one flying.
- **Join late / drop:** no special handling.
- **Authority:** Server owns wants, moods, what each passenger received and duty-free sales. Clients predict their
  own grab and pour; liquid blobs can be cosmetic per client.
- **Failure and cost:** low mood on arrival lowers pay and reviews; Furious passengers cause events. Duty-free
  earns a little extra, but pushy selling (offering to someone who doesn't want it) costs mood.
- **Scope:** Must (2-3 wants: drink, food, calm; cart; mood icon). Should: duty-free, blankets, sick bags,
  entertainment. Could: live safety demo, pillow fights.
- **Cargo runs:** no service. The cruise is a short quiet stretch to re-strap anything that shifted at launch.

### 6. In-flight events

Some missions roll one or more events during cruise (Vision has 13). Jake named four. Each one below adds to or
uses the Vision list.

**6a. Asteroid avoidance (new)**
- **Hands:** Pilot steers with the yoke; a spotter in the observation bubble (or at a porthole) calls out
  "left, LEFT!" and works a searchlight or a little radar scope with a blip.
- **Objects:** asteroids outside (scripted paths, not player-carried), radar scope (fixed), searchlight handle.
- **Goes wrong:** a near miss tips the whole ship; a hit dents the hull and starts a leak (6b); a pebble clangs
  around the cabin like a pinball.
- **Friend:** the Pilot can't see the asteroids coming from below and above; the spotter can.
- **1 / 2 / 4:** 1: radar scope moves into the cockpit, fewer rocks. 2: pilot and spotter. 4: plus two people
  bracing passengers and catching luggage.
- **Authority:** Server spawns asteroids and resolves hits; ship motion replicated by physics-netcode.
- **Failure and cost:** each hit causes damage (repair cost) and may start a leak or knock things loose.
- **Scope:** Should.

**6b. Ship repairs (Vision events 2, 3, 8, 9)**
- **Hands:** grab the repair kit; hold a patch plate over a hissing hole while a friend welds it; clamp a fuel
  line; smack a sparking panel; spray the extinguisher (with recoil).
- **Objects:** patch plate (4 kg, 0.6 m square), welder (3 kg, cabled), wrench (1 kg), extinguisher (6 kg).
- **Goes wrong:** the plate drifts off; the welder cable snags on a seat; the extinguisher propels you backwards
  down the aisle.
- **Friend:** the hull leak is two-person by design (hold plus weld).
- **1 / 2 / 4:** 1: the patch plate has a magnetic "stick" mode so one person can do both, slower. 4: more leaks at
  once.
- **Authority:** Server owns damage state and repair progress.
- **Failure and cost:** unrepaired damage costs at payout and gets worse (air loss lowers mood, fuel leak means a
  bigger refuel).
- **Scope:** Must (hull leak is already in Vision's Must list).

**6c. EVA (Vision event 12, extended)**
- **Hands:** suit up at the airlock (grab a helmet, clip on a tether), step out, clamber along grab rails
  hand-over-hand, scrape junk off the windshield, re-seat a knocked-out antenna, fetch luggage that was blown out.
- **Objects:** tether (physics rope, about 20 m), helmet (worn), suit puff thruster (small impulses), scraper,
  antenna dish (10 kg).
- **Goes wrong:** the tether wraps round the tail fin; the crew member floats out to the end of the line and bounces
  back; the airlock door is closed behind them by a prankster (see section 9, with limits).
- **Friend:** someone inside minds the tether reel and the airlock; the Pilot flies gently so the EVA crew isn't
  flung off.
- **1 / 2 / 4:** 1: autopilot holds still, tether auto-reels. 2: one out, one in. 4: two out, one on the reel, one
  flying.
- **Authority:** Server owns tether and EVA state; physics-netcode owns the rope.
- **Failure and cost:** if the EVA crew comes loose they drift (go to 6d). Unfinished EVA jobs carry their event's
  cost.
- **Scope:** Could (Vision already lists EVA as Could). The recovery part (6d) is Should, because jettison needs it.

**6d. Recovering passengers or crew blown out of the ship (new)**
Anyone ejected (a jettison, decompression, a mis-jettison, an EVA mishap) floats outside in a bubble helmet and
float ring. Bringing them back yourself earns a rescue bonus if an event threw them out (Jake's call; lever
victims earn none, see section 4a); the tug is the fallback.
- **Hands:** from the open airlock, throw the life ring on a rope or fire the harpoon-net gun at them, then reel
  them in hand-over-hand. Or go out on an EVA tether and grab them. A floating crew member can puff their suit
  thruster to drift toward the line.
- **Objects:** life ring on a rope (2 kg plus about 15 m of rope), net gun (5 kg, fires a weighted net on a line),
  the floating person (passenger or crew).
- **Goes wrong:** the throw misses and the rope drifts off; you net the wrong thing (a suitcase); you reel them
  in too fast and they slam into the airlock door; the person you pulled in was the stowaway you just threw out.
- **Friend:** one aims and throws, one holds the rope anchor so the thrower doesn't follow it out.
- **1 / 2 / 4:** 1: anchor post at the airlock for the rope. 2 and 4: anchor plus thrower; with 4, one keeps
  passengers away from the open airlock.
- **Rescue bonus:** reeling someone back aboard before the ring runs out pays a bonus at payout if an in-flight
  event threw them out (passenger: bigger; crew: smaller). Lever victims earn no bonus; reeling them in only cuts the
  penalty or saves the tow fee. Once per person per mission.
- **Time limit:** a soft timer, shown as the float ring slowly deflating (comedy, not suffocation). When it runs
  out, the Gopher Recovery Tug collects them: never lost, but a towing fee and no bonus (passenger: plus refund and
  reputation hit; crew: plus a short respawn wait in the crew quarters).
- **Authority:** Server owns who is outside, rope attach state, the timer and who earned the rescue bonus.
- **Scope:** Should for passengers and crew (needed for the faulty-airlock decompression). Must: the tug pickup on
  timeout, so nothing is ever lost permanently by default.

### 7. Arrival and landing

**At a space station (18 Dec 2026, Jake):** the ship backs into the berth as built (F7) and the crew and passengers walk
down a glass gangway into the station's main terminal, a retro-future glass dome (`Docs/DomeTerminal_Plan.md`).

As in Vision: the Pilot lands, each destination has its hazard. Seatbelt sign on, everyone belted, everything
stowed. Unbelted people and loose items get thrown around on touchdown.
- **Authority:** Server. **Scope:** Must (one destination per milestone).

### 8a. Cargo unload under a timer (cargo and mixed runs)

The client's dock slot is rented by the minute. A big clock above the dock counts down.
- **Hands:** unstrap the load, hand-truck or carry crates down the ramp, set them on the client's marked pallets
  (each pallet is labelled), hold the fragile one like a baby. Optional: work the dock crane (two levers and a
  hook) for the heavy piece.
- **Objects:** crates (10-200 kg), hand truck, dock crane hook (fixed crane, swinging hook), client pallets (marked
  zones), a foreman NPC with a clipboard who signs off each crate.
- **Goes wrong:** the stack comes down when the first strap is undone; the crane hook swings the crate into the ship;
  a crate goes on the wrong pallet; the stowaway pops out of a crate and runs into town.
- **Friend:** one runs the crane, one guides the load; two-person carries for the big crates.
- **1 / 2 / 4:** 1: longer slot, hand truck holds more. 2: crane plus carrier. 4: two carriers, one crane, one
  checking labels.
- **Authority:** Server owns the timer and which crate is on which pallet and in what condition.
- **Failure and cost:** the clock is soft. Crates not delivered when it runs out cost a late fee per crate, and the
  crew keeps unloading until they're done. Damaged crates are paid at a cut rate.
- **Scope:** Must (milestone 3).

### 8b. Shore leave, then round-up (passenger and mixed runs)

As in Vision (Core loop step 5, Destination ladder). Passengers go out to the attraction; a departure timer runs;
a recall horn sounds; the crew rounds them up and counts them aboard.
- **Hands:** open the ramp, point the way (passengers follow a held Gopher Spacelines flag on a stick), sound the
  recall horn, find stragglers, pry them off rides, carry the asleep or stubborn ones, count them through the ramp
  with a tally clicker.
- **Objects:** tour flag (1 kg pole), recall horn (fixed on the ship, or a handheld megaphone 1.5 kg), tally
  clicker, passengers, attraction props per destination.
- **Goes wrong:** the tally says 12 of 11; a passenger is in the gift shop queue and won't leave; the one you're
  carrying grabs a lamp post; a different crew's passenger gets on.
- **Friend:** one holds the ramp and counts (and keeps the rounded-up ones from wandering off again), the others
  search.
- **1 / 2 / 4:** 1: fewer passengers, passengers drift back on their own when the horn sounds. 2: one at the ramp,
  one searching. 4: three searching in different directions.
- **Authority:** Server owns the shore-leave timer, passenger positions and AI, and the aboard count.
- **Failure and cost:** the departure timer is soft: when it runs out the crew is docked a fee for each passenger
  not yet aboard, and the round-up carries on until everyone is back. Once all passengers are loaded back on the
  ship (and it is refuelled), the mission cuts to the payout. Whether a passenger can ever be left behind for good is
  still Vision Open question 5.
- **Scope:** Must (milestone 4, one attraction).

### 9. Refuel (physics hose)

Before leaving the destination the crew must refuel. The pump is at the pad; the fuel port is on the ship's
flank, a little too high.

- **Hands:** unhook the nozzle from the pump, drag the heavy hose off its reel across the pad, round the landing
  gear, up the service ladder; line the nozzle up with the fuel port and shove it in until it clunks and locks.
  Someone works the pump: pull the start lever and keep a pressure needle in the green with a hand wheel. Watch
  the ship's fuel gauge through the porthole or on a dial at the port. Unplug when full, drag the hose back.
- **Objects:** hose (about 15 m, segmented physics cable, fairly heavy, drags and snags), nozzle (about 8 kg, has
  to be aligned to plug in), pump with start lever and pressure wheel (fixed), fuel port (on the ship, with a
  flip-up cap), service ladder or scissor lift.
- **Goes wrong:** the hose snags on the landing gear and won't reach; a kink stops the flow until someone
  straightens it; pressure goes too high and the hose whips around the pad like an angry snake, knocking crew
  over; the nozzle pops out and sprays fuel (slippery pad, fuel cost); someone drives the hand truck over the hose;
  overfill gushes out of the overflow pipe onto whoever's standing under it.
- **Friend:** one holds the nozzle in the port (it kicks under pressure) while the other runs the pump; with more,
  one walks the hose clear of snags.
- **1 / 2 / 4 players:** 1: the nozzle has a latch that holds it in, and the pump has a slow "auto" setting; the
  player runs between them. 2: nozzle and pump. 4: nozzle, pump, hose-walker, and one finishing the round-up or
  unload.
- **Join late / drop:** a dropped player holding the nozzle lets go; the hose falls (comedy, no penalty).
- **Authority:** Server owns plug state, flow, fuel level and spill. physics-netcode owns the hose simulation and
  how it replicates (hose shape can be client-smoothed; plug state and whip forces are server-decided).
- **Failure and cost:** spills cost fuel money and make the pad slippery. Leaving with the tank short is allowed
  (there is no played return flight): the shortfall is billed at payout as a pricey "emergency top-up" on the way
  home. Fuel price per destination is an economy lever.
- **Scope:** Must (hose, plug in, pump lever, fill). Should: pressure wheel, whip and pop-off, kinks. Could: hose
  upgrades (longer, lighter), fuel types per destination.

### 10. Payout

- **No return flight (Jake's call).** When the arrival work is done (cargo unloaded and/or passengers rounded up and
  loaded back aboard) and the ship is refuelled, the Pilot hits the departure button, the ship lifts off and the
  screen cuts to the payout with a cheery jingle.
- **Payout:** the results screen from Vision (Core loop step 8), plus: checks skipped and their consequences,
  timer fees (late departure, unload, round-up), stowaways who bought tickets and who went out the airlock, everyone
  jettisoned (and whether they had a ticket), rescues (bonus) vs tug pickups (fee), fuel spilled or short. Then the
  side-gig reveal, catches and awards (section 11).
- **Authority:** Server calculates payout and sends it to everyone.
- **Scope:** Must (results screen with pay). Should: funny stats. Should: reveal and awards.

## Co-op roles across the mission

Roles stay jobs, not classes (Vision, Crew roles). Who naturally leads each phase:

| Phase | Lead | Support |
| --- | --- | --- |
| Boarding | Steward (ramp), Loadmaster (hold) | Anyone carries |
| Pre-flight checks | Pilot reads | Everyone does |
| Launch | Pilot | Engineer callout, others catch |
| Ticket check, jettison | Steward | Loadmaster searches the hold, anyone helps carry |
| Services | Steward | Anyone on the cart; Pilot flies smooth |
| Asteroids | Pilot | Spotter |
| Repairs, EVA, recovery | Engineer | Anyone holds, throws, anchors |
| Unload | Loadmaster | Anyone carries; crane operator |
| Shore leave round-up | Steward at the ramp | Everyone searches |
| Refuel | Engineer on the pump | Anyone on the nozzle and hose |

## Controls

Same verbs as the rest of the game (grab, carry, throw, use, hold-to-use), plus:
- **Hold-to-use** for levers that need commitment (launch key, Express Disembarkation lever, pump start).
- **Aim and push to plug:** carry the nozzle, line it up, push forward to seat it. A soft snap-cone so it's
  forgiving but not automatic.
- **Tilt to pour:** while holding a coffee pot, the use button tilts it.
- **Inspect:** hold a ticket up to the face to read it (zooms the ticket).
- **Throw with rope:** life ring and net gun throw the held item, rope stays attached to an anchor or your hand.

## Physics objects summary

| Object | Rough mass / size | Phase | Failure it creates |
| --- | --- | --- | --- |
| Suitcase | 5-25 kg, 0.4-0.9 m | Boarding, launch | Bursts, rains from bins, flies on launch |
| Cargo crate | 10-200 kg, 0.5-1.5 m | Boarding, unload | Topples, slides, breaks if fragile |
| Hand truck | 20 kg | Boarding, unload | Runs over hoses and feet |
| Galley cart | ~60 kg, wheeled | Checks, launch, services | Rolls loose, rams people |
| Coffee pot, cups | 1.5 kg / 0.2 kg | Services | Spills, floating blobs |
| Meal tray | 0.8 kg | Services | Lid pops, wrong order |
| Boarding pass | near 0, paper | Ticket check | Flutters off in zero-g |
| Manifest clipboard | 0.5 kg | Checks, ticket check | Dropped, lost under seats |
| Passenger / stowaway | 60-90 kg ragdoll-ish | All | Wanders, flees, gets blown out |
| Patch plate, welder | 4 kg, 3 kg cabled | Repairs | Drifts, cable snags |
| Extinguisher | 6 kg | Repairs | Recoil propels the user |
| Tether / rope | 15-20 m physics rope | EVA, recovery | Tangles, flings |
| Life ring on rope, net gun | 2 kg, 5 kg | Recovery | Misses, nets the wrong thing |
| Fuel hose | ~15 m segmented cable | Refuel | Snags, kinks, whips |
| Fuel nozzle | ~8 kg | Refuel | Pops out, sprays |

**The ship stays still; the sky moves (Jake's call, 15 Dec 2026).** The shuttle never moves as a physics body.
Launch shake, turbulence, thrust and gravity flicker are faked: the skybox and planets move, and the server applies
forces, shakes and gravity changes to loose objects and players inside the ship. "Ship motion" in this doc means
that effect, not a moving actor. Docking and landing swap the view outside the windows and doors (or stream in the
destination level next to the parked ship).

**Update (16 Dec 2026): the ship is pilotable.** The pilot flies a server-owned nav state and the exterior moves
around the still ship from it; ship motion now comes from the pilot as well as from scripted shakes. AUTO reproduces
the automatic cruise and docking described here. See `Docs/ShipFlightDamage_Plan.md`.

Exact masses, damping and replication: physics-netcode.

## Economy hooks

No numbers here; economy-designer owns them. What each should feel like:

- **Late departure fee:** a nudge, not a disaster. Missing the window by a little should cost about what one grumpy
  passenger costs.
- **Skipped checks:** cost nothing directly; the consequence costs. The crew should learn "the five seconds would
  have saved us money".
- **Overweight baggage fee:** small, frequent, a bit cheeky. Fun to collect, never worth upsetting a VIP over.
- **Stowaway bounty:** a small, satisfying bonus for jettisoning a stowaway who refused a ticket. Less than the
  walk-up fare, so a stowaway who buys is the better result and the jettison is the funny consolation prize.
- **Walk-up fare:** what a caught stowaway pays when they buy a ticket. More than the jettison bounty, so the offer
  is always worth making. The buy chance (start about 80%) is a tuning number.
- **Wrongful jettison:** clearly worse than missing a stowaway. Refund plus a reputation hit that the crew
  remembers. Rescuing the passenger should cut most of it.
- **Rescue bonus:** a nice "we're heroes" moment, paid for bringing someone back aboard yourself, but only when an
  in-flight event threw them out, never the lever (section 4a, no jettison farming). Bigger for passengers than for
  crew. Once per person per mission.
- **Airlock recharge fee:** billed for every lever cycle, bigger each time in the same mission. One cycle for a
  refusing stowaway should barely register; the fourth should hurt.
- **Recovery tow fee:** noticeable but smaller than a refund. Crew tows cost less than passenger tows. Tug pickups
  never pay a bonus.
- **Timer fees (soft timers):** every timer (boarding window, unload slot, shore-leave departure) docks a fee when it
  runs out instead of failing the mission. Each should sting like a grumpy passenger, and pile up if the crew keeps
  dawdling.
- **Duty-free sales:** pocket money. A good cart round pays for the coffee; it never beats doing the job well.
- **Mood on arrival:** the biggest single swing in passenger pay (as Vision says).
- **Repairs:** each unfixed problem should sting a little at payout; fixing it in flight should feel like saving
  money.
- **Unload timer:** finishing early can pay a small "quick turnaround" bonus; late is a fee per crate or a forfeit.
- **Fuel:** price varies by destination (the far ones are pricey). Spills should feel wasteful, not ruinous.
  Leaving short is billed as a pricier emergency top-up, so filling up properly is always cheaper.
- **Personal wallet:** each player has their own wallet of Gibby Bucks, filled by side gig pay and reveal awards, and
  spent only on personal cosmetics. It is separate from the team bank.
- **Side gigs (19 Dec 2026):** pay personal Gibby Bucks only. They never pay the team, but they can cost the team a lot
  through the normal bills (hull repairs after a bomb, the tow, death fees, animal control). No cap (section 11).
- **Deaths:** a crew replacement fee per dead crew member, compensation plus the refunded fare per dead passenger
  (`Docs/Vitals_Plan.md`).
- **Unlocks tied to this plan:** better tools that tame one phase each (a longer, lighter hose; a ticket scanner
  instead of a punch; a fixed airlock interlock; auto-belts; a motorised galley cart). Each removes one kind of chaos,
  never all of it.

## 11. Side gigs, rough-housing and death

**Rewritten 19 Dec 2026 from Jake's direction.** Detail specs: `Docs/Vitals_Plan.md` (stage 17) and
`Docs/SideGigs_Plan.md` (stages 18-21). Design calls made while Jake was away are marked there.

**What changed from the 15 Dec version.** The rule "the crew wins or loses together; nothing secret can fail the
mission, lose anyone for good or wreck the ship" is **dropped**. So are the Gibby Hotline (reports, catch windows,
fines, the Trainee hat), prank charges and the mischief kit, guess-the-gig, the cosmetic and upgrade-voucher reward
kinds and the team cost cap. Kept: gigs from the first mission, the personal wallet, owner-only secrecy, the reveal,
the host switch.

### Vitals and death (Jake)
- Every crew member has **Air, Warmth and Health**. Out of air on a long spacewalk, or choking and freezing outside
  without a suit, blacks you out; a crewmate has 15 s to get you to air (carry, tow, reel or a spare air canister);
  then you die. Health 0 (the bomb, the alien, a ray gun) kills at once.
- **Dead players spectate** the living crew until the mission ends, and everyone is back at the next `MissionStart`.
- **All crew dead** ends the mission at once: towed home, TOTAL LOSS on the results.
- Passengers die only from the gig threats and from being outside with no hood (the lever, the blowout and the tug
  stay non-lethal for them).

### Rough-housing, the new pranks (Jake)
Silly things anyone can always do to troll friends, with no catching and no reward:
- **Throw things at people:** luggage, tools, crates hit a crew member, passenger or stowaway hard enough to **ragdoll
  them for 1-3 s** (they drop what they hold). 4 s immunity after, so nobody is stun-locked.
- **Unhook a crewmate's tether** (1.5 s hold; they can brace to stop it).
- Later: whoopee cushion, lamp test, lock out, shove, strap slacker, prank announcement.
- Host switch on the Crew Notice Board: GIGS OFF / GIGS / GIGS + ROUGH-HOUSING (default).

### Side gigs (Jake)
- Before launch, a player may find a **dossier** in their crew locker with a secret job. Not everyone gets one.
- **Smuggler gigs:** a dangerous thing rides as ordinary cargo. It has a faint **gold aura only its smuggler sees**,
  and a **snooze job** the smuggler must keep up, with tells anyone can notice:
  - **The Critter** (a Lunar Gnasher in a pet carrier): **feed it**. Loose, it bites, scares passengers and **goes
    for the airlock** and opens it. The crew can catch it, or **cycle it out of the airlock**, which fails the gig.
  - **The Bomb** (a CLOCKWORK PARTS crate): **wind its timer back** or **defuse** it (which fails the gig). At zero it
    blows: hull zones holed, people near it dead, the mission in jeopardy.
  - **The Gun** (a violin case): **vent its charge**. Overcharged, it fires on its own; once the case is open anyone can
    fire it.
  - Delivered to a contact at the depot for personal cash.
- **Saboteur** (from rival Lunar Lines): paid per death, crew and NPCs, with a jackpot for being the sole survivor or
  surviving with one other. Must survive.
- **Foil** (from Gibby's Insurance Department): paid per survivor, crew and NPCs, with a bonus if nobody dies.
- **The reveal** after the payout shows every gig, every death and who was last to touch the victim, then awards.

### Authority
Server: vitals, death, knock-outs, the gig roll, threat meters, the Gnasher, the bomb and gun, the counts, the reveal.
Owner-only: each player's vitals values, gig, dossier, threat meter and the gold aura. Everyone: vital state (fine,
low, blacked out, dead), knock-out state, the tells, the reveal.

**Scope:** milestone 5. Must: vitals and death (17), knock-outs and the unhook (18), the gig framework and the Critter
(19), the reveal (21). Should: the Bomb, the Gun, the Saboteur and the Foil (20). Could: the later rough-housing verbs.

## UI needed

Prefer diegetic, 60s-style UI (in the world) over HUD where it stays readable.
- **Phase banner and deadline:** a flip-board departure sign at the gate, a big analog countdown clock at the dock
  and pad, a seatbelt sign and "Cruise" lamp in the cabin; a small HUD line with the current phase and time left as
  a fallback.
- **Checklist:** the clipboard (readable when held), station check lights (red/green), and a summary lamp panel in
  the cockpit.
- **Boarding pass and manifest:** readable props (name, seat, photo, stamp).
- **Passenger icons:** mood face and want bubble above each head (from Vision).
- **Airlock:** door-seal lamp (red/green), the guarded lever, a cheery "Express Disembarkation" sign.
- **Recovery:** float-ring deflation shown on the floating person; an off-screen arrow for people outside.
- **Refuel:** pressure gauge on the pump, fuel gauge at the port and in the cockpit, a "plugged in" clunk light.
- **Round-up:** aboard counter at the ramp (big flip digits), tally clicker.
- **Side gigs:** a dossier in the locker readable only by its owner; the wrist card with the brief, the snooze meter
  or the survivor count; the gold aura on the smuggled thing (owner only).
- **Vitals:** Air, Warmth and Health on the wrist strip; frost, grey-out and red edges; heartbeat; blackout screen;
  the spectator banner and Next/Prev.
- **Stowaway ticket offer:** walk-up fare ticket book; a short "thinking" beat on the stowaway, then a yes (wallet
  out) or no (arms folded).
- **Results screen:** pay breakdown, timer fees, rescue bonuses vs tug fees, funny stats, deaths, the reveal and
  awards.
- **Crew Notice Board:** GIGS OFF / GIGS / GIGS + ROUGH-HOUSING (default).

## Content needed

art-director writes the briefs; pipeline-artist builds.
- **Models:** departure flip-board, luggage scale, hand truck, galley cart, coffee pot, cups, meal trays, pillows,
  blankets, sick bags, slide projector and reels, duty-free items (Gibby plushie, Moon rock paperweight), boarding
  passes (several fake variants), ticket punch, manifest clipboard, station check buttons, airlock with wheel door
  and guarded lever, bubble helmet and float ring (for ejected people), Gopher Recovery Tug (distant silhouette),
  life ring and rope, net gun, tether reel, patch plate, welder, extinguisher, fuel pump with reel, hose, nozzle,
  fuel port, service ladder, dock crane and pallets, tour flag, megaphone, tally clicker, crew lockers, dossiers,
  whoopee cushion, Gibby mascot head, walk-up fare ticket book, pet carrier and the Lunar Gnasher, the CLOCKWORK PARTS
  bomb crate, violin case and Zap-O-Matic, spare air canisters, the crew economy hood.
- **VFX:** coffee blobs in zero-g, decompression wind lines, airlock *fwoomp* puff, fuel spray and puddles,
  extinguisher foam, welding sparks, asteroid dust.
- **Sounds:** flip-board clatter, ticket punch, check-button clunk, decompression cork-pop and wind, Gibby's
  "Thank you for flying with us!", tug horn, pump thrum, hose slap, nozzle clunk, overflow gush, recall horn,
  departure jingle, whoopee cushion, bonk and knock-out thud, heartbeat, ticking, growls, the zap, the blast,
  Gibby's "sudden vacancy in the crew" PA.
- **Animations:** stowaway flee and struggle, stowaway thinking then paying or refusing, ejected person waving and
  spinning, passenger hand-over-ticket, passenger follow-the-flag.
- **Text:** checklist items, fake ticket gags, dossiers, reveal lines, death cause lines, award names, Gibby
  announcements.

## Build stages

**Earth launch and the dome terminal (milestone 4E, 18 Dec 2026):** stages E1-E6 in `Docs/EarthLaunch_Plan.md` and
T1-T4 in `Docs/DomeTerminal_Plan.md`, queued after the cabin refit (`Docs/Roadmap.md`).

Each stage is small enough to test on its own. Owners in brackets. editor-operator wires up and tests every stage
(placing actors, PIE with 2 clients); reviewer-qa reviews and updates `Docs/Mechanics.md` after each.

**Milestone 3: first playable (cargo run)**
1. **Mission director (phase state machine).** Server-owned list of phases with timers, a replicated current phase,
   and a debug HUD line. Phases are data-driven so run types can skip phases. Timers are soft: running out records a
   fee and the phase carries on. After refuel the director cuts straight to Payout (no return flight). Test: step
   through all phases with console commands in 2-player PIE; both clients see the same phase; let a timer run out
   and check a fee is logged. [gameplay-coder]
2. **Timed cargo boarding.** Dock countdown; late-departure fee if it runs out; crates in the hold counted at
   launch; left-behind crates forfeited. Test: load 3 of 4 crates, let the timer run out, check the fee and the
   manifest. [gameplay-coder; crates and straps from physics-netcode]
   **Build spec: `Docs/CargoBoarding_Plan.md`** (grab/carry/throw, two-person heavy lift, hold volume, manifest
   freeze and per-crate forfeits when Boarding ends, Ready button, test level). Straps are moved out of stage 2
   into their own later stage (2f), before launch shake needs them.
3. **Pre-flight checklist.** 4-6 items with station check buttons; skipped items seed one matching event each
   (cargo door pops, loose cart). Test: skip one check, launch, confirm the matching event fires. [gameplay-coder]
   **Build spec: `Docs/PreflightChecks_Plan.md`** (five items, straps folded in from 2f, signed vs true, launch key, minimal launch shake, seeded consequences).
4. **Timed cargo unload.** Client pallets, foreman sign-off, dock clock (soft: late fee per crate), condition per
   crate. Test: unload in time vs. late, compare results. [gameplay-coder]
   **Build spec: `Docs/ArrivalUnload_Plan.md`** (Cruise auto-ends, automatic docking at Gibby's Orbital Depot, a third "depot" exterior, crate condition, delivery zone and SIGN FOR DELIVERY button, receipt with Late and Damaged stamps, hooks for refuel and payout).
5. **Refuel hose.** Hose cable, nozzle plug-in snap, pump lever, fuel level. Test: 2 players plug in and fill;
   the hose shape and plug state agree on both clients. [physics-netcode for the hose; gameplay-coder for pump and
   fuel state; pipeline-artist for pump, hose, nozzle, port]
   **Build spec: `Docs/RefuelPayout_Plan.md`** (stages 5a-5f: the hose as a 12 m server tether plus a cosmetic cable, depot nozzle locked in the pump holster until Refuel, aim-and-push plug-in into the existing `AFuelPortSocket`, dead man's pump handle and a half-rate clip, surges that pop an unbraced nozzle, auto shut-off, 120 s pump slot, depart on the launch key, fuel bill, spill and emergency top-up lines).
6. **Cut to payout and the results screen with the new lines** (checks skipped, timer fees, fuel spilled or short).
   Placeholder numbers, then real ones. [gameplay-coder; economy-designer for numbers]
   **Build spec: `Docs/RefuelPayout_Plan.md`** (stages 6a-6d: categories on every ledger line, contract pay per delivered crate with the Damaged and Late cuts, net profit, Gibby's stamp EXEMPLARY / ADEQUATE / SEE ME, the `FRunSummary` hook with `OnRunCompleted`, a results screen on every player with a host-only CONTINUE that starts a new mission).

**Milestone 4: passenger runs**
7. **Passenger boarding.** Bags on the scale, seat assignment, belts, departure board. Test: board 4 passengers in
   2-player PIE; one left behind if the window closes. [gameplay-coder]
   **Build spec: `Docs/PassengerRuns_Plan.md`** (milestone 4 is built in the order 7, 12, 13, 11 (with 10), 8, 9, one PR each; stage 7 in full: passengers as server-driven characters, lead by the hand and carry, crew-only belts, bags on the cargo manifest, departure board, left behind, the SEAT BELTS check, tumbles at launch and docking, fares at Payout, test level `Lvl_PassengerRun`).
8. **Ticket check and one stowaway.** Boarding passes, manifest, punch, verified flag; a stowaway hides in a bin or
   the toilet and runs when found. Test: find and catch the stowaway with 2 players. [gameplay-coder; pipeline-artist
   for passes and punch]
   **Build spec: `Docs/PassengerRuns_Plan.md`** (stage 8, fifth PR of milestone 4).
9. **Ticket offer, airlock and Express Disembarkation.** Walk-up fare ticket book and the server-rolled buy chance
   (start about 80%); a buyer pays and is seated; a refuser goes to the airlock. Inner door wheel, guarded lever,
   ejection with bubble helmet and ring, tug pickup line and fee on results; refund and reputation if wrong. Test:
   force the roll both ways with a console command; jettison a refusing stowaway, then a paying passenger, compare
   results. Also the no-farming rules: airlock recharge fee and refill gauge, one bounty per stowaway. Test: jettison
   and reel in the same stowaway three times; the results must show a net loss. [gameplay-coder for state; physics-netcode for the eject impulse; pipeline-artist for helmet, ring,
   airlock, ticket book; economy-designer for fare, bounty and buy chance; art-director tone review]
   **Build spec: `Docs/PassengerRuns_Plan.md`** (stage 9, last PR of milestone 4, with the faulty interlock from stage 10).
10. **Faulty interlock decompression.** Cabin-wide pull toward the airlock for a few seconds when the inner door is
    open; unbelted people and loose items go out. Test: one belted and one unbelted crew member, 2-player PIE.
    [physics-netcode]
    **Build spec: `Docs/PassengerRuns_Plan.md`** (the cabin-wide pull is built in stage 11 for the door blowout; the airlock version comes with stage 9).
11. **Recovery.** Life ring on a rope and anchor, reeling in, float-ring timer, rescue bonus, tug pickup and fee on
    timeout, crew respawn, and the server tag for what put each person outside (event or lever). Test: a crew member
    thrown out by an event and rescued (bonus on results); one thrown out with the lever and rescued (no bonus);
    another left to time out (fee, no bonus). [physics-netcode for rope; gameplay-coder for timer, bonus and respawn; economy-designer for bonus
    sizes]
    **Build spec: `Docs/PassengerRuns_Plan.md`** (stage 11, fourth PR: the cabin door blowout event, outside state and cause tag, life ring on the hose tether, reel, tug, crew respawn).
12. **In-flight services and moods.** Galley cart, coffee pour, trays, 2-3 wants, mood icon. Test: serve 4
    passengers, check mood changes on both clients. [gameplay-coder; physics-netcode for cart and liquid; economy-
    designer for mood-to-pay curve]
    **Build spec: `Docs/PassengerRuns_Plan.md`** (stage 12, second PR: mood meter, Drink and Calm wants, one Furious behaviour, mood to pay; the galley cart and coffee slip to milestone 5).
13. **Shore leave and round-up** (already Roadmap milestone 4): tour flag, recall horn, aboard counter, soft
    departure timer (fee per passenger not aboard), cut to payout once all are aboard and refuelled. [gameplay-coder]
    **Build spec: `Docs/PassengerRuns_Plan.md`** (stage 13, third PR: Gibby's Starview Lounge at the depot, free time with the pump open, recall horn, round-up behaviours, aboard counter, depart with someone missing).

**Milestone 5: mixed runs and the reward loop**
14. **Mixed run template.** Mission director runs both 8a and 8b in parallel; boarding has both passengers and
    cargo. Test: 4-player PIE, crew splits at arrival. [gameplay-coder; economy-designer for mixed pay]
    **Build spec: `Docs/MixedRuns_Plan.md`** (refreshed 19 Dec 2026: unload and shore leave at the same time in one
    Turnaround, `Lvl_PassengerRun` with the cargo kit copied in (no `Lvl_Shuttle`, no cargo net), the passenger with
    freight, oversize luggage; stages 14a-14d).
15. **Asteroid avoidance.** (Moved to milestone 4F, stage F4 in `Docs/ShipFlightDamage_Plan.md`.) Spawned asteroid paths, radar scope, hits cause damage and leaks. [physics-netcode for
    ship hits; gameplay-coder for scope and damage]
16. **EVA.** (Moved to milestone 4F, stage F6 in `Docs/ShipFlightDamage_Plan.md`.) Suit up, tether, grab rails, windshield scraping. [physics-netcode for tether and zero-g movement;
    gameplay-coder for the job]
**Stages 17-22 rewritten 19 Dec 2026 (Jake's new direction; the old 17-20 were side gigs, pranks with charges, the
Gibby Hotline and the reveal). Build specs: stage 17 `Docs/Vitals_Plan.md`, stages 18-21 `Docs/SideGigs_Plan.md`.**
17. **Vitals, death and spectating.** Air, Warmth and Health; drains outside, in a vented hold and a holed room; the
    suit tank and the crew economy hood; blackout and revive (carry to air, reel, tow, air canister); death, the body,
    spectating the living; all-dead ends the mission (towed, TOTAL LOSS); death fees and results lines. Changes the
    F6c tug and the stage 11 crew hood (see the knock-on table in the spec). Test: 2 players; run out of air on a
    spacewalk and get towed in during the blackout; die unsuited outside and spectate; both die. [gameplay-coder;
    physics-netcode for the limp body; economy-designer for the fees]
18. **Rough-housing.** Thrown things knock out crew, passengers and stowaways (a replicated 1-3 s ragdoll, 4 s
    immunity), a knocked-out pilot coasts, unhook a crewmate's tether (cause Shoved), the host switch. Test: 3
    players; knock out a crewmate and a passenger, unhook a spacewalker, switch it off. [physics-netcode for the
    ragdoll and hits; gameplay-coder for the switch and the unhook]
19. **Side gig framework and the Critter.** Owner-only gig roll at `MissionStart`, dossiers in the lockers, the wrist
    card, the owner-only gold aura, the threat meter and tells, the Lunar Gnasher (feed it; loose, it bites and opens
    the airlock; catch it or cycle it out), delivery to the depot contact, personal pay. Test: 3 players; only the
    owner sees the dossier and the aura; deliver it; let it out and cycle it out. [gameplay-coder; physics-netcode for
    the Gnasher's movement; pipeline-artist for the carrier and the Gnasher; economy-designer for pay]
20. **The Bomb, the Gun, the Saboteur and the Foil.** Wind-up timer and wires, the blast (holed zones, deaths by
    distance), the self-firing Zap-O-Matic anyone can use, survivor counts with NPCs, Saboteur and Foil pay. Test: 3
    players; deliver and detonate the bomb; Saboteur sole-survivor jackpot; Foil pay. [gameplay-coder;
    physics-netcode for the blast; pipeline-artist; economy-designer]
21. **The reveal and awards.** The tabloid page after the statement: gigs, deaths with the last toucher, five awards.
    [gameplay-coder; pipeline-artist for award art]
22. **Polish extras** (was 21): duty-free, slide show, net gun, hose whip and kinks. Each tested alone.
    [gameplay-coder, physics-netcode]

**Stage 1 status (15 Dec 2026): built, 2-player PIE test passed, reviewed by reviewer-qa; the Shipping debug line and double-late-fee findings are fixed and retested.**

**Stage 1 playtest checklist (mission director)**
- Solo: `MissionStart Cargo`, then `MissionNext` through all 9 phases; the line reads Phase n/9 and ends at Mission Complete. Try Passenger (10 phases) and Mixed (11).
- Solo: `MissionJump CargoUnload`, `MissionExpire`: fee 750 appears once; a second `MissionExpire` is refused. `MissionNext` from Refuel lands on Payout.
- Solo: leave Boarding alone for 3 minutes: the line goes amber with OVERTIME and one fee of 500, and the phase does not end.
- 2 players: host and client both show the same phase, time left (within about a second) and fee total after every command. Run commands from the client as well as the host.
- 2 players: join a second client mid-Boarding, and again after a fee: the newcomer shows the right phase, time and fees.
- With lag (`NetEmulation PktLag=200` or the PIE lag setting): time left drifts by about the ping and never shows below 0:00 before OVERTIME; phase and fees still match once packets arrive.
- Break it: `MissionStart` mid-phase from both players at once; `MissionJump` back to Boarding after its fee (timer restarts, no second fee); `MissionNext` after Complete (refused with a message); `MissionJump Foo` and `MissionJump TicketCheck` on a Cargo run (refused with a message); mash `MissionNext` and `MissionExpire` from both players in the same second; host quits mid-mission (clients must not crash); `MissionHUD` hides the line.

**Smallest version worth playtesting:** stages 1-5 on a cargo run with 2 players: timed loading, a 4-item
checklist with one seeded consequence, launch, one event, timed unload, refuel with the hose. If the hose and the
skipped-check payoff are funny, the phase structure works.

## Open questions for Jake

Answered on 15 Dec 2026 and folded in above: return trip (cut to payout), soft timers (fees), stowaway ticket offer,
anyone can be jettisoned (rescue bonus, tug fallback), side gigs from the start, side gig reward kinds, catching a
saboteur mid-mission, hidden stowaway odds, a personal wallet for cosmetics, and jettisoning crewmates on purpose.
Revised by Jake on 19 Dec 2026: side gigs (smugglers, Saboteur, Foil), pranks (rough-housing, no catching), death and
spectating; the hotline, the old reward kinds and "the crew wins or loses together" are dropped.

**Open (19 Dec 2026), defaults already written into the specs:**
1. **Can passengers die?** Default: only from the bomb, the loose Gnasher, the gun and being outside with no hood;
   jettisoning and the blowout stay non-lethal for them (hood, ring, tug).
2. **Who counts for the Saboteur?** Default: everyone on the mission, crew and NPCs, so the jackpot needs a disaster
   on passenger runs. Alternative: crew only, with NPCs as a small per-death extra.
3. **Should unsuited crew blown out by the blowout die if nobody reels them in?** Default: yes (economy hood, 30 s of
   air), so the life ring becomes a real race; the tug still comes for passengers and for suited spacewalkers.
4. **All crew dead ends the mission** (towed home, TOTAL LOSS). Default: yes; solo death ends the run too.
