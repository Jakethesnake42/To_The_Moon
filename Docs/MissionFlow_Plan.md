# Mission Flow Plan

**Status: DRAFT, updated with Jake's answers (15 Dec 2026).** Built from Jake's mission-phase notes and his answers
to the first round of open questions (return trip, timers, stowaways, rescues, side gigs, catching saboteurs). Nothing
here is built yet. Anything under Open questions is still waiting on Jake. Numbers are left to economy-designer; physics tuning to
physics-netcode. Read with `Docs/Vision.md` (Core loop, Crew roles, NPC passengers, Random events).

**Update (18 Dec 2026, Jake): every mission starts on Earth.** The crew boards at Gibby Field (a sunny, low-poly Earth
airfield with trees in the distance), the pilot taxis to the runway and takes off, and the ship climbs into space with no
loading screen. At a space station the main terminal is a retro-future glass dome. Phases 1-3 and 7 below are updated;
the full specs are `Docs/EarthLaunch_Plan.md` (stages E1-E6) and `Docs/DomeTerminal_Plan.md` (stages T1-T4).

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
- **Personal wallet:** each player has their own wallet of Gibby Bucks, filled by side gigs and hotline bonuses,
  drained by hotline fines, and spent only on personal cosmetics. It is separate from the team bank.
- **Side gigs:** rewards can be cosmetics, personal cash (personal wallet) or ship upgrades (or upgrade parts and discounts). Cash and
  upgrade rewards must stay small enough that the team payout still matters and nobody farms gigs over the job.
  Team cost is small and capped (section 11).
- **Catches:** a small catcher bonus and a small personal fine for the caught player; a small cost for a false
  report (section 11).
- **Unlocks tied to this plan:** better tools that tame one phase each (a longer, lighter hose; a ticket scanner
  instead of a punch; a fixed airlock interlock; auto-belts; a motorised galley cart). Each removes one kind of chaos,
  never all of it.

## 11. Side gigs and pranks (sabotage without breaking co-op)

Jake wants sabotage and hidden personal missions. The rule that makes it work: **the crew wins or loses
together.** Nothing secret can make the mission fail, lose a passenger for good, or wreck the ship. Secrets add
chaos and personal bragging rights, not a traitor.

### The model: Gibby's Employee Incentive Program

- At the start of the mission (in the crew locker before boarding opens), each player may get **one secret side
  gig**, shown only to them on a slip of paper (and a reminder on their wrist card). Jake said "side gigs can come at
  the start": read here as "handed out at the start of each mission, and available from the very first mission".
  Sources, in tone:
  - **Gibby's Employee Incentive Program** (HQ): corporate stunts like "upsell 3 Gibby plushies" or "be in the
    pilot seat for the landing photo".
  - **Shady clients** (a note slipped under the locker door): "deliver this small parcel, don't let anyone open it".
- Completing a side gig earns a **reward of one of three kinds** (Jake's call), shown on the slip:
  - **Cosmetic:** a specific cosmetic item.
  - **Personal cash:** Gibby Bucks paid into that player's **personal wallet** (Jake's call). The personal wallet
    only buys personal cosmetics; it never touches the team bank or ship upgrades. Hotline fines and catcher
    bonuses also move through personal wallets.
  - **Ship upgrade:** an upgrade part or a discount on an upgrade, which helps the whole crew.
  Cash and upgrade rewards stay small enough that the team payout is still the big number and nobody farms gigs over
  the job (economy-designer). A gig does **not** change the team payout except by its small, capped cost.
- Some gigs cost the team a little (fuel, a small fee, a moment of chaos). Some are neutral or even helpful. A
  player shouldn't be able to tell from the chaos alone whether it was a gig, a prank or just physics.
- **Pranks:** each player gets a small number of prank charges per mission (a "mischief kit" in their locker).
  Pranks make chaos, never failure.
- **Catching a saboteur mid-mission (Jake's call):** see "Report to Gibby" below. Catches are quick and never take
  anyone out of play.
- **The reveal:** after the payout, the results screen reveals every gig and prank, including the ones that were
  caught ("Zib secretly smuggled a crate of space eels. Cost to the team: a small cleaning fee. Zib earned: a pair of
  eel slippers."), and hands out awards: Employee of the Flight, Most Suspicious, Butterfingers, Best Hustle, Eagle
  Eye (most correct catches).
- **Guess the gig (Could):** for gigs nobody caught, each player can guess one crewmate's gig from three options
  before the reveal. A right guess earns a small personal bonus. It does not void the gig (only a mid-mission catch
  does). It's a second chance for the quiet player who never saw anything.
- **On from the start:** a host setting in the lobby: Side gigs Off / On / On with pranks. Default **On** (gigs, no
  pranks) from the first mission. Groups who want the plain job can switch them off. "On with pranks" is the host's
  choice.

### Report to Gibby (catching a crewmate mid-mission)

Every crew member has a **Gibby Hotline**: a button on the wrist card (and a red phone on the cabin wall that does
the same thing, louder). Reporting is fast, then everybody gets back to work.

**What counts as a catch**
- **Caught in the act:** you have line of sight to a crewmate, within a short range (a few metres), while they do a
  gig action or set a prank (planting the whoopee cushion, swapping labels, holding the throttle on Joyride). The
  server marks that player as "catchable" for a short window (a few seconds) after the action.
- **Caught with evidence:** you find a gig's physical evidence and use the hotline while holding or looking at it
  (the squawking parcel, a smuggled souvenir, the butter pat). Evidence points to its owner on the server.

**How a report plays**
1. Press the hotline while looking at the crewmate (or holding the evidence). A short "Ring ring... Gibby here!"
   and a pick-from-the-crew card if more than one crewmate is in view.
2. The server checks: was that player catchable, or is that their evidence?
3. **Correct catch:** a cheery PA announcement ("Attention passengers: crew member Zib has been selected for
   additional training!"). The caught player's gig is voided: they lose that gig's reward and pay a small personal
   fine. The catcher gets a small bonus. The caught player wears a "Trainee" hat for a minute or two (cosmetic, a
   little bit blocks their view at most). They keep working; no jail, no time-out. Any unused prank charges stay; a
   caught gig can't be restarted.
4. **False report:** Gibby sighs over the PA ("Thank you for your vigilance!"). The reporter pays a small personal
   fine and the hotline goes quiet for a while (a cooldown), so nobody spams it.

**Limits that keep it co-op**
- Reports cost no team money and never stop the mission. Only personal rewards and fines move.
- Hotline is disabled during launch, landing and two-person emergencies, same as pranks.
- A player can be caught at most once per mission (their gig is voided after the first catch).
- Helpful gigs (Plushie Quota, Secret Shopper) can be caught too, which is a funny moment, not a fight.

**2 vs 4 players**
- **2 players:** with one crewmate there is no doubt who did it, so catches are about timing: catching them in the
  act, or finding the evidence. Gigs come on some missions only, so the other player might not have one, and a
  false report costs you. Hotline cooldown is longer so it doesn't turn into a staring contest.
- **3-4 players:** catches work as above, the pick-from-the-crew card matters, and you can be wrong about who. A
  crewmate who isn't looking is the best cover. Eagle Eye becomes a real award.

### Example side gigs

| Gig | From | What you secretly do | Team cost |
| --- | --- | --- | --- |
| The Package | Shady client | Smuggle a small squawking parcel aboard and deliver it at arrival unopened | Squawks lower nearby moods |
| Plushie Quota | Gibby HQ | Sell 3 duty-free Gibby plushies | None (helpful) |
| Landing Photo | Gibby HQ | Be in the pilot seat at touchdown | None, unless you fight the pilot for it |
| Souvenir Hunter | Shady client | Bring back an attraction prop (a mini-golf flag, a bounce-house ball) | Small fine if a guard sees you |
| Joyride | Self (a dare) | Hold the throttle at full for 10 seconds during cruise | A little extra fuel |
| Stowaway's Friend | The stowaway | Keep a found stowaway hidden until arrival | The team loses the fare or bounty |
| Human Cannonball | Self (a dare) | Get yourself blown out of the airlock once | A crew tow fee |
| Mascot Duty | Gibby HQ | Wear the Gibby mascot head through the whole round-up | You can't see well |
| Secret Shopper | Gibby HQ | Make sure one named passenger arrives Delighted | None (helpful) |
| Coffee Christening | Self (a dare) | Get a crewmate splashed with coffee | Mess to clean |

### Example pranks (the mischief kit)

| Prank | What it does | Fix |
| --- | --- | --- |
| Whoopee cushion | Placed on a seat; loud noise, the sitter jolts (small bump to whatever they hold) | Remove it |
| Butter on the floor | A slippery patch in one spot | Mop or walk round |
| Label swap | Swap the labels on two crates or two meal trays | Read carefully, swap back |
| Strap slacker | Loosen one tie-down by one notch: the crate wobbles, it doesn't fall | Re-tighten |
| Tool hide | Stash the wrench or welder in an overhead bin | Find it |
| Switch flip | Flip one non-critical cockpit toggle; a warning lamp buzzes | Flip it back |
| Prank announcement | A silly fake intercom message; passengers giggle or mildly worry | None needed |
| Locked out | Close the airlock inner door on an EVA crewmate for up to 10 seconds | Auto-opens after 10 s |

### Anti-grief rules

1. **Shared outcome.** No gig or prank can fail the mission, lose a passenger or crew member for good, or destroy
   the ship. The tow pickup and soft timers still apply.
2. **Hard limits on what pranks touch.** Pranks never touch: the launch key and throttle, the Express
   Disembarkation lever, airlock outer doors, fuel valves and the pump, seat belts of passengers, or landing
   controls. Pranks are blocked during launch, landing and while a two-person emergency is active.
3. **One-action fixes.** Every prank can be undone by any crew member in one action (or times out).
4. **Caps.** One side gig per player per mission. A small number of prank charges (economy-designer and playtest
   decide, start at 2). The total team cost of all gigs in a mission is capped to a small share of the payout.
5. **No targeting the same player twice in a row.** Pranks that target a person (whoopee cushion, locked out)
   rotate victims.
6. **Everything is revealed.** Nothing stays secret after the results screen, so trust resets every mission.
7. **Host control.** The host can switch gigs and pranks off at any time, including mid-mission (gigs in progress
   are voided with no cost).

### 1, 2 and 4 players

- **Solo:** no secrecy. Side gigs become optional bonus objectives shown openly; pranks are off.
- **2 players:** you always know who pranked you, so the fun is catching them in the act, not the mystery. Each
  player gets a gig on some missions only (not every mission), so "they're acting weird" isn't proof. Gigs lean
  helpful or neutral; 1 prank charge each. Guess-the-gig is skipped (too easy); go straight to the reveal and awards.
- **3-4 players:** everyone gets a gig most missions, 2 prank charges each, the hotline and guess-the-gig are on. The
  "who did that?" chatter is the point.
- **Join late:** gets a gig at the next phase start if any are left that fit. **Drop:** the gig is voided, no cost.

### Authority

Server assigns gigs and replicates each gig only to its owner (owner-only replication). Server tracks progress,
validates pranks against the rules above, applies costs, and multicasts the reveal at payout. Clients never know
another player's gig until the reveal. For catches, the server keeps the "catchable" window per player and the
evidence-to-owner link, does the line-of-sight and range check itself when a report comes in, and multicasts only
the PA announcement and the hat; the voided gig's details stay secret until the reveal.

**Scope:** Should overall (milestone 5). Smallest testable version: 3 gigs (one of each reward kind), 2 pranks, the
hotline with in-the-act catches, the reveal screen, the lobby toggle. Should: evidence catches. Could:
guess-the-gig.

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
- **Side gigs:** private paper slip in the locker and a wrist card readable only by its owner (gig, reward kind,
  progress); prank kit charges and the Gibby Hotline button on the wrist card; a red hotline phone on the cabin wall;
  pick-from-the-crew card when reporting; the "Trainee" hat.
- **Stowaway ticket offer:** walk-up fare ticket book; a short "thinking" beat on the stowaway, then a yes (wallet
  out) or no (arms folded).
- **Results screen:** pay breakdown, timer fees, rescue bonuses vs tug fees, funny stats, catches, the reveal and
  awards, guess-the-gig picker.
- **Lobby:** side gigs Off / On / On with pranks (default On).

## Content needed

art-director writes the briefs; pipeline-artist builds.
- **Models:** departure flip-board, luggage scale, hand truck, galley cart, coffee pot, cups, meal trays, pillows,
  blankets, sick bags, slide projector and reels, duty-free items (Gibby plushie, Moon rock paperweight), boarding
  passes (several fake variants), ticket punch, manifest clipboard, station check buttons, airlock with wheel door
  and guarded lever, bubble helmet and float ring (for ejected people), Gopher Recovery Tug (distant silhouette),
  life ring and rope, net gun, tether reel, patch plate, welder, extinguisher, fuel pump with reel, hose, nozzle,
  fuel port, service ladder, dock crane and pallets, tour flag, megaphone, tally clicker, crew lockers, mischief kit
  props (whoopee cushion, butter pat), Gibby mascot head, walk-up fare ticket book, Gibby Hotline wall phone,
  "Trainee" hat.
- **VFX:** coffee blobs in zero-g, decompression wind lines, airlock *fwoomp* puff, fuel spray and puddles,
  extinguisher foam, welding sparks, asteroid dust.
- **Sounds:** flip-board clatter, ticket punch, check-button clunk, decompression cork-pop and wind, Gibby's
  "Thank you for flying with us!", tug horn, pump thrum, hose slap, nozzle clunk, overflow gush, recall horn,
  departure jingle, whoopee cushion, hotline ring, "additional training" PA sting.
- **Animations:** stowaway flee and struggle, stowaway thinking then paying or refusing, ejected person waving and
  spinning, passenger hand-over-ticket, passenger follow-the-flag.
- **Text:** checklist items, fake ticket gags, side gig slips, reveal lines, award names, Gibby announcements, catch
  and false-report PA lines.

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
17. **Side gigs.** Owner-only gig assignment at mission start, 3 gigs (one cosmetic, one cash, one upgrade reward),
    progress tracking, rewards, capped team cost, lobby toggle (default On). Test: 3 players, each sees only their
    own slip. [gameplay-coder; economy-designer for reward sizes and cost cap]
    **Build spec for stages 17-20: `Docs/SideGigs_Plan.md`** (gig data table, three starter gigs, the Crew Notice
    Board switch, team cost cap, profile save, two starter pranks, hotline witnesses and catch windows, reveal and awards).
18. **Pranks.** Mischief kit with 2 pranks (whoopee cushion, label swap), server validation of the anti-grief rules.
    Test: try a prank during launch (blocked) and in cruise (works). [gameplay-coder]
19. **Gibby Hotline (catch mid-mission).** Wrist-card button and wall phone, server catchable window with
    line-of-sight and range check, voided gig, fine and catcher bonus, false-report fine and cooldown, PA line,
    "Trainee" hat. Then evidence catches (the squawking parcel). Test: 3 players; one sets a prank in view of
    another (correct catch), then a report on an innocent player (false report); confirm the caught gig stays secret
    to the others until the reveal. [gameplay-coder; pipeline-artist for phone and hat; economy-designer for fines
    and bonus]
20. **Reveal and awards screen** (with catches), then guess-the-gig. [gameplay-coder; pipeline-artist for award art]
21. **Polish extras:** duty-free, slide show, net gun, hose whip and kinks. Each tested alone.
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

None open right now.
