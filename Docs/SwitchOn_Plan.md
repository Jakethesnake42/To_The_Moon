# Switch-On Plan: turn on what is built, and let the crew pick the run (stages S1-S3)

**Status (25 Dec 2026): S1 and S2 built (claude/switchon-s1, cdba186), needs playtest; 4.2 (popped tie-down in the passenger level) set with S3. S3 built and placed (0e20122, e9715b6), headless test passed, needs playtest.** Owner: game-designer. Comes **straight after R3 and before the
pillbox (P1-P3)** in milestone 5 (`Docs/Roadmap.md`). Every call is **[Claude, 25 Dec 2026]** unless marked; Jake is
away, so change any. Numbers are PLACEHOLDERS for economy-designer unless they quote the built game.

Read with: `Docs/Mechanics.md` (the asteroid field, popped tie-down, mixed runs 14a-14d, the Hangar, R3),
`Docs/MixedRuns_Plan.md` ("The level"), `Docs/RewardLoop_Plan.md` (R2 Hangar, "Pillbox build spec"),
`Docs/ShipFlightDamage_Plan.md` (F4), `Docs/PassengerExtras_Plan.md` (stage 11 blowout), `Art/Audio/README.md`.

## 1. Goal

An audit found features that are built and tested but that a normal Play never reaches. Players can't feel what they
never meet. This stage switches them on, and adds the one missing piece of design that keeps half the game hidden: a
way to choose the next run.

**Player fantasy:** "We run the whole airline now." The crew stands on the Gate 3 deck, the host punches FREIGHT,
PASSENGERS or COMBO on Gibby's dispatch console, the departure board clacks over to the new contract, and the gate
rolls up on a ship that has rocks, cargo and people in it.

## 2. What the audit found (as built, 25 Dec 2026)

| # | Built feature | Why a normal Play never reaches it |
| --- | --- | --- |
| 1 | **Asteroid fields** (F4: rocks, hits, near misses, the radar threats, hazard pay, the late arrival fee, field moods) | `FAsteroidFieldSpec::bEnabled` is false by default. `DA_Mission_Passenger` and `DA_Mission_Mixed` don't turn it on, and cargo has no template asset. Only `NavField on` makes a field |
| 2 | **Popped tie-down damage** (F5.7: the first hold hit pops a tie-down; weld it back) | `bUsePoppedTieDown` is on only in `Lvl_CargoRun`, not in `Lvl_PassengerRun` |
| 3 | **Every level** | Play and packaged builds open `Lvl_FirstPerson`, the empty template level (`GameDefaultMap`, `EditorStartupMap` in `Config/DefaultEngine.ini`); the cook list names no run level |
| 4 | **Mixed runs** (14a-14d: the Turnaround, the passenger with freight, oversize luggage) | `AToTheMoonGameMode::PickAutoStartRunType` returns only Passenger or Cargo, by level. CONTINUE repeats the run type. Mixed starts only from `MissionStart Mixed`. Crews in the cargo level can also never earn passenger-run unlocks (Padded Seats) |
| 5 | **Imported sounds** | Nothing plays them: the launch rumble, crate bump, suit breath, radio crackle, the telescope, photo booth and vending machine, and a few more (S2 lists them all) |

## 3. The stages

| Stage | What | Merges without the others? |
| --- | --- | --- |
| **S1. Fields and levels** | Items 1, 2 and 3: fields on in real runs (gentler on a company's first runs), the field cleared at the Cruise limit, popped tie-downs in the passenger level, Play and packaged builds start in a run level | Yes |
| **S2. Sounds** | Item 5: hook every imported sound that nothing plays, or record why not | Yes, in parallel with S1 |
| **S3. The run picker** | Item 4: the dispatch console in the Hangar, one level for all three run types, the order new crews meet them | After S1 (it reads the field rules and the level) |

**Smallest version worth playtesting:** S1. A fresh company in a packaged build plays a passenger run with a field
and finds out what the cabin does when rocks hit during the drinks service.

## 4. S1: fields and levels

### 4.1 Asteroid fields in real runs

**What the player sees:**
- On a real run, Gibby's PA calls the "scenic asteroid area" partway through Cruise (on AUTO, about 10-30 s into it).
  Then the radar brackets, the klaxon, the hits, the near misses, the leaks and fires from hits, hazard pay on the
  statement, and the late arrival fee if they crawl.
- **Cargo Cruise goes from 45 s to 90 s** (the field's built minimum); passenger and mixed Cruise stay 120 s.
- **New this time:** on passenger and mixed runs the field overlaps the cabin work. Standing passengers (Stretch
  wants, the drinks service, the ticket check line) get knocked down by hits. Unbelted seated ones get thrown, cups go
  flying and the field moods land. **The co-op beat this makes:** the PA's field call is the cue to light FASTEN SEAT
  BELTS and get everyone seated. A crew that does that loses little; a crew mid-service gets the slapstick.

**Rules:**
- **Templates:**
  - `AsteroidField.bEnabled` is on in `DA_Mission_Passenger`, `DA_Mission_Mixed` and a new **`DA_Mission_Cargo`**.
  - `DA_Mission_Cargo` has an empty `Phases` list, so the director builds `MakeDefaultPhases(Cargo)` and no numbers
    are copied into the asset to go stale. gameplay-coder confirms an empty list falls back to the code defaults; if
    it doesn't, make it.
  - `DA_Mission_Cargo` goes in the game mode's `MissionTemplates` list.
- **Headless tests keep their timings:** in an `-unattended` process the template's field counts as off. `NavField on`
  still turns it on (the debug override wins). `NavField template` uses the template, so a test can ask for the real
  thing.
- **Gentler fields on a company's first runs:**

  | Company record | Field this run | Why |
  | --- | --- | --- |
  | `RunsCompleted` 0 (the maiden run) | **None.** The PA: "Clear skies on your maiden run, folks!" | Run 1 teaches the ship: loading, the checklist, the launch, docking, the refuel |
  | `FieldRunsCompleted` 0 or 1 | **A light field:** 4 crossers (3 small, 1 medium, no large), 3 when solo; drifters as built | No large crosser means no near-certain Heavy hit. A solo player with 3 lives meets one or two Light hits and learns the patch plate |
  | `FieldRunsCompleted` 2 or more | The template's field (8 crossers, 6 solo) | As built |

  - The record is read at MissionStart on the server. A TOTAL LOSS isn't a field run (it pays no hazard pay), so a
    crew that keeps dying stays on the light field.
  - Debug: `ttm.Field.Gentle auto|off|on` (not in Shipping).
- **The Cruise limit clears the field:**
  - Cruise can end by its time limit (4x the AUTO time) while a crawling crew is still in the field.
  - The server then passes the field at that moment: rocks cleared, the klaxon stops, nothing more can hit.
  - It also closes the stage 11 rear-door blowout window, the same as when Cruise ends by distance.
  - Hazard pay was earned at the wake and stays; the late arrival fee stands.
- **Everything else is as built:** hazard pay 100 a field leg, the late arrival fee, the field moods, junk on the
  windshield.

**Owners and files:**
- **physics-netcode:** `Hazards/AsteroidFieldComponent` (the unattended rule, the light-field spec built at
  MissionStart from the company record, passing the field at the Cruise limit) and `Flight/ShipNavComponent` (the limit
  hook).
- **gameplay-coder:** closing the blowout window at the limit (`UInFlightEventComponent`); `ttm.Field.Gentle`; the
  maiden-run PA line; the empty-`Phases` fallback if needed.
- **editor-operator:** `DA_Mission_Cargo`, the three `bEnabled` flags, the game mode list.
- **economy-designer:** the light field's numbers and its hazard pay (section 7).

### 4.2 Popped tie-downs in the passenger level

`bUsePoppedTieDown` on in `Lvl_PassengerRun`, as in `Lvl_CargoRun`.
- **editor-operator** checks the hold zone actor's popped point, the welder's 8 m reach (the F5 rule), and that the
  Quick-Ratchet's latch skips a popped point (R3 as built) in that level.
- Bags never strap, so a popped point only matters on cargo and mixed runs.

### 4.3 Start in a run level

- `GameDefaultMap` and `EditorStartupMap` become `/Game/Maps/Test/Lvl_PassengerRun` (the full ship: passengers, bags
  and crates). `ServerDefaultMap` stays.
- **The cook list** (`DefaultGame.ini`, `+MapsToCook`) names `Lvl_PassengerRun` and, until S3 lands, `Lvl_CargoRun`.
  `Lvl_FirstPerson`, `Lvl_CargoBoarding` and `Lvl_TestConsoleRunner` are not cooked.
- **Until S3, a packaged build plays passenger runs only** (the auto-start picks Passenger in that level), and cargo
  runs are reached by opening `Lvl_CargoRun` with the `open` console command. That is the interim; S3 makes all three
  run types playable in one level.
- The levels stay in `/Game/Maps/Test/` with their names. Renaming breaks every test script, and a rename to
  `Lvl_Shuttle` is left to the contract board (MixedRuns "The level").
- **Owner:** editor-operator (config, packaging, a packaged smoke test).

### 4.4 What could break (S1)

| System | Risk | Check |
| --- | --- | --- |
| **Headless suites** | A test times a 45 s cargo Cruise and now gets a field | Every suite under `Tools/Tests/` passes unchanged (the unattended rule); spot-check two that use `NavField on` |
| **Cabin work in a field** | Moods, cups, the ticket check, Stretch wants: first time together on real runs | The passenger playtest lines below; economy-designer's sims already price the field moods |
| **The Cruise limit** | The field outlives Cruise; the blowout fires during Arrival | Crawl at 40 m/s with `NavFieldGod`: at the limit the field is passed and the blowout can't fire |
| **Fuel** | 90 s cargo Cruise on AUTO runs dry (Gotcha: `Lvl_CargoRun` already needed `NavFuel 100` at 45 s) | A full AUTO cargo run on the default fuel reaches the dock; if not, physics-netcode retunes the burn, not the test |
| **Company record** | The gentle rule reads a client copy or a stale record | Server only; a fresh test save gets no field, then a light field, then the full one |
| **Packaged build** | A missing cooked asset in the run level | The packaged smoke test: a full passenger run with a field, then `open Lvl_CargoRun` and a cargo run |

## 5. S2: sounds nothing plays

**Rule:** every sound in `/Game/Audio/SFX` either plays in the game, or its row in `Art/Audio/README.md` says why
not ("Could, waits for voice chat"). The full list comes from an audit: every asset with no reference from code or a
Blueprint (**gameplay-coder**, a small editor Python or grep pass, kept in `Tools/Audio/`). The known ones:

| Sound | Hook (where, when) | Owner |
| --- | --- | --- |
| `SFX_LaunchRumble` | Loops while the launch shake runs, faded with the shake's strength; from off-block on the ground roll too (the Earth launch's felt motion) | gameplay-coder |
| `SFX_CrateBump` | `ACargoCrate` hit events below the dent threshold, gain by impact speed, at most 4 a second per crate | physics-netcode (the hit events are theirs) |
| `SFX_SuitBreath` | 2D on the wearer only, looped while outside. **Never with V5's `SFX_BreathLoop`**: the bad-air breath replaces it | gameplay-coder |
| `SFX_RadioCrackle_01-03` | No voice chat exists, so they play at the start and end of each Gibby PA line heard by a suited player outside (the PA "comes over the radio") | gameplay-coder |
| `SFX_TelescopeCoin`, `SFX_TelescopeTick`, `SFX_PhotoBooth`, `SFX_VendingUse` | When a passenger on shore leave starts that attraction point (the `Eyepiece`, `Flash`, `Button` sockets) | gameplay-coder |
| `SFX_VendingHum` | An ambient sound on each vending machine, staggered starts, volume 0.3 | editor-operator |
| `SFX_HoldDoorSlide`, `SFX_CockpitDoorSlide`, `SFX_HullBump`, `SFX_StowawayPant`, `SFX_CorridorCrackle`, the F3 loops (`SFX_LeakHiss`, `SFX_FireCrackle`, `SFX_BoxSparks`, `SFX_WeldCrackle_01-04`) | Each as its README row says, **if the audit shows it is still silent** | gameplay-coder |
| `SFX_CushionSit` (R3, imported, not played) | A passenger sitting in a padded seat (R3's Could) | gameplay-coder |

- **Mix:** none of these is louder than the PA or the klaxon. The loops stop on phase changes and mission restarts.
- **Co-op:** every sound plays on every machine from replicated state (or a cosmetic multicast where one exists). The
  suit breath is the wearer's alone.
- **Check:** a 2-player run with the audit list ticked by ear; `au.Debug.SoundCues` (or the sound debug view) shows no
  stuck loop after a mission restart.

## 6. S3: the run picker

### 6.1 One level hosts all three run types

**Yes, `Lvl_PassengerRun` can host them all, with one addition.** Since 14a it is the full ship:
- four passengers and their bags;
- three crates (C-01 Small, C-03 Fragile, C-04 Heavy);
- the six tie-downs, the hold manifest volume and CARGO STRAPS;
- the seats and SEAT BELTS;
- the depot, the Earth launch, the Hangar.

At MissionStart the ground crew hold out what a run doesn't carry: crates on a Passenger run, bags on a Cargo run. A
cargo run there today would carry three crates, where `Lvl_CargoRun` carries four.
- **The addition: put C-02 (Standard) in `Lvl_PassengerRun`, cargo runs only.** A new per-item run-type mask on
  `UCargoItemComponent` (default: by kind, as today) lets C-02 sit out passenger **and** mixed runs. That keeps the
  mixed balance (three crates) and gives cargo its four.
- **A parity check before the switch (editor-operator):** list every actor class in `Lvl_CargoRun` that
  `Lvl_PassengerRun` lacks (the popped tie-down is item 2; the rest is unknown) and copy what's missing.
- **After S3 the game is one level.** `Lvl_CargoRun` leaves the cook list and stays in the editor as the cargo
  regression level for the existing tests. Every later ship change is made once in the shipped level (MixedRuns "Why
  not a third level").

### 6.2 The Gibby Dispatch Console (what the player sees and does)

A waist-high 1960s console on the Gate 3 deck, beside the OPEN THE GATE lever.
- **Three chunky piano-key buttons**, like an old radio's presets: **FREIGHT**, **PASSENGERS** and **COMBO**. One key is
  always down.
- **Above each key, a flip card** shows the contract:
  - its name (from the template: "Gibby Freight 001", "Depot Shuttle 001", "Depot Combo 001");
  - what's aboard ("4 crates: 1 fragile, 1 heavy" / "4 passengers and their bags" / "3 crates and 4 passengers");
  - the pay;
  - crew advice;
  - "ASTEROID AREA: hazard pay" when the run will have a field.
- **The departure board** (built, `ADepartureBoard`) flips to the chosen contract: GATE 3 · DEPOT COMBO 001 ·
  BOARDING SOON.
- **Host presses a key** (Use, instant): it clunks down and the other keys pop up. The board clacks over, and the dock
  changes as the ground crew wheel crates and bags in or out (the run-type reset, below). Everyone gets the HUD line
  "Next run: Combo (Depot Combo 001). Host: hold OPEN THE GATE."
- **A client presses a key:** it doesn't move. A desk bell dings and every HUD shows "Zib would like: PASSENGERS"
  (once per player per 5 s). The host decides. That's the whole client vote, and it's enough for a small crew.
- **Solo:** you are the host.
- **A locked key** has a strip of Gibby tape across it with its unlock ("AFTER 1 RUN"), like a COMING SOON page in the
  Wish Book. Pressing it buzzes and says what unlocks it.
- **When the gate opens** the console locks (the key can't move) until the next Hangar.
- **CONTINUE** opens the Hangar with the last run's key still down. A session's first Hangar starts on the newest key
  that is unlocked (a fresh company: FREIGHT).

**What each card shows (the numbers are economy-designer's; this is what they must feel like):**

| | FREIGHT | PASSENGERS | COMBO |
| --- | --- | --- | --- |
| Pay line | "Pays up to 3,100" (the best possible gross from the template and CSV) | the same idea, fares included | the same, at the Combo Saver rate |
| Crew advice | "Any crew. Easiest solo." | "Best with 2+: someone flies, someone serves." | "Best with 3-4: the biggest job Gibby has." |
| What's aboard | crates, with Fragile and Heavy named | passengers and bags | both |
| Field | "ASTEROID AREA" when this run has one (none on a maiden run, "LIGHT" on the light field) | same | same |

The cards must make the choice readable in five seconds. **No run type should be the best pick for every crew** (see
economy-designer question 2).

### 6.3 The order new crews meet run types

| Key | Unlocks after | Why |
| --- | --- | --- |
| **FREIGHT** | Open from the start (a fresh company's only choice) | The maiden run teaches the ship without people to look after, and has no field (S1) |
| **PASSENGERS** | 1 run completed (`RunsCompleted` 1) | Passengers add moods, wants and belts: a second layer on a ship the crew now knows |
| **COMBO** | 1 passenger run completed (`PassengerRunsCompleted` 1, which counts passenger and mixed runs) | Everything at once, plus the Turnaround, the passenger with freight and oversize luggage, once both halves are known |

- **The fastest path:** run 1 freight with no field, run 2 passengers on the light field, run 3 combo. Three runs to
  meet the whole game, with the danger rising one step at a time.
- **An old save** with runs already done finds the keys open at once. The same record counters R1 keeps; no new saved
  field.
- **The ledger line** when a key opens: "NEW AT GATE 3: passenger runs!" (as the Wish Book's NEW IN THE CATALOGUE).

### 6.4 Rules

**Changing the run type in the Hangar:**
- The server re-runs the run-type part of the mission start for the new type: the template, the ground crew's hold-out
  and restore, the checklist list, the field plan, the roster setup (the roster still spawns when the gate opens, R2).
  The R2 Hangar visit is **kept**: the pending order, the returns and the bank are untouched.
- gameplay-coder builds this as `StartMission(Type, Template, bHoldInHangar)` with a "keep the Hangar visit" switch, or
  an equivalent. Never a full restart that cancels orders or ends the return window.
- **Refused:** not the host (the client "would like" bell instead), a locked key, the gate already open, inside 1 s of
  the last change (the reset settles).

**Selection by template, not by run type:**
- The server keeps the chosen **mission template** (replicated: `SelectedTemplate` on the director's Hangar state).
- The three keys map to the three templates in the game mode's list. Each template gets a few display fields:
  `ContractDisplayName` (exists), `CrewAdvice`, `AboardText`, and an unlock (`UnlockRecordKey` and `UnlockCount`, the
  catalogue's pattern).
- This is what keeps the console from being thrown away later (6.6).

**Auto-start and CONTINUE:**
- `PickAutoStartRunType` becomes: the newest unlocked key on a session's first Hangar (FREIGHT on a fresh company),
  else the last run's.
- `-unattended` and `ttm.SkipHangar 1` keep today's level rule, so the tests are unchanged.
- `MissionStart <type>` still starts any type, locks ignored (debug).

**Bought upgrades** apply on every run type as built, read live through `IsOwned`:
- Quick-Ratchet: freight and combo.
- Long-Reach Hose: all three.
- Padded Seats: passengers and combo.
- Decor: all.

**Unlock counts** are R1's: every run counts in `RunsCompleted`, passenger and combo runs in `PassengerRunsCompleted`,
field runs with hazard pay in `FieldRunsCompleted`. A crew can now reach every unlock in one level.

### 6.5 Server and client

| Piece | Server | Clients |
| --- | --- | --- |
| The chosen template, locks | Decides from the record; replicates `SelectedTemplate` and the key states | Draw the keys, cards and board from it |
| A key press | Host only; runs the run-type reset | Send the press; non-hosts get the bell and HUD line (reliable, rate-limited) |
| The dock contents | The ground crew hold-out (14a, server) | See it through `bRemovedByGroundCrew` |
| Late joiner in the Hangar | – | Sees the key down, the cards, the board and the dock as they are (no clunk replayed) |

No new saved fields. `SaveVersion` stays.

### 6.6 How it grows (R4, R5, contracts) without being thrown away

- **R4 and R5** share the deck and touch nothing here. R5's commendations can later open a key early ("Welcome
  Aboard" opens PASSENGERS).
- **Later contracts** (destinations, FreeFlight's charts, denser fields) are more mission templates. The console grows
  more keys, or a card rack replaces the keys. The server path (`SelectedTemplate`, the unlock columns, the board, the
  run-type reset in the Hangar) stays exactly as built here.
- **Not designed here:** a contract board with offers, deadlines, client names or rerolls. That is its own plan.

### 6.7 Owners and files (S3)

- **gameplay-coder:**
  - `Mission/DispatchConsole.h/.cpp` (new: `ADispatchConsole`, the keys' `IUseInteractable`, cards, bell);
  - `Mission/MissionDirectorComponent` (the Hangar run-type change that keeps the visit, `SelectedTemplate`);
  - `Mission/MissionTemplate` (display and unlock fields);
  - `ToTheMoonGameMode` (`PickAutoStartRunType`);
  - `Payout/PayoutComponent` (`TryRequestNextRun` reads the selection);
  - `Cargo/CargoItemComponent` (the run-type mask);
  - `Cargo/DepartureBoard` (the contract text); the ledger line; HUD lines.
- **art-director:** a short brief (`Docs/Art/Brief_DispatchConsole.md`): the console, three piano keys (Shuttle Orange,
  Cabin Teal, Hi-Vis caps as use targets), flip cards, the tape strip, the bell.
- **pipeline-artist:** the console meshes, the key states and the card textures (headless).
- **editor-operator:**
  - place the console in `Lvl_PassengerRun`;
  - add C-02 with its mask; do the parity check;
  - fill the templates' new fields;
  - take `Lvl_CargoRun` off the cook list;
  - run the tests and a packaged smoke test.
- **economy-designer:** the card numbers, the unlock pacing, the dominance check (section 7).
- **reviewer-qa:** review; `Docs/Mechanics.md`.

### 6.8 What could break (S3)

| System | Risk | Check |
| --- | --- | --- |
| **The Hangar visit** | A key press cancels the pending order or ends returns; a re-run reset leaves crates half-held-out | Order the lava lamp, switch run type twice, countersign: paid once; returns still offered |
| **The ground crew hold-out** | Switching runs strands a crate on the dock or a bag in the rack; C-02 shows on a combo run | Switch FREIGHT, COMBO, PASSENGERS, FREIGHT: the dock shows 4 crates / 3 crates and bags / bags / 4 crates |
| **The roster** | Passengers spawn on a switch, or twice at the gate | Switch to PASSENGERS and back in the Hangar: no one spawns until the gate opens, and only for a passenger or combo run |
| **The checklist and STRAPS** | The listed items lag the run type on a client | A client's checklist matches the host's after each switch |
| **Late joiner** | Joins between a press and the reset | Join during a switch: the dock and the key agree within a second |
| **Tests** | The auto-start rule changes for the headless suites | `-unattended` keeps the level rule; every suite passes |

## 7. For economy-designer

1. **Cards:** which number does each card show (best possible gross, a typical net, or a range), so a crew isn't
   misled? Cargo now has a 90 s Cruise and a field.
2. **No dominant run type:** with the picker, a crew will pick the best one every time. Check net per minute by crew
   size and skill: solo should lean freight, 4 should lean combo, and passengers should win somewhere. If combo wins
   everywhere, its Combo Saver rate is the knob.
3. **The light field:** 4 crossers (3 solo), no large. Hits a run, the repair bill, and whether its hazard pay should
   be the full 100 or less. Check the maiden run without a field against W1 (a first upgrade after run 1 or 2).
4. **Unlock pacing:** PASSENGERS after run 1 and COMBO after the first passenger run, against the Wish Book unlocks
   (Padded Seats after 1 passenger run: now run 3 at the earliest; the pillbox after 3 field runs: run 4 at the
   earliest, since the maiden run has no field).
5. **Fields on every run** (the sims already assume them): confirm the solo passenger losses (item 28) now that they
   are real, and whether some runs should be quiet (Jake question 1).

## 8. Test list

**S1, solo:**
- [ ] A packaged build opens `Lvl_PassengerRun` and auto-starts in the Hangar.
- [ ] A fresh test save (`ttm.Company.TestSaves 1`): run 1 has no field and the maiden-run PA line; run 2 has the
      light field (3 crossers solo, no large); run 4 has the full field.
- [ ] A cargo run (`open Lvl_CargoRun`) on AUTO: Cruise about 90 s, the field partway through, hazard pay on the
      statement, enough fuel to dock.
- [ ] Crawl through the field at 40 m/s until the Cruise limit: the field clears at the limit, no hit afterwards, no
      blowout in Arrival, the late fee billed.
- [ ] A hold hit in `Lvl_PassengerRun` on a mixed run pops a tie-down; weld it back.
- [ ] Every headless suite passes with no script change.

**S1, 2+ players (listen server + 1 client, then 100 ms / 2 % and 200 ms / 2 %):**
- [ ] A passenger run with a field during the drinks service: cups, standing passengers and moods behave the same
      on both screens.
- [ ] The client is in the cabin when the field passes at the Cruise limit: rocks vanish on both at once.

**S2:**
- [ ] The audit list ticked by ear in a 2-player run; the suit breath only on the wearer; no loop left after
      `MissionStart`.

**S3, solo:**
- [ ] A fresh company: only FREIGHT, the others taped. After run 1: PASSENGERS opens with the ledger line. After the
      passenger run: COMBO opens.
- [ ] Switch keys in the Hangar: the board, the cards and the dock change each time; then a full combo run in
      `Lvl_PassengerRun` with the Turnaround.
- [ ] A freight run in `Lvl_PassengerRun`: four crates (C-02 there), no bags, no SEAT BELTS, CARGO STRAPS listed.

**S3, 2+ players:**
- [ ] The client presses PASSENGERS: no change, the bell, "Zib would like: PASSENGERS" on both HUDs. The host
      presses it: everyone sees the switch.
- [ ] A pending lava-lamp order survives two switches and is countersigned once.
- [ ] A late joiner in the Hangar sees the key down and the right dock; one joining after the gate sees the run.
- [ ] CONTINUE: the next Hangar has last run's key down.

### S1 and S2 playtest checklist (reviewer-qa, 25 Dec 2026)

Set `ttm.Company.TestSaves 1` first. Use `ttm.HazardPayTest` only through its script.

Covered by the headless scripts (no picture, no sound; `field_headless.sh`, `hazard_pay_headless.sh`): field kind for each record and the crossers in it, solo and 2-player (no lag by default); the maiden line once and the field call once per field run; the field passed at the Cruise limit, no later hits, the blowout skipped; a full-field AUTO cargo run docking on default fuel; hazard pay 0, 40, 40, 100, 0 through real statements.

Solo:
- [ ] A packaged build opens `Lvl_PassengerRun` in the Hangar; a passenger run with a field, then a freight run picked on the console. Nothing missing or silent.
- [ ] Fresh company: maiden line and no field on run 1, light field on runs 2 and 3, full on run 4.
- [ ] Crawl at 40 m/s to the real Cruise limit (about 6 minutes, no cvar): field clears, late fee billed, no blowout.
- [ ] Mixed run, hit the hold: a tie-down pops and welds back (after 4.2 is set).
- [ ] Every other script under `Tools/Tests/` still passes unchanged.

2 players (then 100 ms and 200 ms with 2% loss):
- [ ] A passenger run with a field during the drinks service: cups, knock-downs and moods match on both screens.
- [ ] Client in the cabin as the field passes at the limit: rocks vanish on both.
- [ ] Join late during a field: same rocks as the host, no replayed maiden line or one-shot sounds.
- [ ] Tick by ear: rumble, crate bump, suit breath (wearer only), radio squelch (outside player only), telescope, vending, booth, cushion, plip, squeal, ring catch.

Try to break it:
- [ ] `MissionStart` during the takeoff roll, while someone is outside, and while a passenger is at the telescope: no loop left.
- [ ] Disconnect or black out while outside: the breath stops.
- [ ] Carry a passenger away from the telescope: the ticking stops.
- [ ] Shake a full hold (launch with loose crates): bumps do not turn into a roar, no network hitch.
- [ ] `ttm.Field.Gentle` and `NavField` while a field is awake: the field does not change under you.
- [ ] Finish a run as a TOTAL LOSS on the light field: the next field is still light.

### S3 playtest checklist (reviewer-qa, 27 Dec 2026)

Templates filled, console and C-02 placed, `dispatch_headless.sh` passed (27 Dec, e9715b6).

Solo:
- [ ] Fresh company: the session starts on FREIGHT; PASSENGERS and COMBO buzz and say what opens them.
- [ ] After one run, "NEW AT GATE 3: passenger runs!" and the key opens; after a passenger run, COMBO.
- [ ] FREIGHT, COMBO, PASSENGERS, FREIGHT: the dock shows 4 crates / 3 crates and bags / bags / 4 crates. Nothing floats, falls or is left behind.
- [ ] Each card reads clearly from the deck; the pay matches what a perfect run pays.
- [ ] Order from the Wish Book, change run, open the gate: the order arrives and the bank is charged once.
- [ ] A passenger run chosen at the console boards one roster; its launch, checklist and payout are that run's.
- [ ] The console stands flat, clear of the lever, the rail, the departure board and the lounge corridor; you can walk the corridor and the staff door.
- [ ] Pick each run: the blue border and lamp move to it with no card flip, on the host's and a client's screen; all text is readable and unclipped.
- [ ] A hold hit on a run in `Lvl_PassengerRun` pops a tie-down; weld it back.

2 players:
- [ ] The client presses: bell and "would like" on both screens, nothing moves. Spam it: one notice per 5 s.
- [ ] The host changes the run while the client stands among the crates, walks into them, or presses E on one: the client sees the same crates vanish and return, in the right places.
- [ ] A client joins after a change: same key down, same cards, board and dock, with no clunk, flip or clack on joining.
- [ ] Both Next run HUD lines read right (host: change it; client: suggest).

With lag (`Net PktLag=150`, `Net PktLoss=2`):
- [ ] Changes reach the client's cards, board and dock together within a moment; no crate hangs in mid-air or stays solid while hidden.

Try to break it:
- [ ] Client presses a key in the same moment the host finishes OPEN THE GATE; host starts holding the lever and then presses a key.
- [ ] Alternate COMBO and FREIGHT as fast as allowed: one oversize item on COMBO (it can reroll), never two, no crates under the deck.
- [ ] Change run while wearing a suit, holding a welder, pushing the cart or holding the fuel nozzle: everything goes home cleanly.
- [ ] Client disconnects just after ringing; host presses a key while the client is still loading in.
- [ ] Packaged build: cards, header font, tape, lamps and the three sounds present; `Content/Legal/ThirdPartyNotices.txt` is in the build folder.

### Knocked-out bodies playtest checklist (reviewer-qa, 27 Dec 2026)

`Blackout`, `Kill`, `Revive` on a named player. Watch the body on the faller's screen, the host's and a third player's.

Solo:
- [ ] Black out standing, sprinting, crouching and jumping: the body ends on its back or side, not kneeling or on its face, and stops twitching within a few seconds.
- [ ] Black out against a wall, on a seat, across a crate and on luggage: no endless shaking; it comes to rest.
- [ ] Set a carried body down, and toss it: note if it stays face down (the roll only runs for the first 4 s of a ragdoll).

3 players (host, A who blacks out, B who watches), then again with `Net PktLag=200`, `Net PktLoss=2` on A, then on B:
- [ ] A sprints and blacks out: on all three screens the body goes down where A stopped, within half a second, without sitting up, sliding or being dragged.
- [ ] A crouching when it hits: the same.
- [ ] B joins after A is already down: the body is lying, in the right place (note if it visibly falls again).
- [ ] Two or three down at once in the hold: no frame drop, all come to rest.

Try to break it:
- [ ] In the first half second: pick the body up, revive it, kill it, open the airlock around it.
- [ ] Revive and black out again at once: the second fall looks like the first.
- [ ] A disconnects while limp, and in the first half second of going limp.
- [ ] Black out on the moving ship, in a jolt, and outside: nothing stretches or flies off.
- [ ] After a respawn with `Net PktLag=100`, `Net PktLoss=2`, A walks off at once: no snap back. Repeat 10 times.
- [ ] Kill A, then start a new mission (or `Revive`) within a second, while A holds W: A can still move on the host's screen afterwards.
- [ ] A has been in the body for about a minute (under two) before that: same check (a stuck server copy would last about as long as A had been in the body).
- [ ] A joins while B's body is already down (open floor, against a wall, between crates): it appears lying, without a second fall, shaking or passing through a wall. Also with two bodies down.
- [ ] The same with the body in a doorway, or pressed against a thin wall or door: no part of it shows on the other side.
- [ ] With `Net PktLag=500`, A is killed and revived at once, several times: A can always walk on the host's screen within 2 s.
- [ ] A dies with the body far from the living crew (adrift outside, over 150 m from whoever A watches, for 10 s), then a new mission puts A back in it: A can walk on the host's screen.
- [ ] Join a host that is still loading or stuttering, then die and be revived: A can walk on the host's screen.
- [ ] Lying bodies: hands and head come to rest without sliding, and nothing falls in slow motion.

## 9. Playtest checklist (Jake's crew, after S3)

- [ ] A new company in a packaged build: did the first three runs (freight, passengers, combo) feel like a ramp, or
      did the locks get in the way?
- [ ] Did anyone read the cards before choosing? Did the crew argue (in a fun way) over which key to press?
- [ ] The first real asteroid field during a passenger run: did anyone think of the seat belt sign? Funny chaos, or
      just punishing?
- [ ] Solo on the light field: manageable with 3 lives? On the full field later?
- [ ] Cargo runs at 90 s Cruise: too long with nothing to do between the field and the dock?
- [ ] Which sounds were noticed? Any too loud or repetitive (the crate bump, the vending hum)?

## 10. Open questions for Jake

1. **Should every run have an asteroid field** (after the maiden run and the two light ones)? It is what the sims, the
   hazard pay and the pillbox assume. The alternative is a field on most runs, with quiet runs between. Default here:
   every run.
2. **Locking run types at first** (freight only on run 1, combo after a passenger run): a gentle ramp, or should a new
   crew be free to pick anything with a "recommended" sticker instead?

## Design calls (25 Dec 2026, Claude while Jake was away; change any)

1. A switch-on stage after R3 and before the pillbox: S1 fields and levels, S2 sounds, S3 the run picker. S1 and S2
   merge without S3.
2. Fields on in all three templates (a fresh `DA_Mission_Cargo` with empty `Phases`), off in `-unattended` runs unless
   a debug command asks.
3. No field on a company's maiden run; a light field (4 crossers, 3 solo, no large) until 2 field runs are banked.
4. The Cruise time limit passes the field and closes the blowout window; hazard pay stays, the late fee stands.
5. Play, the editor and packaged builds start in `Lvl_PassengerRun`; after S3 it is the only shipped level, with C-02
   added for freight runs; `Lvl_CargoRun` stays as a test level.
6. The run picker is a physical dispatch console with three piano keys beside the gate lever. The host presses;
   clients ring a "would like" bell; the board and the dock show the choice.
7. The choice is a mission template, with display and unlock fields on the template, so later contracts add templates
   instead of replacing the console.
8. FREIGHT first, PASSENGERS after 1 run, COMBO after 1 passenger run; old saves find them open.
9. Every imported sound plays or has a written reason; the radio crackle frames the PA for suited players outside; the
   suit breath gives way to V5's bad-air breath.
10. The field starts 2,800 m into Cruise in all three templates (`FieldStartM`, set by
    `Tools/Tests/mission/s1_make_templates.py`; the code default 1,200 stays for the F4 tests). At 1,200 the rocks woke
    1.7 s into Cruise, so Gibby's field call came as Cruise began; at 2,800 they wake about 15 s in on AUTO, reach the
    ship at 23 s and are passed at about 46 s, inside the cargo 90 s and passenger 120 s legs. The maiden-run line
    (12 s in) only plays on a run with no field, so the two never meet [Claude, 25 Dec 2026].

### S3 build calls (gameplay-coder, 27 Dec 2026; change any)

11. Each key's Use target is its own small replicated actor (`ADispatchKeyTarget`, spawned by the console on the
    server at the `Use_n` socket), because the Use trace and `ServerBeginUse` address actors, not components
    [Claude, 27 Dec 2026].
12. The locks are worked out on every machine from the replicated company record (the Wish Book's way); the chosen
    key from the director's replicated `SelectedTemplate`. No new saved or replicated key state [Claude, 27 Dec 2026].
13. A template with an empty card field uses the run type's default text (the same text `s3_fill_templates.py` writes),
    so the console reads right before the templates are filled [Claude, 27 Dec 2026].
14. The departure board in the Hangar reads GATE 3 CLOSED / the contract / BOARDING SOON, three flip clacks on a
    change, none on joining [Claude, 27 Dec 2026].
15. "NEW AT GATE 3: passenger runs!" is a `[Company]` notice on every HUD when a key opens (same company, locked to
    open), not a statement line [Claude, 27 Dec 2026].
16. The session-start rule (the newest open key) only applies where the level has a console and the Hangar is on;
    otherwise the level rule stands, so `-unattended`, `ttm.SkipHangar 1` and `Lvl_CargoRun` are unchanged. CONTINUE
    reuses the last run's type through `TryRequestNextRun`, unchanged [Claude, 27 Dec 2026].
17. The pay line is the statement's best gross worked out from the level's crates and the template (per line rounding,
    as `UPayoutComponent` builds it): FREIGHT 3,100, PASSENGERS 3,100, COMBO 5,102 (the planned 5,100 is rounded per
    line). The solo combo contract (3,135) is not built (MixedRuns "Not built: the solo contract"), so solo shows the
    crew figure [Claude, 27 Dec 2026].
18. S3 polish (art Review 2): the console stands at **(-316, 880, 35)**, yaw -90, not the brief's (-440, 880). In
    Lvl_PassengerRun the brief's spot is inside the lounge staff corridor (`SM_Lounge_Corridor`, X -610 to -420, with
    collision), in front of `LG_StaffDoor`, with `LG_MopBucket` inside the cabinet. At -316 the cabinet's box (X -401.5
    to -250.6) clears the corridor by 18.5 cm, the lever's post by 18.6 cm (the handle swings along Y, 37 cm off) and
    the rail line by 59.6 cm; the lever is still on the host's left, about 1.1 m away [Claude, 27 Dec 2026].
19. Card text: the run type in `Font_Dispatch_Header` (offline Roboto Bold) at its native size (cap 78 px = 3.9 cm, so
    it stays crisp, against the brief's 4.2 cm); every other row in the engine's runtime Roboto, rasterised at its own
    size: Bold for the contract name, the pay and the field band, Regular for the body, the COMING SOON banner and the
    unlock line (in Bold those two do not fit their boxes at 80 %). The banner's cap is 1.8 cm (brief: 2.0): at 2.0 it
    needs 650 px of a 608 px box even at 80 % [Claude, 27 Dec 2026].
20. Card brightness 2.1 selected, 0.86 unselected, 0.6 locked, measured in the rendered shots
    (`Tools/Tests/mission/dispatch_greys.py`): 229-234 / 202-209 / 169-174, text cores 8-58. The brightness scales the
    whole card, so the chosen card's header band and Hazard Red band read lighter than their swatches too (art-director
    to judge). The selected card's Signal Blue border is drawn into its texture; a selection change redraws the card in
    place with no flip (the flip stays for content changes), on every machine from the replicated selection
    [Claude, 27 Dec 2026].
21. S3-M1 (art Review 3): the state's brightness lifts only the paper. Each card has a second render target, an R8
    paper mask the card's size (1 paper, 0 on the header band, the field band and the Signal Blue border), drawn with
    opaque rects in the same pass; `M_DispatchCard` emissive = Card x `EyeAdaptationInverse` x
    `lerp(BandBrightness 0.86, Brightness, Mask.R)`. A separate mask rather than the card target's alpha: canvas text
    blended over a band would write its coverage into the alpha and lift a fringe round the band text. A locked card's
    Regolith header now also sits at 0.86 (about 180 grey over a 169 face). Lvl_CargoRun is off `MapsToCook` (6.7):
    only test code loads it, and the map stays for the tests [Claude, 27 Dec 2026].
