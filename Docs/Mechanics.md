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
