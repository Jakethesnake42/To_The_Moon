# Cargo Boarding Plan (milestone 3, stage 2: timed cargo boarding)

**Status: stages 2a-2e Built, needs playtest (15 Dec 2026); see "Stage status and playtest checklist" at the end.** Expands stage 2 of `Docs/MissionFlow_Plan.md` (section 1
Boarding, Build stages). Builds on the mission director from stage 1 (`Docs/Mechanics.md`). Decisions marked
*(proposed)* were confirmed by Jake on 15 Dec 2026 (see Decisions below).
All numbers are placeholders for economy-designer (money) and physics-netcode (masses, forces).

## Goal and player fantasy

The dock clock is flipping down, four crates sit on the dock, and the crew has to get them through one narrow door
into the hold before the window closes. The fantasy: "Grab it, run, don't drop the fragile one, and somebody help
me with this big one." This stage gives the game its first verb (grab, carry, throw) and its first money pressure
(late fee vs. leaving cargo behind).

The lesson the numbers must teach: **being late is cheaper than leaving cargo behind.** A crew that waits an extra
minute for the heavy crate should always end up better off than a crew that launches without it.

## How it plays

1. `MissionStart Cargo` (or auto start). Phase is Boarding, the 180 s soft timer runs. The four crates for the
   contract reset to their spots on the dock. The HUD shows the mission line and a manifest line: `Manifest 0/4 aboard`.
2. Players walk up to a crate, look at it and press Grab. Light crates lift and float in front of them on a springy
   hold; they bump door frames and swing when you turn fast.
3. The heavy crate is too heavy to lift alone: one player can only drag it along the floor, very slowly. When a
   second player grabs its other handle, it lifts and both walk at a reasonable pace.
4. Crates can be thrown (a short lob). Throwing the small crate through the door is fast and risky; throwing the
   fragile one is allowed and the crew will regret it in stage 4 (condition).
5. A crate counts as aboard the moment its centre is inside the hold. The manifest line updates live for everyone.
6. If the timer runs out: the existing late-departure fee (one fee, amber OVERTIME line). Loading carries on.
7. When the crew is ready, someone holds the green **Ready to Launch** button inside the hold, by the door, for one
   second. Boarding ends, the director moves to Pre-flight Checks, and the manifest freezes: every crate not in the
   hold is forfeited, one fee line per crate.
8. Crates left on the dock are taken away by the ground crew when Launch starts (destroyed or hidden by the server).

## Decisions

### 1. Grab, carry, drop, throw (the smallest version that is fun)

- **One verb set:** Grab (toggle), Drop (press Grab again), Throw (while holding). No rotate, no stacking aids, no
  hand truck in stage 2. Sloppy stacks are part of the fun.
- **Hold:** physics-handle style. The crate is pulled by a soft spring toward a hold point about 1.2 m in front of
  the camera, a little below eye level. It keeps its physics: it collides, snags on the door frame and swings.
  If it gets stuck more than about 1.5 m from the hold point, it drops (no tunnelling through walls, and a funny
  "it slipped" moment).
- **Reach:** grab from about 2 m, by line trace from the camera.
- **Weight matters through speed, not stats:** each player has a lift capacity (placeholder 60 kg). Under it, the
  crate lifts and the carrier slows a little with mass (small crate barely, standard noticeably). Over it, the
  grabber can only drag: the crate stays on the floor and the carrier walks at about a third of normal speed.
- **Two-person lift (heavy crate only):** the heavy crate has two grab points (its two Hi-Vis handles, one per
  long end). Each holder adds their capacity. Two holders lift it; both walk slower than normal and are tied
  together by the crate, so they must agree on a direction. Other crates have one grab point; grabbing a crate
  someone else holds does nothing.
- **Throw:** release plus an impulse along the aim, scaled down by mass. The small crate flies a few metres, the
  standard one is a lob, the heavy one cannot be thrown (Throw just drops it).
- **Anti-exploits:** the held crate ignores collision with its holder (no standing on your own crate, no crate
  elevator). Holders cannot jump while lifting the heavy crate.
- **1 player:** everything works; the heavy crate is a slow solo drag, roughly doubling the time it takes. That is
  the price of playing alone, not a block *(proposed)*. A solo contract with a smaller heavy crate or a longer
  window is a later contract-data job.
- **2 players:** natural split: one runs the light crates while the other starts dragging the heavy one, then both
  lift it together for the last stretch through the door.
- **4 players:** two pairs; the heavy crate becomes a two-person carry with spare hands for the rest. More crates per
  contract later.
- **Join late:** a late joiner spawns on the dock and sees every crate where it is (replicated movement) and the
  current manifest. **Drop out:** the server releases whatever that player held; a heavy crate lifted by two falls
  back to a one-person drag.

**Straps are out of stage 2.** Straps only matter once the ship shakes (Launch, events), and the stage 2 test
(count what is in the hold) does not need them. They are a cable/constraint system with their own replication,
which would double this stage. They should land as their own stage before launch shake needs them, owned by
physics-netcode. Update (Dec 2026): straps moved to stage 3, `Docs/PreflightChecks_Plan.md` (3b); this replaces 2f.

### 2. The manifest

- **Test contract "Depot Run 001"** (Home Pad to Gibby's Orbital Depot), four crates:

  | Id | Type | Mesh | Why it is in the test |
  | --- | --- | --- | --- |
  | C-01 | Small | SM_Crate_Small (0.5 m) | One-hand, throwable, fast |
  | C-02 | Standard | SM_Crate_Standard (0.9 m) | The normal carry |
  | C-03 | Fragile | SM_Crate_Fragile (0.7 m) | Carry it carefully (breaking comes in stage 4) |
  | C-04 | Heavy | SM_Crate_Heavy (1.4 x 1 x 1 m) | Two-person lift, solo drag |

  Live and Hazard crates wait for their own behaviours (wobbling, leaking) in a later stage.
- **Crate data:** each crate type has a display name, declared value, forfeit fee, and whether it is a two-person
  lift. Each placed crate has a manifest id (C-01...) and a type. Masses are physics settings, set by
  physics-netcode on the crate Blueprints.
- **In the hold rule:** a crate is aboard when the centre of its bounds is inside the hold volume. It does not have
  to be at rest or fully inside, and a crate still held by a player inside the hold counts. This is generous and
  readable ("it's in!"), and does not punish a crate that is still tumbling at the moment of the freeze. A crate
  wedged half-way through the door with its centre outside does not count.
- **Hold volume:** one box covering the hold interior, starting about 0.3 m inside the bulkhead door, floor to
  about 3 m. The server checks every manifest crate against it on a short timer (about 4 times a second) during
  Boarding instead of relying on overlap events.
- **What the manifest shows (stage 2):** a second debug HUD line under the mission line.
  - Live: `Manifest 3/4 aboard | Left: C-04 Heavy`
  - Frozen: `Manifest (closed) 3/4 aboard | Forfeit: C-04 Heavy`
  - Console `ManifestStatus` prints the full list: id, type, aboard or not, forfeited or not.
  - Later (art task, not stage 2): the dock clock flip digits show the Boarding time left, and a chalkboard or
    clipboard by the hold door shows the tally. *The tally is now the M clipboard every crew member carries
    (`Docs/UI_Plan.md`, 18 Dec 2026); the dock clock digits stay.*

### 3. Boarding phase rules

- **The dock clock is the Boarding soft timer** already in the director (180 s placeholder). No new timer.
- **Late-departure fee:** existing, one fee when the timer runs out. Loading carries on in OVERTIME.
- **What ends Boarding:** the crew does, by holding the **Ready to Launch** button for one second (any one crew
  member, *proposed*). The director never ends Boarding by itself. `MissionNext` / `MissionJump` still work for
  testing.
- **The freeze hooks the phase change, not the button:** whenever the director leaves Boarding (button,
  `MissionNext`, `MissionJump`), the manifest server:
  1. counts the crates in the hold one last time,
  2. marks every other crate forfeited and records one fee line per crate through `RecordFee(Boarding, ...)`, for
     example `Forfeited cargo: C-04 Heavy (left on dock)`, amount = that type's forfeit fee,
  3. freezes the manifest (crates moved in or out afterwards do not change it).
  Forfeits are recorded once per crate per mission, even if a debug jump goes back to Boarding.
- **At Launch:** crates still outside the hold are removed (the ground crew takes them back). Their lost delivery
  pay shows up at Payout (stage 6), on top of the forfeit fee.
- **Mission restart:** `MissionStart` resets every manifest crate to its placed transform, clears holders, and
  opens a fresh manifest.
- **Ready button outside Boarding:** refused with a `[Mission]` message, like the other commands.

### 4. Server / client split

| Piece | Runs on | Notes |
| --- | --- | --- |
| Grab, drop, throw requests | Client sends Server RPCs | Server validates range, line of sight, free grab point |
| Physics handle and crate simulation | Server | Crates replicate movement; clients see smoothed results |
| Held-by state, carry speed modifier | Server, replicated to the holder | Speed must be applied on server and owning client alike, or character movement corrections will jitter |
| Crate type and manifest id | Set in the level, same on both sides | No runtime change |
| Hold check, manifest, freeze, forfeits | Server | Manifest replicated on the game state; HUD reads it |
| Ready button press | Client input, Server RPC | Server checks the phase is Boarding, then calls `AdvancePhase` |
| Fee lines | Server (`RecordFee`) | Existing ledger replication |

Held crates will lag a little on clients with ping. That is acceptable for stage 2; physics-netcode decides whether
the holder needs local smoothing.

### 5. Controls

| Action | Mouse and keyboard | Gamepad |
| --- | --- | --- |
| Grab / drop | Left mouse | Right trigger |
| Throw (while holding) | Right mouse | Left trigger |
| Use (hold for 1 s on the Ready button) | E | Face button left |

Grab and Use are separate inputs so the two code owners never share an input handler.

## Test level (editor-operator)

Level `/Game/Maps/Test/Lvl_CargoBoarding`. Everything from `/Game/Art/FirstPlayable/Meshes/`. Exact coordinates are
editor-operator's call; check the layout with a top-down screenshot.

- **Ground:** a large flat floor (the home pad) at Z = 0 so thrown crates land somewhere.
- **Dock:** one `SM_Dock_Platform` (10 x 8 m) on the pad, deck top flush with the hold floor. Docking collar side
  (-Y) faces the hold door.
- **Hold:** three `SM_Hold_Segment` tiles (12 m long) running away from the dock; `SM_Hold_Bulkhead` (with door
  opening) at the dock end; a second bulkhead at the far end with `SM_Hold_DoorLeaf` closed in its opening.
- **Hold volume:** the manifest's hold box covering the three segments, starting 0.3 m inside the door.
- **Crates:** C-01 to C-04 as Blueprints of the crate class, spread over the dock. Heavy C-04 at the far side of
  the dock, so the two-person carry crosses the whole deck.
- **Ready button:** `SM_Ctrl_Button_Base` + `SM_Ctrl_Button_Cap_Green` on the hold wall just inside the door at
  about 1.1 m height (the crew must be aboard to press it).
- **Dock clock:** `SM_Dock_Clock` at the dock edge facing the crates (static, blank digits for now).
- **Player starts:** two on the dock, facing the crates.
- **Game mode:** `bAutoStartMission` off; start with `MissionStart Cargo`.

### 2-player PIE test (listen server + 1 client)

1. `MissionStart Cargo`. Both screens: Boarding timer running, `Manifest 0/4 aboard`.
2. Host carries C-01 into the hold: `1/4` on both screens. Client throws C-02 through the door: `2/4`.
3. Client carries C-03 in: `3/4 | Left: C-04 Heavy`.
4. Host grabs C-04 alone: it drags, host walks slowly, cannot jump. Client grabs the second handle: it lifts.
   Carry it a few metres, drop it, leave it on the dock.
5. Pull C-01 back out of the hold: count drops to `2/4`; put it back: `3/4`.
6. `MissionExpire` (or wait): one late fee (500), amber OVERTIME, loading still works.
7. Client holds Use on the Ready button for 1 s: phase becomes Pre-flight Checks on both screens; manifest line
   reads `Manifest (closed) 3/4 aboard | Forfeit: C-04 Heavy`; `MissionStatus` shows the late fee and one forfeit
   line; same totals on both sides.
8. Push C-04 into the hold now: manifest stays `3/4`.
9. `MissionNext` into Launch: C-04 is removed from the dock on both screens.
10. `MissionStart Cargo`: all four crates back on the dock, `0/4`, no fees.

**Break it:** both players press Ready in the same second (one phase change, one set of forfeits); press Ready
outside Boarding (refused); `MissionNext` from Boarding (same freeze as the button); `MissionJump Boarding` after the
freeze and leave again (no second forfeit lines); a crate half through the door (centre outside, not counted);
client quits while co-lifting C-04 (crate falls to a drag, no crash); late joiner mid-Boarding (right count and
crate positions); `NetEmulation PktLag=200` (held crate trails a little, never passes through walls).

## Work split (parallel, separate files)

**physics-netcode** (`Source/ToTheMoon/Physics/`, plus the character):
- `UGrabberComponent` on `AToTheMoonCharacter`: trace, grab, drop, throw, physics handle, Server RPCs, release on
  drop-out or death, carry speed modifier (server and owning client), no-jump while lifting.
- `UGrabbableComponent`: grab points (one, or two for the heavy crate), current holders (replicated), lift rules.
- `ACargoCrate`: physics root (UCX box collision only), replicated movement, a `UGrabbableComponent`; mass and
  damping per crate Blueprint.
- Grab and Throw input actions as `UInputAction*` slots on the character (editor-operator makes the assets).
- Interface given to gameplay-coder: `ACargoCrate` with `ResetToTransform(FTransform)` (server: release holders,
  zero velocity, teleport) and `IsHeld()`; that is all the manifest needs.

**gameplay-coder** (`Source/ToTheMoon/Cargo/`, plus the HUD, controller and game state):
- `UCargoCrateType` data asset: display name, declared value, forfeit fee, two-person flag.
- `UCargoItemComponent`: manifest id and crate type; added to the crate Blueprints. The manifest finds crates by
  this component, so it does not depend on physics-netcode's class beyond `ResetToTransform`.
- `AHoldVolume`: box actor placed in the level.
- `UCargoManifestComponent` on the game state: gathers crates at mission start, remembers their start transforms,
  4 Hz hold check during Boarding, replicated manifest (id, type, aboard, forfeited, frozen), freeze and forfeit
  fees on leaving Boarding, removal of left-behind crates on entering Launch, reset on `MissionStart`.
- Use interaction on `AToTheMoonPlayerController` (trace, interactable interface, 1 s hold) and the
  `ALaunchReadyButton` actor (button meshes, cap sinks while held, Server RPC to advance from Boarding only).
- HUD manifest line; `ManifestStatus` command; debug `CargoToHold <Id>` command (teleports a crate into the hold,
  so the manifest can be tested before grab exists).

**editor-operator:** input action assets and mapping, the four crate Blueprints (`BP_Crate_Small` and so on, from
`ACargoCrate`, with `UCargoItemComponent`), the type data assets, the ready button, the test level, the 2-player
test above, screenshots.

**economy-designer:** the placeholder numbers below, then real ones.

## Placeholder numbers (for economy-designer)

| Type | Declared value | Forfeit fee (50%) | Rough mass (physics-netcode) |
| --- | --- | --- | --- |
| Small | 300 | 150 | 10 kg |
| Standard | 600 | 300 | 35 kg |
| Fragile | 1000 | 500 | 20 kg |
| Heavy | 1200 | 600 | 120 kg (over one player's 60 kg capacity) |

Existing Boarding late fee: 500. How they should feel: one forfeit fee alone is about the size of the late fee,
and the lost delivery pay comes on top at Payout, so leaving a crate is always worse than being late. Fragile pays
the most per kilo because it is the one you have to walk slowly with.

## Build stages

Each stage tests on its own; editor-operator wires and tests each, reviewer-qa reviews.

- **2a. Grab, drop, throw (one holder).** [physics-netcode] Test: 2-player PIE, pass a standard crate back and
  forth, throw the small one, snag one on a door frame until it drops. Both screens agree.
- **2b. Heavy crate: solo drag and two-person lift.** [physics-netcode] Test: one player drags slowly; two lift;
  one quits mid-lift.
- **2c. Crate data, hold volume, live manifest, HUD line, reset.** [gameplay-coder] Can start at the same time as
  2a; tested with `CargoToHold` before grab exists.
- **2d. Freeze, forfeits, left-behind removal, Ready button and Use.** [gameplay-coder] Test: the full 2-player test
  above (needs 2a-2c).
- **2e. Test level, Blueprints, input assets.** [editor-operator] Alongside 2a-2d as each piece lands.
- **2f. Straps** moved to stage 3b, see `Docs/PreflightChecks_Plan.md`. Not part of stage 2.
- **Later art:** dock clock live digits, manifest chalkboard, ready-button lamp. [art-director brief,
  pipeline-artist, gameplay-coder for the digit driver]

**Must:** 2a-2e. **Should:** carry slowdown by mass, throw scaled by mass, the "slipped" drop. **Could:** rotate
the held crate, crosshair hint when looking at a grabbable, dock clock digits.

**Smallest version worth playtesting:** 2a + 2c + 2d with only the three light crates: if carrying and throwing
crates into the hold against a clock is already funny with two players, the heavy lift is the bonus.

## Decisions (Jake, 15 Dec 2026)

Jake confirmed all the proposed answers:
1. **Who ends Boarding:** any one crew member holds the Ready button for 1 s.
2. **When cargo is counted:** at the end of Boarding, before Pre-flight Checks.
3. **Heavy crate solo:** a very slow drag.
4. **Overtime:** the late fee charges once; it does not repeat.
5. **Straps:** moved out of stage 2 into their own stage before launch shake.

Still open: 6. **Forfeits and reputation:** only money for now. Should leaving cargo also hurt reputation once
reputation exists?

## Stage status and playtest checklist (reviewer-qa, 15 Dec 2026)

| Stage | Status |
| --- | --- |
| 2a Grab, drop, throw | Built, needs playtest. 2-player PIE at 0, 100 and 200 ms (+2% loss) passed. |
| 2b Heavy crate: solo drag, two-person lift | Built, needs playtest. Co-lift passes (grab points moved to z 60 after a flip). Solo drag has open client corrections (issue A). |
| 2c Crate data, hold volume, manifest, HUD, reset | Built, needs playtest. Passed. |
| 2d Freeze, forfeits, removal, Ready button, Use | Built, needs playtest. Passed; two lossy-network misses (issue D). |
| 2e Test level, Blueprints, input assets | Built. `/Game/Maps/Test/Lvl_CargoBoarding`, `/Game/Cargo/`, `/Game/Input/Actions/IA_Grab/IA_Throw/IA_Use`, driver `Tools/Tests/cargo_driver.py`. |
| 2f Straps | Moved to stage 3b (`Docs/PreflightChecks_Plan.md`). |
| Lag-fix pass (Dec 2026) | Built, tested at 100 and 200 ms by editor-operator; fixes A-H below. Needs a human playtest. Four client-snap cases open. |

Fixed in the lag-fix pass (Dec 2026):
- A. Solo heavy drag client corrections: fixed (drag is now a force tow with no physics handle).
- B. `MissionStart` while co-lifting and walking: fixed (server trust near crates, `ResetCount` snap, 0.5 s pass-through after a server release).
- C. Walking into loose crates: clean at 100 ms; at 200 ms a 3 s push gives Z 133 and corrections up to 15.5 cm (mass-aware shove plus server trust).
- D. Ready under 2% loss: 30/30 holds completed (press ids and client hold time credit).
- E. Crate speed clamps: none seen (hold target and relative speed limits).
- F. Server grab cooldown: verified with `cargo.Grab.DebugSkipClientCooldown 1`.
- G. Heavy crate standing on end: drag stays flat, and a snag slips the crate in 0.4-0.5 s.
- H. Ready prompt after Boarding: hidden outside Boarding.

Known issues (open):
- K. Taps into a light crate give 28-39 cm backward hard snaps at 200 ms.
- L. A held crate pressing a stack gives 47-51 cm snaps.
- M. Jumping onto the Small crate tips it and the pawn slides off with corrections (up to about 133 cm at 200 ms).
- N. Grab-while-walking has many small corrections (max 8.9 cm).
- Reviewer notes, all addressed in the final lag-fix code: trusted moves are swept against WorldStatic with a 300 cm/s budget; the shove window scales with ping; drag pull is split across holders; the Grab cvar is out of Shipping. Hold speed limits use world velocity, which is fine because the ship never moves (the sky does).
- I. Stage 2 fee numbers make some forfeits cheaper than the late fee (Small 150, Standard 300, Fragile 500 vs 500). Not a balance: relies on lost pay at Payout (stage 6). economy-designer to set.
- J. Visual: button cap blooms near-white, the docking collar crosses the doorway, a held 0.9 m crate blocks most of the view.

Playtest checklist (what the next human playtest should do):
- Solo: `MissionStart Cargo`, `Manifest 0/4`. Grab, drop and throw Small and Standard through the door. Drag Heavy (about 1/3 speed, no jump, cannot throw). Hold E on the button 1 s; release at 0.5 s does nothing. Press Ready outside Boarding: `[Mission]` refusal. `MissionStart` again: crates back, no fees.
- 2 players: run the 2-player test above (steps 1-10). Co-lift Heavy (stays upright, both slower, no jumping); one lets go and it becomes a drag. Both press Ready in the same second: one phase change, one set of forfeits, same fee lines on both screens.
- With lag: `Net PktLag=100`, then 200 with 2% loss. Watch for corrections on grab, drop, second holder, slip and refused grab; the held crate must not pass through walls; Ready still completes when released just after 1 s.
- Lag-fix checks (solo, then 2 players, then `Net PktLag=100` and `200` with `Net PktLoss=2`): walk into Small, Standard and Heavy crates (Small scoots, Heavy creeps; none climbs you); tap a light crate and push it 5 m (no rubber-banding); jump onto a flat crate top and walk off; drag Heavy through the door (flat, slips if snagged, 2 players do not double the pull); take a crate from a holder with `MissionStart` (no snap, 0.5 s pass-through); hold Ready 1.1-1.2 s 20 times (all complete) and out of Boarding (no prompt, `[Mission]` refusal); stand beside a resting crate (no corrections) and check a client copy ends where the server's is; `p.NetShowCorrections 1` and look for `[Move] ... trusted client position`.
- Break it (lag fix): crate wedged between you and a wall or door frame at 200 ms (you must not end up inside the wall); hold a crate and walk into the bay wall repeatedly; spam grab with `cargo.Grab.DebugSkipClientCooldown 1` (server refuses with the request cooldown line); press and release Ready rapidly, and alternate with a second player; late-join after a crate reset.
- Break it: throw crates off the dock, at a player and at the far wall; half a crate through the door (not counted); spam grab and drop; client quits holding or co-lifting; `MissionStart`, `MissionNext`, `MissionJump Boarding/Launch` while carrying (especially co-lifting, issue B); `CargoToHold` and `CargoToDock` before and after the freeze (count stays frozen); Ready then immediate `MissionStart`; disconnect mid-hold on the button (cap pops back up); press Use through the bulkhead (refused); drag Heavy through the door (issue G); late joiner mid-Boarding and after Launch.
