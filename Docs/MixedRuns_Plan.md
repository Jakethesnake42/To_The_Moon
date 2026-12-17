# Mixed Runs Plan (milestone 5, stage 14: cargo and passengers on one flight)

**Status (17 Dec 2026): spec only, nothing built.** Owner: game-designer. Build spec for stage 14 of
`Docs/MissionFlow_Plan.md` ("Mixed run template"). Money numbers belong to economy-designer (`Docs/Economy.md`); the
targets below say what the numbers must feel like, not the numbers. Every design call is marked **[Claude, 17 Dec
2026]**, made while Jake was away; change any.

Read with: `Docs/Vision.md` (Mission types: "both at once, usually the best-paying and the most chaotic (a passenger's
oversized luggage, a VIP travelling with their freight)"), `Docs/MissionFlow_Plan.md` (the mission at a glance, 8a and
8b), `Docs/CargoBoarding_Plan.md`, `Docs/ArrivalUnload_Plan.md`, `Docs/PassengerRuns_Plan.md` (stages 7, 12, 13),
`Docs/RefuelPayout_Plan.md`, `Docs/EVA_Plan.md` (the airlock room).

## Goal and player fantasy

"Gibby sold the same flight twice." A mixed run is a passenger run with a full hold behind a cargo net: the crew boards
tourists and straps crates in the same window, flies with both, and at the depot has to **split up**: some unload under
the dock clock while the others watch the passengers in the lounge and round them up. Nobody can do both halves, so
the crew has to decide who goes where and trust each other.

The two halves also leak into each other, which is the point:
- **A passenger travels with their freight.** They fret about their crate, get up to check on it, and arrive Furious if
  it arrives Damaged.
- **One passenger's luggage is cargo.** An oversized item (a tuba case, a grandfather clock, a canoe) goes in the hold
  and is strapped like a crate.
- **Loose crates threaten passengers.** A crate that breaks loose in a hard bank slams into the cargo net behind the
  back row; a heavy one can bulge it far enough to bump a seat.

## What a mixed run is

| # | Phase | Mixed run |
| --- | --- | --- |
| 1 | Boarding | Crates from the dock **and** passengers from the gate, one window. Longer window (see Timers) |
| 2 | Pre-flight checks | The union of both checklists (see Checks) |
| 3 | Launch | As both |
| 4 | Boarding-pass check | Passengers' tickets; crate inspection for stowaways is a Should (as cargo runs) |
| 5 | Cruise | Services and moods, plus loose cargo; the cargo leg length rule applies (about 90 s with a field) |
| 6 | In-flight events | As both; the field, the blowout (passenger) and a skipped-check consequence can all happen |
| 7 | Arrival | Docking at Gibby's Orbital Depot (existing) |
| 8 | **Turnaround** (the CargoUnload phase, with shore leave running in parallel) | Cargo unload **and** shore leave at the same time, each with its own clock; the pump is open |
| 9 | Refuel | Whatever is left of the refuel after the turnaround |
| 10 | Payout | Both statements on one results screen |

**The turnaround [Claude, 17 Dec 2026]:** MissionFlow lists 8a and 8b as two phases. On a mixed run they run **at the
same time** in one new phase, `Turnaround`, because running them one after the other would make the crew stand
around (passengers can't go ashore until the unload ends, or the crates wait for the round-up), and the split is the
fun. The phase:
- starts when docking ends (as Cargo Unload and Shore Leave start today);
- starts both clocks at once: the **dock clock** (unload slot, the existing 240 s) and the **shore leave** timer
  (existing 300 s, with 90 s free time and the horn, stage 13);
- opens the pump at once (stage 13's rule: the pump opens when shore leave starts);
- ends, and the director moves to Refuel by itself, when **every crate is signed for** (or forfeited by signing early,
  existing) **and** every passenger is aboard after the horn. Either clock can run out first: each charges its own
  existing soft fee and carries on;
- the launch key's depart rule learns Turnaround: departing early closes both halves (crates left aboard are
  undelivered, passengers ashore go home by tug), exactly as today's rules for each half.

**For gameplay-coder (recommended route) [Claude, 17 Dec 2026]:** don't add a new enum value. The Mixed template runs
**`CargoUnload` as its turnaround phase** (the dock clock is its timer) and drops `ShoreLeave` from its phase list; on
entering CargoUnload on a Mixed run, the shore leave sub-system (free time, horn, round-up, its own 300 s soft timer and
fee, the pump opening) starts in parallel. The phase ends when both halves are done. "Turnaround" is only the name on
the board and HUD. Reason: the code keys on the `CargoUnload` and `ShoreLeave` literals in many places (found in
review: `ShipNavComponent.cpp`, `LaunchSequenceComponent.cpp`, `ArrivalSequenceComponent.cpp`, `ShipDamageComponent.cpp`,
`PayoutComponent.cpp`, `CargoDeliveryComponent.cpp`, which closes the receipt on any other phase, and
`DeliverySignButton.cpp`), and the director holds one current phase. The shore leave code's checks for
`ShoreLeave` must also accept "CargoUnload on a Mixed run"; audit those sites.

## The ship: one level again

Cargo runs live in `Lvl_CargoRun` and passenger runs in `Lvl_PassengerRun` (a copy, PassengerRuns_Plan "Test
level"). **Mixed runs merge them into one ship level, `/Game/Maps/Lvl_Shuttle`** **[Claude, 17 Dec 2026]**, which
becomes the main level for all three run types from then on (cargo and passenger templates simply leave half the ship
empty). The two test levels stay as regression levels until it settles. editor-operator builds it with the `save_map`
route in `Docs/Gotchas.md`, copying the outliner folders ("Cabin", "Gate", "Lounge", "Airlock", the hold).

(17 Dec 2026, ship layout pass: both test levels get the same shell, cockpit, cabin and hold, with a pressure bulkhead
and the airlock's inner door between cabin and hold. That bulkhead replaces the cargo net below. `Docs/ShipLayout_Plan.md`.)

**Layout (4 m wide hold, front to back):**
1. Flight deck (existing).
2. **Cabin:** six seats in three rows of two, the aisle, the FASTEN SEAT BELTS sign, the LUGGAGE rack (existing in the
   passenger level).
3. **The cargo net:** a sagging orange net across the hold behind the back row, with a walk-through flap at the
   aisle. New. Crates can't cross it (it blocks every physics body, crates and tumbling passengers alike; walking
   pawns pass through the flap).
   A crate hitting it shakes it and makes the back row flinch (mood -2, the existing rough-ride path). A crate of 100 kg
   or more hitting it faster than 3 m/s PLACEHOLDER bulges it into the back row: anyone seated there is kicked
   (the existing passenger `Kick`). It never breaks. A stiffer net or a rigid bulkhead is a ship upgrade later.
4. **Hold:** tie-down points, the cart bay, the door, the airlock room (EVA_Plan).

**Capacity [Claude, 17 Dec 2026]:** a mixed contract carries **4 passengers and 3 crates** at most (crates in the
aft half only), against 4 crates on a cargo run and 4-6 passengers on a passenger run. More would not fit the 4 m hold
with the cabin in front.

## The mixed-run twists (what makes it more than both at once)

### 1. The passenger with freight (Must)

One passenger on the manifest owns one crate in the hold (`OwnedCrateId` on the passenger, shown on their boarding pass
and the crate's label: "PROPERTY OF MR. VANDERSNOOT. THIS SIDE UP. PLEASE."). Usually the Fragile.

- **They fret.** In Cruise, each time their crate is kicked, slides more than 30 cm or hits the net, they get a new want,
  **Check my crate** (a crate icon over their head; a new `EPassengerWant` value that takes priority over their current
  want, since a passenger shows one want at a time). If nobody answers it in 20 s PLACEHOLDER, they unbuckle and walk
  aft to look at it (through the net flap) and stand there worrying (-1 mood per 5 s) until a crew member leads them
  back and buckles them. Answering the want: hold Use on them 1 s near their seat ("It's fine. It's strapped.") clears it
  if the crate **is** strapped; if it isn't, they don't believe you and go anyway. It uses the existing hold-Use on a
  passenger, which answers whatever want they show. **[Claude, 17 Dec 2026]**
- **Where the link lives:** `OwnedCrateId` is stored on the passenger's manifest entry (`PassengerManifestComponent`);
  the crate's label and the delivery code read it from there.
- **Arrival:** their crate arriving Damaged makes them Furious at once (they watch the unload, it's their crate),
  whatever their mood was; so does their crate being forfeited, undelivered or lost overboard. Delivered intact, +10
  mood. Their crate's delivery is paid as cargo; their fare as a fare.
- **Why it's good:** it ties a cargo mistake to a passenger mood, and a passenger walking into the hold mid-flight
  is the kind of wandering the game is about.

### 2. Oversized luggage (Should)

One passenger checks an item too big for the luggage rack: a tuba case, a grandfather clock or a canoe (one per
contract, rolled at random) **[Claude, 17 Dec 2026]**. At the bag drop it is tagged OVERSIZE; it is a crate in every
rule (goes in the hold, needs a tie-down, has a condition, is unloaded at the depot to the passenger's "pick-up" pallet,
not a client pallet). It pays the overweight bag fee (MissionFlow economy hooks, numbers to economy-designer) and has
an odd shape (the canoe is 3 m long and only fits diagonally; the clock topples).

### 3. The split at the depot (Must)

Both clocks start together, so the crew has to split. The depot has the cargo dock with its pallets and foreman, and
the lounge through the archway (stage 13); both are reachable from the berth. Natural splits:
- **2 players:** both unload first (it's the hard clock), while passengers enjoy free time; then one refuels and the
  other rounds up after the horn. The free time (90 s) is roughly the time a pair needs for 3 crates.
- **3 players:** two unload, one minds the lounge and later the pump.
- **4 players:** two unload, one runs the round-up, one refuels.
- **1 player:** see Co-op.

A **Turnaround board** at the berth (the departure flip-board's twin) shows both halves on every machine: `CARGO 2/3
signed 1:42 | ABOARD 1/4 horn in 0:21 | FUEL 64%`. **[Claude, 17 Dec 2026]**

## Boarding and checks

- **Window:** one boarding window for both. 180 s on cargo or passenger runs; **240 s PLACEHOLDER on mixed runs**
  **[Claude, 17 Dec 2026]**: about a third more work, a little less than a third more time, so it is tight on purpose.
  The existing solo x1.25 applies on top. Late is the existing single boarding late fee.
- **Checks:** the union, capped at six buttons so the checklist stays readable: DOOR LATCH, CARGO STRAPS, CART CLAMP,
  GYRO, HOSE (cargo set) and SEAT BELTS (passenger set). Each keeps its own consequence. The OVERSIZE item counts for
  CARGO STRAPS. (If the checklist grows past six later, merge CART CLAMP into the hold set.)
- **The ready rule:** everything in the hold that is on the manifest, every passenger seated and belted (the existing
  rules for each half).

## Cruise and events

Nothing new, except the cargo net, the crate-owner's fretting, and that every existing event now has both kinds of
victim. The cargo leg rule applies (about 90 s of Cruise on a leg with an asteroid field; accepted 16 Dec 2026).
Mixed templates use the passenger run's 120 s Cruise as the base, since there are passengers to serve.

## Payout

- **One results screen, one statement**, with the cargo receipt and the passenger lines as two sections (the existing
  category headers already split them: Cargo Losses, Passengers, Bonuses, Ship Repairs...). New lines: the crate
  owner's Furious if their crate was Damaged shows as their fare line with a note ("Mr. Vandersnoot saw his crate");
  oversize fee as a pay line.
- **Gibby's stamp** compares the net with the best the contract could pay, as today: best possible net = full delivery
  pay + full fares - the full-fill fuel bill.

**What the money must feel like (for economy-designer):**
1. **Mixed pays best per minute, not just per run.** A clean mixed run takes longer than either single run (bigger
   boarding window, both halves at the depot). Its best net should be about **1.6x a single run's** (so 4,000 against
   2,500), and its best net per minute of mission should beat both single runs by about 10%. Vision: "usually the
   best-paying and the most chaotic".
2. **A sloppy mixed crew still makes money** (the stamp can say SEE ME; the net should stay positive on a sloppy but
   complete run, as on the single runs).
3. **Splitting must beat sticking together.** In the sim, a 2-player crew that splits at the turnaround must net more
   than one that does the unload and then the round-up together; otherwise the clocks are too loose.
4. **The crate owner is a mood swing, not a money trap.** Their Furious is the normal Furious pay; no extra fee.
5. Fees don't scale with crew size (existing rule); the solo x1.25 on timers applies.

## Co-op: 1, 2, 3 and 4 players

- **1 player:** mixed runs are on the board but marked "CREW OF 2+ RECOMMENDED" **[Claude, 17 Dec 2026]**. A solo mixed
  contract carries 2 passengers and 2 crates, the timers get x1.25, and the round-up behaviours roll as solo
  (passengers drift back on their own after the horn, MissionFlow 8b). Possible, frantic, never optimal.
- **2 players:** the split above. The crate owner and the turnaround are the stress.
- **3-4 players:** the intended way: a crew that talks.
- **Join late:** the new player spawns in the crew quarters and joins whichever half needs them (the Turnaround board).
- **Drop:** the existing rules for each half; nothing new.

## Server and client split

All new state is server-owned and replicated as the existing halves are: the Turnaround phase and its two clocks (the
director), the passenger's `OwnedCrateId` and the Check-my-crate want (passenger state), the oversize tag (the crate's
manifest entry), the net bulge kicks (server, the existing `Kick`). The Turnaround board is cosmetic on every machine
from replicated state.

## Debug (not in Shipping)

- `MissionStart Mixed` (exists) now starts the mixed template on `Lvl_Shuttle`.
- `MissionJump CargoUnload` (on a Mixed run starts both halves), `TurnaroundStatus`, `PaxOwnCrate <PaxId> <CrateId>`, `PaxFret <PaxId>` (raise Check my crate
  now), `Oversize <Tuba|Clock|Canoe>` (spawn at the bag drop), `NetBulge` (bulge the net once).
- HUD debug line: `Turnaround | unload 2/3 1:42 | aboard 1/4 horn 0:21 | pump open 64% | owner P-02 crate C-03 ok`.

## Build stages (milestone 5, one PR each)

- **14a. `Lvl_Shuttle`.** The merged ship level with the cargo net; all three templates run in it; both old levels
  still pass their checklists. [editor-operator; physics-netcode for the net collision and bulge]
- **14b. The mixed template and the Turnaround phase.** Mixed boarding window, union checklist, Turnaround with both
  clocks and the pump, auto-advance to Refuel, depart rules, the Turnaround board, payout sections.
  [gameplay-coder; economy-designer for the template numbers and the sim targets above]
- **14c. The passenger with freight.** Owned crate, Check my crate want, walking aft, arrival Furious or pleased.
  [gameplay-coder]
- **14d (Should). Oversize luggage.** Tuba case, clock, canoe as crate types with a passenger owner and the pick-up
  pallet. [gameplay-coder; pipeline-artist for the three items]

**Test (4-player PIE, and again with 2):** board 4 passengers and 3 crates in one window; skip SEAT BELTS to check the
union consequence; hard bank in Cruise so the owner's crate hits the net: the owner frets, then walks aft; lead them
back; at the depot two players unload while two watch the lounge; let the unload clock run out (fee) while the
round-up finishes; refuel; depart; one statement with both halves. Again with 2 players splitting vs not splitting
(compare times). Lag at 200 ms: both clocks agree on every screen within a second.

## Content needed

- Cargo net with a walk-through flap (and a bulge animation or morph), the Turnaround board (reuse the departure board
  kit), crate-owner label decal ("PROPERTY OF..."), crate icon for the Check my crate want, oversize items (tuba case,
  grandfather clock, canoe) and a PICK-UP pallet sign, PA lines ("Passengers travelling with freight: your freight is
  fine. Please sit down.").

## Design calls made (17 Dec 2026, Claude while Jake was away; change any)

1. Unload and shore leave run **at the same time** (the CargoUnload phase with shore leave in parallel, shown as
   "Turnaround"), not one after the other.
2. Mixed runs merge the two test levels into one ship level, `Lvl_Shuttle`, which becomes the main level.
3. A cargo net separates the cabin from the hold; crates bulge it but never break through.
4. At most 4 passengers and 3 crates; a solo mixed contract carries 2 and 2.
5. One passenger travels with their freight and frets about it (Must); one oversize bag is cargo (Should).
6. Mixed boarding window 240 s; checklist is the union, six buttons.
7. Money targets: about 1.6x a single run's best net, and the best pay per minute of all three run types.
