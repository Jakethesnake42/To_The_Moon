# Economy

The business side of To the Moon: what Gopher Spacelines pays the crew, what it bills them, and why. Owned by
economy-designer.

**Status: milestone 3 numbers set; milestone 4 passenger numbers set (16 Dec 2026).** Covers one cargo run ("Depot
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

**`Milestone3_Economy.csv` columns (keep stable; add columns at the end only):**

| Column | Meaning |
| --- | --- |
| `system` | Mission, Boarding, Preflight, Cargo, Arrival, Refuel, Payout; milestone 4 adds PassengerRun, Bags, Mood, Shore, Rescue, Stowaway, Airlock |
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
- **Bad luck is bounded.** With the straps done and the door latched, no physics accident can lose a crate: the worst
  a careful crew can suffer is dents (half pay) and late stamps. Only skipped checks open the door to the big losses.
  In the sim a clean crew's worst 10% still nets 1,866 or more; a clean crew lost money in 5 of 20,000 runs, every
  one a run where it skipped both the straps and the door and lost crates out the door.
- **Milestone 5 recommendation:** when money persists, never let a run take the bank below zero by more than one
  contract's best net, and offer a "Gibby's Easy Credit" advance at a silly interest line on the next bill, rather than
  a game over. That is Jake's open question (debt or floor); this is a recommendation, not a decision.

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

Still open for Jake (passenger runs):
- **Sloppy crews still earn less on passenger runs than on cargo** (934 vs 1,310, with the blowout now on about half of
  the runs, confirmed 16 Dec 2026). Accept it (passenger runs are for careful crews), or give cargo runs events too?

Still open for Jake:
- **Money name** on the bill (the code says "credits").
- **Debt or a floor** when money persists in milestone 5 (recommendation above: a capped advance, never a game over).
- **Timers for 2 players** may be loose: the sim (with guessed carry times) finds a clean pair almost never late. If
  playtests agree, game-designer could shorten boarding to about 150 s; the fees above stay valid either way.
