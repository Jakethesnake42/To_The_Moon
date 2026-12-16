# Pre-flight Checks Plan (milestone 3, stage 3: the pre-flight checklist)

**Status: built, pending test (16 Dec 2026).** Stages 3a-3d are in code; reviewed by reviewer-qa, editor-operator test pending (see "Review and playtest checklist" at the end). Originally written as a spec. Expands stage 3 of `Docs/MissionFlow_Plan.md` (section 2 Pre-flight
checks, section 3 Launch, section 6 events, Build stages). Builds on stage 2 as built (`Docs/CargoBoarding_Plan.md`,
`Docs/Mechanics.md`: mission director, grab/carry, manifest, Ready button, `IUseInteractable` hold-to-use).

Jake was away and asked Claude to make the design calls. Every call he has not made himself is marked
**[Claude, 16 Dec 2026]** = "Decided by Claude while Jake was away (16 Dec 2026)". The list is repeated under
"For Jake to review" at the end. All numbers are placeholders: money for economy-designer, forces and masses for
physics-netcode.

## Goal and player fantasy

The crates are in. Now the crew has to make the ship safe to throw at the sky: shut and latch the cargo door, strap
every crate to the floor, park and clamp the cart, unplug the fuel hose, switch the gyro on. Each job has a big
Hi-Vis check button beside it that you stamp when it's done, and nothing stops you stamping it when it isn't.

The fantasy: "Door?" "Check!" (It wasn't.) Twenty seconds into the cruise the cargo door bangs open and the fragile
crate slides out into space. The game knew all along.

The lesson the numbers must teach: **doing every check, even late, is always cheaper than skipping one.** The
checks themselves cost nothing; the consequences do.

## How it plays (2 players, cargo run "Depot Run 001")

1. Someone holds the Ready to Launch button (stage 2). The phase becomes **Pre-flight Checks**; a 90 s soft "launch
   slot" timer starts **[Claude, 16 Dec 2026]**. The HUD shows `Checklist 0/5 signed | Launch slot 1:30`.
2. Five jobs are spread around the ship, each with a labelled check button next to it (Hi-Vis cap = not signed):
   - **FUEL HOSE** (outside, on the dock): the ground crew left the nozzle plugged into the hull. Hold Use on the
     port for 1 s; the nozzle pops out and drops on the dock.
   - **CARGO STRAPS** (hold): push each crate next to a floor tie-down point and hold Use on the point for 1.5 s.
     A Hi-Vis strap snaps over the crate; it is now bolted down.
   - **CART CLAMP** (hold): the hold cart was left by the door, in the way. Push it into its painted bay, hold Use
     on the clamp lever for 1 s.
   - **CARGO DOOR** (hold, at the dock door): press the door button (the door slides shut), then hold Use on the
     latch lever for 1.5 s. Do the fuel hose first, or someone gets shut outside.
   - **GYRO** (cockpit): flip the gyro stabiliser toggle on.
3. After doing a job (or not), a crew member presses that job's check button. The cap turns green for everyone. It
   turns green whether or not the job was done: the button records a signature, not the truth.
4. The pilot holds Use on the **launch key** in the cockpit. With all five buttons green it turns in 1 s. With any
   button not green it still turns, but takes 3 s while a buzzer sounds ("Launch with 2 unsigned").
5. **Launch** (12 s): the dock vanishes from outside the door, stars appear, every screen shakes, and everything not
   strapped down slides toward the cargo door and bounces around. Then the director moves to **Cruise** by itself.
6. **Cruise**: quiet, until a skipped check catches up (for example, 8 s in, an unlatched door bangs open and the
   hold starts emptying into space). The crew can still fix things in flight.
7. A results line shows on the HUD from the end of Launch: `Checks skipped: 2 (1 faked) | consequences: 2`. Fees are
   in the ledger (`MissionStatus`) and later on the payout screen (stage 6).

## Decisions

### 1. The checklist items (cargo run)

Five items **[Claude, 16 Dec 2026]**. An item is in the mission only if its actors are in the level, so a level or
ship variant can carry fewer.

| # | Item (button label) | Station | The physical job | The truth the server reads | Scope |
| --- | --- | --- | --- | --- | --- |
| 1 | CARGO DOOR | Hold, dock door | Door button (instant): door leaf slides shut in 1.5 s. Latch lever (hold 1.5 s): lever travels, door locks. Latch only works on a closed door; the door button is refused while latched ("Unlatch first"). | Door closed AND latched | Must |
| 2 | CARGO STRAPS | Hold, mid-ship wall | Move each crate beside a tie-down point; hold Use on the point (1.5 s) to strap the nearest crate. Use again (1 s) to unstrap. | Every crate that is aboard on the frozen manifest (not lost) is strapped. No crates aboard = true. | Must |
| 3 | CART CLAMP | Hold, cart bay | Push the cart into the bay; hold Use on the clamp lever (1 s). Clamp on with the cart in the bay locks it. Clamp on with no cart in the bay locks nothing. | Clamp on AND the cart is locked in the bay | Must |
| 4 | GYRO | Cockpit console | Flip the gyro toggle (instant). | Toggle on | Must |
| 5 | FUEL HOSE | Dock, by the hull port | Hold Use on the fuel port (1 s): the nozzle unplugs and pops out onto the dock. | Nozzle not plugged in | Should |

Why these: three are in the hold (the Loadmaster's side), one in the cockpit (the Pilot's), one outside (forces a
trip out before the door shuts). Every one uses the kit (`Art/FirstPlayable/README.md`): door leaf and bulkhead,
lever, toggle, buttons, launch key, console, fuel pump, nozzle and port. The only new object is the cart (see
Content needed).

No two-person items in this stage **[Claude, 16 Dec 2026]**: they are a Should in MissionFlow and would need a
second hold-to-use rule. Later candidate: the latch needs a second hand while the draft is blowing (item 1).

### 2. Straps are folded into this stage (was stage 2f)

**[Claude, 16 Dec 2026]** The straps item is the heart of the checklist and launch shake has nothing to test
against without it, so 2f becomes part of stage 3. The smallest strap that works:

- **Tie-down points, not ropes.** A tie-down point is a fixed actor on the hold floor beside the modelled D-rings
  (6 in the test hold, 3 per side, more points than crates, so the job is moving crates to them).
- **Strapping:** hold Use on a point for 1.5 s. The server picks the nearest crate whose centre is within 1.6 m of
  the point that is: on the manifest and aboard, not held, not already strapped, moving slower than 20 cm/s.
  Refusals go to the player's console: "No crate close enough", "Someone is holding it", "Let it settle", "This
  point is in use".
- **What strapped means (physics-netcode):** the crate is locked where it stands. It ignores launch shake, draft,
  kicks and player shoves, and cannot be grabbed ("Strapped down"). Unstrapping releases it where it is, with no
  jump. Suggested build: stop simulating and hold the current transform, with a replicated flag; physics-netcode
  decides.
- **Visual:** a Hi-Vis band stretched from the point over the crate's top (a scaled mesh, cosmetic, placed on
  every machine from the replicated "strapped crate" on the point).
- **One point, one crate.** A crate stacked on a strapped crate is not strapped; it needs its own point in reach.
  Sloppy stacks stay part of the fun.
- The same lock is used by the cart clamp and by the plugged-in fuel nozzle, so physics-netcode builds one
  "secured" switch for all three.

### 3. Signed, faked, skipped: how the server knows the truth

- **The check button records a signature, not the truth.** Pressing it (instant Use) during Pre-flight Checks lights
  it green for everyone and stores who pressed it and whether the item was true at that moment. A lit button
  cannot be un-pressed **[Claude, 16 Dec 2026]**. Nothing on the button or the HUD shows the truth. You find out
  by looking (the door is visibly open, a crate has no strap) or by flying.
- **The server reads the truth from the world**, never from the button: door state, strapped flags on aboard crates,
  clamp and cart lock, toggle state, nozzle plug state. All of it is server state that already replicates for
  visuals.
- **The snapshot.** The truth that counts is read once, when the crew leaves Pre-flight Checks by any route (launch
  key, `MissionNext`, `MissionJump`), or on first entering Launch if Pre-flight Checks was jumped over. Once per
  mission, like the manifest freeze. Each item gets one outcome:

  | Outcome | Signed? | True at snapshot? | Consequence armed? | Results |
  | --- | --- | --- | --- | --- |
  | Done | yes | yes | no | - |
  | Done, not signed | no | yes | no | Counts as done ("forgot the paperwork") |
  | Faked | yes, and false when signed | no | yes | Skipped, faked |
  | Came undone | yes, and true when signed | no | yes | Skipped (not faked: someone undid it later) |
  | Skipped | no | no | yes | Skipped |

- **The physics decides, the paperwork only blames.** Consequences come from the truth alone. The signature only
  changes (a) how long the launch key takes and (b) the results and blame lines. **[Claude, 16 Dec 2026]**
- **Fixed in flight.** An armed consequence checks the truth again when it fires. If the crew fixed it after
  launch (latched the door, clamped the cart), it fizzles: no event, no fee, results say "fixed in flight".
- **Blame (Should):** `ChecklistStatus` and later the payout screen name the signer: "CARGO DOOR: signed by
  <name>. It wasn't latched." This is the "game remembers who skipped which" from MissionFlow, and a hook for side
  gigs and pranks later.

### 4. Reading the checklist (2 players and solo)

- **Must, for now:** each check button has a text label (TextRender, all caps) and its own lamp (the cap: Hi-Vis =
  unsigned, swapped to the green cap = signed). The HUD gets a debug checklist line for every player during
  Pre-flight Checks and Launch: `Checklist 3/5 signed | DOOR - | STRAPS ok | CART - | GYRO ok | HOSE ok`. It shows
  signatures only, never truth.
- **Should:** a check board in the cockpit: five lamps with labels beside the launch key, mirroring the buttons, so
  the pilot can read the list aloud and call "Straps?" over voice.
- **Could (later):** the 0.5 kg clipboard from MissionFlow, readable when held, that can be dropped and lost. It
  replaces the HUD line when the debug HUD goes.
- **2 players:** the natural split is Pilot (cockpit: gyro, the board, the key; reads and calls) and Loadmaster
  (hold: straps, cart, door; dock: hose). The pilot comes back to help strap, because three crates take time.
- **1 player:** the same five items; the player runs the circuit alone. No item needs two people, so nothing
  blocks. The 90 s slot is tight solo; it is soft, so going over costs one fee.
- **4 players:** one per area (dock, hold straps, hold door and cart, cockpit). More crates later means more
  straps.
- **Join late:** a late joiner sees every signed lamp and the HUD line (replicated). After Launch, late joiners spawn
  at the crew-quarters point inside the ship, never on the (hidden) dock. **Drop out:** signatures stay (with the
  leaver's name); straps they made stay; a hold on a lever or key is let go.

### 5. What ends Pre-flight Checks, and the minimal Launch

- **The launch key ends Pre-flight Checks** (any crew member; the pilot by habit) **[Claude, 16 Dec 2026]**. Hold
  Use: 1 s if all buttons are green, 3 s with a buzzer if any are not. The key turns 90 degrees while held (cosmetic,
  replicated pressed state like the Ready button). Refused outside Pre-flight Checks with a `[Mission]` message.
  The required time is read on the server when the hold starts; the client bar uses the same replicated lamps.
- **Launch slot timer:** Pre-flight Checks gets a 90 s soft timer with a one-time late fee (placeholder 300)
  **[Claude, 16 Dec 2026]**. Without a timer nobody is ever tempted to fake a check. Set in the Cargo template and
  the built-in fallback (`MakeDefaultPhases`).
- **Entering Launch (server, in this order):**
  1. Snapshot the checklist (if not done) and arm the consequences.
  2. Existing: remove forfeited crates.
  3. **Ground crew sweep:** loose physics props whose centre is outside the ship's interior volume are removed (the
     dropped nozzle on the dock, anything thrown off the dock). Players outside the ship are moved to the
     crew-quarters point with a fee line "Ground crew shuttle: <name>" (placeholder 100) **[Claude, 16 Dec 2026]**.
  4. **Exterior switch:** actors tagged `ShipExterior_Dock` (dock, pump, dock clock, dock-side button) are hidden
     with collision off; actors tagged `ShipExterior_Space` (a dark starfield card outside the door) are shown; the
     pawn blocker just outside the doorway turns on, so no player can walk out into space. Entering Arrival flips it
     back (hook for stage 4).
  5. Start the launch shake; start a 12 s Launch timer (16 s if the gyro item is false).
- **Launch shake** (physics-netcode tunes; placeholders):
  - 0-2 s ignition rumble: small jolts, light aft push. 2-10 s main burn: steady aft acceleration about 0.35 g
    toward the cargo door end of the ship (the ship's "down" while climbing) plus a random jolt every 0.3-0.7 s of
    about 40-120 cm/s, mostly sideways with a little hop. 10-12 s taper.
  - Applied as acceleration (mass-independent), to every simulating, unsecured physics body whose centre is inside
    the ship's interior volume. Held crates may get less (the holder's spring fights it); physics-netcode's call.
  - **Players (Must):** a camera shake on every client, driven by a replicated shake state (server start time,
    duration, intensity), so all screens shake together. **Players (Should):** an aft lean and stagger applied in
    the predicted character move (same pattern as carry speed, see `Docs/Gotchas.md`), never by writing movement
    values from the server.
  - Gyro off: intensity x2 and the main burn 4 s longer.
- **Launch → Cruise:** when the Launch timer ends, the launch sequence calls `AdvancePhase`. `MissionNext` during
  Launch cuts the shake short and does the same end-of-launch bookkeeping.
- **Out of scope here** (full launch ritual, later): switches in order, throttle hold, engineer gauge callout, jump
  seats.

### 6. The seeded consequences

Each false item arms exactly one consequence. Lost delivery pay for anything that leaves the ship comes on top at
Payout (stage 6).

| Item false at snapshot | When | What physically happens | Fee (placeholder, `RecordFee`) | Counts as a consequence when |
| --- | --- | --- | --- | --- |
| FUEL HOSE still plugged | Launch, T+0 | Loud rip and clang at the port, a camera jolt for everyone, the nozzle is gone (ground crew sweep). Could: fuel spray VFX at the port. | "Ripped the fuel hose off the pump (ground crew bill)" 400 | Always |
| GYRO off | Whole Launch | Shake x2, main burn +4 s: more sliding, more chaos. | "Rough ride: hull stress inspection" 250 | Always |
| CART not clamped | Launch T+2 s; then Cruise | An extra aft kick (about 300 cm/s along the hold) on top of the shake: the cart rolls down the hold into crates, crew and the door. In Cruise, a sway kick (about 150 cm/s, alternating nose/aft) every 10 s until it is clamped. | "Runaway cart: dents and scuffs" 200, once | Always (fizzles if clamped before T+2 s) |
| CARGO STRAPS (any aboard crate loose) | Whole Launch | Loose crates slide aft and bounce; they pile against the door. | "Load shifted in launch: <id>" 100 per loose crate that ended Launch more than 100 cm from where it started | At least one crate shifted. A loose crate that happened not to move is "got away with it". |
| CARGO DOOR open at launch | From Launch T+0 | The doorway is open to space: a steady outward draft plus the aft push sends loose things out the door. | "Cargo door open in flight" 150, plus lost-overboard lines | Always |
| CARGO DOOR closed but not latched | Cruise T+8 s (or at once if the crew leaves Cruise first) | Bang: the door slides open in 0.3 s, klaxon, red lamp. A strong draft toward the doorway for 3 s, then a weak draft until the door is shut. | "Cargo door popped in flight" 150, plus lost-overboard lines | Always (fizzles if latched before it fires) |

- **Draft** (physics-netcode tunes): acceleration toward the doorway on unsecured bodies in the ship volume; strong
  burst about 1.2 g for 3 s, then about 0.25 g, both fading with distance from the door. Players: camera shake and
  wind sound (Must); a pull in the predicted move (Should). The draft stops when the door closes. Closing it is the
  in-flight fix: door button (the leaf slides shut in 2 s against the wind), then latch.
- **Lost overboard:** an exterior volume outside the doorway. Any manifest crate or prop whose centre enters it during
  Launch, Cruise or In-flight Events is removed (same removal as forfeits), marked Lost on the manifest, and gets a
  fee line "Lost overboard: C-02 Standard" (placeholder = the crate's declared value; the cart 500). The manifest line
  shows `Lost: C-02`.
- **Why the combinations matter:** straps protect against the door. Unlatched door + strapped crates = a bang, a
  draft and a lost cart at worst. Unlatched door + loose crates = the whole load sliding out the back. That
  combination is the moment the playtest is for.
- **Results line** (HUD, from the end of Launch until the mission restarts):
  `Checks skipped: 2 (1 faked) | consequences: 2 | fixed in flight: 0`. Skipped counts Faked, Came undone and
  Skipped. `ChecklistStatus` prints the full table: item, signed by, true when signed, true at snapshot, outcome,
  consequence state (none / armed / fired / fizzled / got away with it), fees. The payout screen (stage 6) reads the
  same replicated data.
- **How the fees should feel (economy-designer):** any single consequence costs more than the launch-slot late fee,
  so "late but thorough" always beats "on time and sloppy". The door with loose cargo should be the most expensive
  mistake in the mission. Gyro and cart are cheap nuisances; the hose is a mid-size "how did you not notice" bill.
  Taxi fee: small and silly.

### 7. Mission restart

`MissionStart` resets everything: door open and unlatched, all crates unstrapped (crate reset also unsecures), cart
back to its placed spot unclamped, nozzle back in the port and secured, gyro off, key back, buttons unsigned,
exterior back to the dock, shake and draft stopped, consequences cleared. Per-mission state is reset in
`OnMissionStarted`, not on entering a phase (`Docs/Gotchas.md`).

## Server / client split

| Piece | Runs on | Notes |
| --- | --- | --- |
| Check button press, launch key, door button, latch, tie-down, clamp, gyro, port | Client Use input, existing Server RPCs | Server validates phase, reach, state (existing `IUseInteractable` flow and client-measured hold time) |
| Signatures, signer, truth at sign | Server | Replicated on the checklist component (game state) |
| Item truth | Server reads world state | The same state replicates for visuals (door, straps, clamp, toggle, nozzle) |
| Snapshot, outcomes, arming, firing, fizzling, fees | Server | Results replicated; fees via existing ledger |
| Door leaf movement | Server state, replicated; both sides move the kinematic leaf from it | Kinematic leaf pushes crates on the server |
| Secured lock (straps, clamp, nozzle) | Server, replicated flag | Clients mirror the lock and snap to the server transform |
| Strap band visuals, button caps, key turn, lever positions | Each machine from replicated state | Cosmetic |
| Launch shake, draft, kicks on bodies | Server | Bodies replicate as now |
| Camera shake | Each client, from the replicated shake state | Cosmetic, in sync within a ping |
| Player lean or pull (Should) | Predicted character move on server and owning client | Same pattern as carry speed |
| Exterior switch, pawn blocker, ground crew sweep, taxi | Server; hidden/shown state replicated | Late joiners get the current state |
| Lost overboard check | Server, 4 Hz during flight phases | Manifest replicated |
| HUD lines | Each client from replicated state | Debug lines, compiled out of Shipping |

## Controls

No new inputs. Everything is the existing Use (E / gamepad face button left), instant or held, and Grab for pushing
crates and the cart.

| Thing | Use | Hold |
| --- | --- | --- |
| Check button | instant | - |
| Door button (inside and outside the door) | instant toggle | - |
| Latch lever | toggle | 1.5 s |
| Tie-down point | strap / unstrap | 1.5 s / 1 s |
| Cart clamp lever | toggle | 1 s |
| Gyro toggle | instant toggle | - |
| Fuel port | unplug | 1 s |
| Launch key | launch | 1 s all signed, 3 s otherwise |

## Physics objects and failure states

| Object | Rough mass / size | Notes and failure |
| --- | --- | --- |
| Hold cart | about 70 kg, 1.1 x 0.7 x 0.9 m, one grab point | Over one player's 60 kg capacity, so it is always a push (drag). Should roll easily and keep going about 2 m after a shove, never tip. Runaway at launch, sways in cruise. |
| Fuel nozzle | 8 kg (`SM_Fuel_Nozzle`) | Starts plugged (secured at the port). Pops out about 1 m when unplugged. Grabbable afterwards. |
| Door leaf | kinematic, 1.8 x 2.3 m | Slides along its track; shoves crates in the doorway; bangs open on a pop. |
| Crates | as stage 2 | Strapped = locked. Loose = slide, pile at the door, go overboard. |
| Tie-down points, levers, buttons, toggle, key | fixed | Use targets only. |

## Economy hooks (placeholders for economy-designer)

| Line | Placeholder |
| --- | --- |
| Launch slot late fee (Pre-flight Checks, 90 s) | 300 |
| Ripped fuel hose | 400 |
| Rough ride (gyro) | 250 |
| Runaway cart | 200 |
| Load shifted, per crate | 100 |
| Cargo door open / popped in flight | 150 |
| Lost overboard, per crate | the crate type's declared value (Small 300, Standard 600, Fragile 1000, Heavy 1200) |
| Lost overboard, cart | 500 |
| Ground crew shuttle (player left outside), per player | 100 |

Should (not in Must): a small "By the book" bonus for every item signed and true at the snapshot. Left to
economy-designer to say yes or no.

## UI needed

Must: button labels and green/Hi-Vis caps; HUD checklist line; HUD results line; `[Mission]` refusals; launch key
prompt with the hold time ("Launch (hold)" / "Launch with 2 unsigned (hold 3 s)"). Should: cockpit check board;
door red/green lamp. Could: clipboard prop.

## Content needed

- **Must, no new art:** buttons (`SM_Ctrl_Button_Base` + `_Cap_HiVis` / `_Cap_Green`), latch and clamp levers
  (`SM_Ctrl_Lever_Base/_Handle`), gyro (`SM_Ctrl_Toggle_Base/_Arm`), launch key, console, door leaf, pump, port,
  nozzle. Strap band: an engine cube with a Hi-Vis material instance. Cart stand-in: a Blueprint of the physics
  prop class using `SM_Crate_Standard` scaled to about 1.1 x 0.7 x 0.6 with a "CART" label. Starfield card: a plane
  with a dark unlit material.
- **Should (art-director brief, pipeline-artist):** `SM_Hold_Cart` (low flat trolley, push handle, four casters, one
  UCX box), `SM_Strap_Band` (1 m Hi-Vis band, scales along X) and `SM_Strap_Ratchet`, a check-board panel with five
  lamps.
- **Sounds (placeholders fine):** check-button clunk, launch buzzer, rumble, door slam, klaxon, wind roar, hose rip
  and clang, cart rattle.
- **VFX (Could):** fuel spray at the ripped port, wind streaks in the doorway.

## Test level (editor-operator)

**New sibling level `/Game/Maps/Test/Lvl_CargoRun`**, a copy of `Lvl_CargoBoarding` that grows through stages 3-6
**[Claude, 16 Dec 2026]**. `Lvl_CargoBoarding` stays as the stage 2 regression level. Exact positions are
editor-operator's call; check with a top-down screenshot. Remember the kit is mirrored in Y on import
(`Docs/Gotchas.md`).

Additions:
- **Ship axes:** the cargo door (dock) end is aft; the far end is the nose.
- **Cargo door:** `AHoldDoor` in the dock-end bulkhead opening with `SM_Hold_DoorLeaf`, open at start. Door buttons
  on both faces of the bulkhead (inside and outside). Latch lever inside beside the door at about 1.2 m. CARGO DOOR
  check button next to the latch.
- **Tie-down points:** six `ATieDownPoint` on the hold floor at the modelled D-rings, three per side, about 3 m
  apart. CARGO STRAPS check button on the side wall mid-hold.
- **Cart:** cart bay (a painted floor area and the bay box) against a side wall toward the nose, clamp lever on the
  wall beside it, CART CLAMP button. `BP_HoldCart` placed just inside the door, in the loading path.
- **Cockpit nook** at the nose end inside the hold: `SM_Cockpit_Console` facing the nose, gyro toggle and launch
  key on the panel, GYRO check button. Should: check board.
- **Fuel:** `SM_Fuel_Pump` on the dock near the hull; `SM_Fuel_ShipPort` on the outer face of the dock-end
  bulkhead beside the door at about 1.5 m; `BP_FuelNozzle` plugged in; FUEL HOSE check button beside the port.
- **Volumes:** `AShipInteriorVolume` covering hold and cockpit, with its aft arrow pointing at the door.
  `AShipExteriorVolume` outside the doorway (about 3 m deep, covering the opening), with its pawn blocker at the
  doorway's outer face.
- **Exterior:** tag the dock, pump, dock clock, port-side button and anything else outside `ShipExterior_Dock`. Add a
  dark starfield card a few metres outside the door, tagged `ShipExterior_Space`, hidden at start.
- **Crew quarters point:** a target point tagged `CrewQuarters` inside the hold near the cockpit.
- **Template:** Pre-flight Checks 90 s, late fee 300 in the Cargo template.
- **Blueprints:** `BP_HoldCart`, `BP_FuelNozzle` (from physics-netcode's physics prop class, with a cargo item
  component set to "not on manifest", ids CART and NOZZLE), check buttons, door, tie-down points, bay, gyro, key,
  port.

### 2-player PIE test (listen server + 1 client)

Speed-ups: `CargoToHold C-01`, `C-02`, `C-03` then `ReadyToLaunch`, leaving C-04 on the dock. Each test starts with
`MissionStart Cargo`.

1. **All checks done, no consequence.** Client unplugs the nozzle and signs FUEL HOSE, comes in. Host pushes the cart
   into the bay, clamps, signs CART CLAMP. Both strap the three crates and sign CARGO STRAPS. Client shuts and latches
   the door, signs CARGO DOOR. Host flips the gyro, signs GYRO. Both screens: `Checklist 5/5 signed`. Host holds the
   key: turns in 1 s. Launch: dock gone and stars outside on both screens, both cameras shake about 12 s, nothing
   strapped or clamped moves. Director moves to Cruise by itself. Wait 20 s: nothing happens. Results:
   `Checks skipped: 0 | consequences: 0`. Ledger: no new fees.
2. **Skip one: the door.** As 1, but shut the door without latching and don't sign it. The key needs 3 s with the
   buzzer. Cruise + 8 s: the door bangs open on both screens, strong draft, then weak. Strapped crates stay. Close and
   latch it: draft stops. Results: skipped 1, consequences 1; fee "Cargo door popped in flight".
3. **Skip one, each of the others** (one run each): straps (crates slide aft, "Load shifted" per crate moved over
   1 m); cart (rolls aft at T+2 s, sways every 10 s in Cruise until clamped, one fee); gyro (harder, 16 s shake, one
   fee); hose (rip at T+0, nozzle gone, one fee).
4. **Fake one.** Client signs CARGO STRAPS without strapping anything. Button green on both screens; the key turns in
   1 s. Launch: crates slide. Results: `skipped: 1 (1 faked)`; `ChecklistStatus` names the client as signer.
5. **Came undone.** Strap and sign, then unstrap one crate before launch: outcome "came undone", not faked.
6. **Fixed in flight.** Door shut but unlatched; launch; latch it during the shake. Cruise + 8 s: nothing. Results:
   `fixed in flight: 1`, no door fee.
7. **Worst case.** Leave the door open and nothing strapped. During Launch, crates slide out of the door: "Lost
   overboard" lines, manifest shows `Lost:`, crates gone on both screens.
8. **Left outside.** Client stays on the dock when the host launches: client is moved to crew quarters, one taxi
   fee, dock gone.

**Break it:** both players sign the same button in the same frame (one signature, first presser); sign or turn the key
outside Pre-flight Checks (refused); `MissionNext` from Pre-flight Checks (same snapshot as the key); `MissionJump
Launch` from Boarding (manifest freeze, then snapshot with nothing signed); `MissionJump PreflightChecks` after the
snapshot (does not reopen, no second fees); `MissionStart` mid-Launch and mid-draft (everything resets, see section
7); strap a held crate, a crate on the dock, a moving crate, a crate already strapped (all refused); grab a strapped
crate (refused); latch an open door (refused); door button while latched (refused); client quits mid-launch; late
joiner in Cruise (spawns at crew quarters, sees door state and results); `Net PktLag=200` (shake and draft look
smooth enough, cameras shake together within the ping, the 3 s key hold still completes).

## Work split (parallel, separate files)

Start after the `claude/cargo-lag-fixes` branch is merged: it changes `CargoCrate`, `GrabbableComponent`,
`GrabberComponent` and the movement component, which 3b and 3c touch again.

**physics-netcode** (`Source/ToTheMoon/Physics/`, plus `AToTheMoonCharacter` for debug commands):
- `AShipInteriorVolume` (new, replicated, placed in the level): owns ship motion so nobody edits the game state.
  ```cpp
  USTRUCT(BlueprintType) struct FShipShakeParams
  {   // placeholders, physics-netcode tunes
      float DurationSeconds = 12.f; float RampUpSeconds = 2.f; float RampDownSeconds = 2.f;
      float AftAccelG = 0.35f; float JoltSpeedCmS = 80.f;
      float JoltIntervalMinSeconds = 0.3f; float JoltIntervalMaxSeconds = 0.7f;
      float Intensity = 1.f;  // gyro off: 2
  };
  static AShipInteriorVolume* Get(const UObject* WorldContextObject);           // any side
  bool ContainsPoint(const FVector& WorldPoint) const;                           // any side
  FVector GetAftDirection() const;                                               // any side, unit
  void StartLaunchShake(const FShipShakeParams& Params);                         // server
  void StopShake();                                                              // server
  void StartDraft(const FVector& DoorwayCentre, const FVector& OutwardDir, bool bBurst); // server
  void StopDraft();                                                              // server
  void KickActor(AActor* Prop, const FVector& DeltaVelocityCmS);                 // server, ignores secured
  void ResetMotion();                                                            // server, stops everything
  ```
  Replicated shake and draft state drives the camera shake on every client.
- `ACargoCrate`: `void SetSecured(bool bSecured)` (server) and `bool IsSecured() const` (any side); locked in place,
  ignores shake/draft/kicks/shoves, grab refused while secured; `ResetToTransform` clears it. The class also serves
  as the generic physics prop for the cart and nozzle (or a sibling base class, physics-netcode's call).
- Cart feel (mass, physical material, rolling, no tipping), nozzle mass and pop-out.
- Debug: `ShipShake [Intensity]`, `ShipDraft`, `ShipStop` as Exec on the character forwarding a Server RPC, so 3c
  tests before 3d exists.
- Should: predicted player lean and draft pull in `UToTheMoonCharacterMovementComponent`.

**gameplay-coder** (new `Source/ToTheMoon/Preflight/`, plus game state, HUD, controller, director fallback,
manifest):
- `PreflightTypes.h`: item enum (Door, Straps, CartClamp, Gyro, FuelHose), outcome and consequence-state enums,
  replicated item struct (signed, signer PlayerState, true when signed, outcome, consequence state, fired time).
- `UPreflightChecklistComponent` (game state): finds the item actors at mission start, signatures, truth read, the
  snapshot, results, `ChecklistStatus`.
- `ULaunchSequenceComponent` (game state): entering Launch (ground crew sweep, taxi, exterior switch, start shake),
  the Launch timer and `AdvancePhase` to Cruise, the consequence timeline (hose rip, cart kicks and sways, door pop,
  draft on/off from door state), shifted-crate count at end of Launch, lost overboard, fees, Arrival switch-back.
- Actors (each `IUseInteractable` where used): `APreflightCheckButton` (item property, label, cap swap),
  `ALaunchKey`, `AHoldDoor` (leaf, two door buttons, latch lever, `PopOpen`), `ATieDownPoint` (strap rules, band
  visual), `ACartBay` (bay box, clamp lever), `AGyroToggle`, `AFuelPortSocket` (plug state, unplug), and
  `AShipExteriorVolume` (lost-overboard box, pawn blocker).
- `ShipMotionBridge.h/.cpp` in `Preflight/`, same pattern as `CargoCrateBridge`: the only file that includes
  `AShipInteriorVolume` and the `SetSecured`/`IsSecured` calls, with a logging fallback until physics-netcode lands.
- Manifest: Lost flag and `Lost:` on the manifest line; `UCargoItemComponent` gets a "counts on manifest" option
  (default on) so the cart and nozzle reuse the removal path.
- Director: Pre-flight Checks 90 s / 300 in `MakeDefaultPhases` for Cargo (and Mixed, Passenger later).
- HUD: checklist line, results line, key prompt text.
- Debug (not in Shipping): `ChecklistStatus`, `CheckSign <Item>`, `PreflightAllDone` (server makes every item true:
  unplug, strap all aboard crates, clamp, shut and latch, gyro on), `LaunchNow` (snapshot and launch without the key),
  `DoorPop` (fire the door event now).
- Late joiners after Launch spawn at `CrewQuarters` (game mode).

**editor-operator:** the level, Blueprints and template change above, then the 2-player test, screenshots and logs.

**economy-designer:** the placeholder fees above, and a yes/no on the "By the book" bonus.

## Build stages

Each stage tests on its own. editor-operator wires and tests each; reviewer-qa reviews and updates `Docs/Mechanics.md`.

- **3a. Checklist core.** [gameplay-coder] Item state, check buttons, signatures, snapshot on leaving Pre-flight
  Checks, launch key (1 s / 3 s), launch slot timer, HUD checklist line, `ChecklistStatus`, `CheckSign`. Truth from
  the two simple items: gyro toggle and hold door (leaf, buttons, latch). Test: sign, fake and skip, then
  `MissionNext`; `ChecklistStatus` shows the right outcomes on both screens.
- **3b. Secure, straps, cart clamp.** [physics-netcode: `SetSecured`, grab refusal, cart and nozzle props;
  gameplay-coder: `ATieDownPoint`, `ACartBay`, strap band, `AFuelPortSocket`] Parallel, joined by the bridge. Test:
  strap three crates, shove and try to grab them (locked); unstrap; clamp the cart in and out of the bay.
- **3c. Ship motion.** [physics-netcode] `AShipInteriorVolume`, launch shake on bodies, camera shake, draft, kick,
  debug commands. Can start with 3a. Test: `ShipShake` and `ShipDraft` with loose and strapped crates in 2-player
  PIE at 0 and 200 ms.
- **3d. Launch sequence and consequences.** [gameplay-coder] Ground crew sweep, taxi, exterior switch, Launch timer
  to Cruise, the five consequences, fizzling, lost overboard, fees, results line, debug commands. Needs 3a-3c. Test:
  the full 2-player test above.
- **3e. Test level, Blueprints, template.** [editor-operator] Alongside 3a-3d as each piece lands.
- **3f. Should items.** Cockpit check board [gameplay-coder, pipeline-artist], predicted player lean and pull
  [physics-netcode], blame lines with names [gameplay-coder], `SM_Hold_Cart` and strap meshes [art-director brief,
  pipeline-artist].
- **Numbers.** [economy-designer] Any time after 3d.

**Must:** 3a-3e with items 1-4 (door, straps, cart, gyro). **Should:** the fuel hose item, 3f. **Could:** clipboard
prop, fuel spray VFX, a two-person latch while the draft blows.

**Smallest version worth playtesting:** door and straps only, plus the shake and the cruise door pop (3a, a cut-down
3b and 3c, 3d). If "Door?" "Check!" followed by the cargo sliding out of the back is funny with two players, the
checklist works; the cart, gyro and hose are more of the same.

## For Jake to review

All decided by Claude while Jake was away (16 Dec 2026):
1. **Five cargo-run items:** cargo door (close and latch), straps, cart clamp, gyro toggle, fuel hose (Should).
2. **Straps folded into stage 3** (was stage 2f), as tie-down points that lock a nearby crate in place, not ropes.
3. **The check button records a signature, not the truth.** Faking is invisible until the consequence. Signatures only
   change the launch key time and the blame; the physics alone decides consequences.
4. **Truth is read once, when Pre-flight Checks ends;** an armed consequence fizzles if the crew fixes it before it
   fires ("fixed in flight").
5. **Launch key** ends Pre-flight Checks: 1 s with every button green, 3 s with a buzzer otherwise. No hard block.
6. **Pre-flight Checks gets a 90 s soft "launch slot" timer** with a small late fee, so there is a reason to cut
   corners.
7. **Minimal Launch:** 12 s shake (16 s with the gyro off), loose things slide toward the cargo door end, camera shake
   for players, then Cruise automatically.
8. **Players left on the dock at launch** are shuttled aboard by the ground crew for a small fee; the dock disappears
   and space appears outside the door until Arrival.
9. **Lost overboard:** anything that leaves through an open door in flight is gone, with a fee per crate on top of
   lost pay.
10. **Results line:** "Checks skipped: N (N faked) | consequences: N | fixed in flight: N"; a loose crate that
    happened not to move counts as "got away with it".
11. **New test level** `Lvl_CargoRun` (copy of `Lvl_CargoBoarding`) for stages 3-6.
12. **No two-person check items yet.**

## Review and playtest checklist (reviewer-qa, 16 Dec 2026)

| Stage | Status |
| --- | --- |
| 3a Checklist core | Built, needs playtest |
| 3b Secure, straps, cart clamp, fuel port | Built, needs playtest |
| 3c Ship motion | Built, needs playtest |
| 3d Launch sequence and consequences | Built, needs playtest |
| 3e Test level, Blueprints, template | `Lvl_CargoRun` and `/Game/Preflight/` exist; editor-operator test pending |
| 3f Should items | Not started |

Open review points (code read, untested): the trusted client position near crates may adopt a client through the pawn wall; lost-overboard can count a crate the server teleports across the exterior volume; a swept crate can read as "fixed in flight"; the signed-time truth replicates to clients; fee numbers live in code defaults, not `Data/`; players on the doorway plane when the wall appears.

Playtest checklist:
- Solo: `MissionStart Cargo`, get crates in, Ready. Sign every button without doing the jobs, hold the launch key (3 s and buzzer), watch the hose rip, the door open to space, crates slide, the cart kick. Then redo it doing every job: no fees. Do the jobs but sign nothing (3 s hold, no consequences). Check the results line and `MissionStatus`.
- 2 players: one strapped and clamped while the other shuts the door and latches it. Both press the same check button in the same frame (one signature). Both hold the launch key. Shut the door with someone still on the dock (shuttled, fee 100). Unlatch and open the door mid-Cruise: draft, camera shake on both screens.
- With lag: `Net PktLag=100`, then 200 with `Net PktLoss=2`. Shake and draft look the same on both screens within a ping; the door leaf closes without corrections when walking through; strapped crates do not twitch; the pawn wall holds a player at the open door; held crates swing in the shake without snapping.
- Break it: sign then undo a job before the key; `MissionNext` / `MissionJump Launch` straight from Boarding; `MissionStart` mid-Launch and mid-Cruise (everything back, dock back, no shake); disconnect while holding the launch key or a check button; join mid-Launch and mid-Cruise (spawn at crew quarters, correct sky, door state); carry a crate out the open door (lost, one fee only); strap a crate then `CargoToDock` it; throw crates at the doorway; stand on the doorway as the wall appears; take a held crate to the door; two players unstrap and strap the same crate; leave the cart on the dock; unplug the hose and leave the nozzle inside the ship; check no fee is charged twice (`MissionStatus`).

### Final retest notes (16 Dec 2026)
- Final 3-player retest: 9 of 10 checks pass (doorway step-in, trust sweep at the pawn wall and door leaf at 200 ms, debug teleports never count as overboard, Straps not "fixed" after a lost crate, hidden signatures, strapping in flight, hose-rip jolt 0.5-0.8 deg, single late-join line, on-screen notices, clean run and stage 2 regression).
- Decided by Claude while Jake was away: a player whose centre is past the doorway plane at lift-off counts as left outside and pays the 100 shuttle fee. The no-fee doorway shuttle only catches players the ground crew check missed. This is intended, not a bug.
- Known issue (physics-netcode): right after a server-side teleport of a player next to crates (debug commands), the trust path can adopt up to 100 cm of the client's old position once. The lift-off shuttles were not affected.
- Known issue (art-director): the amber notice line is low-contrast on the cream hull walls. Portholes are opaque, so space only shows through the open cargo door.
