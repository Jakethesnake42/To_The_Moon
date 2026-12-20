# Mixed Runs Plan (milestone 5, stage 14: cargo and passengers on one flight)

**Status (19 Dec 2026): build spec refreshed against the ship and code as built; 14a code built (DebugGame), its level
kit, `DA_Mission_Mixed` and 2-player test are next (editor-operator); 14b-14d not started.** Owner:
game-designer. Build spec for stage 14 of `Docs/MissionFlow_Plan.md` ("Mixed run template"). First written 17 Dec 2026,
before the ship layout pass, the cabin refit, F7 docking, EVA and passenger stages 7-13; this version replaces it.
Money numbers belong to economy-designer (`Docs/Economy.md` "Balance pass and mixed runs", `Data/Milestone5_Mixed.csv`);
this plan says what the numbers must feel like. Design calls are marked **[Claude, 17 Dec 2026]** (kept from the first
version) or **[Claude, 19 Dec 2026]** (this refresh), made while Jake was away; change any. Jake's own calls are marked
with his name.

Read with: `Docs/Vision.md` (Mission types: "both at once, usually the best-paying and the most chaotic (a passenger's
oversized luggage, a VIP travelling with their freight)"; the pitch: "a passenger wanders into the airlock"),
`Docs/MissionFlow_Plan.md` (8a, 8b, stage 14), `Docs/ShipLayout_Plan.md` (sections 1, 5, 8, 18 and 19),
`Docs/PassengerExtras_Plan.md` (section 3 "On a mixed run", sections 5 and 6), `Docs/PassengerRuns_Plan.md` (stages 7 and
12), `Docs/ArrivalUnload_Plan.md`, `Docs/RefuelPayout_Plan.md`, `Docs/EVA_Plan.md`, `Docs/ShipFlightDamage_Plan.md` (F7
docking), `Docs/RewardLoop_Plan.md` (R1, the Hangar), `Docs/Mechanics.md`.

## What already exists (19 Dec 2026)

Checked in the code (`Source/ToTheMoon/Mission/MissionTypes.h`, `MissionTemplate.h/.cpp`, every `EMissionRunType::`
site), in `Docs/Mechanics.md` and in the two test levels.

**Built and working on a `Mixed` run today:**
- `EMissionRunType::Mixed` and `MissionStart Mixed` (debug, not in Shipping).
- The built-in phase list `MakeDefaultPhases(Mixed)`: Boarding 180 s / 250, Pre-flight 90 s / 150, Launch, Boarding-pass
  Check (60 s auto), Cruise (45 s auto), In-flight Events (30 s auto, the blowout window), Arrival (F7 docking), **Cargo
  Unload (240 s / 250), then Shore Leave (300 s / 200), in sequence**, Refuel (120 s / 100), Payout. 11 phases.
- The cargo manifest carries crates and bags on Mixed runs (`CargoManifestComponent.cpp`: crates unless Passenger, bags
  unless Cargo).
- Passengers spawn, board, sit and belt on Mixed runs; SEAT BELTS joins the checklist (`APassengerSeat` reports it on
  every run but Cargo); moods and wants run.
- The ticket check runs 60 s on Mixed runs; the stowaway count is 0 on Mixed runs (`UTicketCheckComponent`, no template
  asset). The blowout rolls on Mixed runs (`BlowoutChance` 0.5).
- Shore leave runs on Mixed runs after Cargo Unload; the pump opens when Shore Leave starts; the launch key departs from
  Shore Leave and Refuel; the tug fetches anyone ashore.
- The crate knock (stage 13): a cargo item at 300 cm/s or more knocks a standing passenger down (-10, tumble), any phase.
  Tested in stage 13 (757 cm/s).
- The stage 9 lever vents the whole hold with a burst: loose crates and bags go out and are billed (lost overboard).
- The F7 berth refusal has its own Mixed PA line and returns crates, bags and passengers with their usual fines.
- Payout builds one statement from the frozen delivery receipt and the passenger manifest, with the template's
  `ContractPayMultiplier` on both; best possible net = all delivery pay + all fares at Fine, x the multiplier, minus a
  full fill. The R1 company record counts a Mixed run as a passenger run.
- Economy: the mixed numbers are set (`Data/Milestone5_Mixed.csv`) and `Tools/EconomySim/mixed_sim.py` passes every M
  rule with 1, 2 and 4 players, modelling the turnaround in parallel.

**Not built:**
- **No level holds both halves.** `Lvl_CargoRun` has the four crates, the six tie-downs, the hold's manifest volume and
  the CARGO STRAPS button, but no seats, gate, bags, rack, belt sign or SEAT BELTS button. `Lvl_PassengerRun` has all the
  passenger kit, the cart and CART CLAMP, the DELIVERIES pad and SIGN button, but its crates, tie-downs, hold volume and
  STRAPS button were removed in stage 7d (`Tools/Tests/passengers/px_build_level.py`). A Mixed run is half empty in
  either (`Docs/Gotchas.md`).
- **No `DA_Mission_Mixed`.** The only template asset is `DA_Mission_Passenger` (the game mode's `MissionTemplates` lists
  only it), so a Mixed run plays on the code defaults: boarding 180 s (CSV: 220), pay x1.0 (CSV: 0.85), Cruise 45 s (the
  passenger template has 120), the class-default roster.
- The Turnaround (both halves at once), the passenger with freight, oversize luggage, the solo mixed contract.
- A way to start a Mixed run in a Shipping build (no contract board yet; `MissionStart` is compiled out).

## Where the code and the docs disagree (19 Dec 2026)

1. The task notes call the run type `EMissionKind::Mixed`; the code is `EMissionRunType::Mixed` (`MissionTypes.h`).
2. "The template `DA_Mission_*` assets exist": only `DA_Mission_Passenger` exists. `Docs/Economy.md` (around line 1387)
   speaks of `DA_Mission_Cargo` too; it was never made. Cargo and Mixed runs use `MakeDefaultPhases` and class defaults.
3. `Docs/Mechanics.md` "Mission director", placeholder numbers line: says Boarding fee 500, Cargo Unload fee 750, Shore
   Leave fee 500. The code defaults are 250, 250 and 200 (`MissionTemplate.cpp`, the CSVs). For reviewer-qa.
4. The 17 Dec plan's cargo net, net bulge and "4 m hold" are gone: bulkhead A and the inner wheel door separate the cabin
   from the full 11.85 m hold (`Docs/ShipLayout_Plan.md` section 8, "Mixed runs" row). This version drops them.
5. The 17 Dec plan put `OwnedCrateId` on the passenger manifest entry. The built bag link is on the roster
   (`FPassengerRosterEntry::BagId`, read by `UPassengerManifestComponent::CheckOwnBags`);
   `UCargoItemComponent::OwnerPassengerId` is a label helper for bags only. This version mirrors the bag link
   (`FreightId`, below).
6. `ATieDownPoint` reports CARGO STRAPS on every run type (no run-type gate, unlike `APassengerSeat`). Harmless while
   tie-downs only exist in `Lvl_CargoRun`; it matters once 14a puts them in the passenger level.
7. `Data/Milestone5_Mixed.csv`, row `Mixed.BoardingSeconds`, says bags go to "the cabin rack". The rack moved to the hold
   (`Docs/ShipLayout_Plan.md` section 18), a shorter walk. Economy to re-check 220 s (below).
8. `Docs/Gotchas.md` says a level never has both crates and passengers. True today; 14a changes it (editor-operator
   updates that line).
9. Found while building 14a: "the checks: the union ... This already works once both kits are in one level" was not
   true. `ATieDownPoint` counted every manifest entry aboard, bags included, so on a mixed run CARGO STRAPS stayed false
   until all four racked bags were strapped too (seven items, six tie-downs), and a loose bag could be billed "Load
   shifted" under STRAPS. Fixed in 14a (below). Items 6 and the "No `DA_Mission_Mixed`" numbers are fixed in code too.

## Goal and player fantasy

"Gibby sold the same flight twice." A mixed run is a passenger run with a full hold behind the inner door: the crew
boards tourists and straps crates in the same window, flies with both, and at the depot has to **split up**: some unload
under the dock clock while the others send the passengers ashore and round them up, and someone works the pump. Nobody
can do it all, so the crew decides who goes where and trusts each other.

The two halves leak into each other, which is the point:
- **A passenger travels with their freight.** They fret about their crate, walk back into the hold to look at it (the
  hold is the airlock), and arrive Furious if it arrives Damaged.
- **One passenger's luggage is cargo.** A tuba case, a grandfather clock or a canoe rides in the hold, strapped like a
  crate.
- **Crates and people share one door.** Passengers walk out through the hold while crates come down it. A crate that
  slides in a bank, or is thrown at the depot, knocks down whoever is standing in the hold.

## The ship on a mixed run (as built)

The ship is the 28 m shell from the layout pass and the cabin refit [Jake, 17 and 18 Dec 2026]: one rear door that is
the cargo door and the airlock's outer hatch, the hold is the airlock, bulkhead A with the inner wheel door, the cabin,
bulkhead B and the cockpit. Nose to tail, what a mixed run uses:

| Room | Mixed run use |
| --- | --- |
| Cockpit (pilot, copilot, two jump seats) | Flying, the seat belt sign switch (the pilot's tool to keep the fretter seated), the launch key and depart |
| Cabin, service bay (bay 1,900) | Gibby Fizz, toilet cubicle (empty: Mixed runs carry no stowaway), repair kit, purser's hooks with the ticket punch |
| Cabin, seats (rows 1-3, 150 cm pitch, 86 cm aisle) | Four passengers in 1A, 1B, 2A, 2B; row 3 empty (a free seat for a led-back fretter) |
| Cabin, work corner (bay 1,300) | EVA station, docking station, CYCLE twin; the fretter walks past it to the inner door |
| Bulkhead A, inner wheel door (110 cm) | The only way between cabin and hold. Sealed = a wall (passengers knock and wait) |
| Hold = airlock (11.85 m) | Three crates on the six tie-downs, the bags on the LUGGAGE rack (starboard, forward end), the cart, the lever on bulkhead A, the CYCLE panel by the door, the oversize item (14d) |
| Rear door (180 x 230) | Crates out, passengers out and back, the spacewalker out |

**No cargo net [Claude, 19 Dec 2026]** (it was the 17 Dec plan's answer to a cabin that took the front of the hold).
Bulkhead A does the net's job: crates can't reach the cabin. The net bulge gag goes. Its replacement is better: the
passengers have to walk *into* the cargo room to get anywhere, and the fretter goes there on purpose.

**Capacity [Claude, 19 Dec 2026]:** a mixed contract carries **4 passengers (with 4 bags) and 3 crates: Small, Fragile
and Heavy** (one quick, one careful, one co-lift; the set `mixed_sim.py` prices). The hold is full length again, so a
fourth crate would fit; economy-designer recommends keeping 3 for the first playable (a fourth crate lifts a clean mixed
run to 26% above cargo per minute). If a fourth crate comes back later, it comes as economy's package: Standard crate
added, Combo rate 0.85 to 0.77, boarding 240 s. With the oversize item (14d) the hold carries four strapped items on six
tie-downs.

## The level: no `Lvl_Shuttle` for now [Claude, 19 Dec 2026]

The 17 Dec plan merged the two test levels into a new `Lvl_Shuttle`. Since then the layout pass rebuilt **both** levels
on the same shell (built once in `Lvl_CargoRun`, copied by outliner folders), and the depot (berth, lounge, post, pump,
DELIVERIES pad, SIGN button, dock station) is in both. So a merge is no longer a big job, and a new level is not needed:

- **The mixed run plays in `Lvl_PassengerRun`.** It already has everything but the cargo kit. 14a copies the cargo kit
  back in from `Lvl_CargoRun` (same world spots: the six tie-downs at x ±80, y -650 / -950 / -1,250, the hold's manifest
  `HoldVolume`, `PF_Check_Straps` at (-199, -950)), plus three crates (C-01 Small, C-03 Fragile, C-04 Heavy; ids keep
  their numbers) on the home dock out of the passengers' walking line from the gate to the rear door.
- **`Lvl_PassengerRun` becomes the "full ship" level** for passenger and mixed runs. Two small code gates keep a
  passenger run in it exactly as today:
  - **Crates sit out of runs that don't carry cargo.** At `MissionStart` the manifest reset puts any manifest item the
    run does not carry (crates on a Passenger run, bags on a Cargo run) with the ground crew: hidden, no collision, as
    `SetRemovedByGroundCrew` does for delivered crates. Today those items are only skipped, so they would sit on the dock
    as loose, unlisted junk.
  - **CARGO STRAPS is listed only on runs that carry cargo** (`ATieDownPoint::GetPreflightTruth` returns false on a
    Passenger run, as `APassengerSeat` does on a Cargo run).
- **`Lvl_CargoRun` stays the cargo level** and the cargo regression level, untouched (it has no seats, so it can never
  list SEAT BELTS or spawn passengers).
- **Auto-start** still picks Passenger in `Lvl_PassengerRun` (it has spawn points). A mixed run starts with `MissionStart
  Mixed`; the host's CONTINUE then repeats Mixed. For a mixed playtest in a packaged build, editor-operator sets the game
  mode's `AutoStartRunType` to Mixed with `bAutoStartRunTypeFromLevel` off (both exist).
- **One level for everything, later.** When the contract board exists (`Docs/RewardLoop_Plan.md` section 2, the
  Hangar), the run type comes from the board, and cargo runs can move into the full ship level too (it would only need
  the bags held out, which the first gate already does). Renaming the level to `Lvl_Shuttle` is left to then. Not part of
  stage 14.

Why not a third level: a third copy of the ship means every later ship change is made three times. Why not
`Lvl_CargoRun`: it lacks a dozen passenger actors (seats, gate queue, departure board, bag drop and bags, rack, belt sign,
switch, SEAT BELTS button, cockpit and dawdle points), the passenger level lacks four kinds.

## What a mixed run is

| # | Phase | Mixed run | Numbers (`Data/Milestone5_Mixed.csv` and the three older CSVs) |
| --- | --- | --- | --- |
| 1 | Boarding | Crates from the dock **and** passengers and bags from the gate, one window | 220 s / 250 (x1.25 solo) |
| 2 | Pre-flight checks | The union: DOOR, STRAPS, CART, GYRO, HOSE, SEAT BELTS (six) | 90 s / 150 |
| 3 | Launch | As both | - |
| 4 | Boarding-pass Check | Tickets as a passenger run; no stowaway on mixed runs | 60 s auto |
| 5 | Cruise | Wants and moods, loose cargo, the fretter | 120 s auto, as the passenger template (90 s at least with a field) |
| 6 | In-flight Events | The blowout rolls (half the runs); skipped checks fire | 30 s auto |
| 7 | Arrival | F7 docking: approach, turnaround, back-in from the docking station | - |
| 8 | **Turnaround** (the Cargo Unload phase, shore leave running inside it) | Unload **and** shore leave at once, each on its own clock; the pump is open | dock clock 240 s / 250; shore clock 300 s / 200 |
| 9 | Refuel | What is left of the refuel | 120 s / 100 |
| 10 | Payout | One statement, both halves, Combo Saver x0.85 | - |

10 phases (the default list loses Shore Leave once 14b is built).

## The Turnaround (Must)

**Unload and shore leave run at the same time [Claude, 17 Dec 2026; kept].** Running them one after the other makes the
crew stand around (the passengers wait for the unload, or the crates wait for the round-up), and the split is the fun.
`mixed_sim.py` already prices it this way.

**Rules [Claude, 19 Dec 2026, refining 17 Dec]:**
1. **Start.** When docking ends (the latch timeline moves to the phase after Arrival, as today). Both clocks start
   together: the **dock clock** (240 s, the unload slot) and the **shore clock** (300 s, the shore leave soft timer). The
   solo x1.25 applies to both, read once at the start. Shore leave starts exactly as stage 13 does today: belt sign off,
   PA welcome, one unbelted passenger sent out every 1.5 s, free time when the first one steps off the ship. The pump
   opens.
2. **The dock clock.** As built: the receipt opens, crates on the DELIVERIES pad count, Late = not on the pad when the
   dock clock ran out, one fee of 250 when it runs out unsigned.
3. **Signing.** SIGN FOR DELIVERY (1 s, or 3 s with the buzzer) freezes the receipt at once, as today (Late, Damaged,
   Quick turnaround read then), and **stops the dock clock: no dock fee after a signature**. On a mixed run signing does
   not end the phase while shore leave is still going. The depot crew takes the delivered crates away at the signature
   (Should; today they go on entering Refuel), so the berth is clear for the round-up.
4. **The shore clock.** As built for stage 13, but owned by shore leave instead of the director: when it runs out, one
   fee of 200 ("Shore leave ran over", category Late Fees) and the Late back hit (-10) to each passenger ashore.
5. **The end.** The run moves to Refuel by itself when **both halves are done**: the receipt is frozen (signed) **and**
   shore leave is done ("All aboard!" after the horn, or no passenger to send ashore). Whichever comes second triggers it.
   The PA "All aboard!" plays as today; if the signature comes second, Gibby says "Freight signed, folks aboard. Refuel
   and go!" instead.
6. **Departing early.** The launch key's Depart works in the Turnaround too (1 s when ready, 3 s with the buzzer and the
   first reason). It jumps to Payout as a Shore Leave depart does: the receipt freezes as on any route (crates not on the
   pad are Undelivered and billed), passengers ashore are fetched by the tug (400 each, fare refunded), the refuel closes
   and bills what is short. Reasons in order: crew outside, passengers ashore, delivery not signed, tank, hose.
7. **Names.** On a mixed run the HUD, the mission line and the board say **Turnaround**, never "Cargo Unload".

**Recommended route for gameplay-coder [Claude, 17 Dec 2026; kept and detailed 19 Dec]:** no new `EMissionPhase` value
(code compares phase ordinals, `Docs/Gotchas.md`; the Hangar spec avoids a new value for the same reason). The mixed
template runs **`CargoUnload` as the Turnaround** and drops `ShoreLeave` from its phase list. Shore leave learns to run
"inside" it. Suggested pieces (the coder's call how):
- **A turnaround helper** on the server (in the director or a small game state component): `IsTurnaround()` = the run
  carries passengers, the phase is `CargoUnload` and the phase list has no `ShoreLeave`; and `RunHasShoreLeave()` = the
  list has `ShoreLeave` or the run is a turnaround run. It listens for "receipt frozen" and "shore leave done" and
  advances the director once both are true.
- **A director hook to stop a phase's soft timer** (no fee, no overtime) for rule 3.
- **Shore leave's own soft clock** (server time in `FShoreLeaveNetState`, replicated) for rule 4, with its length and
  fee on the mixed template (new fields; defaults from the CSV `Shore.ShoreLeaveSeconds` 300 and
  `Shore.ShoreLeaveLateFee` 200).
- **Audit every `EMissionPhase::ShoreLeave` site** so it also accepts the Turnaround: `ShoreLeaveComponent` (start, all
  aboard, timer, tug fee, `GetFirstPassengerAshoreName`), `RefuelComponent` (opens on Turnaround start, stays open into
  Refuel, depart from it), `LaunchKey` (depart prompt), `PassengerCharacter`, `PassengerManifestComponent`,
  `ShoreLeavePost` and the cabin repeater (they show "only on runs with a Shore Leave phase": use `RunHasShoreLeave()`),
  `ToTheMoonGameState`, `ToTheMoonHUD`.
- **Audit every `EMissionPhase::CargoUnload` site** for "signing ends the phase": `CargoDeliveryComponent` (the sign
  advance, the freeze), `DeliverySignButton`.
- Template: `DA_Mission_Mixed` lists Boarding, Pre-flight, Launch, TicketCheck, Cruise, InFlightEvents, Arrival,
  CargoUnload, Refuel, Payout. `MakeDefaultPhases(Mixed)` matches it.

## The mixed-run twists

### 1. The passenger with freight (Must)

**Who [Claude, 19 Dec 2026]:** Mr. Vandersnoot (P-02, seat 1B, the aft starboard seat, nearest the inner door) owns the
Fragile crate C-03. Its label: "PROPERTY OF MR. VANDERSNOOT. THIS SIDE UP. PLEASE." The link mirrors the bag link: the
roster entry gets **`FreightId`** (C-03), copied to his manifest entry; the crate's manifest entry shows his name like a
bag's owner. If he is left at the gate, C-03 is an ordinary crate.

**Boarding.** His crate's dents cost him mood like his bag's (-8 per dent, "Careful with that, it's mine!"). A crate
forfeited at the gate: -25 at lift-off ("My crate! It's still on the dock!"), the own-bag rule. Both reuse
`CheckOwnBags` for the freight item.

**In flight: the Check my crate want** (a new `EPassengerWant` value, `CheckCrate`, crate icon). It opens, from Launch to
Arrival, when:
- his crate gets a dent; or
- his crate is not strapped and has moved 30 cm or more since the last check (server, every 0.5 s, his crate only); or
- once per flight, a 50% roll at a random time in Cruise with the sign off ("Is my crate all right back there?"), strapped
  or not, so a careful crew still meets him.

At most one at a time; 30 s after it closes, the first two triggers can open it again. It replaces an open Drink or
Stretch want with no penalty; a Calm want (after a fall) comes first. Furious passengers roll no wants (as built).

**Answering it at his seat:** hold Use 1 s on him, "Reassure Vandersnoot" ("It's fine. It's strapped."). If the crate is
strapped and has no dents, the want is served (the normal +15, "Oh, good. Thank you."). If it is loose or dented he
doesn't believe you: "I'll see for myself!", and he goes at once.

**Ignored for 20 s with the sign off, he goes:** he unbuckles himself and walks aft through the inner door into the hold
and stands by his crate, wringing his hands (-1 mood per 5 s, at most -15 a trip). With the sign lit the 20 s pauses and
he presses the call button instead (the Stretch want's ding and lamp). **Getting him back:**
- strap the crate in front of him (if loose), then hold Use 1 s on him: "That's better." He walks back to his seat
  (refused while it is dented: "It's DENTED!");
- lead him by the hand or carry him (built; carrying costs -10 as always);
- the pilot lights the seat belt sign: anyone standing walks back to their seat (built);
- he sits in any free seat within 150 cm when let go (built), row 3 included.

**What the current ship does to him (all built rules, no new code) [Claude, 19 Dec 2026]:**
- **A sealed inner door** stops him: he waits 90 cm in front of it and knocks ("Hello? I just want to see my crate!"),
  -2 per 20 s (the stage 13 shut-door rule, reused for this walk).
- **The hold is the airlock.** While he is in the hold, CYCLE is refused ("UNSUITED PERSON IN THE HOLD"). The spacewalker
  in the hold, clipped on and ready, can't go out because Mr. Vandersnoot is hugging his crate. The reel minder can see him
  through the bulkhead window. Seal the inner door with him inside and he is trapped with the spacewalker until someone
  unseals it and leads him out.
- **The vented hold.** With the hold vented for an EVA the inner door is sealed, so he can only knock.
- **The stage 9 lever.** With the inner door sealed and him in the hold, the lever puts him out of the ship: a wrongful
  jettison, as built (fare refunded, 150 if rescued, 500 if towed, witnesses -15). Allowed, and expensive. Results gag
  line (Could): "Went to check on his crate. The crate is fine."
- **The blowout.** In the hold he is first in line to be pulled out (as built for anyone in the hold).
- **Loose crates.** His own unstrapped crate sliding in a bank can knock him down (the built crate knock: -10, tumble,
  "Ow! Watch the luggage!"; Could: "Ow! My own crate!").
- **Arrival.** The sign is forced on, so he stays seated through the back-in and never stands in front of the docking
  station. Open wants are dropped once docked (built).
- **Seats and toilet.** He uses the aisle from row 1 to the inner door, about 2 m, then the hold's centre line. The
  service bay (toilet, Gibby Fizz) is at the other end and plays no part. Row 3 is free on a mixed run, so there is always
  a seat to put him in.

**At the depot.** When the receipt freezes, his crate's outcome sets his mood: Delivered intact +10 ("Splendid!");
Damaged, Undelivered, Lost or Forfeited: mood set to 0 (Furious, "Look at it! LOOK at it!"), whatever it was. He can
still gain up to +20 at the lounge (the stage 13 cap), so sending him ashore lifts him to Upset at best. That is
intended: a small way back. **Should:** at the Turnaround start he stays by the DELIVERIES pad (outside its edge, off the
crate lane) until his crate is signed for ("I'll wait for my crate, thank you."), then goes to the lounge; he is not sent
out with the others until then.

**Money:** none new. His fare is a fare, his crate's pay is delivery pay. The swing is mood (economy rule: "a mood swing,
not a money trap").

### 2. Oversized luggage (Should)

One passenger checks an item too big for the rack. **Bev Kowalski (P-03) is the owner [Claude, 19 Dec 2026]**; the item
is rolled once at MissionStart from three (one per contract, logged; `Oversize <Tuba|Clock|Canoe>` forces it). All three
are placed on the bag drop in the level; the two not rolled are held by the ground crew (hidden), the same gate as 14a.

It is a crate in every rule (`bIsLuggage` off): it goes in the hold, is aboard by the hold volume, needs a tie-down,
dents, can be forfeited, lost overboard, unloaded and paid (economy: pay line 400 [economy, 19 Dec 2026; was 150],
forfeit 400, declared value 500). The LUGGAGE rack does not secure it (the rack only secures bags). It carries an
OVERSIZE tag. Its owner is a freight owner by the twist 1 rules (`FreightId`), so Kowalski frets about her tuba too
[Claude, 19 Dec 2026].

| Item | Size, mass (rough; physics-netcode tunes) | Why it is funny on this ship |
| --- | --- | --- |
| Tuba case | 1.2 x 0.7 x 0.6 m, 25 kg, one person | Round-bellied: it rolls when loose and wobbles when carried. Dent sound: a sad "parp" |
| Grandfather clock | 2.0 x 0.5 x 0.4 m, 70 kg, two-person lift | Top-heavy: stands upright, topples in the launch shove unless strapped. Dent sound: "bong" |
| Canoe | 3.0 x 0.8 x 0.4 m, 35 kg, two-person (one per end) | Long: it goes through the 180 cm rear door end-first only, and the two carriers have to turn it together in the hold. Strap it lying along the hold beside a tie-down |

**Delivery [Claude, 19 Dec 2026]:** it is unloaded to the DELIVERIES pad like any crate (no new code). **Could:** a
PICK-UP pallet by the lounge archway that is the only place it counts (a per-item zone rule). Economy's CSV wording
("paid when it reaches the pick-up pallet") reads "the pad" until then.

### 3. The split at the depot (Must)

Both clocks start together, so the crew splits. The depot as built (F7 berth, `Docs/PassengerExtras_Plan.md` section 3):
the DELIVERIES pad mid-deck straight aft of the rear door, the lounge archway to port 5.6 m from the door, the shore
leave post at (-140, -140), the pump in the port far corner. Crates go straight aft; passengers turn to port past the
collar; the fuel hose runs from the port corner to the starboard fuel port and never crosses the passengers' walk.

Everyone shares the rear door and the hold:
- Passengers walking out meet crew carrying crates down the hold. The built nudge steps an idle passenger aside; a
  walking one waits behind a crew member in the doorway. Doorways are single file.
- A thrown crate (300 cm/s or more) knocks a standing passenger down (built).
- Belted passengers don't leave. Someone has to unbuckle four passengers (1 s each) while someone else unlatches and
  opens the door and unstraps crates.

Natural splits (economy's sim of the built stage 13):
- **2 players:** one unloads, one unbuckles and sends the passengers, then works the pump and helps carry the Heavy
  crate; both round up after the horn. The split pair finishes in about 198 s against 214 s for a pair that stays
  together, at the same money.
- **3 players:** two unload, one runs shore leave and then the pump (or the pair takes the pump at full flow).
- **4 players:** two unload, one rounds up, one refuels: about 150 s against 186 s together.
- **1 player:** see Co-op.

**The split pays in time, not in money [Claude, 19 Dec 2026].** The 17 Dec money target "a pair that splits nets more
than one that doesn't" is dropped: economy showed money can't force it without hurting both plans. It is replaced by
economy's rule M13 (splitting gives 3-4 players the shortest turnaround at no money cost). Time is money in milestone 5
(more runs per session).

**Showing both halves [Claude, 19 Dec 2026]:**
- **Must:** the HUD's Next step line gives this player both halves: "Turnaround: 2 crates to the DELIVERIES pad, then
  SIGN (1:42)" and "Shore leave: unbuckle 2 passengers | free time 0:41 | 2 ashore", plus "The pump is open". The mission
  line: `Mixed run | Phase 8/10: Turnaround | dock 1:42 | shore 3:12`.
- **Should:** the shore leave post gets a third line on mixed runs, `CARGO 2/3`, then `SIGNED` (text first; a flip-digit
  card row later). The post is the one place at the door the crew already watches.
- **Could:** a separate Turnaround flip board (the 17 Dec plan's board). Not needed while the post shows all three.

## Boarding and checks

- **One window, 220 s** (economy's number for the 26 m ship), late fee 250 once. The solo x1.25 applies.
- **Checks: the union, six buttons:** DOOR LATCH, CARGO STRAPS, CART CLAMP, GYRO, HOSE and SEAT BELTS. Each keeps its
  consequence, once. The oversize item counts for CARGO STRAPS. By the book needs all six. This already works once both
  kits are in one level.
- **Ready:** the READY button as built (crates aboard by the hold volume, the crate count in its prompt); passengers and
  bags as built. Nothing new.

## Cruise and events

Nothing new except the fretter. Every built event now has both kinds of victim: the blowout and the lever empty a hold
that has crates *and* the people who wandered in; a pop with the inner door open reaches the cabin; felt motion slides
loose crates toward whoever is standing in the hold. Cruise is 120 s, as the passenger template.

## Payout

- **One statement** (built): the crate table and the passenger manifest, fees grouped by category. Pay x0.85 on both
  (the Combo Saver). Gibby's stamp against best possible net = (all delivery pay + all fares at Fine) x 0.85 - one full
  fill.
- **New on the statement:** the header reads `MIXED · GIBBY'S COMBO SAVER x0.85` (Should); the fretter's row notes the
  crate ("Saw his crate. Furious." or "Crate arrived intact."); the oversize pay line "Oversize luggage: tuba case" (14d);
  the shore clock's fee "Shore leave ran over".
- **What the money must feel like** (checked by economy, M rules):
  1. Mixed pays best per minute: the best net is about 1.6x a single run's, and the best pay per minute of the three.
  2. A sloppy but complete mixed crew still makes money (losses in under a third of runs).
  3. The crate owner is a mood swing, not a money trap: his Furious is the normal Furious fare, no extra fee.
  4. Fees never scale with crew size; the solo x1.25 on timers applies.
  5. No shortcut pays (skipping checks, leaving the Heavy, leaving a passenger, throwing everything).

## Co-op: 1, 2, 3 and 4 players

- **1 player.** Possible, frantic, never optimal. **Should (14b): the solo contract** (economy's numbers): when exactly
  one player is connected at MissionStart on a Mixed run, the roster is cut to 2 passengers (the template's
  `SoloPassengerCount`, the first two on the roster), only the crates marked for the solo contract are on the manifest
  (Small and Fragile; the rest held by the ground crew), and the pay rate is the template's `SoloContractPayMultiplier`
  1.1. It is fixed for the run: a friend who joins later helps on the small contract (no exploit: its best net 2,535 is
  well under a full contract's). Until it is built, a solo player gets the full contract with x1.25 timers. Passengers
  drift back by themselves at the horn on solo runs (stage 13). The contract board, when it exists, labels mixed
  contracts "CREW OF 2+ RECOMMENDED" [Claude, 17 Dec 2026].
- **2 players:** the split above. The fretter and the Turnaround are the stress.
- **3-4 players:** the intended way: a crew that talks. In flight: one flies, one minds the cabin (wants, the fretter),
  one or two on the hold and repairs.
- **Join late:** spawn at CrewQuarters (cabin, by bulkhead B; never the hold, as built). The Next step line shows both
  halves, so the new player picks the one that is behind.
- **Drop:** the built rules for each half (a led passenger is let go, a held crate dropped, a seated pilot got up).

## Controls

Nothing new. "Reassure Vandersnoot" is the hold-Use on a passenger (1 s), in the built order: punch, Serve, Calm, then
Reassure for a CheckCrate want. The canoe and the clock are two-person lifts with the built co-lift.

## Physics objects and failure states (exact tuning to physics-netcode)

| Object | Rough mass and size | What goes wrong |
| --- | --- | --- |
| Crates (Small, Fragile, Heavy) | as built | Loose in a bank: slide, dent, knock down the fretter standing by them, slide out of a door opened for an EVA |
| The fretter | a passenger capsule | Stands in the hold: blocks CYCLE, pulled out by a blowout or the lever, knocked down by his own crate |
| Tuba case | 25 kg, 1.2 m, round | Rolls when loose; wobbles in the carry |
| Grandfather clock | 70 kg, 2.0 m tall, top-heavy | Topples in the launch shove unless strapped; chimes on every dent |
| Canoe | 35 kg, 3.0 m long | Two-person turn in the hold; sticks across the 180 cm door if not end-first; the strap range (160 cm from its centre) means it must lie beside a tie-down |
| Passengers walking out at the depot | as built | Meet crates in the hold and the doorway; a thrown crate knocks them down |

## Server and client

All new state is server-owned and replicated with the systems it belongs to:
- **Server:** the turnaround's start, both clocks, "both halves done", the stopped dock clock, the shore clock's fee, the
  depart rule; the CheckCrate triggers, the fret walk, the reassure check, the receipt mood; the oversize roll; the solo
  contract cut. Every fee and mood.
- **Replicated:** the director's phase state as today; the shore clock end time and "turnaround done" flags in
  `FShoreLeaveNetState` (or the helper's own small struct); `FreightId` and the `CheckCrate` want on the passenger's net
  state and manifest entry (as `BagId` and wants are); the oversize item's held-by-ground-crew flag (built removal flag).
- **Every machine** draws the HUD lines, the post's CARGO line, the want icon and the label from replicated state. Late
  joiners get the current clocks from the replicated server times.

## Debug (not in Shipping)

- `MissionStart Mixed` (built). After 14a, run it in `Lvl_PassengerRun`.
- `MissionJump CargoUnload` on a Mixed run starts the Turnaround (both halves).
- `TurnaroundStatus`: both clocks, signed or not, aboard count, pump, done flags.
- `ShoreClockExpire`: run out the shore clock now (charges once).
- `PaxFret <PaxId>`: open Check my crate now. `PaxOwnCrate <PaxId> <CrateId>`: set the freight link for this run.
- `Oversize <Tuba|Clock|Canoe>`: roll that item for this run (at MissionStart, or puts it on the bag drop now).
- HUD debug line: `Turnaround | dock 2/3 1:42 | aboard 1/4 horn 0:21 | pump open 64% | freight P-02 C-03 ok`.

## UI needed

- Next step lines for the Turnaround (Must), the mission line's "Turnaround" name (Must).
- The CheckCrate want icon over the passenger (Must, 14c).
- The post's CARGO line (Should, 14b).
- The results: the fretter note, the Combo Saver header, the oversize pay line (14b-14d).
- The clipboard (`Docs/UI_Plan.md` U3, not built) already specs the mixed page (CARGO, BAGS, PASSENGERS); when built, the
  fretter's crate row shows his name and the oversize row its tag. Nothing for stage 14 to wait on.

## Content needed

| Item | Stage | Owner |
| --- | --- | --- |
| Freight label decal on C-03 ("PROPERTY OF MR. VANDERSNOOT. THIS SIDE UP. PLEASE.") | 14c | art-director brief, pipeline-artist |
| `T_Want_CheckCrate` icon (a crate with a question mark, the want icon set's style) | 14c | art-director brief, pipeline-artist |
| Fretter speech lines (text; the built grumble and happy sounds) | 14c | gameplay-coder |
| Tuba case, grandfather clock, canoe: low-poly meshes, simple collision, damaged materials | 14d | art-director brief, pipeline-artist; physics-netcode for collision, mass, centre of mass |
| Dent sounds: tuba "parp", clock "bong", canoe hollow thunk | 14d | pipeline-artist |
| OVERSIZE tag decal or hang tag | 14d | art-director brief, pipeline-artist |
| Post CARGO card row (flip digits) | 14b Should | pipeline-artist (text first, so not blocking) |
| PICK-UP pallet and sign | 14d Could | art-director brief, pipeline-artist |
| PA lines: "Freight signed, folks aboard. Refuel and go!"; Could: "Passengers travelling with freight: your freight is fine. Please sit down." | 14b, 14c | gameplay-coder (text), audio placeholder |

**Art-director brief list:** one short brief, `Docs/Art/Brief_Stage14_Mixed.md`, covering: the freight label and the
OVERSIZE tag (60s airline luggage-label look, company orange and teal, readable at 2 m), the CheckCrate want icon (match
`T_Want_*`), the three oversize items (chunky low-poly silhouettes readable from across the hold: the tuba's bell shape,
the clock's face and pendulum window, the canoe's hull stripes; leave collision notes for physics-netcode), and the post's
third card row. Nothing for 14a.

## Economy-designer: add or check

1. **Author check for `DA_Mission_Mixed` (14a):** Boarding 220 / 250, Pre-flight 90 / 150, CargoUnload (the dock clock)
   240 / 250, Refuel 120 / 100, `ContractPayMultiplier` 0.85, Ticket Check 60 s, Cruise 120 s, In-flight Events 30 s,
   `BlowoutChance` 0.5, `StowawayCount` 0, the 4-passenger roster with `FreightId` on P-02. After 14b: the shore clock
   300 / 200 as template fields, no ShoreLeave phase. Confirm against `Data/Milestone5_Mixed.csv`.
   **Checked [economy, 19 Dec 2026]:** every 14a number matches. The CSV now holds the whole clock set
   (`Mixed.DockClock*`, `Mixed.ShoreClock*` = `UMissionTemplate::ShoreClockSeconds` 300 / `ShoreClockLateFee` 200,
   `Mixed.PumpSlot*`). The measured NET 4,362 is the sim's best possible net (4,162) plus one 200 bonus. `FreightId`
   waits for 14c.
2. **Boarding 220 s with the rack in the hold.** The CSV note assumes the cabin rack; the bag walk is shorter now. Re-run
   and keep 220 or go back to 210.
   **Kept 220 s [economy, 19 Dec 2026]:** the hold rack saves about 2 s a bag. A pair is late 0.1% / 4.2% / 16.6%
   (clean / sloppy / chaotic) at 220 s, the 15 m ship's 210 s feel; at 210 s it would be 0.1% / 5.9% / 20.8%.
3. **The crate cap: 3 for the first playable** (decided here, your recommendation). No change.
4. **The Turnaround as specced:** the shore clock starts at the Turnaround start (not at the first passenger out), the
   dock fee stops at the signature, the Refuel slot starts after both halves. Check `mixed_sim.py` models these and M7
   still holds.
   **Checked [economy, 19 Dec 2026]:** the sim plays all three. The dock fee and Quick turnaround now read the
   signature time from the docking (a chaotic pair is late at the dock clock 4%, was 3%; nothing else moves). M7
   holds: a pair is late at boarding 0 / 4 / 17% and at the checks 1 / 13 / 33%.
5. **The fretter (14c):** add CSV rows for the worry (-1 per 5 s, cap -15 a trip), the intact delivery (+10), the
   Furious set to 0 on a bad receipt, the 50% once-a-flight roll, the 20 s ignore time and the 30 s cooldown. Price the
   fret trips (served want +15 or the worry) in the sim and check M3 and M4.
   **Done [economy, 19 Dec 2026]:** twelve `Freight.*` rows in `Data/Milestone5_Mixed.csv` (they match the
   `FPassengerRunTuning` fields, the 10-60 s roll window included). In the sim his trips cost almost nothing; the bad
   receipt is the price (the Fragile crate is dented in about a quarter of clean runs). He costs a clean pair about
   121 a run and a sloppy pair 190. M3 holds (69% EXEMPLARY), M4 holds (sloppy pair 9% losses, solo sloppy 29%), and
   new rule M15 (he never costs more than his own fare) passes. Softer option if playtests find it harsh: Damaged = -30
   instead of 0 (costs a clean pair 26). See `Docs/Economy.md` "Mixed runs 14c".
6. **Two freight owners (14d):** with the oversize owner fretting too, check M4 (sloppy crews). If it fails, the
   oversize owner keeps the bag rules only (dents -8, lost -25) and no Furious on the receipt.
   **Checked [economy, 19 Dec 2026]:** M4 holds with both owners: a sloppy pair makes 1,770 on average and loses
   money in 8% of runs (limit 33%). Kowalski keeps the full freight rules; the fallback is not needed (it would save
   about 43 a run). Both owners together cost a clean pair 166 a run and a sloppy pair 244, under one fare (M15). With
   the item in: the oversize pay line 150 → 400 (the item adds about 80 s), mixed boarding 220 → 250 s (the clock and
   the canoe are two-person carries; a clean pair was late 19% at 220 s), and a new Should row
   `Delta.DeniedShoreLeave` -5 (the horn with nobody ashore tied a clean pair per minute). See `Docs/Economy.md`,
   "Mixed runs 14d: oversize luggage".
7. **Shortcut: the horn with nobody ashore.** A crew can leave everyone belted and sound the horn early, skipping the
   round-up and the free-time mood. Check it never beats doing shore leave (M8-M10). If it does, tell game-designer; the
   fix would be a mood hit for passengers denied shore leave, not a fee.
   **Checked [economy, 19 Dec 2026]: it never pays for 2-4 players.**
   - Per run: -92 at 2 players, -86 at 4.
   - Per minute: 229 against 230 at 2 players, 228 against 231 at 4. On a 4-player passenger run it is a tie (+0.3 a
     minute).
   - It also loses on the 2 + 2 solo contract.
   - It pays only for a solo player on the full contract (+128; see item 9).

   No fix needed now. If playtests show full crews skipping shore leave, a -5 "denied shore leave" mood makes it lose
   clearly (-173 a run, -7 a minute). New rule M14.
8. **Shortcut: depart from the Turnaround without signing** (crates on the pad count as Delivered, no Quick turnaround).
   Check it never pays.
   **Checked [economy, 19 Dec 2026]: it never pays.**
   - With the tank full: -133 a run, the Quick turnaround it can't earn.
   - Before the pump is done: -1,239 at 2 players (emergency fuel), -153 at 4.

   Keep Quick turnaround tied to a signature.
9. **Solo:** until the solo contract (Should) is built, a solo player gets the full contract at x0.85 with x1.25 timers.
   Sim that case and say whether it is acceptable for playtests.
   **Checked [economy, 19 Dec 2026]: acceptable for internal playtests only.**
   - A clean solo nets 3,599: 85% of a pair, and the best solo pay per minute (197).
   - It is late at boarding in 99% of runs and at the shore clock in 76%.
   - Keeping everyone belted pays +128 (beats doing shore leave in 77% of runs).

   Build the solo contract (Should) before outside playtests.
10. **CSV wording:** `OversizeBagFee` "paid when it reaches the pick-up pallet" reads "the DELIVERIES pad" for 14d.
    **Done [economy, 19 Dec 2026]:** the row reads "paid when it reaches the DELIVERIES pad" (and the value is 400).

## Build stages (milestone 5, one PR each)

The **smallest playable** stage is **14a**: a whole mixed run in one level, halves in sequence, priced by the mixed
template. The **smallest version worth playtesting the design** (the split) is **14a + 14b**. 14c can be built before or
after 14b (it touches the passenger code, not the turnaround). 14d is Should.

### 14a. The full ship level and the mixed template (Must)

- **gameplay-coder:** the two run-type gates (manifest items the run doesn't carry go to the ground crew at
  MissionStart; CARGO STRAPS only on runs that carry cargo). `MakeDefaultPhases(Mixed)` boarding 220 s / 250 so a level
  without the asset plays the same. Side: client (nothing new), server (both gates).
- **editor-operator:** in `Lvl_PassengerRun`, copy from `Lvl_CargoRun` the six tie-downs, the hold's manifest
  `HoldVolume` (not ticked as a rack) and `PF_Check_Straps`, and place C-01 Small, C-03 Fragile, C-04 Heavy on the home
  dock clear of the gate-to-door line. Make `DA_Mission_Mixed` by duplicating `DA_Mission_Passenger` (Run Type Mixed,
  contract "Depot Combo 001", the numbers in economy item 1, phases still with Shore Leave after Cargo Unload). Add it to
  the game mode's `MissionTemplates`. Update the `Docs/Gotchas.md` "never both" line.
- **economy-designer:** item 1 (reading the asset against the CSV).
- **2-player test (listen server + client):**
  1. `MissionStart Passenger` in `Lvl_PassengerRun`: no crates on the dock (both machines), checklist DOOR, CART, GYRO,
     HOSE, SEAT BELTS (five, no STRAPS); the passenger run's result is unchanged from before 14a.
  2. `MissionStart Mixed`: four passengers and four bags at the gate and three crates on the dock in one 220 s window;
     checklist six items; a bag on the hold floor does not count as racked; fly, dock, unload and sign, shore leave,
     refuel, depart; one statement with the crate table and the passenger manifest at x0.85 on both screens.
  3. `MissionStart Cargo` in `Lvl_CargoRun`: the cargo regression (net 2,850 with both bonuses).

#### Playtest checklist (stage 14a, reviewer-qa, 19 Dec 2026)

Solo:
- [ ] `MissionStart Mixed` in Lvl_PassengerRun: three crates and four bags and four passengers, one 220 s window (275 s solo), six checklist items. Rack the bags, strap the crates: CARGO STRAPS true without strapping a bag.
- [ ] Walk a strap-less bag next to a tie-down: no "Strap" prompt for it.
- [ ] `MissionStart Passenger`: no crates anywhere on the dock, five items, no STRAPS; the passenger result as before. `MissionStart Cargo` in the same level: no bags, no SEAT BELTS.
- [ ] Finish a mixed run: contract "Depot Combo 001", crate pay and fares both x0.85, one statement.

Two players:
- [ ] Every swap (Mixed, Passenger, Mixed) shows the same crates on both machines, solid when back (the client can bump one).
- [ ] A client who joins during a Passenger run sees no crates; joining during a Mixed run sees them.

With lag:
- [ ] `MissionStart Mixed` right after a Passenger run: the client's crates are solid and in the right place, not floating or sunk.

Try to break it:
- [ ] Throw a crate into the LUGGAGE rack, and a bag onto the cargo straps area: counts and fees stay sane.
- [ ] Restart `MissionStart Passenger` ten times in a row: no crate ever reappears; held-out log line each time.
- [ ] Leave a bag on the hold floor and the straps unsigned: no "Load shifted" fee for the bag.
- [ ] Hold a crate in hand and run `MissionStart Passenger`: the crate is released and held out, the player's hands are empty, no stuck carry.
- [ ] A client disconnects holding a crate during a mixed run: no crash, the crate comes back at the next MissionStart.

#### Playtest checklist (stage 14b, reviewer-qa, 19 Dec 2026)

Solo:
- [ ] Mixed run to the depot: the phase reads Turnaround, HUD `dock ... | shore ...`. Sign first: dock reads SIGNED and stays frozen, shore carries on; the run waits. Then horn and round-up: "Freight signed, folks aboard. Refuel and go!" (not "All aboard!") and the phase goes to Refuel once.
- [ ] Round-up first, sign last: "All aboard!", the shore clock stops, the signature moves on.
- [ ] Let the dock clock run out, then sign: the dock fee is charged once and nothing more after the signature. Let the shore clock run out: "Shore leave ran over" once.
- [ ] A mixed run with no passengers aboard (all left at the gate): the signature alone moves the run on.
- [ ] Depart (key) from the Turnaround unsigned and with a passenger ashore: the prompt names the reason, the tug fetches them, the statement has the crates on the pad as delivered and the rest as undelivered.
- [ ] Passenger run and Cargo run still run as before (Shore Leave phase and Cargo Unload phase, no Turnaround).

Two players:
- [ ] One signs while the other sounds the horn in the same second: one move to Refuel, no skipped phase.
- [ ] A late joiner in the Turnaround sees both clocks and SIGNED with the right values.

With lag:
- [ ] Sign and "All aboard!" at the same instant from two machines: one advance.
- [ ] The client's depart prompt names the same reason as the host's.

Try to break it:
- [ ] Sign, then drag a crate off the pad: no change to the pay.
- [ ] Sign twice, hold the key during the finish tick, `MissionJump Payout` right after signing.
- [ ] Sound the horn with nobody ashore, depart with a stowaway-free empty ship.
- [ ] Lever with the inner door sealed and strapped crates, a clamped nozzle and racked bags: strapped and clamped stay, loose ones go. A blowout with bulkhead A shut on a mixed run: what the rack loses is what you expect to pay.
- [ ] The depot hose with the nozzle plugged and a slack hose: it lies on the deck on both machines.

#### 14a code, as built (gameplay-coder, 19 Dec 2026; DebugGame builds, the Editor target is next)

What changed, and which machine runs it:
- **Items a run doesn't carry go to the ground crew (server)** [Claude, 19 Dec 2026]. `UCargoManifestComponent::
  ResetForNewMission` (MissionStart) still puts every cargo item back on its placed spot, then calls
  `SetRemovedByGroundCrew(true)` on each manifest item (`bCountsOnManifest`) the run does not carry: crates on a
  Passenger run, bags on a Cargo run. They are hidden, without collision or physics, and not on the manifest, until a
  MissionStart that carries them. Ship props (cart, nozzles: `bCountsOnManifest` off) are never held out. Log line:
  `Not on this Passenger run, held by the ground crew: C-01 (...), C-03 (...), C-04 (...).`
- **Clients and late joiners (every machine)** see it through the item's replicated `bRemovedByGroundCrew` (OnRep, and
  BeginPlay for a late joiner). One engine trap needed a fix: a replicated actor that is hidden with its collision off is
  not net relevant, so the flag never reached a late joiner, who kept the level's copy standing on the dock (and a
  present client's copy was destroyed 5 s later). `UCargoItemComponent` now sets `bAlwaysRelevant` on the server while
  an item is removed (back to its own earlier value when it returns). This covers every ground-crew removal (delivered,
  forfeited, lost overboard, held out), not only the new one, so present clients now keep a hidden copy instead of
  destroying it, and get it back by OnRep at the next MissionStart [Claude, 19 Dec 2026]. `Docs/Gotchas.md` has the
  rule.
- **CARGO STRAPS only on runs that carry cargo (every machine, from the replicated run type).**
  `ATieDownPoint::GetPreflightTruth` reports nothing on a Passenger run, as `APassengerSeat` does on a Cargo run.
- **Bags are not strapped (server)** [Claude, 19 Dec 2026]. STRAPS' truth (`AreAllAboardCratesStrapped`), its debug
  make-true (`PreflightAllDone`) and its lift-off consequence (`RecordLooseCrates`, "Load shifted in launch") skip
  luggage entries. Bags have the rack; a loose bag sliding in the launch costs nothing, as on a passenger run.
  Fix round (19 Dec 2026, after the editor round): the tie-down's own candidate search (`FindStrapCandidate`, which
  also drives the Use prompt) skips bags too, so a tie-down never offers "Strap" for a bag or straps one (a racked L-03
  next to R2 was strapped in the test). `CargoToHold` (debug) drops crates in a hold volume that is not the LUGGAGE
  rack (the rack only when it is the level's only hold volume).
- **A Mixed run without `DA_Mission_Mixed` plays as the planned asset (server).** `MakeDefaultPhases(Mixed)`: Boarding
  220 s / 250 and Cruise 120 s (was 180 s and 45 s); the rest was already right (Pre-flight 90 / 150, Ticket Check 60 s
  auto, In-flight Events 30 s auto, Cargo Unload 240 / 250, Shore Leave 300 / 200, Refuel 120 / 100). Without an asset
  the statement uses `UMissionTemplate::GetContractPayMultiplier` (Mixed x0.85, the others x1.0) and `GetContractName`
  (Mixed "Depot Combo 001"). The stowaway count is already 0 on Mixed runs and `BlowoutChance` 0.5 is the class default.
  Numbers in `TTMMissionTemplateDefaults` (`MissionTemplate.cpp`), from `Data/Milestone5_Mixed.csv` and
  `Data/Milestone4_Passengers.csv`.
- **What code defaults can't hold** (so a Mixed run without the asset still differs from the planned one):
  `PassengerTuning.PassengerClass` (empty in code: each spawn point's class, else the native placeholder; the asset
  points at `BP_PassengerCharacter`), and any other value that was edited on `DA_Mission_Passenger` over stages 7-13
  (the duplicate carries them; the class defaults don't).

**`DA_Mission_Mixed`, field by field** (duplicate `/Game/Passengers/DA_Mission_Passenger`, save it next to it as
`/Game/Passengers/DA_Mission_Mixed`, add it to `BP_FirstPersonGameMode`'s `MissionTemplates`; do not remove
`DA_Mission_Passenger`):

| Field | Value | Note |
| --- | --- | --- |
| Run Type | Mixed | Without this the game mode finds the passenger asset twice and never this one |
| Contract Name | Depot Combo 001 | |
| Contract Pay Multiplier | 0.85 | Gibby's Combo Saver (`Mixed.ContractPayMultiplier`) |
| Stowaway Count | **0** | The passenger asset ("Depot Shuttle 001") has 1; mixed runs carry no stowaway |
| Stowaway Chance | leave | Unused with a count of 0 |
| Blowout Chance | 0.5 | |
| Phases[0] Boarding | timer 220, late fee 250, auto 0 | `Mixed.BoardingSeconds` / `BoardingLateFee` |
| Phases[1] Pre-flight Checks | 90, 150, auto 0 | |
| Phases[2] Launch | 0, 0, 0 | |
| Phases[3] Ticket Check | 0, 0, auto **60** | Check it is 60: the passenger asset's list was first made with 1 |
| Phases[4] Cruise | 0, 0, auto 120 | |
| Phases[5] In-flight Events | 0, 0, auto 30 | The blowout's window (Gotchas: it was once 1 on the passenger asset) |
| Phases[6] Arrival | 0, 0, 0 | |
| Phases[7] **Cargo Unload** | 240, 250, auto 0 | **Add it**: the passenger asset has none. It goes before Shore Leave |
| Phases[8] Shore Leave | 300, 200, auto 0 | Until 14b removes it |
| Phases[9] Refuel | 120, 100, auto 0 | |
| Phases[10] Payout | 0, 0, 0 | 11 phases in all |
| Passenger Tuning | as duplicated | `PassengerClass` = `BP_PassengerCharacter`, the 4-passenger roster P-01 to P-04 in 1A, 1B, 2A, 2B with bags L-01 to L-04. `FreightId` comes with 14c |
| Everything else (Flight, Damage, Asteroid Field, Repair, EVA, Docking, Dock Station, Delivery Fees, Refuel, Fuel Prices, Payout Tuning, Consequence Fees, Solo Timer Multiplier 1.25, Destination) | as duplicated | Same ship, same depot; economy item 1 reads the asset against the CSV |

**2-player test for the 14a code (listen server + 1 client, `Lvl_PassengerRun` with the cargo kit copied in):**
1. **Code defaults first** (before `DA_Mission_Mixed` is in `MissionTemplates`, or with it taken out for this step):
   `MissionStart Mixed`. Log: `built-in fallback`; Boarding 220 s on the HUD (solo 275 s); Cruise lasts 120 s;
   `MissionJump Payout`: the statement's contract reads `Depot Combo 001`, each crate line's base pay is its
   `DeliveryPay` x0.85 (rounded), and the `LogPayout` best-possible line is x0.85 too.
2. **Passenger run:** `MissionStart Passenger`. Server log: `Not on this Passenger run, held by the ground crew:` with
   C-01, C-03 and C-04. Neither machine sees the three crates; the client walks through their spots. The checklist has
   five items (CARGO DOOR, CART CLAMP, GYRO, FUEL HOSE, SEAT BELTS), no CARGO STRAPS, and in Pre-flight Checks
   `PF_Check_Straps` shows no prompt and refuses ("not on this ship's checklist"). Play it to Payout: the result matches a passenger run before 14a.
3. **Late joiner:** with the host in Boarding of a passenger run, join a second client (or reconnect the client). The
   crates are not on the dock for it either. (Before this change it saw all three.)
4. **Mixed run:** `MissionStart Mixed` (asset in the list now). The three crates are back on both machines, solid (the
   client can bump one). Log: `New manifest: 7 crate(s)` (C-01, C-03, C-04, L-01 to L-04) and no held-out line. One
   220 s window for crates, passengers and bags. Checklist six items. Rack the four bags, strap the three crates: CARGO
   STRAPS reads true without strapping any bag. Leave one bag on the hold floor: it shows as loose (not racked), STRAPS
   is still true, and if STRAPS is left unsigned that bag is never billed "Load shifted in launch". Fly, dock, unload and
   sign, shore leave, refuel, depart; one statement with the crate table and the passenger manifest at x0.85 on both
   screens.
5. **Back and forth:** `MissionStart Passenger` then `MissionStart Mixed` again: the crates vanish and come back on the
   client each time, solid when back (this is the restore path for a client that kept its hidden copy).
6. **Cargo regression in `Lvl_CargoRun`:** `MissionStart Cargo`: four crates, CARGO STRAPS listed, net 2,850 with both
   bonuses. Deliver, let the depot crew take the crates at Refuel (they vanish on the client too), CONTINUE: they are
   back on the client's dock, solid.
7. Optional: `MissionStart Cargo` in `Lvl_PassengerRun`: the bags are held out (log names L-01 to L-04), no SEAT BELTS,
   CARGO STRAPS listed.

**14a result (19 Dec 2026, Claude):** all six tests and physics-netcode's checks a-g pass in 2P, at 0 lag and at
100 ms / 2%. The fix round also passed: tie-downs never strap bags, `CargoToHold` skips the rack, and the client's
depot nozzle no longer falls (hidden crates stay net relevant). Open after 14a, for the playtest or a later fix:
- A tie-down with only a bag in reach still says "Strap crate (hold)"; Use refuses with "No crate close enough".
  Left as is: the prompt is generic for every empty tie-down.
- The depot hose sags about 2.6 m below the berth deck on both machines, so it can't be seen (not a desync). For
  physics-netcode.
- In `Lvl_PassengerRun` a lever burst pushes nothing out of the hold ("Burst 3 over: 0 out", loose C-03 stays); the
  same setup ejects the crate in `Lvl_CargoRun`. On a mixed run the lever should still be able to lose loose cargo.
  For physics-netcode, before 14b's editor round.
- In flight the home nozzle lies on the dock floor rather than at its port or holster (the same on both machines).

### 14b. The Turnaround (Must)

- **gameplay-coder:** the Turnaround rules 1-7, the helper and the audit above, the Next step and mission lines, the
  results header, `TurnaroundStatus` and `ShoreClockExpire`. Should: the depot crew takes delivered crates at the
  signature; the post's CARGO line (text); the solo contract. Side: server owns everything; clients draw from replicated
  state.
- **editor-operator:** `DA_Mission_Mixed` drops Shore Leave and gets the shore clock fields; the tests.
- **economy-designer:** items 4, 7, 8, 9.
- **pipeline-artist (Should, not blocking):** the post's card row.
- **2-player test:** dock; both clocks start on both screens; the host unloads alone while the client unbuckles the four
  and sends them ashore, then pumps; sign with passengers still ashore: the phase stays (Turnaround), no dock fee later
  even past 240 s; the horn, round-up, "All aboard!" moves to Refuel by itself; depart. Run 2: sign last instead (the
  Gibby line). Run 3: let the shore clock run out (fee 200 once, Late back on those ashore). Run 4: depart from the
  Turnaround with one passenger ashore and one crate on the berth (tug 400, Undelivered billed). Run 5: a pair that
  sticks together against one that splits (log both Turnaround times). Lag 200 ms / 2%: both clocks agree on both screens
  within a second. Late join mid-Turnaround: the joiner sees both clocks and the post. 4-player PIE once (two unload, one
  rounds up, one refuels) if the machine runs it.

#### 14b code, as built (gameplay-coder, 19 Dec 2026; DebugGame builds, the Editor target is next)

No new `EMissionPhase`: a mixed run runs `CargoUnload` as the Turnaround and lists no `ShoreLeave` (the recommended
route above). What changed, and which machine runs it:
- **The helper (any machine, from the replicated run type, phase and phase list)** on `UMissionDirectorComponent`:
  `IsTurnaroundRun()` (not a Cargo run, the list has Cargo Unload and no Shore Leave), `IsTurnaround()` (that, and the
  phase is Cargo Unload), `RunHasShoreLeave()` (a Shore Leave phase or a turnaround run), `IsShoreLeaveWindow()` (Shore
  Leave or the Turnaround: where the pump opens, the key departs and the tug fetches), `GetPhaseNameForRun()`
  ("Turnaround" for Cargo Unload on a turnaround run, rule 7). "Both halves done" lives in shore leave
  (`UShoreLeaveComponent::TryFinishTurnaround`, server), called by the signature and by "All aboard!".
- **The director's stop hook (server, replicated)** `StopPhaseTimer(Why)`: clears the soft timer with no fee and no
  overtime; `FMissionPhaseState` gains `bTimerStopped` and `TimerStoppedSecondsLeft` (the clock shows the frozen value;
  cleared on every phase entry). `ForceExpireTimer` (MissionExpire) refuses a stopped timer. The late fee's reason uses
  the run's name ("Late: Turnaround").
- **Rule 1, start (server).** Shore leave starts when the Turnaround starts, exactly as stage 13 (belt sign, Welcome PA,
  sends, free time). Its own clock starts with it: `UMissionTemplate::ShoreClockSeconds` (300) x the solo multiplier,
  read once (`GetSoloTimerScaleNow`, the value the director gave the dock clock). The pump opens (`RefuelComponent`, the
  same rule as Shore Leave: only on runs whose list has Refuel). With nobody to send ashore, the shore half is done at
  once (`bSkipped`) and the signature alone moves the run on.
- **Rule 3, signing in the Turnaround (server).** `TrySignDelivery` freezes the receipt at once (the signer's name, "signed
  by Pat in the Turnaround"), stops the dock clock (`StopPhaseTimer`: no dock fee after it), and the depot crew takes the
  delivered crates at the signature (Should; `RemoveDeliveredCrates`, through `RemoveDeliveredCrate` and so `ResetCrate`,
  once per mission as before). The phase does not end. Signing again says "The freight is already signed for." (button
  refusal and message).
- **Rule 4, the shore clock (server, replicated in `FShoreLeaveNetState`:** `bOwnClock`, `ClockEndServerTime`,
  `ClockSeconds`, `bClockExpired`, `bClockStopped`, `ClockStoppedSecondsLeft`, `bSkipped`). Runs out: one fee of
  `ShoreClockLateFee` (200, "Shore leave ran over", Late fees; never twice a mission) and the Late back hit to everyone
  ashore (the stage 13 code, now `ApplyLateBack`). It stops at "All aboard!", on leaving the Turnaround by any route
  and on departure.
- **Rule 5, the end (server).** When the receipt is frozen and the shore half is done (all aboard after the horn, or
  nobody to send), the director advances to Refuel on the next tick (guarded by the phase serial). If the signature came
  second, Gibby's PA says "Freight signed, folks aboard. Refuel and go!" (new `EShoreLeavePA::FreightSigned`); if the
  round-up came second, the usual "All aboard!". The pump stays open into Refuel.
- **Rule 6, departing (server).** The launch key departs in the Turnaround (`IsShoreLeaveWindow`): a jump to Payout, the
  receipt freezes on the phase change (anything not on the pad is Undelivered), the tug fetches anyone ashore (400 each,
  recorded under Shore Leave as before), the refuel closes and bills. In the Turnaround the not-ready reasons go crew
  outside, passengers ashore, delivery not signed, tank, hose (Shore Leave and Refuel keep their stage 13 order).
- **Rule 7, names (every machine).** Mission line, Next step, the sign button's refusal, the launch key's refusal and the
  depart refusal say Turnaround.
- **The HUD (every machine, from replicated state).** Mission line: `Mixed run | Phase 8/10: Turnaround | dock 1:42 |
  shore 3:12 | Fees: 0`; dock reads `SIGNED` or `OVERTIME +0:12`, shore `DONE` or `OVER +0:20`. Next step lines: the dock
  half ("Turnaround: 2 crates to the DELIVERIES pad, then hold E on SIGN FOR DELIVERY at the depot desk (1:42)", then
  "Turnaround: freight signed. Help with the round-up"), the shore half ("Shore leave: unbuckle 2 passengers (hold E on
  their seat) | free time 0:41 | 2 ashore (3:12)", then the round-up line with the shore clock, then "Shore leave: all
  aboard (4/4)"), and the pump ("The pump is open (tank 40%): nozzle into the fuel port, hold E on the pump handle").
- **The post's CARGO line (Should, every machine).** A third text line on the lounge post (`CargoText`, under the clock
  line, 140 cm up): `CARGO 2/3` while the receipt is open, `SIGNED` after. Only on turnaround runs; never on the cabin
  repeater. Text only (no card row yet). The post now shows on any run with a shore leave (`RunHasShoreLeave`).
- **The results header (every machine, from the replicated summary).** `FRunSummary::ContractPayMultiplier` (new, set by
  the payout); on a Mixed run the header leads with `MIXED · GIBBY'S COMBO SAVER x0.85  |  Depot Combo 001  |  Mixed run
  to ...`.
- **`MakeDefaultPhases(Mixed)`** drops Shore Leave: 10 phases (Boarding, Pre-flight, Launch, Ticket Check, Cruise,
  In-flight Events, Arrival, Cargo Unload, Refuel, Payout). Passenger runs keep Shore Leave as its own phase; Cargo runs
  are unchanged.
- **Debug (not in Shipping).** `TurnaroundStatus` (any player): `Turnaround | dock 2/3 1:42 | aboard 1/4 free 0:41 |
  shore 3:12 | pump open 64% | done: freight no, shore no`. `ShoreClockExpire` (host only): runs the shore clock out now
  (fee once; a second call says it already ran out). Both print with the `[Cabin] Pax...` prefix (they ride the pax
  command RPC). `MissionJump CargoUnload` on a Mixed run starts the Turnaround.
- **Not built:** the solo contract (skipped by request). The shore clock does not rescale when a player joins or leaves
  mid-Turnaround (the plan says read once); the dock clock does (the director's existing crew-size rescale).
- **The lever burst (physics-netcode, server) [Claude, 19 Dec 2026]:** the whole-hold pull (`HoldBurstFarScale` 1.0,
  `HoldBurstGripRelief` 1.0 on `AShipInteriorVolume`'s Draft Tuning) runs only during a jettison burst (the Express
  Disembarkation lever, `UInFlightEventComponent::IsJettisonSource`) and only on bodies in the hold. A pre-flight pop or
  an event blowout keeps the old distance fade, bulkhead A shut or not.
- **Racked bags (physics-netcode, server) [Claude, 19 Dec 2026]:** a bag in the LUGGAGE rack (`AHoldVolume::IsRackedBag`)
  is never pulled by any burst; a bag on the hold floor goes with the lever like a loose crate.

**`DA_Mission_Mixed` changes for editor-operator (14b):**

| Field | Value | Note |
| --- | --- | --- |
| Phases[8] Shore Leave | **remove it** | 10 phases: ... Arrival, Cargo Unload, Refuel, Payout. With it left in, the run plays as two phases one after the other (no Turnaround) |
| Shore Clock Seconds (Mission, Passengers) | 300 | New field; CSV `Shore.ShoreLeaveSeconds` |
| Shore Clock Late Fee (Mission, Passengers) | 200 | New field; CSV `Shore.ShoreLeaveLateFee` |
| Cargo Unload | 240, 250, auto 0 | Unchanged: it is the dock clock |

**14b result (19 Dec 2026, Claude):** 2-4 player editor rounds pass: Turnaround runs 1-5 (split pair 219 s against 264 s together), clocks within 1 s at 200 ms / 2%, late join, 4 players, cargo NET 2,850 and the Passenger run's Shore Leave phase unchanged. The depot hose lies on the berth deck. The Lvl_PassengerRun cargo `HoldVolume` now reaches the inner door (y -413 to -1600). The lever jettison now clears the whole hold for light items (C-03 from every spot by the rack, the floor bag), racked bags and strapped crates stay, and events and pops keep the old faded pull. **Merged with these open, for a physics follow-up [Claude, 19 Dec 2026]:**
- Heavy items still can stay aboard on a lever pull: C-04 (120 kg) jams 33-75 cm aft of strapped C-01, and the unclamped cart ricochets to the port hull at (-137,-891).
- The Lvl_CargoRun lever now loses C-02 in 1.38 s (0.7 s before steering), still inside the 3 s burst.
- Client in-flight snaps of 18-20 cm on two jettison runs (C-03 at x 64; at 100 ms lag).
- The post's use prompt ("Sound the recall horn") covers the CARGO / SIGNED line at 150 cm head-on.
- Lvl_CargoRun's `HoldVolume` has the same inner-door gap (y -450 to -1360); stretch it like Lvl_PassengerRun's.

### 14c. The passenger with freight (Must)

- **gameplay-coder:** `FreightId` on the roster and manifest entry; freight dents and loss in `CheckOwnBags`; the
  `CheckCrate` want, its three triggers, priority and cooldown; Reassure at the seat and at the crate; the fret walk
  through the inner door (with the shut-door wait and knock); the worry tick; the call button under a lit sign; the mood
  at the receipt; the results note; `PaxFret`, `PaxOwnCrate`. Should: he waits at the pad until his crate is signed.
  Side: server; the want and freight link replicate on the passenger's net state.
- **physics-netcode (check, small):** the crate knock fires from a felt-motion slide in flight in the hold (stage 13 tested
  it at 757 cm/s, not from a slide in flight); the 30 cm slide reading is stable for a crate at rest under the ship's sway.
- **art-director, pipeline-artist:** the label decal and the want icon.
- **editor-operator:** `FreightId` C-03 on P-02 in `DA_Mission_Mixed`; the decal on C-03; the tests.
- **economy-designer:** item 5.
- **2-player test:** leave C-03 unstrapped; the pilot (host) banks hard: Vandersnoot's crate icon on both screens; ignore
  him 20 s: he walks aft through the inner door; the client suits up and clips on in the hold: CYCLE refused (unsuited
  person); strap C-03 in front of him and Reassure: he walks back. Run 2: light the sign while he is in the hold: he walks
  back. Run 3: seal the inner door before he gets there: he knocks. Run 4: drop C-03 at the unload (a dent): he is
  Furious on the results; deliver it intact: +10. Run 5: the 50% roll with C-03 strapped: Reassure at the seat serves it.

#### 14c code, as built (gameplay-coder, 19 Dec 2026; DebugGame builds, the Editor target is next)

Headers changed (`PassengerTypes.h`, `PassengerCharacter.h`, `PassengerManifestComponent.h`, `CargoTypes.h`,
`CargoManifestComponent.h`, `PayoutTypes.h`, `ToTheMoonPlayerController.h`), so the Editor target needs a full build with
the editor closed. The server owns every rule below; clients draw from replicated state. Which machine runs what:
- **The link (server, replicated).** `FPassengerRosterEntry::FreightId` (the C++ default roster gives P-02 Vandersnoot
  `C-03`). It is copied to the passenger's net state (`FPassengerNetState::FreightId`, with `bFretting` while he is on a
  trip) and to his manifest entry. It counts only when that crate is on this run's cargo manifest, so passenger and
  cargo runs are untouched. On a mixed run the crate's cargo entry names him (`LuggageOwnerName`, reused):
  `C-03 Vandersnoot's Fragile crate`.
- **The label (every machine).** On every cargo manifest change (server) and replication (clients), a crate with an
  owner gets `SM_Decal_FreightLabel` from `/Game/Art/FirstPlayable/Meshes/` (always cooked), attached to its root at the
  identity transform, world scale 1, no collision, no navigation. If the mesh is not imported yet there is no label and
  one log line per run. If he is left at the gate the label stays.
- **Dents and loss (server, `CheckOwnFreight` next to `CheckOwnBags`).** -8 per dent ("Careful with that, it's
  mine!"); forfeited at the gate or lost overboard, -25 once ("My crate! It's still on the dock!" / "My crate! Where is
  my crate?!"). Skipped if he is left at the gate.
- **The CheckCrate want (server; `EPassengerWant::CheckCrate`, replicated).** It opens from lift-off to Arrival on:
  - a dent;
  - the slide check, with physics-netcode's rules: every 0.5 s, the crate's flat move from its rest anchor of 30 cm or
    more while loose. The anchor follows the crate every check. It re-anchors without triggering while the interior
    shakes or drafts (and 1 s after), while the crate is secured or held, when it changes secured state, after a reset,
    and on a jump over 300 cm. Banks count. Line: "Was that my crate?!";
  - the once-per-flight roll: 50%, at a random 10-60 s into Cruise, waiting for the sign to go off and for him to be
    no longer Furious. Line: "Is my crate all right back there?".

  The dent and slide triggers have a 30 s cooldown after the want closes. It replaces Drink or Stretch with no penalty.
  It never opens over Calm, while he is Furious, led, carried, outside, or already on a trip. It has no generic 60 s
  ignore.
- **Ignored (server).** With the sign off, 20 s unanswered and he unbuckles himself and walks to a spot beside his
  crate. **Editor round fix:** the spot is the nearest of 24 tries around it (90 and 120 cm, every 30 degrees) that is on
  the NavMesh, inside the hold (not the luggage rack) and has no wall between it and the crate. If none qualifies, or
  his walk sticks 3 times, he gives up: "I can't get near it!", -1, and back to his seat. With the sign lit the count pauses; if seated he lights the call button (the Stretch
  want's lamp and the 20 s neighbour ding).
- **Doors (server, the stage 13 rules reused).** On the way there and back, a sealed inner door stops him 90 cm short
  and he knocks every 4 s: "Hello? I just want to see my crate!" on the way out, "Hello? Let me back to my seat!" on the
  way back. The door wait costs -2 per 20 s. Single file through the doorway.
- **At the crate (server; goal `AtCrate`, "Oh, my poor crate...").** He counts as there only within 150 cm (or 250 cm
  when his walk ends), in the hold, with no wall between them. -1 per 5 s, at most -15 a trip. If the crate slides more
  than 250 cm away, or a wall comes between them, he follows it. He counts as standing about (nudges, step-aside).
- **Reassure (new use action, hold 1 s, "Reassure Vandersnoot").** Its priority is after Serve-on-a-Drink-want and
  Calm/Furious, and before the unasked drink.
  - **At his seat (or standing, not on a trip):** strapped with no dents → served (+15, "Oh, good. Thank you.").
    Otherwise "I'll see for myself!" and he goes at once. With the sign lit he says "I'll see for myself, the moment
    that sign is off!" and goes when it is off.
  - **On a trip:** dented → "It's DENTED!" (no change); loose → "It's not even strapped down!"; strapped and clean →
    "That's better.", the want closes (no +15) and he walks back to his seat.
- **Other ways back (server).** Leading or carrying him ends the trip (carrying costs -10 as built). The seat belt sign
  sends him back from the way there, the crate or the door, and closes the want. When he sits in any seat the trip is
  over. A tumble on the way does not end the trip: he gets up and carries on. Docked, or his crate is gone: the want
  closes and he walks back. Blown or put out of the ship mid-trip: the want and the trip close (no walk back from
  outside). **In practice the sign closes the trip first [Claude, 19 Dec 2026]:** every draft (blowout, lever) lights
  the sign, which sends him back before anyone is pulled out, so the outside path is only a safety net.
- **The Turnaround pad wait:** lounge mood (+2 a tick) starts only after he leaves the pad for the lounge.
- **The receipt (server, `UCargoDeliveryComponent::FreezeReceipt` → `UPassengerManifestComponent::SettleFreightAtReceipt`).**
  Delivered and not damaged (late counts): +10 "Splendid!". Damaged, Undelivered, Lost or Forfeited: mood set to 0
  ("Look at it! LOOK at it!"). This happens once a run; not if he was left at the gate or removed.
- **Results (every machine, from the replicated summary).** `FRunPassengerLine::FreightNote`: his Outcome column reads
  "Crate arrived intact." or "Saw his crate. Furious." in place of "Flew".
- **The Turnaround (Should, server).** While C-03 is still to be signed for, shore leave sends him (in his turn, once
  unbelted) to stand 80 cm outside the side edge of the DELIVERIES pad (`ADeliveryZone`), on his side of the door-to-pad
  lane: "I'll wait for my crate, thank you.". Once signed he waits 3 s (his verdict line), then goes to the lounge ("Now,
  the lounge."). The horn overrides the wait. With no pad or airlock in the level he goes ashore as usual.
- **HUD and labels (every machine).** Over his head the text stand-in is "WORRIED ABOUT HIS CRATE". The icon is
  `T_Want_CheckCrate`, loaded in C++ from the icon folder when the Blueprint's `WantIconTextures` has no CheckCrate
  entry. The next-step line reads "Passengers want: Vandersnoot a word about his crate"; PaxStatus and the mood line
  show "CheckCrate".
- **The post's CARGO line (14b leftover, every machine).** It moved from under the head (Z 130, where the HUD's use
  prompt covered it from 150 cm) to the head's crown on face A (X 14, Z 211). The HUD prompt is screen-fixed, so the
  line had to move, not the prompt.
- **Debug (not in Shipping, host or client through the pax RPC).**
  - `PaxFret <Id>`: the want now, no cooldown. The usual rules still refuse, and a refusal is logged.
  - `PaxOwnCrate <Id> <CrateId|None>`: the link for this run. The cargo entry's name and the label follow.
- **Built rules, checked in code, no new code:** CYCLE refused for any unsuited character in the hold (passengers
  included), the stage 9 lever, the blowout pull, and the crate knock (physics-netcode: in-flight slides stay under its
  300 cm/s threshold, so a sliding crate won't knock him; "Ow! My own crate!" stays a Could).

**Editor steps for editor-operator (14c):**
1. Close the editor and build `ToTheMoonEditor Win64 Development` (header changes).
2. `DA_Mission_Mixed` → Passenger Tuning → Roster[1] (P-02 Vandersnoot) → **Freight Id = `C-03`**. Saved rosters keep
   their own values, so the C++ default does not reach the asset. The Freight tuning fields keep their C++ defaults
   (the CSV values); check that they show under Passengers|Freight.
3. `DA_Mission_Passenger` (and any cargo template with a roster): leave Freight Id empty. It is harmless if it is set,
   because C-03 is not on those manifests.
4. Once pipeline-artist imports them: `SM_Decal_FreightLabel` into `/Game/Art/FirstPlayable/Meshes/` and
   `T_Want_CheckCrate` into `/Game/Art/FirstPlayable/Textures/Icons/`. Code finds both by those names. Optionally add
   CheckCrate → `T_Want_CheckCrate` to `BP_PassengerCharacter`'s Want Icon Textures (code fills it if empty).
5. Nothing to place: the label attaches at MissionStart on a mixed run (check C-03 in `Lvl_PassengerRun` shows it).

#### 14c result (editor rounds at dae9ccc and 895f2e8, 20 Dec 2026) [Claude]

Passed in 2P: the label (owner line legible at 0.8 m after the art fix), the bank slide, the ignored 20 s walk, CYCLE
refused with him in the hold, Reassure (+15 once a flight), the sign closing his trip, knocking at a sealed inner door,
the receipt (intact +10, dented or undelivered Furious), waiting at the pad, the lounge mood only after "Now, the
lounge.", the call lamp, the post's CARGO and SIGNED lines, and a 5 m drop at the berth dents his crate.

Known limits (the lever items are being fixed next with a headless lever test, Jake 20 Dec 2026: fix real bugs,
test faster; the rest is left for the playtest):
- With C-03 parked in the aft corner by the inner bulkhead he can't get through to it: after 3 re-paths (about 15 s)
  he says "I can't get near it!", loses 1 and sits down. Players or crates in the aisle trigger the same give-up.
- Every draft lights the seat belt sign, which ends his crate trip first, so he is never blown out while fretting.
- The lever: C-04 placed at (-80,-1500) can stop 17 cm short of the door; the cart and C-03 at x 64 get trapped at
  x 84-109, y -1007..-1045 (the back-out always picks +Y and doesn't move); C-04 NEAR takes 3.06 s; the client's
  largest one-frame move is up to 26-29 cm (target 15). First plans now succeed, no ship props are planned, every plan
  is under 2 ms.
- CARGO 3/3 on the post reads pale from the ramp against the bright wall.

#### Playtest checklist (stage 14c, reviewer-qa, 19 Dec 2026)

Solo:
- [ ] Mixed run: C-03 reads "C-03 Vandersnoot's Fragile crate" in the manifest and on the post. `PaxFret P-02` in Cruise: "Is my crate all right back there?"; wait 20 s with the sign off: he unbuckles, walks aft through the inner door and stands by the crate ("Oh, my poor crate...").
- [ ] Reassure at his seat with C-03 strapped and clean: "Oh, good. Thank you.", mood up, want closes. With it loose: "I'll see for myself!" and he goes. On the trip with it dented or loose he refuses; strap it, Reassure: "That's better." and he walks back.
- [ ] Sign lit while the want is open: the count pauses, he lights the call button. Sign lit while he is on the trip: he heads back and the want closes.
- [ ] Shove the loose crate 30 cm or more in Cruise: "Was that my crate?!". Strap it: no trigger. Launch shake and docking brake: no trigger.
- [ ] Deliver C-03 intact: "Splendid!", results "Crate arrived intact.". Dent it (or leave it undelivered): mood 0, "Saw his crate. Furious.".
- [ ] Turnaround: before the crate is signed he stands outside the pad's side edge, then 3 s after the signature he goes to the lounge. Horn while he waits: he goes anyway.
- [ ] Lever with C-03 loose in the hold and other crates, the cart and strapped C-01: each body finds its way out; check the log lines "Jettison path" (plans, ms, no way out).

2 players:
- [ ] One player holds Use on him while the other straps the crate. Both players see the label on C-03 and the same want text; a client sees "Reassure Vandersnoot" only while the want is open.
- [ ] Join late (or reconnect) while he is by the crate: the label, the want icon and the manifest name show on the late client.
- [ ] Lead or carry him mid-trip (hold Use / carry): the trip ends, he is not left standing in the hold.

With lag (100 ms / 2 percent, then 200 ms):
- [ ] Reassure hold completes on the client but the server decides: no double mood gain; refused at the seat if the crate became loose in the meantime.
- [ ] A client pushing the crate sees the want open without a stutter in his walk. Jettison burst: crates leave the door once, no ricochet or rubber-banding.

Try to break it:
- [ ] Toggle the sign on and off every second while he walks; hold him in a doorway; close the inner door on him (he knocks), open it.
- [ ] Throw C-03 out of the rear door or lever it overboard while he is on the way: the want closes and he walks back; no stuck "walking to his crate".
- [ ] Blow the hold (event blowout, bulkhead A shut) while he is by the crate; get him blown out while fretting, then tug-rescue him: he sits and the trip is over.
- [ ] Farm it: unstrap, shove, strap, Reassure, repeat. Note the mood gain per cycle (30 s cooldown).
- [ ] `PaxOwnCrate P-03 C-03` while he frets, `PaxOwnCrate P-02 None`, `PaxFret` twice: no stuck state or duplicate labels.
- [ ] Skip the unload (depart without signing): his mood and the results line.
- [ ] Stand in the hold lane during a lever burst: a body hits you, then replans after a stall; frame time stays smooth with 8 or more loose bodies.

### 14d. Oversize luggage (Should)

- **gameplay-coder:** the three `DA_CrateType_Oversize*` assets' rules (crate, not luggage, OVERSIZE tag, the pay line),
  the MissionStart roll and the ground crew hold for the two not rolled, P-03's freight link, `Oversize <...>`.
- **physics-netcode:** mass, centre of mass and collision for the three; the clock's topple; the canoe's co-lift grips at
  both ends and its fit through the 180 cm door; strap fit (160 cm range from the item's centre).
- **art-director, pipeline-artist:** the three meshes, damaged materials, dent sounds, the OVERSIZE tag.
- **editor-operator:** place the three on the bag drop; the tests.
- **economy-designer:** items 6 and 10.
- **2-player test:** force each item in turn. Canoe: two players carry it end-first through the rear door, turn it in the
  hold, strap it. Clock: leave it standing unstrapped and launch: it topples and bongs (dent). Tuba: Kowalski frets when
  it rolls. Deliver each to the pad: the oversize pay line on both screens.

#### 14d code, as built (gameplay-coder, 20 Dec 2026; DebugGame builds, the Editor target is next)

Headers changed (`CargoCrateType.h`, `CargoItemComponent.h`, `CargoManifestComponent.h`, `PassengerTypes.h`,
`PassengerCharacter.h`, `PayoutTypes.h`, `ToTheMoonPlayerController.h`): the Editor target needs a full build with the
editor closed. The server owns every rule; clients draw from replicated state and level data.
- **The crate type (data).** `UCargoCrateType::bIsOversize` (keep `bIsLuggage` off: a crate in every rule, so the LUGGAGE
  rack never secures it) and `DamagedMesh` (the `_Damaged` sibling). Money is the usual DeliveryPay, ForfeitFee and
  DeclaredValue (economy: 400 / 400 / 500), the dent sound the usual DamageSound.
- **One id for all three.** The three placed items share the manifest id **`O-01`** (not `C-04`: the cargo level's Heavy
  crate has that). A mixed run carries one, so the id is unique on its manifest, and P-03 Kowalski's roster
  `FreightId` is `O-01` (C++ default roster; set it in each saved `DA_Mission_*` roster too, see Gotchas). Everything else
  of 14c then works unchanged: her label name, `CheckOwnFreight`, the want, the walk, the pad wait and the receipt.
- **The roll (server, `UCargoManifestComponent::ResetForNewMission`).** On a mixed run it picks one oversize item: the
  `Oversize` pick if one matches, else at random, and logs `Oversize luggage this run: O-01 Kowalski's tuba case (rolled
  from 3: ...)`. The others, and all three on cargo and passenger runs, go to the ground crew (the 14a gate: hidden, no
  collision, replicated flag). A level with no oversize item rolls nothing; her link then points at nothing and does
  nothing.
- **Names.** Manifest and fees: `O-01 Kowalski's tuba case` (like a bag). Pay line on the results: `O-01 Oversize
  luggage: tuba case`. Her lines name the item ("Was that my tuba case?!", "My tuba case! Where is my tuba case?!",
  "I'll wait for my tuba case, thank you."); the HUD wants line "Kowalski a word about the tuba case"; her results note
  "Tuba case arrived intact." or "Saw the tuba case. Furious." (`FRunPassengerLine::FreightItemName`). Vandersnoot's
  crate lines are unchanged.
- **The OVERSIZE tag (every machine, `UCargoItemComponent::BeginPlay`).** An oversize type gets `SM_Decal_OversizeTag`
  (soft, from the always-cooked kit folder) on the crate mesh's `Tag` socket, identity, world scale 1, no collision. No
  socket: it hangs from the pivot with a warning. Not imported yet: no tag, one log line. The 14c freight label is
  skipped for oversize items.
- **The damaged look (every machine, from the replicated condition).** A type with `DamagedMesh` shows it as a
  no-collision child at the identity transform and hides only the crate mesh itself (`SetVisibility(false, false)`): the
  physics body, collision, straps and holders are untouched, and the tag stays visible. Back to intact at MissionStart.
  Types without it keep the `DamagedMaterial` swap.
- **Economy item 6 (settled 19 Dec 2026: she frets by the full rules).** `FPassengerRunTuning::bOversizeOwnerFrets`
  (default on) keeps the fallback a data switch: off, an oversize owner has the bag rules only (dents -8, loss -25), no
  CheckCrate want, no walk, no pad wait and no receipt verdict.
- **Debug (server, through `ServerOversize`).** `Oversize <Tuba|Clock|Canoe|Random>` matches the type's asset or
  display name. It sets the item for every following `MissionStart Mixed` (Random: the roll again). In this mixed run's
  Boarding it also swaps now: the old item goes back to its spot and to the ground crew, the new one onto its spot on the
  bag drop (refused while the old one is strapped). With no argument it lists the level's items.
- **14c fix (reviewer-qa).** "I can't get near it!" costs `FreightWorryDelta` once a flight, not on every give-up.
- **Stand spots for long items (reviewer-qa).** The fretter's stand spots are 55 and 85 cm out from the crate's own box
  (16 directions), not 90 and 120 cm from its centre, and "by it" / "it slid away" measure the gap to the box + 35 cm.
  The 0.7 m crate reads as in 14c; the canoe and the clock (standing or toppled) get spots beside them.
- **Editor round fixes (fail D, E).** She stopped 1.56 m off the item's end: the walk used stop-on-overlap (40 cm +
  her capsule) and "by it" fired by range on the way in. Now she walks to the spot with 20 cm acceptance and no
  stop-on-overlap, is "by it" within 30 cm of the spot (or, if the walk ends short, within the old range), spots on a
  long side beat an end (2 cm of walk per cm of extra reach), and she faces the nearest point of its side. The arrival
  log names the gap and the box size. Results: the crate label column is wider (0.28) and wraps, as does the outcome.
- **Confirm round fix (the tuba off its end, 102 cm out).** Two causes: the 85 cm ring was nearer to her than the 55 cm
  one and so always won, plus the 20 cm acceptance; and the end penalty was too small for a 121 x 62 box. Now each spot
  sits exactly its ring's distance from the nearest face of the rotated box (70 cm, the middle of the 55-85 band;
  100 cm only as a fallback ring), the walk accepts 10 cm and "at the spot" means within 15 cm, a direction reaching the
  box more than 1.3x its shortest reach (an end, a corner) is only a fallback, and the target is the spot itself, not
  the NavMesh point up to 30 cm from it.
- **Economy follow-ups (server).** `FPassengerRunTuning::MoodDeniedShoreLeave` -5 (CSV `Delta.DeniedShoreLeave`): when the
  recall horn sounds (shore leave runs only), each passenger still belted in a seat loses it once and grumbles "But I
  wanted to see the sights!". The C++ mixed boarding default is 250 s; `DA_Mission_Mixed` saves its own Phases, so its
  Boarding timer must be set to 250 in the asset too.

#### 14d physics fixes (physics-netcode, 20 Dec 2026: editor round fails B, D and G)

- **One topple, one dent (design call, fail B).** A `bDentWhenToppled` item's topple dent opens a window: knocks while it
  is still falling and landing are part of the topple and don't count (the clock's floor landing 0.67 s later, its
  slide into the rear door). The window lasts at least 1.5 s, then closes once it has lain still for 0.3 s (under
  40 cm/s and 30 deg/s), at 2.5 s at the latest, or when it is picked up or strapped. A knock after that is a new
  dent: a loose crate sliding into it as it lies there counts. A knock that tips it over (a dent up to 1 s before it lies past 60 degrees, and any knock while it is
  tipping in that second) is the topple's one dent; an earlier knock (sliding into a seat in the shove) counts on its
  own.
- **Held items and scenery (fail D).** A held item's knock counts only its own motion in the hands: the holders' walk is
  taken off its closing speed (players never dent crates). Its swing or a drop still counts.
- **The carry wobble cone (fail D).** Camera holds sway on the body's own soft spring within `CarryWobbleConeDeg` (18) of
  upright; past it the hold's angular spring stiffens in to `CarryWobbleStiffness` (1000) and `CarryWobbleDampingRatio`
  (0.8) by `CarryWobbleLimitDeg` (32). Angular damping never drops below `HoldMinAngularDampingRatio` (0.3). The tuba
  case (BP scales 0.3 / 0.4 unchanged) now wobbles up to 30-31 degrees on start, stop and a 180 degree turn in half a
  second (it went to 83-98), at 30, 60 and 120 Hz. Not changed: the clock's two-person lift height and lean.
- **The canoe at the door (fail G).** The lengthwise attempt only turns where it has room for the whole turn. Otherwise a
  long body gets a manoeuvre: a search over cells and headings (10 degrees apart) that can back off, swing an end into
  the doorway and go out at an angle (about 7-12 ms, once per burst). It follows each waypoint's heading, at 1.5x the
  corner speed while turning. The canoe across the doorway's mouth now leaves in 1.5-2.2 s, mid-hold in 2.5-2.75 s.
  A body with no way out that has not moved for 0.5 s (the launch once slid the canoe into the luggage rack, tipped)
  backs out the freest way and plans again, as a stuck path-follower already did.
- **Floor joints.** Long bodies (150 cm and twice as long as wide: the canoe) slide with Chaos smooth edge collisions.
  Without them the canoe's corner caught the joint between two hull floor meshes at y -800 at 120 Hz.

#### 14d physics fixes, confirm round (physics-netcode, 20 Dec 2026: the clock by the rear door, the tuba carry)

- **One shove, one dent (design call, replaces the 1 s rule above).** Once a `bDentWhenToppled` item (the clock) has a
  dent, its own slide or fall into anything (a wall, the door latch, the plate rack and its tool, the floor) is the same
  crash and doesn't count, and its topple adds no second dent. This lasts until it has stood upright and still for 1 s,
  or is picked up, strapped or teleported. Something else driven into it faster than it moves itself (a loose crate
  sliding into it) is still a dent of its own. The 2P fails it fixes: the clock by the rear door dented on the door
  latch 2.8 s into the launch, then again on toppling more than 1 s later (outside the old 1 s rule, and too upright for
  the tipping rule); or it toppled, its landing window closed once it lay still for 0.3 s, and the launch slid it on
  into the plate rack's tool (771 cm/s with the launch's x10). Headless case `clockdoor` (the real clock at (-130,-650))
  reproduced both (772 cm/s on `EvaHullPlateTool_0` 4.8 s after the topple; 470 cm/s on `EvaHullPlateRack_0` 1 s before
  it) and now gives one dent in every run.
- **The tuba's lean (2P: a steady 31-34 degrees).** A camera hold baked the body's lean at the grab into the physics
  handle's joint (it grabbed with an upright rotation as the joint frame), so a tuba picked up while leaning was held at
  that lean for the whole carry. A body picked up within 45 degrees of upright now has its own frame as the joint's and
  is stood up by the hold; past 45 degrees (a crate on its side, a plate on its edge) it is held as picked up, as before.
- **The tuba's swing and turn.** The hold's angular damping acts on the body's own inertia, a third of its swing's
  about the grip, so the tuba (ratio 0.3) kept swinging 17-25 degrees two seconds after the holder stopped. Soft carries
  (`HoldAngularStiffnessScale` under 1) now get a damping ratio of at least `SoftCarryMinAngularDampingRatio` (1.0; it
  replaces `HoldMinAngularDampingRatio` 0.3; other bodies keep their own ratio). The wobble cone is now 15 degrees to
  30 degrees, stiffening to 1500 (was 18 / 32 / 1000). Headless (`carrytuba`, the real BP: 25 kg, centre of mass
  (-15,0,32), grip (-15,0,77.5), scales 0.3 / 0.4, grabbed looking down as in the 2P check, a 180 degree turn in 0.4 s):
  it leans at most 25-26 degrees (turn, start, stop; 20-23 degrees on a walk) and rests at 9-12 degrees one second
  after the lift and 3-7 degrees two seconds after the last stop, at 30, 60 and 120 Hz. Before: 30-33 degrees peak and
  17-25 degrees still swinging. `carrytubalean` (picked up leaning 25 degrees) now gives the same numbers.
- **Tests.** `lever_headless.sh` runs `clockdoor` and `carrytubalean` by default. The clock cases pass on one dent in
  all (the old window check missed a dent from a fixture 1.5 s before the fall). The carry cases also fail on a rest
  lean over 15 degrees. `canoeslide` at 120 Hz failed 2 of 5 runs here; fixed in the next section.

#### 14d physics: the canoe wedged by the launch (physics-netcode, 20 Dec 2026, `canoeslide` at 120 Hz)

What failed: the launch slides the loose canoe aft until it lies across the hold just aft of the luggage rack, one end
on the rack's 2 cm base plate or tucked under its bottom shelf. Under the lever's full pull (1.2 g) it then did not move
for the whole 3.5 s burst in about 1 run in 5. Not a wall: friction from the pinch held it. Every planned move from
that spot touched the rack, so the planner found no way out, and a straight back-out could not move it either. When it
did get free, C-03 (blown up the hold behind it) rammed the canoe's swinging end and pinned it across the hold, or
reached the door too late. Fixes, all in `AShipInteriorVolume` (server):
- **Planning out of an overlapping start.** When the canoe's start pose already overlaps something (the rack, the hull's
  curve), states within 3 cells and 3 heading steps of the start may overlap the same things, as long as they go no
  deeper in. Depth is the box-against-box separation for solid boxes, and Chaos's penetration depth for meshes. The
  search then backs it out instead of finding nothing.
- **Turning on the spot.** The manoeuvre search can turn 10 degrees without moving a cell. Before, every turn was also a
  25 cm step, and the canoe shuffled back and forth for 2-3 s. The follower holds the body on the spot and turns it at
  up to 115 degrees/s, braking into the heading, then moves on within 12 degrees. The heading spring alone took 0.6 s
  per 30 degrees.
- **Slippery while wedged.** A jettison body that has not moved for 0.5 s under the pull, or is turning on the spot,
  slides on friction 0.05 (an override material, the lower friction wins) until it has moved 40 cm. Its own material
  comes back then, or at the end of the burst. Logged as "wedged at ... it slides on friction 0.05" and "has its grip
  back".
- **Waiting for a long body to turn.** A body farther from the door than a long body that is still turning (more than 12
  degrees off its way-out heading) waits outside that body's turning circle (both bounding radii plus 20 cm), backing
  straight away from the door if it is inside. It does not count as stuck while it waits.
- **Tipped and upside-down long bodies** plan with their heading (a long body within 45 degrees of upright or upside
  down). Upside down at 30 Hz, the canoe was planned as a world box, never turned lengthwise for the doorway, and wedged
  across it.

Headless, after the fix: `canoeslide` passed 10 of 10 at 120 Hz (worst 2.74 s; canoe out 1.49-2.49 s), 20 of 20 in an
earlier batch with the same planner, 5 of 5 at 60 Hz (worst 2.98 s) and 5 of 5 at 30 Hz (2.47 s). The 24-case table
passes at 30, 60 and 120 Hz. Before: 8 of 10 at 120 Hz, with several passes at 2.99 s.
New on-demand case `clockhit`: as `clockr`, then in Cruise the Heavy (C-04, 120 kg) is driven at 500 cm/s into the
lying, dented clock. It gives the second dent (497 cm/s, "against BP_Crate_Heavy_C_0") whenever the Heavy reaches the
clock. The Fragile is too light to dent the 70 kg clock at 500 cm/s: a lighter body counts 2 x other / (mine + other).
Placing the Heavy beside the clock failed in 4 of 10 runs (no free side, or it caught something on the way). A sweep-
checked placement fixes that; it compiles but has not had a run yet, so `clockhit` is not in the default set.

#### Playtest checklist (stage 14d, reviewer-qa, 20 Dec 2026)

Solo:
- [ ] Mixed run, several starts: the log says "Oversize luggage this run: O-01 Kowalski's ... (rolled from 3 ...)" and the picks vary. The other two are gone from the bag drop. On a cargo run and a passenger run all three are gone.
- [ ] `Oversize Canoe`, then start a mixed run: the canoe is the one on the bag drop. In Boarding `Oversize Clock` swaps it; refused while the canoe is strapped.
- [ ] The manifest reads "O-01 Kowalski's <item>"; the OVERSIZE tag hangs on it. Carry it to the hold and strap it. Dent it: the damaged look shows, the tag stays, physics and straps are unchanged.
- [ ] `PaxFret P-03` in Cruise: her line names the item; she walks aft and stands by it, Reassure works the same as Vandersnoot's (strapped and clean).
- [ ] Deliver it intact: pay line "O-01 Oversize luggage: <item>" 400, "<Item> arrived intact.". Deliver it damaged: pay x0.5, "Saw the <item>. Furious.".
- [ ] Horn at once at the start of shore leave: everyone still seated loses 5 once. Horn after all are out: no loss.

2 players:
- [ ] Clock and canoe are two-person carries: through the rear door, turn it in the hold, strap it. Both players see the same item, tag and damaged look.
- [ ] Late join in Boarding and in Cruise: the right item is shown, the other two are not, the tag and any damaged look are right, the manifest line is right.

With lag (100 ms / 2 percent, then 200 ms):
- [ ] A dent on the host shows the damaged look on the client within a moment, and back to intact after a restart. No double dent sound.

Try to break it:
- [ ] Leave it at the bag drop and launch: forfeit 400 once. Throw it out of the rear door: lost overboard 500 once, Kowalski's "My <item>! Where is my <item>?!" once.
- [ ] Swap with `Oversize` while a player holds the old item or stands on it; strap the old item, then try.
- [ ] Set `bOversizeOwnerFrets` off on `DA_Mission_Mixed`: no want, walk, wait or verdict for her; dent -8 and loss -25 still apply.
- [ ] Canoe stand spot: with the canoe against the aft wall or the rack, does she reach a spot or give up cleanly ("I can't get near it!", once a flight)?
- [ ] Press the horn with a passenger asleep or Furious and one waiting at the pad: only the belted ones lose the 5.
- [ ] A level with no oversize items, or a saved roster without `O-01` on P-03: no crash, no stuck want.

## Design calls

**Kept from 17 Dec 2026 [Claude]:**
1. Unload and shore leave run **at the same time** (the Cargo Unload phase with shore leave inside it, shown as
   "Turnaround"), not one after the other; no new phase value.
2. One passenger travels with their freight and frets (Must); one oversize bag is cargo (Should).
3. The checklist is the union, six buttons. One boarding window (now 220 s, economy).
4. Money targets: about 1.6x a single run's best net, the best pay per minute of the three.
5. Mixed contracts are marked "CREW OF 2+ RECOMMENDED"; the solo contract is 2 passengers and 2 crates.

**Superseded on 19 Dec 2026:** the merged `Lvl_Shuttle` (now: `Lvl_PassengerRun` gets the cargo kit); the cargo net and
its bulge (now: bulkhead A); the 240 s placeholder (economy: 220 s); the Turnaround flip board as a Must (now: HUD lines,
the post Should, a board Could); money target 3, splitting must pay more for a pair (now: M13, it pays in time);
`OwnedCrateId` on the passenger manifest (now: `FreightId` on the roster, like `BagId`).

**Made on 19 Dec 2026 [Claude]:**
1. No new level: the mixed run plays in `Lvl_PassengerRun` with the cargo kit copied in; `Lvl_CargoRun` stays the cargo
   level; one level for all runs waits for the contract board.
2. Two run-type gates: items a run doesn't carry go to the ground crew at MissionStart; CARGO STRAPS only on runs that
   carry cargo.
3. Three crates (Small, Fragile, Heavy), four passengers, four bags; the fourth crate only as economy's package.
4. Turnaround details: a signature stops the dock clock and its fee; shore leave owns its 300 s clock; the run moves on
   when both halves are done; Depart works in the Turnaround with the shore leave depart rules.
5. The fretter is Mr. Vandersnoot (1B) with the Fragile C-03; three triggers (dent, a 30 cm slide while loose, a 50% roll
   once per flight); Reassure works only on a strapped, undented crate; ignored 20 s he walks to it; the sign keeps him
   seated (he rings instead); at the receipt +10 intact or Furious.
6. The current ship's rules apply to him unchanged: he blocks CYCLE, knocks at a sealed inner door, can be jettisoned by
   the lever (wrongful jettison, expensive), is first out in a blowout.
7. The oversize owner is Bev Kowalski (P-03) and frets like a freight owner; the item goes to the DELIVERIES pad; the
   PICK-UP pallet is Could.
8. Both halves are shown on the HUD (Must) and the post (Should).
9. A solo player on a Mixed run gets the small contract when it is built (Should); the full contract with x1.25 timers
   until then.

## Open questions for Jake

None blocking; every call above can be changed. Things Jake may want to look at when he is back:
- Is it all right that a passenger checking on his crate can be put out by the Express Disembarkation lever? (Built
  rules make it a wrongful jettison: refund plus 150 or 500.)
- Mixed runs can only be started with the debug command or the game mode setting until the contract board exists
  (`Docs/RewardLoop_Plan.md` section 2). Fine for milestone 5 playtests in the editor.
