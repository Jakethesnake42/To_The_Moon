# Economy

The business side of To the Moon: what Gopher Spacelines pays the crew, what it bills them, and why. Owned by
economy-designer.

**Status: milestone 3 numbers set (16 Dec 2026).** Covers one cargo run ("Depot Run 001" to Gibby's Orbital Depot).
Nothing persists between runs yet: milestone 4 adds the company bank, upgrades and reputation.

Jake was away and asked Claude to make the calls. Every number and rule in this doc is
**Decided by Claude while Jake was away (16 Dec 2026)** unless it says otherwise. The list is repeated under
"For Jake to review" at the end.

## Data files

| File | What it holds |
| --- | --- |
| `Data/Milestone3_Economy.csv` | Every milestone 3 money and timer tunable, one row each. The source the coders copy into code defaults and assets. |
| `Tools/EconomySim/run_sim.py` | Monte Carlo of the cargo run. Reads the CSV, prints net profit, Gibby's stamps, strategy comparisons and the design-rule checks. Exit code 1 if a rule fails. |

**`Milestone3_Economy.csv` columns (keep stable; add columns at the end only):**

| Column | Meaning |
| --- | --- |
| `system` | Mission, Boarding, Preflight, Cargo, Arrival, Refuel, Payout |
| `name` | The tunable. Per-crate rows are `Field.Type` (e.g. `DeliveryPay.Fragile`). The sim reads values by this name. |
| `value` | The number to use |
| `unit` | credits, s, L, L/s, credits/L, x (multiplier), % |
| `lives_in` | Where the number lives: code default (file and field) or asset path. "New:" = a field that does not exist yet |
| `placeholder_before` | The placeholder it replaces ("none" = new) |
| `status` | Built (code exists), Must (stage 5a) or Should (a Should item in its plan) |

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
| Shore leave timer / fee | 300 s / 500 | unchanged | Passenger runs, milestone 4. |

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
- **Nothing carries over in milestone 3.** A NET LOSS is a red number and a SEE ME stamp, then CONTINUE starts a fresh
  contract.
- **Bad luck is bounded.** With the straps done and the door latched, no physics accident can lose a crate: the worst
  a careful crew can suffer is dents (half pay) and late stamps. Only skipped checks open the door to the big losses.
  In the sim a clean crew's worst 10% still nets 1,866 or more; a clean crew lost money in 5 of 20,000 runs, every
  one a run where it skipped both the straps and the door and lost crates out the door.
- **Milestone 4 recommendation:** when money persists, never let a run take the bank below zero by more than one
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
beat. **For milestone 4** contracts should scale by **work** (more crates, a second Heavy, a longer berth for 3-4
players) and pay by the crates carried, not by a player-count multiplier.

## The sim

Run it from the repo root:

```
python Tools/EconomySim/run_sim.py                 # 2 players, 20,000 runs per row
python Tools/EconomySim/run_sim.py --players 1     # or 4
python Tools/EconomySim/run_sim.py --must-only     # without the Should bonuses and fees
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

## Progression feel (direction for milestone 4)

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

Still open for Jake:
- **Money name** on the bill (the code says "credits").
- **Debt or a floor** when money persists in milestone 4 (recommendation above: a capped advance, never a game over).
- **Timers for 2 players** may be loose: the sim (with guessed carry times) finds a clean pair almost never late. If
  playtests agree, game-designer could shorten boarding to about 150 s; the fees above stay valid either way.
