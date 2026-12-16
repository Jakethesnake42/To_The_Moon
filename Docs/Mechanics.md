# Mechanics

The living record of every mechanic in To the Moon: player-facing behaviour, controls, numbers, code locations
and a status (Built / Needs playtest / Planned). reviewer-qa keeps this current.

## Mission director (phase state machine)

Status: **Built** (milestone 3, stage 1). Tested in 2-player PIE (listen server + 1 client): both saw the same phase, timers and fees, no desync. Retested twice after the follow-up fixes (forced-expire overtime, rejection replies, one late fee per phase per mission, no reviving a completed mission): all pass. All numbers are PLACEHOLDERS until economy-designer sets them.

What the player sees: a debug line at the top left of every player's screen, for example `Cargo run | Phase 1/9: Boarding | 2:41 left | Fees: 0`. When a soft timer runs out the line turns amber and reads `OVERTIME +0:12 (late)`. There is no other UI yet.

Rules:
- One mission at a time, owned by the server. The crew moves through a list of phases (Boarding, Pre-flight Checks, Launch, Boarding-pass Check, Cruise, In-flight Events, Arrival, Cargo Unload, Shore Leave, Refuel, Payout), then Complete. Each run type skips the phases it does not use.
- Cargo run: Boarding, Pre-flight, Launch, Cruise, In-flight Events, Arrival, Cargo Unload, Refuel, Payout (9 phases). Passenger run: adds Boarding-pass Check and Shore Leave, no Cargo Unload. Mixed run: all of them.
- Timers are soft. When a timer runs out the crew is charged the phase's late fee once, a line is added to the fee ledger, and the phase carries on. Nothing ends the mission early.
- No played return flight: advancing from Refuel goes straight to Payout. Advancing from Payout completes the mission.
- Payout is always forced to be the last phase; None and Complete in a template are ignored.
- Starting a mission while one is running drops the old one and clears its fees.

Placeholder numbers (built-in fallback, `MakeDefaultPhases`): Boarding 180 s / fee 500, Cargo Unload 240 s / fee 750, Shore Leave 300 s / fee 500. All other phases are untimed. A `UMissionTemplate` data asset per run type, listed on the game mode (`MissionTemplates`), overrides these.

Debug console commands (any player, forwarded to the server; the five Mission* gameplay commands are compiled out of Shipping):
- `MissionStart [Cargo|Passenger|Mixed]` start or restart (default Cargo)
- `MissionNext` advance one phase
- `MissionJump <Phase>` jump, for example `MissionJump CargoUnload`; `Complete` ends the mission
- `MissionExpire` run out the current phase's timer now (charges the fee once; refused if untimed or already expired)
- `MissionStatus` print this client's view (phase, time, phase list, fee ledger)
- `MissionHUD` show or hide the debug line (the line itself is compiled out of Shipping)
Rejected commands send a `[Mission] ...` line back to the player who typed them. `bAutoStartMission` on the game mode starts a mission at match start (off by default).

Co-op: server runs the state machine and the timers (`PhaseTimerHandle`). Replicated on the game state's director component: `PhaseState` (phase, index, run type, server start time, duration, expired flag, serial), `ActivePhases`, `FeeLedger`. Clients compute time left from the server world time, so the display can be off by about the ping; the expired flag and fees always come from the server. Events `OnPhaseChanged`, `OnTimerExpired`, `OnFeeLedgerChanged` fire on the server directly and on clients from OnRep. Late joiners get the current state in the first update and see the right phase and fees (no events for what they missed, except a timer-expired event if the current phase is already late).

Code: `Source/ToTheMoon/Mission/` (`MissionTypes.h`, `MissionTemplate.h/.cpp`, `MissionDirectorComponent.h/.cpp`), `ToTheMoonGameState.h/.cpp` (owns the component), `ToTheMoonHUD.h/.cpp` (debug line), `ToTheMoonGameMode.h/.cpp` (`StartMission`, templates, auto start), `ToTheMoonPlayerController.h/.cpp` (console commands and Server RPCs). Plan: `Docs/MissionFlow_Plan.md`, stage 1.

Known limits (see the review notes in the plan doc): `PhaseDuration` is shortened by `MissionExpire` (debug only), so later features must read the authored time from `ActivePhases`; the Cargo default list skips Boarding-pass Check but keeps Cruise, the reverse of the plan table.

Playtest checklist: see `Docs/MissionFlow_Plan.md`, "Stage 1 playtest checklist".

## Grab, carry, drop, throw

Status: **Built, needs playtest** (stage 2a/2b). 2-player PIE at 0, 100 and 200 ms (+2% loss): grab, drop, throw, slip, grab spam, grab race, co-lift and held-crate collisions passed. Known issues A, B, C, E, F, G below. Numbers are PLACEHOLDERS.

What the player does: look at a crate within 2 m and press Grab (left mouse / right trigger); press Grab again to drop; Throw (right mouse / left trigger) while holding.

Rules:
- Lift capacity 60 kg per player; holders on one crate add up. Under capacity the crate is lifted and held about 1.2 m in front of the camera, 25 cm below eye level, on a springy hold (it swings and bumps frames). Over capacity: drag only, the crate stays on the floor, walk speed x0.33.
- Heavy crate (120 kg) has two grab points (BP: +-75, 0, 60): one player drags it, two lift it. Co-lifters hang it between them with an upright drive; both walk slower (x0.55) and cannot jump. Other crates have one grab point; grabbing a held crate does nothing.
- Measured carry speeds: about 555 small, 443 standard, 330 co-lift, 198 drag. Jump is blocked while holding more than your own capacity.
- Throw: 900 cm/s x sqrt(10 kg / mass), 10 degrees up, capped 1500. Only single-holder lifted crates up to 60 kg; heavier ones are just dropped.
- "It slipped": the crate drops if the grab point stays more than 150 cm from the hold point for 0.3 s (0.5 s grace after grabbing).
- The held crate ignores collision with its holder (Chaos ignore pair plus movement sweeps); other players can push it.
- Grab cooldown 0.2 s client, 0.1 s server. Crate speed is clamped to 2500 cm/s with a log warning. A crate that falls out of the world returns to its start.
- A player who is unpossessed or leaves lets go; a co-lifted crate falls back to a drag.

Co-op: the client traces and sends reliable Server RPCs (grab with hit location and request id, drop, throw). The server checks reach (200 cm + 60), hit on the crate, line of sight and a free grab point, and runs the physics handle. Holders and grabber state replicate; the crate moves by replicated physics. Carry speed and the no-jump bit live in `UToTheMoonCharacterMovementComponent` saved moves (no `MaxWalkSpeed` writes); the server accepts slower client values always, faster only inside a 1 s grace. The owning client runs its own soft hold on a crate it holds alone (skipped when the server target is within 150 cm); client-held height gap p95 2.7-3.9 cm.

Code: `Source/ToTheMoon/Physics/` (`GrabberComponent`, `GrabbableComponent`, `CargoCrate`), `ToTheMoonCharacterMovementComponent`, `ToTheMoonCharacter` (inputs, jump block, release on unpossess). Input assets `IA_Grab`, `IA_Throw`.

Known issues: A) solo heavy drag gives 2-12 cm client corrections at walk start and stop; B) `MissionStart` while co-lifting and walking snaps the client 18-97 cm; C) walking into a loose crate gives 30-60 cm corrections; E) crate speeds of 2553-3854 cm/s clamp to 2500 (grabbing a small crate while walking, or a held crate pinned in a doorway); F) the server grab cooldown never fires (client gate filters first, untested); G) the heavy crate dragged through the door can end up on end. A held 0.9 m crate blocks most of the view.

Plan and checklist: `Docs/CargoBoarding_Plan.md`.

## Cargo manifest

Status: **Built, needs playtest** (stage 2c/2d). The full 2-player test, break-it cases and lag retests passed.

What the player sees: a second debug line under the mission line, `Manifest 3/4 aboard | Left: C-04 Heavy`, which becomes `Manifest (closed) 3/4 aboard | Forfeit: C-04 Heavy` (amber) when Boarding ends. `ManifestStatus` prints every crate (aboard, forfeited, removed, held).

Rules:
- A crate is aboard when the centre of its bounds is inside a hold volume, even while moving or held. The server checks 4 times a second while Boarding is open.
- The manifest opens on Boarding. When Boarding ends by any route (Ready button, `MissionNext`, `MissionJump`, Complete) it counts once more, freezes, and charges one fee per crate not aboard (`Forfeited cargo: C-04 Heavy (left on dock)`), at most once per crate per mission. Jumping back to Boarding does not reopen it or charge again.
- Entering Launch removes forfeited crates (physics, collision, visibility off for everyone). `MissionStart` puts every crate back on its placed spot, releases holders and opens a fresh manifest. Passenger runs get an empty manifest.
- Crate data (`UCargoCrateType`: name, declared value, forfeit fee, two-person flag) and the placed id (C-01..C-04) are set in the level. PLACEHOLDER forfeit fees: Small 150, Standard 300, Fragile 500, Heavy 600 (late fee 500).
- Debug (server, not in Shipping): `CargoToHold <Id|All>`, `CargoToDock <Id|All>`; a closed manifest stays unchanged.

Co-op: server-only logic. The manifest replicates as one struct on the game state; the removed flag replicates on each crate. Late joiners get the count and the removed crates.

Code: `Source/ToTheMoon/Cargo/` (`CargoManifestComponent`, `CargoItemComponent`, `CargoCrateType`, `HoldVolume`, `CargoCrateBridge`), `MissionDirectorComponent` (`OnMissionStarted`), `ToTheMoonGameState`, `ToTheMoonHUD`. Assets in `/Game/Cargo/`.

Known issue: some forfeit fees are cheaper than the late fee until Payout (stage 6) adds lost pay; economy-designer to set real numbers.

## Ready to Launch button and Use input

Status: **Built, needs playtest** (stage 2d). Passed at 0, 100 and 200 ms; release at 100% at 150 ms 5/5; a 0.6 s hold cancels.

What the player does: look at the green button just inside the hold door; the prompt shows the bound key (E / gamepad face button left). Hold it for 1 s (the bar fills over 1.1 s); the cap sinks while anyone holds. Any one crew member completing the hold ends Boarding and the phase moves to Pre-flight Checks. Outside Boarding the press is refused with a `[Mission]` message. The `ReadyToLaunch` console command does the same with no range or hold (not in Shipping).

Rules and co-op: the client traces and sends `ServerBeginUse`. The server checks reach (250 cm + 100) and line of sight (walls block, crew do not), then times the hold; a release after the server has counted the full hold still completes. Leaving, dying or being unpossessed mid-hold lets go. Two completions in the same second give one phase change; the second is refused.

Code: `ToTheMoonPlayerController.h/.cpp` (Use input and RPCs), `Cargo/LaunchReadyButton`, `Cargo/UseInteractable`, `ToTheMoonHUD`. Input `IA_Use`; `BP_LaunchReadyButton` (scaled 2.5x).

Known issues: D) under 2% loss 2 of about 27 holds of 1.1-1.2 s did not complete (likely the reliable begin RPC delayed); H) the "[E] Ready to Launch (hold)" prompt still shows after Boarding; the button cap blooms near-white.
