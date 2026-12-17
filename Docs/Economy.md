# Economy

The business side of To the Moon: what Gopher Spacelines pays the crew, what it bills them, and why. Owned by
economy-designer.

**Status: milestone 3 numbers set; milestone 4 passenger numbers set; milestone 4F ship damage numbers set (16 Dec
2026, see "Ship damage"); milestone 5 mixed-run numbers set and a balance pass over every run type (17 Dec 2026, see
"Balance pass and mixed runs").** Covers one cargo run ("Depot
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
| `Tools/EconomySim/passenger_sim.py` | Monte Carlo of the passenger run, the cargo run side by side for parity, the outcome ladder and an airlock chain search. Reads both CSVs. Exit code 1 if a rule fails. |
| `Data/Milestone4F_Damage.csv` | Milestone 4F (ship flight and damage, F3-F7): repair price per zone and state, hull points per zone and state, fire, tow fee, docking fees, late arrival. Same columns as the milestone 3 file. |
| `Tools/EconomySim/damage_sim.py` | Plays both base runs (the two sims above, same seeds), then layers one asteroid field, fires, inside and outside repairs, docking and the repair bill on top. Reads all three CSVs. Exit code 1 if a damage rule (`D` numbers) fails. |
| `Data/Milestone5_Mixed.csv` | Milestone 5 mixed-run numbers (`Docs/MixedRuns_Plan.md`, stage 14): the Combo Saver pay rate, the shared boarding and checks clocks, oversize luggage. Same columns as the milestone 3 file. Everything else on a mixed run uses the rows of the three files above. |
| `Tools/EconomySim/mixed_sim.py` | Plays the cargo and passenger sims with the same seeds and merges them into one mixed run (one boarding clock, one checklist, the turnaround, one refuel, one bill), with the damage layer on top. Reads all four CSVs. Exit code 1 if a mixed-run rule (`M` numbers) fails. |

**`Milestone3_Economy.csv` columns (keep stable; add columns at the end only):**

| Column | Meaning |
| --- | --- |
| `system` | Mission, Boarding, Preflight, Cargo, Arrival, Refuel, Payout; milestone 4 adds PassengerRun, Bags, Mood, Shore, Rescue, Stowaway, Airlock; milestone 4F adds Repair, Hull, Tow, Docking, Flight |
| `name` | The tunable. Per-crate rows are `Field.Type` (e.g. `DeliveryPay.Fragile`). The sim reads values by this name. |
| `value` | The number to use |
| `unit` | credits, s, L, L/s, credits/L, x (multiplier), % |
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

**Net profit = delivery pay + bonuses - fees.** It can go negative (NET LOSS in red).

**Gibby's stamp** compares the net with the best the contract could pay: best possible net = full delivery pay -
full-fill fuel bill = 3,100 - 600 = **2,500** (bonuses are not counted, so a perfect run scores above 1.0).
EXEMPLARY at 0.85 or more with no crate lost, forfeited or undelivered; ADEQUATE at 0.25 or more; SEE ME below that
or whenever the net is negative.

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
python Tools/EconomySim/damage_sim.py              # ship damage on both runs, 2 players, 10,000 runs per row (~4 min)
python Tools/EconomySim/damage_sim.py --cargo-cruise 45   # today's 45 s cargo Cruise (fails D6, D12, D12b; see "Ship damage")
python Tools/EconomySim/damage_sim.py --players 1 --runs 4000   # or 4; --field-chance 0.5 for a field on half the runs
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
| 12 | Recall early | up to +20 mood lost | unchanged | Costs about 150 a run in the sim (2,467 vs 2,619): allowed, slightly costly. |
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
   the blowout averages 2,539 against 2,639 and wins only 2.2% of runs (by luck elsewhere in the run).
3. **Crew bonus < passenger bonus, once per person, not farmable** (P3-P3c): 50 < 125; a crew member out on purpose is
   -100. Crew who wait by the door at the blowout average 2,609 against 2,639 for crew on the handles.
4. **Outcome order** (P4, P4b), money one passenger brings to the run: belted and Happy **853** > unbelted but Fine
   **775** > thrown from the seat **459** (typical, Uneasy; 653 even if the mood fully recovers, 32 if Furious) > towed
   **-350** / fetched **-400** > left at the gate **-500**.
5. **Parity with cargo** (P5-P5c): best possible net 2,500 on both; perfect run 2,960 vs 2,850 (+4%); clean crews
   average 2,641 vs 2,436 (+8%) with 2 players.
6. **Cargo-style fee rules** (P6-P10): thrown 200 > launch slot fee 150; every lost-luggage fee > boarding late fee 250;
   left at the gate > boarding late fee; overboard > gate per bag type; the tug fetch (400) > the shore leave fee (200),
   so waiting for a straggler always beats leaving them.
7. **Crews land where they should, and no shortcut is dominant** (P11-P16), see the results.

### Sim results (2 players, 20,000 runs, seed 1, Must and Should)

What it models, on top of the cargo sim's method (named dice, paired strategies): passengers released one every 10 s,
dawdlers, wrong seats and bags (boarding time); buckles forgotten, the launch and docking throws, re-buckling; the
120 s Cruise want by want (see "Stage 12: Cruise and wants" below); the stage 11 blowout on half the runs (`--blowout-chance`, default 0.5; standing or unbelted passengers pulled out, crew without a
handle pulled out, ring rescue or tug); loose bags out of the door; shore leave gain, early recall, late back, departing
without someone; the refuel; and on "Depot Shuttle 002" one stowaway (found or not, offer, buy, jettison). **Guesses**
(replace with playtest numbers): every time and odd at the top of the file, and the crew profiles (clean: 3% of buckles
forgotten, 5% of passengers on their feet at the blowout, 85% of wants served, 85% of ring throws succeed; sloppy: 20%,
25%, 55%, 60%; chaotic: 45%, 50%, 30%, 35%). Solo crews also rescue 20% less often, serve 15% fewer wants and are late
from shore leave 25% more often (one pair of hands).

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

Numbers for `Docs/ShipFlightDamage_Plan.md` section 3 (damage zones, hull, tow, repair bill) and the F7 docking fees, set
16 Dec 2026. Data: `Data/Milestone4F_Damage.csv`. Sim: `Tools/EconomySim/damage_sim.py`. Every number and rule here is
**Decided by Claude while Jake was away (16 Dec 2026)** unless it says otherwise; the plan's own rules it keeps: damage
never fails a mission, the tow at hull zero with a TOWED stamp, Patched billed less than Holed, Fixed free, the ship
starts every mission fixed.

**CSV names:** `RepairPrice.<Zone>.<State>` and `HullLoss.<Zone>.<State>`. Zones: `Nose`, `CabinPort`,
`CabinStarboard`, `CargoHold`, `EngineBay`, `ThrusterLeft`, `ThrusterRight`, `Antenna`. States: `Dented`, `Holed`
(`Broken` for the three parts), `Patched` (hull zones only), `Fixed`, `OnFire` (engine bay and both cabins). Intact and
Fixed are always 0.

### The business model of damage

- **Damage only costs money.** It never stops a run: every zone state is a line on the bill, the tow is a line, and the
  crew always reaches Payout.
- **The bill reads the Hull Status Board when the docking clamps lock** (after any docking bump), and shows at Payout
  under "Ship repairs", one line per damaged zone ("Cabin, port: patched hole 175"). Repairs after the clamps lock do not
  change it: "the yard has it now". See the decision below.
- **What a crew pays for:** zones left Dented, Patched or Holed/Broken; a fire still burning at the clamps (depot fire
  crew 300); the docking (AUTO docking 100, or a bump 150 plus the nose hit); the tow if the hull reached 0.
- **What it never pays for:** a zone fixed from outside (Fixed = 0), a fire put out, a planned EVA (no spacewalk report,
  no airlock recharge fee; see below), the time spent repairing.
- **Best possible net is unchanged (2,500 on both runs):** a run with no damage is the best run.

**Example bills** (net shown on a clean Must-only run that would net 2,500):

| Run | Ship lines | Bill | Net |
| --- | --- | --- | --- |
| Clean: one rock dents the nose, banged out on the EVA, docked by hand | none | 0 | 2,500 |
| Clean but short of time: that nose dent left | Nose dented 100 | 100 | 2,400 |
| Sloppy: cabin holed and patched, a bent thruster, a dented dish, AUTO docking | 175 + 75 + 50 + 100 | 400 | 2,100 |
| AUTO through the field, nobody repairs: nose holed, cabin dented, dish dented, AUTO docking | 500 + 75 + 50 + 100 | 725 | 1,775 |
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

**Fire (proposals for game-designer to confirm; physics and timing are theirs):** a hit that leaves the engine bay
Holed starts a fire half the time (`FireChance.EngineBay` 0.5), a cabin 20% of the time (`FireChance.Cabin` 0.2).
Every 20 s a fire burns (`FireSpreadSeconds`), it hits one neighbouring zone once (engine bay: cargo hold or a thruster;
a cabin: nose, cargo hold or the other cabin). That is the only way the hull can run away, so it is the one job that
cannot wait.

**Tow, docking, late arrival:**

| Number | Value | Why |
| --- | --- | --- |
| Tow fee (hull reached 0 before the clamps) | **4,500**, one flat line that **replaces** every zone and fire line | Above the largest possible repair bill (every zone at its worst plus three fires = 4,250, D4), so letting the hull hit 0 is always worse than any state you could dock in. One line ("Recovery tug: tow and yard repairs") reads better than 8 lines plus a tow. Deliveries and fares are still paid (the run never fails); TOWED blocks EXEMPLARY. |
| Assisted docking fee (AUTO docks the ship) | **100** | Small, like a late fee: worth learning to dock by hand (a clean crew bumps 10% of the time, expected cost about 25), not worth panicking over. |
| Docking bump fee (manual, too fast) | **150** per bump, plus a hit on the nose and the kick to everything loose | Above the AUTO fee whatever state the nose is in (D5), so ramming the dock never beats paying for AUTO, even with a nose already holed (where the hit itself adds nothing). |
| Late arrival fee (Should, F7 proposal) | **150** once, when Cruise ends more than **20 s** behind the AUTO schedule | Without it a crew can crawl at 40 m/s and buy minutes of free repair time. As a nudge (like the launch slot fee), crawling to finish a repair is allowed ("doing the job late beats skipping it") but not free. game-designer to confirm; nothing reads `IsOnSchedule()` for money yet. |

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
4. **The cargo leg needs about 90 s of Cruise when it has an asteroid field** (today 45 s; game-designer's call). With
   45 s there are about 30 s between the field and the clamps: enough to patch, never enough for an EVA (suit and
   airlock alone are 45 s), so outside repair is worthless on cargo, a clean crew's EXEMPLARY share falls 14 points
   (77% to 63%), and crawling to buy time beats doing it right in 21% of runs. With 90 s every rule passes. The
   passenger run's 120 s is enough as it is. The sim's default is 90; `--cargo-cruise 45` shows today's build.
5. **Damage prices do not scale with crew size** (like every other fee). Crew size changes how many rocks hit (a
   spotter) and how fast the crew repairs.

### Hits per run (F4 guesses, replace with playtest numbers)

The sim's asteroid field: one per run, 10 s into Cruise, 20 s long, **8 rocks whose path crosses the lane centre**
(others drift past whatever you do). Per crossing rock: **AUTO hits 50% of the time** (it never dodges; half pass a few
metres off); **a decent pilot 15%**, 10.5% with a spotter at a porthole (3+ players); a sloppy pilot 25%, a chaotic one
40%. Flying a damaged ship is harder: x1.3 with the nose holed (blind), x1.4 with the antenna broken (no radar), x1.15
per broken thruster. Zones hit: nose 24%, antenna 16%, each cabin 12%, each thruster 10%, cargo hold 10%, engine bay 6%
(rocks come from ahead).

| Who | Field hits | All hits (with fire spread and bumps) |
| --- | --- | --- |
| AUTO through the field | 3.98 | 4.07 |
| Decent pilot (clean crew, 2 players) | 1.35 | 1.44 |
| Decent pilot + spotter (4 players) | 0.99 | 1.08 |
| Sloppy crew (flies the field 70% of the time) | 2.62 | 2.84 |
| Chaotic crew (flies it 50% of the time) | 3.64 | 4.07 |

Other guesses: patch 20 person-seconds (two people 10 s; solo magnetic mode 25% slower), extinguisher 8, EVA 25 s out
and 20 s back in plus 20 s per rivet, 15 per dent, 25 per thruster or dish; nobody goes outside during the field. Crew
profiles: clean repairs 97% of holes, fights every fire, goes outside 90% of the time; sloppy 65%, 85%, 45%; chaotic
35%, 60%, 15%; each with a reaction delay (5 / 15 / 30 s). Manual docking bump chance 10% / 30% / 55% (x1.5 blind, x1.3
with a broken thruster). **Money value of in-flight effects** (guesses): an unpatched cabin hole on a passenger run costs
about 12 per 10 s in fares (the air leak: about -1 mood per passenger per 10 s), a burning cabin 30 per 10 s; on a
passenger run every person-second spent repairing in Cruise is a want not served (1 credit each); an unpatched cargo
hold pops the tie-downs, so at the docking brake each intact crate has a 25% x 30% chance to be damaged (half pay);
a bump's kick costs 40 (cargo) or 30 (passenger). The stage 11 blowout is the cargo door, not a damage zone: it costs
the crew 20 s of repair time on the passenger runs that roll it.

### Rules the numbers keep (`damage_sim.py`, `D` numbers)

All pass with 1, 2 and 4 players (cargo Cruise 90 s):
- **D1-D3** price and hull order (Dented < Patched < Holed, Fixed 0, the worst ship = hull 0); **D2/D2b** a patch saves
  250+, a rivet 150+.
- **D4/D14** the tow fee (4,500) is above the largest possible bill (4,250); the largest untowed bill the sim saw was
  2,550.
- **D5/D13** a bump costs more than AUTO docking; ramming the dock every run averages about 190-205 less than paying
  for AUTO.
- **D6** clean crews pay little: mean damage 90 (cargo) and 107 (passenger), EXEMPLARY down 8.1 and 2.8 points (limit
  10). Solo the limit is 12: a solo clean cargo crew already sits close to the EXEMPLARY line (base 2,227 against
  2,125), so its mean bill of 117 takes it from 64% to 54% EXEMPLARY.
- **D7/D15** sloppy crews feel it (321 / 317 a run) but still profit on average and in at least two runs out of three.
- **D8** chaotic crews pay the most (577 / 595) and are almost never towed.
- **D9-D12** no ship strategy beats doing it right; damage on purpose never pays; flying the field beats AUTO; repairing
  pays (a crew that took four hits on AUTO gains 330 / 449 by repairing with 2 players; solo 195 / 312, limit 150 solo
  and 300 otherwise: one pair of hands cannot fix four hits before the clamps).

### Sim results (2 players, 10,000 runs, seed 1, field on every run, cargo Cruise 90 s)

"Base" is the net from the milestone 3 / 4 sims (same seeds); "damage" is the repair bill plus docking plus effects.

| Run | Crew | Base | Damage | Net | Loss (before → after) | EXEMPLARY (before → after) | SEE ME |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Cargo | Clean | 2,436 | 90 | 2,346 | 0% → 0% | 77% → 68% | 0.1% |
| Cargo | Sloppy | 1,310 | 321 | 989 | 7% → 13% | 14% → 7% | 28% |
| Cargo | Chaotic | -424 | 577 | -1,001 | 57% → 75% | 0% | 91% |
| Passenger | Clean | 2,641 | 107 | 2,535 | 0% → 0% | 86% → 84% | 0.3% |
| Passenger | Sloppy | 934 | 317 | 616 | 18% → 26% | 10% → 4% | 46% |
| Passenger | Chaotic | -1,631 | 595 | -2,225 | 88% → 94% | 0% | 99% |

Mean damage split: clean cargo = repairs 58, docking 28, effects 4; clean passenger = repairs 23, docking 28, effects 56
(mostly the service time spent repairing); sloppy = repairs about 200-250, docking 66, effects 10-50; chaotic = repairs
about 450, docking 95. 90th percentile damage: clean 290, sloppy 700, chaotic 1,000. Nobody was towed in these rows.

**The tow** needs a wreck. Stress test (chaotic crew, AUTO through the field, nobody repairs or fights fires): with this
field 0.02% of passenger runs and no cargo runs are towed (lowest hull 6); with a field twice as thick (16 crossing
rocks, about 9 hits) 0.1-0.3%; three times (24 rocks, about 14 hits) 1.7-2.3%. Towed runs net about -5,300 to -7,200 on a
chaotic base. That is the intent: a safety net and a spectacle for later, rougher destinations, never something a crew
meets on the starter run by bad luck.

**Crew size** (mean damage, net; prices identical for every crew size):

| Crew | Cargo 1 / 2 / 4 players | Passenger 1 / 2 / 4 players |
| --- | --- | --- |
| Clean | 115, 2,112 / 91, 2,343 / 72, 2,357 | 126, 2,394 / 108, 2,536 / 92, 2,537 |
| Sloppy | 359, 773 / 322, 987 / 276, 1,021 | 360, 385 / 318, 618 / 277, 600 |
| Chaotic | 600, -1,335 / 576, -968 / 506, -927 | 625, -2,395 / 593, -2,200 / 519, -2,266 |

Solo pays a little more (no spotter, the pilot is also the repair crew, solo patching is slower); 4 players pay a little
less (a spotter cuts hits by a quarter, more hands repair). The tightest row is **solo sloppy on a passenger run: 33% of
runs lose money (23% before damage), 46% ADEQUATE or better.** It passes (loss under a third, ADEQUATE+ over 40%, the
same floor as P12), but only just.

**Strategies** (a clean 2-player crew that always does one thing with the ship; gap = mean net against thorough):

| Strategy | Cargo gap | Beats thorough | Passenger gap | Beats thorough |
| --- | --- | --- | --- | --- |
| Thorough: fly the field, fix everything, dock by hand (2,346 / 2,535) | - | - | - | - |
| Let fires burn, repair the rest | -6 | 0% | -11 | 0% |
| Always let AUTO dock (pay the fee) | -58 | 8.8% | -60 | 8.8% |
| Fly, patch and fight fires, never go outside | -71 | 0.2% | -55 | 5.6% |
| Crawl to buy repair time when damaged (late arrival 150) | -76 | 5.5% | -113 | 0% |
| Fly the field, never repair anything | -98 | 0% | -88 | 5.5% |
| AUTO through the field, fix everything | -171 | 0.8% | -84 | 0.6% |
| Ram the dock every time | -263 | 0% | -249 | 0% |
| Fly into rocks on purpose, then fix everything | -414 | 0.1% | -221 | 0.1% |
| AUTO through the field, never repair | -501 | 0% | -533 | 0.2% |

Reading it: dodging is worth about 170 a run on cargo and 85 on passenger runs (where there is time to fix more);
repairing is worth about 330-450 a run to a crew that took four hits; going outside is worth 55-70 a run to a crew that
only took one or two; "let fires burn" is close only because fires are rare (engine bay hits are 6%), and when one
starts it is the most expensive single mistake on the ship (a 60 s engine fire is about 1,300 with its spread).

**What does not hold as written:**
- **Today's 45 s cargo Cruise** (decision 4): fails D6 (clean EXEMPLARY -14 points), D12 (repairing worth only 155 to an
  AUTO crew) and D12b (going outside is worth 0: there is never time).
- **The tow never happens on the starter field.** The rule is right (it is the safety net), but nobody will see the
  TOWED stamp in normal play until a destination has a much thicker field or more hazards.
- **Sloppy passenger runs fall further behind cargo** (616 vs 989 after damage; 934 vs 1,310 before). The gap is the
  same size as before; damage hits both runs about equally.

### What has to change in the game

**gameplay-coder (F3, new, nothing to change in built code):**
- A `FShipDamageTuning` (on the template or the damage component, your call) with every `Repair`, `Hull` and `Tow` row of
  `Data/Milestone4F_Damage.csv`: `RepairPrices[Zone][State]`, `HullLoss[Zone][State]` (incl. `OnFire`), `HullMax` 100,
  `TowFee` 4,500. Intact and Fixed are 0 and need no field. Parts have no Patched state.
- Payout: a new category **"Ship repairs"**, one line per zone not Intact or Fixed (state name and price), one
  "Depot fire crew" line (300) per zone still burning, the docking line (F7), and the late arrival line (F7, Should).
  **Freeze the zone states for the bill when the nav mode goes Docked** (after the docking bump is applied).
- Tow: when the hull reaches 0 before Docked (server), the run continues to Payout as towed: one line "Recovery tug: tow
  and yard repairs" 4,500 **instead of** every zone and fire line; the TOWED stamp; never EXEMPLARY. Deliveries and fares
  are paid as normal.
- Spacewalk report (stage 11, `SpacewalkReportFee`): bill it for the adrift/outside state only (blown out, jettisoned,
  tether cut or unclipped), never for a suited crew member who went out through a normal airlock cycle with the tether
  clipped. Airlock recharge fees: Express Disembarkation lever cycles only.
- Fire (F4/F5): `FireChance.EngineBay` 0.5, `FireChance.Cabin` 0.2, `FireSpreadSeconds` 20 (proposals; game-designer
  may change them, the sim reads the CSV).
- F7: `AssistedDockingFee` 100 when AUTO docks (nobody flew the approach), `DockingBumpFee` 150 per bump plus a hit on
  `Nose`. Should: `LateArrivalFee` 150 when Cruise ends more than `LateArrivalGraceSeconds` 20 behind the AUTO schedule.
- No column or shape change in the milestone 3 or 4 CSVs. The new CSV uses the same seven columns.

**game-designer:** confirm the fire proposals, add "bang out a dent" (about 15 s) to the F6 outside jobs, decide the
cargo Cruise length for a leg with a field (recommended 90 s), and confirm the late arrival fee.

**editor-operator:** nothing yet (no assets carry these numbers). If a `UMissionTemplate` asset is made, copy the CSV.

## Balance pass and mixed runs (17 Dec 2026)

A pass over every money number on every run type, and the numbers for mixed runs (`Docs/MixedRuns_Plan.md`, stage 14).
Every decision here is **Decided by Claude while Jake was away (17 Dec 2026)** unless it says otherwise.

### What was checked, and the result

- **All four sims pass every rule** (cargo `R`, passenger `P`, damage `D`, mixed `M`) with 1, 2 and 4 players. The
  cargo, passenger and damage sims print exactly what they printed on 16 Dec: the changes to them only add hooks for
  the mixed sim.
- **The built code matches the data files**, with two known gaps that are planned, not drift:
  `TTMMissionTemplateDefaults::ShoreLeaveLateFee` is still 500 (the CSV's 200 lands with stage 13), and
  `CruiseAutoAdvanceSeconds` is still 45 s (see decision 2 below).
- **No single-run number changes.** The numbers in testing (a clean cargo run nets 2,850 with both bonuses; the
  pre-flight late fee is 150; crate forfeits 300-500; repairs 50-550 a zone; the tow 4,500; Quick turnaround +200) do
  what the design rules ask. A chaotic crew losing money is intended (rule 10): see decision 4 for what that means once
  money persists.

**Every run type, 2 players, with the ship damage layer** (mean net; loss = share of runs that lose money):

| Crew | Cargo | Passenger | Mixed | Mixed per minute (cargo / passenger) |
| --- | --- | --- | --- | --- |
| Clean | 2,343 (0% loss, 68% EXEMPLARY) | 2,536 (0%, 84%) | 4,114 (0%, 82%) | 249 (213 / 169) |
| Sloppy | 987 (13%) | 618 (26%) | 1,765 (8%) | 107 (90 / 41) |
| Chaotic | -968 (75%) | -2,200 (94%) | -1,776 (85%) | -108 (-88 / -147) |

Per minute uses guessed run lengths (cargo 11 min, passenger 15, mixed 16.5); replace with playtest times.

### Mixed runs: the business model

A mixed contract carries **4 passengers and 3 crates** (the sim uses Small, Fragile and Heavy: one quick, one careful and
the Fragile as the fretting passenger's crate, one co-lift), as the plan says. It is one run with one bill:

- **Pay** = (delivery pay + fares) x the **Combo Saver rate 0.85** ("Gibby's Combo Saver: book freight and seats
  together, save 15%!"). A clean Fine run grosses 5,600 x 0.85 = 4,760.
- **Best possible net** = 4,760 - one full fill 600 = **4,160**, 1.66x a single run's 2,500 (the plan's target: about
  1.6x).
- **One boarding window (210 s), one checklist (six checks), one launch slot (90 s), one refuel, one fuel bill.** Each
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
| Mixed boarding window | **210 s** (plan placeholder 240) | Three crates and four bags with a pair: 240 s was never late for a clean crew and only 9% for a chaotic one, which is not "tight on purpose". At 210 s: clean 0%, sloppy 5%, chaotic 18%. 200 s also works (clean 1%, chaotic 24%). Solo x1.25 (262 s) is never the problem: on the 2 + 2 contract solo boarding is late 0-2%. |
| Mixed boarding late fee | **250** | The boarding fee, unchanged: one fee for the one window. |
| Mixed launch slot | **90 s / 150** | Unchanged: SEAT BELTS adds about 6 s of work; a clean pair is late 1% of the time. |
| Solo contract rate | **x1.1** | At x0.85 a solo 2 + 2 contract (best 1,822) left a sloppy solo crew losing money in 46% of runs; at x1.0, 34%. At x1.1 (best 2,535): sloppy solo 27%, clean solo 2,391, still well under a pair's 4,114 ("possible, never optimal"). |
| Oversize luggage fee (Should, 14d) | **150**, a pay line | The passenger pays it at the bag drop; paid when the item reaches the pick-up pallet, x0.5 Damaged, x0.8 Late (it is a crate in every rule). |
| Oversize forfeit / declared value | **400 / 500** | Left behind costs like the Trunk (400, above the boarding late fee); lost overboard 500, above the Trunk's 450 (it is the biggest bag). |

### Mixed runs: sim results (2 players, 10,000 runs, damage on)

| Crew | Mean | p10 | p90 | Loss | EXEMPLARY | ADEQUATE | SEE ME |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Clean | 4,114 | 3,435 | 4,675 | 0% | 82% | 18% | 0% |
| Sloppy | 1,765 | 209 | 3,162 | 8% | 4% | 71% | 25% |
| Chaotic | -1,776 | -4,025 | 370 | 85% | 0% | 4% | 96% |

Crew size (mean net): clean 2,391 / 4,112 / 4,116 (1 / 2 / 4 players); sloppy 550 / 1,765 / 1,763; chaotic -1,890 /
-1,725 / -1,739. Late on the shared clocks, clean pair: boarding 0%, checks 1%, shore leave 5%.

Strategies (a clean pair that always takes one shortcut): every one loses to doing every job. The closest is "throw
every crate and bag" (3,675 against 4,112; beats it in 0.1% of runs); leaving the Heavy (2,506) or the last passenger
(2,930) to beat the clocks never pays, and doing both (1,324) is the worst of the plain shortcuts. Skipping every check
(490, 32% loss) is the mixed run's big mistake, as on the single runs.

**Rules (`M` numbers):** M1 best net at least 1.5x a single run; M2 the best pay per minute of the three for a clean
crew; M3 clean crews mostly EXEMPLARY; M4 sloppy crews profit, loss in under a third of runs (solo included); M5-M6
chaotic crews lose more on a mixed run than on cargo; M7 the shared clocks are tight but fair; M8-M10 no shortcut pays;
M11 pay does not scale with crew size; M12 solo is possible, never optimal; M13 splitting gives 3-4 players the
shortest turnaround at no money cost. All pass with 1, 2 and 4 players.

### The split at the turnaround (the plan's money target 3)

The plan asks that a 2-player crew that splits at the turnaround nets more than one that sticks together. **Money
cannot make that true, and should not try:**
- The plan's own 2-player split is "both unload first, then one rounds up while the other refuels". Together is "both
  unload, both round up, both refuel". They end within a few seconds of each other (226 s against 220 s in the sim) and
  net the same (4,112 against 4,129): one refueller alone is on the clip at half flow, which eats the time the split
  saves, and no clock runs out either way.
- Tightening a clock does not help: whatever forces the pair to hurry hurts both plans alike.
- **With 3-4 players splitting does win, in time:** 150 s against 186 s with 4 players (two unload, one rounds up, one
  refuels), at the same money. In milestone 5 time is money (more runs per session).
- **For game-designer** (a design lever, not a number): if the split should matter for pairs too, give the lounge a
  reason to be watched after the horn, for example a passenger left unwatched for 30 s wanders to the far attraction
  (a fetch risk). The 3-player split in the plan ("one minds the lounge and later the pump") is slower than letting the
  two unloaders refuel together at full flow (266 s against 192 s): suggest the pair takes the pump.

### Other decisions in this pass

1. **EVA (`Docs/EVA_Plan.md`) needs no new money lines: confirmed.** A planned EVA stays free; any unclip outside
   counts as adrift and bills the spacewalk report (150) every time. That is the 16 Dec rule ("adrift: blown out,
   jettisoned, a cut or unclipped tether"), and it keeps the Human Cannonball dare honest.
2. **Cargo Cruise 90 s on a leg with an asteroid field, and the late arrival fee (150, 20 s grace): both decided yes**
   (the two "still open" ship damage items of 16 Dec; the MixedRuns plan already treats the 90 s rule as accepted).
   gameplay-coder: `CruiseAutoAdvanceSeconds` 45 → 90 when the template has a field; F7: bill `LateArrivalFee`.
3. **Sloppy crews earning less on passenger runs than on cargo: accepted.** Passenger runs are the careful crew's
   contract, cargo the forgiving one, and mixed the one that pays best for crews who can do both. A sloppy pair earns
   618 on a passenger run, 987 on cargo and 1,765 on a mixed run, and loses money in about a quarter of passenger runs
   (a third solo). Giving cargo runs their own events (Roadmap: "survive two events") would narrow it; nothing to change in
   the numbers.
4. **When money persists (milestone 5), no game over: Gibby's Easy Credit.** A chaotic crew loses 900-2,200 a run on
   average, which is fine for one results screen and a dead end for a bank. The bank can go below zero and the crew
   can always take a contract. While in debt each statement adds an "Easy Credit interest" line (10% of the debt, at
   least 50) and the shop is closed. The debt is floored at -2,500 (one contract's best net): Gibby writes off the rest
   ("Gibby forgives. Gibby never forgets."), so a bad streak never digs a hole one clean run can't climb out of. This
   answers Jake's open question (debt or floor): both.
5. **Pay per minute is the milestone 5 yardstick.** With the guessed run lengths a clean pair earns 213 a minute on
   cargo, 169 on passenger runs and 249 on mixed runs. When playtests time the runs, price the passenger contracts on
   the board so a clean crew earns about what cargo pays per minute (today that would be `ContractPayMultiplier` about
   1.2 on passenger contracts), so all three contracts are worth taking.
6. **Side gigs (`Docs/SideGigs_Plan.md`): checked against the run economy only.** Gibby Bucks are a separate personal
   currency, so the gig rewards (100-200 GB), fines (50 / 25) and the owned-cosmetic refund (100 GB) cannot move team
   money. The team-side costs are what matter: the two fixed lines ("Fuel: unexplained burn" 100, "Depot: missing
   property" 100) sit at the size of the pump slot fee, a nuisance, and the team cost cap (10% of the contract's best
   net: 250 on a single run, 416 on a mixed run) keeps a gig from costing more than one or two late fees. Keep both.
   Gibby Bucks prices for cosmetics come with the reward loop.

### What has to change in the game

**gameplay-coder (stage 14b, the mixed template):** `ContractPayMultiplier` 0.85 on the mixed template (x1.1 when the
contract is the solo one), Boarding 210 s / 250, Pre-flight Checks 90 s / 150, CargoUnload 240 s / 250 as the
turnaround with shore leave 300 s / 200 in parallel, Refuel 120 s / 100 after it. Payout: one statement, best possible
net = (full delivery pay + full Fine fares) x the multiplier - the full fill; EXEMPLARY blocked by anything lost, left,
towed or fetched on either side. **Stage 14d:** `DA_CrateType_Oversize*` with DeliveryPay 150, ForfeitFee 400,
DeclaredValue 500, `bIsLuggage` off (it is unloaded and paid like a crate).

**Already planned elsewhere:** stage 13 `ShoreLeaveLateFee` 500 → 200; Cruise 90 s on a leg with a field; F7 late
arrival fee.

**game-designer:** `Docs/MixedRuns_Plan.md` placeholders now have numbers (boarding 210 s, Combo Saver 0.85, solo x1.1,
oversize 150 / 400 / 500); money target 3 (the split) is answered above with a design lever.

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
20. **AUTO docking 100, a docking bump 150** plus a nose hit, so learning to dock pays and ramming never does.
21. **A planned EVA is free** (no spacewalk report, no airlock recharge); dents can be banged out from outside.

Balance pass and mixed runs (17 Dec 2026), also decided by Claude while Jake was away:
22. **No single-run number changes:** every cargo, passenger and damage rule still passes; the fees and payouts in
    testing (clean cargo 2,850, launch slot fee 150, tow 4,500, Quick turnaround 200) stay.
23. **Mixed runs pay the Combo Saver rate, x0.85:** best net 4,160 (1.66x a single run), the best pay per minute for a
    clean crew (249 against 213 on cargo) without making the single runs pointless.
24. **Mixed boarding window 210 s** (the plan's placeholder was 240 s, which was never late for anyone careful).
25. **A solo mixed contract (2 + 2) pays x1.1** (best 2,535, like a single run), so a sloppy solo crew loses money in
    27% of runs instead of 46%.
26. **Oversize luggage:** a 150 pay line; left behind 400, lost overboard 500.
27. **Splitting at the turnaround is a time win for 3-4 players, not a money rule:** for a pair, split and together end
    within seconds and net the same. If it should matter for pairs, the lounge needs a design reason to be watched.
28. **Cargo Cruise 90 s on a leg with a field, and the late arrival fee 150 (20 s grace): yes.**
29. **Sloppy crews earn less on passenger runs than on cargo: accepted** (passenger runs are for careful crews; mixed
    runs pay sloppy pairs best).
30. **Money persists in milestone 5 with no game over:** debt allowed, floored at -2,500, with an Easy Credit interest
    line while in debt.
31. **EVA needs no new money lines** (any unclip outside bills the spacewalk report); **side gig team costs are fine**
    (two 100 lines, capped at 10% of the best net).

Still open for Jake:
- **Money name** on the bill (the code says "credits"; side gigs already call the personal money Gibby Bucks).
- **Timers for 2 players** may be loose: the sim (with guessed carry times) finds a clean pair almost never late. If
  playtests agree, game-designer could shorten boarding to about 150 s; the fees above stay valid either way.
