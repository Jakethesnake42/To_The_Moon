# Refuel and Payout Plan (milestone 3, stages 5 and 6: the depot fuel hose, then payout and the results screen)

**Status: built (pending test), 16 Dec 2026.** Stages 5 and 6 are in code and reviewed; set `DeliveryPay` on the four crate type assets, then test (see "Review and playtest checklist" at the end). Expands stages 5 and 6 of `Docs/MissionFlow_Plan.md` (section 9 Refuel,
section 10 Payout, Build stages). Builds on stage 3 (`Docs/PreflightChecks_Plan.md`: `AFuelPortSocket`, the nozzle
prop, the secured lock, the hose rip, the results line), stage 4 (`Docs/ArrivalUnload_Plan.md`: the depot exterior, the
frozen delivery receipt, `FDeliveryFees` with the Damaged x0.5 and Late x0.8 pay cuts, delivered crates removed on
entering Refuel) and the mission director (fee ledger, `RecordFee`, Refuel → Payout → Complete), as recorded in
`Docs/Mechanics.md`.

Jake was away and asked Claude to make the design calls. Every call he has not made himself is marked
**[Claude, 16 Dec 2026]** = "Decided by Claude while Jake was away (16 Dec 2026)". The list is repeated under
"For Jake to review" at the end. All numbers are placeholders: money for economy-designer, forces, lengths and masses
for physics-netcode.

Facts this plan keeps (Jake's calls): no played return flight; timers are soft (a fee, never a game over); the run
ends at Complete; the ship starts every mission fuelled, so the only hose job is at the destination.

## Goal and player fantasy

**Stage 5, Refuel.** The crates are signed for and the depot crew's forklift has taken them. Before the ship can leave,
someone has to fill the tank from the depot's ancient pump at the far end of the berth. Pull the nozzle off its
holster, walk it across the berth on a hose that is just about long enough if you go the right way round, and shove
it into the port on the hull until it clunks. Your friend leans on the pump handle. The tank gauge climbs. Then the
pump coughs ("SURGE!"), and if nobody is holding the nozzle in, it shoots out of the port and hoses down whoever is
standing closest.

The fantasy: "Hold it! HOLD IT!" "I'm holding it!" "You're holding the wrong end!"

**Stage 6, Payout.** The pilot turns the key, the screen cuts to Gopher Spacelines' Statement of Account: every crate
and what it paid, every fee the crew racked up since the boarding gate, the net profit in big numbers, and Gibby's
rubber stamp slammed across the bottom: EXEMPLARY, ADEQUATE or SEE ME. The host hits CONTINUE and the crew is back at
the boarding gate for the next run.

The fantasy: the crew reading the bill out loud and blaming each other line by line. "Who threw the glass crate?"
"Who left the door unlatched?" "Who drove off with the hose?"

The lessons the numbers must teach:
- **Filling up properly is always cheaper than leaving short** (the shortfall is billed at an emergency price).
- **A pop-out is a nuisance, not a disaster:** it costs a little spilled fuel and time.
- **The bill is the scoreboard:** every earlier mistake shows up on one screen, grouped so the crew can see which
  kind of mistake cost the most.

## How it plays (2 players, cargo run "Depot Run 001")

**Stage 5: Refuel**

1. Someone signs for the delivery (stage 4). The phase becomes **Refuel**; a 120 s soft "pump slot" timer starts
   **[Claude, 16 Dec 2026]**. Delivered crates vanish from the pad (stage 4). The HUD shows
   `Refuel | Tank 25% | Pump OFF | Nozzle holstered | Pump slot 2:00`.
2. The **depot pump** stands at the far corner of the berth, its hose reel on the side. The **depot nozzle** sits in
   the pump's holster. Grab it: it comes off the holster into your hands. Before Refuel it is locked ("[Depot] The
   pump opens once you sign for your delivery.").
3. Carry it toward the **fuel port** on the ship's hull beside the cargo door (about 1.5 m up). The hose trails
   behind you. It is 12 m long; walk too far and it goes taut, tugs the nozzle back and pulls it out of your hands.
   It then swings back toward the pump and drops on the deck.
4. **Plug in:** while you hold the nozzle it points where you look. Look at the port and walk the spout into it. Inside
   the snap cone it clunks in and locks: your hands are free, the port's ring lamp turns green on every screen.
5. **Pump:** at the pump, hold Use on the **pump handle** (a dead man's handle). While it is held and a nozzle is
   seated, fuel flows at full rate and the tank gauge climbs on both HUDs, on the dial beside the port and on the
   pump. Let go and the flow stops. For a solo player (or a lazy crew) the **handle clip** latches it on at half rate.
6. **Surges:** the pump is old. Every 10-16 s while fuel flows it coughs: a 1.2 s warning (cough and rattle at the
   pump, the pressure lamp flashes amber, the port lamp blinks, `SURGE!` on the HUD), then the surge. If someone is
   **bracing** the nozzle at that moment (holding Use on the seated nozzle: "Hold the nozzle in"), it thunks and stays.
   If nobody is, it **pops out** about 1.5 m along its hose, spraying fuel for 2 s (spill counted and billed). Re-plug
   and carry on.
7. At 100% the pump shuts off by itself with a ding ("the one safety feature that works"). The ring lamp goes solid
   green and the HUD shows `Tank FULL`.
8. Pull the nozzle out (Grab the seated nozzle). Should: hang it back on the holster.
9. **Depart:** someone walks to the cockpit and holds Use on the launch key, which now reads "Depart". 1 s when the
   tank is full, no nozzle is in the port and every crew member is aboard; 3 s with the buzzer otherwise ("Depart with
   the tank at 62% (hold 3 s)"). Never blocked. Refuel ends and the director moves to **Payout**.

**Stage 6: Payout**

10. On entering Payout the server closes the books: the fuel lines go on the ledger, the run summary is built from
    the receipt, the checklist results, the refuel state and the whole fee ledger. A clamp-release clunk and a cheery
    jingle (Should), then the **results screen** opens on every player's screen.
11. Everyone reads the statement. The host's screen has a **CONTINUE** button; the others read "Waiting for <host>
    to start the next run".
12. The host presses CONTINUE: the mission completes (the run summary is final, the milestone 4 hook fires), then a new
    mission starts with the same template. The screen closes on every machine and the crew is back at the home dock
    with the crates on their spots.

## Decisions: stage 5, Refuel

### 1. The hose is a tether, not a rope

The hose is the most expensive thing in this plan to get wrong in co-op. **[Claude, 16 Dec 2026]**

- **Physics:** the nozzle is a normal replicated physics prop (an `ACargoCrate`, like the stage 3 nozzle). The hose is a
  **maximum-length tether** from the pump's reel anchor to the nozzle's hose end, applied by the server: no force while
  the straight-line distance is under the hose length; beyond it, a stiff pull back toward the anchor. Nothing else
  about the hose is simulated.
- **Look:** the hose is a **cosmetic cable** drawn on every machine from the reel anchor to the nozzle's hose socket,
  sagging by the slack (a cable component or a spline of `SM_Fuel_HoseSegment`). It has no collision and never pushes
  anything, so it cannot desync, block a doorway or trip anyone.
- **Why:** a segmented physics rope would put 10-20 replicated bodies on the berth, each a desync and a correction
  waiting to happen (see `Docs/Gotchas.md`, physics and co-op). The tether adds no new replicated body; the only thing
  that moves is the nozzle, which already replicates like a crate.
- **Too far:** walking beyond the hose length makes the tether fight the holder's hold. The existing "it slipped" rule
  (grab point more than 150 cm from the hold point for 0.3 s) drops the nozzle, which swings back toward the pump and
  drops. That is the "the hose won't reach" moment, with no new rule. Players are never pulled by the hose.
- **Held nozzle on a client:** the owning client predicts its own hold, so it would show the nozzle past the end of
  the hose for a ping and then snap. The client clamps its predicted hold to the same sphere (cosmetic, physics-netcode's
  call).
- **Hose length:** placeholder 12 m. The pump is placed so the port is about 9 m away in a straight line: enough with
  3 m spare if you walk straight, not enough if you wander.
- **Should: snags.** Snag posts on the berth (two bollards and the depot desk). The server line-traces from the
  current hose anchor to the nozzle against them; when the line is blocked the hose "wraps" the post: the post becomes
  a new anchor point and the remaining length shrinks by the distance to it. It unwraps when the nozzle can see the
  previous anchor again (walk back round the post). The wrap points replicate as a short list of post indices, and the
  cable is drawn through them. This is the cheap version of a hose catching on the furniture, and it gives a third
  player a job (the hose-walker).
- **Could:** kinks (a kinked hose stops flow until someone walks the kink out), hose whip on high pressure.

### 2. The nozzle, the holster and the port

- **The depot nozzle** is a new placed prop (`BP_DepotNozzle`, id `DEPOT_NOZZLE`, not on the manifest), about 8 kg,
  `SM_Fuel_Nozzle`. It lives on the berth, tagged `ShipExterior_Depot`, so it is hidden with the rest of the depot until
  the clamp. It must be **secured** (locked kinematic) whenever it is hidden, or it falls through the world.
- **Holster:** it starts secured in the pump's holster. During Refuel, **Grab on the holstered nozzle takes it out
  straight into your hands** (the server unlocks it and grabs it in the same request). Outside Refuel the grab is
  refused with a `[Depot]` message **[Claude, 16 Dec 2026]**, so nobody plugs in during the unload.
- **Aiming:** while held, the nozzle points its spout along the holder's view (a soft rotation drive on the hold,
  physics-netcode). So aiming is just looking at the port. Other props keep their current hold.
- **Plug in (the snap cone):** the server checks, about 10 times a second during Refuel, every held depot nozzle
  against the port. When the spout tip is within 25 cm of the port socket and the spout points within 35 degrees of
  the port's inward axis for 0.15 s, it seats: the server takes it out of the holder's hands, puts it at the socket and
  locks it. A clunk, the ring lamp turns green. Placeholders, physics-netcode and playtest tune them. A thrown nozzle does
  not seat in Must (Could: a perfect throw seats it, and the crew will try).
- **Reuse of `AFuelPortSocket`:** the same port on the hull that held the home dock's nozzle in stage 3. It learns to
  accept a nozzle (plug in) as well as let one go (unplug). Only nozzles that belong to a pump station seat in it. The
  stage 3 home nozzle, if the crew carried it aboard, does not seat (Could: it seats and nothing flows, "It isn't
  attached to anything, Zib.").
- **Pull it out:** Grab on the seated nozzle unlocks it into your hands (the same rule as the holster). The stage 3
  hold-Use unplug stays for the home nozzle during Pre-flight Checks.
- **Brace:** Use held on the seated nozzle (or the port) is "Hold the nozzle in". It is a continuous hold: it lasts
  while the button is held and the player stays in reach and line of sight, and never "completes". Several players can
  brace at once; one is enough.

### 3. The pump: handle, clip, flow, auto shut-off

- **Pump handle** (dead man's handle): continuous Use hold at the pump. Full flow while anyone holds it.
- **Handle clip:** instant Use toggle beside the handle. Clipped on and nobody holding the handle = half flow. Holding
  the handle always gives full flow. **[Claude, 16 Dec 2026]** This replaces MissionFlow's "start lever plus pressure
  wheel" for Must: the handle makes the pump an "I'm on it" job for one player, and the clip is the solo way (and the
  slow way for a crew that wants both hands free). The pressure wheel is a Should (section 3a).
- **Flow** (server, about 10 Hz): runs only while the pump is on (handle held or clipped), a depot nozzle is seated and
  the tank is below full. Fuel goes up by the flow rate. The pump never sprays without a seated nozzle (the nozzle has
  an auto valve).
- **Auto shut-off at 100%** in Must. Should: overfill (section 3a).
- **Tank:** abstract litres. Placeholders: tank 2,000 L; the ship arrives at 25% (`ArrivalFuelPercent` on the
  template, the same every run in Must). Full flow 40 L/s fills 1,500 L in about 38 s; clipped, 20 L/s, about 75 s.
- **Could:** arrival level set by the flight (a rough ride with the gyro off burned 5% more, a fuel-line event later).

### 3a. Should: pressure wheel and overfill

- **Pressure wheel** on the pump: three settings LOW, NORMAL, HIGH (Use cycles). Flow x0.5 / x1 / x2. HIGH roughly
  halves the time between surges. The pump operator picks speed against risk and calls the surges.
- **Overfill:** without auto shut-off on HIGH, running the pump past FULL gushes fuel out of an overflow pipe beside
  the port for as long as it runs: spill litres billed, and whoever stands under it gets a fuel-splash screen effect.

### 4. Surges and the pop-out

- **When:** only while fuel flows. First surge no sooner than 6 s after the flow starts, then every 10-16 s (random,
  server). Placeholders.
- **Warning (1.2 s):** pump cough and rattle, pressure lamp amber, port ring lamp blinking amber, HUD `SURGE!`. Heard
  and seen at both ends of the hose, so whoever is at the pump can shout it.
- **The surge moment:** if anyone is bracing, the nozzle thunks (a small camera kick for each bracer) and stays:
  "Braced". If nobody is, it **pops out**: the existing `Unplug(bPop)` pop along the port's outward axis (about 1.5 m),
  the tether catches it, a 2 s spray at the port (sound in Must, VFX Should), spill of the flow rate x 2 s (80 L at
  full flow) and one "Fuel spill" line. The pump keeps running, but nothing flows until someone re-plugs.
- **Why bracing has no cost:** a player may brace the whole time. With two players that ties both up (one on the
  handle, one bracing), which is the intended co-op picture for 40 s. With the clip, one player can brace alone at half
  speed. Lazy crews skip bracing, and the surge punishes them.
- **Should: spill puddle.** A pop-out leaves a fuel puddle (decal plus a volume, about 2 m) under the port for the rest
  of the mission: slippery for crew and crates (physics-netcode, as a predicted movement modifier like carry speed,
  never by writing `MaxWalkSpeed`; see `Docs/Gotchas.md`).

### 5. Leaving: the departure

- **The launch key departs during Refuel** **[Claude, 16 Dec 2026]**. Same key in the cockpit nook, prompt "Depart
  (hold)". 1 s when ready (tank full, no nozzle in the port, every crew member inside the ship volume), otherwise 3 s
  with the buzzer and a prompt naming the first reason ("Depart with the tank at 62%", "Depart with the hose plugged
  in", "Depart with Zib outside"). Never blocked. Refused outside Pre-flight Checks and Refuel. The hold time is read on
  the server when the hold starts, as for the launch key and the sign button. If keeping the launch key single-purpose
  is cleaner, a separate DEPART button beside it is fine (gameplay-coder's call).
- **Leaving Refuel by any route** (key, `MissionNext`, `MissionJump`, Complete) closes the refuel once per mission,
  using an own open flag (`Docs/Gotchas.md`): flow stops, holds end, and the fuel lines go on the ledger:
  - "Fuel: 1,500 L at Gibby's Orbital Depot" = litres pumped x depot price.
  - "Fuel spill: 80 L" per pop-out = spilled litres x depot price + a small cleaning fee.
  - "Emergency top-up on the way home: 620 L" if the tank is not full = shortfall x emergency price.
  - "Drove off with the depot's fuel hose (depot bill)" if a depot nozzle is still seated: a loud rip and a camera jolt
    for everyone, the same weight as the stage 3 hose rip.
  - "Depot crew shuttle: <name>" for every player outside the ship volume: moved to `CrewQuarters` (the existing
    shuttle and fee).
  - Should: "Hose left out (depot tidy-up)" if the depot nozzle is not back in its holster.
- **Skipping Refuel with a jump** closes it the same way: nothing pumped, so the whole shortfall is billed as an
  emergency top-up. This keeps the rule "leaving short is billed" true on every route.
- **Undelivered crates and crates left on the berth** ride home or stay; no new fees (the receipt already charged
  them).

### 6. Co-op: 1, 2 and 4 players

- **2 players:** one on the pump handle (full flow, watches the pressure lamp, shouts "SURGE!"), one on the nozzle
  (carries it, plugs in, braces on the call). Then one pulls the nozzle and the other runs to the key. Why it needs a
  friend: the handle and the port are at opposite ends of a 12 m hose, and full flow with a safe nozzle needs a pair of
  hands at each end.
- **1 player:** clip the handle on, carry and plug the nozzle, brace through the surges. About 75 s of flow inside a
  120 s slot: tight with a pop-out, never impossible. Solo is possible, never optimal (Vision pillar 1).
- **4 players:** handle, nozzle, and (Should) a hose-walker freeing snags; the fourth heads to the cockpit to be ready
  to depart, or (milestone 4) finishes the passenger round-up.
- **Join late:** spawns at `CrewQuarters` (existing, after lift-off) and sees the tank, pump state, nozzle state, hose
  and lamps (all replicated or drawn from replicated state).
- **Drop out:** a dropped nozzle holder lets go (existing); the nozzle swings on its hose. A dropped handle holder stops
  the pump (dead man's handle). A dropped bracer stops bracing.

### 7. Mission restart

`MissionStart` (from anywhere, also mid-refuel and on the results screen) puts it all back: tank level, pump off, clip
off, surge timers stopped, holds ended, spill cleared (puddle hidden), the depot nozzle back in its holster and locked,
the port emptied and the home nozzle plugged back in (stage 3). Per-mission state resets in `OnMissionStarted`; the
nozzle and port re-lock on the next tick, after the cargo reset has moved them (`AFuelPortSocket::PlugInNextTick`
pattern, `Docs/Gotchas.md`).

## Decisions: stage 6, Payout and the results screen

### 8. What the crew is paid

- **Contract pay per delivered crate** **[Claude, 16 Dec 2026]**:
  `Pay = DeliveryPay x ContractPayMultiplier x (Damaged ? 0.5 : 1) x (Late ? 0.8 : 1)`, rounded per crate.
  - `DeliveryPay` is a new field on `UCargoCrateType`. Placeholder = the declared value (Small 300, Standard 600,
    Fragile 1000, Heavy 1200), so pay is "declared value based" and economy-designer can move types apart later.
  - `ContractPayMultiplier` is on the template (placeholder 1.0), a per-contract knob for later destinations.
  - Damaged 0.5 and Late 0.8 are the existing `FDeliveryFees` multipliers; they stack.
  - Undelivered, Lost and Forfeited crates pay 0. Their fees are already on the ledger.
  - Smashed (stage 4 Should) pays 0.
- **Bonuses** have their own lines and category, empty in Must. Should: the quick turnaround bonus (stage 4) and the
  "By the book" bonus (stage 3), if economy-designer says yes.
- **Fees:** every line in the fee ledger, whatever recorded it.
- **Net profit = contract pay + bonuses - fees.** It can be negative: the screen then reads "NET LOSS" in red.

### 9. Fee categories

The ledger has no categories today. Stage 6 adds one to every line **[Claude, 16 Dec 2026]**, set by whoever records
it, so the results screen can group the bill without parsing text.

| Category (screen order) | Lines today (who records them) |
| --- | --- |
| Late fees | Every soft timer running out: boarding window, launch slot, unload slot, pump slot (director) |
| Cargo losses | Forfeited cargo (manifest), left on the dock at launch, lost overboard (launch sequence), undelivered (delivery) |
| Checklist consequences | Hose rip, rough ride, runaway cart, load shifted, cargo door open or popped (launch sequence) |
| Crew | Ground crew shuttle, depot crew shuttle (launch sequence, refuel) |
| Fuel | Depot fuel, fuel spill, emergency top-up, drove off with the hose, hose left out (refuel) |
| Other | Anything recorded without a category (a warning in the log so it gets one) |

Later stages add categories (Passengers, Airlock and recovery, Side gigs) without touching these.

### 10. The run summary (the milestone 4 hook)

- **`FRunSummary`**, one replicated struct on the game state (new `UPayoutComponent`). It holds everything the screen
  shows: run type, contract name, destination, run time, crew names; one line per crate (id, type, outcome, condition,
  dents, on time or late, base pay, multiplier, pay); bonus lines; fee lines copied from the ledger with their
  category; a subtotal per category; gross pay, bonus total, fee total, net profit; the checklist counts and its results
  line; the fuel figures (arrival %, departure %, litres pumped, spilled, surges braced, pop-outs); the rating and
  Gibby's line.
- **Computed, not accumulated:** the summary is a pure function of the frozen receipt, the checklist results, the
  closed refuel and the ledger. It is built on entering Payout and rebuilt if any of them changes during Payout
  (nothing should, but a stray fee then still lands on the bill). It is **final at Complete**.
- **Order:** the payout must build after the refuel has closed and the receipt has frozen. Listener order is not
  guaranteed (`Docs/Gotchas.md`), so the payout checks both and defers a tick until they are done.
- **The hook:** on reaching Complete the server raises `OnRunCompleted(const FRunSummary&)`. Milestone 4's company bank
  and progression listen to it; nothing listens in milestone 3. No money persists between runs yet.
- **Reset:** cleared by `MissionStart`.

### 11. Gibby's stamp (crew rating)

**[Claude, 16 Dec 2026]** Three stamps, judged against the best the run could have paid, so a small contract can still
be EXEMPLARY:

- **Best possible net** = the pay if every manifest crate were delivered intact and on time, minus the fuel bill for a
  full fill from the arrival level at the depot price (the one cost nobody can avoid).
- **Ratio** = net profit / best possible net.

| Stamp | Rule (placeholder thresholds) | Gibby's line (one picked at random) |
| --- | --- | --- |
| EXEMPLARY (teal) | Ratio at least 0.85, and no crate lost, forfeited or undelivered | "A credit to the company. Please do not ask for a raise." / "Gibby is framing this one." |
| ADEQUATE (orange) | Ratio at least 0.25 | "Gibby has seen worse. Recently." / "Satisfactory, in the loosest sense of the word." |
| SEE ME (red) | Anything below, and always when the net is negative | "Gibby would like a word. Several, actually." / "Please report to Gibby's office. Bring a mop." |

Could: a gold FLAWLESS stamp for a run with no fees at all beyond the fuel bill ("Not a single dent. Gibby suspects
paperwork fraud."). The rating changes nothing else in milestone 3 (reputation is milestone 4, see Open questions).

### 12. The results screen

**Update, 18 Dec 2026 (Jake: "too much information, it feels dull to process"): the report card opens on a one-glance
summary; the full statement below moves behind a FULL STATEMENT button.** Same information, nothing removed.

```
 GOPHER SPACELINES  -  RUN REPORT                                      RUN COMPLETE
 Depot Run 001  |  Cargo run to Gibby's Orbital Depot  |  9:41

 NET LOSS                                                  [ SEE ME ]  (TOWED stamp beside it when towed)
 -3,150
 [######..........................]   12% of the best possible (2,500)
 "Gibby would like a word."  - Gibby

 +-------------+ +-------------+ +-------------+ +--------------+ +----------------+
 | CARGO       | | PASSENGERS  | | HULL        | | FUEL SPILLED | | CHECKS SKIPPED |
 | 2/4         | | 3/4         | | 87%         | | 80 L         | | 2              |
 | [#][#][#][#]| | [#][#][#][ ]| | Repairs 400 | | Surges 3/4   | | 1 faked,       |
 | 1 damaged,  | | 1 missed,   | |             | |              | | 2 backfired    |
 | 2 lost      | | 1 upset     | |             | |              | |                |
 +-------------+ +-------------+ +-------------+ +--------------+ +----------------+

 PAY 540    + BONUS 0    - FEES 3,690
 Biggest bites: Cargo losses 1,600  |  Fuel 840  |  Late fees 750  (+2 more)

 [ FULL STATEMENT ]   CONTINUE when the crew has finished arguing.          [ CONTINUE ]
```

- **Read order:** the net (64 pt, teal or red), Gibby's stamp beside it, a meter of this run against the best possible
  net (filled in the stamp's colour), Gibby's line. Then the tallies, then where the money went.
- **Tally tiles** show only what the run had: CARGO (crates delivered of total; one pip per crate, teal = intact and on
  time, orange = damaged or late, red = lost, forfeited, undelivered or smashed), PASSENGERS (flew of booked; one pip
  per passenger in their mood colour, except Fine, which is slate because its cream vanishes on the card; a red
  outline = didn't fly). A run with no crates shows no CARGO tile: passenger luggage is not cargo, and lost bags are
  in the PASSENGERS note ("2 bags lost"). Pips are 20 px with 3 px edges (5 px when hollow) so they hold up when the
  card scales down to a 650 px client window, HULL (% at docking, or TOWED), FUEL SPILLED (litres, or
  FUEL % at arrival with no refuel figures), CHECKS SKIPPED (only with a checklist record). Each tile is a heading, a
  big value, optional pips and one short line built from the non-zero counts ("1 damaged, 2 lost"), or a clean-run
  line ("All intact, on time", "By the book", "Not a scratch").
- **Money:** one line, PAY + BONUS - FEES (bonus hidden at 0, "NO FEES" when clean), and the three biggest fee
  categories. Every fee line, the receipt, the manifest and the ship's record are on the full statement.
- **FULL STATEMENT / BACK TO SUMMARY** is local to each player (reading it does not move anyone else's screen); every
  showing opens on the summary. The crew list moved to the top of the full statement; the statement ends with its own
  net line so it reads on its own.
- Future lines (Rocks busted, funny stats, the Incentive Report) go in as a tile or on the full statement, never as
  extra lines on the summary.

The original single-page layout, now the FULL STATEMENT page:

A UMG widget on every player's screen, styled as a Gopher Spacelines "Statement of Account" (a 1960s airline bill).

```
 GOPHER SPACELINES  -  STATEMENT OF ACCOUNT
 Depot Run 001 | Cargo run to Gibby's Orbital Depot | Run time 9:41 | Crew: Pat, Zib

 DELIVERY RECEIPT
 C-01 Small      Delivered   Intact        On time          300
 C-02 Standard   Delivered   Damaged (2)   Late      x0.4   240
 C-03 Fragile    Lost overboard                               0
 C-04 Heavy      Forfeited (left on the dock)                 0
                                             Contract pay     540

 PRE-FLIGHT   Checks skipped: 2 (1 faked) | consequences: 2 | fixed in flight: 0
 FUEL         Arrived 25% | left 100% | 1,500 L pumped | 80 L spilled | surges braced 3 of 4

 FEES
 Late fees                     750   (Unload slot)
 Cargo losses                1,600   (Forfeited C-04, Lost overboard C-03)
 Checklist consequences        400   (Rough ride 250, Cargo door popped in flight 150)
 Crew                          100   (Ground crew shuttle: Zib)
 Fuel                          840   (Depot fuel 750, spill 90)
                        Total fees  3,690

 NET LOSS                   -3,150             [ SEE ME ]  "Gibby would like a word."

 [ CONTINUE ]          (others: "Waiting for Pat to start the next run")
```

- **Must:** the layout above as plain readable text blocks in the company colours, every fee line visible (grouped
  under its category with a subtotal), the stamp as rotated text in a bordered box that thunks in last (a short scale
  animation and a stamp sound). Built in C++ so it works with no widget asset (see Work split); a Blueprint restyle is
  a Should.
- **Shown** on every machine when the phase is Payout or Complete and the summary is built (also for late joiners).
  Input mode UI only, mouse cursor on; the pawn stands still behind it. Esc does not close it.
- **CONTINUE** shows only on the listen-server host. It sends a Server RPC; the server checks the caller is the host's
  own controller, completes the mission (Payout → Complete, `OnRunCompleted`), then starts a new mission with the same
  run type and template on the next tick. Clients' screens close when the phase leaves Payout/Complete. The `NextRun`
  debug command does the same from any player (not in Shipping).
- **`MissionNext` from Payout** moves to Complete and the screen stays (title "Run complete"); CONTINUE still works.
- **Should:** a HIDE / SHOW toggle so players can walk around the ship while the host reads; the blame lines from
  stage 3 ("CARGO DOOR: signed by Zib. It wasn't latched."); funny stats (crates thrown, dents, fuel spilled on the crew,
  hose yanks, seconds in overtime); a short clamp-release and departure jingle before the screen; the WBP art pass.
- **Could:** a printed paper statement in the cockpit as a grabbable prop; a "Restart same contract" button once there
  is a contract board; the side-gig reveal and awards (milestone 5) as a second page.

### 13. Co-op: 1, 2 and 4 players

Same screen for everyone. Solo: the solo player is the host and presses CONTINUE. 2 and 4: one host, everyone reads
together; the bill is the post-game argument. A player who joins during Payout sees the screen at once. A client who
drops changes nothing (crew names are taken when the summary is built). If the host leaves, the listen server ends the
session (existing behaviour).

## Server / client split

| Piece | Runs on | Notes |
| --- | --- | --- |
| Refuel open/close, pump slot timer, flow, tank level, auto shut-off, fuel lines | Server (`URefuelComponent` on the game state) | Replicated `FRefuelState` drives HUD, dials and lamps |
| Hose tether (max length pull) | Server, on the nozzle body | No new replicated body; client clamps its own predicted hold |
| Hose cable visual | Every machine, from the nozzle's replicated position | Cosmetic, no collision |
| Should: snag wraps | Server decides; wrap list replicated | Cable drawn through the wrap points on every machine |
| Holster and port grabs, snap-cone seat, pull out | Server (grab request, then lock/unlock with the existing secured switch) | Lock replicates (`SecuredState`, existing) |
| Pump handle, clip, brace holds | Client Use input, existing Server RPCs; continuous holds tracked on the server | Ends on release, reach, line of sight, unpossess |
| Surges, pop-out, spill | Server | Surge state replicated (none / warning / surge with server time) for lamps, sound, HUD |
| Departure (key), rip, shuttle | Server | Same flow as the launch key |
| Run summary, rating | Server (`UPayoutComponent`), replicated as one struct | Rebuilt on change during Payout, final at Complete |
| Results screen | Each client, from the replicated summary and phase | Not a debug HUD: ships in Shipping |
| CONTINUE | Host's client UI → Server RPC; server checks it is the host | Then Complete, `OnRunCompleted`, new mission |
| HUD lines | Each client from replicated state | Debug lines, compiled out of Shipping |

## Controls

No new input actions. Grab, Throw and Use as now; one new Use style (continuous hold).

| Thing | Input | Hold |
| --- | --- | --- |
| Depot nozzle in the holster | Grab: takes it into your hands (Refuel only) | - |
| Depot nozzle | Carry (points where you look), Drop, Throw | - |
| Plug in | Walk the spout into the port (snap cone), no button | - |
| Seated nozzle | Use: "Hold the nozzle in" (brace) | Continuous |
| Seated nozzle | Grab: pull it out into your hands | - |
| Pump handle | Use: pump on while held | Continuous |
| Handle clip | Use: toggle (half flow when nobody holds the handle) | - |
| Should: pressure wheel | Use: cycle LOW / NORMAL / HIGH | - |
| Launch key during Refuel | Use: Depart | 1 s ready, 3 s otherwise |
| Results screen | Mouse; host only: CONTINUE | - |

## Physics objects and failure states

| Object | Rough mass / size | Notes and failure |
| --- | --- | --- |
| Depot nozzle | 8 kg, about 0.45 m (`SM_Fuel_Nozzle`) | Points along the view while held; seats in the port; pops out about 1.5 m on an unbraced surge; slips out of your hands at the end of the hose; light enough to throw to a friend. |
| Hose | 12 m, cosmetic cable plus a server tether | Won't reach the long way round. Should: wraps round bollards and the desk. |
| Depot pump station | static, about 1.2 x 0.8 x 1.8 m (`SM_Fuel_Pump`) | Holster, handle, clip, pressure lamp, tank readout. |
| Ship fuel port | fixed on the hull beside the cargo door, about 1.5 m up (`SM_Fuel_ShipPort`) | Ring lamp: off / green seated / blinking amber surge. |
| Should: snag posts | static bollards about 0.3 x 1 m, plus the depot desk | Hose wraps. |
| Should: fuel puddle | decal and volume about 2 m across | Slippery for crew and crates. |

Failure states, funniest first: a surge with nobody bracing, and the nozzle shoots out and sprays whoever is closest;
walking the nozzle the long way round and the hose yanking it out of your hands and swinging it back to the pump; the
pilot departing with the nozzle still in the port (the rip); departing with a crewmate still on the berth (shuttle
fee); leaving at 60% (emergency top-up); the pump slot running out (one fee).

Every new prop must be skipped by the existing whole-ship systems while secured: the ground crew sweep at lift-off
(the depot nozzle is outside the ship, hidden and locked at that moment and must not be swept), lost overboard, the
launch shake, the docking brake and the clamp kick. They already skip secured bodies; the sweep must be checked.

## Economy hooks (placeholders for economy-designer)

| Line | When | Placeholder | Category |
| --- | --- | --- | --- |
| Delivery pay per crate type (`UCargoCrateType::DeliveryPay`) | Payout | Small 300, Standard 600, Fragile 1000, Heavy 1200 | Pay |
| Contract pay multiplier (template) | Payout | 1.0 | Pay |
| Damaged / Late pay cuts (existing `FDeliveryFees`) | Payout | x0.5 / x0.8, stacking | Pay |
| Tank size, arrival level (template) | Refuel | 2,000 L, 25% | - |
| Flow: full / clipped | Refuel | 40 L/s / 20 L/s | - |
| Pump slot timer, overtime fee | Refuel | 120 s, 400 once | Late fees |
| Depot fuel price | Leaving Refuel | 0.5 per L (full fill from 25% = 750) | Fuel |
| Fuel spill, per pop-out | Leaving Refuel | spilled L x depot price + 50 cleaning | Fuel |
| Emergency top-up | Leaving Refuel | shortfall L x 1.5 per L (3x the depot price) | Fuel |
| Drove off with the depot's hose | Leaving Refuel | 400 (same as the stage 3 rip) | Fuel |
| Depot crew shuttle, per player outside | Leaving Refuel | 100 (existing shuttle fee) | Crew |
| Should: hose left out | Leaving Refuel | 50 | Fuel |
| Should: quick turnaround bonus (stage 4), "By the book" bonus (stage 3) | Payout | 200 / economy-designer's call | Bonuses |
| Rating thresholds | Payout | EXEMPLARY 0.85, ADEQUATE 0.25 | - |

How they should feel:
- **A clean run pays well;** a messy-but-complete run (one damaged and late crate, one consequence, one late fee) is
  still clearly positive (Vision: "a messy-but-successful one should still pay something"); only a disaster (lost and
  forfeited crates on top) goes negative. With the placeholders: clean 3,100 - 750 fuel = 2,350; the messy example
  about +750.
- **Leaving short is always worse than filling up,** even counting the pump slot fee: the emergency price must beat the
  depot price plus the overtime fee spread over a normal fill.
- **A pop-out stings like a small consequence** (about 90 with the placeholders): four pop-outs cost about one pump
  slot fee. Annoying, never ruinous.
- **Driving off with the hose** is the dumbest mistake on this screen and costs the same as the stage 3 rip.
- **Solo with the clip** finishes inside the slot with one pop-out to spare.
- **The fuel bill is visible but not the story:** about a quarter of a clean run's pay, so the crates stay the main
  number.
- **economy-designer's balance check:** the outcome order from stage 4 still holds with real pay (intact on time >
  intact late > damaged on time > damaged late > undelivered > lost), "late but thorough" beats "on time and sloppy" at
  every stage, and the stage 2 known issue (forfeit fee cheaper than the late fee) is fine once the lost pay is
  counted. The rating thresholds land a clean run in EXEMPLARY and the messy example in ADEQUATE (with the
  placeholders the messy example is about 0.32 of the best possible net, which is why ADEQUATE starts at 0.25).

## UI needed

**Stage 5, Must** (debug HUD lines compiled out of Shipping, plus world labels):
- `Refuel | Tank 62% (+40 L/s) | Pump HELD | Nozzle SEATED (braced: Pat) | Pump slot 1:12`; `SURGE!` in amber during a
  warning; `Tank FULL` in green.
- Prompts: "Take the nozzle" (Grab hint, Should), "Hold the nozzle in (hold)", "Pump (hold)", "Clip the handle" /
  "Unclip the handle", "Depart (hold)" / "Depart with the tank at 62% (hold 3 s)".
- `[Depot]` refusals: grabbing the nozzle outside Refuel.
- World: TextRender "TANK 62%" beside the port and on the pump; "PUMP ON / OFF"; a pressure lamp (green / amber);
  the port's ring lamp (off / green / blinking amber).
- `RefuelStatus` console table.

**Stage 5, Should:** a pressure needle and a tank dial (meshes), "PUMP OPENS AFTER SIGN-OFF" sign.

**Stage 6, Must:** the results screen (section 12); a HUD fallback line during Payout,
`Payout: pay 3,100 | fees 750 | NET 2,350 | EXEMPLARY`; `PayoutStatus` console table. **Should:** the WBP restyle,
hide/show, funny stats, blame lines.

## Content needed

- **Must, no new art (kit in `Art/FirstPlayable`):** `SM_Fuel_Pump` (already has a hose reel and a nozzle holster),
  `SM_Fuel_Nozzle`, `SM_Fuel_HoseSegment` (cable or spline mesh), `SM_Fuel_ShipPort` (ring lamp via material swap: off,
  Go Green, amber), `SM_Ctrl_Lever_Base/_Handle` for the pump handle, `SM_Ctrl_Toggle_Base/_Arm` for the clip, TextRender
  readouts, a lamp from `SM_Ctrl_Button_Base` caps.
- **Should (art-director brief in `Docs/Art/`, then pipeline-artist):** the Statement of Account look (paper, header
  with the logo, the airline's typeface from the UI kit), three rubber-stamp textures (EXEMPLARY teal, ADEQUATE orange,
  SEE ME red), a pressure gauge with a needle, a tank dial for the hull, bollards, a spill decal and spray VFX, a fuel
  splash screen overlay.
- **Sounds (placeholders fine):** pump thrum, handle clank, clip click, nozzle clunk (seat), surge cough and rattle,
  brace thunk, pop and spray hiss, FULL ding, hose rip, depart buzzer, clamp release, departure jingle, stamp thunk,
  paper rustle.
- **Text:** Gibby's stamp lines (section 11), fee reasons, results headers.

## Test level (editor-operator)

**Extend `/Game/Maps/Test/Lvl_CargoRun`** with the refuel corner of the depot berth **[Claude, 16 Dec 2026]**. Exact
positions are editor-operator's call; check with a top-down screenshot. The kit is mirrored in Y on import
(`Docs/Gotchas.md`).

Additions (all tagged `ShipExterior_Depot`, in the outliner folder "Depot"):
- **Pump station** (`BP_FuelPumpStation` from `AFuelPumpStation`, mesh `SM_Fuel_Pump`) at the far corner of the
  berth, about 9 m in a straight line from the ship's fuel port, on the other side of the pad from the door, so the
  straight walk crosses the empty pad. Holster socket at the pump's holster, hose anchor at the reel. Handle and clip on
  the pump's front at about 1.1 m.
- **Depot nozzle** `BP_DepotNozzle` (physics prop, cargo item "not on manifest", id `DEPOT_NOZZLE`), placed in the
  holster, set on the pump station.
- **Fuel port:** the existing `AFuelPortSocket` on the hull beside the cargo door. Check it faces the berth and is
  reachable from the berth deck (about 1.5 m up), with the port dial TextRender beside it.
- **Should:** two bollards and the depot desk tagged as snag posts.
- **Template (Cargo):** Refuel 120 s / fee 400; `ContractName` "Depot Run 001"; the refuel tuning, fuel prices,
  `ContractPayMultiplier` and rating thresholds; `DeliveryPay` on each crate type asset.
- `Lvl_CargoBoarding` stays the stage 2 regression level and has no pump: Refuel there opens with a log warning, the
  tank stays at the arrival level, and departure bills the top-up.

### 2-player PIE test (listen server + 1 client)

Speed-ups: `MissionJump Refuel` (lifts off and docks with no motion; the receipt freezes as "skipped"), `NozzleToPort`
(server seats the depot nozzle), `RefuelFill <pct>`, `FuelSurge` (warning now), `Depart` (no reach or hold),
`MissionJump Payout`, `PayoutStatus`, `NextRun`. Each test starts with `MissionStart Cargo`.

Stage 5:
1. **Clean refuel.** `MissionJump Refuel`. Client grabs the nozzle from the holster, walks it straight to the port and
   plugs in (clunk, green lamp on both screens). Host holds the pump handle: both HUDs show the tank rising at 40 L/s.
   On each `SURGE!` the client braces: "Braced", nozzle stays. At 100% the pump stops by itself. Client pulls the
   nozzle out, both go inside, host departs: 1 s. Ledger: one "Fuel" line (750). Phase is Payout.
2. **Pop-out.** As 1, but nobody braces: on the surge the nozzle pops on both screens, swings on the hose and lands; one
   "Fuel spill" line at departure; the tank stops rising until re-plugged.
3. **Hose too short.** Carry the nozzle the long way round the pad, past 12 m: it slips out of the client's hands and
   swings back toward the pump. On the client's screen it does not hang past the hose end and then snap.
4. **Solo clip.** Host alone: clip the handle, plug in, brace. Flow 20 L/s; full inside the slot.
5. **Leave short.** Depart at about 60%: 3 s with the buzzer, prompt names the tank; "Emergency top-up" line.
6. **Drive off.** Depart with the nozzle seated: rip sound and jolt on both screens; "Drove off with the depot's fuel
   hose" line.
7. **Left on the berth.** Client stays on the berth when the host departs: moved to crew quarters, shuttle fee.
8. **Overtime.** `MissionExpire` in Refuel: one fee 400, amber OVERTIME, refuelling carries on.
9. **Restart.** `MissionStart` with the nozzle seated and the pump running: everything back (depot nozzle holstered and
   hidden at the home dock, home nozzle plugged into the port, tank and lamps reset).

Stage 6:
10. **Clean run, full flow.** A real run from Boarding (or `CargoToHold All`, `PreflightAllDone`, `LaunchNow`, let it
    dock, `CargoToZone All`, `SignDelivery`, then refuel as test 1). Both screens open the results at the same time
    with the same numbers: 4 crates delivered, contract pay 3,100, fees = the fuel line, net 2,350, EXEMPLARY.
11. **The whole bill.** Leave C-04 on the dock, skip the straps and leave the door unlatched so one crate goes
    overboard, throw C-02 (Damaged), `MissionExpire` in Cargo Unload, leave the client on the dock at launch, let one
    surge pop the nozzle, depart at 60%. Every ledger line appears under its category; each subtotal and the totals add
    up (`PayoutStatus` matches the screen); stamp ADEQUATE or SEE ME as the ratio says.
12. **Continue.** Host presses CONTINUE: the phase goes Complete (`OnRunCompleted` logged once), then a new mission
    starts; both screens close; crates, door, straps, nozzles and tank are back. The client has no CONTINUE button;
    `ServerRequestNextRun` from the client is refused (log).
13. **Late join.** A client joins during Payout: spawns in crew quarters, the results screen opens with the same
    numbers.
14. **Negative net.** Forfeit everything at Boarding, `MissionJump Payout`: NET LOSS in red, SEE ME.

**Break it:** both players grab the holstered nozzle in the same frame (one wins; test at `Net PktLag=100`); grab the
seated nozzle while the other braces (pulled out, brace ends); holder quits while carrying the nozzle (it swings on the
hose); handle holder quits (pump stops); bracer quits during a surge warning (pops); a late joiner during Refuel sees
the tank, pump, nozzle, hose and lamps; `Net PktLag=200` with `Net PktLoss=2` (the hose cable follows the nozzle
smoothly, the seat clunk on both screens within a ping, the 3 s depart hold completes, the results screen opens on
both); `MissionNext` from Refuel (same close as the key, same lines); `MissionJump Refuel` again after the close (does
not reopen or charge again); `MissionJump Payout` from Boarding (summary builds with forfeits only, emergency top-up
for the full shortfall); `MissionNext` from Payout (Complete, screen stays, CONTINUE works); `MissionStart` on the
results screen (closes on both, new mission); press CONTINUE twice fast (one new mission); a fee recorded during Payout
by a debug command (the summary picks it up before Complete); the depot nozzle is not swept at the home lift-off and
does not fall out of the world while hidden.

## Work split (parallel, separate files)

Start after the stage 4 branch (`claude/arrival-unload`) is merged: stage 5 edits `AFuelPortSocket` and the launch
key, and stage 6 reads the receipt and touches every `RecordFee` caller.

Order: **5a first, alone** (the shared plumbing that both stages need in shared files). Then three agents in parallel:
physics-netcode (5b), gameplay-coder A (5c, 5d) and gameplay-coder B (6a, 6b), each in its own folder. Shared files
(controller, HUD, template, `MissionTypes.h`) are touched only in 5a; if a later stage needs another shared-file edit,
it goes back through the main session and is serialised.

**gameplay-coder, 5a (shared plumbing):**
- `Mission/MissionTypes.h`: `EMissionFeeCategory` (LateFees, CargoLosses, Consequences, Crew, Fuel, Bonuses, Other)
  and a `Category` field on `FMissionFeeEntry`; `RecordFee` gets a category parameter (default Other). Every existing
  caller passes its category (table in Decision 9): director late fees, manifest forfeits, launch sequence (consequence,
  overboard, left on dock, shuttle), delivery undelivered.
- `Mission/MissionTemplate.h`: `ContractName`, `ContractPayMultiplier`, `FRefuelTuning RefuelTuning`, `FFuelPrices
  FuelPrices`, `FPayoutTuning PayoutTuning` (the structs declared in `Refuel/RefuelTypes.h` and `Payout/PayoutTypes.h`,
  created here as headers with the fields and placeholders above), `MakeDefaultPhases` Refuel 120 s / 400.
- `Cargo/CargoCrateType.h`: `DeliveryPay`.
- `Cargo/UseInteractable.h` and `ToTheMoonPlayerController`: a continuous-hold mode (for example
  `IsContinuousHold()`; the controller never completes it; the server keeps the hold while the button is down and the
  player is in reach and sight, and calls `OnUseStopped` on release, range or sight loss, unpossess).
- Controller: declare the Exec commands and Server RPCs for both stages (`RefuelStatus`, `NozzleToPort`,
  `RefuelFill`, `FuelSurge`, `Depart`, `PayoutStatus`, `NextRun`, `ServerRequestNextRun`) as thin forwarders to
  static functions on `URefuelComponent` / `UPayoutComponent`, and the results widget show/hide hook.
- HUD: one call each to `URefuelComponent::BuildRefuelLine` and `UPayoutComponent::BuildPayoutLine`.
- Game state: add the two components.
- Stub `URefuelComponent` and `UPayoutComponent` with those statics so 5a builds on its own.

**physics-netcode, 5b** (`Source/ToTheMoon/Physics/` only):
- `UHoseTetherComponent` (new): server-side max-length tether between an anchor scene component and a prop's hose
  socket, active only while the prop simulates; pull-back tuning; client-side clamp of a locally predicted held prop to
  the same length; the cosmetic cable drawn on every machine with sag from the slack. Should: snag wraps against
  tagged posts, replicated wrap list, cable through the wrap points.
- `ACargoCrate` / grab path: a per-prop option "grab releases the lock" (a secured prop with it set is unlocked by the
  server and grabbed in the same request, then the owner is told through a delegate, for example
  `OnGrabbedFromSecured`), used by the holster and the port.
- Held aim: a per-prop option to point a chosen axis (the spout) along the holder's view while held.
- A server API to take a prop out of its holder's hands for seating (if the existing server release is not public).
- Should: the slippery spill volume as a predicted movement modifier and a crate friction change.
- Debug: `HoseTether` status on the pawn, as for `ShipShake`.

**gameplay-coder A, 5c and 5d** (new `Source/ToTheMoon/Refuel/`, plus the two edits named):
- `RefuelTypes.h`: `FRefuelState` (replicated: open, closed, tank litres and %, pump on, handle held, clipped, seated
  nozzle, surge state and server time, bracers, spilled litres, surges braced, pop-outs), `FRefuelTuning`,
  `FFuelPrices`.
- `URefuelComponent` (game state): open on entering Refuel (defer a tick until the exterior is Depot), 10 Hz flow,
  surges, pop-out and spill, auto shut-off, close on leaving Refuel by any route (fuel lines, top-up, rip, shuttle via
  the launch sequence's existing shuttle), reset on `MissionStart`, debug commands, HUD line.
- `AFuelPumpStation` (new actor): holster socket and the depot nozzle's lock and reset, the hose anchor and the
  physics-netcode tether component, pump handle (continuous Use), clip (instant Use), lamps and readouts.
- `RefuelBridge.h/.cpp` in `Refuel/`: the only file that calls the new physics-netcode APIs (tether, grab releases the
  lock, held aim, take out of hands), with a logging fallback until they land (pattern of `Preflight/ShipMotionBridge`;
  prove the real path once with a temporary `static_assert`, `Docs/Gotchas.md`).
- Edit `Preflight/FuelPortSocket`: accept a pump-station nozzle (snap cone, seat, lock), replicated seated nozzle,
  brace as a continuous Use while a depot nozzle is seated, pull-out by grab, ring lamp states, surge pop through the
  existing `Unplug(bPop)`. The stage 3 truth and unplug stay as they are.
- Edit `Preflight/LaunchKey`: Depart during Refuel (1 s / 3 s rule), or a sibling `ADepartButton` (coder's call).
- Check the ground crew sweep skips secured and depot-tagged props.

**gameplay-coder B, 6a and 6b** (new `Source/ToTheMoon/Payout/`):
- `PayoutTypes.h`: `FRunSummary`, `FRunCrateLine`, `FRunMoneyLine`, `FRunCategoryTotal`, `ECrewRating`,
  `FPayoutTuning`.
- `UPayoutComponent` (game state): build on entering Payout after the refuel has closed and the receipt has frozen
  (defer a tick otherwise), rebuild on ledger/receipt/refuel change during Payout, final at Complete, `OnRunCompleted`,
  host check and next run (Complete, then `StartMission` with the same run type next tick), reset on `MissionStart`,
  `PayoutStatus`, `BuildPayoutLine`.
- `URunResultsWidget` (C++ `UUserWidget` that builds its own widget tree in code, so it works with no asset; a
  Blueprint subclass can restyle it later): reads the replicated summary, groups fees, stamp animation, CONTINUE for the
  host only, "Waiting for <host>" for the rest.
- The controller's show/hide hook (declared in 5a) creates it, sets the input mode and removes it.

**editor-operator:** the level additions, `BP_FuelPumpStation`, `BP_DepotNozzle`, port check, template and crate type
values; the 2-player tests, screenshots of the results screen on both clients, logs.

**art-director:** a brief in `Docs/Art/` for the Statement of Account screen, the three stamps, the pump gauge and the
spill (Should content). **pipeline-artist:** builds them from the brief.

**economy-designer:** the placeholders above, `DeliveryPay` per type, fuel prices, rating thresholds, and a sim in
`Tools/EconomySim/` that checks the outcome order, "fill up beats leaving short", and that a clean run, a messy run and
a disaster land on EXEMPLARY, ADEQUATE and SEE ME.

## Build stages

Each stage tests on its own. editor-operator wires and tests each; reviewer-qa reviews and updates `Docs/Mechanics.md`.

**Stage 5: Refuel**
- **5a. Shared plumbing for stages 5 and 6.** [gameplay-coder] Fee categories on every ledger line, template fields,
  `DeliveryPay`, continuous-hold Use, controller and HUD hooks, component stubs. Test: replay the stage 4 "whole bill"
  test; `MissionStatus` shows each line with its category; nothing else changes.
- **5b. Hose tether and nozzle grab rules.** [physics-netcode] Tether, cosmetic cable, grab releases the lock, held
  aim, client clamp. Can start with 5a. Test with a placed tethered prop and debug commands: walk past the length (it
  slips and swings back), at 0 and 200 ms; grab a locked prop with the option (comes free into your hands).
- **5c. Refuel core.** [gameplay-coder A] Pump station, holster, port plug-in and seat, handle, clip, flow, tank, auto
  shut-off, surges, brace, pop-out, spill count, pump slot, HUD line, debug commands. Needs 5a; uses 5b through the
  bridge (fallback: no tether, the hose is just drawn). Test: stage 5 tests 1, 2, 4, 8, 9.
- **5d. Departure and fuel lines.** [gameplay-coder A] Depart on the key (1 s / 3 s), close on any route, fuel bill,
  top-up, spill, rip, shuttle. Test: stage 5 tests 5, 6, 7 and the Refuel break-it cases.
- **5e. Test level, Blueprints, template.** [editor-operator] Alongside 5b-5d as each piece lands.
- **5f. Should items.** Snag wraps and the hose-walker [physics-netcode], pressure wheel and overfill [gameplay-coder],
  slippery spill [physics-netcode], holster return and the "hose left out" fee [gameplay-coder], gauge needle, dial,
  bollards, spray VFX [art-director brief, pipeline-artist].

**Stage 6: Payout**
- **6a. Run summary and payout math.** [gameplay-coder B] `UPayoutComponent`, `FRunSummary`, pay per crate, category
  subtotals, net, rating, build order, `OnRunCompleted`, next run, `PayoutStatus`, HUD fallback line. Needs 5a only;
  testable from `MissionJump Payout` before stage 5 lands (the fuel figures read zero).
- **6b. Results screen.** [gameplay-coder B] `URunResultsWidget` built in code, shown on every client, host CONTINUE,
  input mode. Test: stage 6 tests 10-14.
- **6c. Numbers.** [economy-designer] Any time after 6a.
- **6d. Should items.** Art pass of the screen (WBP restyle by editor-operator from an art-director brief, stamp
  textures by pipeline-artist), hide/show, funny stats, blame lines, quick turnaround and "By the book" bonuses,
  departure jingle [gameplay-coder].

**Must:** 5a-5e and 6a-6c (tethered nozzle, plug in, dead man's handle and clip, flow and auto shut-off, surges with
brace and pop-out, depart with the 1 s / 3 s rule, fuel lines, categorised ledger, run summary with rating, results
screen on every player, host CONTINUE). **Should:** 5f, 6d. **Could:** a thrown nozzle that seats, the home nozzle
that seats and does nothing, kinks and hose whip, arrival fuel set by the flight, a FLAWLESS stamp, a paper statement
prop, "Restart same contract", the side-gig reveal page (milestone 5).

**Smallest version worth playtesting:** 5a, 5b without snags, 5c with surges, a bare 5d (key departs, fuel bill), and
6a with the HUD line (no widget yet), in `Lvl_CargoRun` from `MissionJump Refuel`. If "carry the nozzle, plug in, lean
on the handle, shout SURGE, get sprayed" is funny with two players, the refuel works. Then 6b: if the crew reads the
bill out loud and argues about it, the payout works.

## For Jake to review

All decided by Claude while Jake was away (16 Dec 2026):
1. **The hose is a tether, not a rope:** a 12 m max-length pull on the nozzle, decided by the server, plus a cosmetic
   cable on every machine. Snags are a Should, done by wrapping round tagged posts. No physics rope.
2. **The depot nozzle is locked in its holster until Refuel;** grabbing it (and grabbing it out of the port) unlocks it
   straight into your hands.
3. **Plugging in is aim and push:** while held the nozzle points where you look; it clunks in when the spout is in a
   small cone in front of the port. Your hands are then free.
4. **The pump is a dead man's handle plus a clip:** full flow while someone holds the handle, half flow when clipped.
   This replaces the "start lever and pressure wheel" in MissionFlow for Must; the pressure wheel is a Should.
5. **Surges pop the nozzle out unless someone is bracing it.** Bracing (hold Use on the seated nozzle) has no cost.
   A pop-out sprays, spills fuel (billed) and stops the flow until someone re-plugs.
6. **Auto shut-off at 100%** in Must; overfill and the overflow gush are a Should.
7. **Refuel gets a 120 s soft pump slot** with a one-off fee, like every other timed phase.
8. **The launch key departs during Refuel** (1 s when ready, 3 s with the buzzer otherwise, never blocked). Ready =
   tank full, no nozzle in the port, everyone aboard.
9. **Fuel costs money:** what was pumped at the depot price, spills at the depot price plus cleaning, any shortfall at
   an emergency price (3x placeholder). Skipping Refuel bills the full shortfall. Driving off with the hose is the stage
   3 rip again. Players left on the berth get the existing shuttle fee.
10. **Contract pay = the crate type's delivery pay (placeholder = declared value) x a contract multiplier x the damage
    and late cuts.** Undelivered, lost and forfeited crates pay nothing; their fees are already on the ledger.
11. **Every ledger line gets a category** (Late fees, Cargo losses, Checklist consequences, Crew, Fuel, Bonuses, Other)
    so the results screen can group the bill.
12. **Net profit can go negative** and the screen says NET LOSS. Nothing carries over between runs yet.
13. **Gibby's stamp is relative to the best the run could have paid:** EXEMPLARY (85%+ and nothing lost), ADEQUATE
    (25%+), SEE ME (below, or any loss). Placeholder thresholds; the stamp has no other effect yet.
14. **The results screen is on every player at once; only the host has CONTINUE,** which completes the run and starts a
    new one with the same template. Others see "Waiting for <host>".
15. **The run summary is one replicated struct, computed from the receipt, checklist, refuel and ledger, final at
    Complete,** with a server event `OnRunCompleted` as the milestone 4 hook for the bank and progression.
16. **The results screen is built in C++ first** (works without a widget asset); the art pass is a Should.
17. **Test level:** extend `Lvl_CargoRun` with the pump station at the far corner of the depot berth.

Still open for Jake:
- **Money name:** what is the crew's team money called on the bill? (The personal wallet is Gibby Bucks; the team bank
  has no name yet.)
- **Losses between runs (milestone 4):** when money persists, can the company go into debt after a NET LOSS run, or is
  the payout floored at zero?
- **Who presses CONTINUE:** host only for now. Should the crew vote (everyone ready) once there is a contract board?
- **Rating and reputation:** should Gibby's stamp feed reputation in milestone 4, or stay a bragging-rights stamp?
- **Refuel at later destinations:** should other destinations vary the job (two-handed pumps, a fuel type to choose,
  a pump at the bottom of a ladder), or stay the same job with a different price?

## Review and playtest checklist (16 Dec 2026)

Stage status: 5a fee categories, solo timer, template data: built. 5b hose tether, grab-releases-lock, held aim: built.
5c pump station, controls, refuel component, continuous holds, Use redirect, depart: built. 5d close fees and depot
shuttle: built. 6a-6d summary, rating, bonuses: built. 6b results screen and host-only next run: built. All pending
test. Not done: `DeliveryPay` on the four crate type assets (Content), test level pump station, pump and nozzle art.

Review points still open (code, not yet fixed):
1. `DeliveryPay` is 0 in all four crate type assets. Set 350 / 600 / 950 / 1200 first or every run is a loss.
2. A bracer who disconnects mid-brace stays in the bracer list until garbage collection (the player state is gone
   before the hold ends). Check with a 3-player drop test; fix is to drop entries that are not valid, not only null.
3. Launch shake x10 makes EXEMPLARY hard (dented Fragile crate = 0.81 of best net). Economy-designer to check.
4. A surge after the handle is let go costs only the 60 cleaning fee (no litres to spill).
5. Fees and tuning are code defaults on the template, not in `Data/`.

Solo (host alone, `Lvl_CargoRun`, after signing for delivery):
- The pump readouts say TANK 25 percent, PUMP OFF. Grab the nozzle from the holster (before signing it refuses with a
  message). It points where you look. Seat it in the port: lamp goes green, thunk.
- Hold Use on the handle: tank rises 40 L/s, the lever stays down while held, releasing stops it. Clip it: 20 L/s
  hands-free. Wait for a surge warning (about 6 s): with nobody bracing the nozzle pops out, sprays, the ledger will
  show a spill line. (Solo you cannot brace and pump at once: clip the handle, then hold Use on the port.)
- Fill to full: auto shut-off, TANK FULL. Hold the launch key: 1 s, "Depart". Results screen appears with CONTINUE.
- Leave short on purpose: 3 s buzzer hold, emergency top-up line. Drive off with the nozzle in: 400 fee and a jolt.
  Leave the nozzle on the ground: 150 hose fee. Stand outside the ship at depart: 200 depot shuttle.
- Check the maths with `PayoutStatus` (pay, bonuses, fees by group, net, best possible net, stamp).
- Solo timers: the Refuel slot reads 150 s instead of 120 s.

With 2 players:
- One pumps (hold the handle), one braces (hold Use on the port or on the nozzle). Surges are braced, nozzle stays.
  The brace holder cannot also pump (one Use at a time).
- Both clients see the nozzle in the hands, the ring lamp, the tank percent, and hear the surge warning.
- The client's results screen shows the same numbers. Only the host's CONTINUE is clickable. The client presses
  nothing. Host presses CONTINUE: both screens close, a new run starts at Boarding.
- Client joins during Refuel or Payout (late join): readouts, nozzle state and the results screen match.

With lag (`Net PktLag=150 PktLoss=2` on the client):
- Grab the nozzle out of the holster and walk to the end of the hose: no snapping or rubber-banding; it slips out of
  your hands and tugs back.
- Seating by a client holder works within a second. Release the handle: the pump stops within the lag, not later.
- Client holds the handle while the host departs: the client's hold ends cleanly, no stuck "(holding)" prompt.

Try to break it:
- Throw the nozzle at the port: it must not seat. Throw it off the berth: it resets, no crash, no stuck lock.
- Disconnect a client who is holding the handle, then one who is bracing: pump stops, surges stop counting them
  (watch the bracer count in `RefuelStatus`).
- Depart with the nozzle in someone's hands, with it seated, with it holstered: one fee each (150, 400, none) and
  never both, never twice. Close by `MissionNext`, `MissionJump Payout`, timer, and depart: the fuel lines appear once.
- Press the launch key from two players at once, one releasing early. Spam CONTINUE; press `NextRun` from a client.
- Walk away from the handle, look away, die or get shuttled while holding it: the hold ends, the pump stops.
- Two players hold the handle at once, handle plus clip, brace while the surge fires.
- Get a net loss on purpose (no cargo, no fuel): results show NET LOSS in red, SEE ME.
- Reach EXEMPLARY: all crates intact, full fill, no spills, checks all signed (net 2650 of 2500).
- Press Esc, alt-tab and click on the results screen: mouse stays free, no game input leaks, input returns to normal
  when the next run starts.
