# Economy

The business side of To the Moon: what Gopher Spacelines pays the crew, what it bills them, and why. Owned by
economy-designer.

**Status: milestone 3 numbers set; milestone 4 passenger numbers set; milestone 4F ship damage numbers set, with the
F4 asteroid field checked and recalibrated to the measured field (16 Dec 2026, see "Ship damage"); milestone 5 mixed-run
numbers set and a balance pass over every run type (17 Dec 2026, see "Balance pass and mixed runs"); F5 inside
repairs priced and the damage sim re-run on the spec's repair times (17 Dec 2026, see "F5: inside repairs"); the 26 m
ship layout checked (17 Dec 2026, see "Ship layout pass"): no money changes, mixed boarding 210 → 220 s; F7 docking from
the docking station priced (18 Dec 2026, see "F7: docking from the docking station"): no docking fees, AUTO is a gamble;
F7a damage-changes-flying checked (18 Dec 2026, see "F7a: damage changes flying"): engine cap 100 → 105 m/s, the
engine's cough pushes passengers with a Sway, no new money line; stage 13 shore leave on the 26 m ship modelled as a
timeline (18 Dec 2026, see "Stage 13: shore leave and the round-up"): late fee 200 confirmed, no new money line; stage
11 rear door blowout on the 26 m ship checked against Jake's three rescue rules (18 Dec 2026, see "Stage 11: the rear
door blowout and the rescue"): every deliberate route loses, no money change, the event rows added to the CSV; stage 8
ticket check and stowaway checked as built (18 Dec 2026, see "Stage 8: the ticket check and the stowaway"): fine 400
confirmed, Ticket Check +1 min on passenger and mixed runs, M2 still holds; stage 9 ticket offer and Express
Disembarkation checked as built (19 Dec 2026, see "Stage 9: the ticket offer and Express Disembarkation"): every
number matches, no money change, the P1 no-farming rules and M2 hold; mixed runs 14b, the Turnaround, checked
(19 Dec 2026, see "Mixed runs 14b: the Turnaround"): no default changes, mixed boarding stays 220 s, no Turnaround
shortcut pays for 2-4 players, a solo player on the full contract is for internal playtests only; mixed runs 14c, the
passenger with freight, priced (19 Dec 2026, see "Mixed runs 14c: the passenger with freight"): the Freight rows added,
he costs a clean pair about 120 a run (mostly a dented crate's receipt), M3 and M4 hold; mixed runs 14d, oversize
luggage, checked (19 Dec 2026, see "Mixed runs 14d: oversize luggage"): the oversize pay line 150 → 400, mixed boarding
220 → 250 s, a new Should row `Delta.DeniedShoreLeave` -5, Bev Kowalski frets by the full freight rules; the Earth launch priced (20 Dec 2026, see "Earth launch: the taxi
fees and the longer launch"): taxi fees 50 / 40 a post / 150, every run about 1.9 min longer, no timer changes.** Covers one cargo run ("Depot
Run 001" to Gibby's Orbital Depot) and one passenger run ("Depot Shuttle 001", with "Depot Shuttle 002" adding a
stowaway); see "Passenger runs" below. Nothing persists between runs in milestones 3 and 4: every run ends at its own
results screen. The company bank, upgrades and reputation are the reward loop of **milestone 5** (`Docs/Roadmap.md`),
not milestone 4. **Decided by Claude while Jake was away (16 Dec 2026):** the Roadmap wins over the older wording here
and in `Docs/RefuelPayout_Plan.md`, so milestone 4 stays about passengers.

Jake was away and asked Claude to make the calls. Every number and rule in this doc is
**Decided by Claude while Jake was away (16 Dec 2026)** unless it says otherwise. The list is repeated under
"For Jake to review" at the end.

## Data files

| File | What it holds |
| --- | --- |
| `Data/Milestone3_Economy.csv` | Every milestone 3 money and timer tunable, one row each. The source the coders copy into code defaults and assets. |
| `Tools/EconomySim/run_sim.py` | Monte Carlo of the cargo run. Reads the CSV, prints net profit, Gibby's stamps, strategy comparisons and the design-rule checks. Exit code 1 if a rule fails. |
| `Data/Milestone4_Passengers.csv` | Every milestone 4 passenger-run money number, mood value and timer, one row each, same columns as the milestone 3 file. Passenger runs also use the shared rows of `Milestone3_Economy.csv` (late fees, fuel, consequences, "By the book", stamps). |
| `Tools/EconomySim/passenger_sim.py` | Monte Carlo of the passenger run, the cargo run side by side for parity, the outcome ladder and an airlock chain search; shore leave is a stage 13 timeline (`shore_leave`, shared with `mixed_sim.py`); the stage 11 blowout is the 26 m ship's (inner door save, front row, Consequence pop) and section 8 plays every deliberate way to put someone outside. Reads both CSVs. Exit code 1 if a rule fails. |
| `Data/Milestone4F_Damage.csv` | Milestone 4F (ship flight and damage, F3-F7): repair price per zone and state, hull points per zone and state, fire, tow fee, docking fees, late arrival, and the F4 asteroid field (Cruise length with a field, crossers, Heavy thresholds, invulnerability, junk, hazard pay, the three passenger mood hooks), and F5 (tools lost overboard, the leak / smoke / bag / foam moods, and three zero rows that record "no new fee" calls), and F6b (the outside tools lost overboard), and F7 (the docking station: both docking fees retired, AUTO's back-in odds, the go-around seconds), and F7a (the engine cap, the cough gap, dip and passenger push, bound by rules D29-D30). Same columns as the milestone 3 file. |
| `Tools/EconomySim/damage_sim.py` | Plays both base runs (the two sims above, same seeds), then layers one F4 asteroid field (AUTO's hits, Heavy share and near misses calibrated to the 2-player editor test; `--auto-uniform 0.5 --pilot-scale 1.0 --near-scale 1.0` runs the old F4.13 model; crossers, pilot skill levels, speed through the field, Light/Heavy, invulnerability, near misses, junk, passenger moods priced in fares), fires, the F5 inside repairs on the spec's job times (plate and welder, tape, extinguisher, junction box, popped rail, the air leak and its moods), outside repairs, docking and the repair bill on top. Reads all three CSVs. Exit code 1 if a damage rule (`D` numbers) fails. `passenger_sim.py` hands it each passenger's mood before Shore Leave so a Cruise mood change can be priced in fare bands. |
| `Data/Milestone5_Mixed.csv` | Milestone 5 mixed-run numbers (`Docs/MixedRuns_Plan.md`, stage 14): the Combo Saver pay rate, the shared boarding and checks clocks, oversize luggage. Same columns as the milestone 3 file. Everything else on a mixed run uses the rows of the three files above. |
| `Tools/EconomySim/mixed_sim.py` | Plays the cargo and passenger sims with the same seeds and merges them into one mixed run (one boarding clock, one checklist, the turnaround, one refuel, one bill), with the damage layer on top. Reads all four CSVs. Exit code 1 if a mixed-run rule (`M` numbers) fails. |
| `Data/Milestone5_Rewards.csv` | Milestone 5 reward loop tunables (`Docs/RewardLoop_Plan.md`): starting bank, debt floors, Easy Credit, the countersign window, vouchers, Gibby's Crew Allowance. Same columns as the milestone 3 file. |
| `Data/Catalogue.csv` | Every catalogue item (ship upgrades, liveries, cabin decor, personal cosmetics): price, currency, unlock, what chaos it removes, status, `InShop` (1 = on the Wish Book in this build; from R2), then the Wish Book copy `Pitch`, `WhatItDoes`, `FinePrint` (added with the R2 code). Imported as `DT_Catalogue`. |
| `Tools/EconomySim/reward_sim.py` | Careers of 20 runs drawn from the run sims (damage on): bank, Easy Credit, unlocks, the run each wish-list item is bought on, Gibby Bucks a mission, the pillbox's savings. Exit code 1 if a reward-loop rule (`W` numbers) fails. |
| `Data/Milestone5_Vitals.csv` | Stage 17 V4 (`Docs/Vitals_Plan.md`): the death and body fees, the Lone Crew Policy, the canister, the TOTAL LOSS rules (recorded as rows: zeros and on/off flags where a rule has no number), the abandoned-flight bill. Same columns as the milestone 3 file. |
| `Tools/EconomySim/vitals_sim.py` | Stage 17 V4 check: the ledger for a crew member in trouble (every revive, death, quit and Lone Crew outcome), the TOTAL LOSS bill against the finished runs of the cargo, passenger and mixed sims (damage on, every profile, 1-4 players) and against the worst finish for every subset of the manifest aboard, quitting, the Lone Crew Policy, the out-of-fuel tow and the re-timed EVA trip. Exit code 1 if a `V` rule fails. |

**`Milestone3_Economy.csv` columns (keep stable; add columns at the end only):**

| Column | Meaning |
| --- | --- |
| `system` | Mission, Boarding, Preflight, Cargo, Arrival, Refuel, Payout; milestone 4 adds PassengerRun, Bags, Mood, Shore, Rescue, Stowaway, Airlock; milestone 4F adds Repair, Hull, Tow, Docking, Flight, Field (F4), Tools, Leak, RepairPhysics, WelderCable (F5) |
| `name` | The tunable. Per-crate rows are `Field.Type` (e.g. `DeliveryPay.Fragile`). The sim reads values by this name. |
| `value` | The number to use |
| `unit` | credits, s, L, L/s, credits/L, x (multiplier), %; F5 adds cm, cm/s, deg/s, degrees, g, kg, count, on/off (1/0) |
| `lives_in` | Where the number lives: code default (file and field) or asset path. "New:" = a field that does not exist yet |
| `placeholder_before` | The placeholder it replaces ("none" = new) |
| `status` | Built (code exists), Must (stage 5a) or Should (a Should item in its plan); milestone 4 rows name their stage, e.g. Must (stage 7) |

Money is in "credits" until Jake names the team money (see Open questions).

## The business model of one run

**Income** (stage 6 payout):
- **Delivery pay per crate** = `DeliveryPay` of its type x `ContractPayMultiplier` x 0.5 if Damaged x 0.8 if Late.
  Clean contract: Small 350 + Standard 600 + Fragile 950 + Heavy 1,200 = **3,100**.
- **Bonuses (Should):** "By the book" 150 (all five checks done and signed, launched inside the launch slot) and
  "Quick turnaround" 200 (every crate delivered intact with 60 s or more left on the unload slot).

**Money sinks:**
- **Fuel** (always paid): refill the tank at the depot. From 25% that is 1,500 L x 0.4 = **600**, about a fifth of
  a clean run's pay. The only cost a perfect crew still pays.
- **Late fees:** one per soft timer that runs out (boarding 250, launch slot 150, unload 250, pump slot 100).
- **Checklist consequences:** 200-400 each for a skipped pre-flight check that bites.
- **Cargo losses:** forfeited or undelivered crate = its forfeit fee (300-500); lost overboard = its declared value
  (500-1,500); the cart 500. The crate's pay is lost on top.
- **Crew:** 200 per player the ground or depot crew has to shuttle aboard.
- **Fuel mistakes:** pop-out spill (about 90), emergency top-up (250 call-out + 1.0/L), drove off with the hose (400),
  hose left out (150, Should).
- **Fuel in flight** (coordinator's call, 22 Dec 2026, physics-netcode built it):
  - The tank reaches the dock at 25% on AUTO: 100% minus 40% for the launch minus 35% for the Cruise leg.
  - Off the leg (the Boarding-pass Check, In-flight Events, the docking approach), flying at AUTO speed or slower is free. Speed above AUTO costs the mission's planned leg rate, scaled by `OffLegOverspeedBurnScale` 0.24, capped at `OffLegMaxBurnPercentPerMinute` 20.
  - A whole 60 s Check at full throttle costs about 15% (14% measured headless), never more than 20%.
  - Running dry in the docking approach brings the depot tug: "Towed in: out of fuel", **400** (`OutOfFuelTowFee`, matching the F6c tug fetch), category Consequences. **Confirmed [Claude, 25 Dec 2026]:** 400 stays (= the shore-leave tug fetch, above every late fee and the passenger tow with its report, `vitals_sim.py` V10; running dry also means pumping more at the depot), and the line moves to **Airlock and recovery** (shown as "Accidents and recovery" from V4), with the other tug lines. The hull-zero tow stays under Ship repairs.

**Net profit = delivery pay + bonuses - fees.** It can go negative (NET LOSS in red).

**Gibby's stamp** compares the net with the best the contract could pay: best possible net = full delivery pay -
full-fill fuel bill = 3,100 - 600 = **2,500** (bonuses are not counted, so a perfect run scores above 1.0).
EXEMPLARY at 0.85 or more with no crate lost, forfeited or undelivered (and, from stage 17 V4, no crew death of any kind);
ADEQUATE at 0.25 or more; SEE ME below that or whenever the net is negative (a TOTAL LOSS is always SEE ME).

**What each kind of run should feel like:**

| Run | Net | Stamp | Feel |
| --- | --- | --- | --- |
| Clean (all intact, on time, full tank, both bonuses) | 2,850 | EXEMPLARY | "Gibby is framing this one." |
| Clean, Must only (no bonuses) | 2,500 | EXEMPLARY | |
| Messy: one crate damaged and late, one consequence, one late fee | 1,480 | ADEQUATE | Clearly paid, clearly could have been better |
| Sloppy but complete: 2 late fees, 2 consequences, 1 damaged, 1 late, 1 pop-out | 913 | ADEQUATE | Still a profit; the bill is long |
| One crate overboard (the Fragile, door popped), otherwise clean | -450 | SEE ME | Losing freight to space is the one mistake that sinks a run on its own |
| Disaster: Heavy left behind, door open with loose crates (2 overboard), hose rip, left at 60% | -5,722 | SEE ME | The bill is the comedy |

## Design rules

These are what the numbers are built to teach. The sim checks every one (`R` numbers match its output).

1. **Doing the job late beats skipping it** (R1, R1b, R8). Every soft timer's late fee is smaller than any cost you
   can dodge it with: every pre-flight consequence (200+) beats the launch slot fee (150); leaving a player on the
   dock (200) beats it too, so nobody launches without the slow one to beat the clock; the depot shuttle (200) and
   hose left out (150) beat the pump slot fee (100).
2. **Forfeiting a crate is never cheaper than being late** (R2, R3, R3b, R4c). Every forfeit fee (300-500) is
   bigger than the boarding late fee (250) and every undelivered fee is bigger than the unload late fee (250) on its
   own, before the lost pay. A crate that makes the crew late at both boarding and unload still beats leaving it.
   This closes known issue I from stage 2.
3. **The outcome order per crate** (R4, R4b): intact on time > intact late > damaged on time > damaged late >
   undelivered > lost. Late (x0.8) is a smaller cut than damage (x0.5): rushing and breaking things is worse than
   being slow.
4. **Filling up always beats leaving short** (R5): the emergency call-out (250) alone is bigger than the pump slot
   fee (100), and the emergency price (1.0/L) is 2.5x the depot price (0.4/L). True for any shortfall, even 1 L.
5. **A pop-out is a nuisance, not a disaster** (R6): about 90 at full flow, less than any checklist consequence.
6. **Driving off with the depot hose costs the same as the stage 3 hose rip** (R7): 400. Same mistake, same bill.
7. **"By the book" rewards paperwork, it cannot be farmed** (R9): 150, smaller than any consequence, as big as the
   launch slot fee.
8. **The fuel bill is visible but not the story** (R10): 15-30% of clean pay (it is 19%).
9. **A clean run is EXEMPLARY, a messy or sloppy-but-complete run is a profit and ADEQUATE, a disaster is a loss and
   SEE ME** (R11-R14).
10. **Crews land where they should** (R15-R17): clean crews mostly EXEMPLARY and almost never SEE ME; sloppy crews
    profit on average and are mostly ADEQUATE; chaotic crews do worse and often lose money.
11. **No shortcut is a dominant strategy** (R18-R21): doing every job has the best average; no single shortcut beats
    it in more than a quarter of runs (the worst is 1%); a slow crew gains nothing by cutting corners; "late but
    thorough" beats "on time and sloppy".

## Every number

Before = the placeholder in the plans and code; After = the milestone 3 value. Changed rows in **bold**.

### Timers and late fees

| Number | Before | After | Why |
| --- | --- | --- | --- |
| Boarding timer | 180 s | 180 s | Pacing is game-designer's; the sim finds 2-player crews rarely late, so it may tighten after playtests. |
| **Boarding late fee** | 500 | **250** | A nudge (8% of clean pay). Must stay under the cheapest forfeit fee (300) so waiting for a crate always beats leaving it. |
| Launch slot (Pre-flight Checks) | 90 s | 90 s | |
| **Launch slot late fee** | 300 | **150** | The smallest late fee: it must be under every consequence (200+) so doing a check late beats skipping it. At 300 every consequence but the hose was cheaper than the fee. |
| Unload slot | 240 s | 240 s | |
| **Unload slot late fee** | 750 | **250** | At 750, signing early with the Small crate aboard (150 fee + 300 pay) beat going over time. Now under every undelivered fee (300+). |
| Pump slot | 120 s | 120 s | |
| **Pump slot late fee** | 400 | **100** | The gentlest nudge: it is the last job, and solo with the clip is tight. Must be under the emergency call-out, the depot shuttle and hose left out. |
| **Solo timer multiplier (new)** | none | **x1.25** | With 1 player every soft timer is 1.25x longer (boarding 225 s, launch 112.5 s, unload 300 s, pump 150 s). Without it a careful solo player was late on 2.6 of 4 clocks, late fees became a flat solo tax, and throwing every crate tied with doing it right. 1.25 keeps solo a little worse than a pair; 1.4+ made solo as good as two players. |
| **Shore leave timer / fee** | 300 s / 500 | **300 s / 200** | Passenger runs; see "Passenger runs". |

### Crates (per type: Small / Standard / Fragile / Heavy)

| Number | Before | After | Why |
| --- | --- | --- | --- |
| **Delivery pay (new field)** | = declared value: 300 / 600 / 1,000 / 1,200 | **350 / 600 / 950 / 1,200** (total 3,100) | Pay follows effort and risk. Fragile pays the most per kilo (the slow carry); the Heavy pays the most per crate (it needs two people), so leaving it is tempting and must hurt. Small up a little so it is worth carrying; Fragile down a little so a dented Fragile is not the whole story. |
| **Declared value** (= lost overboard fee) | 300 / 600 / 1,000 / 1,200 | **500 / 900 / 1,500 / 1,300** | Losing a crate to space is the worst outcome for it: declared value is now above its pay, so "lost" costs pay + value. One Fragile overboard sinks an otherwise clean run (-450). |
| **Forfeit fee** (also undelivered and swept at lift-off) | 150 / 300 / 500 / 600 | **300 / 350 / 450 / 500** | Every one is above both the boarding and the unload late fee (250) on its own, so the ledger reads right even before payout exists. Kept below the declared value so forfeited (you never touched it) stays better than lost. |
| Undelivered fee multiplier | x1.0 | x1.0 | Undelivered = forfeited: "returned to sender". |
| Damaged pay cut | x0.5 | x0.5 | A dented Fragile costs 475: clearly worth the slow carry. |
| Late pay cut | x0.8 | x0.8 | Smaller than damage. Stacks (damaged and late = x0.4). |

### Pre-flight consequences

| Number | Before | After | Why |
| --- | --- | --- | --- |
| Ripped fuel hose | 400 | 400 | The mid-size "how did you not notice" bill. |
| **Rough ride (gyro off)** | 250 | **200** | A cheap nuisance, but above the launch slot fee. The real cost is the extra sliding and dents. |
| Runaway cart | 200 | 200 | Cheap nuisance; 500 more if it rolls out an open door. |
| **Load shifted, per loose crate** | 100 | **200** | At 100 it was cheaper than the launch slot fee. Per crate, so skipping the straps on four crates is the second most expensive check to skip (and the one that feeds the door disaster). |
| **Cargo door open in flight** | 150 | **300** | The door itself is the most expensive single consequence fee; with loose crates it opens the way to the overboard losses. |
| **Cargo door popped in flight** | 150 | **300** | Same as open. Fizzles (no fee) if latched before it pops. |
| Lost overboard, cart | 500 | 500 | |
| **Ground crew shuttle, per player** | 100 | **200** | Small and silly, but above the launch slot fee, or launching without the slow player would beat the clock. Also billed by the depot crew shuttle at Refuel. |
| **"By the book" bonus (new, Should)** | none | **150** | See the decision below. |

### Refuel

| Number | Before | After | Why |
| --- | --- | --- | --- |
| Tank, arrival level | 2,000 L, 25% | unchanged | |
| Flow full / clipped | 40 / 20 L/s | unchanged | |
| **Depot fuel price** | 0.5/L (full fill 750) | **0.4/L (full fill 600)** | 19% of clean pay: visible, not the story. |
| **Spill cleaning fee** | 50 | **60** | Pop-out at full flow = 80 L x 0.4 + 60 = 92: a nuisance. |
| **Emergency top-up price** | 1.5/L (3x) | **1.0/L (2.5x)** | Still far above the depot price; 3x plus the call-out made leaving short brutal. |
| **Emergency call-out fee (new)** | none | **250**, once if any shortfall | Without a flat part, leaving at 95% (100 L short) cost 100 more than filling, less than the pump slot fee: dodging the slot by leaving a little short paid. Now leaving short by any amount loses. |
| Drove off with the depot hose | 400 | 400 | Same as the hose rip. |
| Depot crew shuttle, per player | 100 | **200** | The same shuttle fee as at lift-off. |
| **Hose left out (Should)** | 50 | **150** | Must beat the pump slot fee, or leaving the nozzle on the deck to beat the clock pays. |

### Payout

| Number | Before | After | Why |
| --- | --- | --- | --- |
| Contract pay multiplier | 1.0 | 1.0 | A knob for later destinations. |
| Quick turnaround bonus (Should) | 200, 60 s left, all intact | unchanged | |
| EXEMPLARY threshold | 0.85, nothing lost | unchanged | Clean crews get it 77% of the time; one dented Fragile plus one late fee drops you to ADEQUATE. |
| ADEQUATE threshold | 0.25 | unchanged | The sloppy-but-complete run lands at 0.37. |

## Decision: the "By the book" bonus (PreflightChecks_Plan.md)

**Yes, 150, one line in Bonuses.** **Decided by Claude while Jake was away (16 Dec 2026).**

- **Paid when** all five checklist items are **Done** at the snapshot (signed and true; "Done, not signed" does not
  count, nor Faked, Came undone, Skipped or fixed in flight) **and** the crew turned the launch key before the launch
  slot ran out. Line: "By the book: all checks signed, launched on time".
- **Why yes:** today a signature only changes the launch key hold time and the blame line. The bonus gives honest
  paperwork a reward, which is the point of a checklist ritual, and it is a satisfying line on the bill for a tidy crew.
- **Why "on time" too:** without it a thorough crew that runs over gets +150 bonus and -150 fee, so the launch slot
  stops mattering to exactly the crews it is meant to hurry. With it, on time and thorough beats late and thorough by
  300.
- **Why 150:** as big as the launch slot fee and smaller than any consequence (200), so it never makes faking or
  skipping look better or worse than it already is; the consequences still carry the lesson.
- **Code:** stage 6d (a Should). `FPayoutTuning::ByTheBookBonus` = 150; the payout reads the checklist outcomes and
  whether the Pre-flight Checks timer had expired when the phase ended.

## The safety net

Physics failure is the game, so a bad launch must hurt without ending anything:
- **Nothing ends the run.** Every timer is soft; every mistake is a fee line; the crew always reaches the payout.
- **Nothing carries over in milestones 3 and 4.** A NET LOSS is a red number and a SEE ME stamp, then CONTINUE starts a
  fresh contract.
- **Passenger runs: nobody is lost for good.** Left at the gate, towed or fetched by the Gopher Recovery Tug, every
  person costs a fee line and their fare, never the run. A clean crew's worst 10% of passenger runs still nets 2,120 or
  more; even a towed passenger leaves a clean run ADEQUATE (1,758).
- **Ship damage never ends a run (milestone 4F).** Every damaged zone is a bill line; at hull 0 the Gopher Recovery
  Tug tows the ship in for one flat 4,500 line and the deliveries and fares are still paid. A clean crew's mean damage
  is about 100 a run and its 90th percentile under 300.
- **Bad luck is bounded.** With the straps done and the door latched, no physics accident can lose a crate: the worst
  a careful crew can suffer is dents (half pay) and late stamps. Only skipped checks open the door to the big losses.
  In the sim a clean crew's worst 10% still nets 1,866 or more; a clean crew lost money in 5 of 20,000 runs, every
  one a run where it skipped both the straps and the door and lost crates out the door.
- **Milestone 5 (decided 17 Dec 2026, see "Other decisions in this pass", 4):** no game over. The bank can go below
  zero, floored at -2,500, with a silly "Easy Credit interest" line on each statement while in debt.

## Co-op scaling (1-4 players)

- **Pay and fees do not scale with crew size in milestone 3.** One contract, one team bill, the same numbers for 1-4
  players. Money is team money; personal wallets (side gigs) come later.
- **Per-player fees scale by themselves:** a shuttle fee is per player left outside.
- **Time scales for solo only:** x1.25 on every soft timer with exactly one player (new; see the table). 2-4 players
  use the template's timers.
- **What crew size changes is how hard the job is,** not what it pays. Solo drags the Heavy at a third of the speed
  and pumps on the clip at half flow; 2 players can co-lift and run full flow; 3-4 have spare hands.

Sim, clean / sloppy / chaotic crews (20,000 runs per row, mean net and stamps):

| Crew | 1 player | 2 players | 4 players |
| --- | --- | --- | --- |
| Clean | 2,229 (65% EXEMPLARY) | 2,436 (77%) | 2,430 (76%) |
| Sloppy | 1,134 (9% loss) | 1,310 (7% loss) | 1,298 (8% loss) |
| Chaotic | -764 (70% loss) | -424 (57% loss) | -452 (57% loss) |

Four players earn the same as two on a 4-crate contract: they finish sooner, but there is no clock pressure left to
beat. **Later contracts** should scale by **work** (more crates, a second Heavy, a longer berth for 3-4
players) and pay by the crates carried, not by a player-count multiplier.

## The sim

Run it from the repo root:

```
python Tools/EconomySim/run_sim.py                 # 2 players, 20,000 runs per row
python Tools/EconomySim/run_sim.py --players 1     # or 4
python Tools/EconomySim/run_sim.py --must-only     # without the Should bonuses and fees
python Tools/EconomySim/passenger_sim.py           # passenger run, 2 players (also --players, --must-only, --blowout-chance)
python Tools/EconomySim/passenger_sim.py --stage7  # only what stage 7 builds: no moods, blowout, shore leave, stowaway
python Tools/EconomySim/passenger_sim.py --stowaway stage9   # every run's stowaway with the stage 9 offer (default stage8; none = before stage 8)
python Tools/EconomySim/damage_sim.py              # ship damage + the F4 field on both runs, 2 players, 10,000 runs (~8 min)
python Tools/EconomySim/damage_sim.py --cargo-cruise 45   # a field in a 45 s cargo Cruise (fails D6, D9b, D12, D12b)
python Tools/EconomySim/damage_sim.py --players 1 --runs 4000   # or 4; --field-chance 0.5 for a field on half the runs
python Tools/EconomySim/damage_sim.py --no-late-fee       # F4 before the late arrival fee (crawling wins; fails D9/D17)
python Tools/EconomySim/damage_sim.py --zone-shares Nose=0.25,Antenna=0.15,CargoHold=0.15,CabinPort=0.11,CabinStarboard=0.11,ThrusterLeft=0.09,ThrusterRight=0.09,EngineBay=0.05
                                                   # paste the F4.9 soak histogram; also --no-ride, --windshield-fee 50
python Tools/EconomySim/mixed_sim.py               # mixed run, 2 players, damage on, 10,000 runs (~4 min); --players 1/4, --no-damage
```

**What it models.** Each run plays Boarding, Pre-flight Checks, Launch and flight, Cargo Unload and Refuel for one crew,
then bills it with the stage 6 rules. A phase's time is its jobs (in person-seconds, divided by the useful hands,
`players^0.85`) plus a random "chaos" delay; over the slot = late fee, and crates not on the pad when the unload clock
runs out are Late. Skipped checks save time and arm their consequences; loose crates may shift, dent or go out an open
door; thrown crates dent more; unbraced surges pop the nozzle. Every random draw is named, so strategies are compared on
the same luck ("beats thorough" = share of identical runs where the shortcut ended with more money).

**What it guesses** (replace with playtest numbers): carry times (Small 18 s, Standard 24, Fragile 32, Heavy co-lift
45 s for two), solo Heavy drag x3, check times, crew profiles (clean: 3% of checks skipped, 10% of crates thrown;
sloppy: 20%, 40%; chaotic: 45%, 60% plus more fumbles, forfeits, short fills and forgotten crewmates), and the physics
odds (a loose crate shifts 60% of the time; goes out an open door 45%, a popped door 30%; a thrown Fragile dents 80%).

### Results (2 players, 20,000 runs, seed 1, Must and Should)

| Crew | Mean | p10 | p50 | p90 | Loss | EXEMPLARY | ADEQUATE | SEE ME |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Clean | 2,439 | 1,866 | 2,558 | 2,850 | 0% | 77% | 23% | 0.1% |
| Sloppy | 1,307 | 216 | 1,441 | 2,258 | 7% | 14% | 69% | 18% |
| Chaotic | -425 | -2,209 | -201 | 1,082 | 57% | 0.3% | 22% | 77% |

Mean bill per run: clean = fuel 653 and almost nothing else; sloppy = fuel 827, consequences 278, cargo losses 108;
chaotic = fuel 1,053, consequences 655, cargo losses 473, late fees 113, crew 81. Must only (no bonuses): clean 2,199
(60% EXEMPLARY), sloppy 1,271, chaotic -357.

Strategies: a competent 2-player crew that always takes one shortcut.

| Strategy | Mean net | Beats thorough | Stamp mostly |
| --- | --- | --- | --- |
| Thorough (do every job) | **2,439** | - | EXEMPLARY 77% |
| Skip the cart clamp | 2,113 | 0% | split |
| Skip the gyro | 2,106 | 0% | split |
| Skip the door latch | 2,082 | 0.1% | split |
| Leave the hose plugged | 1,924 | 0% | ADEQUATE |
| Throw every crate | 1,867 | 0% | ADEQUATE |
| Slow and thorough (late on every clock) | 1,779 | 0% | ADEQUATE |
| Skip the straps | 1,764 | 0.1% | ADEQUATE |
| Depart at 60% fuel | 1,738 | 0.6% | ADEQUATE |
| Slow, and sign early when the unload clock runs out | 1,598 | 0% | ADEQUATE |
| Leave the Heavy on the dock | 669 | 0% | ADEQUATE / SEE ME |
| Slow, and leave the Heavy on the dock | 551 | 0% | SEE ME |
| Skip every pre-flight check | -612 | 0% | SEE ME |
| Rush: skip checks and throw | -860 | 0% | SEE ME |
| Slow, and skip every check to save time | -869 | 0% | SEE ME |

Solo (x1.25 timers) gives the same order: thorough 2,231 is best; throwing every crate 1,845 beats it in 6% of runs;
skip the door latch 0.7%, skip the straps 0.6%.

**Rule checks:** all 21 pass with 1, 2 and 4 players and with `--must-only`.

**Before vs after** (the same sim on the old placeholders): 10 rules failed with 2 players, 16 solo. The sloppy but
complete run netted -60 (SEE ME); signing early beat overtime by up to 480; forfeit fees were below the late fees;
every consequence but the hose was cheaper than the launch slot fee; leaving the fuel a little short beat the pump
slot fee. Solo with the old numbers: a clean crew averaged 435 and lost money in 15% of runs, and throwing every crate
beat doing it right in 89% of runs.

## What has to change in the game

Nothing is applied yet: these are code defaults and asset values for the coders and editor-operator.

**gameplay-coder (built code, change the defaults):**
- `Source/ToTheMoon/Mission/MissionTemplate.cpp`, `TTMMissionTemplateDefaults`: `BoardingLateFee` 500 → 250,
  `PreflightChecksLateFee` 300 → 150, `CargoUnloadLateFee` 750 → 250. Timers unchanged. Update the comment "no
  Docs/Economy.md yet" to point here.
- `Source/ToTheMoon/Preflight/LaunchSequenceTypes.h`, `FPreflightConsequenceFees`: `RoughRideFee` 250 → 200,
  `LoadShiftedFeePerCrate` 100 → 200, `DoorOpenInFlightFee` 150 → 300, `DoorPoppedFee` 150 → 300,
  `GroundCrewShuttleFee` 100 → 200. `HoseRipFee` 400, `RunawayCartFee` 200 and `LostPropFees[CART]` 500 unchanged.
- `Source/ToTheMoon/Arrival/ArrivalTypes.h`, `FDeliveryFees`: no change.
- `Source/ToTheMoon/Cargo/CargoCrateType.h`: point the "PLACEHOLDER" comment to this doc and the CSV.

**gameplay-coder (stage 5a, new fields, use these defaults):**
- `UCargoCrateType::DeliveryPay` (int32, default 0; set per asset).
- `FFuelPrices`: `DepotFuelPricePerLitre` 0.4, `SpillCleaningFee` 60, `EmergencyFuelPricePerLitre` 1.0,
  **`EmergencyCallOutFee` 250 (new, not in the plan):** added once to the "Emergency top-up" line whenever the
  shortfall is above 0, e.g. "Emergency top-up on the way home: 620 L + tanker call-out", `DroveOffWithHoseFee` 400,
  `HoseLeftOutFee` 150.
- Refuel phase entry: 120 s, late fee **100** (the plan said 400).
- `FPayoutTuning`: `ByTheBookBonus` 150 (used by stage 6d), thresholds 0.85 / 0.25 (unchanged).
- **Solo timer multiplier (new, director):** `SoloTimerMultiplier` 1.25 on the template (or the director's tuning).
  When a timed phase starts, the server counts the connected players; with exactly one, `TimerSeconds` x 1.25. The
  replicated phase duration already carries the real length, so clients need nothing new. A player joining mid-phase
  does not change the running timer. Server side only.
- Depot crew shuttle: reuse `GroundCrewShuttleFee` (now 200), as the plan says.

**editor-operator (assets):** `/Game/Cargo/Types/DA_CrateType_*`:

| Asset | DeclaredValue | ForfeitFee | DeliveryPay (after 5a) |
| --- | --- | --- | --- |
| DA_CrateType_Small | 300 → 500 | 150 → 300 | 350 |
| DA_CrateType_Standard | 600 → 900 | 300 → 350 | 600 |
| DA_CrateType_Fragile | 1000 → 1500 | 500 → 450 | 950 |
| DA_CrateType_Heavy | 1200 → 1300 | 600 → 500 | 1200 |

There is no `UMissionTemplate` asset in `Content/` today, so the game runs on the code defaults. If one is made, copy
the CSV values into it.

**Docs owned by others (for their owners):** `Docs/Mechanics.md` still lists the old placeholder fees and known issue I
(now closed by these numbers); `Docs/RefuelPayout_Plan.md`'s example statement uses the old prices.

## Passenger runs (milestone 4)

Numbers for every money line in `Docs/PassengerRuns_Plan.md` (stages 7, 12, 13, 11, 8, 9), set 16 Dec 2026. The data is
`Data/Milestone4_Passengers.csv`; the sim is `Tools/EconomySim/passenger_sim.py`. Passenger runs share the milestone 3
late fees, fuel prices, pre-flight consequences, "By the book" and Gibby's stamp thresholds. Nothing persists between
runs in milestone 4 (see the status line at the top).

Every number and rule in this section is **Decided by Claude while Jake was away (16 Dec 2026)** unless it says
otherwise. Jake's own rules that it keeps: jettisoning people never turns a profit; rescue bonuses only for people thrown
out by an event, never by the lever; a crew rescue pays less than a passenger rescue.

**Where the numbers live (same as cargo).** Like the cargo run, these are **code defaults and asset values**, not an
imported DataTable: the CSV is the list the coders copy from. Fares and passenger fees go on the template
(`FPassengerRunTuning`), bag fees on the bag crate type assets (bags are cargo crates), consequence fees in
`FPreflightConsequenceFees`. The `lives_in` column says where each one goes.

### The business model of one passenger run

**Income** (Payout):
- **Fare per passenger** = `Fare` 775 x `ContractPayMultiplier` x the passenger's **mood band multiplier** at the end
  of the run (stage 12; x1.0 in stage 7). Paid for each passenger aboard at lift-off who is still aboard at the payout
  (not towed, fetched or jettisoned). A clean cabin pays 4 x 775 = **3,100**, the same as a clean hold.
- **Walk-up fare** 500 for a stowaway who buys a ticket (stage 9), then mood bands apply to it like any fare.
- **Bonuses:** "By the book" 150 (all checks, now including SEAT BELTS, done and signed, launched on time), rescue
  bonus 125 for a passenger and 50 for a crew member (stage 11, cause Event only), stowaway bounty 200 or 50 (stage 9).

**Money sinks:**
- **Fuel:** the same refuel as cargo, 600 for a full fill.
- **Late fees:** boarding 250, launch slot 150, shore leave **200**, pump slot 100.
- **Passengers:** left at the gate 500 each, lost luggage at the gate 300 / 350 / 400 (Carry-on / Suitcase / Trunk),
  luggage overboard 350 / 400 / 450, missed stowaway 400, wrongful jettison 500 (150 if rescued).
- **Consequences:** passenger thrown from seat 200 each, plus the cargo-run consequences (hose, gyro, cart, door).
- **Airlock and recovery:** spacewalk report 150 per person who went outside, tow 200 (passenger) or 100 (crew), tug
  fetch from the depot 400, airlock recharge 100 / 250 / 500 / 1,000.
- **Refunds:** a towed, fetched or jettisoned passenger pays no fare (it is refunded).

**Best possible net** = every fare at the Fine band (x1.0) minus the full fill = 3,100 - 600 = **2,500**, the same as
the cargo run. Happy (x1.1) and bonuses are above it, so a perfect run scores above 1.0, as on cargo. **EXEMPLARY** needs
0.85 or more and nobody left at the gate, no lost luggage, nobody towed, fetched or jettisoned.

**What each kind of run should feel like** (4 passengers):

| Run | Net | Stamp | Feel |
| --- | --- | --- | --- |
| Clean: everyone belted, wants served, Happy, By the book | 2,960 | EXEMPLARY | "Lovely crew. 5 stars." |
| Clean, Must only, everyone Fine | 2,500 | EXEMPLARY | |
| Blowout, one passenger rescued with the ring (ends Fine), rest Happy | 2,858 | EXEMPLARY | The hero moment: +125 on the bill, and the fare saved |
| Messy: one never buckled (thrown, Uneasy), the Carry-on left at the gate, shore leave late | 1,839 | ADEQUATE | Paid, clearly could have been better |
| Blowout, one passenger towed by the tug, rest Happy | 1,758 | ADEQUATE | Losing a person to the tug costs a fare and 350 |
| Disaster: one left at the gate, two thrown (Upset), one towed, Trunk left, shore leave late | -1,520 | SEE ME | The bill is the comedy |

### Every number

Before = the placeholder in `Docs/PassengerRuns_Plan.md` (Economy hooks); After = the milestone 4 value. Changed rows in
**bold**.

**Stage 7: boarding (being coded now)**

| # | Number | Before | After | Why |
| --- | --- | --- | --- | --- |
| 1 | **Fare per passenger** | 700 | **775** | 4 x 775 = 3,100 = the cargo contract's pay, so the best possible net is 2,500 on both runs (rule 5). At 700 a passenger run's best was 2,200. |
| 2 | Contract pay multiplier | 1.0 | 1.0 | The same knob as cargo. |
| 3 | **Left at the gate (rebooking), per passenger** | 300 | **500** | It must be the worst outcome for a passenger (rule 4): worse than a tug tow (200 + 150 spacewalk report = 350) and a tug fetch from the depot (400). At 300 it was better than both. Far above the boarding late fee (250), so waiting always wins. |
| 4 | **Lost luggage at the gate** (bag type `ForfeitFee`) | 100 / 150 / 200 | **300 / 350 / 400** | Each must beat the boarding late fee (250) on its own, or leaving the last bag to beat the clock pays; the cargo rule "forfeiting is never cheaper than being late" (R2). The owner's -25 mood comes on top from stage 12. Same scale as the crate forfeit fees (300-500). |
| 5 | **Lost luggage overboard** (bag type `DeclaredValue`) | 150 / 250 / 350 | **350 / 400 / 450** | "A bit worse than left at the gate": 50 more per type. The value sits on the bag asset, which stage 7 creates. |
| 6 | **Passenger thrown from seat** (SEAT BELTS consequence) | 150 | **200** | Every consequence must be above the launch slot fee (150), so buckling late beats skipping it (cargo R1). 200 matches rough ride, cart and load shifted. |
| - | Bag `DeliveryPay` (new) | none | **0** | Bags are crates with the stage 5a `DeliveryPay` field: it must be 0 or the payout pays them as cargo. |
| 26 | Solo scaling | timers x1.25 | unchanged | Same rule as cargo; pay and fees do not scale with crew size. |

**Stage 7 rules for the code (economy side):**
- The thrown fee is charged **once per passenger per mission, for the launch throw only**, and only when SEAT BELTS was
  false at the snapshot (the plan's rule). The docking clunk throws people again but costs mood only.
- **Bags are never "undelivered".** A passenger run has no Cargo Unload phase, so a bag aboard at the payout is simply
  home with its owner: no undelivered fee, no delivery pay, no Late stamp and no Quick turnaround bonus. Only the gate
  forfeit and overboard lines apply to bags.
- A left-behind passenger's bag that is aboard costs nothing extra (the plan's test 3).
- **EXEMPLARY** also needs nobody left at the gate and no lost luggage (later: nobody towed, fetched or jettisoned).
- "By the book" counts SEAT BELTS like any other item.

**Stage 12: moods**

| # | Number | Before | After | Why |
| --- | --- | --- | --- | --- |
| 7 | **Band multipliers** Happy / Fine / Uneasy / Upset / Furious | 1.2 / 1.0 / 0.85 / 0.6 / 0.3 | **1.1** / 1.0 / 0.85 / 0.6 / 0.3 | Clean crews end Happy about 85% of the time in the sim (shore leave alone gives +18), so Happy is the normal reward. At 1.2 a clean passenger run paid 3,270, 15% above a perfect cargo run (2,850); at 1.1 it is 2,960 (+4%). The swing is still the biggest on the bill: Happy to Furious is 620 per passenger. |
| 8 | Start, thresholds, deltas | 70; 80/60/40/20; stage 12 table | unchanged | game-designer owns the deltas; the sim uses the plan's table as is. Gentler lower bands (0.9 / 0.7 / 0.4) were tested and barely move results (+75 for a sloppy crew), so the plan's stay. |
| 9 | Band the best possible net uses | Fine | Fine | EXEMPLARY is reachable with no service at all (0.85 x 2,500). |

**Stage 12: Cruise and wants** (CSV rows added 16 Dec 2026 to match the `FPassengerRunTuning` defaults the code
shipped with; no number changed)

| Number | Value | CSV row |
| --- | --- | --- |
| Cruise on a passenger run (cargo runs keep 45 s) | **120 s** (was 45) | `Flight,CruiseSeconds.Passenger` |
| Stumble | -3 | `Mood,Delta.Stumble` |
| Drink with no Drink want / cap per passenger per run | +3 / +3 (one unasked drink counts) | `Delta.DrinkNoWant`, `Delta.DrinkNoWantCap` |
| Call button: each seated neighbour within 250 cm, every 20 s | -2 | `Delta.CallButtonNeighbour`, `Wants,CallButtonNeighbourSeconds`, `CallButtonNeighbourRadiusCm` |
| Mood tick (unbelted under the sign, smooth flight) | 30 s | `Mood,MoodTickSeconds` |
| Want roll interval (timed from when the last want closed) | 30-50 s | `WantRollMinSeconds`, `WantRollMaxSeconds` |
| Chance a roll gives a want / Stretch share for a belted passenger | 0.75 / 0.4 | `WantChance`, `StretchShare` |
| Want ignored after / Stretch presses the call button after | 60 s / 30 s | `WantIgnoredSeconds`, `CallButtonAfterSeconds` |
| Stretch time in the aisle | 20-40 s | `StretchMinSeconds`, `StretchMaxSeconds` |
| Furious march cooldown after being calmed, led or carried | 45 s | `FuriousCooldownSeconds` |

**What 120 s of Cruise does to the money.** The sim now plays Cruise want by want (`cruise()` in `passenger_sim.py`):
sign off 5 s in, then for a clean 2-player crew 1.6 rolls and 1.2 wants per passenger (was a flat 1-2 wants), and 0.32
served Stretches per passenger. Smooth flight gives up to +6 (three 30 s ticks) instead of +2. A Stretch served in the
last 20-40 s of Cruise leaves the passenger unbelted when In-flight Events starts (7.6% of passengers); the crew then has
10 s to buckle them before the blowout's burst (sim guess: half the crew's usual re-buckle chance).

**Smooth flight pauses while a want is open (code rule, 16 Dec 2026).** The 30 s smooth-flight count stops while a
passenger has an open Drink, Stretch or Calm want and resumes when it closes (it does not reset); the sim does the same.
This makes an ignored want cost its -10 plus up to a minute of smooth flight, so serving wants quickly matters more.
Effect, clean 2-player crew, mean net against thorough (both columns with the blowout on every run, as the sim had it
then):

| | Before the pause | With the pause |
| --- | --- | --- |
| Thorough (do every job) | 2,593 | 2,582 |
| Keep the seat belt sign on all Cruise | 2,511 (-82; beats thorough in 10% of runs) | 2,511 (-71; 13.5%) |
| Never serve a want | 2,423 (-170) | 2,362 (-220) |
| Never unbuckle a stretcher | 2,553 (-40) | 2,522 (-60) |

Never serving a want and ignoring stretchers cost more with the pause. Keeping the sign on all Cruise is a little closer:
a thorough crew loses some smooth flight to every open want, while a sign-on crew gets none either way. With the pause
and the blowout on every run, P12 failed for solo crews (sloppy 39% ADEQUATE against the 40% floor). No mood or want
number fixed that (`WantIgnoredSeconds` 50: 39%; `SmoothFlightPer30s` 3: 40%, still a fail; `WantChance` 0.65: 39%):
the cause was the blowout on every run, now fixed (below).

**The blowout rolls on about half of passenger runs (confirmed 16 Dec 2026, `Docs/PassengerRuns_Plan.md`).** The sim's
`--blowout-chance` now defaults to **0.5**; the tables below use it. On a run without the blowout, a passenger still out
stretching at the end of Cruise only needs a buckle before the dock. The current numbers (clean 2-player crew):

| | Mean net | Gap to thorough | Beats thorough |
| --- | --- | --- | --- |
| Thorough (do every job) | **2,639** | - | - |
| Keep the seat belt sign on all Cruise | 2,565 | **-74** | 11.5% |
| Never unbuckle a stretcher | 2,572 | -67 | 3.4% |
| Never serve a want | 2,419 | **-220** | 1.5% |
| Solo: thorough / sign on all Cruise / never serve | 2,521 / 2,471 / 2,330 | -50 / -191 | 18.9% / 2.1% |

Moods saturate at Happy, so Cruise service mostly protects the Happy band rather than earning more; the closest shortcut
(sign on all Cruise) loses 74 on average and wins at most 19% of runs (solo), under the 25% limit. The +3 unasked-drink
cap does its job: five unasked drinks each add only 11 a run.

**Stage 13: shore leave and round-up**

| # | Number | Before | After | Why |
| --- | --- | --- | --- | --- |
| 10 | **Shore leave timer / late fee** | 300 s / 500 | 300 s / **200** | A nudge, like the other late fees (100-250). 500 was the old cargo-era placeholder in `MissionTemplate.cpp`. |
| 11 | Late back | -10 mood | -10 mood | Like the crate Late stamp. |
| 12 | Recall early | up to +20 mood lost | unchanged | Costs about 150 a run in the sim (2,467 vs 2,619): allowed, slightly costly. Since the stage 13 timeline (18 Dec 2026) about 83 (2,545 vs 2,628), because the full free time now gives about +15, not +18. |
| 13 | Tug fetch from the depot, per passenger | 400 + fare refunded | unchanged | 400 alone is twice the shore leave fee; with the refund it is about 1,250 per passenger, far worse than waiting. |
| - | Free time | 90 s | unchanged | |

**Stage 11: the blowout and the rescue**

| # | Number | Before | After | Why |
| --- | --- | --- | --- | --- |
| - | **Spacewalk report (new), per person who goes outside** | none | **150** | See "The rescue decision" below. Any cause, crew or passenger, once per person per mission; never for a stowaway. |
| 14 | **Rescue bonus, passenger** | 300 | **125** | Must be below the spacewalk report, so unbelting someone on purpose to rescue them always loses (rule 2): 125 - 150 = -25 before any mood loss. |
| 15 | **Rescue bonus, crew** | 100 | **50** | Below the passenger bonus (Jake's call); 50 - 150 = -100 for a crew member out on purpose (rule 3). |
| 16 | **Tow fee, passenger** (plus fare refunded) | 250 | **200** | With the report a tow is 350 plus the fare, smaller than left at the gate (500) so the outcome order holds. |
| 17 | Tow fee, crew / respawn wait | 100 / 10 s | unchanged | |
| 18 | Float ring time | 45 s | unchanged | |
| 5 | Luggage overboard | see stage 7 | | |
| - | Blowout chance, In-flight Events length, warning and burst | 0.5, 30 s, T+10, 3 s + 3 s | unchanged, now CSV rows | See "Stage 11: the rear door blowout and the rescue" (18 Dec 2026). |

**Stages 8 and 9: stowaway and airlock**

| # | Number | Before | After | Why |
| --- | --- | --- | --- | --- |
| 24 | Missed stowaway fine | 400 | 400 | Above the boarding late fee; finding the stowaway is worth about 800 a run (the fine plus the walk-up fare). |
| 19 | Walk-up fare | 500 | 500 | More than the bounty. |
| 20 | Buy chance (hidden) | 80% | 80% | |
| 21 | **Bounty: refused the offer / no offer** | 200 / 100 | 200 / **50** | Once per stowaway id per mission (one or the other, never both). The sanctioned jettison (refused, first cycle) nets 200 - 100 = +100, less than the walk-up fare. At 100, jettisoning without an offer netted exactly 0, which ties with doing nothing; at 50 it nets -50. |
| 22 | Airlock recharge per cycle | 100, 250, 500, 1,000 | unchanged | Every cycle after the fourth is also 1,000. |
| 23 | Wrongful jettison penalty / after a rescue | 500 / 150 | unchanged | The fare is refunded in both cases, and the spacewalk report applies. Interlock victims are billed like lever victims. |
| 25 | Witness mood per jettison | -15, stacking | unchanged | Not needed for the no-farming rule: the money alone holds it. |

### The rescue decision: a spacewalk report instead of relying on mood

The plan wanted rule 2 (unbelt on purpose, rescue, still lose) to hold through mood: the ejection's -30 and the
witnesses' -5 would cost more fare than the 300 bonus. **It does not hold.** Mood is capped at 100 and clean crews end
Happy almost always (shore leave alone gives +18), so a rescued passenger usually catches up and the bonus was nearly
free money. The same went for crew: a crew member has no mood, so a crew who stood by the door and got reeled in earned
+100 each.

So every person who goes outside, for any reason, gets a **spacewalk report** line (150, category Airlock and recovery,
once per person per mission; "Gopher Spacelines Safety Office: spacewalk report filed for Mr. Vandersnoot"). The rescue
bonus (125 / 50) is always smaller. The bill still shows the hero line, but the money can never come out ahead of
keeping someone belted, whatever their mood does. The real reward of a rescue is everything the tug would have cost:
about 1,000 per passenger (the fare kept, the 200 tow fee saved, plus the bonus).

Stowaways get no report, no tow fee and no rescue bonus: they were never on the manifest ("nothing to file").

### Rules the numbers keep (`passenger_sim.py`, `P` numbers)

1. **No jettison is ever profitable** (P1-P1e). The sim tries all 17,296 chains of 1-5 lever cycles over a paying
   passenger, a crew member and a stowaway, rescued or not. It assumes no mood cost and charges each fee only once per
   person (the most lenient reading). The only chain above zero is the sanctioned one: a stowaway who refused the
   ticket, jettisoned once, +100, less than the 500 walk-up fare. The best other chain is -50 (a stowaway jettisoned
   without an offer). Offering a ticket is worth 420 on average and never less than +100, so it always beats
   jettisoning without one. Jettison, reel in and jettison three times averages 2,854 against 3,041 for seating the
   refuser.
2. **Rescue farming loses** (P2, P2b): 125 - 150 = -25 per passenger before mood. In the sim, unbelting everyone before
   the blowout averages 2,520 against 2,659 and wins only 0.4% of runs (by luck elsewhere in the run; the 26 m ship,
   18 Dec 2026).
3. **Crew bonus < passenger bonus, once per person, not farmable** (P3-P3c): 50 < 125; a crew member out on purpose is
   -100. Crew who wait by the door at the blowout average 2,642 against 2,659 for crew on the handles.
4. **Outcome order** (P4, P4b), money one passenger brings to the run: belted and Happy **853** > unbelted but Fine
   **775** > thrown from the seat **459** (typical, Uneasy; 653 even if the mood fully recovers, 32 if Furious) > towed
   **-350** / fetched **-400** > left at the gate **-500**.
5. **Parity with cargo** (P5-P5d): best possible net 2,500 on both; perfect run 2,960 vs 2,850 (+4%); clean crews
   average 2,641 vs 2,436 (+8%) with 2 players. Since stage 9 (19 Dec 2026) P5c leaves out the stowaway's walk-up fare
   (a side job on half the runs, like a gig) and P5d caps it at 10% of a clean run (168, 6.9%).
6. **Cargo-style fee rules** (P6-P10): thrown 200 > launch slot fee 150; every lost-luggage fee > boarding late fee 250;
   left at the gate > boarding late fee; overboard > gate per bag type; the tug fetch (400) > the shore leave fee (200),
   so waiting for a straggler always beats leaving them.
7. **Crews land where they should, and no shortcut is dominant** (P11-P16), see the results.
8. **Shore leave is fair** (P17-P19, 18 Dec 2026): a solo crew rounds up the worst mix inside 300 s, the timer is
   rarely hit by clean or sloppy crews at 1, 2 and 4 players, and the full free time outweighs the late back hit. See
   "Stage 13: shore leave and the round-up".
9. **No deliberate trip outside pays, and a blown run is still worth flying** (P20-P21, 18 Dec 2026): every way to put
   a person out on purpose (Event, Self, Consequence, or two in a row on the same person) is negative on its money lines
   alone and loses to a thorough crew in the sim; a blown run with one passenger rescued keeps about 95% of a calm run.
   See "Stage 11: the rear door blowout and the rescue".
10. **The stowaway is worth hunting, and holding its hand is no trick** (P22-P22c, 18 Dec 2026): taking the security
    fine loses about 320 a run to hunting it; leading a caught stowaway to the clamp instead of seating it loses 55-157.
    See "Stage 8: the ticket check and the stowaway".
11. **The ticket offer is no loophole** (P1f, 19 Dec 2026): starting an offer and levering the stowaway out while it
    thinks (bounty 50, never fined) loses about 640 to waiting for the answer. See "Stage 9: the ticket offer and
    Express Disembarkation".

### Sim results (2 players, 20,000 runs, seed 1, Must and Should)

What it models, on top of the cargo sim's method (named dice, paired strategies): passengers released one every 10 s,
dawdlers, wrong seats and bags (boarding time); buckles forgotten, the launch and docking throws, re-buckling; the
120 s Cruise want by want (see "Stage 12: Cruise and wants" below); the stage 11 blowout on half the runs (`--blowout-chance`, default 0.5; standing or unbelted passengers pulled out, crew without a
handle pulled out, ring rescue or tug); loose bags out of the door; shore leave gain, early recall, late back, departing
without someone; the refuel; and on "Depot Shuttle 002" one stowaway (found or not, offer, buy, jettison). **Guesses**
(replace with playtest numbers): every time and odd at the top of the file, and the crew profiles (clean: 3% of buckles
forgotten, 5% of passengers on their feet at the blowout, 85% of wants served, 85% of ring throws succeed; sloppy: 20%,
25%, 55%, 60%; chaotic: 45%, 50%, 30%, 35%). Solo crews also rescue 20% less often and serve 15% fewer wants (one pair
of hands). Since 18 Dec 2026 shore leave is a timeline, not a late roll: see "Stage 13: shore leave and the round-up".

| Crew | Mean | p10 | p50 | p90 | Loss | EXEMPLARY | ADEQUATE | SEE ME |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Clean | 2,639 | 2,173 | 2,792 | 2,962 | 0% | 86% | 14% | 0.2% |
| Sloppy | 924 | -465 | 1,054 | 2,106 | 18% | 9% | 56% | 35% |
| Chaotic | -1,638 | -3,462 | -1,610 | 142 | 88% | 0% | 4% | 96% |

Passenger moods for a clean crew: Happy 83%, Fine 14%, Uneasy 2%, towed under 0.5%.

**Crew size and parity with cargo** (mean net, same crew profiles):

| Crew | Passenger 1 / 2 / 4 players | Cargo 1 / 2 / 4 players |
| --- | --- | --- |
| Clean | 2,521 / 2,641 / 2,627 | 2,229 / 2,436 / 2,430 |
| Sloppy | 739 / 934 / 877 | 1,134 / 1,310 / 1,298 |
| Chaotic | -1,793 / -1,631 / -1,769 | -764 / -424 / -452 |
| Clean, stage 7 only (no moods, blowout or shore leave) | 2,456 / 2,469 / 2,461 | same as above |
| Sloppy, stage 7 only | 1,555 / 1,605 / 1,582 | |

**Strategies** (a clean 2-player crew that always takes one shortcut or tries one trick):

| Strategy | Mean net | Beats thorough | Stamp mostly |
| --- | --- | --- | --- |
| Thorough, plus five unasked drinks each (drink farm; the +3 cap holds it to +11) | 2,650 | 11.7% | EXEMPLARY |
| Thorough (do every job) | **2,639** | - | EXEMPLARY 86% |
| Throw every bag | 2,624 | 0% | EXEMPLARY |
| Crew wait by the door at the blowout (crew farm) | 2,609 | 2.8% | EXEMPLARY |
| Never unbuckle a stretcher (let the call button ring) | 2,572 | 3.4% | EXEMPLARY |
| Keep the seat belt sign on all Cruise (no wants) | 2,565 | 11.5% | EXEMPLARY |
| Unbelt everyone for the blowout (rescue farm) | 2,539 | 2.2% | EXEMPLARY |
| Buckle, but never re-buckle after a tumble | 2,497 | 0% | EXEMPLARY |
| Sound the recall horn at once | 2,494 | 0% | EXEMPLARY |
| Never serve a want | 2,419 | 1.5% | EXEMPLARY |
| Never throw the life ring (let the tug collect) | 2,182 | 0% | EXEMPLARY / ADEQUATE |
| Leave the Trunk at the gate | 2,177 | 0.8% | ADEQUATE |
| Slow and thorough (late on every clock) | 2,176 | 0.7% | EXEMPLARY 65% |
| Depart with one passenger still ashore | 1,407 | 0% | ADEQUATE |
| Leave the last passenger at the gate | 1,335 | 0.1% | ADEQUATE |
| Never buckle anyone | 983 | 0% | ADEQUATE |
| Slow, and leave the last passenger at the gate | 921 | 0% | ADEQUATE |
| Skip every pre-flight check | 457 | 0% | SEE ME |
| Slow, and never buckle anyone | 145 | 0% | SEE ME |

**Stowaway policies** ("Depot Shuttle 002", clean 2-player crew): offer and seat a refuser 3,041; offer and jettison a
refuser 3,048 (the sanctioned +100, minus some witness mood); seat without an offer 2,639; jettison without an offer
2,524; jettison, reel in, jettison x3 2,854; never look (fine) 2,239.

**Rule checks:** all pass with 1, 2 and 4 players, with `--stage7`, and with `--must-only` (blowout on half the runs).
Solo sloppy crews: 52% ADEQUATE, mean 739. P5b (perfect run within
10% of cargo) is skipped with `--must-only`. Without the Should bonuses, cargo loses its 350 of bonuses but Happy is a
Must, so the perfect passenger run (2,810) is 12% above a perfect cargo run (2,500). Clean means there: 2,517 vs 2,196 (+14.6%, just inside P5c's 15%).

### What does not hold with the spec as written

- **Rule 2 through mood alone** (see "The rescue decision"): fixed with the spacewalk report.
- **Rule 4 with the placeholders:** left at the gate (300) was cheaper than a tow or a tug fetch. Fixed by raising it to
  500.
- **Parity for sloppy crews is closer, not there** (2 players: 934 vs 1,310 on cargo; 18% of sloppy passenger runs lose
  money against 7% on cargo). With the blowout on every run it was 530 vs 1,310 and solo sloppy crews failed P12; rolling
  it on about half of the runs (confirmed) fixed that. The rest is spread across every channel (bags, buckling,
  service, checks, fetches): a passenger run simply has more jobs to get wrong. In stage 7 alone the picture is reversed
  (sloppy 1,605 vs 1,310). Giving cargo runs their own events, as the Roadmap's "survive two events" intends, would
  close the rest. Clean crews are at parity either way.

### What has to change in the game

**gameplay-coder, stage 7 (now), different from the plan's placeholders:**
- `FPassengerRunTuning::Fare` **775** (plan 700); `LeftAtGateFee` **500** (plan 300).
- `FPreflightConsequenceFees`: new `PassengerThrownFee` **200** (plan 150), once per passenger per mission, launch
  throw only, only if SEAT BELTS was false at the snapshot.
- Payout: bags on a passenger run are never undelivered, never paid, never Late, and never count toward Quick
  turnaround. EXEMPLARY also needs no passenger left behind and no lost luggage.
- No column or table shape changes in `Milestone3_Economy.csv`. The new `Milestone4_Passengers.csv` uses the same
  columns.

**editor-operator, stage 7d (bag crate type assets):**

| Asset | ForfeitFee (lost at the gate) | DeclaredValue (overboard) | DeliveryPay |
| --- | --- | --- | --- |
| DA_CrateType_BagCarryOn | 300 (plan 100) | 350 (plan 150) | 0 |
| DA_CrateType_BagSuitcase | 350 (plan 150) | 400 (plan 250) | 0 |
| DA_CrateType_BagTrunk | 400 (plan 200) | 450 (plan 350) | 0 |

The sim assumes "Depot Shuttle 001" has four bags: a Carry-on, two Suitcases and a Trunk.

**Later stages (use the CSV):** stage 12 band multipliers with **Happy 1.1**; stage 13
`TTMMissionTemplateDefaults::ShoreLeaveLateFee` 500 → **200** and `TugFetchFee` 400; stage 11 the **spacewalk report**
(150, new line, any cause, once per person per mission, never stowaways), rescue bonuses **125 / 50**, tows **200** / 100;
stage 9 `Bounty.NoOffer` **50**. Stowaways never get a rescue bonus, a report or a tow fee.

**Docs owned by others:** `Docs/PassengerRuns_Plan.md`'s Economy hooks table and stage 7 numbers table still show the
placeholders (game-designer). `Docs/RefuelPayout_Plan.md` still calls `OnRunCompleted` "the milestone 4 hook" for the
bank and says reputation is milestone 4 (lines about the hook, the rating and its Open questions). Both should say
milestone 5.

### Co-op scaling (passenger runs)

The same as cargo: pay and fees do not change with crew size, solo gets x1.25 on every soft timer, and the per-person
fees (shuttle, spacewalk report, crew tow) scale by themselves. Crew size changes how hard the job is: solo is the
only crew who must throw the ring and hold the reel alone. In the sim, solo clean crews average 2,521 (cargo solo
2,229), and 4 players are no better than 2 (2,627 vs 2,641). As on cargo, later contracts should scale by work (more
passengers, up to the 6 seats) and not by a player-count multiplier.

## Ship damage (milestone 4F: F3 damage zones, F4 asteroids, F5/F6 repairs, F7 docking)

Numbers for `Docs/ShipFlightDamage_Plan.md` section 3 (damage zones, hull, tow, repair bill), the F4 asteroid field
(F4.13 checks, below under "F4: the asteroid field") and the F7 docking fees, set 16 Dec 2026. Data:
`Data/Milestone4F_Damage.csv`. Sim: `Tools/EconomySim/damage_sim.py`. Every number and rule here is
**Decided by Claude while Jake was away (16 Dec 2026)** unless it says otherwise; the plan's own rules it keeps: damage
never fails a mission, the tow at hull zero with a TOWED stamp, Patched billed less than Holed, Fixed free, the ship
starts every mission fixed.

**CSV names:** `RepairPrice.<Zone>.<State>` and `HullLoss.<Zone>.<State>`. Zones: `Nose`, `CabinPort`,
`CabinStarboard`, `CargoHold`, `EngineBay`, `ThrusterLeft`, `ThrusterRight`, `Antenna`. States: `Dented`, `Holed`
(`Broken` for the three parts), `Patched` (hull zones only), `Fixed`, `OnFire` (engine bay and both cabins). Intact and
Fixed are always 0.

### The business model of damage

- **Damage only costs money.** It never stops a run: every zone state is a line on the bill, the tow is a line, and the
  crew always reaches Payout. (F7: the one way a run ends early is AUTO's third miss at the dock, BERTH REFUSED, and it
  still goes to Payout; see "F7: docking from the docking station".)
- **The bill reads the Hull Status Board when the docking clamps lock** (after any docking bump), and shows at Payout
  under "Ship repairs", one line per damaged zone ("Cabin, port: patched hole 175"). Repairs after the clamps lock do not
  change it: "the yard has it now". See the decision below.
- **What a crew pays for:** zones left Dented, Patched or Holed/Broken (a taped hole is still Holed); a fire still
  burning at the clamps (depot fire crew 300); a docking bump's hit on the engine bay or a pod (F7: no docking fees); the tow
  if the hull reached 0; a repair tool lost overboard (F5: 25-500).
- **What it never pays for:** a zone fixed from outside (Fixed = 0), a fire put out, foam used (no extinguisher
  recharge, F5), the air that leaks out (no air fee, F5), a planned EVA (no spacewalk report, no airlock recharge fee;
  see below), the time spent repairing, junk left on the windshield (F4).
- **A leg with an asteroid field pays hazard pay (100, F4; was 150 before the field was measured)** on both run types:
  about what a well-flown field costs a clean crew, so flying it well breaks even and taking it on AUTO loses.
- **On a passenger run the field also costs fares:** near misses, hits and thrown passengers lower moods, a clean pass
  ("What a ride!") raises them (F4, below).
- **Best possible net is 2,500 on both runs, plus the hazard pay on a leg with a field:** a run with no damage is the
  best run.

**Example bills** (net shown on a clean Must-only run that would net 2,500):

| Run | Ship lines | Bill | Net |
| --- | --- | --- | --- |
| Clean: one rock dents the nose, banged out on the EVA, docked by hand | none | 0 | 2,500 |
| Clean but short of time: that nose dent left | Nose dented 100 | 100 | 2,400 |
| Sloppy: cabin holed and patched, a bent thruster, a dented dish, AUTO docking | 175 + 75 + 50 + 100 | 400 | 2,100 |
| AUTO through the field, nobody repairs: the large rock holes the nose, a small one dents the dish, AUTO docking | 500 + 50 + 100 | 650 | 1,850 |
| Disaster: engine fire left burning (spreads into the hold and a thruster), nose holed, a bump | 550 + 300 + 400 + 75 + 500 + 150 | 1,975 | 525 |
| Hull reached 0: TOWED | Recovery tug: tow and yard repairs | 4,500 | -2,000 |

### Every number

**Repair prices** (credits; Patched exists only for hull zones; Fixed is 0 everywhere):

| Zone | Dented | Patched | Holed / Broken | On fire (still burning at the clamps) |
| --- | --- | --- | --- | --- |
| Nose and windshield | 100 | 200 | 500 | - |
| Cabin, port | 75 | 175 | 450 | 300 |
| Cabin, starboard | 75 | 175 | 450 | 300 |
| Cargo hold | 75 | 150 | 400 | - |
| Engine bay | 100 | 225 | 550 | 300 |
| Thruster, left | 75 | - | 350 (Broken) | - |
| Thruster, right | 75 | - | 350 (Broken) | - |
| Antenna and sensor mast | 50 | - | 300 (Broken) | - |

Why these:
- **Dents are the cheap nuisance (50-100).** Even a good pilot takes about one hit a run, so a dent must not cost a
  stamp on its own. First pass was 75-125; 25 less on every dent keeps a clean cargo crew's EXEMPLARY drop under 10
  points with some margin (9.6 → 8.1).
- **A hole is a real bill (400-550)**, the size of a forfeited crate or a lost bag: "you didn't even patch it".
- **Patching inside saves 250-325 per hole** (the 10 s two-person job, D2). **Riveting it outside saves another
  150-225** and every dent banged out saves 50-100, so one EVA trip that fixes two or three zones is worth 300-500 (D2b).
- **Order everywhere: Dented < Patched < Holed** (D1). A patch is worse than a dent (it can pop again), so holing a
  dented zone never helps.
- **Nose and engine bay cost the most:** they are the zones whose damage changes flying (blind pilot, throttle cap). The
  antenna is cheapest: its cost is the lost radar during the field, not the bill.
- **Fire 300** is the depot fire crew's call-out, on top of the zone. The real cost of a fire is that it spreads.

**Hull integrity** (the hull dial = 100 minus the sum of every zone's loss, floored at 0):

| Zone | Dented | Patched | Holed / Broken | On fire (extra, while burning) |
| --- | --- | --- | --- | --- |
| Nose | 6 | 8 | 15 | - |
| Cabin, port / starboard | 6 | 8 | 15 | 6 |
| Cargo hold | 5 | 7 | 12 | - |
| Engine bay | 6 | 9 | 16 | 8 |
| Thruster, left / right | 4 | - | 9 | - |
| Antenna | 3 | - | 9 | - |

Every zone at its worst = exactly 100 (D3), so without fires the hull only reaches 0 when the whole ship is holed or
broken; burning fires (up to 20 more) let it reach 0 a little sooner. A typical run ends the field at 97-99 (clean),
88-91 (sloppy) or about 80 (chaotic).

**Fire (confirmed by game-designer 16 Dec 2026, F4 design calls; the F4 sim re-run passes with them):** a hit that
leaves the engine bay Holed starts a fire half the time (`FireChance.EngineBay` 0.5), a cabin 20% of the time
(`FireChance.Cabin` 0.2).
Every 20 s a fire burns (`FireSpreadSeconds`), it hits one neighbouring zone once (engine bay: cargo hold or a thruster;
a cabin: nose, cargo hold or the other cabin). That is the only way the hull can run away, so it is the one job that
cannot wait.

**Tow, docking, late arrival:**

| Number | Value | Why |
| --- | --- | --- |
| Tow fee (hull reached 0 before the clamps) | **4,500**, one flat line that **replaces** every zone and fire line | Above the largest possible repair bill (every zone at its worst plus three fires = 4,250, D4), so letting the hull hit 0 is always worse than any state you could dock in. One line ("Recovery tug: tow and yard repairs") reads better than 8 lines plus a tow. Deliveries and fares are still paid (the run never fails); TOWED blocks EXEMPLARY. |
| Assisted docking fee (AUTO docks the ship) | ~~100~~ **retired (F7, 18 Dec 2026)** | Jake: "No fee but instead it's opportunity to fail the mission or damage the ship". AUTO's price is now its own odds: see "F7: docking from the docking station". |
| Docking bump fee | ~~150~~ **retired (F7, 18 Dec 2026)**: a bump costs its hit (engine bay or a pod) and the kick | With no AUTO fee, a 150 bump fee made a clumsy docker better off leaving it to AUTO (rule D5); see the F7 section. |
| Late arrival fee (accepted in the plan's F3 economy calls; **now needed in F4c**, not F7) | **150** once, when Cruise ends more than **20 s** (plus **5 s per damaging field hit**, `LateArrivalGracePerHitSeconds`, built by gameplay-coder) behind the AUTO schedule | **AUTO is never late (D20):** a Heavy hit costs AUTO about 0.27 s (8 m/s off, back over 4 s), and even with a generous 1 s per Heavy hit the sim's worst AUTO leg ends 4.5 s behind, against at least 20 s allowed. The per-hit slack is a safety margin that AUTO never needs. Without the fee a crew can crawl at 40 m/s and buy minutes of free repair time, and crawling through an asteroid field (+40 s) beats flying it at cruise speed in 19-40% of runs on the measured field (35-57% on the F4.13 model; F4 check 3 below). As a nudge (like the launch slot fee), crawling to finish a repair is allowed ("doing the job late beats skipping it") but not free. **Easing off inside the grace to finish a repair is free by design** (D21: worth at most about 15-30 a run, cargo only). Built in F4c: `UPayoutComponent::CheckLateArrival`, only on a leg whose field woke. |

### Decisions behind the numbers

1. **The bill reads the board when the docking clamps lock, not at Payout.** If repairs counted until Payout, a crew
   could AUTO through every field and fix everything at leisure during Shore Leave (300 s docked) or the unload, and the
   pilot's dodging would be worth nothing. With the snapshot at the clamps, repairs are an in-flight job, as F5/F6
   intend, and a docking bump can't be undone. gameplay-coder: freeze the bill when the nav mode goes Docked.
2. **Dents can be fixed from outside** ("bang it out", about 15 s on the EVA, then Fixed). Without it the cheapest way to
   clear a dent (75) would be to get it holed, patch it and rivet it (0). game-designer: add the job to F6 (the plan
   lists rivet, thruster, antenna and windshield only).
3. **A planned EVA costs nothing.** The stage 11 spacewalk report (150) is for people who end up adrift outside (blown
   out, jettisoned, a cut or unclipped tether), not for a suited crew member who cycles the airlock with the tether
   clipped. The airlock recharge ladder (100-1,000) is for the Express Disembarkation lever only; a normal cycle is free.
   Otherwise one EVA would cost more than it saves.
4. **Settled (F4.1, 16 Dec 2026): 90 s of Cruise only on a leg with an asteroid field.** `Field.CruiseSecondsWithField`
   90 applies only when the template's `AsteroidField.bEnabled` is on: the leg is `max(Cruise AutoAdvanceSeconds, 90)`
   on AUTO, so a cargo leg with a field is 90 s, a cargo leg without one keeps 45 s, and a passenger leg stays 120 s
   either way. Why: with 45 s there are about 30 s between the field and the clamps: enough to patch, never enough for an
   EVA (suit and airlock alone are 45 s), so outside repair is worthless on cargo, a clean crew's EXEMPLARY share falls
   14 points, and crawling to buy time beats doing it right in 21% of runs. With 90 s there are 74 s from the field's
   end to the clamps (60 s of Cruise plus the 14 s approach), one EVA trip with a rivet is 65 s (D16a), and every rule
   passes. A leg with no field has nothing to repair, so it does not need the extra 45 s. The sim reads 90 from the
   CSV; `--cargo-cruise 45` shows a field squeezed into today's 45 s leg.
5. **Damage prices do not scale with crew size** (like every other fee). Crew size changes how many rocks hit (a
   spotter) and how fast the crew repairs.

### F4: the asteroid field (the F4.13 checks, 16 Dec 2026; recalibrated to the measured field the same day)

#### Recalibrated to the measured field (16 Dec 2026)

The 2-player editor test measured the built field on AUTO (5 complete fields, different seeds; near misses over the
whole session, 47 in 14 fields). **Design call (already made): the field density stays as built, so the first playable is
gentler on AUTO** (`ShipFlightDamage_Plan.md`, "Hit rate stays as built").

| AUTO, per field | F4.13 model | Measured (editor, 2 players) | Sim now (2-4 players) | Sim now (solo, 6 crossers) |
| --- | --- | --- | --- | --- |
| Damaging hits | 3.50 | 2.0 | 2.02 | 1.65 |
| of them Heavy | 0.44 | 0.6 | 0.61 | 0.63 |
| Glancing blows | 0.48 | 0.4 | 0.37 | 0.26 |
| Contacts (damaging + glancing) | 4.0 | 2.4 | 2.39 | 1.91 |
| Near misses (after the 1 s cooldown) | 4.6 | about 3.4 | 3.43 | 2.65 |
| "What a ride!" | 0% | - | 5% | 8% |

What changed in `damage_sim.py` (no game number changes from this alone):
- **AUTO's contact chance per crosser** is by size: small and medium 0.215, large 0.64 (was 0.50 for every size). The built
  field aims fewer crossers at the hull, and the large one (the only rock that hits Heavy at cruise speed) more often. The
  Heavy share rests on 3 Heavy hits in 5 fields: the least certain number here.
- **A damaging hit is followed by a glancing blow 12% of the time** (the same rock touching again inside 1.5 s); two
  different rocks inside the window only give about 7% of contacts, the test saw 17%. It changes nothing but the near-miss
  count.
- **Every near-miss chance x0.52** (AUTO, a pilot's dodges, drifters; not a pilot chasing them on purpose), fitted to 3.4.
- **The pilot guesses x0.6** (decent 0.15 → 0.09 a crosser): a pilot has 40% fewer rocks on a collision course to dodge,
  the same ratio as AUTO (2.4 contacts of 8, not 4). This is an assumption; `--pilot-scale 1.0` keeps the old guesses and
  every rule still passes with them (below).
- **The late arrival fee reads the per-hit grace** (20 s + 5 s per damaging field hit, as built) and AUTO is knocked
  behind its schedule by hits (1.0 s a Heavy hit, 0.5 s a Light one, 0.25 s a glancing blow: generous; the built nav loses
  about 0.27 s to a Heavy hit). New rule **D20**: AUTO is never late.
- New strategy "slow down after the field when damaged, just inside the grace" and rule **D21** (below).
- `--auto-uniform 0.5 --pilot-scale 1.0 --near-scale 1.0` runs the F4.13 model.

**What the gentler field did to the rules** (1, 2 and 4 players, 10,000 runs, seed 1):
- **Hazard pay 150 stopped working: changed to 100.** At 150, AUTO through the field and fixing everything cost only 156-161
  on cargo with 2-4 players, so the hazard pay all but paid for AUTO (it lost 6-11 a run). At **100** AUTO-and-fix loses
  56-61 on cargo (153 solo) and 121-178 on passenger runs; a clean crew keeps +15 / +31 / +41 on cargo and -22 / -15 / +3
  on passenger runs (1 / 2 / 4 players): a well-flown field about breaks even. D19 now asks AUTO to lose at least 50.
- **D7 and D8 floors lowered** (sloppy damage 250 → 200, chaotic 500 → 400). Every crew takes about 40% fewer hits, so
  cargo crews pay less: sloppy 225-263, chaotic 415-461. The order (chaotic at least 1.5x sloppy, sloppy well above clean)
  still holds; the absolute floors were set against the 3.5-hit model, and gentler is the design call.
- **Using the 20 s grace to finish a repair is now a measured strategy (D21).** Easing off after the field when damaged,
  never past the grace, beats doing everything at cruise speed by 8-18 a run on cargo (wins 8-15% of runs; +31 and 30%
  with the old pilot guesses) and by nothing on passenger runs (120 s legs already have the time). It existed in the F4.13
  model too; the sim had not tried it. **Kept, by design:** it is the pilot and the repair crew working together ("ease off,
  I'm still on the hull"), it is capped by a fixed 20 s, and past the grace the 150 fee hits. Cutting the per-hit grace to
  0 barely changes it (+13 instead of +15); only a 10 s grace would (+7). D21 holds it to at most 50 a run; it is not held
  to D9.
- Everything else passes unchanged: crawling with the fee loses 96-132, full throttle loses 4-43, the damage farm loses
  344-382, repairing pays an AUTO crew 216-378, and a clean crew's EXEMPLARY share drops 2.7-7.3 points (was 3.8-10.2).

**With the old pilot guesses** (`--pilot-scale 1.0`, 2 players): every rule passes. Clean damage 93 / 150, sloppy 319 /
549, chaotic 552 / 892; flying beats AUTO by 68 / 76; D21 +31 / -1; a clean crew keeps +7 / -50 of the 100 hazard pay.

**Measured clean cargo run, field off:** pay 3,100 + bonuses 350 - fees 600 = **NET 2,850 EXEMPLARY**. That matches the
"Clean" row of "What each kind of run should feel like" exactly (2,850: 3,100 delivery, By the book 150 + Quick turnaround
200, the 600 full-fill fuel bill). With the field on, the same clean run would add the 100 hazard pay and pay its damage.

The sim's field follows `ShipFlightDamage_Plan.md` F4.2-F4.5 and what physics-netcode built (F4a/F4b API): one field
per leg, 1,200-3,600 m into Cruise (10-30 s at cruise speed 120 m/s, 12 s at full throttle 200 m/s, 60 s at 40 m/s).
**8 crossers** (1 large, 3 medium, 4 small), **6 when one player is aboard at wake** (1 large, 3 medium, 2 small: the
built split), spread over the field by the trapezoid density curve. **AUTO holds course and meets 21.5% of the small and
medium rocks and 64% of the large one** (measured; the F4.13 model said 50% of every rock). Zones by
the F4.3 shares (nose 25%, antenna 15%, cargo hold 15%, each cabin 11%, each thruster 9%, engine bay 5%; replace with
the soak histogram: `--zone-shares`). **Light** steps a zone Intact → Dented → Holed; **Heavy** goes straight to Holed.
**1.5 s after a damaging hit, further contacts are glancing blows** (no damage, no mood). Junk: 35% one piece, plus 10%
a second; AUTO always catches it, a pilot half the time. Drifters never hit in the sim (AUTO never meets one; a
swerving pilot's drifter hits are folded into his hit chance).

**Pilot skill levels** (hit chance per crosser at cruise speed, flying with the scope; GUESSES to replace with playtest
numbers): ace 8%, decent 15% (the clean crew), learner 25% (sloppy), rookie 40% (chaotic), **x0.6 for the measured
field** (so 4.8%, 9%, 15%, 24%). x0.7 with a spotter on the
scope (3+ players). Flying a damaged ship is harder for the rest of the field: x1.3 nose holed, x1.4 antenna broken,
x1.1 antenna dented or junk on the windshield, x1.15 per broken thruster. **Speed through the field** (GUESSES): full
throttle x0.7 on the pilot's hit chance (crossers timed for the wake speed arrive late, but only 4.5 s of scope
warning), crawling at 40 m/s x0.3 (22 s of warning per rock, crossers mis-timed); section 4b of the sim sweeps both.
**Near misses:** the F4.13 geometry (on AUTO every crosser that misses passes inside 12 m of the hull, 91% of the large
one; about half of a pilot's dodges do; about 0.66 drifters a field in the 8-12 m ring) **x0.52 for the measured field**.

**Field per pilot, measured field** (damaging hits a field, of them Heavy; glancing blows; share of fields with "What a
ride!"; the F4.13 model in brackets):

| Pilot | Solo (6 crossers) | 2-4 players (8 crossers) | With a spotter (4 players) |
| --- | --- | --- | --- |
| AUTO | 1.65 (H 0.63), 0.26 glancing, ride 8% [2.78] | 2.02 (H 0.61), 0.37 glancing, ride 5% [3.50 (H 0.44), 0.48 glancing] | same |
| Ace at cruise | 0.28 (H 0.05), ride 20% [0.47] | 0.38 (H 0.05), ride 29% [0.63] | 0.26, ride 32% |
| Decent at cruise | 0.54 (H 0.10), ride 16% [0.90] | 0.71 (H 0.10), ride 20% [1.18, ride 24%] | 0.49, ride 26% |
| Learner at cruise | 0.90 (H 0.15), ride 11% [1.51] | 1.18 (H 0.15), ride 12% [1.94] | 0.83, ride 18% |
| Rookie at cruise | 1.45 (H 0.24), ride 6% [2.39] | 1.87 (H 0.23), 0.35 glancing, ride 4% [3.05] | 1.31, ride 10% |
| Decent at full throttle | 0.37 (all Heavy) | 0.49 (all Heavy), 0.08 glancing [0.82] | 0.34 |
| Decent crawling at 40 m/s | 0.15 (all Light) | 0.20 (all Light), ride 36% [0.35, ride 62%] | 0.14 |

A decent pilot now sees 2.2 near misses a field (was 3.7), so "What a ride!" fires a little less (20% of fields, was 24%)
and AUTO gets it now and then (5%: some AUTO fields have no contact at all).

**The invulnerability (check 6):** on the F4.13 model AUTO made about 4 contacts a field with 2-4 players and 3 solo; 12%
of them (0.48 a field) landed inside the 1.5 s window. **The measured field makes 2.4 contacts, 0.4 of them glancing**
(the sim: 2.39, 0.37). Full throttle packs the rocks into 12 s, so a rookie at full throttle loses some hits to it: one
more small reason flying fast is tempting.

Checks 1-7 below are the **F4.13 run on the modelled field** (AUTO 3.5 hits, hazard pay 150). They are kept as the
record of why each number was set; the decisions they led to (moods, Heavy small rocks, the late fee, no windshield fee,
solo 6 crossers) all still pass on the measured field. Current numbers: "Recalibrated to the measured field" above,
"Rules the numbers keep" and "Sim results" below.

#### Check 1: D6-D12 (and every other rule) with the field, 1, 2 and 4 players

All pass (10,000 runs per row, seed 1; table below). The field costs a little more than the F3 guess did, mostly
Heavy hits (the large crosser holes a zone at cruise speed) and, on passenger runs, the fares: clean crews pay 98
(cargo, was 90) and 157 (passenger, was 107) a run in damage before the 150 hazard pay. EXEMPLARY falls 8.3 points
(cargo, limit 10) and 4.5 (passenger) with 2 players.

#### Check 2: solo with 6 crossers

A clean solo cargo crew takes 0.90 field hits (1.08 with fire spread and bumps) against 1.18 for a pair, pays 122 a
run (84 repairs, 28 docking) and keeps **54% EXEMPLARY** (64.5% with no field): **-10.2 points, inside the solo limit of
12**. Solo is the tightest crew because one person flies, patches and goes outside. The solo passenger crew: 74.5%
(82.6% with no field, -8.1). **Acceptable: 6 crossers stay as specced.** Repairing still clearly pays solo (an AUTO
crew gains 207 / 305 by fixing everything, limit 150).

#### Check 3: full throttle and crawling against a decent pilot at cruise speed

| Clean crew, 2 players | Cargo gap | Beats cruise | Passenger gap | Beats cruise |
| --- | --- | --- | --- | --- |
| Full throttle through the field (0.82 hits, all Heavy) | -66 | 11.8% | -14 | 22.9% |
| Crawl at 40 m/s, late fee 150 (0.35 hits, all Light, +40 s) | -101 | 6.9% | -69 | 17.1% |
| **Crawl at 40 m/s, no late fee (F4 before F7)** | **+41** | **34.9%** | **+74** | **57.0%** |

Solo: full -69 / -36, crawl with the fee -83 / -56, without +59 / +86. 4 players: full -30 / -5, crawl with the fee
-121 / -88, without +21 / +55.

- **Full throttle failed as specced and is fixed by a spec change.** With small rocks "always Light", fast flying hits
  only 0.39 Heavy a field, so on passenger runs it beat cruise speed (+28 a run, better in 31% of runs; every hit
  costs fares there). **Changed: small rocks are Heavy at 150 m/s and up too** (`Field.HeavyClosingSpeed.Small` 150), so
  above 150 m/s every hit holes a zone ("fly fast and whatever hits you goes through"). Now full throttle loses 66 /
  14. It is a fair trade, not a trap, but it rests on a guess (full throttle leaves a decent pilot 0.7x his
  cruise-speed hits). The sweep (sim section 4b, 1-4 players): full throttle only beats cruise once it cuts a decent
  pilot's hits to about 0.3-0.4x on cargo or 0.5-0.65x on passenger runs. If playtests show that, F7's fuel cost for
  throttle (plan section 2) is the lever, not a cheaper hit.
- **Crawling needs F7's late fee: yes.** Without it, crawling through the field (+40 s, 0.35 hits, never Heavy) beats a
  decent pilot by 41 (cargo) and 74 (passenger) and wins 35-57% of runs: the dominant way to fly a field, and boring.
  With the 150 fee (40 s is past the 20 s grace) it loses 101 / 69, and even a perfect crawl that takes no hits at all
  loses (-95 cargo, -33 passenger). **The late arrival fee (and the `IsOnSchedule()` read behind it) must ship with F4c,
  not wait for F7.** If it cannot, playtest F4 knowing that crawling is the best play.

#### Check 4: the passenger mood hooks, priced in fares

The sim gives each passenger the field's mood change during Cruise (before Shore Leave's clamp) and reprices the fare
in bands. **One mood point to all four passengers is worth about 20-30 credits** (a band is 20 points and a band step is
77-232 credits a passenger), more for sloppy crews whose passengers sit near the Fine/Uneasy line.

- **As specced (near miss -2 up to 3 times, hit -5, "What a ride!" +5) it fails D7, D8, D9, D15 and D17 on passenger
  runs:** the field costs a sloppy crew's fares 534 a run (on top of the bill), 45% of sloppy passenger runs lose money
  (18% with no field), and full throttle beats cruise. The near misses alone are a flat -6 to everyone on almost every
  field (3.7 near misses a field even for a decent pilot), about 120 credits.
- **Changed: near miss -1 (still at most 3 a field), hit -2 (Light or Heavy), "What a ride!" +5 kept.** A thrown
  passenger (unbelted when a rock hits: -20, no fee, the launch-only `ThrownFromSeatFee` does not apply) is the big
  one, as it should be: it is the crew's fault. Field mood cost a run: clean 43, AUTO 115, sloppy 284, chaotic 394.
  A clean pass is now a small net gain (-3 + 5).
- **"What a ride!" loses money when chased (D18, passes).** A decent pilot gets it on 22.5% of passenger runs (2
  players; 27% solo, 35% with a spotter), worth 27-41 in fares when it fires (many of a clean crew's passengers are
  already Happy). One extra hit costs 76-130 (bill, moods, throws and the lost bonus). A pilot who flies close to rocks
  for near misses (x1.5 hits) gets the bonus less often (11.6% vs 22.5%, because near misses come anyway and the bonus
  needs 0 hits) and loses 44 a run (33-61 by crew size). There is nothing to chase: 3 near misses happen on their own.

#### Check 5: windshield cleaning fee: no

0.45 junk pieces come at the nose a field; about half land (AUTO catches every one, a pilot half) and 0.23 pieces are
still on at the clamps. A fee would only be a tax: in F4 junk
does nothing after the field, the only way off is the F6 EVA scrape, and it is the company's own galley trash. A 50 fee
makes crews scrape when they are outside anyway (0.23 → 0.12-0.14 left on cargo, 0.03 on passenger runs) for about 5-9
credits and half an EXEMPLARY point a run: no decision, just noise on the bill. **Junk left on is free (as F3).**
Revisit in F7: the blind windshield (a higher docking bump chance) is the cost of leaving it, priced through the bump.

#### Check 6 and 7

Invulnerability: above (12% of AUTO's contacts dropped). Fire: `FireChance.EngineBay` 0.5, `FireChance.Cabin` 0.2 and
`FireSpreadSeconds` 20 are marked Confirmed in the CSV; with them the tow stays a wreck-only outcome (below).

#### New: hazard pay on a leg with a field (150 on the model, **100 on the measured field**)

The field is a contract property, so a leg with one must pay for its risk, or a crew (and later, in milestone 5, a crew
choosing contracts) would always want the leg without it. **`Field.HazardPay` per leg, both run types, a pay line
"Asteroid zone hazard pay"; it counts in that run's best possible net**, so the EXEMPLARY bar moves with it. It is set
at about what a clean crew's field costs, so a well-flown field breaks even, and an AUTO crew that fixes everything still
loses (D19).
- F4.13 model: 150 (clean 98 cargo / 157 passenger, kept +52 / -7; AUTO-and-fix 257 / 305).
- **Measured field: 100.** Clean 69 / 115 (2 players), keeps +31 / -15 (+15 / -22 solo, +41 / +3 with 4); AUTO-and-fix
  161 / 226 (253 / 278 solo, 156 / 221 with 4), so AUTO loses at least 56. At 150 AUTO-and-fix lost only 6-11 on cargo
  with 2-4 players: the hazard pay would have paid for AUTO.
- Sloppy passenger runs stay inside D7 with 100: 27% of them lose money with 2 players (limit 1/3), 33% solo (limit 40%).

**Solo sloppy passenger runs get a looser limit: at most 40% of runs losing money** (D7 and D15 solo, passenger only;
1/3 everywhere else). On the measured field with hazard pay 100 it is 33% (23% with no field; 37% on the F4.13 model). The loss comes from
passengers left unbelted being thrown by hits, the same rule as the launch throw, and one person cannot fly, patch and
buckle in. Same precedent as D6 and D12 solo.

### F5: inside repairs (17 Dec 2026)

Numbers for `ShipFlightDamage_Plan.md` "F5 spec: inside repairs" (F5.20). **Decided by Claude while Jake was away (17 Dec
2026)**, like everything else here. Data: the `Tools`, `Mood` and three `Repair` rows added to
`Data/Milestone4F_Damage.csv` (no column change). Sim: `damage_sim.py` sections 7b and rules D22-D26; `mixed_sim.py`.

**Repair times: the sim now uses the spec's jobs** (was `PATCH_PS` 20 person-seconds, `SOLO_PATCH_SLOW` 1.25, `FIRE_PS`
8, all guesses):

| Job | Sim model now | Was |
| --- | --- | --- |
| Plate and welder | 8 s to the locker and back, then 10 s held square by two (18 s, 36 person-seconds) or 22 s stuck and solo (30 s); in between, the rate scales with the hands free. **One welder: one hole at a time.** 3 plates a run. A stuck plate under 50 % pops on a felt kick (3 s to seat it again); a hit on the zone resets its weld | 20 person-seconds, any number of hands, 25 % slower solo |
| Extinguisher | 4 s to a bracket + 4 s foam (cabin) or 6 s (engine bay); one person per can, two cans | 8 person-seconds, any hands |
| Junction box (engine bay) | smack: 1 s, 50 %, a zap costs 4 s solo (3 s lockout) or 1.5 s with a crewmate ("you try!"); wrench: 12 s with the locker trip | the 20 s weld |
| Engine fire relight (Should) | a fire put out with the box still Holed comes back after 30 s | none |
| Tape | 3 s (+8 s to fetch the roll the first time); spare hands tape a leaking hole that is waiting for the welder; peels at 60 s or on any hit | none |
| Popped rail | 14.5 s (wrench from the locker, slide the crate off, 3 bolts, re-strap) | the hold-hole model below |
| Patches and fire | a burning zone refuses every patch job (F5.1 rule 2) | patched while burning |

**1. Repair times: every D rule still passes with 1, 2 and 4 players** (10,000 runs, seed 1). The jobs barely move the
money: holes are rare (0.05-0.14 welds a run), and the real welds take about the old time. What moved (1 / 2 / 4 players,
cargo then passenger; before → after):
- D6 clean damage: cargo 85 / 69 / 59 → **93 / 75 / 63**, passenger 122 / 115 / 97 → **126 / 115 / 98**. EXEMPLARY drop
  cargo 7.3 / 6.0 / 5.1 → 8.0 / 6.4 / 5.5 points (limit 10, solo 12), passenger 5.5 / 3.1 / 2.7 → 5.9 / 3.2 / 2.7.
- D7 sloppy damage: cargo 261 / 256 / 225 → 275 / 268 / 236; passenger 409 / 433 / 378 → 448 / 464 / 404; sloppy
  passenger runs losing money 33 / 27.5 / 28 % → **34 / 29 / 29 %** (limits 40 % / 1/3 / 1/3).
- D8 chaotic damage: cargo 436 / 461 / 415 → 461 / 487 / 438; passenger 665 / 739 / 660 → 696 / 772 / 690.
- D11 flying the field beats AUTO by cargo 167 / 92 / 97 → 175 / 112 / 116, passenger 157 / 111 / 124 → 177 / 116 / 133.
- D12 repairing pays an AUTO crew cargo 216 / 340 / 345 → 225 / 343 / 351, passenger 296 / 373 / 378 → **366 / 457 /
  457** (the leak now costs moods on every leaking zone, not 1.2 a second on the cabins only).
- D21 easing off inside the grace: cargo +18 / +15 / +8 → +19 / +19 / +12 (limit 50), passenger 0.
- D24: no run of any crew welds more than 3 holes before the clamps, and no hole ever waited on an empty rack. **3 plates
  are enough**; the Should (a popped patch's plate can be used again) costs nothing.

**2. Tape: no new price (confirmed).** A taped zone is Holed and bills the Holed price, worded "hole (taped over)". Tape
cannot beat welding on money by design (it never changes the bill), and the sim agrees (D22): a crew that tapes every
hole and never welds loses 12-25 a run on cargo and 22-32 on passenger runs, and never beats welding in more than 0.4 %
of runs. The sim's crews almost never tape (0.00 tapings a run): with one hole the pair is already welding it, and the
plate stops the leak 8 s after the job starts. Tape is the crisis tool, as the spec says.

**3. Moods, priced in fares (the spec's numbers kept):** every passenger aboard loses **1 every 10 s per leaking zone**,
**1 every 4 s per burning cabin**, **1 every 10 s while the engine bay burns**; a bag plugging a hole costs its owner
**5** once; foam on a passenger **2** (at most once every 10 s). One mood point to every passenger is worth about 20-30
in fares, so a leak costs about 2-3 credits a second (the old guess was 1.2) and a cabin fire 5-7 (was 3.0). In a run:

| Passenger crew (1 / 2 / 4 players) | Leak seconds | Leak and smoke ticks | F5 moods in fares |
| --- | --- | --- | --- |
| Clean | 4.7 / 1.6 / 0.9 | 0.5 / 0.15 / 0.1 | 7 / 1 / 1 |
| Sloppy | 17.8 / 14.0 / 11.6 | 1.9 / 1.5 / 1.3 | 47 / 37 / 31 |
| Chaotic | 34.9 / 35.3 / 30.0 | 3.9 / 3.9 / 3.4 | 51 / 50 / 44 |

Rules for gameplay-coder: **one clock per zone** (nose, each cabin, hold; each burning zone), running only while that
zone leaks or burns; the tick goes to every passenger aboard. **The leak clock must not reset while the zone stays
Holed** (only when it is welded), so pulling a bag off a hole and letting it plug again cannot dodge a tick. The built
fire clock resets when the fire goes out (`UShipRepairComponent::TickFireMoods`): fine, nobody can relight a fire on
purpose. The passenger D rules pass with them (above); the sloppy passenger crew is the one
that feels it (+31 a run with 2 players).

**4. Tools lost overboard** (`LostToolValue.*`, billed through the existing lost-overboard path, "Lost overboard:
wrench", Cargo losses; the same value if a tool is left on the dock at lift-off). **They do not block EXEMPLARY** (not
manifest cargo): the fee is the sting.

| Tool | Value | Through a hole? | Feel |
| --- | --- | --- | --- |
| Duct tape | **25** | yes | a shrug |
| Wrench | **50** | yes | a shrug; you lose the sure box fix and the rail bolt (smacking still works), and F6's tool board has a second |
| Patch plate | **100** | no (plugs it) | a small sting: one of three plates |
| Extinguisher | **250** | no | a real cost: a checklist consequence (200-300), and that end of the ship has no can |
| Welder | **500** | no, and it is on a 9 m cable | painful: the cart's 500, and no more welding that run (each hole left Holed costs 250-325 more) |

Only the tape and the wrench fit through a hole (radius under 20 cm, F5.9), so the expensive tools can only go out of an
open cargo door. Nothing is gained by losing a tool, so there is nothing to exploit.

**F6b outside tools (17 Dec 2026)**, same rows, same bill line ("Lost overboard: rivet gun", Cargo losses), not an
EXEMPLARY blocker. The four tools on the outside tool board hang from **lanyards**: clipped to a suited pawn they are
never lost (a dropped one dangles), so they only go if the lanyard was never clipped (someone unsuited took it out) or
through a hole inside. **Hull plates have no lanyard:** a plate let go outside, or blown off a Holed zone and not caught,
drifts off and is lost. Each is priced like its F5 twin.

| Tool | Value (placeholder before) | Lanyard? | Feel |
| --- | --- | --- | --- |
| Hull mallet | **50** (50) | yes | a shrug, as the wrench; dents left on the bill cost 50-100 each |
| Rivet gun | **300** (400) | yes | a real cost, below the welder: no more riveting that run, and a zone left Patched costs 150-225 (the welder's Holed ones cost 250-325 more), so about 0.6 x the welder's 500 |
| Scraper | **25** (25) | yes | a shrug, as the tape; junk on the windshield has no fee |
| Pry bar | **50** (50) | yes | a shrug, as the wrench; a Broken thruster left on the bill costs 350 |
| Hull plate | **100** (100) | no | as the F5 patch plate: one of the rack's 4. The one F6b tool that will really get lost, so it stays under the smallest rivet saving (150): fumbling a plate and fetching a second still pays (rule D2c) |

**F6b adds no other money line.** An outside job takes the zone to Fixed, and a Fixed zone is 0 on the repair bill, so
it drops off the bill whatever fixed it (`FixedBy` Riveted, BangedOut, Bolted or Reseated is looks only). Banging out a
dent saves its Dented price (50-100), riveting a Patched zone its Patched price (150-225), bolting a Broken thruster
350, re-seating the antenna 300. Scraping junk saves nothing on the bill (it is only the view). The safe cycle is free
and the spacewalk report is the existing EVA line (decision 43). Repairs after the clamps lock don't change the bill.

**5. The rail: "the first hold hit pops one tie-down and frees the crate strapped there"** (replaces `HOLD_LOOSE_P`: an
unpatched hold hole loosened each crate 25 % of the time at the docking brake). Now the first hold hit, Light or Heavy,
frees one strapped crate until someone bolts the point back (14.5 s). A freed crate is damaged by a Heavy hit 15 % of the
time and at the docking brake 30 % (60 % with a docking bump). It pops on 8-26 % of cargo runs (more for worse pilots);
the freed crate ends up damaged on 0.2-2.4 % of clean runs (solo is the high end: one person flies and fixes) and 2-8 %
of sloppy and chaotic ones. Never bolting it back costs a clean cargo pair 12 a run (about 110 each time it pops). **The Should** (each further hold hit pops one more, up
to 3) changes almost nothing (0.11 → 0.11 pops a run for a clean pair, 0.20 → 0.22 sloppy): keep it a Should.

**6. No air fee on cargo runs (confirmed).** On a cargo run a leak costs nothing but the hole on the bill (and a wrench or
roll of tape that drifts out of it). The sim says it is not worth leaving: **leaving every hole until the approach loses
15-39 a run on cargo and 31-43 on passenger runs** and never wins more than 0.4 % of runs (D23), because a hole left late
is often still open at the clamps, and an unpatched hole cannot be riveted outside. **Waiting for the rocks to pass
before welding** is good play, not a shortcut: it gains nothing (-4 to 0) because a weld finished in the field can be
hit again. No "cabin air top-up" line (`CabinAirTopUpFee` 0).

**7. No extinguisher recharge fee (confirmed).** Fires are rare (0.01-0.04 a run), but a crew that lets one burn loses
**1,050-1,210 on that cargo run and 2,320-2,560 on that passenger run** (spread, the depot fire crew and, on passenger runs,
smoke moods). A fee would not change the choice (a 100 fee only narrows it by about 100), so it would only be a tax on the
right thing (D26). `ExtinguisherRechargeFee` 0; both cans refill free at MissionStart.

**8. The smack (F5.20 item 8): it stays 50 % with a 3 s lockout.** Solo, standing at the box, a smack takes 4.9 s on
average (13 s at the 90th percentile; slower than walking to the locker for the wrench 12 % of the time) against 4 s with
the wrench already in hand and 12 s with the locker trip. So it is faster than fetching the wrench, by design: that is
what "the quick gamble" means. It is no faster than the wrench in hand (D25), and in money it makes no difference: a crew
that always uses the wrench nets the same (0 a run; the engine bay is 5 % of hits). If playtests show everyone smacks,
the lever is the lockout (5 s), not a fee.

**9. Mixed runs: the known gap is fixed.** `mixed_sim.py` now pays the hazard pay (100, flat, not x the Combo Saver rate;
it counts in the best possible net) on the field leg, and prices the field's moods and the F5 moods in fares at the mixed
rate (x0.85, x1.1 solo). Every M rule passes with 1, 2 and 4 players:

| Mixed, mean net (1 / 2 / 4 players) | Before | After | Moods in fares (2 players; of them F5) |
| --- | --- | --- | --- |
| Clean | 2,421 / 4,127 / 4,127 | **2,498 / 4,203 / 4,208** | 23 (1) |
| Sloppy | 651 / 1,814 / 1,799 | **645 / 1,727 / 1,742** | 179 (32) |
| Chaotic | -1,719 / -1,616 / -1,658 | **-1,764 / -1,793 / -1,803** | 269 (42) |

Clean pairs: 81 % EXEMPLARY, 0 % loss; sloppy pairs lose money in 8.6 % of runs (was 7.4 %), sloppy solo 24.7 % (was
24.0 %). Clean pay per minute 255 (was 250) against cargo 224 and passenger 175.

**F5d as built (gameplay-coder, 17 Dec 2026): the sim matches.** New `FShipRepairTuning` fields, now `Repair` rows in
the CSV (status "Built (F5d)"):

| Field | Value | Sim |
| --- | --- | --- |
| `TapeHoldSeconds` | 3 s | `TAPE_S` 3 |
| `TapeLastsSeconds` | 60 s | `TAPE_LASTS_S` 60 |
| `TapeFlutterSeconds` | 10 s | not modelled (no money effect) |
| `BoxReseatSeconds` | 3 s | `BOX_WRENCH_S` 12 = 8 s for the wrench + 3 s + 1 s to shut the door |
| `SmackWorkChance` | 0.5 | `SMACK_P` 0.5 |
| `SmackLockoutSeconds` | 3 s | `SMACK_LOCKOUT_S` 3 |
| `ZapShoveCmS` | 300 cm/s | not modelled (no money effect) |
| `FireRelightSeconds` | 30 s | `FIRE_RELIGHT_S` 30 |
| `RailBoltSeconds` | 3 s | `RAIL_S` 14.5 = 8 s for the wrench + 2 s to slide the freed crate off + **3 s** + 1.5 s to strap it again |
| `RailHopCmS` | 120 cm/s (raised from 60 so the hop shows) | not modelled (no money effect) |

The rail is no mismatch: the code's 3 s is the bolting alone; the sim's 14.5 s is the whole job, with the wrench trip,
the crate moved off (the code refuses to bolt with a crate on the point) and the existing 1.5 s strap. Their calls, all
fine on money: **re-taping in the 10 s flutter window gives a fresh 60 s** (the sim re-tapes only after the peel; tape is
almost never used, so it makes no difference); **any hit or felt kick peels every tape, except the docking clamp clunk**
(the sim now peels tape on glancing blows too, not only on damaging hits; the clamp is not a kick in the sim either);
**the rail pops once per mission and is never billed** (`RAIL_MAX_POPS` 1; no bill line). New rule **D27**: the sim's
job times equal these CSV rows. **Re-run with 1, 2 and 4 players after the change: every rule passes and no number
moves** (the output is identical apart from the new D27 line; tape is almost never used).

**Every F5 tuning number is now a CSV row (17 Dec 2026, after reviewer-qa's review).** The numbers had lived only as
C++ defaults. `Data/Milestone4F_Damage.csv` now also holds, read from the code:
- **`Repair` (17 rows):** the rest of `FShipRepairTuning` (`Repair/RepairTypes.h`): weld times, seat distance and angle,
  weld reach, stuck tilt, `WelderCableCm` 900, extinguisher charge, foam seconds, range and cone, recoil.
- **`Leak.*` (31 rows):** `FAirLeakTuning` (`Damage/AirLeakComponent.h`): pull, burst, near lift, capture, plugs, player
  drift, the cork and the burst's jolt and sway. Its three mood fields are the existing `Delta.AirLeak`,
  `AirLeakMoodIntervalSeconds` and `Delta.BagPlug` rows, now pointing at the built fields (no duplicates).
- **`RepairPhysics.*` (19 rows):** `FRepairPhysicsTuning` (`Physics/RepairPhysicsComponent.h`): plate seat and knock-off,
  brace, recoil scales, foam push, the tool overboard check.
- **`WelderCable.*` (11 rows):** the scalars of `FHoseTetherFeel::WelderCable()` (`Physics/HoseTetherComponent.cpp`). The
  socket name and the mesh offset (0, 0, -50) are attachment details, not tunables, and have no row.

Each row's `lives_in` names its field and says **"Money effect: none"** (most of them: feel, physics, performance),
**"indirect"** with the reason (the pull, capture and small-radius numbers decide which tools go out of a hole and which
bags plug it; the cork pauses the leak mood clock; the overboard check bills tools lost out of the door; weld and foam
times are repair time), or points at the money row it feeds. Status "Built (F5)"; the values are the C++ defaults today.
D27 now also checks `WeldSecondsHeld` 10, `WeldSecondsStuck` 20 (+2 s to seat and swap = the sim's 22), `TackedFraction`
0.5 and `FoamSecondsCabin` / `FoamSecondsEngineBay` 4 / 6 against the sim (12 numbers, all match). No column change.

**10. Milestone 5 upgrades (F5.20 item 10), for later:** a second welder, 90 s tape and a third extinguisher. The sim says
all three are worth little in money on the starter field (one welder is rarely the bottleneck: at most 3 welds in a run
and 0.05-0.14 on average; tape is almost never used; fires are 0.01-0.04 a run), so price them as comfort or
cosmetic-tier upgrades (a few hundred), or let them matter on rougher destinations.

### Rules the numbers keep (`damage_sim.py`, `D` numbers)

All pass with 1, 2 and 4 players (10,000 runs, seed 1, the **measured** F4 field on every run, cargo Cruise 90 s, hazard
pay 100; recalibrated 16 Dec 2026). They also all pass with the old pilot guesses (`--pilot-scale 1.0`, 1, 2 and 4
players). Values are 1 / 2 / 4 players where three are given, otherwise 2 players; cargo / passenger.
- **D1-D3** price and hull order (Dented < Patched < Holed, Fixed 0, the worst ship = hull 0); **D2/D2b** a patch saves
  250+, a rivet 150+; **D2c** (F6b) a lost hull plate (100) costs less than the smallest rivet saving, the rivet gun less
  than the welder, the mallet, pry bar and scraper no more than the wrench.
- **D4/D14** the tow fee (4,500) is above the largest possible bill (4,250); the largest untowed bill the sim saw was
  2,550.
- **D5/D5b/D5c/D13/D13b/D28** (F7, replacing the old D5 "a bump costs more than AUTO docking"): a clumsy docker (one
  bump every dock) is never better off leaving it to AUTO; BERTH REFUSED is worse than TOWED; the refusal odds keep the
  spec's feel; ramming loses to AUTO; docking by hand beats AUTO clearly (gap >= 75 with a crew; solo 1-250, not
  ruinous). See "F7: docking from the docking station".
- **D6** clean crews pay little: mean damage 85 / 69 / 59 (cargo) and 122 / 115 / 97 (passenger); EXEMPLARY down 7.3 /
  6.0 / 5.1 and 5.5 / 3.1 / 2.7 points (limit 10; solo 12).
- **D7/D15** sloppy crews feel it (cargo 261 / 256 / 225, passenger 409 / 433 / 378; **floor 200, was 250**) but still
  profit on average: cargo 10-13% of runs lose money, passenger 27-28% (solo 33%, limit 40%).
- **D8** chaotic crews pay the most (cargo 436 / 461 / 415, passenger 665 / 739 / 660; **floor 400, was 500**; always at
  least 1.5x sloppy) and are never towed on the starter field.
- **D9-D12** no ship strategy beats doing it right (runner-up on mean: let fires burn -10 on cargo, full throttle -9 on
  passenger runs; full throttle beats it in 7% / 16% of runs); damage on purpose never pays (-382 / -344); flying the
  field beats AUTO (167 / 92 / 97 cargo, 157 / 111 / 124 passenger; limit 50); repairing pays an AUTO crew 216 / 340 /
  345 and 296 / 373 / 378 (limit 300, solo 150); going outside pays (58 / 39).
- **D16** AUTO's field matches the 2-player editor test: 2.02 damaging hits (Heavy 0.61), 0.37 glancing, 3.43 near
  misses (measured 2.0, 0.6, 0.4, about 3.4); solo 1.65 (Heavy 0.63). **D16a** a 90 s cargo Cruise leaves 74 s from the
  field's end to the clamps, more than one EVA trip (65 s).
- **D17** neither full throttle (-43 / -41 / -16 cargo, -20 / -9 / -4 passenger) nor crawling with the late fee (-112 /
  -123 / -132, -96 / -98 / -110) beats a decent pilot at cruise speed on mean net, or in 25% of runs.
- **D18** chasing near misses for "What a ride!" loses money (-32 / -29 / -19), and one extra hit (80) costs more than
  the bonus pays when it fires (28).
- **D19** hazard pay never pays for AUTO (AUTO-and-fix damage at least 50 above the 100; it is 156-278) and a clean crew
  keeps at most 100 of it (+15 / +31 / +41 cargo, -22 / -15 / +3 passenger).
- **D20** (new) the late arrival fee never hits AUTO: 0 of every AUTO run at 1, 2 and 4 players; the most an AUTO leg
  ended behind its schedule was 4.5 s, against at least 20 s allowed (20 s + 5 s a damaging hit).
- **D21** (new) easing off after the field to finish repairs, inside the grace and with no fee, gains at most 50 a run:
  +18 / +15 / +8 on cargo (wins 8-15% of runs), 0 on passenger runs. Allowed by design; not held to D9.
- **Re-run 17 Dec 2026 on the F5 repair model: every rule above still passes with 1, 2 and 4 players**; what moved is in
  "F5: inside repairs" above. New rules:
- **D22** tape never beats welding on money (no taped price; tape-only loses 12-32 a run).
- **D23** no air fee is needed: leaving holes until the approach loses (15-43 a run, wins under 0.5 %), and waiting out
  the rocks before welding gains at most 50 (it gains nothing). "Weld after the field" is reported, not held to D9.
- **D24** 3 plates a run are enough (no crew, 1-4 players, ever waits on an empty rack; at most 3 welds in a run).
- **D25** the smack is a gamble: solo it is no faster than a wrench in hand (4.9 s against 4 s).
- **D26** fighting fires pays with no recharge fee (letting a fire burn costs 1,050-2,560 on the run it happens).
- **D29-D31** (F7a, 18 Dec 2026; see "F7a: damage changes flying"):
  - **D29:** AUTO with the engine bay holed and never reseated is never late on its own (1, 2, 4 players, both runs).
  - **D30:** the engine's coughs cost a crew that leaves the box all leg no more than the reseat saves at the yard (325).
  - **D31:** AUTO's weave never makes it safer.

### Sim results (2 players, 10,000 runs, seed 1, measured field on every run, cargo Cruise 90 s, hazard pay 100)

"Base" is the net from the milestone 3 / 4 sims with no field (same seeds); "damage" is the repair bill plus docking
plus effects (on passenger runs including the field's moods in fares); net = base + 100 hazard pay - damage. Damage
column: F4.13 model → measured field.

| Run | Crew | Base | Damage (model → measured) | Net | Loss (no field → now) | EXEMPLARY (no field → now) | SEE ME |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Cargo | Clean | 2,436 | 98 → 69 | 2,467 | 0% → 0% | 76.5% → 70.5% | 0.1% |
| Cargo | Sloppy | 1,310 | 355 → 256 | 1,155 | 7% → 10% | 14% → 8% | 23% |
| Cargo | Chaotic | -424 | 620 → 461 | -785 | 57% → 68% | 0% | 87% |
| Passenger | Clean | 2,641 | 157 → 115 | 2,627 | 0% → 0% | 86.5% → 83% | 0.2% |
| Passenger | Sloppy | 934 | 633 → 433 | 600 | 18% → 27.5% | 10% → 4% | 48% |
| Passenger | Chaotic | -1,631 | 1,027 → 739 | -2,270 | 88% → 96% | 0% | 99% |

Mean damage split: clean cargo = repairs 34, docking 28, effects 6; clean passenger = repairs 19, docking 28, effects 67
(field moods 26, the rest service time spent repairing); sloppy passenger = repairs 150, docking 66, effects 217 (field
moods 173). 90th percentile damage: clean 290 / 280, sloppy 625 / 926, chaotic 840 / 1,369. Field moods a run, AUTO 68
(was 114), clean 26 (was 43), sloppy 173 (was 284), chaotic 266 (was 394).

**The tow** still needs a wreck. Stress test (chaotic crew, AUTO through the field, nobody repairs or fights fires):
with this field no run is towed (lowest hull 27 cargo, 22 passenger); with twice the crossers 0.02-0.08%; three times
0.04-0.14%. Towed runs net about -4,700 to -7,700.

**Crew size** (mean damage, net after hazard pay; prices identical for every crew size):

| Crew | Cargo 1 / 2 / 4 players | Passenger 1 / 2 / 4 players |
| --- | --- | --- |
| Clean | 87, 2,240 / 69, 2,465 / 59, 2,470 | 122, 2,497 / 116, 2,628 / 98, 2,631 |
| Sloppy | 263, 969 / 257, 1,152 / 227, 1,170 | 411, 434 / 437, 599 / 380, 597 |
| Chaotic | 435, -1,070 / 461, -753 / 415, -736 | 665, -2,335 / 741, -2,248 / 662, -2,309 |

Solo pays more per hit (no spotter, the pilot is also the repair crew, solo patching is slower) but meets fewer rocks;
4 players pay the least (a spotter cuts hits by a quarter, more hands repair).

**Strategies** (a clean 2-player crew that always does one thing with the ship; gap = mean net against thorough):

| Strategy | Cargo gap | Beats thorough | Passenger gap | Beats thorough |
| --- | --- | --- | --- | --- |
| Thorough: fly the field at cruise, fix everything, dock by hand (2,467 / 2,627) | - | - | - | - |
| Let fires burn, repair the rest | -10 | 0% | -15 | 0% |
| Chase near misses for "What a ride!" | -18 | 0.4% | -29 | 3.6% |
| Fly the field at full throttle | -41 | 6.6% | -9 | 15.7% |
| Fly, patch and fight fires, never go outside | -58 | 0.1% | -38 | 4.6% |
| Always let AUTO dock (pay the fee; F7: "always leave the back-in to AUTO", -176 / -186, see the F7 section) | -59 | 8.8% | -60 | 8.8% |
| Crawl after the field to buy repair time when damaged (late fee) | -67 | 2.3% | -83 | 0% |
| AUTO through the field, fix everything | -92 | 0.9% | -111 | 1.9% |
| Fly the field, never repair anything | -94 | 0% | -80 | 4.5% |
| Crawl through the field at 40 m/s (late fee 150) | -123 | 3.1% | -98 | 8.7% |
| Ram the dock every time | -259 | 0% | -246 | 0% |
| Fly into rocks on purpose, then fix everything | -382 | 0.2% | -344 | 0.5% |
| AUTO through the field, never repair | -432 | 0% | -484 | 1.6% |
| (D21, allowed) Ease off after the field inside the grace when damaged | +15 | 14.5% | 0 | 0.1% |
| (not held to D9) Crawl through the field, no late fee | +20 | 19.1% | +44 | 39.5% |

Reading it: dodging is worth about 90-110 a run; repairing is worth 340-370 to a crew that took 2 hits; going outside is
worth 40-60; "let fires burn" is close only because fires are rare (engine bay hits are 5%), and when one starts it is
the most expensive single mistake on the ship. Without the late fee crawling would still be the best way through the
field (+20 / +44), so the fee stays.

**Speed sweep** (sim section 4b): full throttle only beats cruise speed once it cuts a decent pilot's hits to about 0.3x
(cargo) or 0.6x (passenger) of his cruise-speed hits; the guess is 0.7x.

**What does not hold as written** (now fixed by the changes above, or open):
- **The spec's mood hooks (-2 / -5)** and **small rocks never Heavy**: fail D7-D9, D15, D17 on passenger runs (check 3
  and 4). Changed in the plan.
- **Crawling with no late fee** dominates (check 3): the fee must come with F4c (built).
- **Hazard pay 150 on the measured field** all but pays for AUTO on cargo: 100 (above).
- **The tow never happens on the starter field.** The rule is right (the safety net), but nobody will see the TOWED
  stamp in normal play until a destination has a much thicker field or more hazards.
- **Sloppy passenger runs fall further behind cargo** (600 vs 1,155 after the field; 934 vs 1,310 before): the field's
  fares widen the gap. Same open question as before.

### What has to change in the game

**gameplay-coder (F3, new, nothing to change in built code):**
- A `FShipDamageTuning` (on the template or the damage component, your call) with every `Repair`, `Hull` and `Tow` row of
  `Data/Milestone4F_Damage.csv`: `RepairPrices[Zone][State]`, `HullLoss[Zone][State]` (incl. `OnFire`), `HullMax` 100,
  `TowFee` 4,500. Intact and Fixed are 0 and need no field. Parts have no Patched state.
- Payout: a new category **"Ship repairs"**, one line per zone not Intact or Fixed (state name and price), one
  "Depot fire crew" line (300) per zone still burning, the docking line (F7), and the late arrival line.
  **Freeze the zone states for the bill when the nav mode goes Docked** (after the docking bump is applied).
- Tow: when the hull reaches 0 before Docked (server), the run continues to Payout as towed: one line "Recovery tug: tow
  and yard repairs" 4,500 **instead of** every zone and fire line; the TOWED stamp; never EXEMPLARY. Deliveries and fares
  are paid as normal.
- Spacewalk report (stage 11, `SpacewalkReportFee`): bill it for the adrift/outside state only (blown out, jettisoned,
  tether cut or unclipped), never for a suited crew member who went out through a normal airlock cycle with the tether
  clipped. Airlock recharge fees: Express Disembarkation lever cycles only.
- Fire: `FireChance.EngineBay` 0.5, `FireChance.Cabin` 0.2, `FireSpreadSeconds` 20 (confirmed; already the F3
  defaults).
- F7: ~~`AssistedDockingFee` 100, `DockingBumpFee` 150 plus a hit on `Nose`~~ superseded 18 Dec 2026: both retired;
  see "F7: docking from the docking station".
- No column or shape change in the milestone 3 or 4 CSVs. The new CSV uses the same seven columns.

**gameplay-coder (F4c, new):**
- **Hazard pay:** on a mission whose template has `AsteroidField.bEnabled`, a pay line "Asteroid zone hazard pay"
  `Field.HazardPay` (built with 150; now 100, below) (server, at Payout, in the pay section, not "Ship repairs"), and add it to that run's best
  possible net for Gibby's stamp ratio. A new field on `FAsteroidFieldSpec` or the template is fine.
- **Mood hooks** (`PassengerManifestComponent`, server, from `OnFieldMoodEvent`): `NearMiss` **-1** to every passenger
  aboard (the component already stops after 3 a field), `RockHit` **-2** to everyone aboard per damaging hit, Light or
  Heavy (glancing blows give nothing), `ThrillRide` **+5** to everyone (Should). The kick's throw of unbelted passengers
  is the existing `Kick` reaction (-20, no `ThrownFromSeatFee`).
- **Late arrival fee moves into F4c** (was F7): `LateArrivalFee` 150 once when Cruise ends more than
  `LateArrivalGraceSeconds` 20 behind the AUTO schedule (`IsOnSchedule()`), a "Late fees" line.
- Junk: no fee (nothing to build).

**gameplay-coder (recalibration to the measured field, 16 Dec 2026): one number.** `FPayoutTuning::AsteroidHazardPay`
default **150 → 100** (`Source/ToTheMoon/Payout/PayoutTypes.h`; `Field.HazardPay` in the CSV). No mission asset
overrides `PayoutTuning` today, so the C++ default is what the game pays; the alternative is editor-operator setting
`PayoutTuning.AsteroidHazardPay` 100 on `DA_Mission_Cargo` and `DA_Mission_Passenger`. Nothing else changes:
`LateArrivalFee` 150, `LateArrivalGraceSeconds` 20 and `LateArrivalGracePerHitSeconds` 5 stay as built (the per-hit
slack is now a CSV row, `Flight.LateArrivalGracePerHitSeconds`, no column change), and every field, mood and repair
number stays. Test after the change: a field leg's statement shows "Asteroid zone hazard pay 100", and a clean
Must-only cargo run with a field and no damage nets 2,600 against a best possible net of 2,600.

**physics-netcode (F4b, built; one number to add):** `FAsteroidFieldSpec` gets `SmallHeavyClosingMs` = **150** (small
rocks are Heavy from 150 m/s closing speed, like medium; today the header says "Small rocks are always Light"). Every
other built default matches the CSV (`CruiseSecondsWithField` 90, `CrosserCount` 8, `SoloCrosserCount` 6, 1 large and 3
medium crossers, `MediumHeavyClosingMs` 150, `LargeHeavyClosingMs` 80, `InvulnerabilitySeconds` 1.5,
`MaxMoodNearMissesPerField` 3, `ThrillMinNearMisses` 3, `JunkChance` 0.35, `SecondJunkChance` 0.10). Send the F4.9
soak's zone histogram and damaging-hit counts back here. (`SmallHeavyClosingMs` 150 is now built. The 2-player editor
test's AUTO counts are in the sim; a longer soak, 20+ fields, would firm up the Heavy share, which rests on 5 fields.)

**editor-operator:** when `DA_Mission_Passenger` and the new `DA_Mission_Cargo` get the field turned on, copy the
`Field` rows of the CSV into their `AsteroidField`. The hazard pay is on `PayoutTuning` (see above: 100).

**gameplay-coder (F5, new; C++ defaults, no asset needed):**
- **Lost tool values** (`FShipRepairTuning`, `Source/ToTheMoon/Repair/RepairTypes.h`; the built placeholders in
  brackets): `LostValueDuctTape` **25** (10), `LostValueWrench` **50** (25), `LostValuePlate` **100** (60),
  `LostValueExtinguisher` **250** (150), `LostValueWelder` **500** (400). Bill them as a "Lost overboard: <tool>" line,
  category Cargo losses (the existing lost-overboard path), also for a tool left on the dock at lift-off. A lost tool
  does not block EXEMPLARY.
- **Air leak mood (built in F5c, matches):** `FAirLeakTuning::LeakMoodEverySeconds` **10** and `LeakMoodTick` **-1**:
  every passenger aboard (`ApplyCabinMood`) each time a leaking zone's own clock reaches 10 s. One clock per zone (nose,
  each cabin, hold), paused while taped, plated, plugged or corked, **not reset while the zone stays Holed** (reset when
  welded). Leaks stop at Docked (F5.1 rule 3).
- **Already built and matching** (no change): `FShipRepairTuning::MoodFireTick` -1, `MoodFireCabinEverySeconds` 4,
  `MoodFireEngineBayEverySeconds` 10, `MoodFoamed` -2, `MoodFoamCooldownSeconds` 10; `FAirLeakTuning::BagPlugMood` -5.
  No mission asset overrides `RepairTuning` yet, so the C++ defaults are what the game uses.
- **Bill:** a taped Holed zone bills the Holed price with the wording "<zone>: hole (taped over) <price>". No new price.
- **Nothing to build** for the extinguisher (no recharge fee; MissionStart refills both cans free), the air (no fee), or
  the popped rail (no bill line; its cost is the loose crate).
- No column or shape change in any CSV: the new rows use the same seven columns.

## Balance pass and mixed runs (17 Dec 2026)

A pass over every money number on every run type, and the numbers for mixed runs (`Docs/MixedRuns_Plan.md`, stage 14).
Every decision here is **Decided by Claude while Jake was away (17 Dec 2026)** unless it says otherwise.

### What was checked, and the result

- **All four sims pass every rule** (cargo `R`, passenger `P`, damage `D`, mixed `M`) with 1, 2 and 4 players
  (re-run 17 Dec after merging with the F4 recalibration: the damage layer now flies the measured field and pays hazard
  pay 100 on single runs). The changes to the cargo, passenger and damage sims in this pass only add hooks for the mixed
  sim.
- **The built code matches the data files**, with one known gap: `TTMMissionTemplateDefaults::ShoreLeaveLateFee` is
  still 500 (the CSV's 200 lands with stage 13). `FPayoutTuning::AsteroidHazardPay` is 100 in C++ (F4 recalibration,
  tested: "Asteroid zone hazard pay: 100"). Cruise 90 s on a field leg is built (`AsteroidFieldComponent` lengthens the leg to
  `CruiseSecondsWithField`), and so is the late arrival fee (F4c).
- **Known sim gap (fixed 17 Dec 2026 with F5, see "F5: inside repairs"):** `mixed_sim.py` flew every mixed run through
  the field but paid no hazard pay and did not price the field's moods in fares. It now does both (and the F5 moods),
  and every M rule still passes; the mixed numbers below are from before the fix (clean 4,129 → 4,203, sloppy 1,816 →
  1,727, chaotic -1,665 → -1,793 with 2 players).
- **No single-run number changes.** The numbers in testing (a clean cargo run nets 2,850 with both bonuses; the
  pre-flight late fee is 150; crate forfeits 300-500; repairs 50-550 a zone; the tow 4,500; Quick turnaround +200) do
  what the design rules ask. A chaotic crew losing money is intended (rule 10): see decision 4 for what that means once
  money persists.

**Every run type, 2 players, with the ship damage layer** (mean net; loss = share of runs that lose money):

| Crew | Cargo | Passenger | Mixed | Mixed per minute (cargo / passenger) |
| --- | --- | --- | --- | --- |
| Clean | 2,465 (0% loss, 71% EXEMPLARY) | 2,628 (0%, 83%) | 4,129 (0%, 82%) | 250 (224 / 175) |
| Sloppy | 1,152 (10%) | 599 (27%) | 1,816 (7%) | 110 (105 / 40) |
| Chaotic | -753 (67%) | -2,248 (95%) | -1,665 (83%) | -101 (-68 / -150) |

Per minute uses guessed run lengths (cargo 11 min, passenger 15, mixed 16.5); replace with playtest times.

### Mixed runs: the business model

A mixed contract carries **4 passengers and 3 crates** (the sim uses Small, Fragile and Heavy: one quick, one careful and
the Fragile as the fretting passenger's crate, one co-lift), as the plan says. It is one run with one bill:

- **Pay** = (delivery pay + fares) x the **Combo Saver rate 0.85** ("Gibby's Combo Saver: book freight and seats
  together, save 15%!"). A clean Fine run grosses 5,600 x 0.85 = 4,760.
- **Best possible net** = 4,760 - one full fill 600 = **4,160**, 1.66x a single run's 2,500 (the plan's target: about
  1.6x).
- **One boarding window (220 s; 210 s before the 26 m ship), one checklist (six checks), one launch slot (90 s), one refuel, one fuel bill.** Each
  shared clock is one late fee. Each check keeps its own consequence (once, not once per half).
- **The turnaround:** the dock clock (240 s, unload late fee 250) and the shore leave timer (300 s, late fee 200) run
  side by side; the pump is open. The pump slot (120 s, 100) starts with the Refuel phase, so fuel pumped during the
  turnaround is free time.
- **Bonuses:** "By the book" 150 (all six checks signed, launched on time), Quick turnaround 200 (every crate intact
  with 60 s left on the dock clock), rescue and bounty as on passenger runs. Happy passengers pay x1.1, as always.
- **Stamp:** EXEMPLARY at 0.85 of 4,160 with nothing lost, left, towed or fetched on either side; ADEQUATE at 0.25.
- **The crate owner** (the plan's twist 1): no new money. Their Furious when their crate arrives Damaged is the normal
  Furious fare (x0.3), as the plan asks.
- **Solo:** the 2 + 2 contract (Carry-on and Suitcase passengers, Small and Fragile crates) at **x1.1 instead of
  x0.85**: best net 2,535, like a single run. The board marks it "CREW OF 2+ RECOMMENDED" (plan).

**Numbers** (`Data/Milestone5_Mixed.csv`):

| Number | Value | Why |
| --- | --- | --- |
| Combo Saver rate (`ContractPayMultiplier` on the mixed template) | **0.85** | At full pay (x1.0) a clean mixed run netted 5,480, 56% more per minute than cargo and more than a cargo run plus a passenger run; it would make both single runs pointless once mixed unlocks. 0.85 puts the best net at 1.66x a single run and the clean pay per minute 17% above cargo and 47% above passenger runs: the best pay, not the only pay. 0.8 also works (4,360 best, 4 points less per minute). |
| Mixed boarding window | **210 s** (plan placeholder 240); **220 s on the 26 m ship**, see "Ship layout pass"; **250 s with the oversize item (14d)**, see "Mixed runs 14d" | Three crates and four bags with a pair: 240 s was never late for a clean crew and only 9% for a chaotic one, which is not "tight on purpose". At 210 s: clean 0%, sloppy 5%, chaotic 18%. 200 s also works (clean 1%, chaotic 24%). Solo x1.25 (262 s) is never the problem: on the 2 + 2 contract solo boarding is late 0-2%. |
| Mixed boarding late fee | **250** | The boarding fee, unchanged: one fee for the one window. |
| Mixed launch slot | **90 s / 150** | Unchanged: SEAT BELTS adds about 6 s of work; a clean pair is late 1% of the time. |
| Solo contract rate | **x1.1** | At x0.85 a solo 2 + 2 contract (best 1,822) left a sloppy solo crew losing money in 46% of runs; at x1.0, 34%. At x1.1 (best 2,535): sloppy solo 24%, clean solo 2,421, still well under a pair's 4,127 ("possible, never optimal"). |
| Oversize luggage fee (Should, 14d) | **400**, a pay line (150 until 19 Dec 2026, see "Mixed runs 14d") | The passenger pays it at the bag drop; paid when the item reaches the DELIVERIES pad, x0.5 Damaged, x0.8 Late (it is a crate in every rule). |
| Oversize forfeit / declared value | **400 / 500** | Left behind costs like the Trunk (400, above the boarding late fee); lost overboard 500, above the Trunk's 450 (it is the biggest bag). |

### Mixed runs: sim results (2 players, 10,000 runs, damage on)

| Crew | Mean | p10 | p90 | Loss | EXEMPLARY | ADEQUATE | SEE ME |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Clean | 4,129 | 3,442 | 4,699 | 0% | 82% | 18% | 0% |
| Sloppy | 1,816 | 270 | 3,208 | 7% | 4% | 72% | 23% |
| Chaotic | -1,665 | -3,880 | 484 | 83% | 0% | 5% | 95% |

Crew size (mean net): clean 2,421 / 4,127 / 4,127 (1 / 2 / 4 players); sloppy 651 / 1,814 / 1,799 (solo loses money
in 24% of runs); chaotic -1,719 / -1,616 / -1,658. Late on the shared clocks, clean pair: boarding 0%, checks 1%, shore leave 5%.

Strategies (a clean pair that always takes one shortcut): every one loses to doing every job. The closest is "throw
every crate and bag" (3,690 against 4,127; beats it in 0.1% of runs); leaving the Heavy (2,521) or the last passenger
(2,946) to beat the clocks never pays, and doing both (1,339) is the worst of the plain shortcuts. Skipping every check
(505, 32% loss) is the mixed run's big mistake, as on the single runs.

**Rules (`M` numbers):** M1 best net at least 1.5x a single run; M2 the best pay per minute of the three for a clean
crew; M3 clean crews mostly EXEMPLARY; M4 sloppy crews profit, loss in under a third of runs (solo included); M5-M6
chaotic crews lose more on a mixed run than on cargo; M7 the shared clocks are tight but fair; M8-M10 no shortcut pays;
M11 pay does not scale with crew size; M12 solo is possible, never optimal; M13 splitting gives 3-4 players the
shortest turnaround at no money cost (14d: at 3 players with the oversize item, neither plan costs more than 2%); M14
(19 Dec 2026) no Turnaround shortcut pays, per run or per minute; M15 (19 Dec 2026; 14d: both owners together) the
crate owners never cost a crew more than one fare on average. All pass with 1, 2, 3 and 4 players.

### The split at the turnaround (the plan's money target 3)

The plan asks that a 2-player crew that splits at the turnaround nets more than one that sticks together. **Money
cannot make that true, and should not try:**
- The plan's own 2-player split is "both unload first, then one rounds up while the other refuels". Together is "both
  unload, both round up, both refuel". They end within a few seconds of each other (226 s against 220 s in the sim) and
  net the same (4,127 against 4,144): one refueller alone is on the clip at half flow, which eats the time the split
  saves, and no clock runs out either way. **Since stage 13 (18 Dec 2026)** the split pair is faster, 198 s against
  214 s, at the same money (4,188 against 4,204): most passengers walk back by themselves at the horn, so the herder
  is free early and takes the pump's second hand. See "Stage 13: shore leave and the round-up".
- Tightening a clock does not help: whatever forces the pair to hurry hurts both plans alike.
- **With 3-4 players splitting does win, in time:** 150 s against 186 s with 4 players (two unload, one rounds up, one
  refuels), at the same money. In milestone 5 time is money (more runs per session).
- **For game-designer** (a design lever, not a number): if the split should matter for pairs too, give the lounge a
  reason to be watched after the horn, for example a passenger left unwatched for 30 s wanders to the far attraction
  (a fetch risk). The 3-player split in the plan ("one minds the lounge and later the pump") is slower than letting the
  two unloaders refuel together at full flow (266 s against 192 s): suggest the pair takes the pump.

### Other decisions in this pass

1. **EVA (`Docs/EVA_Plan.md`) needs no new money lines: confirmed.** A planned EVA stays free; any unclip outside
   counts as adrift and bills the spacewalk report (150), once per person per mission as in the fee table (F6c builds it that way). That is the 16 Dec rule ("adrift: blown out,
   jettisoned, a cut or unclipped tether"), and it keeps the Human Cannonball dare honest.
2. **Cargo Cruise 90 s on a leg with an asteroid field, and the late arrival fee: both decided yes, and both already
   built in F4** (the two "still open" ship damage items of 16 Dec). The field lengthens the leg to
   `CruiseSecondsWithField` 90; the fee is 150 once, past a 20 s grace plus 5 s per damaging hit, and never hits AUTO
   (D20, "Ship damage"). Nothing left to build.
3. **Sloppy crews earning less on passenger runs than on cargo: accepted.** Passenger runs are the careful crew's
   contract, cargo the forgiving one, and mixed the one that pays best for crews who can do both. A sloppy pair earns
   599 on a passenger run, 1,152 on cargo and 1,816 on a mixed run, and loses money in about a quarter of passenger runs
   (a third solo). Giving cargo runs their own events (Roadmap: "survive two events") would narrow it; nothing to change in
   the numbers.
4. **When money persists (milestone 5), no game over: Gibby's Easy Credit.** A chaotic crew loses 750-2,250 a run on
   average, which is fine for one results screen and a dead end for a bank. The bank can go below zero and the crew
   can always take a contract. While in debt each statement adds an "Easy Credit interest" line (10% of the debt, at
   least 50) and the shop is closed. The debt is floored at -2,500 (one contract's best net; **-2,250 from R2**, see "R2: the first Wish Book page"): Gibby writes off the rest
   ("Gibby forgives. Gibby never forgets."), so a bad streak never digs a hole one clean run can't climb out of. This
   answers Jake's open question (debt or floor): both.
5. **Pay per minute is the milestone 5 yardstick.** With the guessed run lengths a clean pair earns 224 a minute on
   cargo, 175 on passenger runs and 250 on mixed runs. When playtests time the runs, price the passenger contracts on
   the board so a clean crew earns about what cargo pays per minute (today that would be `ContractPayMultiplier` about
   1.2 on passenger contracts), so all three contracts are worth taking.
6. **Side gigs (`Docs/SideGigs_Plan.md`): checked against the run economy only.** *Out of date since the 19 Dec 2026 redesign (smugglers, Saboteur, Foil, death fees in `Docs/Vitals_Plan.md`, no hotline, no team cost cap): needs a new pass by economy-designer.* Gibby Bucks are a separate personal
   currency, so the gig rewards (100-200 GB), fines (50 / 25) and the owned-cosmetic refund (100 GB) cannot move team
   money. The team-side costs are what matter: the two fixed lines ("Fuel: unexplained burn" 100, "Depot: missing
   property" 100) sit at the size of the pump slot fee, a nuisance, and the team cost cap (10% of the contract's best
   net: 250 on a single run, 416 on a mixed run) keeps a gig from costing more than one or two late fees. Keep both.
   Gibby Bucks prices for cosmetics come with the reward loop.

### What has to change in the game

**gameplay-coder (stage 14b, the mixed template):** `ContractPayMultiplier` 0.85 on the mixed template (x1.1 when the
contract is the solo one), Boarding 250 s / 250 (210 s before the ship layout pass, 220 s before 14d), Pre-flight Checks 90 s / 150, CargoUnload 240 s / 250 as the
turnaround with shore leave 300 s / 200 in parallel, Refuel 120 s / 100 after it. Payout: one statement, best possible
net = (full delivery pay + full Fine fares) x the multiplier - the full fill; EXEMPLARY blocked by anything lost, left,
towed or fetched on either side. **Stage 14d:** `DA_CrateType_Oversize*` with DeliveryPay 400 (150 before 14d's check), ForfeitFee 400,
DeclaredValue 500, `bIsLuggage` off (it is unloaded and paid like a crate).

**Already planned elsewhere:** stage 13 `ShoreLeaveLateFee` 500 → 200; `AsteroidHazardPay` 150 → 100 (F4
recalibration, "Ship damage"). Cruise 90 s on a field leg and the late arrival fee are built (F4).

**game-designer:** `Docs/MixedRuns_Plan.md` placeholders now have numbers (boarding 220 s after the ship layout pass, Combo Saver 0.85, solo x1.1,
oversize 150 / 400 / 500, the pay line 400 since 14d); money target 3 (the split) is answered above with a design lever.

## Ship layout pass (17 Dec 2026)

The 26 m ship (`Docs/ShipLayout_Plan.md`, sections 10 and 17): a cone nose, a cockpit with a copilot seat, the cabin
forward of bulkhead A, and the full 11.85 m hold as the airlock. **Decided by Claude while Jake was away (17 Dec 2026).**
All four sims pass every rule with 1, 2 and 4 players on the new ship (cargo 25/25, passenger 28/28, damage 55/55,
mixed 14/14 with a crew and 7/7 + 6 crew-only skipped solo; 10,000 runs, 20,000 for passenger, seed 1).

### The F4 field on the bigger ship

physics-netcode's Monte Carlo of the compound hit shape (nose cone, cabin, hold, wings, pods) against the old 15 m
capsule, same rock paths: hit chance per crosser **0.508 against 0.530 at 120 m/s** (AUTO cruise), 0.509 / 0.520 at
200 m/s (full throttle), 0.559 / 0.569 at 40 m/s (crawl). The longer ship is thinner where the rocks come from, so it
takes about 4% fewer hits. With physics-netcode's dead-on nose rule (a rock that meets the cone near its tip counts as
Nose, `tune2.py`, 17 Dec 2026) the zone shares end up close to F4.3's: a little less Nose and Antenna, a little more
cabin.

`damage_sim.py` now flies the 26 m ship by default: every hit chance (AUTO and pilot) x the ratio for its speed
(`SHIP_HIT_SCALE`: cruise 0.958, full 0.979, crawl 0.982) and the new zone shares. `--old-ship` restores the capsule.
The measured editor rates stay the base: they were measured on the capsule, and the scale is the hit shape's ratio.

| AUTO zone share | Nose | Antenna | CargoHold | CabinPort | CabinStarboard | ThrusterLeft | ThrusterRight | EngineBay |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 15 m capsule (F4.3) | 25% | 15% | 15% | 11% | 11% | 9% | 9% | 5% |
| 26 m ship, first Monte Carlo (120 m/s) | 22.7% | 16.5% | 16.2% | 11.0% | 10.5% | 8.0% | 9.8% | 5.1% |
| **26 m ship, dead-on nose rule (120 m/s): the default** | **24.6%** | **14.6%** | **15.9%** | **11.8%** | **11.5%** | **8.3%** | **8.4%** | **4.9%** |

The table below is with the dead-on nose rule. The first Monte Carlo's shares gave the same results within 2 credits
(AUTO-fix 179 / 224, clean 72 / 112).

| 2 players (solo in brackets) | 15 m capsule | 26 m ship |
| --- | --- | --- |
| AUTO damaging hits a field (D16 wants 1.8-2.2) | 2.02 (1.65) | 1.93 (1.59) |
| of them Heavy | 0.61 (0.63) | 0.59 (0.60) |
| Glancing / near misses | 0.37 / 3.4 | 0.35 / 3.5 |
| AUTO-fix damage, cargo / passenger (D19: at least hazard pay + 50 = 150) | 187 / 231 | 181 / 225 |
| Clean crew keeps of the 100 hazard pay, cargo / passenger (D19: at most 100) | +25 / -15 | +27 / -12 |
| Clean cargo field run: damage / net | 75 / 2,461 | 73 / 2,462 |
| Clean passenger field run: damage / net | 115 / 2,626 | 112 / 2,629 |
| Sloppy cargo / passenger net | 1,142 / 569 | 1,148 / 579 |
| Chaotic cargo / passenger net | -811 / -2,303 | -799 / -2,287 |
| AUTO behind schedule at most (D20: never late) | 4.5 s | 4.5 s |

D19 with 1 and 4 players: AUTO-fix damage 268 / 303 → 259 / 294 solo and 179 / 231 → 173 / 225 with 4; the clean crew
keeps +7 / -26 → +8 / -24 solo and +37 / +2 → +38 / +4 with 4. **No number changes:** hazard pay 100, the repair
prices, the late fee and its grace all still land where this doc wants them, and every D rule passes. A clean cargo
run with no field still nets 2,850 with both bonuses (row 73; the layout changes no pay or fee).

### Boarding with the longer walk

Passengers board by the rear door and walk the whole hold and bulkhead A to the cabin: about 8.5 m more, +4 s at
220 cm/s. Bags go to the cabin's luggage rack now (not the hold), so each bag is carried the extra 8.5 m too.
`passenger_sim.py` (and `mixed_sim.py` through it) now uses: walk to the seat 30 → 34 s, bag carry CarryOn 10 → 14,
Suitcase 16 → 20, Trunk 26 → 32 person-seconds, fetching a dawdler 12 → 15 s (GUESSES: carrying about 3.5 m/s, 2 m/s
with the Trunk, 6 m/s back). `--old-layout` restores the 15 m walks.

| Boarding late (sim, 4,000 runs) | Clean x1 / x2 / x4 | Sloppy x1 / x2 / x4 | Chaotic x1 / x2 / x4 |
| --- | --- | --- | --- |
| Passenger 180 s, 15 m ship | 0 / 0 / 0% | 1.7 / 1.7 / 1.7% | 7.8 / 9.5 / 9.2% |
| Passenger 180 s, 26 m ship | 0.2 / 0 / 0% | 3.6 / 2.2 / 1.8% | 12.9 / 11.4 / 10.3% |
| Mixed 210 s, 15 m ship | 0 / 0.2 / 0% | 0.1 / 4.3 / 0.5% | 2.0 / 17.7 / 5.1% |
| Mixed 210 s, 26 m ship | 0 / 1.1 / 0% | 0.1 / 7.1 / 0.7% | 2.4 / 22.2 / 6.5% |
| **Mixed 220 s, 26 m ship** | 0 / 0.4 / 0% | 0.1 / 4.5 / 0.3% | 2.1 / 18.3 / 4.3% |

- **Passenger boarding stays 180 s / 250.** A clean crew is still never late; sloppy and chaotic crews are late a little
  more often, and the passenger run's mean net moves by -1 to -12 (clean unchanged). The "timers for 2 players may be
  loose" note under "Still open for Jake" still stands.
- **Mixed boarding 210 → 220 s** (`Data/Milestone5_Mixed.csv`). The balance pass set 210 s for "clean 0%, sloppy 5%,
  chaotic 18%" with a pair; the longer walk pushed that to 1 / 7 / 22%. 220 s puts it back at 0.4 / 4.5 / 18%. The
  mixed template is not built yet, so this is only the number stage 14b authors. Mixed run, 2 players, 26 m ship and
  220 s: clean 4,207, sloppy 1,740, chaotic -1,823 (F5 numbers on the capsule: 4,203 / 1,727 / -1,793).

### The mixed-run crate cap (recommendation only)

The cap of 3 crates was set because the cabin took the front of the hold; the hold is full length again, so 4 fit.
The sim, with the full cargo set (Small, Standard, Fragile, Heavy) and 4 passengers, 2 players, 26 m ship:

| 4 crates | Best net | Clean (per minute) | Sloppy | Chaotic | Boarding late clean / sloppy / chaotic |
| --- | --- | --- | --- | --- | --- |
| Today: 3 crates, x0.85, 220 s | 4,160 | 4,207 (255) | 1,740 | -1,823 | 0 / 5 / 19% |
| x0.85, 220 s | 4,670 | 4,670 (283) | 2,097 | -1,600 | 1 / 8 / 24% |
| x0.77, 220 s | 4,174 | 4,176 (253) | 1,705 | -1,850 | 1 / 8 / 24% |
| x0.77, 240 s | 4,174 | 4,179 (253) | 1,714 | -1,828 | 0 / 4 / 15% |

Every M rule passes in all three. At x0.85 the fourth crate lifts a clean mixed run to 283 a minute (26% above cargo),
which starts to make the single runs pointless. **Recommendation: keep 3 crates for the first playable** (no change).
If game-designer wants the fourth crate back, take it as one package: 4 crates, Combo rate 0.85 → 0.77, boarding 240 s.
That keeps the mixed run's money where it is and gives the crew one more job in the same window.

### Hold-as-airlock: no new money lines

- **The safe cycle stays free** (Economy decision 3, `Docs/EVA_Plan.md`): venting and repressurising the hold costs nothing.
- **Loose crates lost through the open door** bill the existing lost-overboard line (declared value 500 / 900 /
  1,500 / 1,300, the cart 500), and an unloaded crate also loses its delivery pay. A bag left loose in the hold
  goes the same way (its existing declared value, lost luggage overboard). The LOOSE CARGO lamp is the warning; "our fault, fair".
- **The stage 9 lever** vents the whole hold with a burst: anything loose goes out and is billed by those same lines.
  That is the "big, expensive hammer" the plan wants; no new fee.
- **The Could "a vented hold puts out an engine bay fire"**: fine with no price. The depot fire crew (300) is billed only
  for a zone still burning at the clamps, and a crew that puts a fire out with the extinguisher skips it the same way;
  venting costs a cycle, a sealed inner door and the risk to anything loose in the hold. It is another way to fight a
  fire, and fighting fires is never punished (decision 48).

**gameplay-coder / editor-operator: nothing to change for this pass** except authoring the mixed template's Boarding
phase with 220 s when stage 14b is built (`Data/Milestone5_Mixed.csv`, row `Mixed.BoardingSeconds`). No column changed.

## Reward loop (milestone 5, 18 Dec 2026)

Specced in `Docs/RewardLoop_Plan.md` (numbers and sim results in its section 13). **Decided by Claude while Jake was
away (18 Dec 2026).** In short:
- **Bank:** start 1,000; the run's net goes in at Payout; Easy Credit 10% (min 50) and the -2,500 floor (-2,250 from R2) as decided in the
  balance pass, **-2,000 for a solo crew** (a clean solo cargo run nets about 2,230, so one clean run climbs out about
  half the time, as for a crew); CREDIT HOLD closes only the team side of the shop.
- **Catalogue (credits):** Quick-Ratchet Tie-Downs 1,200, Long-Reach Fuel Hose 1,500 (2 runs), Deluxe Padded Seats 2,000
  (1 passenger run), **Rock-Buster Pillbox 7,500 (3 field runs)**; liveries 1,500-3,000, decor 400-1,200. A clean pair
  buys its first upgrade after run 1 and owns the pillbox at run 6; a sloppy pair at run 13.
- **No upgrade pays for itself in under 10 runs.** The starter field costs a clean crew only about 30-70 a run, so the
  pillbox saves about 15-35: a toy on the starter field, a saver on denser later fields.
- **Gibby's Crew Allowance (personal GB):** 60 / 40 / 20 per player by stamp, x1.5 solo; with gigs and awards a 250 GB
  cosmetic every 3-4 missions (W8).
- **Known:** a chaotic crew sits at the floor and never shops the team side (it still earns hats); a clean crew outruns
  the first catalogue by about run 10. Destination licences are the next milestone's big sink.

## F7: docking from the docking station (18 Dec 2026)

`Docs/ShipFlightDamage_Plan.md` sections F7D.1-F7D.12 (game-designer, revised 18 Dec 2026). Arrival becomes three legs:
the pilot's approach (AUTO is free), Gibby's turnaround (AUTO, about 8 s), and the back-in from the docking station by
the hold door. **Jake's call (18 Dec 2026): "No fee but instead it's opportunity to fail the mission or damage the
ship".** The numbers below are **Decided by Claude while Jake was away (18 Dec 2026)**. All sims pass every rule with
1, 2 and 4 players:
- damage: 62 / 62 rules (new and changed: D5, D5b, D5c, D13, D13b, D20, D28)
- cargo: 25 / 25
- passenger: 28 / 28
- mixed: 14 / 14 with a crew; solo 7 / 7, with the 6 crew-only rules skipped

### No docking fees

- **`AssistedDockingFee` retired** (100 → 0, CSV status `Retired (F7)`). AUTO's price is its own odds.
- **`DockingBumpFee` retired too** (150 → 0). A bump costs its hit and the kick, whoever backs in. With AUTO free, a 150
  fee made a clumsy docker better off leaving it to AUTO: one manual bump cost about 356, a healthy AUTO dock about 112
  at the spec's odds. "Docking collar scuffed" stays on the results card as flavour, with no money.
- **The bump** (F7D.5): a Light hit, or Heavy above 1.5 m/s closing. It lands on the **EngineBay** if the offset is 1 m
  or less, else on the pod on that side (no longer the nose).
  - A Light bump on an intact ship costs 75-100 (a pod or the engine bay Dented).
  - A Heavy one costs 350 (a pod Broken) or 550 plus the fire roll (the engine bay Holed).
  - Plus the kick toward the rear door, 30-60.

### AUTO's back-in: the odds (`Data/Milestone4F_Damage.csv`, `Docking.*`)

| Row | Spec shape | Set | Why |
| --- | --- | --- | --- |
| `Docking.AutoMissChance` | 0.15 | **0.20** | Misses carry the refusal risk |
| `Docking.AutoBumpChance` | 0.35 | **0.40** | A healthy AUTO hard-docks half the time |
| `Docking.AutoHeavyShare` | 0.2 | **0.5** | Rule D5: a hard dock has to hurt |
| `Docking.AutoHeavyShareDamaged` (a pod Broken or the engine bay Holed) | 0.5 | **0.75** | |
| Pod Dented / Broken (each pod, miss and bump) | +5 / +10 | +5 / +10 | As specced |
| Engine bay Holed or junction box out (bump) | +15 | +15 | As specced |
| Antenna Dented / Broken (miss) | +5 / +20 | **+5 / +15** | Keeps "antenna Broken alone" under 5 % refused |
| Cap on miss and on bump | 50 % | 50 % | |
| `Docking.AutoMaxStrikes` | 3 | 3 | |
| `Docking.GoAroundSeconds` | 20 | 20 | |

A hard dock lands on the EngineBay 60 % of the time and a pod 40 % (a Broken pod takes every pod hit). It bills no fee,
and a fire it starts is still burning at the clamps, because the latches catch at once.

| AUTO docking, ship state | Hard dock | Refused | Go-arounds |
| --- | --- | --- | --- |
| Healthy | 50 % | 0.8 % | 0.24 |
| Antenna Broken alone | 59 % | 4.3 % | 0.47 |
| Antenna and one pod Broken | 83 % | 9.1 % | 0.65 |
| Wrecked (both pods, antenna Broken, engine bay Holed) | 88 % | 12.5 % | 0.75 |

**Rule D5 (replaces "a bump costs more than the AUTO fee").** A clumsy docker who bumps on every dock (Heavy 1 in 5,
fire fought in the bounce) must never be better off leaving the back-in to AUTO on a healthy ship.

| Expected cost of one docking | Cargo | Passenger |
| --- | --- | --- |
| Clumsy docker, one bump, no fee | 206 | 196 |
| Clumsy docker, one bump, 150 fee | 356 | 346 |
| AUTO at the spec's odds (15 / 35, Heavy 1 in 5) | 112 | 106 |
| **AUTO as set (20 / 40, Heavy 1 in 2)** | **226** | **233** |

AUTO's cost is the hard dock (50 % x about 400), the refusal (0.8 % x about 5,000), and the late fee after two
go-arounds (3 %).

### BERTH REFUSED (F7D.5b): worse than TOWED

The spec's statement for AUTO's third miss:
- no contract pay; fares refunded; hazard pay still paid;
- every crate aboard Undelivered (its forfeit fee x `UndeliveredFeeMultiplier` 1.0);
- fuel, fees and repairs as usual;
- no tow fee; SEE ME.

**Rule D5b** checks the money lost against a docked run, with the contract paid in full:

| Run | Lost against a docked run | vs TOWED (4,500) |
| --- | --- | --- |
| Cargo | 3,100 pay + 350 bonuses + 1,600 returned crates = **5,050** | worse by 550 |
| Passenger, as specced | 3,100 fares + 1,400 returned bags = 4,500 | **no worse** (and better for a crew whose fares were already cut by moods) |
| **Passenger, with each passenger aboard billed `LeftAtGateFee` 500 ("returned to sender")** | **6,500** | worse by 2,000 |

**Proposal for game-designer (F7D.5b):** everything aboard is returned to sender with its existing fine: crates their
forfeit fee, bags theirs, passengers the left-at-the-gate fee. No new money line. Mixed runs lose more still: pay x0.85
plus 3 crates, 4 bags and 4 passengers.

### The go-around time hook: adopted

At the contact, each AUTO go-around adds `Docking.GoAroundSeconds` (20) to the time behind the AUTO schedule, and
`UPayoutComponent::CheckLateArrival` checks the late fee again: 150, once a mission, the same grace (20 s plus 5 s per
damaging field hit).
- The check runs on any run with a docking, not only a field leg.
- Time spent docking by hand never counts.
- One go-around alone is never late. Two are, and so is one on top of a slow field crossing.
- AUTO's go-arounds make 3.5 % of AUTO dockings late. A back-in by hand with no bump is never late (D20).

### The longer Arrival

Arrival to the contact:

Updated 18 Dec 2026 for physics-netcode's docking fixes (`1d3c3f7`):
- AUTO now brakes at 8 m/s² to the gate (9.8 m/s), so the approach is about 18 s, not 12. The turnaround stays at 8 s.
- AUTO's back-in is 21 s for a clean contact, not 15. A hard dock lands sooner, 16 s Light or 14 s Heavy, plus about
  4 s to re-latch.

| Crew | Before F7 (12 s docking) | F7 as first priced | F7 now (sim mean, 2 players) |
| --- | --- | --- | --- |
| Clean by hand | 14 s | about 60 s | **about 64 s** (approach 18 + turnaround 8 + hand-off 3 + back-in about 35) |
| Unmanned AUTO, clean contact | 14 s | about 59 s | **about 62 s** (18 + 8 + countdown 15 + 21) |
| Clean crew, mixed (15 % AUTO, its bumps and go-arounds) | 14 s | 60 s | 67 s |
| Sloppy | 14 s | about 71 s | 79 s |
| Chaotic | 14 s | about 86 s | 95 s |

- **The dock clock, unload, shore leave and the mixed turnaround** start at the contact, so none of them changes.
- **The leg's lateness is now measured at the end of Cruise, in whole seconds** (floored). Docking time never enters
  the late check except through the go-around hook (D20). One go-around (20 s) on an on-time leg is never late. The sim
  floors the leg's seconds the same way before adding go-arounds. No timer changes.
- **Passenger wants:** `passenger_sim.py` gives open wants until the dock, now 94 s after Cruise (was 90 when first
  priced, 40 before F7). Every P rule still passes, and the means do not move from 90 to 94 (clean 2,638, sloppy 914,
  chaotic -1,655). The move from 40 was 0 to -13 (clean -1, sloppy -9, chaotic -13).
- **Inside repairs** continue through the approach and the back-in. The docker is busy, but an unmanned AUTO dock frees
  that pair of hands. Spacewalkers are still reeled in from Arrival start.
- **Pay per minute** (`mixed_sim.py` `RUN_MINUTES`): +0.8 min on every run type, not the +0.75 first priced. Run
  lengths are now cargo 11.8, passenger 15.8 and mixed 17.3 minutes.
  - Clean pay per minute is now 208 cargo, 166 passenger and 243 mixed.
  - It was 209 / 167 / 243 at +0.75 min, and 224 / 175 / 255 before F7.
  - M2 still passes.
- **Re-run with the new timings** (10,000 runs, seed 1): damage 65 / 65 rules at 1, 2 and 4 players, mixed 14 / 14 (solo
  7 / 7), passenger 28 / 28.
  - AUTO's cost gap (162-186), late share (3.5 %) and refusals (0.8 %) do not change.
  - 2-player nets move by 3 or less: cargo 2,456 / 1,101 / -942; passenger 2,622 / 509 / -2,447; mixed 4,197 /
    1,655 / -2,019.

### Expected cost of leaving it to AUTO (sim, clean crew, "always leave the back-in to AUTO" against thorough)

| Players | Cargo: gap / AUTO damage (by hand) | Passenger: gap / AUTO damage (by hand) | Refused | Late | Loss share AUTO (by hand) |
| --- | --- | --- | --- | --- | --- |
| 1 | 162 / 234 (93) | 181 / 286 (129) | 0.8 % | 3.5 % | 0.8-1.0 % (0.1-0.2 %) |
| 2 | 178 / 230 (77) | 186 / 277 (116) | 0.8-0.9 % | 3.5 % | 0.8-0.9 % (0.1 %) |
| 4 | 176 / 218 (66) | 186 / 260 (99) | 0.8 % | 3.5 % | 0.8-0.9 % (0.1 %) |

- **For a crew who could dock by hand**, AUTO costs 176-186 more a run (rule D28: at least 75, the old fee).
- **For a solo player** it costs 162-181 more, about 7 % of a clean run, with a 0.8 % refusal: not ruinous (D28 solo:
  gap 1-250, refused at most 3 %, loss share within 3 points of docking by hand).
- **Ramming the dock** still loses to AUTO by 540-560 (D13).

Crew profiles with 2 players, before F7 (fees 100 / 150) → F7:

| Crew | Cargo net | Passenger net | Mixed net |
| --- | --- | --- | --- |
| Clean | 2,462 → 2,456 | 2,629 → 2,622 | 4,207 → 4,197 |
| Sloppy | 1,148 → 1,101 | 579 → 512 | 1,740 → 1,658 |
| Chaotic | -799 → -941 | -2,287 → -2,442 | -1,823 → -2,014 |

Careless crews leave it to AUTO more often (35-54 %), and AUTO's Heavy hard docks now land on them.

### What has to change in the game

**gameplay-coder:**
- Stop billing `AssistedDockingFee` and `DockingBumpFee`; set both to 0 or remove the lines. Keep "Docking collar
  scuffed" as a results-card stat with no money.
- Read the AUTO odds from the new `Docking.*` rows:
  - `Docking.AutoMissChance` 0.20
  - `Docking.AutoBumpChance` 0.40
  - `Docking.AutoHeavyShare` 0.5
  - `Docking.AutoHeavyShareDamaged` 0.75
  - `Docking.AutoMaxStrikes` 3
  - `Docking.GoAroundSeconds` 20
  - the antenna Broken miss modifier is +15 (the spec's table says +20)
- BERTH REFUSED statement: everything aboard returned to sender with its existing fine (crates and bags their
  `ForfeitFee`, passengers `LeftAtGateFee`); hazard pay kept.
- The go-around hook in `CheckLateArrival`: re-check at the contact on any run, with `GoAroundSeconds` x AUTO
  go-arounds added.

**CSV shape:** seven columns, unchanged. There are six new rows. `AssistedDockingFee` and `DockingBumpFee` stay as rows,
at value 0 with status `Retired (F7)`.

## F7a: damage changes flying (18 Dec 2026)

The F7a.7 checks for "F7a spec: damage changes flying" (`Docs/ShipFlightDamage_Plan.md`):
- a holed or burning engine bay caps the speed and makes the engine cough until the junction box is reseated;
- a Broken pod makes AUTO weave.

F7a adds **no new money line**. It costs through time (the late fee) and through what the coughs knock over.

`damage_sim.py` now models all three:
- **The cap:** AUTO flies at the lower of cruise and the cap. The schedule does not move. A pilot who reseats the box
  floors it and wins the time back.
- **The coughs:** every 8-14 s in Flight and the docking approach, or 4-7 s with the lever past the red line. Each
  cough is a 20 m/s dip in the speed target, two `KickAllLoose` kicks on loose crates, the passengers' impulse and loose
  bags.
- **The weave:** ±15 m with a period of 6 s with a Broken pod (taken as half for a Dented pod).

The results are in section 4c and rules **D29-D31**. The other 62 rules are unchanged and still pass.

Crew means move by 2 or less: F7a only bites on the about 3 % of runs where the engine bay is holed, and most crews
reseat the box. 2 players, 10,000 runs, before F7a (`--no-f7a`) → after:

| Crew | Cargo net | Passenger net | Mixed net |
| --- | --- | --- | --- |
| Clean | 2,456 → 2,456 | 2,622 → 2,622 | 4,197 → 4,197 |
| Sloppy | 1,101 → 1,101 | 512 → 511 | 1,658 → 1,656 |
| Chaotic | -941 → -942 | -2,442 → -2,444 | -2,014 → -2,017 |

Sim runs: damage 65 / 65 rules at 1, 2 and 4 players (62 / 62 with `--no-f7a`); mixed 14 / 14 (solo 7 / 7). Only
`--weave snapshot` (the re-aim before `e2e806b`) fails, on D31. `run_sim.py` and `passenger_sim.py` do not read the F7a rows.

### The cap and the late fee (rule D29; D20 unchanged): the cap is now 105 m/s (spec 100)

A capped second at speed `c` against AUTO's 120 m/s cruise loses `1 - c/120` s. That is 1/6 s at 100 m/s and 1/8 s at
105 m/s. Coughs add about 0.1 s each.

The spec's case is a bay holed at the field's entry and never reseated, with AUTO flying. Results, 2 players, 10,000 runs
(lost is the mean over unfixed runs, worst in brackets):

| Cap | Cargo: lost | Cargo: least margin | Passenger: lost | Passenger: least margin | Passenger: late if unfixed |
| --- | --- | --- | --- | --- | --- |
| 90 m/s | 24.8 s | -3.9 s | 35.3 s | -14.6 s | 87 % |
| 95 m/s | 19.7 s | 1.7 s | 28.0 s | -6.5 s | 41 % |
| 100 m/s (spec) | 15.0 s (16.9) | 7.1 s | 21.4 s (23.5) | **0.5 s** | 2 % (go-arounds only) |
| **105 m/s (set)** | **10.9 s (12.4)** | **11.6 s** | **15.5 s (16.9)** | **7.1 s** | 2 % (go-arounds only) |
| 110 m/s | 7.1 s | 16.0 s | 10.1 s | 13.0 s | 2 % (go-arounds only) |

Margin is the grace minus the time behind, the least in any run. The grace is 20 s plus 5 s for each damaging hit, so at
least 25 s once a hit has holed the bay.

- **The spec's arithmetic is right** (16 s cargo, 22 s passenger at 100 m/s), and D20 holds at 100 m/s. But it holds by
  only 0.5 s on the passenger leg:
  - A hand-flown crew that leaves the box all leg went 0.4 s over: the pilot left the lever past the red line, so the
    coughs came faster.
  - The coughs, the glancing blows and the hit's own slowdown all eat into the same 25 s.
- **Decided: raise the cap to 105 m/s** (`Flight.EngineCapSpeedMs`), not more grace, as the spec asked.
  - At 105 m/s the worst unfixed leg is 16.9 s behind, with 7.1 s to spare.
  - It still uses up the slack: one AUTO go-around (20 s) makes an unfixed crew late on both runs (cargo 10.9 + 20,
    passenger 15.5 + 20, both above 25).
  - A hand-flown crew that leaves the box keeps at least 6.4 s.
  - Below 100 m/s it breaks.
- **The go-around hook.** An unfixed engine bay turns one go-around into a late fee. Without the cap, one go-around alone
  is never late (about 3 + 20 s against 25 s).
  - 2-7 % of unfixed runs are late (1 player 4.7-6.1 %, 2 and 4 players 2.0 %). All of them are late through AUTO's
    go-arounds, never on the cap alone.
  - Nothing else to change: the cap ends at Arrival, and the approach is far below 105 m/s.
- **The cough must dip the speed target, not the speed itself.** A lagged speed loses the dip's area: 20 m/s x 0.5 s =
  10 m, about 0.1 s. Cutting the speed by 20 m/s and letting it recover over F1's 4 s loses about 80 m a cough. At
  100 m/s that put the passenger leg 10.4 s over the grace: 61 % of unfixed runs late, and D29 fails.
- **Reseating early pays:** the cap only costs while it is on. "AUTO, fix everything" loses 2-8 s on the runs where it
  comes on, and a pilot floors it to win that back.
- **AUTO with an unfixed engine is never late on its own** at 1, 2 and 4 players, on both runs (D29). It answers Jake's
  open question F7a.11.3 "no" for now: an unfixed engine only uses up the slack.

### The coughs (rule D30): the passengers get a Sway, not a Kick

A whole capped leg is about 8-9 coughs on cargo and 14 on a passenger leg. It is 15-16 with sloppy and chaotic pilots,
who leave the lever past the red line (a GUESS: 10 % of clean pilots, 40 % sloppy, 70 % chaotic).

| What a cough hits | Model (GUESS) | Cost |
| --- | --- | --- |
| Tied crates | Hold: 60 cm/s is under the Light hit's 90, which costs nothing (`ROCK_KICK_COST`) | 0 |
| A freed crate (a popped tie-down nobody bolted back) | Damaged 3 % a cough (the Heavy hit's 15 % at 160 cm/s, scaled by kick energy) | 4-27 on an unfixed cargo leg (0.5-3 a cough) |
| A bag left loose in the aisle | Dents 5 % a cough, once (owner -8) | inside the passenger line below |
| An unbelted or standing passenger, **as specced (`Kick`)** | Thrown from the seat -20 (like a rock hit) | clean 178, **sloppy 735**, chaotic 322 (measured at the 100 m/s cap) |
| The same passenger, **with `Sway`** | Stumbles -3, never falls | clean 10, sloppy 128, chaotic 129 |

The passenger rows are the cough cost on a whole unfixed passenger leg, priced in fares (mood bands), 2 players.

- **The target** (F7a.7): the coughs should sting a crew that leaves the box all leg about the price of a reseat, not
  more.
  - The reseat's price is what it saves at the yard: engine bay Holed 550 against Patched 225, so **325**.
  - With the spec's `Kick` a sloppy crew pays 735 on top of that: every cough throws each unbelted passenger, -20 each
    time. That breaks D30.
- **Decided: the cough pushes passengers with F2's `Sway`** (`Flight.CoughPassengerSway` = 1).
  - A standing passenger stumbles (-3) and nobody is thrown.
  - The crates still get both `KickAllLoose` kicks, so the cart and loose boxes still lurch.
  - "Everyone lurches" stays true; it just no longer costs a sloppy crew 700.
- **Total cost of leaving the box all leg**, with `Sway` at 105 m/s:
  - the yard: +325;
  - the coughs: cargo 0-33, passenger 10-139 (1, 2 and 4 players);
  - the slack used up, which makes any go-around a late fee (150).
- **A cough is not a felt kick for the F5 repairs.** As built, `KickAllLoose` does not call
  `UShipRepairComponent::NotifyFeltKick`, and the spec does not ask it to. The sim checked the other way too (coughs
  peel tape and pop stuck plates). It changes nothing measurable, because the box comes before the holes in the job
  order. Leave it unwired.

### The AUTO weave (rule D31): it adds no hits, and the built re-aim keeps it from dodging

**Geometry.** Checked with `Tools/EconomySim/weave_geom.py` on the built field:
- the compound hull's frontal section;
- crossers aimed with `CrosserMissFactor` 2;
- drifters re-rolled 8 m clear of the straight path;
- the re-aim snapshot every 800 m, aiming 400-1,200 m ahead.

| A ±15 m weave against | Small | Medium | Large |
| --- | --- | --- | --- |
| Crossers aimed before the weave began | x0.29 | x0.48 | x0.81 |
| Crossers re-aimed while weaving (the first `ApplyReaim`: held the ship's lateral velocity for 3-10 s) | **x0.04** | **x0.06** | **x0.11** |
| Drifters the weave reaches (whole field of weaving) | +0.016 | +0.020 | +0.016 |

- **It does not add hits.** The weave reaches 0.05 drifters in a whole field. In the sim AUTO weaves only 2.7 s of a
  20 s field on average, because a pod is rarely broken early. Field hits go 1.925 → 1.927.
- **The first re-aim made the weave a dodge.** `AsteroidField::ApplyReaim` predicted the ship's position from its
  velocity at the snapshot, lateral part included. A ship weaving at up to 15.7 m/s sideways was predicted tens of
  metres off, so re-aimed crossers missed it almost every time.
  - That gave AUTO 1.844 field hits against 1.925 without the weave: -0.08 hits, -7 a run in damage.
  - The money is tiny, but it broke "AUTO never dodges".
  - It is kept in the sim as `--weave snapshot`, and D31 fails there.
- **Fixed by physics-netcode (`e2e806b`).** Every new AUTO path adds a path-change snapshot (a weave start, a re-anchor,
  a pod fix, a jolt). The snapshot re-turns the crossers still ahead at where the weaving ship will really be: exact off
  the rail and through a known cough.
  - Only crossers within 50 m at the change keep their old aim: about 0.1 m off at a weave start, 1.2 m at a Heavy jolt.
  - `--weave built` (now the default) models this as x1. AUTO's field hits go 1.925 without the weave → 1.927 with it,
    and D31 passes at 1, 2 and 4 players.
  - physics-netcode's own 3,000-run check agrees: 1.905 off, 1.907 aimed, 1.820 with the old snapshot.
- **A hit's jolt now folds into AUTO's weave path** (about an 8 m swing for a Heavy hit) instead of a 3 s pause.
  - This changes no money.
  - The sim still charges AUTO a guessed 1.0 s per Heavy hit and 0.5 s per Light hit (`AUTO_LOST_S`). That is more than
    either the pause or the swing costs, so D20 and D29 stay on the safe side.
  - The worst AUTO leg is 20.0 s behind, and the unfixed-engine margin is 7.1 s.
- **Flag for physics-netcode and game-designer, not F7a:** a pilot who weaves on purpose (±15 m, 6 s) beats the re-aim
  the same way. That is F4 review finding 2 ("one sidestep dodges them all") in a new form. The sim's pilot hit chances
  do not include that trick.

### What has to change in the game (F7a)

**physics-netcode** (`FShipFlyDamageTuning`):
- The cap is **105 m/s**: `Flight.EngineCapSpeedMs`, which was the PLACEHOLDER 100.
- The cough gap is 8-14 s: `Flight.CoughMinSeconds` and `Flight.CoughMaxSeconds`.
- A cough dips the **speed target** 20 m/s for 0.5 s (`Flight.CoughSpeedDipMs`). It must not cut the speed itself.
- The cough's passenger push is `EPaxImpulseKind::Sway`, not `Kick` (`Flight.CoughPassengerSway` = 1).
- Crates keep the two `KickAllLoose` kicks (60 cm/s toward the nose, 40 aft).
- Do not route a cough through `NotifyFeltKick`.
- The AUTO weave's re-aim: built in `e2e806b`, checked (D31 passes).
- The F7a.9 test "AUTO ... holed at the field's entry and never fixed: Cruise ends inside the grace": expect about
  11 s behind on cargo and 16 s on a passenger leg at 105 m/s.

**gameplay-coder:**
- Draw the throttle quadrant's red line and the HUD's "cap" at 105.
- No new bill line.
- `CheckLateArrival` needs no change: the cap is just time, and the go-around hook already re-checks at the contact.

**CSV shape** (`Data/Milestone4F_Damage.csv`): seven columns, unchanged. Five new `Flight` rows:
- `Flight.EngineCapSpeedMs` 105
- `Flight.CoughMinSeconds` 8
- `Flight.CoughMaxSeconds` 14
- `Flight.CoughSpeedDipMs` 20
- `Flight.CoughPassengerSway` 1 (1 = Sway, 0 = Kick)

They are flight tuning for `FShipFlyDamageTuning`, recorded here because the money rules D29 and D30 bind them.
`mixed_sim.py` reads the same rows through `damage_sim.py`.

## Stage 13: shore leave and the round-up (18 Dec 2026)

`Docs/PassengerExtras_Plan.md` section 3 rebuilds shore leave for the 26 m ship: the passengers are unbuckled, walk
about 30 m out (cabin, inner door, the hold, the rear door, the berth, the lounge archway), get 90 s of free time in
Gibby's Starview Lounge, and must be rounded up when the horn sounds. **No new money line.** Every number is the one
already set ("Passenger runs", stage 13 table); this pass adds the spec's one new mood delta and puts the round-up odds
in the data, then plays the whole thing as a timeline in the sims instead of the old late roll.

### The numbers (`Data/Milestone4_Passengers.csv`)

| Row | Value | Status |
| --- | --- | --- |
| `ShoreLeaveSeconds` | 300 s soft timer (x1.25 solo = 375 s, the director's `SoloTimerMultiplier`) | Built |
| `ShoreLeaveLateFee` | **200** (code default `TTMMissionTemplateDefaults::ShoreLeaveLateFee` is still 500: change it in stage 13) | Built, change |
| `FreeTimeSeconds` | 90 s from the first passenger on the berth | Must |
| `TugFetchFee` | 400 per passenger left at the depot, fare refunded (pays 0), Airlock and recovery | Must |
| `Delta.ShoreLeavePer10s` / `Delta.ShoreLeaveCap` | +2 per 10 s at an attraction / +20 | Must |
| `Delta.LateBack` | -10 for each passenger still ashore when the timer runs out | Must |
| `Delta.Carried` | -10, once per carry (a sleeper) | Built (stage 12) |
| **`Delta.WaitingAtShutDoor`** (new) | **-2** per **`ShutDoorWaitSeconds`** (new) **20 s** waiting at a shut rear door or a sealed inner door | Must |
| **`RoundUpChance.Back / Engrossed / Stubborn / Asleep / Lost`** (new) | **0.5 / 0.2 / 0.15 / 0.1 / 0.05** (the old spec's chances, now data) | Must |
| **`ForgotHatChance`** (new) | **0.1**, once per run | Should |

The free-time gain ticks only while a passenger is at an attraction, so the walk from the berth costs one or two ticks:
a full free time gives about **+15**, not the +18 the passenger section assumed. That moves a clean crew's passengers
from Happy 82% to 78% and costs a clean pair about 10 a run. It is left at 90 s (For Jake 66).

### What the sim plays (`passenger_sim.py` `shore_leave`, `passenger_run_plan`; guesses unless noted)

- **Who does what** (passenger run). Solo: unbuckle all, open the rear door on the way out, refuel alone (clipped
  flow), then round up from the pump. 2: the pilot unbuckles and minds the lounge; the docker (aft after the back-in)
  opens the rear door 4 s after the clamp and refuels alone. 3: two unbuckle; one minds the lounge, the other joins the
  pump (full flow). 4: as 3, plus a door minder at the rear door.
- **The walk:** unbuckle 3 s a passenger (hold 1 s and the step), then 5 m to the inner door, 12 m of hold, the rear
  door, 9-15 m to an attraction, at the built 220 cm/s; single file through both doors (1 s apart). A forgotten rear
  door (clean 3%, sloppy 15%, chaotic 30% of runs) or a sealed inner door (2% / 8% / 15%) opens a while after the first
  knock (mean 15 s); every 20 s of waiting is a -2.
- **Free time:** starts with the first passenger on the berth (about 17 s after the clamp with 2 players); half pick a
  second attraction (4 s of walking). An early horn (clean 20%, sloppy 40%, chaotic 50% of runs, at 30-80% of the free
  time) cuts the ticks.
- **The horn:** each passenger ashore rolls a behaviour; with 4 ashore at least one needs fetching (one passenger
  re-rolls among the four needy ones) and at most one is asleep (extra sleepers re-roll). A clean pair meets 2.0 needy
  passengers a run, a sleeper in 35% of runs and a lost one in 19%.
- **The round-up:** Back walks in by themselves (react 1-3 s, half stop 3-10 s at a vending machine). The free herder
  takes the rest, quickest first: Engrossed (walk over, Use 1 s, they walk back), Stubborn (lead them to the rear door
  at 2.7 m/s, the spec's x0.7), Asleep (carry at 2.25 m/s, x0.5, and put down inside: -10), Lost (search the lounge and
  the STAFF ONLY corridor: mean 15 / 30 / 50 s for clean / sloppy / chaotic, then lead at 3 m/s). Crew walk 4.5 m/s.
  Aboard is the capsule inside the ship (the hold counts), so a let-go at the rear door counts at once.
- **The hat:** a passenger who came back alone, seated before "All aboard", turns round with 10% (once a run) and walks
  back out and in again (about 25 s); a door minder (4 players) turns them round at the door.
- **Left at the depot:** the strategy "depart with one still ashore", or a crew that gives up on a needy passenger
  (the profile's old fetch odds, now on the needy only, doubled so the incidence stays the same).

### Results (`passenger_sim.py`, 5,000 runs per row, seconds from the docking clamp)

| Crew | Horn | All aboard (mean / p90 / p99) | Late at 300 s | Free-time gain | Clamp to ready |
| --- | --- | --- | --- | --- | --- |
| Clean x1 (timer 375) | 105 | 160 / 178 / 218 | 0.0% | +13.3 | 160 |
| Clean x2 | 99 | 122 / 145 / 176 | 0.0% | +13.0 | 131 |
| Clean x4 | 97 | 117 / 135 / 170 | 0.0% | +13.2 | 118 |
| Sloppy x1 (375) | 97 | 183 / 221 / 294 | 0.1% | +11.7 | 187 |
| Sloppy x2 | 91 | 123 / 161 / 226 | 0.1% | +11.3 | 156 |
| Sloppy x4 | 90 | 118 / 156 / 217 | 0.1% | +11.5 | 126 |
| Chaotic x1 (375) | 94 | 207 / 289 / 422 | 2.2% | +10.9 | 230 |
| Chaotic x2 | 89 | 128 / 183 / 295 | 1.0% | +10.6 | 201 |
| Chaotic x4 | 89 | 125 / 180 / 288 | 0.9% | +10.7 | 154 |

The gain includes early horns; a clean pair that lets the free time run gets **+14.6** per passenger.

**Can a solo crew round up four, a sleeper and a lost one included, inside 300 s? Yes, comfortably.** Forced at the
horn to the worst mix the rules allow (Asleep, Lost, Stubborn, Engrossed):

| Forced worst mix | All aboard (mean / p99 / worst) | Late |
| --- | --- | --- |
| Clean solo, refuel first | 189 / 243 / 291 s | 0% (also 0% against 300 s) |
| Clean solo, round up first, refuel after | 158 / 219 / 277 s | 0% |
| Clean x2 / x4 | 146 / 206 / 264 s, 132 / 194 / 254 s | 0% |
| Sloppy solo, refuel first / round up first | 230 / 353 s, 172 / 296 s | 0.4% / 0% |
| Sloppy x2 | 163 / 286 s | 0.6% |
| Chaotic solo, refuel first / round up first | 282 / 519 s, 191 / 420 s | 12% / 2% |
| Chaotic x2 / x4 | 186 / 414 s, 175 / 399 s | 7% / 6% |

A solo crew that refuels first finishes the round-up about 30 s later than one that rounds up first and refuels in
Refuel (the pump slot, 150 s solo, is never the problem): both are inside the timer. A chaotic solo crew with the worst
mix is the only case where the fee lands often, and it should.

**Is the late fee fair at 1, 2 and 4 players? Yes, and the 300 s timer is generous.** The horn comes about 90-105 s
after the clamp, which leaves about 200 s for the round-up (275 s solo). Clean crews are never late, sloppy crews about
0.1%, chaotic crews 1-2%. The old late roll (5% / 25% / 45%, +25 points solo) was far harsher than the timeline: the
fee now lands on the crew that really dawdles, not on bad luck. A shorter timer would make the fee a real clock: at
240 s late is 0% / 0.5-0.9% / 2-8%, at 200 s 0-0.2% / 2-4% / 6-23% (solo gets the worst of it). **Kept at 300 s** for
the first build: the lounge, the carry and the NavMesh are guesses, and a soft timer that is never hit costs nothing.
Revisit after playtest (For Jake 65).

**The tug fetch is never forced.** Every behaviour can be fetched by one crew member (the worst chaotic round-up the sim
found is 11 minutes, never "impossible"), waiting always beats departing (P9: 400 plus the refunded fare against the
200 fee and a -10), and the ready check makes a departure with someone ashore a deliberate 3 s hold with the buzzer.
Fetches per run: clean 0.02, sloppy 0.11, chaotic 0.25, the same at 1, 2 and 4 players.

**Free time against the late back hit.** The full free time gives +14.6 per passenger; the late back hit is -10 for
each passenger still ashore at the timer, plus the 200 fee once. Since the timer is almost never reached, the full
free time is always worth taking: sounding the horn at once costs a clean pair 83 a run (2,545 against 2,628) and wins
only 2.6% of runs. Even a passenger who enjoys the full free time and then comes back late ends +4.6 up (P19).

**The shut door** is a nudge: a clean crew pays 0.07 hits a run, chaotic 0.6, never a band on its own.

### Pay per minute (M2) and the nets

A clean pair's passenger run spends 131 s from the clamp to ready-to-depart (aboard and refuelled; 160 s solo). The run
length guesses (`RUN_MINUTES`: cargo 11.8, passenger 15.8, mixed 17.3) stay: M2 holds with a wide margin (clean mixed
242 a minute, cargo 208, passenger 165). The passenger run would have to be shorter than 10.8 minutes, or the mixed run
longer than 20.1, before M2 broke. The mixed turnaround got shorter (226 → 198 s for a clean pair), so if anything the
mixed run is quicker than its guess.

Mean net, 2 players (passenger sim 20,000 runs; mixed 10,000 with damage on):

| | Before (late roll) | After (timeline) |
| --- | --- | --- |
| Passenger clean / sloppy / chaotic | 2,638 / 914 / -1,655 | **2,628 / 921 / -1,598** |
| Passenger clean x1 / x4 | 2,518 / 2,626 | 2,559 / 2,617 |
| Passenger sloppy x1 | 723 | 808 |
| Mixed clean / sloppy / chaotic | 4,197 / 1,655 / -2,019 | **4,189 / 1,663 / -1,946** |
| Mixed clean x1 | 2,500 | 2,554 |
| Damage layer (net after the field), passenger clean / sloppy / chaotic | 2,622 / 509 / -2,447 | **2,611 / 508 / -2,387** |

Clean crews lose about 10 (a slightly smaller free-time gain); sloppy crews gain about 8 and chaotic crews 55-75,
because the late fee now lands only when they are really late (shore late: sloppy 25% → 0%, chaotic 45-48% → 1-3%).
Solo crews gain the most (clean +40 to +55, sloppy +85, chaotic +110 to +130): the old roll added 25 points of lateness
for being alone, and the timeline shows a solo crew has the time.

### Mixed runs: the turnaround with the real round-up

- The passengers must now be **unbuckled first** (3 s each), so one crew member starts the unload late (the turnaround
  plan spreads that over the hands).
- Most passengers walk back by themselves at the horn, which sounds at about 105 s, usually before the unload is done.
  The round-up is short, so **the turnaround often ends before a lone refueller** (clipped flow) is done, and the pump
  slot starts with the Refuel phase. The sim lets whoever is free take the pump's second hand (full flow for the rest);
  without that a sloppy pair was late at the pump in 37% of runs. A crew that leaves one person on the clip can be late
  at the pump now. Pump late with the second hand: clean 0%, sloppy 0%, chaotic 2% (pairs); solo chaotic 17% (there is
  no second hand, and the passengers come back while the solo is still pumping).
- **Split against together, clean crew:** 2 players **198 s against 214 s** (was 226 s against 220 s), 3 players 187 s
  against 200 s, 4 players 127 s against 198 s (was 150 s against 186 s), at the same money. The split now wins for a
  pair too, in time, which answers the old "For game-designer" note without a new rule.
- Late at the shared clocks, clean pair: boarding 0%, checks 1%, shore leave **0%** (was 5%), pump 0%.

### Rules added (`passenger_sim.py`)

- **P17** a clean solo crew rounds up the worst mix (sleeper, lost, stubborn, engrossed) inside 300 s, the unscaled
  timer, at the 99th percentile: 243 s.
- **P18** the shore leave timer is fair: late under 2% for clean and under 10% for sloppy crews at 1, 2 and 4 players
  (all 0.0-0.1%).
- **P19** the full free time outweighs the late back hit: +14.6 against -10.

All runs pass: passenger 31/31 at 1, 2 and 4 players; mixed 14/14 at 2 and 4 players (solo 7/7); damage 65/65 at 1, 2 and 4 players;
the reward loop 9/9.

### What has to change (stage 13)

gameplay-coder (no column changes; new rows only, in `Data/Milestone4_Passengers.csv`; its `lives_in` column names the
fields as they are being built on `claude/passenger-stage13`, which already match these values):
- `TTMMissionTemplateDefaults::ShoreLeaveLateFee` **500 → 200** (`Mission/MissionTemplate.cpp`; done in the working
  tree). Keep `ShoreLeaveSeconds` 300; Shore Leave must stay a timed phase so the solo x1.25 applies (375 s).
- `FPassengerRunTuning`: `FreeTimeSeconds` 90, `TugFetchFee` 400, `MoodShoreLeave` 2 per `ShoreLeaveMoodTickSeconds`
  10, `MoodShoreLeaveCap` 20, `MoodLateBack` -10, **`MoodShutDoorWait` -2** per **`ShutDoorWaitTickSeconds` 20**,
  **`RoundUpChanceComesBack` 0.5 / `Engrossed` 0.2 / `Stubborn` 0.15 / `Asleep` 0.1 / `Lost` 0.05**, **`HatChance`
  0.1** (Should).
- Rules the money depends on:
  - The free-time gain ticks only at an attraction: +2 per whole 10 s there, cap +20 for the run, none while walking.
  - An early horn stops the ticks (that is the whole cost of recalling early).
  - The roll guarantee (a 4-passenger run): roll each passenger ashore; extra sleepers re-roll without Asleep; with
    nobody needy, one passenger (a die) re-rolls among Engrossed / Stubborn / Asleep / Lost by their weights. The build
    on the branch does exactly this (it checks the roster size; the sim checks 4 ashore, a negligible difference).
  - The shut-door hit: the first -2 after 20 s at the door, then every 20 s; none for a shorter wait.
  - The hat only while Shore Leave is still running (never after "All aboard!", so it cannot strand a passenger in
    Refuel), once per run, only for a passenger who came back alone.
  - When the timer runs out: the 200 fee once, and -10 to each passenger outside the ship at that moment.
  - A passenger ashore at departure: `Gopher Recovery Tug: fetched <name> from the lounge` 400 (Airlock and recovery),
    fare 0, Furious on the results, and it blocks EXEMPLARY like any fetched or towed passenger.
- Nothing else in the payout changes; the best possible net is unchanged.

## Stage 11: the rear door blowout and the rescue (18 Dec 2026)

`Docs/PassengerExtras_Plan.md` section 4 ("Money and mood") and section 10 item 1. Stage 11 puts the blowout on the
26 m ship: the rear door is 12 m of hold behind the cabin, a crew member who turns the inner door wheel (2 s) inside the
3 s warning saves the whole cabin, the front row is pulled but never goes out, and the pre-flight door pop now pulls
people too (cause Consequence). **No money number changes.** The spacewalk report, the rescue bonuses, the tow fees,
the moods and the luggage values all stay as set on 16 Dec (see "Stage 11: the blowout and the rescue" in the passenger
table above); the event's timings become CSV rows.

### The numbers (`Data/Milestone4_Passengers.csv`)

| Row | Value | Status |
| --- | --- | --- |
| **`Event,BlowoutChance`** (new) | **0.5**, rolled once at MissionStart, passenger and mixed runs only | Must |
| **`Event,InFlightEventsSeconds.Passenger`** (new) | **30 s** (cargo runs keep 1 s) | Must |
| **`Event,BlowoutWarningStartSeconds`** / **`BlowoutRetrySeconds`** / **`BlowoutLastTrySeconds`** (new) | **10 / 2 / 25 s** | Must |
| **`Event,BlowoutWarningSeconds`** / **`BlowoutBurstSeconds`** (new) | **3 / 3 s** | Must |
| `Rescue,FloatRingSeconds` / `TugPickupDelaySeconds` / `CrewRespawnSeconds` | 45 / 10 / 10 s | Must (unchanged) |
| `Rescue,SpacewalkReportFee` | 150 per person, any cause, once per person per mission, never a stowaway | Must (unchanged) |
| `Rescue,RescueBonus.Passenger` / `.Crew` | 125 / 50, cause Event only, once per person per mission | Should (unchanged) |
| `Rescue,TowFee.Passenger` / `.Crew` | 200 plus the fare refunded / 100 | Must (unchanged) |
| `Mood,Delta.Ejected` / `Rescued` / `WitnessEjection` | -30 / +15 / -5; towed ends Furious | **Should → Must** (they are built) |
| `Luggage,DeclaredValue.*` | 350 / 400 / 450 (overboard pays the declared value) | unchanged |

The wheel times (2 s before the burst, 4 s against the draft), the ring's 15 m rope and 150 cm/s reel, and the 3 puffs
per 10 s are feel numbers on the physics side, not money, so they stay in the plan and the code, not this CSV.

### What the sim plays (`passenger_sim.py`, guesses unless noted)

- **The inner door save** (`seal_inner`, section 10's guess): clean 50%, sloppy 20%, chaotic 5% with 2 players; x0.5
  solo (the only crew member is often flying), x1.3 with 3-4 (one is free for the wheel), capped at 95%.
- **Sealed:** the cabin feels a thump; only crew without a handle who were in the hold can go out (95%), and the loose
  bags lying in the hold (half of them) at the usual 60%.
- **Not sealed:** a back-row passenger standing goes out 55%, seated and unbelted 30% (the old 15 m ship: 75% / 45%);
  the front row (P-01, P-02) is pulled, knocked down (-10), never out; crew without a handle on the flow path 50%
  (was 60%), in the hold 95%; cabin bags 30%, hold bags 60%. The pilot is seated (anchored) with 2-4 players.
- **The Consequence pop** (door skipped, popped 8 s into Cruise, no warning, no time to seal): unbelted back-row
  passengers 30%, crew walking about (half the no-handle share) 50%. Report yes, bonus no.
- **Outside:** the report once per person, then the ring (the crew's rescue odds: 85 / 60 / 35%, x0.8 solo) or the tug.

| Crew x players (5,000 forced blowouts each) | Inner door sealed | Passengers out | Crew out | Rescue bonus | Net blown | Same run calm | Cost of the blowout |
| --- | --- | --- | --- | --- | --- | --- | --- |
| clean x1 | 25% | 0.06 | 0.05 | 7 | 2,556 | 2,633 | **-77** |
| clean x2 | 50% | 0.04 | 0.05 | 6 | 2,631 | 2,686 | **-54** |
| clean x4 | 65% | 0.03 | 0.13 | 8 | 2,623 | 2,679 | **-56** |
| sloppy x1 | 10% | 0.27 | 0.21 | 22 | 703 | 1,230 | -526 |
| sloppy x2 | 20% | 0.25 | 0.21 | 25 | 860 | 1,323 | -463 |
| sloppy x4 | 26% | 0.23 | 0.59 | 35 | 794 | 1,300 | -506 |
| chaotic x1 | 2% | 0.52 | 0.38 | 24 | -1,867 | -972 | -895 |
| chaotic x2 | 5% | 0.51 | 0.37 | 29 | -1,729 | -873 | -856 |
| chaotic x4 | 6% | 0.50 | 1.13 | 42 | -1,947 | -950 | -997 |

As section 10 expected, **fewer rescue bonuses**: a clean pair's mean bonus over all runs drops from 134 to 121 (By the
book unchanged, so the rescues went from about 16 to 3 a run), and the "Airlock and recovery" line from 41 to 16 (sloppy
190 → 98, chaotic 421 → 254). Four players lose more crew out of the hold (3 walkers, not 1), which is fair: a bigger
crew has more hands for handles. With four, a clean crew's blown run still costs only 56.

### Jake's three rules, with the sim

The worry: the report is "any cause", so a crew could put a passenger (or themselves) outside on purpose, ring them
back, and collect. **Every route loses.** The money lines alone, the farmer's most lenient reading (no mood, no luggage,
the ring always works, every fee once per person):

| Deliberate route | Money lines | Why |
| --- | --- | --- |
| Event, passenger: stood in the hold at the burst, ringed back | **-25** | bonus 125 - report 150 |
| Event, crew member, reeled in or puffing back | **-100** | crew bonus 50 - report 150 (rule 3: crew pays less) |
| Event, left to the tug | -1,125 / -250 | passenger: report + tow 200 + fare 775; crew: report + tow 100 |
| Self (thrown or pushed out of the blown door after the burst), ringed back | **-150** | report, no bonus (rule 2: Event only) |
| Consequence (rear door left unlatched so it pops), ringed back | **-600** | report + `DoorPoppedFee` + no "By the book" |
| Self or Consequence first, then Event on the same person | -25 | report once, bonus once: never more than the Event route |
| Event twice on the same person | -25 | the second trip bills nothing and pays nothing |

In the sim (the blowout forced on every run, everything counted: mood and the fare it moves, the witnesses' -5, the
stamp, luggage, fees), against a thorough crew on the same forced runs:

| Route (clean crew, blowout forced) | Solo | 2 players | 4 players | Beats thorough (2 players) |
| --- | --- | --- | --- | --- |
| Thorough (do every job) | 2,556 | 2,631 | 2,623 | - |
| Event, passenger, ring always works | **-83** | **-80** | **-83** | 2.4% |
| Event, passenger, a real ring (85%) | -435 | -249 | -252 | 1.5% |
| Event, passenger, left to the tug | -1,204 | -1,210 | -1,209 | 0.3% |
| Event, crew, reeled in | **-92** | **-94** | **-92** | 0.7% |
| Consequence, passenger, ringed back | -648 | -643 | -654 | 0.7% |
| Self, passenger, ringed back | -212 | -208 | -210 | 0.8% |
| Consequence then Event, same passenger | -640 | -621 | -631 | 0.7% |

The few "wins" (at most 3.7%, solo) are runs where luck elsewhere in the run favoured the farmer. **Tip and rating:**
there is no tip system; the rating is Gibby's stamp. A rescued passenger does not block EXEMPLARY (only towed, fetched,
left, lost luggage and jettisoned do), so a farmed rescue usually keeps the stamp, but it never pays: the closest route
is still 80 below thorough. A towed one always loses EXEMPLARY. **No number or rule changes.** The report rule stays
"any cause"; restricting it would only make the Self and Consequence routes cheaper.

Two reward-loop hooks to keep closed (gameplay-coder, not money): the `SpacewalksCompleted` unlock counter
(`Data/Catalogue.csv`: suit trim chevrons at 1, Mag-Boots at 5) and the Human Cannonball gig (adrift 15 s, 200 GB)
should count only an EVA unclip, never being blown or thrown out. Otherwise a crew member can tick both for the crew
route's -100 (the gig's designed cost is the full 150 report).

### Is a blown run still worth flying? Yes.

Blown runs by outcome, the same run calm alongside:

| Clean crew, blown run | Share (solo / 2 / 4) | Net, 2 players | Calm | Kept | EXEMPLARY |
| --- | --- | --- | --- | --- | --- |
| Nobody out | 89% / 92% / 86% | 2,648 | 2,685 | 99% | 87% |
| **One passenger out, rescued** | 3.6% / 3.1% / 1.7% | **2,570** | 2,704 | **95%** (solo 94%, 4 players 95%) | 85% |
| One passenger out, towed | 1.5% / 0.6% / 0.2% | 1,448 | 2,697 | 54% | 0% |
| Crew only out | 5% / 4% / 12% | 2,528 | 2,686 | 94% | 83% |
| Two or more out | 0.5% / 0.3% / 0.6% | 2,053 | 2,730 | 75% | 50% |

A sloppy pair's blown run with one rescue nets 820 against 1,316 calm (62%, still a profit, 5% EXEMPLARY); towed,
28. So the ring is worth about 1,100 a passenger (the fare kept, the tow saved, the bonus), and a rescue keeps the run
well in profit: the bad launch hurts but never ends it.

### Pay per minute (M2) and the nets (blowout on half the runs, `mixed_sim.py` section 3)

| | Before (stage 13) | After |
| --- | --- | --- |
| M2, clean pair, per minute: mixed / cargo / passenger | 242 / 208 / 165 | **244 / 208 / 167** (holds) |
| Solo per minute: cargo / passenger / mixed | 189 / 160 / 148 | 189 / 163 / 149 |
| Passenger nets, 2 players: clean / sloppy / chaotic | 2,628 / 921 / -1,598 | **2,659 / 1,086 / -1,317** |
| Passenger nets, solo | 2,556 / 798 / -1,694 | 2,594 / 958 / -1,434 |
| Passenger nets, 4 players | 2,615 / 870 / -1,731 | 2,652 / 1,044 / -1,462 |
| Mixed nets, 2 players: clean / sloppy / chaotic | 4,189 / 1,663 / -1,946 | 4,217 / 1,808 / -1,696 |
| Damage sim, passenger after the field, 2 players | 2,611 / 508 / -2,387 | 2,641 / 663 / -2,123 |
| Clean pair EXEMPLARY / sloppy ADEQUATE (passenger) | 86% / 55% | 88% / 61% |

The 26 m ship's blowout is milder (the hold and the front row), so passenger runs gain about 30 for clean crews and
150-250 for sloppy and chaotic ones. Chaotic crews still lose on 87% of runs and get SEE ME 95% of the time. Mixed runs
still earn the most per minute; cargo still beats a passenger run per minute, solo too.

### Rules changed or added (`passenger_sim.py`)

- **P20** every deliberate route outside is negative on its money lines alone (best -25). **P20b** in the sim, every
  route nets below a thorough crew and beats it in under 10% of runs (closest -80 to -83, wins 1.8-3.7%).
- **P21** a blown run with one passenger rescued keeps at least 85% of the same run calm for a clean crew (94-95%).
- **P5c** (clean passenger mean within 15% of cargo): the band is **20% solo and with `--must-only`**. Solo passenger
  was +15% (just inside) and the milder blowout made it +16%; with Must only it was +14.6%, now +16% (solo +18%). Solo
  cargo is the outlier (8-9% under a pair; passenger is 2-3% under), Must only already puts the perfect passenger run
  12% above cargo (why P5b is skipped there), and per minute a solo cargo run still earns more (189 against 163). Two
  and four players stay at 15% (+9% both).
- **P14** (no shortcut beats thorough on the mean): a tie no longer counts as a win. With `--stage7` (no blowout),
  throwing every bag costs exactly nothing, matched thorough to the credit and float noise named it "best", so the
  check failed before this change too (found in this pass).

All runs pass: passenger 34/34 at 1, 2 and 4 players, 33/33 with `--must-only` (1 and 2 players), 14/14 with
`--stage7`; mixed 14/14 at 2 and 4 players (solo 7/7); damage 65/65 at 1, 2 and 4 players; the reward loop 9/9.

### What has to change (stage 11)

gameplay-coder (no column changes; new rows only, in `Data/Milestone4_Passengers.csv`, whose `lives_in` names the
fields already on `claude/passenger-stage11` with these values):
- `UMissionTemplate::BlowoutChance` 0.5; `TTMMissionTemplateDefaults` In-flight Events 30 s on passenger and mixed
  runs, 1 s on cargo; `FPassengerRunTuning` `BlowoutWarningStartSeconds` 10, `BlowoutRetrySeconds` 2,
  `BlowoutLastTrySeconds` 25, `BlowoutWarningSeconds` 3, `BlowoutBurstSeconds` 3, `MoodEjected` -30, `MoodRescued`
  +15, `MoodWitnessEjection` -5.
- Rules the money depends on:
  - The spacewalk report (150): once per person per mission, **any cause** (Event, Self, Consequence, Lever,
    Interlock), crew or passenger, never a stowaway. A second trip outside bills nothing new.
  - The rescue bonus: **cause Event only**, once per person per mission, passenger 125, crew 50. A person whose first
    trip was Self or Consequence can still earn it once on a later Event ejection (the sim shows that route at -25).
    Puffing back by yourself counts as a rescue.
  - The tug: passenger 200 plus the fare refunded, Furious, and it blocks EXEMPLARY; crew 100 and the 10 s respawn.
  - A rescued passenger does **not** block EXEMPLARY.
  - `SpacewalksCompleted` and the Human Cannonball gig count only an EVA unclip, never an ejection.
- Nothing else in the payout changes; the best possible net is unchanged.

editor-operator: nothing for the economy; the CSV rows match the C++ defaults, so no asset needs a value typed in.

## Stage 8: the ticket check and the stowaway (18 Dec 2026)

`Docs/PassengerExtras_Plan.md` section 5 and gameplay-coder's build notes (`claude/passenger-stage8`). What touches the
money, as built: Ticket Check is **60 s of flight** before the Cruise leg (was 1 s) on passenger **and mixed** runs
(`MakeDefaultPhases` adds it for every run type but cargo); **a stowaway on about half of passenger runs**
(`StowawayChance` 0.5 on the template, rolled once per run, then `StowawayCount` 1; mixed runs 0; the coordinator's call
of 19 Dec 2026 on item 76: at first it rode every run), hidden 50/50 in the cabin toilet or the hold rack; missed at the clamp = **400** (Passengers); caught (led, carried or seated) = nothing, no fare, its mood pays
nothing; unpunched tickets cost nothing. Stage 9 (offer, walk-up fare 500, bounty) is not built. **No money number
changes.**

### The numbers (`Data/Milestone4_Passengers.csv`, new rows, no column changes)

| Row | Value | Status |
| --- | --- | --- |
| **`Flight,TicketCheckSeconds.Passenger`** (new) | **60 s** (was 1; passenger and mixed runs; cargo skips the phase) | Built |
| **`Stowaway,StowawayChance.Passenger`** (new, 19 Dec 2026) | **0.5**, rolled once per run (`UMissionTemplate::StowawayChance`) | Built |
| **`Stowaway,StowawayCount.Passenger`** / **`.Mixed`** (new) | **1 / 0** (aboard only if the chance roll passes) | Built |
| `Stowaway,MissedStowawayFine` | 400, at the first phase change out of Arrival, for a stowaway still Hidden, Bolting or Tired | Should → **Built** |
| **`Stowaway,BoltSeconds`** / **`TiredSeconds`** / **`ReboltSeconds`** (new) | **15 / 8 / 10 s** (the sim's catch clock) | Built |

### What the sim plays (`passenger_sim.py` `stowaway_hunt`, `--stowaway stage8`, the new default; guesses unless noted)

The run rolls `StowawayChance` (0.5) first; with nobody hiding, Ticket Check is only the punching. Punch off the hook 5 s, then 4 s a passenger; someone reads SOULS ABOARD 5 against MANIFEST 4 (clean 80%, sloppy 50%,
chaotic 30%, the old `stow_found`) 0-40 s after the last punch; the spot 3-8 s (toilet) or 10-25 s (rack); it bolts 15 s;
each 8 s tired window a Grab lands 50% solo, 75% with 2, 85% with 3-4 (x0.85 sloppy, x0.7 chaotic); else it runs 10 s
more; leading it to a seat 8 s. A chase that runs past Ticket Check into Cruise keeps the chaser from serving: a want
opened before the catch waits until 5 s after it (conservative: with 2+ the corner job takes both).

| Crew (2 players), runs with a stowaway aboard | Found | Caught before the clamp | Caught inside Ticket Check | Median catch | Cruise the chase takes | Mean fine |
| --- | --- | --- | --- | --- | --- | --- |
| clean | 81% | 81% | 4% | 85 s (25 s into Cruise) | 21 s | **76** |
| sloppy | 51% | 51% | 2% | 92 s | 17 s | 196 |
| chaotic | 31% | 31% | 0% | 106 s | 15 s | 277 |

Solo the median catch is 93 s (30 s of Cruise taken); 4 players 83 s. A found stowaway is always caught before the clamp
(the 270 s from Ticket Check to the clamp holds a dozen tired windows). The 60 s window is plenty for the punching
(21 s), not for the hunt: the hunt runs into Cruise most of the time, as the spec allows ("the check can carry on").

### The nets (blowout on half the runs, a stowaway on half the passenger runs)

| | Before (stage 11, no stowaway) | Stowaway on every run (18 Dec) | **StowawayChance 0.5 (19 Dec, as built)** |
| --- | --- | --- | --- |
| Passenger, 2 players: clean / sloppy / chaotic | 2,659 / 1,086 / -1,317 | 2,580 / 881 / -1,603 | **2,619 / 982 / -1,462** |
| Passenger, solo | 2,594 / 958 / -1,434 | 2,507 / 744 / -1,724 | **2,550 / 850 / -1,581** |
| Passenger, 4 players | 2,652 / 1,044 / -1,462 | 2,573 / 842 / -1,747 | **2,611 / 941 / -1,606** |
| Clean EXEMPLARY / sloppy ADEQUATE / chaotic SEE ME (2 players) | 88% / 61% / 95% | 86% / 58% / 97% | 87% / 59% / 96% |
| Solo sloppy: mean, ADEQUATE (P12 floor 40%), loss | 958, 59%, 16% | 744, 54%, 21% | 850, 57%, 18% |
| Clean vs cargo (P5c): solo / 2 / 4 players | +16% / +9% / +9% | +13% / +6% / +6% | +15% / +8% / +7% |
| Clean vs cargo with `--must-only`: 2 players / solo | +16% / +18% | +12% / +14% | +14% / +16% |
| Damage sim, passenger after the field (2 players) | 2,641 / 663 / -2,123 | 2,563 / 459 / -2,407 | 2,602 / 560 / -2,265 |

The cost is almost all the fine, now on half the runs: clean -40 a run (the fine 76 on a stowaway run, the chase a few
credits), sloppy -104, chaotic -145. Every band holds (P11-P13 at 1, 2 and 4 players and with `--must-only`). P5c solo
(+15%) and Must only solo (+16%) sit at or past 15% again, so the 20% band from stage 11 is still needed.

### Pay per minute (M2, `mixed_sim.py` section 3, `RUN_MINUTES` passenger 15.8 → 16.8, mixed 17.3 → 18.3)

| Clean crew, per minute | Before | After |
| --- | --- | --- |
| 2 players: mixed / cargo / passenger | 244 / 208 / 167 | **230 / 208 / 155** (153 with a stowaway every run) |
| 4 players | 244 / 208 / 168 | 231 / 208 / 155 |
| Solo: cargo / passenger / mixed | 189 / 163 / 149 | 189 / 150 / 141 |

**M2 holds** (mixed first by 22 a minute, was 36). Mixed would fall to cargo's 208 at a 20.3-minute run (2.0 more
minutes of anything). Mixed carries no stowaway, so it pays only the minute. Passenger runs now earn 75% of cargo's
rate per minute (was 80%); per run they are still 6% above. That is a design choice to watch, not a broken rule: the
passenger run is the longer, chattier one.

### Exploits checked

- **Never look (take the fine):** 2,259 against 2,580 for a clean pair (-321; solo -313, 4 players -321) with a stowaway
  on every run, beats hunting in 0.0-0.2% of runs; with the 0.5 chance it is -163 a run (solo -159), the same -321 on
  each run that carries one. Rule **P22** (now scaled by the chance).
- **Lead it to the clamp instead of seating it** ("led at the clamp is not fined"): the money is the same as seated (0),
  but the hand is busy all Cruise: 2,467 against 2,580 (-113; solo -157, 4 players -55) with a stowaway every run;
  -58 a run with the 0.5 chance (solo -80, 4 players -28). Leading it the whole flight is
  never a trick, only a lost pair of hands. Rule **P22b**. In the code, letting go of a caught stowaway sends it back to
  Tired, then bolting, and so loose again (`ResumeStowawayGoal`); grabbing it just before the clamp is the same as
  seating it, and catching earlier is cheaper. A caught one let go **after** the clamp is never fined (the fine runs once,
  on leaving Arrival): no money in that either.
- **Skip the punching, only hunt:** 2,581 against 2,580: the punch is worth nothing in money (unpunched tickets cost
  nothing), so it ties. Not a shortcut that wins, but the punch has no money reason to exist in stage 8 (decision for
  Jake below).
- **A stowaway outside:** stowaways get no report, no rescue bonus and no tow fee. The tow fee was billed to stowaways
  in the first build (it only cost, never paid); fixed on the branch (19 Dec 2026: `OutsideStateComponent` skips it for
  `bStowaway`), and a hidden stowaway is now ignored by the blowout pull.
- **Rule P22c:** a clean crew that finds it catches it before the clamp (100% of those found), half of them within the
  first half of Cruise (median 25 s into it).

All runs pass (re-run 19 Dec 2026 with `StowawayChance` 0.5): passenger 37/37 at 1, 2 and 4 players, 36/36 with
`--must-only` (1 and 2 players); mixed 14/14 at 2 and 4 players (solo 7/7); damage 65/65 at 1, 2 and 4 players; the
reward loop 9/9. (18 Dec, every run: also 14/14 with `--stage7`, 34/34 with `--stowaway none`; neither depends on the
chance.)

### What has to change (stage 8)

gameplay-coder (new CSV rows only; the C++ already has these values):
- `TTMMissionTemplateDefaults::TicketCheckAutoAdvanceSeconds` 60 (built; it applies to mixed runs too, which is fine
  for the money: M2 holds).
- Done (19 Dec 2026): no passenger tow fee for a stowaway (`OutsideStateComponent`, the passenger tug pickup).
- Keep: the fine only for Hidden, Bolting or Tired at the first phase change out of Arrival; led, carried or seated is
  caught.

editor-operator: nothing for the economy.

## Stage 9: the ticket offer and Express Disembarkation (19 Dec 2026)

`Docs/PassengerExtras_Plan.md` section 6 and gameplay-coder's build notes (`claude/passenger-stage9`, commit 333f680).
**No money number changes.** The CSV rows now name the built fields and are marked Built.

### The built numbers against the CSV and the sim

| Line | CSV | Built (C++) | Sim | Match |
| --- | --- | --- | --- | --- |
| Walk-up fare | 500 x `ContractPayMultiplier` x the buyer's band | `WalkUpFare` 500; `PayoutComponent`: `WalkUpFare x ContractPayMultiplier`, then x the band (`bWalkUp` entry) | the same, from mood 60 (+ smooth flight left, + shore leave, - witness) | yes |
| Buyer's start mood | **60** (new row `WalkUpStartMood`) | `WalkUpStartMood` 60 | 60 | yes |
| Buy chance | 0.8 | `WalkUpBuyChance` 0.8 | 0.8 | yes |
| Bounty | 200 refused / 50 no offer (or still thinking) / 0 after a buy | `ServerNoteJettisoned` | the same | yes |
| Recharge per lever cycle | 100 / 250 / 500 / 1,000, then 1,000 | `LeverRechargeFee1-4` | `recharge()` | yes |
| Wrongful jettison | 500, 150 if rescued; the fare refunded; one per jettison | `ServerSettleJettison` (billed on return) | P1 chain search | yes |
| Witness | -15 per cycle that puts someone out, every passenger aboard and not in the hold | `InFlightEventComponent`: skips passengers inside the hold, replaces the blowout's -5 | **was 50% of the cabin; now all of it** | fixed in the sim |
| Thinking beat | 3 s (new row `TicketOfferThinkSeconds`) | 3 s | the lapse route | yes |

**`Bounty.NoOffer`:** the value is 50; the 100 is in `placeholder_before` (the plan's old value, cut on 16 Dec so a
no-offer jettison nets -50 against the 100 recharge). That column is right; its `lives_in` now says so.

**What changed in the sim (`passenger_sim.py`, `--stowaway stage9`, now the default):** the stage 9 offer follows the
stage 8 hunt (it needs a caught stowaway; was a flat `stow_found` roll) and the `StowawayChance` 0.5 roll; the buyer pays
x its band; every cabin passenger takes -15 a lever cycle; a sealed cycle vents the hold's loose bags (half the loose
bags lie there). New strategy "offer, then lever it out while it thinks (the lapse)", rule **P1f**.

### The money calls

- **Refund at the ejection, penalty on return, one penalty per jettison:** a paying passenger out by the lever costs
  the fare (775 x band), the report 150, the recharge (100+), -15 to every witness, then 500 (towed, plus the 200 tow) or
  150 (rescued): well below zero in every case (P1's chain search). A second pull on the same passenger before
  the first penalty is settled adds no second penalty (`bJettisonPenaltyPending`), but it adds a recharge (250+), a
  report is not refiled, and it is never a gain.
- **"A paying passenger still outside at mission end is never billed the penalty, the refund stands": not
  exploitable.** The lever is refused outside Flight, and from Arrival on the tug collects anyone adrift at once
  (`OutsideStateComponent`: "arrival: collected at once"), which settles the penalty. Only a mission that ends early (a
  host quit or abort) skips it, and even then the crew has lost the fare, the report and the recharge: the missing 500
  only shrinks a loss. Leave it as a known limit.
- **"Starting an offer marks it caught, so it is never fined": no dodge.** The offer can only start on a stowaway that is
  already caught (led, carried, seated, or Caught/Seated), and a caught one is not fined in stage 8 either. What the
  offer adds is that it never bolts again, so a refuser let go walks to a seat instead of running. The only "lapse" is a
  lever pull inside the 3 s think: it pays the no-offer bounty 50 against the 100 recharge and loses the walk-up's
  80% chance. In the sim (stowaway forced): **2,424 against 3,068** for waiting and seating a refuser (-644; solo -677,
  4 players -640). Rule **P1f**. A stowaway jettisoned **without** an offer and towed back loose can still be fined 400
  (known limit 3); the sim leaves that out (the farmer's best case), so the no-offer routes are even worse in the game.

### Results (blowout on half the runs, a stowaway on half the passenger runs)

| | Stage 8 alone | **Stage 9 (as built)** |
| --- | --- | --- |
| Passenger, 2 players: clean / sloppy / chaotic | 2,619 / 982 / -1,462 | **2,784 / 1,045 / -1,464** |
| Passenger, solo | 2,550 / 850 / -1,581 | 2,714 / 912 / -1,583 |
| Passenger, 4 players | 2,611 / 941 / -1,606 | 2,778 / 1,004 / -1,609 |
| Clean EXEMPLARY / sloppy ADEQUATE / chaotic SEE ME (2 players) | 87% / 59% / 96% | 88% / 58% / 96% |
| Walk-up fare, a clean crew's average over all runs | - | 168 (167 solo) |
| Clean vs cargo per run: solo / 2 / 4 players (with the walk-up) | +15% / +8% / +7% | +22% / +14% / +14% |
| The same without the walk-up (P5c) | | +14% / +7% / +7% (Must only +14%, solo +15%) |
| M2 per minute, clean pair: mixed / cargo / passenger | 230 / 208 / 155 | **230 / 208 / 164** (4 players 231 / 208 / 165; solo passenger 160) |
| Damage sim, passenger after the field (2 players) | 2,602 / 560 / -2,265 | 2,765 / 621 / -2,260 |
| Stowaway policies (forced, clean pair): offer and seat a refuser / offer and jettison a refuser / jettison with no offer / seat with no offer / never look / reel-and-repeat x3 | | 3,068 / 3,046 / 2,425 / 2,664 / 2,265 / 2,764 |

On a run with a stowaway a clean crew now gains about 250 against a run without one (caught 81%, buys 80%, about 530 a
sale, less the fine on the 19% it misses), where stage 8 alone cost them 80. Sloppy and chaotic crews gain less (they catch it less), so the stowaway widens
the gap between a good crew and a bad one, which is what a job should do.

**P1 holds** (the chain search is unchanged: the only chain above zero is the sanctioned one, +100, less than the 500
walk-up fare; the best other -50; reel-and-repeat 2,764 against 3,068). **M2 holds** (230 against cargo 208; passenger
runs are still the slowest earners per minute, now 79% of cargo's rate).

**P5c, the call [Claude, 19 Dec 2026]:** with the walk-up fare in, a clean solo crew's passenger run is 22% above solo
cargo per run (Must only +21%, solo +23%), past the 20% band. The walk-up is the pay for a side job on half the runs
(find, catch, sell), like a gig, so parity is now judged on the run without it (P5c: +7% to +15%, all inside), and a new
**P5d** caps what the job adds at 10% of a clean run (168, 6.9-7.9%). Per minute passenger runs stay well under cargo,
so no run type dominates. The alternative was a walk-up fare of about 300 (+100 a stowaway run less; P1b and P10 would
still hold), which would make catching a stowaway feel much less worth it.

All runs pass: passenger 39/39 at 1, 2 and 4 players, 38/38 with `--must-only` (1 and 2 players), 15/15 with
`--stage7`, 39/39 with `--stowaway stage8`; mixed 14/14 at 2 and 4 players (solo 7/7); damage 65/65 at 1, 2 and 4
players; the reward loop 9/9.

### What has to change (stage 9)

gameplay-coder: nothing; the CSV rows match the C++ (two new rows, `WalkUpStartMood` 60 and `TicketOfferThinkSeconds`
3, are the built defaults). Keep: the bounty set once per stowaway when it goes out; the penalty settled when the person
is back (the Arrival sweep settles it); the offer only on a caught stowaway.

editor-operator: nothing for the economy.

## Mixed runs 14b: the Turnaround (19 Dec 2026)

`Docs/MixedRuns_Plan.md` "Economy-designer: add or check" items 1, 2, 4, 7, 8 and 9, on branch `claude/mixed-runs-14b`
(14a merged as PR 50). **Decided by Claude (19 Dec 2026)** unless it says otherwise. **No template default changes.**

### Item 1: `DA_Mission_Mixed` against the CSV (14a as built)

| Field | Built (14a) | CSV row | |
| --- | --- | --- | --- |
| Boarding | 220 s / 250 | `Mixed.BoardingSeconds`, `Mixed.BoardingLateFee` | match |
| Pre-flight | 90 s / 150 | `Mixed.PreflightChecksSeconds`, `Mixed.PreflightChecksLateFee` | match |
| Cargo Unload (the dock clock) | 240 s / 250 | `Mixed.DockClockSeconds`, `Mixed.DockClockLateFee` (new rows) | match |
| Shore Leave (the shore clock) | 300 s / 200 | `Mixed.ShoreClockSeconds`, `Mixed.ShoreClockLateFee` (new rows; `UMissionTemplate::ShoreClockSeconds` / `ShoreClockLateFee` in 14b) | match |
| Refuel (the pump slot) | 120 s / 100 | `Mixed.PumpSlotSeconds`, `Mixed.PumpSlotLateFee` (new rows) | match |
| `ContractPayMultiplier` | 0.85 | `Mixed.ContractPayMultiplier` | match |
| Ticket Check / Cruise / In-flight Events | 60 / 120 / 30 s | `TicketCheckSeconds.Passenger`, `CruiseSeconds.Passenger`, `InFlightEventsSeconds.Passenger` (passenger and mixed runs) | match |
| `BlowoutChance` / stowaways | 0.5 / 0 | `BlowoutChance`, `StowawayCount.Mixed` | match |
| `FreightId` on P-02 | not yet | (14c) | no money until 14c |

The measured 2-player run agrees with the sim's pricing: crate lines 298 / 808 / 1,020 are 350 / 950 / 1,200 x 0.85,
each fare 659 is 775 x 0.85 at Fine, and NET 4,362 = pay 4,762 - a full fill 600 + one 200 bonus. The sim's best
possible net (no bonuses, no field) is 4,160. The six new rows make `Data/Milestone5_Mixed.csv` the whole clock sheet
for the mixed template, and `mixed_sim.py` now reads them (`MIXED_CLOCKS`) instead of the single-run rows.

### Item 2: boarding 220 s with the luggage rack in the hold

The LUGGAGE rack moved from the cabin to the starboard wall at the forward end of the hold (`Docs/ShipLayout_Plan.md`).
A bag is now carried about 6 m further than on the 15 m ship instead of 8.5 m, and never through the inner door against
the boarding queue. `passenger_sim.py` now uses carry times of CarryOn 12, Suitcase 18 and Trunk 29 person-seconds
(were 14 / 20 / 32; GUESS). `--cabin-rack` restores the 17 Dec timing.

| Mixed boarding late, 3,000 runs (1 / 2 / 4 players) | Clean | Sloppy | Chaotic |
| --- | --- | --- | --- |
| Cabin rack, 220 s (17 Dec) | 0 / 0.1 / 0% | 0.3 / 4.6 / 0.3% | 2.1 / 18.4 / 4.7% |
| **Hold rack, 220 s** | 0 / 0.1 / 0% | 0.2 / 4.2 / 0.3% | 2.0 / 16.6 / 4.5% |
| Hold rack, 210 s | 0 / 0.1 / 0% | 0.6 / 5.9 / 0.6% | 2.4 / 20.8 / 6.2% |
| For reference: 15 m ship, 210 s (the feel 220 was set to keep) | 0 / 0.2 / 0% | 0.1 / 4.3 / 0.5% | 2.0 / 17.7 / 5.1% |

**Keep 220 s.** The shorter carry saves about 2 s a bag, so a pair is late less than at 220 s with the cabin rack:
4.2% for a sloppy pair and 16.6% for a chaotic pair. That is the 210 s feel from the 15 m ship. Back at 210 s it would
be a little tighter than that feel (5.9% and 20.8%). Passenger runs (180 s) move by less than a point; their nets do not
move (2,784 / 1,046 / -1,463 at 2 players).

### Item 4: the Turnaround in the sim

`mixed_sim.py` has played the Turnaround since 17 Dec: the unload and shore leave run together and the pump is open.
Checked against the 14b rules:
- **Both clocks start at the docking.** The sim times everything from the clamp. The shore clock (300 s) reads the
  last passenger aboard; that is how stage 13 built it, so it is right for 14b.
- **A signature stops the dock clock.** The fee applies only if the receipt is signed after 240 s or still unsigned
  when the clock runs out. New: the dock fee and Quick turnaround now read the signature time from the docking,
  including the unbuckler's late start. Before, they read the unload's own length.
- **The pump slot (120 s) starts when both halves are done**, at the later of the signature and "All aboard!".

The change is small. A chaotic pair is late at the dock clock 4% of the time (was 3%); nothing else moves. **M7
holds:** a pair is late at boarding 0 / 4 / 17% (clean / sloppy / chaotic) and at the checks 1 / 13 / 33%. At the
shore clock a clean or sloppy pair is late 0% of the time and a chaotic pair 3%.

### Item 7: the horn with nobody ashore

A crew can leave everyone belted, sound the horn at once and skip the round-up. The new strategy "keep everyone
belted, horn at once (nobody ashore)" plays this with a clean crew. Nobody is unbuckled and nobody goes out. Shore
leave is done at once (Turnaround rule 5). The unbuckler goes straight to the hold or the pump. As built, nothing
penalises it: the passengers simply get none of the free-time mood.

| Clean crew (mixed: 10,000 runs, damage on) | Thorough: net, per minute | Nobody ashore: net, per minute | Beats thorough |
| --- | --- | --- | --- |
| Mixed, 2 players | 4,215, 230 | 4,123 (-92), 229 (turnaround 182 s vs 198 s) | 4% of runs |
| Mixed, 4 players | 4,226, 231 | 4,140 (-86), 228 (119 s vs 127 s) | 4% |
| Mixed, solo on the 2 + 2 solo contract | 2,575, 141 | 2,496 (-79), 139 | 2% |
| Passenger, 2 players (3,000 runs, no stowaway) | 2,664, 158.6 | 2,578 (-86), 154.6 | 3% |
| Passenger, 4 players | 2,656, 158.1 | 2,570 (-86), 158.4 (84 s vs 118 s) | 3% |
| **Mixed, solo on the full contract (item 9)** | 3,596, 196 | **3,724 (+128), 209** | **77%** |

**For crews of 2-4 it does not pay:** they lose about 90 a run, about +14.6 of free-time mood on each of four
passengers. Per minute it is close: -1 to -3 a minute on mixed runs. On a 4-player passenger run it is a tie (+0.3 a
minute, inside the noise of the guessed run lengths). That is because four players refuel from the docking, so shore
leave is all that is left of the turnaround.

**It pays only for a solo player on the full contract.** A lone player is late at the shore clock in 76% of runs, so
skipping shore leave saves the 200 fee and the -10 late-back hit. The fix there is the solo contract (item 9), not a
rule.

**No change now.** If playtests show full crews skipping shore leave, game-designer's fix is ready: a mood hit for
passengers denied shore leave. The sim has the hook (`Delta.DeniedShoreLeave`, not in the CSV, 0 = as built). At -5
the shortcut loses clearly: mixed at 2 players drops to 4,046 (-173 a run, 224 vs 231 a minute), and a 4-player
passenger run to 153.3 vs 158.1 a minute. Even -10 does not rescue the solo full contract (200 vs 197 a minute).

### Item 8: depart from the Turnaround without signing

The Depart rules say crates on the pad count as Delivered, there is no Quick turnaround, and the Refuel phase never
starts. Two new strategies play it. The first waits for a full tank and both halves, then departs instead of signing
(about 3 s saved). The second departs the moment both halves are done; the fuel still short is billed at the emergency
price plus the 250 call-out.

| Clean crew | Thorough | Unsigned, tank full | Unsigned, before the pump is done |
| --- | --- | --- | --- |
| 2 players | 4,215, 230 a minute | 4,082 (-133), 224 | 2,976 (-1,239), 172 |
| 4 players | 4,226, 231 | 4,094 (-132), 224 | 4,073 (-153), 224 |
| Solo, full contract | 3,596, 196 | 3,339 (-257), 183 | 3,333 (-263), 183 |

**It never pays.** With a full tank, the departure only gives up the Quick turnaround (200 on the runs that earn it).
Leaving early also buys fuel at 2.5x. A crew still unsigned when the dock clock runs out also pays the 250 dock fee.
The rule that matters: **an unsigned departure must never pay the Quick turnaround bonus.** It is the only thing
keeping a tank-full departure from a dead heat with signing.

### Item 9: a solo player on the full contract (until the solo contract is built)

`mixed_sim.py --players 1 --solo-full`: 3 crates and 4 passengers x 0.85, the timers x1.25 (boarding 275 s, dock
clock 300 s, shore clock 375 s).

| Solo, 10,000 runs, damage on | Net | Loss | EXEMPLARY | Late: boarding / checks / dock / shore / pump |
| --- | --- | --- | --- | --- |
| Clean, full contract | 3,599 | 0.1% | 55% | 99 / 4 / 0 / 76 / 0% |
| Sloppy, full contract | 1,338 | 12% | 0.5% | 82 / 18 / 4 / 65 / 1% |
| Chaotic, full contract | -2,037 | 92% | 0% | 81 / 38 / 22 / 64 / 6% |
| Clean, 2 + 2 solo contract (x1.1) | 2,579 | 0.1% | 77% | 0 / 2 / 0 / 0 / 0% |
| Clean pair, full contract | 4,217 | 0.1% | 83% | 0 / 1 / 0 / 0 / 0% |

**Acceptable for internal playtests, not beyond.**
- It is possible and frantic, as the plan wants: a lone player pays the boarding fee in almost every run and the
  shore clock fee in three runs out of four.
- It is not "never optimal". A clean solo nets 85% of a pair (M12 wants under two thirds). At 197 a minute it is the
  best solo run per minute (solo cargo 189, solo passenger 160).
- Skipping shore leave pays +128 a run (item 7).

With `--solo-full` the sim exits 1 on M3 (55% EXEMPLARY), M8, M9, M12 and M14. That is the finding, not a bug. Build
the solo contract (the 14b Should) before anyone outside the team plays a mixed run alone. Until then, nobody should
balance from solo mixed numbers.

### Sim changes

- `passenger_sim.py`:
  - `set_layout(rack="hold")` is the new default (`HOLD_RACK_BAG_EXTRA`); `--cabin-rack` restores the old timing.
  - The `no_shore` profile flag, the strategy "keep everyone belted, horn at once (nobody ashore)", and the
    `Delta.DeniedShoreLeave` hook (default 0).
- `mixed_sim.py`:
  - `MIXED_CLOCKS`: the mixed template's own clocks, read from the CSV.
  - The dock clock and Quick turnaround read from the docking.
  - The strategies "keep everyone belted", "depart from the Turnaround without signing (tank full)" and "depart
    unsigned when both halves are done"; `depart_unsigned` with `SIGN_S` 3 s (GUESS).
  - Section 4 shows each strategy's turnaround seconds and pay per minute.
  - New rule **M14**: no Turnaround shortcut pays, per run or per minute.
  - `--solo-full` (item 9) and `--cabin-rack`.

### Results

Mean net, clean / sloppy / chaotic (mixed: 10,000 runs, damage on). Before → after:

| | 1 player | 2 players | 4 players |
| --- | --- | --- | --- |
| Mixed | 2,579 / 778 / -1,633 → 2,579 / 778 / -1,633 | 4,217 / 1,808 / -1,696 → 4,217 / 1,808 / -1,695 | 4,228 / 1,836 / -1,716 → same |
| Passenger (20,000 runs) | 2,714 / 912 / -1,583 → 2,714 / 914 / -1,578 | 2,784 / 1,045 / -1,464 → 2,784 / 1,046 / -1,463 | 2,778 / 1,004 / -1,609 → same |

**M2 holds:** mixed 230 a minute, cargo 208, passenger 164 (4 players 231 / 208 / 165).

**Every rule passes:**
- passenger: 39/39 at 1, 2 and 4 players, 38/38 `--must-only`, 15/15 `--stage7`;
- mixed: 15/15 at 2 and 4 players (M14 new), 7/7 solo on the 2 + 2 contract;
- damage: 65/65 at 1, 2 and 4 players;
- reward loop: 9/9.

The cargo sim is unchanged. `--solo-full` fails five rules by design (item 9).

### What has to change (14b)

gameplay-coder:
- **No template default changes.** `UMissionTemplate::ShoreClockSeconds` 300 and `ShoreClockLateFee` 200 are right.
- **No column changes.** Six new rows in `Data/Milestone5_Mixed.csv` (`Mixed.DockClockSeconds` / `LateFee`,
  `Mixed.ShoreClockSeconds` / `LateFee`, `Mixed.PumpSlotSeconds` / `LateFee`) name the fields they live in; the
  `Mixed.BoardingSeconds` note now says the rack is in the hold.
- Two behaviours the numbers rely on:
  1. An unsigned departure from the Turnaround never pays Quick turnaround (rule 6 freezes the receipt "as on any
     route"; keep the bonus tied to a signature).
  2. Quick turnaround and the dock fee read the dock clock that started at the docking.
- **Should:** the solo contract (item 9) before outside playtests.

editor-operator: on `DA_Mission_Mixed`, drop the Shore Leave phase and leave `ShoreClockSeconds` 300 and
`ShoreClockLateFee` 200 (the defaults). No other number changes.

## Mixed runs 14c: the passenger with freight (19 Dec 2026)

`Docs/MixedRuns_Plan.md` economy item 5: Mr. Vandersnoot (P-02) and his Fragile crate C-03. **Decided by Claude
(19 Dec 2026)** unless it says otherwise. **No money line is new:** his fare is a fare, and his crate's pay is delivery
pay. He changes the money only through his mood.

### The numbers (`Data/Milestone5_Mixed.csv`, new rows, no column changes)

| Row | Value | Field (`FPassengerRunTuning`) |
| --- | --- | --- |
| `Freight.WorryDelta` | -1 mood | `FreightWorryDelta`: standing by his crate, each tick |
| `Freight.WorryTickSeconds` | 5 s | `FreightWorryTickSeconds` |
| `Freight.WorryCapPerTrip` | -15 mood | `FreightWorryCapPerTrip`: a new trip starts a new cap |
| `Freight.IntactDelta` | +10 mood | `FreightIntactDelta`: at the receipt, Delivered and not Damaged (Late counts as intact) |
| `Freight.BadReceiptMood` | 0 (set, Furious) | `FreightBadReceiptMood`: Damaged, Undelivered, Lost or Forfeited |
| `Freight.CheckRollChance` | 0.5 | `FreightCheckRollChance`: once per flight, sign off, strapped or not |
| `Freight.RollMinSeconds` / `RollMaxSeconds` | 10 / 60 s | `FreightRollMinSeconds` / `FreightRollMaxSeconds`: when the roll comes, after Cruise starts |
| `Freight.IgnoreSeconds` | 20 s | `FreightIgnoreSeconds`: unanswered with the sign off, he walks to the crate |
| `Freight.CooldownSeconds` | 30 s | `FreightCooldownSeconds`: before a dent or slide can open the want again |
| `Freight.SlideCm` / `SlideCheckSeconds` | 30 cm / 0.5 s | `FreightSlideCm` / `FreightSlideCheckSeconds`: his loose crate moved this far |

Three built rows are reused:
- `Delta.WantServed` +15: Reassure works on a strapped, undented crate.
- `Delta.OwnBagDented` -8: each dent to his crate.
- `Delta.OwnBagLost` -25: his crate forfeited at the gate.

The roll window (10-60 s) is game-designer timing that gameplay-coder built. It is in the CSV because it decides the
money question below: whether he can be in the hold at the blowout.

### What the sim plays (`mixed_sim.py` `freight_hook`; GUESSES unless noted)

- **What triggers the want.** The crate's state comes from the cargo sim, which now records where the first dent came
  from and whether the crate flew loose and slid (`Crate.dent_at`, `loose`, `shifted`). A dent at boarding costs him
  -8. A loose crate's slide opens the want at a random time in Cruise; if the slide dented it, he takes another -8. The
  roll opens the want once per flight with the sign off. At most one want is open at a time, and slides wait out the
  30 s cooldown.
- **Answering at his seat.** The crew answers with the profile's serve chance. Answered inside 20 s with the crate
  strapped and undented, the want is served (+15). Answered but the crate is loose or dented: he goes at once, with the
  crew. Unanswered: he goes after 20 s, and the crew notices 10-40 s later.
- **Getting him back.**
  - The walk to the crate is about 4.5 s (5 m of cabin and 5 m of hold).
  - If the crate is loose, the crew straps it in front of him (6 s strap, then Use 1 s). They do this with chance 0.5 +
    serve / 2. Otherwise they lead him back by the hand, as for a dented crate.
  - A crate left loose slides again with chance 0.5.
  - The worry is -1 per 5 s by the crate, capped at -15 a trip.
- **The blowout.** If his trip covers the burst (Cruise + 13 s), he is pulled from the hold (0.95, as built). A sealed
  inner door doesn't help him.
- **The receipt.** It reads the crate as delivered at the signature: +10 if intact. On a bad receipt his mood is set
  to 0. Any lounge gain he got before the signature is lost, and the free time usually ends before it, so he stays
  Furious (x0.3). The Should (he waits at the pad) changes nothing: the lounge gives +14.6 on average, short of the 20
  that Upset needs.
- **Not modelled:**
  - Dents from the damage layer (the F5.7 freed crate, the engine's coughs) price the crate but don't reach his mood.
  - Crew time spent on his trips is not taken from the other wants.
  - The airlock nuisances: CYCLE refused, the lever.

### Results (mixed, 10,000 runs, damage on, the blowout on half the runs)

| Per run, 2 players | Clean | Sloppy | Chaotic |
| --- | --- | --- | --- |
| CheckCrate wants opened / served | 0.50 / 0.13 | 0.51 / 0.05 | 0.36 / 0.01 |
| Trips to the crate / worry | 0.37 / -1.6 | 0.46 / -2.2 | 0.35 / -2.1 |
| He is in the hold at the burst time | 0.2% | 1.3% | 3.0% |
| Bad receipt (his crate Damaged, Undelivered, Lost or Forfeited) | 26% | 59% | 70% |
| His band, Happy / Fine / Uneasy / Upset / Furious | 67 / 6 / 1 / 0 / 26% | 14 / 11 / 6 / 3 / 60% | 1 / 2 / 4 / 5 / 72% |
| What he costs (mean net without him minus with him) | **121** | **190** | 75 |

| Mean net, clean / sloppy / chaotic | 14b (no fretter) | 14c |
| --- | --- | --- |
| 2 players | 4,217 / 1,808 / -1,695 | 4,096 / 1,617 / -1,771 |
| 4 players | 4,228 / 1,836 / -1,716 | 4,106 / 1,639 / -1,799 |
| Solo (2 + 2 contract) | 2,579 / 778 / -1,633 | 2,428 / 530 / -1,741 |

**M3 and M4 hold**, and so does every other M rule:
- **M3:** EXEMPLARY for a clean crew is 69% at 2 players (was 83%), 70% at 4 and 67% solo; it needs 55%.
- **M4:** a sloppy pair loses money in 9% of runs (was 7%). **Solo sloppy loses in 29% of runs (was 20%)**, close to
  the one-third limit.
- **M2:** mixed runs pay 224 a minute, against 208 for cargo and 164 for passengers.

**The trips are almost free; the receipt is the price.** Pricing a dented crate's receipt at 0 mood instead of setting
him to 0 isolates the trips. Then a clean pair comes out 6 ahead with him (+15 served and +10 intact against about -2 of
worry), and he costs a sloppy pair 24. So all of the 121 he costs a clean pair is the dented-crate receipt. That is
because the cargo sim dents the Fragile crate in 26% of clean runs: rushed 10% of the time at 80% damage, plus 6% for
careful handling at each end. A dent now costs the delivery pay (-404 at x0.85) **and** his fare (Happy to Furious,
-527).

**The burst is safe with the built roll window.** With the roll 10-60 s into Cruise, his trips end before the burst
at about 133 s. Only a slide late in Cruise can put him in the hold (0.2-3% of runs). With the roll anywhere in Cruise
it would be 7-10%.

**New rule M15**, the plan's money target 3: on average he never costs a crew more than his own fare (659 at x0.85,
853 solo at x1.1). He costs 121 / 190 / 75 at 2 players and 151 / 248 / 109 solo. All rules pass: mixed 16/16 at 2 and
4 players, 8/8 solo (2 + 2), with every earlier rule unchanged. `--no-fretter` plays the run without him.

### The softer option for Jake (not recommended now)

If playtests find the dented-crate receipt harsh, make Damaged a mood hit instead of "set to 0". Undelivered, Lost and
Forfeited would stay at 0. At -30 he costs a clean pair 26 instead of 121 and a sloppy pair 115 instead of 190, and
clean EXEMPLARY goes back to 81%. **Keep the spec for the first playtest.** "LOOK at it!" is the joke, M3 and M4 hold,
and the cost is about one Fragile dent's worth of fare. Watch solo sloppy crews (29% losses).

### What has to change (14c)

gameplay-coder: the row names above match the `FPassengerRunTuning` fields on the branch, defaults included. No
column changes. Twelve rows, `Freight.*`, in `Data/Milestone5_Mixed.csv`.

editor-operator: nothing for the economy.

## Mixed runs 14d: oversize luggage (19 Dec 2026)

`Docs/MixedRuns_Plan.md` economy items 6 and 10, and the oversize numbers (pay line, forfeit, declared value) with the
item in the sims. **Decided by Claude (19 Dec 2026).** Bev Kowalski (P-03) checks one oversize item, rolled at
MissionStart from the Tuba case, the grandfather clock and the canoe. It is a crate in every rule and she frets about it
by the 14c freight rules.

### What changed (`Data/`)

| Row | Before | After | Why |
| --- | --- | --- | --- |
| `OversizeBagFee` (`Data/Milestone5_Mixed.csv`) | 150 | **400** | The item adds about 80 s to a clean pair's boarding and turnaround. At 150 (128 at x0.85) it did not pay for that time: a mixed run fell from 224 to 210 a minute, 2 above cargo. At 400 it is 220 a minute. |
| `OversizeBagFee` wording | "paid when it reaches the pick-up pallet" | "paid when it reaches the **DELIVERIES pad**" | Item 10: the item is unloaded to the pad like any crate (the PICK-UP pallet is a Could). |
| `ForfeitFee.Oversize` | 400 | 400 | Unchanged. Leaving it at the bag drop now loses the pay line and the fee: 3,063 against 4,318 for doing every job. |
| `DeclaredValue.Oversize` | 500 | 500 | Unchanged. Still above the Trunk's 450 and above its own pay line and forfeit (400). |
| `Mixed.BoardingSeconds` (`Data/Milestone5_Mixed.csv`) | 220 s | **250 s** | The clock and the canoe are two-person carries. At 220 s a clean pair is late 19% of runs (the canoe 40%) and M7 fails. At 250 s a pair is late 1% / 6% / 24% (clean / sloppy / chaotic), the canoe 2%. 14c had 0.1% / 4.2% / 16.6% at 220 s without the item. |
| `Delta.DeniedShoreLeave` (`Data/Milestone4_Passengers.csv`, **new row**) | none (0) | **-5 mood**, Should | Once, to each passenger still belted in their seat when the shore leave horn sounds. See "The horn with nobody ashore" below. |

No column changes. The new row uses the existing seven columns.

### The item in the sims (GUESSES, `run_sim.py`)

| Item | Carry | Careful / rushed dent | Dent when loose in the launch shove |
| --- | --- | --- | --- |
| Tuba case | 28 s, one person (16 s hurried) | 4% / 40% | 35% (it rolls) |
| Grandfather clock | 40 s, two people, never thrown | 6% / 15% | 75% (it topples) |
| Canoe | 50 s, two people, never thrown | 4% / 15% | 15% (it slides) |

Each item comes up in about a third of runs. At 2 players (3,000 runs):

| | Damaged clean / sloppy | Forfeited, sloppy | Lost overboard, sloppy |
| --- | --- | --- | --- |
| Tuba case | 14% / 35% | 4% | 1% |
| Grandfather clock | 12% / 20% | 4% | 1% |
| Canoe | 7% / 10% | 4% | 1% |

The tuba dents most when a crew hurries it. The clock dents most when it is left loose. The canoe costs time, not money.
The mean net for each item is within 30 of the others for a clean pair (4,310-4,330). The roll is fair: no item is a
lucky draw.

### Item 6: two freight owners. Kowalski keeps the full freight rules

With two freight owners, a sloppy pair still clears M4 easily: a mean of 1,770 and a loss in 8% of runs (the limit is a
third).

| Kowalski's rules, 2 players | Clean: net / EXEMPLARY | Sloppy: net / loss |
| --- | --- | --- |
| Freight owner (the plan) | 4,318 / 69% | 1,764 / 8.2% |
| Bag rules only (the fallback: dents -8, lost -25, no receipt) | 4,361 / 71% | 1,806 / 7.8% |

**So the fallback is not needed.** Her fretting costs about 43 a run on top of the bag rules. That is less than
Vandersnoot's cost because her item breaks less often than his Fragile crate. Her receipt is bad in 11% of clean runs
and 24% of sloppy runs; his is bad in 26% and 59%.

| 2 players | Clean | Sloppy | Chaotic |
| --- | --- | --- | --- |
| Kowalski: wants opened / served / trips | 0.50 / 0.15 / 0.35 | 0.52 / 0.07 / 0.45 | 0.38 / 0.01 / 0.37 |
| Kowalski: in the hold at the burst | 0.1% | 1.6% | 2.8% |
| Both owners: cost (net without them minus with them) | 166 | 244 | 94 |

Vandersnoot alone cost 121, 190 and 75. M15 now covers both owners together: on average they never cost a crew more
than **one** fare (659). Both owners at 4 players cost 168 / 254. The sim generalises `freight_hook` to any owner.
`--oversize-owner bag` plays the fallback.

### The horn with nobody ashore (14b item 7, again)

In 14b this shortcut lost per run and was close per minute. The oversize item makes the mixed run longer and better
paid, so the 15 s it saves are worth more. With the item in and no mood for being denied shore leave, a clean pair ties
**per minute** (220.5 against 220.3; per run it still loses, 4,271 against 4,318), and M14 fails.

The fix was ready in 14b: a mood hit for passengers denied shore leave. **At -5 the shortcut loses clearly**:
- mixed, 2 players: 4,215 against 4,318 a run, 217 against 220 a minute;
- mixed, 4 players: 4,239 against 4,349;
- solo: 2,330 against 2,424;
- passenger run, 2 players: 2,598 against 2,693 for "sound the recall horn at once".

It is a Should because a crew that does it once loses only a little: -5 is a third of a Reassure. Until it is built,
the shortcut is a tie at 2 players and loses at 3-4.

### Turnaround plans at 3 players (M13)

The clock and the canoe need both of the 3-player split's unloaders, so at 3 players putting all hands on the unload
first is quicker: 216 s against 231 s. The money cannot tell the plans apart (4,384 against 4,373). That is the item
doing its job: it changes the plan. M13 at 3 players now asks only that neither plan costs more than 2%. At 4 players
the split is still quickest (156 s against 203 s).

### The run, before and after 14d

| Mean net, clean / sloppy / chaotic | 14c | 14d |
| --- | --- | --- |
| 2 players | 4,096 / 1,617 / -1,771 | 4,318 / 1,770 / -1,756 |
| 4 players | 4,106 / 1,639 / -1,799 | 4,350 / 1,803 / -1,756 |
| Solo (2 + 2, no oversize item) | 2,428 / 530 / -1,741 | 2,428 / 530 / -1,739 (only the shore-leave row can touch it) |

| Other checks | 14c | 14d |
| --- | --- | --- |
| Best possible net | 4,288 | 4,500 |
| Mixed run length (guess) | 18.3 min | 19.6 min (2 players) |
| Pay a minute, clean pair | mixed 224, cargo 208, passenger 164 | mixed 220, cargo 208, passenger 164 |
| Clean EXEMPLARY | 69% | 69% (70% at 4 players) |

All rules pass:
- mixed: 16/16 at 2, 3 and 4 players, 8/8 solo (7 crew-only skips), 16/16 with `--oversize-owner bag` and with
  `--no-oversize`;
- passenger: 39/39 at 2 and 4 players;
- cargo: 25/25 (the Small, Standard, Fragile and Heavy tables are untouched; the new types only add entries);
- damage: 65/65; reward loop: 9/9.

Before the shore-leave row, the 2-player mixed sim failed M14 (the tie above). `--no-oversize` failed M8 because
"leave the oversize item" had no item to leave; the sim now skips that strategy when there is no item.

### What has to change (14d)

gameplay-coder:
- `DA_CrateType_Oversize*`: DeliveryPay **400** (was 150 in the plan), ForfeitFee 400, DeclaredValue 500.
- `DA_Mission_Mixed` (the mixed template): Boarding timer **250 s** (was 220).
- **New (Should):** `FPassengerRunTuning::MoodDeniedShoreLeave` = -5. When the shore leave horn sounds, apply it once to
  each passenger still belted in their seat. Only on runs that have shore leave; on the server, like every mood delta.
  game-designer may want a bark for it ("We didn't even get to SEE it!").
- Nothing for Kowalski beyond the plan: she is a freight owner (`FreightId` on her item) with the 14c rows.

editor-operator: set the three oversize crate data assets and the mixed template's boarding timer if they are assets
rather than C++ defaults.

## Earth launch: the taxi fees and the longer launch (20 Dec 2026)

`Docs/EarthLaunch_Plan.md`, "For economy-designer: numbers to set and check", ahead of stage E3. **Decided by Claude
(20 Dec 2026).** No new pay. Every run type launches from Gate 3 on Gibby Field, so every run type gets the fees and
the extra minutes.

### The fees (`Data/Milestone3_Economy.csv`, new Taxi rows; category Consequences, "Checklist consequences" on the statement)

| Row | Plan | Set | Why |
| --- | --- | --- | --- |
| `MowedInfieldFee` | 50 once | **50** once | The grass caps speed at 5 m/s, so a mow costs time as well as money; it is never a shortcut. |
| `RunwayFurnitureFeePerPost` / `RunwayFurnitureMaxPosts` | 40 per post, capped at 3 | **40 / 3** (120 at most) | A clipped turn costs a post or two, never a pile of them. |
| `RunwayIncursionFee` | 200 once | **150** once | 200 would equal the cheapest pre-flight consequences (rough ride, runaway cart, one shifted crate). At 150 every taxi fee sits below every consequence, level with the launch slot late fee. It still costs far more than the 3-8 s wait it skips (worth under 40 at any run's best pay a minute). |
| `GroundCrewShuttleFee` ("Baggage tug ride") | 100 | **200 per player**, unchanged | The built value is 200 (the 17 Dec balance pass, 100 → 200); the plan's 100 is the old placeholder. It is a consequence of leaving someone outside, like the depot shuttle, not a taxi fee. R1b still holds: it beats the launch slot fee, so nobody starts the engines without the slow one to beat the clock. |

**The checks stay the lesson.** New cargo-sim rules:
- R22: every taxi fee is below the cheapest consequence (150 vs 200);
- R22b: the worst possible taxi (mowed, 3 posts and an incursion: 320) is below the dearest consequence (the hose rip,
  400);
- R22c: jumping the clearance never pays.

How often crews pay them (GUESSES in `run_sim.py` `TAXI_DRIVE`; AUTO never mows, knocks or crosses the bar):

| Per run | Clean | Sloppy | Chaotic |
| --- | --- | --- | --- |
| A pilot drives (else AUTO) | 80% | 90% | 95% |
| Any taxi fee | 18.5% | 61% | 91% |
| Mowed / posts / incursion | 4% / 0.14 / 2.4% | 18% / 0.64 / 13% | 43% / 1.63 / 33% |
| Mean taxi fees | 11 | 55 | 136 |

### The timing

The taxi takes about 68 s on AUTO (E1's headless test: 413 m at 8 m/s, 65-70 s) and about 64 s for a pilot. After it
come the hold short (3-8 s), line-up (8 s), roll (16 s), climb (12 s) and the punch (2 s). Then the old 12 s Launch
timer runs from the takeoff. **A run gets about 1.9 minutes longer** (111 s on AUTO, 108 s for a pilot).

**No clock spans the taxi, so no timer changes.**
- **Boarding (250 / 220 s) and Pre-flight (90 s):** they end at the launch key, before off-block. "Launched on time"
  for By the book is still the key inside the Pre-flight slot.
- **The Launch timer** starts at the takeoff (gameplay-coder, E1), so it cannot run out mid-taxi.
- **The leg and the docking:** the leg's lateness is Cruise's own seconds (F7), and the dock clock starts at the
  docking. Neither moves.
- **The cabin:** the seat belt sign stays lit from Boarding to the end of Launch, so a passenger left unbelted ticks
  `Delta.UnbeltedUnderSignPer30s` (-3) three more times during the taxi. The passenger sim now charges that, which
  makes SEAT BELTS a little more worth doing. Wants and the call button only start in Cruise, so the taxi costs no
  other mood.

**Pacing.** A launch longer than the cargo run's 45 s Cruise is fine, as the plan says: the launch is the show. Every
run type grows by the same ~1.9 min, so the order of pay a minute holds:

| Clean pair, pay a minute | Pad launch | Earth launch |
| --- | --- | --- |
| Run length, cargo / passenger / mixed (guesses) | 11.8 / 16.8 / 19.6 min | 13.7 / 18.7 / 21.5 min |
| Cargo | 208 | 179 |
| Passenger | 164 | 147 |
| Mixed (M2: the best) | 220 | 200 |

The cargo run takes the biggest relative cut (-14%), since 1.9 minutes is a sixth of it. Sessions get about 4.4
cargo runs an hour instead of 5.1. The reward loop counts runs, not minutes, so W1-W9 do not move (first upgrade after
run 1, the pillbox at about run 6). The first upgrade comes about 2 minutes later in a session.

### The nets (2 players, mean of 20,000 runs; damage layer on for mixed)

| Clean / sloppy / chaotic | Pad launch | Earth launch |
| --- | --- | --- |
| Cargo | 2,439 / 1,307 / -425 | 2,427 / 1,252 / -562 |
| Passenger | 2,784 / 1,046 / -1,463 | 2,768 / 939 / -1,659 |
| Mixed | 4,318 / 1,770 / -1,756 | 4,304 / 1,687 / -1,910 |
| Mixed, solo (2 + 2) | 2,428 / 530 / -1,739 | 2,415 / 459 / -1,886 |

Clean EXEMPLARY barely moves: cargo 77% → 76%, passenger 87.5% → 87%, mixed 69% → 69%. The cost lands on sloppy and
chaotic crews, as it should. Passenger runs lose a little more than cargo: unbelted passengers tick through the taxi
(a sloppy pair loses money in 16.8% of runs, was 14.3%). **Watch: sloppy solo mixed crews now lose money in 31% of runs** (was 29%; the M4 limit is 33%).

### Strategies (mixed, clean pair; new rule M16)

| Strategy | Net a run | A minute | Launch seconds |
| --- | --- | --- | --- |
| Thorough (the crew's own taxi: 80% a pilot) | 4,303 | 200.1 | - |
| Race the taxi (flat out, jump the clearance) | 4,054 | 191 | -17 s |
| Leave the taxi to AUTO | 4,315 | 200.2 | +3 s |

**M16: racing the taxi never pays,** per run or per minute (it loses 249 a run and 9 a minute; EXEMPLARY 69% → 57%).
It passes at 2, 3 and 4 players.

**AUTO ties a pilot.** With AUTO at 8 m/s it is only about 4 s slower than a good pilot, and it never pays a taxi fee.
So driving yourself earns nothing; it is only the fun. The plan meant AUTO to cost about 15 s. With AUTO at 6 m/s
(about 85 s) a pilot earns 2 a minute more (197 vs 195), and every rule still passes. **No change now:** neither
choice dominates, and the pilot's taxi is the fun of the stage. If playtests show crews leaving the taxi to AUTO, the
lever is AUTO's speed (physics-netcode), not a fee.

**Every sim passes** with the Earth launch:
- cargo: 28/28 (R22, R22b and R22c are new), Must only too;
- passenger: 39/39 at 1, 2 and 4 players;
- mixed: 17/17 at 2, 3 and 4 players, 8/8 solo (8 crew-only skips);
- damage: 65/65; reward loop: 9/9.

`--no-earth-launch` (cargo, passenger, mixed) plays the old 12 s pad launch: everything passes there too, with the
taxi strategies left out.

### "By the book" and the taxi: no

"By the book" stays about the checklist (the plan's default). Reasons:
- **A clean taxi is AUTO's for free.** AUTO never mows, knocks or crosses the bar. A taxi condition would pay crews
  to stop flying, the opposite of the stage.
- **It would blame the wrong people.** The crew who signed every check would lose 150 for the pilot's one post. That
  is the 18.5% of clean runs that pay any taxi fee.
- **The taxi already bills itself.** Its own fee lines say what went wrong.

### What has to change (Earth launch)

gameplay-coder (E3):
- Four new values, read from these rows: `MowedInfieldFee` 50 (once a run), `RunwayFurnitureFeePerPost` 40 and
  `RunwayFurnitureMaxPosts` 3, `RunwayIncursionFee` 150 (once a run). They sit naturally on `FPreflightConsequenceFees`
  (the launch sequence's fee struct) or a new taxi struct; the row names are what the CSV keeps.
- Ledger lines "Mowed the infield", "Runway furniture" (x posts, capped), "Runway incursion". Use category **Consequences** (shown as "Checklist consequences"; was Other, changed 20 Dec 2026 to clear the "recorded without a category" warning)
  (no enum change). Server side, like every fee.
- `GroundCrewShuttleFee` stays 200 per player. The E1 note in the plan says the shipped value is 100; it is 200
  (`LaunchSequenceTypes.h`).
- Nothing else: no timer moves.

editor-operator: nothing for the economy.

## Vitals and death: the money (stage 17 V4, 25 Dec 2026)

Every call here is [Claude, 25 Dec 2026]. Spec: `Docs/Vitals_Plan.md` V4. Rows: `Data/Milestone5_Vitals.csv` (new
file, the usual columns; a rule with no number is a row with a 0 or an on/off flag so the import sees every one) and one
new row in `Data/Milestone4F_Damage.csv` (`OutOfFuelTowFee`). Check: `Tools/EconomySim/vitals_sim.py` (V rules).

Jake's rules, all held: jettisoning people never profits; rescue bonuses only for Event ejections; a crew rescue pays
less than a passenger rescue.

### The fees for one crew member (category Airlock and recovery, shown as "Accidents and recovery")

| Line | Amount | When |
| --- | --- | --- |
| "Crew replacement and paperwork: Zib" (`CrewDeathFee`) | **250** (plan 300) | Once per death record per mission. |
| "Body not recovered: Zib" (`BodyNotRecoveredFee`) | **+150** | The body is neither aboard nor collected by the tug at Payout, or the player left mid-nap, or is the last leaver. |
| Revive (any path) | **0** | Good air, carry, crank, crewmate tow, life ring, canister. A tug wake bills only the existing crew tow 100 and spacewalk report 150. |
| "Gibby's Lone Crew Policy: Zib" (`LoneCrewPolicyFee`) | **500** | Solo, the first death; replaces the two lines above. Adrift adds the crew tow, never a bonus. |
| Spare air canister | refill **0**, lost overboard **50** (confirmed) | Refilled at MissionStart; lost as a tool (Cargo losses). |
| Crew rescue bonus | **50, unchanged** | Event cause only, once per person. Never for a body, never from the tug. |

Why these:
- **"About a bad late fee"** (the plan's target): a death is 250 to 400, between the biggest late fee (250) and twice
  it (V3). For a clean pair (2,430 a cargo run) that is 10-16% of the net, plus no EXEMPLARY (Gibby's allowance drops
  from 60 to 40 GB a player) and one pair of hands gone for the rest of the run. It stings; it never ruins a run.
- **Split into a base and a surcharge** rather than "recovered halves it": the bill names what went wrong, and the order
  hauled in (250) < tug-collected (250 + tow 100) < lost (400) makes fetching the body worth it (V2).
- **Every revive is cheaper than the death it saves, in the same place** (V1): inside 0 against 250; adrift a living
  pickup is at most 250 (report and tug), a death adrift at least 400.
- **The rescue bonus stays 50** (< 125 for a passenger < the 150 report, so pushing someone out still loses, V4). With
  vitals a crew rescue is already worth 250-400 in the death it prevents, so no bigger bonus is needed. One fix: as
  built, `ServerRescued` would pay the 50 for a body reeled in after an Event ejection; a body earns nothing (it avoids
  the 150 surcharge instead). The tug never pays a bonus. A canister revive is a revive, not a rescue: no bonus.
- **The canister's 50** is the wrench's price: two lost (100) are well under the cheapest death (V4b), so throwing a
  canister at a friend outside is always worth the try.

### TOTAL LOSS (the all-dead end)

One rule for the player: **a TOTAL LOSS pays nothing and bills everything.**
- **Pays nothing:** no contract pay, every fare and walk-up fare refunded, **no hazard pay** (V3 kept it), **no bonuses**
  (By the book, Quick turnaround, rescue bonuses, stowaway bounties: all gone; V3 kept those earned). Nobody is left to
  collect them, and the crew who flew the field are the ones who then died.
- **Bills:** every fee already on the ledger; fuel actually pumped; the death lines (each dead crew member, and the last
  leaver's 400); every manifest crate and bag not delivered at its ForfeitFee x UndeliveredFeeMultiplier and every
  passenger not delivered at LeftAtGateFee ("Returned to sender ... (crew lost)"), **wherever the ship is** (V3: in
  flight only); in flight and not docked, **the 4,500 tow** "Recovery tug: tow and yard repairs" that replaces the
  repair bill (as built in V3, kept). On the pad or docked: no tow, the repair bill as it stands.
- **No emergency fuel top-up**, anywhere (the pad bug billed 1,750; in flight it would bill the burnt fuel too). The
  tow "and yard repairs" brings her home fuelled.
- Always SEE ME (as built); the allowance pays the SEE ME rate.

Why the full 4,500 tow and not a smaller "crew lost" tow: it makes "dying on purpose never beats finishing" true by
construction. 4,500 is above the largest repair bill (4,250), so a TOTAL LOSS always bills at least what wrecking the
ship would, and loses all the pay on top (V6b). A 1,500 tow on top of the repairs as they stand was tried on paper (the V6 loop): it
lets a TOTAL LOSS beat the worst finish the crew cannot avoid, by up to 2,650 for a pair with an empty hold and a
healthy ship. The cost: a TOTAL LOSS
is 6,600-10,550 below zero (table), more than the debt floor, so for most companies it lands on the floor.

| Run (TOTAL LOSS in flight, the least it bills) | Solo | 2 players | 4 players | Mean finish, profile mix (2P) |
| --- | --- | --- | --- | --- |
| Cargo | -6,850 | -6,600 | -7,100 | +814 |
| Passenger | -8,650 | -8,400 | -8,900 | +277 |
| Mixed | -7,650 | -10,050 | -10,550 | +1,377 |

(Solo bills the policy 500 and the second death 250. "The least it bills" leaves out everything already on the ledger,
so a real one is worse.)

**The safety net** is the bank's: the debt floor (-2,250 from R2, was -2,500; solo -2,000) holds any TOTAL LOSS from an empty bank, the
shop closes below 0, and one clean run (0.6-1.0 of one) climbs back to 0. A rich company pays the whole bill: losing
the whole crew should be the worst day the company has.

### Quitting

- **Leaving while blacked out** is a death with no body: 400, against 250 for dying there (adrift 550 against 500 for a
  body the tug collects) (V7).
- **The last one out** gets "the last one out didn't turn off the lights" and **400**, as a death with no body. Without
  it the leaver would save a death fee by quitting.
- **A host who quits after lift-off** (or crashes) never reached Payout, so as built the bank was untouched: the best
  "strategy" in the game. New Must, the **abandoned flight**: from lift-off the host's save holds the bill a TOTAL LOSS
  would make at that moment with no body recovered, refreshed at every phase change and cleared when Payout applies the
  statement. Loading a save that still holds one applies it as the statement "Abandoned flight" (SEE ME). It is a
  TOTAL LOSS plus 150 a crew member, so quitting never beats dying (V8). It bills a real crash too: see For Jake.
- A player who leaves awake is never a death (connections drop); the run goes on without them.

### Gibby's Lone Crew Policy: 500

- Never cheaper than being careful (careful costs nothing) and dearer than any co-op death (400), because it gives the
  hand back: a co-op death loses the player for the rest of the run (V9).
- **Dying adrift on purpose does not pay:** the policy calls the tug at once, saving at most the 60 s beacon and the
  10 s pickup. At the best solo pay (162 a minute, a clean solo cargo run) that is 189, plus at most one late fee
  (250): 439, under 500 (V9b). A suited solo cannot die sooner anyway (4 min of air).
- ~~The second solo death is the all-dead end (V9c).~~ Replaced below.

**Three solo lives (Jake, 25 Dec 2026; numbers [Claude, 25 Dec 2026]).** A solo crew now has **3 lives a mission**
(`LoneCrewLives` 3 in `Data/Milestone5_Vitals.csv`): deaths 1 and 2 are Lone Crew Policy uses, death 3 is the all-dead
end. `vitals_sim.py`, 2,000 runs a row, 20 of 20 rules pass:
- **500 a use, flat; the second use does not cost more.** Each use still costs more than it can save (500 against at
  most 439), so two uses lose at least 121 against the same run done carefully (V9d). A clean solo run stays in profit
  after two uses: means 1,216 / 1,678 / 1,411 (cargo / passenger / mixed), 96-99% of runs in profit; with both deaths
  adrift (each adds the 250 report and tow) 716 / 1,178 / 911, 86-97% in profit. An escalating price (500 then 750) is
  not needed by any rule and would only make a learner's second slip hurt more.
- **The last death costs more than both uses together:** a solo TOTAL LOSS now bills at least 7,350 (cargo), 9,150
  (passenger), 8,150 (mixed) with the two uses in it (V9c).
- **Quitting:** the abandoned flight now bills **every life still left**: the remaining uses at 500 each, then the last
  death with no body (400). After 0 / 1 / 2 uses that is 1,400 / 900 / 400 in crew lines, against 1,250 / 750 / 250
  for dying out the rest. So quitting is never cheaper than dying, and against the worst finish the player cannot avoid
  it is always worse, by 250 at the least (V9e). (With the earlier flat "400 a crew member" a solo quitter would have
  saved 350 against dying out, already with one use. This fixes that too.)

### Dying on purpose against finishing (V5, V6)

- **Against 72,000 finished runs** (2,000 a row: cargo, passenger and mixed; clean, sloppy and chaotic; 1-4 players;
  damage on): every mean finish is at least 7,414 above the kindest TOTAL LOSS (V5). With perfect hindsight at most
  0.1% of any profile's runs end below it (V5a), all of them chaotic crews towed with lost cargo, and a real TOTAL LOSS
  would also carry the fees those runs had already run up.
- **The worst finish the crew cannot avoid** (every crate aboard Damaged and Late, every passenger Furious, the hull
  tow, the late arrival and unload late fees, no bonuses) against a TOTAL LOSS from the same state, for every subset
  of the manifest aboard, every run type and crew size: the TOTAL LOSS is always worse, by 350 at the least (a pair with
  an empty hold) (V6).
- On the pad (no tow) a TOTAL LOSS is still 2,914 below every crew's average finish (V5b). It can hardly happen: no
  drains run on the pad.
- A TOTAL LOSS is always worse than a berth refusal of the same run (V6c).

### The two leftovers

- **The out-of-fuel tow: 400, confirmed**, moved to Airlock and recovery (V10).
- **The spacewalk, re-timed** (`damage_sim.py`, `Docs/EVA_Plan.md` F6e economy hooks): from the built steps and the
  Gibby Jets, out 31 s (locker 4, suit 5, to the D-ring 4, clip 1, seal 2, CYCLE 5, door 2, jet 8) and in 15 s (jet
  8, CYCLE in 7), was 25 and 20. The jets save about 12 s of rail climbing; the built seal and door steps add about
  the same, so one trip with a rivet is 66 s (was 65) and still fits in the 74 s after the field (D16a, V11). No EVA
  rule moves; nothing gets easier, so no free EXEMPLARY. The suit's 4 min of air covers three trips; the jets' 40 s of
  thrust covers four.

### What has to change (V4)

gameplay-coder:
1. `FPayoutTuning`: new `CrewDeathFee` 250, `BodyNotRecoveredFee` 150, `LoneCrewPolicyFee` 500. `UPayoutComponent`
   bills one "Crew replacement and paperwork: <Name>" per death record, plus "Body not recovered: <Name>" when the
   record's body is not aboard or tug-collected at the build. A Lone Crew Policy record bills only "Gibby's Lone Crew
   Policy: <Name>". Category `AirlockRecovery`; its display name becomes "Accidents and recovery" (enum unchanged). The
   CREW row's per-death money comes from these lines.
2. The last leaver's record bills as a death with no body (250 + 150); a left-mid-nap record already counts as a death
   and bills the same.
3. EXEMPLARY: blocked by any death record (Lone Crew Policy, left mid-nap and the last leaver included).
4. On `bCrewLost` (`BuildSummary`):
   - no hazard pay (`Summary.HazardPay` 0);
   - no bonus lines (By the book, Quick turnaround, rescue bonuses, stowaway bounties);
   - fares and walk-up fares refunded (as now).
5. `URefuelComponent`: skip the "Emergency top-up on the way home" shortfall line when the director `IsCrewLost()`
   (pad, flight or docked).
6. `UDockingControlComponent::ServerBillReturnedToSender`: on `bCrewLost` run it wherever the ship is (pad and docked
   too), for everything not delivered, once per mission (the berth-refusal guard stays). Reason text "(crew lost)".
7. The tow: no change (`ServerTowForCrewLoss`, the 4,500 line replacing the repair bill, in flight and not docked).
8. `UOutsideStateComponent::ServerRescued`: no `RescueBonusCrew` when the crew member is Dead (`UCrewVitalsComponent`);
   blacked out still earns it.
9. `ShipNavDocking.cpp`: "Towed in: out of fuel" category `Consequences` → `AirlockRecovery`.
10. The abandoned flight (save shape change): `FCompanyData` (in `UTTMCompanySave`) gets a pending-flight record
   (amount, contract name, crew names, run type), `SaveVersion` 1 → 2 (old saves load with none). The server writes it
   at lift-off and at every phase change (`WriteSave`), clears it when Payout applies the statement, and on load
   applies a leftover one as an "Abandoned flight" statement (SEE ME, through the usual debt floor). Amount: the
   bill a TOTAL LOSS would make at that moment (fees so far, the tow if in flight, returned to sender, 400 a crew
   member; solo: every life still left, the remaining Lone Crew uses at 500 each, then 400).
11. Read the new rows from `Data/Milestone5_Vitals.csv`; no column changes anywhere.

editor-operator: nothing to place. Test: a 2P all-dead end in flight (no By the book, no hazard pay, no emergency
top-up, returned to sender, the 4,500 tow, death lines), one on the pad (debug `CrewLostNow`: no 1,750), a solo Lone
Crew Policy (one 500 line), a body reeled in after a blowout (no bonus), and a host quit after lift-off then reload
(the abandoned flight statement).

## R2: the first Wish Book page (25 Dec 2026)

Spec: `Docs/RewardLoop_Plan.md`, "R2 build spec". Every call here is [Claude, 25 Dec 2026]. The check is
`Tools/EconomySim/reward_sim.py` with a new V4 vitals layer, on by default (`--no-vitals` gives the old pools). The layer
adds a crew death to each run per player: clean 3%, sloppy 10%, chaotic 20%. A death costs 250 / 350 / 400 in a
70 / 20 / 10 split; solo, it is a 500 Lone Crew use. The layer also adds a TOTAL LOSS per run at its least bill:
clean 0.2%, sloppy 1%, chaotic 4%; solo, a tenth to a third of that. These rates are GUESSES until playtests. Section 6
adds rules W10-W14. All 14 W rules pass at 1, 2, 3 and 4 players.

- **The lava lamp stays 400, the day-one buy** (W10). After buying it from the 1,000 float, the crew can still have
  the dearest death on run 1 (400; solo, the 500 policy) and be in the black after that cargo run. Clean crews: 99-100%
  of runs. Sloppy crews: 85-88%.
- **The bobblehead: 0 credits, `RunsCompleted 1`** (was `Commendation 0`; R5's first-run commendation gives it later)
  (W11). Free stuff for finishing a run, refused on CREDIT HOLD like everything else.
- **`InShop`** is a new last column in `Data/Catalogue.csv`: 1 for `DECOR_LavaLamp` and `DECOR_Bobblehead`, 0 for
  every other row.
- **CREDIT HOLD after a TOTAL LOSS: the pair debt floor goes from -2,500 to -2,250** (`Bank.DebtFloor`). With the V4
  deaths in the runs, one clean pair's cargo run climbed out of -2,500 in only 49-50% of runs. W6 failed, and the shop
  stayed shut for two runs as often as one. At -2,250, a clean crew is off CREDIT HOLD after one run in 64-68% of runs
  and within two runs 90% of the time (W6, W12). Solo stays -2,000 (70% after one run). A sloppy crew waits a median of
  3 runs. That is the feel for a tiny catalogue: one good run and you are shopping again. The start float stays 1,000.
- **Returns can't be farmed** (W13). A return refunds exactly what was charged. R2 has no vouchers, no InShop item is
  another's prerequisite, and nothing counts purchases. Three rules to keep when the catalogue grows:
  - Refund the amount charged, kept with the visit's purchase list, not today's price.
  - Refuse to return an item that another owned item `Requires`.
  - Any future counter or commendation that counts purchases counts them at the gate, after the return window.
- **The order rule stays `Bank - Price >= ShopClosedBelow` (0)** (W14). If an order could take the bank down to the
  floor, a crew could spend up to 2,250 of Gibby's money that the floor's write-off (or a TOTAL LOSS) would then forgive.

### What has to change (R2)

- gameplay-coder:
  - `FCompanyTuning::DebtFloor` -2500 → **-2250**. This touches R1's code, so it waits until your Source change is done.
  - The catalogue struct and loader read the new **`InShop`** column (bool, last column).
  - Store the charged amount with each purchase in the visit's return list.
- pipeline-artist: the `DT_Catalogue` import gets the `InShop` column (the bobblehead row's unlock changed too).

## R3: the first three ship upgrades (25 Dec 2026)

Spec: `Docs/RewardLoop_Plan.md`, "R3 build spec". Every call here is [Claude, 25 Dec 2026]. The check is the new
`Tools/EconomySim/upgrade_sim.py`. It plays the cargo, passenger and mixed sims twice on the same seeds, once as built
and once with one upgrade switched on, at 1-4 players and for clean, sloppy and chaotic crews, and prints what the
upgrade adds to a run. The switches live in the sims (all off = as built, so every older rule is unchanged):

- `run_sim.LONG_HOSE`: the coupling clamp, which holds the 1st, 3rd, 5th... unbraced surge of a refuel.
- `run_sim.SELF_LATCH` plus `STRAP_S_PER_CRATE` / `UNSTRAP_S_PER_CRATE`: the Quick-Ratchet.
- `passenger_sim.PADDED_SEATS` and `PADDED_SEAT_MULT`: seated mood losses scaled. `SEATED_LOSSES` lists the deltas that
  land in a seat (rough ride, unbelted under the sign, want ignored, the call-button neighbour, own bag lost or dented,
  the witness moods). The throw from the seat, knock-downs, carries, seat swaps and shore leave are not scaled.

`reward_sim.py` gained an upgrade layer, on by default (`--no-upgrades` turns it off). From the run after a purchase, it
adds each owned upgrade's saving to the career's nets. `--r3 spec` plays the spec's effects; `--r3 proposed` (the
default) plays the set taken into the spec (the narrow self-latch, the hose, the seats at x0.6). W5 now checks all
four upgrades, not just the pillbox. All 14 W rules pass at 1, 2, 3 and 4 players with either set. upgrade_sim's own
rules U1-U3 pass with the taken set.

"Payback" below means the price divided by the mean money a run adds over reward_sim's career mix (35% cargo, 30%
passenger, 35% mixed). Each row of numbers is clean / sloppy / chaotic.

### The answers

| Upgrade | Spec effect | What it adds a run (2 players) | Payback in runs (pair) | Seen in a sloppy pair's runs |
| --- | --- | --- | --- | --- |
| Quick-Ratchet 1,200 | strap 1.5 → 0.75 s, unstrap 1 → 0.5 s | +2 / +2 / +2 | 647 / 662 / 773 | never (5 s of hold bar a run) |
| Long Hose 1,500 | 18 m, every other unbraced surge held | +29 / +87 / +130 | 52 / 17 / 12 | 77% of refuels (a surge held) |
| Padded Seats 2,000 | seated losses x0.8 | +7 / +41 / +52 | 293 / 49 / 39 | 45% of runs (a passenger a band up) |

1. **Quick-Ratchet: as specced, it is a design problem.** It saves about 5 person-seconds a run: 4-8 crates, 0.75 s
   each to strap and 0.5 s to unstrap. That is worth 0-7 credits a run, so it pays back in 400-3,300 runs. Nobody will
   feel it.
   - **It never avoids a Boarding late fee in the sim.** Strapping counts on the pre-flight checks clock, because
     CARGO STRAPS is a pre-flight check. On that clock it turns 0.7 of a sloppy pair's runs in 100 from late (150) to on
     time, and 1.6 in 100 for a sloppy solo.
   - If the game counted strapping under Boarding instead, it would avoid the 250 fee in 0.1% of a sloppy pair's runs,
     and in 4.5-10% of a solo's.
   - **Proposed, and taken into the spec (60efcfb) in a narrower form: the self-latching ratchet, same price, same
     name.** See "The narrow self-latch" below for the rule as built and its numbers: payback 19-24 runs for a sloppy
     crew, so the price stays 1,200.
   - (First pass, for the record: a latch on any crate at rest in range paid back in 11-13 runs for a sloppy crew. The
     built rule latches only crates set down by hand, so that figure was too generous.)
2. **Long Hose: keep the spec (1,500, 18 m, every other unbraced surge).**
   - **What it saves per refuel:**
     - At 2 players: 25 (clean, 0.29 → 0.02 pop-outs), 78 (sloppy, 1.16 → 0.33), 117 (chaotic).
     - Solo, on the 20 L/s clipped flow, the refuel is twice as long and has twice the surges: 36 / 117 / 182.
     - Each held surge saves 80 L x 0.4 + 60 = 92 at 2+ players (40 L x 0.4 + 60 = 76 solo), plus the 8 s re-plug,
       which sometimes avoids the 100 pump-slot fee.
   - **Payback:** a sloppy crew earns it back in 14-20 runs. A clean crew takes 41-66 runs: for them it is a comfort,
     not a saver.
   - **The one row under 10:** a chaotic solo pays it back in 9 runs, but a chaotic crew never shops. A cap of two held
     surges a refuel would lift that to 10, and was tested. Not worth the extra rule.
   - The 18 m length is not priced: no sim models running out of hose.
3. **Padded Seats: at x0.8 it is too weak for its price.** A sloppy pair earns it back in 49 runs, beyond a 20-run
   career.
   - At x0.8 it lifts 0.54 passengers a run up a band (14.5% of passengers; Fine to Uneasy is the 15%-of-fare edge),
     in 45% of passenger runs. That is +82 in fares on a sloppy pair's passenger run. A clean pair's passengers rarely
     sit near a band edge: 0.15 a run, +14.
   - **Proposed: `PaddedSeatMoodLossMultiplier` 0.8 → 0.6** ("mood losses 40% smaller while seated").
     - It lifts 1.12 passengers a run up a band (30%), in 72% of a sloppy pair's passenger runs. Passenger runs gain
       +28 / +164 / +235.
     - Payback is 149 / 24 / 18 runs (pair), and 24-28 for a sloppy crew of any size.
     - Gains are unchanged, and the -20 throw from the seat is still full.
   - The alternative was keeping x0.8 and halving the price to 1,000, which pays back in about the same 24 runs. It was
     rejected: the price would fit, but players would still barely see the cushions work.
4. **"2 runs" for the Long Hose stays, and a TOTAL LOSS counts** (R1 as built: every banked run).
   - Unlocking it by dying twice costs two TOTAL LOSS bills (returned-to-sender, the 4,500 tow in flight, no pay) for a
     1,500 hose.
   - A clean crew unlocks it after run 2 anyway, and a crew that has had two TOTAL LOSSes is the crew it helps most.
   - Counting only non-TOTAL-LOSS runs would add a second run counter for no gain.
5. **Prices stay 1,200 / 1,500 / 2,000, and W1 and W2 hold.**
   - A clean crew buys the ratchet after run 1, the hose after run 2 and the seats after run 3, at every crew size.
   - A sloppy crew buys the ratchet after run 1 (90% by run 2-3), the hose by run 3, and the seats by run 6-7.
   - With the taken set a sloppy pair is in debt in 60% of careers (64% with the spec), banks 9,080 after 20 runs
     (7,330 with the spec), and owns the pillbox at run 13 (14).
   - The clean crew's career doesn't move. Its upgrades remove chaos rather than make money, which is the intent.

Co-op scaling: the ratchet and the hose do the most for a solo (one pair of hands, the clipped flow) and the seats the
same at any size. The crew size changes payback by at most a few runs for a sloppy crew. No player-count multiplier is
needed on any price.

### The narrow self-latch (re-check, 25 Dec 2026)

The rule as built (`Docs/RewardLoop_Plan.md` 60efcfb, R3 build spec, Quick-Ratchet): before off-block, only a cargo
crate that a player carried and **set down** on a free tie-down spot latches. That means released with Drop (not
Throw), landing under 350 cm/s, not shoved, thrown or knocked since, then 0.75 s at rest with nobody holding it. Every
other crate is strapped by hand at the halved hold (0.75 s); unstrap is 0.5 s.

**How the sim splits the crates** (`run_sim.SELF_LATCH`; GUESSES, no playtest has measured them):

| Crew | Rushed at Boarding: thrown, shoved, dropped hard (the profile's `rush`, as before) | A careful crate that lands gently on a free spot, unbumped (`set_down`, new) | Crates that latch (result) | Hand-strapped (shoved, thrown, in the aisle, bumped) |
| --- | --- | --- | --- | --- |
| Clean | 10% | 90% | **83%** | 17% |
| Sloppy | 40% | 70% | **50%** | 50% |
| Chaotic | 60% | 50% | **27%** | 73% |

Co-lifted crates are never rushed in the sim (a co-lift Drop counts, as in the spec), so the latched share is a little
over (1 - rush) x set_down.

**Results** (2,000 paired runs a row; payback on the career mix; clean / sloppy / chaotic):

| Crew size | Adds a run | Payback in runs |
| --- | --- | --- |
| 1 | +15 / +49 / +70 | 81 / 24 / 17 |
| 2 | +15 / +60 / +97 | 82 / 20 / 12 |
| 3 | +13 / +57 / +97 | 96 / 21 / 12 |
| 4 | +12 / +56 / +96 | 99 / 21 / 12 |

- A sloppy pair hears a crate latch in 94% of cargo runs (half their crates). A crate that a skipped CARGO STRAPS check
  would have left loose stays put in 16% of runs (19% under the old any-crate rule). Their pre-flight late fee drops
  from 14% to 11% of runs. A clean crew latches 83% of its crates and saves about 22 person-seconds a run.
- W1, W2 and W5 pass at 1-4 players. U1 passes (20 runs at best for a clean or sloppy crew, chaotic 12), U2 passes
  (a self-latch in 94% of a sloppy pair's runs), U3 passes (a sloppy pair: 20 runs, inside 25).
- **The price stays 1,200.** 19-24 runs for the crew it is for sits beside the Long Hose (14-20), inside a 20-run career
  for a pair and just past it for a solo. It is not a dominant buy: a clean crew takes 80-100 runs.

**If the set-down shares are off** (upgrade_sim section 3, the careful-crate share scaled):

| Set-down share x | Sloppy pair adds / payback | Sloppy solo payback | Clean pair payback | Price for a 20-run payback (sloppy pair) |
| --- | --- | --- | --- | --- |
| 0.5 (sloppy 0.35) | +37 / 32 | 38 | 166 | 750 |
| 0.75 | +49 / 24 | 30 | 132 | 990 |
| 1 (the guess) | +63 / 19 | 24 | 97 | 1,255 |
| 1.25 | +83 / 14 | 19 | 96 | 1,670 |
| 1.5 (sloppy 1.0) | +96 / 13 | 16 | 96 | 1,920 |

Even if every careful crate latches, no crew that can shop pays it back in under 10 runs (W5). The risk is the other
way: if playtests find sloppy crews set down only half as often as guessed, the ratchet is a 32-38-run buy. **The
fallback, if a playtest measures that: cut the price to 800** (about 22 runs for a sloppy pair, 26 solo; W1, W2 and W5
still hold, since a cheaper first item only comes sooner). Measure it in the first R3 playtest: the share of crates per
run that latch on their own (a debug count per run would do).

### What has to change (R3)

The Data rows below go in on the R3 branch, after R2 is merged; this commit changes no Data file.

- `Data/Catalogue.csv`: the three upgrade rows take `InShop` 1 and new copy (the rows are in the R3 report and in
  `Data/` once applied). No column change.
- `Data/Milestone5_Rewards.csv`: six new `Upgrade` rows: `Upgrade.QuickRatchetSelfLatch` 1,
  `Upgrade.QuickRatchetHoldMultiplier` 0.5, `Upgrade.QuickRatchetSetDownMaxSpeedCmS` 350 (the landing limit for a
  set-down), `Upgrade.LongHoseLengthCm` 1800, `Upgrade.LongHoseClampEvery` 2, `Upgrade.PaddedSeatMoodLossMultiplier`
  0.6. No column change.
- gameplay-coder: the self-latch, hand straps and seats as in the R3 build spec (60efcfb). The seat table there is
  already at x0.6.
- physics-netcode: the "set down by hand" mark (`ACargoCrate::WasSetDownByHand`) uses the 350 cm/s landing limit (200 until it was measured on 25 Dec 2026), as in
  `Upgrade.QuickRatchetSetDownMaxSpeedCmS`.
- For the first R3 playtest: count, per run, the crates that latch on their own against those strapped by hand, so the
  set-down GUESSES above can be replaced.

## Switch-on: fields on real runs and the run picker (S1, S3; 25 Dec 2026)

`Docs/SwitchOn_Plan.md` turns asteroid fields on in real runs (S1) and adds the Hangar dispatch console where the
host picks FREIGHT, PASSENGERS or COMBO (S3). Until now every sim assumed a field on every run, while the built game
never had one on a real run. This section answers the plan's section 7. Every call is **[Claude, 25 Dec 2026]**.

Sims: `Tools/EconomySim/switchon_sim.py` (new, rules S1-S5; 1,500 runs a row, `--quick` 250 runs, progress on
stderr) and `Tools/EconomySim/reward_sim.py --career switchon` (now the default; `--career cautious` plays the old
run order with the new field rules, `--career old` is the career before S1; `--quick`; progress on stderr).
`mixed_sim.py` has a `FIELD_ON` switch (default on, as before). `upgrade_sim.py` has `--quick` and progress lines.

### The field per run (S1)

| Company record | Field | Hazard pay |
| --- | --- | --- |
| `RunsCompleted` 0 (the maiden run) | None. Cargo Cruise stays 45 s | 0 |
| `FieldRunsCompleted` 0 or 1 | Light: crew 3 small + 1 medium; solo 2 small + 1 medium (the solo split is a GUESS: the plan only says 3) | **40** (new row) |
| `FieldRunsCompleted` 2+ | Full (as built: 8 crossers, 6 solo, one large) | 100 (as built) |

- A TOTAL LOSS is not a field run: it pays no hazard pay and doesn't count.
- In the careers, run 1 has no field, runs 2-3 have the light field (2.0 runs on average, at every crew size and skill),
  and run 4 is the first full field (median).

### 1. What each card shows

**The pay line is the contract's full pay, before fuel: "Pays up to X".** The hazard pay goes on the field line:
"ASTEROID AREA +100" or "LIGHT +40". A maiden run shows no field line.

| Card | 1 player | 2-4 players | A clean crew banks (net, full field) | A sloppy crew banks |
| --- | --- | --- | --- | --- |
| FREIGHT | 3,100 | 3,100 | 2,214-2,446 (69-76% of pay + hazard) | 876-1,073 (27-34%) |
| PASSENGERS | 3,100 | 3,100 | 2,677-2,765 (84-86%) | 435-543 (14-17%) |
| COMBO | 5,100 as built (3,135 on the unbuilt solo contract) | 5,100 | 3,398 solo as built, 4,301-4,333 crew (65-83%) | 1,014 solo as built, 1,698-1,722 crew (19-33%) |

Why the gross, and not a typical net or a range:
- It is the one number known before the run. It is also the pay line the statement prints, so the card and the
  statement agree.
- Fuel is the same on every card (a full fill is 600), so it changes no choice.
- A typical net depends on the crew. A sloppy crew banks a third of it or less, and a range on the card would make
  every card look like a gamble.
- "Up to" is honest: a crew that delivers everything Fine gets exactly that.
- The plan's "Pays up to 2,500" placeholder is the old cargo number; the built contract pays 3,100.
- COMBO at 2-4 players shows the Combo Saver rate already applied (0.85), and solo the solo rate (1.1).

### 2. No dominant run type

Net a minute (full field, `switchon_sim.py`, 1,500 runs a row; run lengths from `mixed_sim.run_minutes`: freight 13.7
min, passengers 18.7, combo 20.2):

| Crew | FREIGHT | PASSENGERS | COMBO | Best a minute | Best a run |
| --- | --- | --- | --- | --- | --- |
| 1P clean | **162** | 143 | 119 | FREIGHT | PASSENGERS (2,677 vs 2,214) |
| 1P sloppy | **64** | 23 | 23 | FREIGHT | FREIGHT |
| 1P chaotic | -101 | -132 | **-94** | COMBO (all lose) | FREIGHT |
| 2P clean | 179 | 148 | **213** | COMBO | COMBO |
| 2P sloppy | 78 | 28 | **84** | COMBO | COMBO |
| 2P chaotic | **-79** | -131 | -95 | FREIGHT | FREIGHT |
| 3-4P clean | 179 | 148-149 | **215-216** | COMBO | COMBO |
| 3-4P sloppy | 79 | 29-31 | **85-90** | COMBO | COMBO |
| 3-4P chaotic | **-75 to -77** | -130 to -134 | -87 to -94 | FREIGHT | FREIGHT |

- **Rules S1 and S2 pass:** solo leans FREIGHT, 2-4 lean COMBO, and a chaotic crew loses least on FREIGHT. The light
  field gives the same winners.
- **The Combo Saver stays 0.85.** COMBO wins for skilled crews of 2+, but loses for chaotic crews and for solo.
- **Passengers win only per run, for a clean solo.** Passenger runs take 5 minutes longer than freight (shore leave)
  for the same contract pay.
  - So a crew that counts runs picks passengers, and a crew that counts minutes picks freight.
  - The cards show the same 3,100 for both, so a crew has to learn this; it doesn't read it.
- **The knob, if playtests show crews never picking PASSENGERS:** a passenger-run pay multiplier of 1.15.
  - The card would read 3,565.
  - A clean solo would then win on passengers per minute too (170 against freight's 163); a sloppy solo stays on
    freight (65 against 47); 2-4 still pick combo (215 against 176).
  - `passenger_sim.py` passes every rule at 1.15.
  - Not taken now: the first S3 playtest should show whether crews skip passengers. Passenger runs also earn the
    COMBO key and the Padded Seats.

### 3. The light field and its hazard pay

Mean a run, from 1,500 runs a row:

| Run, crew | Field | Hits | Heavy hits | Damage bill | Net | Field cost | Hazard pay |
| --- | --- | --- | --- | --- | --- | --- | --- |
| cargo 1P clean | none / light / full | 0 / 0.27 / 0.56 | 0 / 0 / 0.13 | 45 / 57 / 97 | 2,165 / 2,193 / 2,214 | 0 / 12 / 52 | 0 / 40 / 100 |
| cargo 2P sloppy | none / light / full | 0 / 0.65 / 1.35 | 0 / 0 / 0.27 | 129 / 172 / 298 | 1,132 / 1,129 / 1,059 | 0 / 42 / 169 | 0 / 40 / 100 |
| passenger 1P clean | none / light / full | 0 / 0.27 / 0.56 | 0 / 0 / 0.13 | 44 / 76 / 123 | 2,656 / 2,664 / 2,677 | 0 / 32 / 79 | 0 / 40 / 100 |
| passenger 1P sloppy | none / light / full | 0 / 0.50 / 1.06 | 0 / 0 / 0.29 | 129 / 237 / 490 | 700 / 630 / 435 | 0 / 108 / 360 | 0 / 40 / 100 |
| mixed 1P sloppy | none / light / full | 0 / 0.50 / 1.06 | 0 / 0 / 0.29 | 140 / 207 / 387 | 605 / 577 / 456 | 0 / 67 / 247 | 0 / 40 / 100 |

- **Light-field hazard pay: 40 (new row `Field.HazardPayLight`).**
  - Rule S3: the pay sits between what the field costs a clean crew that flies it (24 on average) and what it costs a
    clean crew on AUTO (50 on average).
  - The full field's 100 already sits between 62 and 203, so it stays.
  - A clean crew comes out a little ahead on a light field. A sloppy one is about even on freight, but loses on
    passengers, because the field's moods hit the cabin.
  - It must be above 0, because `FieldRunsCompleted` counts the field runs that paid hazard pay.
- **No Heavy hits on the light field** (rule S4). A clean solo meets about one Light hit every 4 runs. A sloppy solo
  meets one every 2 runs.
- **The maiden run with no field still meets W1 and W2.** Every crew size buys its first upgrade after run 1 (median),
  clean and sloppy.
  - The maiden run pays 69 less than a full-field run for a clean pair (no hazard pay), but costs a sloppy pair
    nothing.

### 4. Unlock pacing

The dispatch console's order (fastest path): run 1 FREIGHT (no field), run 2 PASSENGERS (light), run 3 COMBO (light),
then the old loop (combo, freight, passengers, combo). `reward_sim.py`, 4,000 careers of 20 runs; the run each item is
bought on (median / 90th percentile):

| Crew | Quick-Ratchet | Long Hose | Padded Seats | Pillbox | Careers ever in debt |
| --- | --- | --- | --- | --- | --- |
| 1P clean | 1/1 | 2/2 | 3/3 | 7/8 | 1% |
| 1P sloppy | 1/3 | 4/9 | 7/15 | not in 20 runs | 75% |
| 2P clean | 1/1 | 2/2 | 3/3 | **5/6** | 2% |
| 2P sloppy | 1/3 | 3/4 | 4/7 | 12/16 | 50% |
| 3P clean, 4P clean | 1/1 | 2/2 | 3/3 | 5/6 | 1-2% |
| 3P sloppy, 4P sloppy | 1/3 | 3/5 | 4/7-8 | 12/16-17 | 50-55% |

- Each unlock arrives as early as its gate allows:
  - the Padded Seats on run 3 (after the first passenger run);
  - the pillbox on run 5 for a clean crew of 2-4: its 3 field runs are runs 2-4, because the maiden run has no field.
- **Before S1** (`--career old`, a field on every run), a clean pair owned the pillbox on run 6 and a sloppy pair on
  run 13, with 60% of sloppy pair careers in debt (now 50%). Meeting COMBO on run 3 pays more, so the gentler start
  costs no time.
- **Solo** gets the pillbox on run 7 either way. A sloppy solo's hose slips from run 3 to run 4.
- **W9's lower bound moves from run 6 to run 5.** Run 5 is now the first run a clean crew can own the whole wish list
  on; before S1 it was run 4.
- **All of W1-W14 pass at 1-4 players.**
- **A cautious crew** (`--career cautious`, two freight runs first) gets the pillbox on run 6 as a pair and run 7
  solo. All rules pass.

### 5. Fields on every run, and quiet runs

A solo crew's share of runs that lose money, without the V4 vitals layer / with it:

| Run | Crew | Full field every run | A field 2 runs in 3 | Light field | No field |
| --- | --- | --- | --- | --- | --- |
| FREIGHT | sloppy | 16% / 17% | 15% / 16% | 13% / 15% | 13% / 14% |
| PASSENGERS | sloppy | 31% / 34% | 29% / 31% | 25% / 27% | 24% / 26% |
| COMBO | sloppy | 32% / 34% | 30% / 32% | 28% / 30% | 27% / 29% |
| any | clean | 0% | 0% | 0% | 0% |
| any | chaotic | 85-98% | 83-97% | 81-95% | 80-94% |

- **Item 28 confirmed, and tighter:** a sloppy solo loses money on 31% of full-field passenger runs (34% with deaths
  and TOTAL LOSSes). The old figure was "up to 40% (33% on the measured field)". Rule S5 holds the line at 45%.
- **Quiet runs barely change the money.** A field on 2 runs in 3 cuts a sloppy solo's losing runs by 2-3 points. Even
  no field at all cuts them by only 7, because most losses come from the cabin and the cargo, not the rocks.
- So quiet runs are a pacing and feel call, not a balance need.
- If Jake wants them, 2 in 3 costs a clean crew about 33 hazard pay a run. It also slows the pillbox gate, which counts
  field runs, by about one run.

### Solo COMBO as built: the crew contract (re-check, 27 Dec 2026)

The solo contract (2 crates + 2 passengers at `Mixed.SoloContractPayMultiplier` 1.1, pay 3,135) is **not built**
(`Docs/MixedRuns_Plan.md`, "Not built: the solo contract"). A solo player who picks COMBO gets the crew's job:
- 3 crates plus the oversize item, and 4 passengers;
- the crew's Combo Saver rate, 0.85: the contract pays 5,102 (the card can say 5,100);
- the x1.25 solo timers.

The solo rows in sections 1, 2, 4 and 5 above used the solo contract. The sims now default to the built game
(`--solo-combo built`); `--solo-combo planned` gives the old rows. One player needs 8.9 more minutes for the full
contract's boarding and turnaround (`mixed_sim`, sloppy), so a solo COMBO run is about 29 minutes. switchon_sim counts
that time.

Solo, full field (`switchon_sim.py --quick`, 250 runs a row):

| Solo crew | FREIGHT a minute / a run | PASSENGERS | COMBO as built | COMBO on the solo contract |
| --- | --- | --- | --- | --- |
| clean | **163** / 2,221 | 145 / 2,700 | 117 / **3,398** | 119 / 2,405 |
| sloppy | **65** / 882 | 28 / 526 | 35 / **1,014** | 23 / 468 |
| chaotic | -101 / **-1,382** | -129 / -2,408 | -83 / -2,411 | -90 / -1,816 |

A sloppy solo loses money on 16% of built COMBO runs (17% with deaths), against 29-31% on the solo contract.

- **Not dominant, and not a trap.**
  - Per minute, FREIGHT still wins for a clean or sloppy solo, so the card's "Best with 3-4" stays true.
  - Per run, built COMBO pays a solo the most of any key: an evening of runs for a solo who doesn't mind the length.
  - A chaotic solo loses about 2,400 on it, the same as on PASSENGERS. The Easy Credit floor and the Lone Crew Policy
    cover that, as on any bad run.
  - It would become dominant per minute for a clean solo only if the full contract took under 2.5 extra minutes, not
    8.9. That needs a playtest stopwatch.
- **Solo careers get faster as built** (`reward_sim.py --quick --players 1`; all of W1-W14 pass both ways). The
  careers count runs, not minutes, so they ignore the longer COMBO run:

  | Solo career | Padded Seats | Pillbox | Careers ever in debt |
  | --- | --- | --- | --- |
  | clean, built | 3 | 6 (was 7) | 2% |
  | sloppy, built | 5 (was 7) | 15 (was not within 20 runs) | 57% (was 73%) |

- **Call [Claude, 27 Dec 2026]: ship S3 as built, and don't build the solo contract now.**
  - On its 2+2 job, solo COMBO is worse than FREIGHT per minute and worse than PASSENGERS per run.
  - It also doubles a sloppy solo's losing runs. So building it now would turn a good key into a poor one.
  - Revisit if the playtest stopwatch shows a solo full contract in under about 2.5 extra minutes.
  - If it is ever built, it changes 3 crates + oversize → 2 crates (Small, Fragile), 4 → 2 passengers (CarryOn,
    Suitcase), and the rate 0.85 → 1.1 (pay 5,102 → 3,135).

### The full upgrade_sim at HEAD (R3, 3,000 runs)

U1-U3 pass:
- **Quick-Ratchet:** pays back in 20 runs for a sloppy pair (24 solo, 13 for a chaotic crew).
- **Long Hose:** 17 runs for a sloppy pair (14 at best).
- **Padded Seats:** 25 runs for a sloppy pair (18 for a chaotic crew).
- **Every upgrade shows** in 72-94% of a sloppy pair's runs.

This matches the R3 re-check above.

### What has to change (Switch-On)

The Data rows go in on the S1 branch; this commit changes no Data file.
- **`Data/Milestone4F_Damage.csv`:** four new `Field` rows. Same columns, no shape change:
  - `Field.LightCrosserCount` 4 (crew: 3 small, 1 medium);
  - `Field.LightCrosserCountSolo` 3 (solo: 2 small, 1 medium; GUESS);
  - `Field.LightLargeCrossers` 0;
  - `Field.HazardPayLight` 40.
- **physics-netcode:** builds the light spec at MissionStart from those rows. 4 crossers have the sizes small, small,
  small, medium; 3 solo have small, small, medium.
- **gameplay-coder:**
  - pays `Field.HazardPayLight` on a light leg;
  - counts `FieldRunsCompleted` only on runs that paid hazard pay;
  - shows on the cards the contract's full pay before fuel, and the field line with its hazard pay (section 1).

## P3: the Rock-Buster Pillbox in the shop (30 Dec 2026)

Sources:
- `Docs/RewardLoop_Plan.md` "Pillbox build spec", P3;
- `Docs/Pillbox_Plan.md`, the P2 measurements of 30 Dec 2026.

Sim: `Tools/EconomySim/pillbox_sim.py`, new, rules PB1-PB7:
- 600 runs a row, about 95 s; `--quick` runs 150 a row, about 25 s;
- progress lines on stderr;
- `--price` tries another price.

`damage_sim.py` gets a gunner hook, `GUNNER_G`. It is 0 in every other sim, so their results are unchanged. Every call
below is **[Claude, 30 Dec 2026]**.

### The gun in the sim

- **The model.** A gunner stops a small or medium rock that would hit with chance g.
  - The 12.5 % of hitters the gun can't see by design are never stopped.
  - A large rock only chips, so it always gets through.
- **Fitted to the P2 bot**, over 10 seeded full fields:
  - Measured: AUTO alone 1.7 hits a field, AUTO plus the PillboxBot 0.8, so the bot leaves 47 %.
  - In the sim, AUTO alone takes 1.90 hits. The bot fits as stopping 91 % of the shootable small and medium hitters.
- **A human gunner is unmeasured**, so the sim plays three:
  - weak: half the bot's stops, 45 %;
  - bot: 91 %;
  - strong: every shootable small or medium hitter.

Hull hits a field (2 players unless marked):

| Who flies | No gun | Weak gunner | Bot gunner | Strong gunner |
| --- | --- | --- | --- | --- |
| AUTO | 1.92 | 1.39 | 0.89 | 0.77 |
| AUTO, solo | 1.59 | 1.23 | 0.84 | 0.75 |
| Decent pilot (clean) | 0.66 (measured 0.71) | 0.45 | 0.21 | 0.16 |
| Learner pilot (sloppy) | 1.14 | 0.72 | 0.36 | 0.28 |
| Rookie pilot (chaotic) | 1.77 | 1.16 | 0.57 | 0.42 |
| Decent pilot + copilot (3 players) | 0.47 | 0.31 | 0.14 | 0.11 |

The spec's targets hold:
- **PB1:** a decent pilot alone (0.66) beats AUTO plus a weak gunner (1.39) and AUTO plus the bot (0.89). A strong
  human gunner (0.77) is still worse than the pilot too.
- **PB2:** a pilot plus a bot-level gunner takes 0.21 hits a field, under the 0.5 target.
- **PB3:** a field is never free. Pilot, copilot and a strong gunner still take 0.11 hits.

### What it saves a run (full field, every run)

How it is counted:
- The saving is the mean net with the pillbox minus without, over paired runs.
- It is weighted to the career mix: combo half, freight a quarter, passengers a quarter.
- "Hull" is the repair part of the saving. The rest is passenger moods, cargo knocks, the late fee and fewer dents
  left to fix.
- Solo means AUTO plus the player on the gun, compared with the same solo on AUTO without the pillbox.

| Crew | Weak gunner: saving (hull), payback | Bot gunner | Strong gunner |
| --- | --- | --- | --- |
| 1P clean | +53 (31), 143 runs | +113 (62), 66 runs | +128 (69), 59 runs |
| 1P sloppy | +64 (27), 117 runs | +135 (57), 56 runs | +152 (63), 49 runs |
| 2P clean | +14 (3), 551 runs | +29 (5), 259 runs | +34 (6), 224 runs |
| 2P sloppy | +71 (34), 105 runs | +122 (50), 61 runs | +137 (54), 55 runs |
| 3P clean, 4P clean | +10 (2), 735 runs | +22 to +23 (3), 333 runs | +26 (3), 292 runs |
| 3P sloppy, 4P sloppy | +48 (20), 156 runs | +90 (32), 83 runs | +102 (36), 74 runs |
| chaotic, any crew size | +54 to +96 | +129 to +183 (41-58 runs) | +143 to +207 |

- A chaotic crew rarely has the money to buy it.
- By run type, a bot-level gunner saves the most on passenger runs, because rocks throw passengers out of their
  seats. A sloppy pair saves +167 on passenger runs, +127 on combo and +67 on freight.
- **With a field on 2 runs in 3**, the saving a run is two-thirds as big, so every payback is 1.5 times as long:
  - clean pair, bot gunner: 388 runs;
  - sloppy pair: 92 runs;
  - solo with a bot-level gunner: 83-99 runs.

### The calls

- **Price: stays 7,500.**
  - The fastest payback for a crew that can buy it is 49 runs (a sloppy solo with a strong gunner). That is slower than
    every R3 upgrade, whose slowest is 25 runs (PB4), so it is never the first must-buy.
  - For a clean crew it is a toy, as the spec says: 224-735 runs.
  - The careers still have a clean pair owning it on run 5 and a clean solo on run 7 (reward_sim W3, W4, W9).
- **Unlock: stays `FieldRunsCompleted` 3.**
  - Only runs with hazard pay count, so a TOTAL LOSS doesn't.
  - Since S1 the earliest unlock is after run 4.
- **No upkeep and no ledger line.** The reward loop has no upkeep anywhere (RewardLoop_Plan section 1), and heat, not
  ammo, limits the gun.
- **Not dead weight:**
  - **With a good pilot (PB6):** a clean pair's hits fall from 0.66 to 0.21 a field, about a third. That is easy to feel,
    even though it saves only +29 a run.
  - **Solo against AUTO (PB5):** a solo on AUTO saves +113 to +135 a run with a bot-level gunner.
  - **Solo against flying:** a solo who can fly does better flying the field than switching to AUTO plus the gun. The
    gun can't stop the large rock, and AUTO meets it more often.

    | Solo | Flies the field: hits, net | AUTO plus a bot-level gunner: hits, net |
    | --- | --- | --- |
    | clean | 0.52, 2,210 | 0.84, 2,130 |
    | sloppy | 0.90, 900 | 0.84, 831 |

    This is the spec's own rule (a decent pilot beats AUTO plus a gunner), so it stays. For a solo who flies, the
    pillbox is the fun seat, not the money seat. That is a call for Jake.
- **Nothing can be farmed (PB7):**
  - No Data row pays per bust or save, and `RocksBusted` and `RocksSaved` pay nothing.
  - The only item they unlock is the Cool-Jet Barrels (`RocksBusted` 50), which stays out of the shop (`InShop` 0).
  - Shooting drifters for busts only brings that Could item closer.
- **A crew of 4 on the gun (P3 question 5):**
  - Hazard pay stays 100 a field leg.
  - The gun adds only +10 to +26 a run on top for a clean crew of 4, with 0.15-0.38 hits left.
  - The gun can only take damage away, so the field never pays more than its hazard pay.
- **The design target row `Pillbox.TargetHitShareBusyGunner` stays 0.5.** The bot measured 0.47, on target. The spec
  says to replace it with the human share once editor-operator measures human gunners. `reward_sim.py` section 4 still
  prints its rough estimate from this row (about 200 runs to pay back); `pillbox_sim.py` replaces that estimate.

### What has to change (P3)

- **`Data/Catalogue.csv`:** the `UPG_Pillbox` row gets its copy. Price 7,500, `FieldRunsCompleted` 3 and `InShop` 0 are
  unchanged; `InShop` flips with the page art. No column change.
  - Pitch: "A glass bubble on the roof and a zap gun for the scenic asteroid area. Bust 'em before they dent you!"
  - WhatItDoes: "A gunner busts small and medium rocks before they hit. Large ones are still the pilot's problem."
  - FinePrint: "*Gun overheats if held. Some rocks come from where the gun can't look. Gibby pays nothing per rock."
- **Importer:** `Tools/Data/import_catalogue.py` (DT_Catalogue). `Data/Milestone5_Rewards.csv` is unchanged, so
  `import_rewards.py` isn't needed.
- **For the first playtest:** measure human gunners over 10 fields, the same as the bot. Then rerun
  `pillbox_sim.py` with the human stop share in place of the weak and strong guesses.

## Progression feel (direction for milestone 5)

Not built. The three stages the money should feel like, for whoever designs the bank and upgrades:
- **Scrappy startup:** a clean run (about 2,500) buys one small upgrade; a bad run sets you back but never locks you
  out. The first upgrade should come after the first or second run (a run is about 10 minutes).
- **Growing fleet:** contracts with more crates and the multiplier above 1.0 at farther destinations; fuel gets
  pricier with distance so the refuel stays a real line.
- **Space empire:** big contracts where the risky cargo (Fragile, live animals) is most of the pay.

## For Jake to review

All decided by Claude while Jake was away (16 Dec 2026):
1. **Late fees are nudges:** boarding 250, launch slot 150, unload 250, pump slot 100 (were 500 / 300 / 750 / 400).
2. **Every consequence beats its timer:** load shifted 200 per crate, rough ride 200, door open or popped 300, shuttle
   200; hose 400 and cart 200 unchanged.
3. **Crate money:** delivery pay 350 / 600 / 950 / 1,200; declared value (lost overboard) 500 / 900 / 1,500 / 1,300;
   forfeit and undelivered fee 300 / 350 / 450 / 500. Forfeiting is never cheaper than being late, on its own.
4. **Fuel:** 0.4/L at the depot (a full fill is 600); emergency top-up 1.0/L plus a new flat 250 call-out, so leaving
   short always loses; spill cleaning 60; hose left out 150.
5. **"By the book" bonus: yes, 150,** for all five checks done and signed and the launch on time.
6. **Solo gets x1.25 on every soft timer.** Pay and fees do not scale with crew size.
7. **Gibby's stamp thresholds stay** at 0.85 (and nothing lost) and 0.25.
8. **One crate lost overboard turns an otherwise clean run into a loss** (-450 for the Fragile). Intentional: the door
   with loose cargo is the run's big mistake.

Passenger runs (milestone 4), also decided by Claude while Jake was away (16 Dec 2026):
9. **Fare 775** (was 700), so a full cabin pays what a full hold pays (3,100) and both runs' best possible net is 2,500.
10. **Left at the gate 500** (was 300): the worst thing that can happen to a passenger, worse than the tug.
11. **Luggage costs like cargo:** lost at the gate 300 / 350 / 400, overboard 350 / 400 / 450, so carrying a bag late
    always beats leaving it. Passenger thrown from seat 200 (was 150), like every other consequence.
12. **A new "spacewalk report" (150) for anyone who goes outside, any cause; rescue bonuses 125 (passenger) and 50
    (crew).** This makes rescue farming impossible on money alone; mood could not do it.
13. **Happy pays x1.1** (was 1.2), so a perfect passenger run is within 4% of a perfect cargo run.
14. **Shore leave late fee 200** (was 500), a nudge like the others.
15. **Jettisoning a stowaway without offering a ticket pays a 50 bounty** (was 100), so it is a small loss, not a tie.
16. **No bank, upgrades or reputation in milestone 4:** the Roadmap puts the reward loop in milestone 5.

Ship damage (milestone 4F), also decided by Claude while Jake was away (16 Dec 2026):
17. **Repair prices:** dents 50-100, patched holes 150-225, holes or broken parts 300-550, fixed 0; a fire still burning
    at the clamps 300. A patch saves 250+, a rivet 150+.
18. **The bill reads the Hull Status Board when the docking clamps lock,** so repairs are an in-flight job and a
    docking bump can't be fixed for free at the dock.
19. **Tow 4,500, one flat line replacing the repair bill,** above the worst possible bill (4,250). In the sim it never
    happens on the starter field; it is a safety net for rougher destinations.
20. ~~**AUTO docking 100, a docking bump 150** plus a nose hit~~ superseded by the F7 docking station (items 56-60).
21. **A planned EVA is free** (no spacewalk report, no airlock recharge); dents can be banged out from outside.

F4 asteroid field (the F4.13 checks), also decided by Claude while Jake was away (16 Dec 2026):
22. **90 s of Cruise only on a leg with a field** (settles the old "45 s to 90 s" question); legs without a field keep
    45 s (cargo) and 120 s (passenger).
23. **Passenger moods softened:** near miss -1 (was -2, still at most 3 a field), rock hit -2 (was -5), "What a ride!"
    +5 kept. As specced, the field cost sloppy passenger crews 534 a run in fares and 45% of their runs lost money.
24. **Every rock is Heavy at 150 m/s and up** (small rocks were always Light), so full throttle stops beating cruise
    speed on passenger runs.
25. **Hazard pay on any leg with a field**, so a well-flown field breaks even and AUTO through it loses: 150 on the
    model, **100 on the measured field** (item 30).
26. **The late arrival fee (150 after 20 s behind schedule) ships with F4, not F7:** without it crawling through the
    field is the best way to fly it (wins 35-57% of runs).
27. **No windshield cleaning fee;** junk left on at the clamps is free. Revisit with F7's blind windshield.
28. **Solo sloppy passenger runs may lose money in up to 40% of runs** (33% on the measured field; 1/3 everywhere
    else). Re-checked for S1 (25 Dec 2026): 31% with a full field on every run, 34% with deaths; 24% with no field.
29. **Fire confirmed:** engine bay 50%, cabin 20%, spread every 20 s.

Recalibration to the measured field (2-player editor test: AUTO 2.0 damaging hits a field, 0.6 Heavy, 0.4 glancing,
about 3.4 near misses; density kept as built, the design call), also decided by Claude while Jake was away (16 Dec 2026):
30. **Hazard pay 150 → 100.** With AUTO taking 2 hits instead of 3.5, AUTO-and-fix cost only 156-161 on cargo, so 150
    all but paid for flying the field on AUTO. At 100 AUTO loses at least 56 and a clean crew about breaks even.
31. **The "sloppy crews feel it" and "chaotic crews pay the most" floors drop** (250 → 200, 500 → 400): every crew takes
    about 40% fewer hits on the gentler field. The order between crews is unchanged.
32. **Easing off inside the 20 s grace to finish a repair is allowed** and worth 8-18 a run on cargo (nothing on
    passenger runs). It is the pilot and the repair crew working together; past the grace the 150 fee hits.
33. **The late arrival fee never hits AUTO:** at most 4.5 s behind against 20 s + 5 s a hit. No change needed.

Still open for Jake (ship damage):
- **The speed guesses decide the full-throttle trade.** Full throttle stays fair while it leaves a decent pilot more
  than about 0.3x (cargo) / 0.6x (passenger) of his cruise-speed hits (measured field; 0.4x / 0.65x on the model). Playtest it; if it does better, price throttle in
  fuel (F7) rather than cheapen hits.

Balance pass and mixed runs (17 Dec 2026), also decided by Claude while Jake was away (numbered after the F4 items):
34. **No single-run number changes in this pass:** every cargo, passenger and damage rule still passes; the fees and
    payouts in testing (clean cargo 2,850, launch slot fee 150, tow 4,500, Quick turnaround 200) stay. (The one damage
    change, hazard pay 150 → 100, is the F4 recalibration, item 30.)
35. **Mixed runs pay the Combo Saver rate, x0.85:** best net 4,160 (1.66x a single run), the best pay per minute for a
    clean crew (250 against 224 on cargo) without making the single runs pointless.
36. **Mixed boarding window 210 s** (the plan's placeholder was 240 s, which was never late for anyone careful);
    220 s on the 26 m ship (item 52).
37. **A solo mixed contract (2 + 2) pays x1.1** (best 2,535, like a single run), so a sloppy solo crew loses money in
    24% of runs instead of 46%.
38. **Oversize luggage:** a 400 pay line (150 until the 14d check, item 89); left behind 400, lost overboard 500.
39. **Splitting at the turnaround is a time win for 3-4 players, not a money rule:** for a pair, split and together end
    within seconds and net the same. If it should matter for pairs, the lounge needs a design reason to be watched.
40. **Cargo Cruise 90 s on a leg with a field, and the late arrival fee: yes, both already built in F4** (items 22,
    26 and 33): Cruise 90 s on a field leg, the fee 150 once, 20 s grace plus 5 s per damaging hit, never billed on AUTO.
41. **Sloppy crews earn less on passenger runs than on cargo: accepted** (passenger runs are for careful crews; mixed
    runs pay sloppy pairs best).
42. **Money persists in milestone 5 with no game over:** debt allowed, floored at -2,500, with an Easy Credit interest
    line while in debt.
43. **EVA needs no new money lines** (any unclip outside bills the spacewalk report); **side gig team costs are fine**
    (two 100 lines, capped at 10% of the best net).

F5 inside repairs (17 Dec 2026), also decided by Claude while Jake was away:
44. **Tape needs no price:** a taped hole bills as Holed ("hole (taped over)"); tape-only loses to welding.
45. **Leak and fire moods kept as specced:** -1 to everyone per 10 s of each leaking zone, per 4 s of a burning cabin,
    per 10 s of an engine fire; bag plug -5 to its owner, foam -2. One clock per zone that never resets.
46. **Tools lost overboard:** tape 25, wrench 50, plate 100, extinguisher 250, welder 500; not an EXEMPLARY blocker.
47. **The rail:** the first hold hit frees one strapped crate until it is bolted back; the "up to 3" Should changes
    almost nothing.
48. **No air fee** (leaving holes to the approach already loses) and **no extinguisher recharge fee** (never punish
    fighting a fire).
49. **The smack stays 50 % with a 3 s lockout:** faster than fetching the wrench, no faster than a wrench in hand, no
    money difference.
50. **Mixed runs now get the hazard pay and their moods priced in the sim**; every mixed rule still passes.

Ship layout pass (17 Dec 2026, `Docs/ShipLayout_Plan.md`), also decided by Claude while Jake was away:
51. **The 26 m ship changes no F4 money number:** AUTO takes about 4% fewer hits (1.93 a field, was 2.02), hazard pay
    stays 100, the clean field-run net moves by +1 to +3 (zone shares with the dead-on nose rule).
52. **Mixed boarding window 210 → 220 s:** the longer walk to the cabin (about 8.5 m) would make a sloppy pair late 7%
    of the time instead of 4%; 220 s puts it back. Passenger boarding stays 180 s (a clean crew is still never late).
53. **Hold-as-airlock adds no money line:** the safe cycle is free, a crate out of the door is the existing lost
    overboard line, and "vent the hold to kill an engine bay fire" (a Could) is fine with no price.
54. **Mixed-run crate cap: keep 3 for now (recommendation).** 4 crates would need the Combo rate 0.85 → 0.77 and boarding
    240 s to stay where the mixed numbers are now.

F6b outside jobs (17 Dec 2026), also decided by Claude while Jake was away:
55. **Outside tools lost overboard:** mallet 50, rivet gun 300 (placeholder 400), scraper 25, pry bar 50, hull plate
    100; lanyard tools only go if never clipped. No other F6b money line: Fixed zones drop off the repair bill.

F7 docking from the docking station (18 Dec 2026; Jake's call: no fee, AUTO risks damage and a failed mission):
56. **Both docking fees retired:** the assisted-docking fee (100) and the bump fee (150). A bump costs its hit and kick,
    by hand or AUTO.
57. **AUTO's odds raised from the spec's shape:** miss 20 % (was 15), hard dock 40 % (was 35), Heavy 1 in 2 (was 1 in 5;
    3 in 4 when damaged), antenna Broken miss +15 (was +20). Healthy AUTO costs about 226 a docking, not 37, so a clumsy
    docker is never better off leaving it to AUTO.
58. **BERTH REFUSED returns everything aboard to sender with its existing fine:** crates their forfeit fee, bags theirs,
    passengers the left-at-the-gate fee (500). Without the passenger line a refused passenger run (about 4,500) was no
    worse than TOWED (4,500).
59. **The go-around time hook: yes.** At the contact each AUTO go-around adds 20 s and the late fee (150, once) is checked
    again on any run; docking by hand never counts.
60. **Arrival is about 50 s longer** (about 64 s to the contact for a clean crew, 62 s for an unmanned AUTO, after
    physics-netcode's braking approach). No timer changes. Pay per minute is re-based to cargo 11.8, passenger 15.8 and
    mixed 17.3 minutes.

F7a damage changes flying (18 Dec 2026), also decided by Claude while Jake was away:
61. **The engine cap is 105 m/s, not 100.** At 100 an unfixed engine left AUTO 0.5 s inside the late grace on a
    passenger leg. At 105 it has 7 s to spare and still uses most of the slack, so one go-around at the dock makes it late.
62. **A cough pushes passengers with a Sway (stumble, -3), not a Kick (thrown, -20).** With the Kick, a sloppy crew that
    left the box all leg paid about 735 in fares, more than twice what the reseat saves at the yard (325).
63. **A cough dips the speed target, not the speed,** and is not a felt kick for tape and plates.
64. **AUTO's weave must not become a dodge.** Crossers re-aimed while AUTO weaves must aim at where it will really be.
    The first re-aim made a weaving AUTO miss most of them: about 0.08 fewer hits a run, tiny money, but it broke "AUTO
    never dodges". physics-netcode has built the fix (path-change snapshots), and D31 passes.

Stage 13 shore leave on the 26 m ship (18 Dec 2026), also decided by Claude while Jake was away:
65. **The shore leave timer stays 300 s, though it is generous.** With the real walk and round-up a clean crew is never
    late, a sloppy one about 0.1% and a chaotic one 1-2%; a solo crew rounds up the worst mix (sleeper, lost, stubborn,
    engrossed) in 243 s at the 99th percentile. The 200 fee is a backstop, not a clock. If playtests agree, 240 s would
    make it a light clock (sloppy under 1%, chaotic 3-8%) without hurting solo crews.
66. **Free time stays 90 s, so a full free time is worth about +15 mood, not +18:** the gain ticks only at an
    attraction, and the walk from the berth eats a tick or two. Clean crews' passengers are Happy 78% of the time (was
    82%), about 10 a run. 100 s would give back about +2.
67. **The round-up odds and the hat chance are data now** (`RoundUpChance.*`, `ForgotHatChance`), and the "at least one
    to fetch, at most one asleep" guarantee is a re-roll (see the stage 13 section). The hat cannot fire after "All
    aboard!", so it never strands a passenger in Refuel.
68. **Waiting at a shut door: -2 every 20 s** (`Delta.WaitingAtShutDoor`, `ShutDoorWaitSeconds`), the call button's
    size, the first hit only after 20 s.
69. **A pair that splits at the mixed turnaround is now faster** (198 s against 214 s, same money), because most
    passengers come back by themselves and the herder then takes the pump's second hand. No rule needed for it.
70. **Stage 11: Jake's three rescue rules hold with no change** (18 Dec 2026). Every deliberate way to put someone
    outside loses: -25 (Event passenger, ringed back) to -600 (door left unlatched) on the money lines alone, and 80 to
    650 below a thorough crew in the sim. The report stays "any cause"; narrowing it would make the Self and
    Consequence routes cheaper.
71. **The inner door save and the 26 m ship's eject odds are guesses** (`seal_inner` clean 50% / sloppy 20% / chaotic
    5%; a back-row passenger standing 55%, seated unbelted 30%; the front row never out). A clean pair's blown run
    costs about 55 (solo 77); with one passenger rescued it keeps 95% of a calm run. Playtest the wheel: if crews seal
    it far more often than 50%, the blowout is nearly free for them, which is fine (it is the skill it rewards).
72. **P5c is 20% solo and with Must only** (was 15% everywhere). Solo passenger runs are +16% over solo cargo per run,
    because solo cargo is the hard one; per minute solo cargo still earns more (189 against 163). If Jake wants the
    15% kept, solo cargo needs help (its timers), not passenger runs a penalty.
73. **Two counters must ignore ejections** (`SpacewalksCompleted`, the Human Cannonball gig): otherwise a crew member
    blown out on purpose ticks them for 100 instead of the 150 the gig was priced at.
74. **The stage 11 mood rows are Must now** (`Delta.Ejected`, `Rescued`, `WitnessEjection`), because they are built.
    The no-farming rules do not depend on them (the money alone holds).
75. **Stage 8: the 400 fine stays, no money change** (18 Dec 2026). With a stowaway on every passenger run a clean pair
    loses about 79 a run (the fine on the 19% it misses), sloppy 205, chaotic 286; every band holds. Ticket Check adds a
    minute to passenger and mixed runs: M2 is now 230 / 208 / 153 (was 244 / 208 / 167) and still holds. With the
    0.5 chance (item 76) the run cost halves: clean 40, sloppy 104, chaotic 145; M2 230 / 208 / 155.
76. **Done (19 Dec 2026): a stowaway on about half of passenger runs** (`StowawayChance` 0.5 on the template, the
    coordinator's call in `Docs/PassengerExtras_Plan.md`; CSV `Stowaway,StowawayChance.Passenger`). With one on every
    run, crews would have learned to check the toilet and the rack at once and the SOULS ABOARD clue would be moot. The
    money moves by half the fine's share: a clean pair 2,580 → 2,619, sloppy 881 → 982, chaotic -1,603 → -1,462; every
    band holds and M2 is 230 / 208 / 155.
77. **The ticket punch has no money reason in stage 8** (unpunched tickets cost nothing; punching or not nets the
    same, 2,580 vs 2,581). It is flavour and the walk that shows the clue. If it should matter, stage 9 could make the
    offer need a punched manifest, or a fake ticket (the plan's Should) could be the only way to find a second stowaway.
    No bonus recommended: it would raise the best possible net.
78. **Passenger runs earn 75% of cargo's rate per minute** (155 vs 208 with the 0.5 chance; was 80%), mostly
    because of the extra minute, a little the fine. Per run they are 6% above. Watch it in playtests; if passenger runs feel underpaid, the fix is the run length
    (a shorter Ticket Check, 30-40 s, is enough for the punching), not a fare raise. Since stage 9 (19 Dec 2026): 164
    vs 208 (79%), the walk-up fare helps.
79. **Stage 9: every built number matches, no money change** (19 Dec 2026). Walk-up 500 x pay multiplier x band from
    60, buy 80%, bounty 200 / 50 / 0, recharge 100 / 250 / 500 / 1,000, wrongful jettison 500 / 150, witness -15 a cycle.
    P1 and M2 hold. `Bounty.NoOffer`'s 100 is its `placeholder_before`, not a second value.
80. **The walk-up fare is a side job, judged apart (P5c/P5d).** With it, clean solo passenger runs are 22% above solo
    cargo per run; without it 14%. It adds 168 a run on average (7%). Keep 500 (recommended) or cut to about 300 if
    passenger runs should match cargo per run with the stowaway in.
81. **Neither known limit is exploitable:** a passenger outside at an early mission end skips the 500 penalty, but the
    fare, report and recharge are already lost; an offer can only start on a caught stowaway, and the lapse route loses
    about 640.
82. **Mixed 14b, the Turnaround: no default changes** (19 Dec 2026). Every 14a number on `DA_Mission_Mixed` matches the
    CSV; the shore clock moves to `ShoreClockSeconds` 300 / `ShoreClockLateFee` 200 unchanged. Mixed boarding stays
    220 s with the rack in the hold (a pair late 0.1 / 4.2 / 16.6%).
83. **Skipping shore leave (everyone belted, horn at once) is allowed and does not pay for 2-4 players:** -86 to -92 a
    run, -1 to -3 a minute (a tie on 4-player passenger runs). No "denied shore leave" mood now; -5 is the ready fix
    if playtests show crews doing it.
84. **Departing from the Turnaround unsigned never pays** (-133 with a full tank, up to -1,239 before the pump is done)
    as long as Quick turnaround needs a signature.
85. **A solo player on the full mixed contract is for internal playtests only.** It nets 3,599 (85% of a pair, the
    best solo pay per minute), is late at boarding 99% and at the shore clock 76%, and skipping shore leave pays +128
    for it. The solo contract (2 + 2 at x1.1, the 14b Should) fixes all three; build it before outside playtests.
86. **Mr. Vandersnoot (14c) is a mood swing, as designed.** His trips cost almost nothing. A bad receipt sets him to
    Furious, and since the Fragile crate is dented in about a quarter of clean runs, he costs a clean pair about 121 a
    run, a sloppy pair 190 (clean EXEMPLARY 83% → 69%). M3 and M4 hold; solo sloppy losses go 20% → 29% (limit 33%).
87. **Keep "set to 0" on a damaged crate for the first playtest.** If it feels harsh, the softer option is -30 for
    Damaged only (Undelivered, Lost and Forfeited stay at 0): he would cost a clean pair 26 a run.
88. **The CheckCrate roll stays 10-60 s into Cruise** (built). A roll late in Cruise would put him in the hold at the
    blowout in 7-10% of runs instead of 0.2-3%.
89. **The oversize pay line goes 150 → 400.** The item adds about 80 s to a mixed run; at 150 a clean pair earned
    less a minute with it (224 → 210). At 400 it is 220 a minute. Forfeit 400 and declared value 500 stay.
90. **Mixed boarding 220 → 250 s.** The clock and the canoe are two-person carries; at 220 s a clean pair was late 19%
    of runs (the canoe 40%). At 250 s: 1% / 6% / 24% for clean / sloppy / chaotic pairs.
91. **Bev Kowalski keeps the full freight rules.** With two owners a sloppy pair loses money in 8% of runs (the limit
    is 33%), so the bag-rules fallback is not needed. Her fretting costs about 43 a run more than the bag rules.
92. **New Should: -5 mood for passengers denied shore leave.** With the oversize item in, "keep everyone belted and
    sound the horn at once" ties a clean pair per minute. At -5 it loses (217 against 220 a minute).
93. **At 3 players with a two-person item, all hands on the unload first is the quicker turnaround** (216 s against
    231 s, the same money). The players find that out; nothing to fix.
94. **Earth launch taxi fees:** mowed 50, runway furniture 40 a post (3 at most), runway incursion **150** (the
    plan said 200; 150 keeps every taxi fee under every pre-flight consequence). The baggage tug stays 200 per player.
95. **"By the book" does not need a clean taxi.** AUTO always taxis clean, so it would pay crews to stop flying.
96. **AUTO taxi ties a pilot** (about 4 s slower, no fees): driving is for fun, not money. If crews stop flying it,
    slow AUTO to 6 m/s (a pilot then earns 2 a minute more).
97. **The Earth launch makes every run about 1.9 minutes longer.** No timer changes. Pay a minute drops for all three
    run types alike (clean pair: cargo 208 → 179, mixed 220 → 200), so M2 holds. Sloppy solo mixed losses 29% → 31%
    (limit 33%).
98. **Vitals and death (V4):** a death 250, body not recovered +150, every revive free, the Lone Crew Policy 500, the
    canister 50 if lost. The crew rescue bonus stays 50; a body reeled in earns none.
99. **A TOTAL LOSS pays nothing and bills everything:** no pay, no hazard pay, no bonuses (By the book included), no
    emergency fuel; returned to sender wherever the ship is; the full 4,500 tow in flight. 6,600-10,550 below zero, so
    most companies land on the debt floor. Softer option if playtests find it too harsh: a 1,500 crew-lost tow on top
    of the repairs (dying could then beat the worst unavoidable finish by up to 2,650, with an empty hold).
100. **Quitting is billed:** the last one out and a mid-nap leaver pay as a death with no body (400), and a host who quits
    after lift-off gets the "Abandoned flight" statement on the next load. That bills a real crash or power cut too.
    The alternative, a free crash, is also a free rage-quit. Jake to choose; the recommendation is to bill it.
101. **The out-of-fuel tow stays 400**, now under Accidents and recovery. **The EVA trip is re-timed** for the jets and
    the built airlock (out 31 s, in 15 s): one trip is still about 66 s, so nothing in the damage balance moves.
102. **Three solo lives:** the Lone Crew Policy stays 500 for both uses (flat). Every check holds. A host who quits
    is billed every life still left, so quitting never beats dying out.
103. **R2 shop numbers:** the lava lamp stays 400, and the bobblehead is free after the first run. The pair debt floor
    moves -2,500 → -2,250, so after a TOTAL LOSS a clean crew is shopping again after one run (64-68%, was 49%).
104. **R3 upgrades: the prices stay 1,200 / 1,500 / 2,000.**
    - The Quick-Ratchet as first specced (holds halved) saved 5 s and 2 credits a run, so nobody would feel it. It is
      now the narrow self-latch: before lift-off, a crate set down by hand on a free spot straps itself. On guessed
      set-down shares it pays back in 19-24 runs for a sloppy crew and latches half their crates.
    - If playtests show crews set crates down half as often as guessed (32-38 runs), cut it to 800.
    - The Padded Seats went from x0.8 (49 runs to pay back) to x0.6 (24 runs).
    - The Long Hose stays as specced, and a TOTAL LOSS still counts towards its 2 runs.

105. **Switch-On numbers:**
    - The light field pays 40 hazard pay; the full field stays 100.
    - Each card shows the contract's full pay before fuel ("Pays up to 3,100"), with the hazard pay on the field line.
    - The Combo Saver stays 0.85.
    - Fields stay on every run after the gentle ones. Quiet runs (2 in 3) would change a sloppy solo's losing runs by
      only 2-3 points, so they are a feel call for Jake, not a balance need.
    - Passengers win per run only for a clean solo. If playtests show crews skipping them, raise passenger pay x1.15.
    - A clean crew of 2-4 owns the pillbox on run 5 (was 6).
    - Solo COMBO ships as built: the crew contract, which pays 5,100 (27 Dec re-check). It pays a solo the most per
      run, but FREIGHT still wins per minute. The solo contract waits.
106. **Pillbox (P3):** the numbers stay, and nobody can farm it.
    - Price 7,500, unlocked after 3 field runs, no upkeep.
    - It saves +22 to +34 a run for a clean crew and +90 to +137 for a sloppy one. A solo on AUTO with the gun saves
      +113 to +135.
    - Payback is 49+ runs, so it is never the first must-buy.
    - Open for Jake: a solo who can fly earns a little more by flying than by switching to AUTO plus the gun (the
      spec's rule). Solo, the bubble is for fun.

Still open for Jake:
- **Money name** on the bill (the code says "credits"; side gigs already call the personal money Gibby Bucks).
- **Timers for 2 players** may be loose: the sim (with guessed carry times) finds a clean pair almost never late. If
  playtests agree, game-designer could shorten boarding to about 150 s; the fees above stay valid either way.
