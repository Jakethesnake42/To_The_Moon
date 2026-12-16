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
- Auto-advance (stage 4): a phase entry can have `AutoAdvanceSeconds` (0 = never). The director moves on by itself that long after the phase starts, with no fee and no overtime; the timer carries the phase serial, so a stale one never moves a later phase. Built-in fallback for Cargo and Mixed runs: Cruise 45 s, In-flight Events 1 s. Passenger runs have none yet. See "Arrival, docking, unload and crate damage" below.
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

Status: **Built, needs playtest** (stage 2a/2b). 2-player PIE at 0, 100 and 200 ms (+2% loss): grab, drop, throw, slip, grab spam, grab race, co-lift and held-crate collisions passed. Lag-fix pass (Dec 2026) fixed issues A-G; four client-snap cases stay open (list below). Numbers are PLACEHOLDERS.

What the player does: look at a crate within 2 m and press Grab (left mouse / right trigger); press Grab again to drop; Throw (right mouse / left trigger) while holding.

Rules:
- Lift capacity 60 kg per player; holders on one crate add up. Under capacity the crate is lifted and held about 1.2 m in front of the camera, 25 cm below eye level, on a springy hold (it swings and bumps frames). Over capacity: drag only, the crate stays on the floor, walk speed x0.33.
- Dragging (crate over capacity, not lifted): no physics handle. A force tows the crate at a low pull point (half its centre-of-mass height) so it slides instead of tipping. The force servos the crate to the holder's speed plus the gap to the tether point, with floor friction fed forward, capped at friction + 0.8 g and 400 cm/s. A soft upright drive keeps it flat. Drag has its own slip rule: the pull point more than 60 cm behind the tether point for 0.2 s drops it (about 0.4-0.5 s after a snag). With two or more holders the pull is split across them, so it does not double.
- Heavy crate (120 kg) has two grab points (BP: +-75, 0, 60): one player drags it, two lift it. Co-lifters hang it between them with an upright drive; both walk slower (x0.55) and cannot jump. Other crates have one grab point; grabbing a held crate does nothing.
- Measured carry speeds: about 555 small, 443 standard, 330 co-lift, 198 drag. Jump is blocked while holding more than your own capacity.
- Throw: 900 cm/s x sqrt(10 kg / mass), 10 degrees up, capped 1500. Only single-holder lifted crates up to 60 kg; heavier ones are just dropped.
- "It slipped": a lifted crate drops if the grab point stays more than 150 cm from the hold point for 0.3 s (0.5 s grace after grabbing). Drag uses the shorter rule above.
- Held-crate limits: the hold target moves at most 2500 cm/s (smooths a remote client's burst of moves) and a held crate moves at most 1000 cm/s relative to its holder (a crate pinned in a door frame no longer slings out when it pops free).
- Walking into a loose crate shoves it (mass-aware, replaces the engine push): the crate is set sliding at your speed into it x min(25 kg / crate mass, 0.9). Light crates scoot ahead of you, the Heavy creeps. A held crate is never shoved; walking into it only blocks you.
- Crates are not walkable by step-up, and a crate surface is only floor when near flat (normal Z at least 0.9, about 25 degrees). A tipped or jammed crate is no ramp. Jumping onto a crate's flat top still works.
- When the server takes a crate out of your hands (mission reset, slip, holder left) you keep passing through it for at least 0.5 s, then until you no longer overlap it.
- The held crate ignores collision with its holder (Chaos ignore pair plus movement sweeps); other players can push it.
- Grab cooldown 0.2 s client, 0.1 s server (server path verified with the cvar below). Crate speed is clamped to 2500 cm/s with a log warning (no clamps seen after the lag fix). A crate that falls out of the world returns to its start.
- A player who is unpossessed or leaves lets go; a co-lifted crate falls back to a drag.

Co-op: the client traces and sends reliable Server RPCs (grab with hit location and request id, drop, throw). The server checks reach (200 cm + 60), hit on the crate, line of sight and a free grab point, and runs the physics handle. Holders and grabber state replicate; the crate moves by replicated physics. Carry speed and the no-jump bit live in `UToTheMoonCharacterMovementComponent` saved moves (no `MaxWalkSpeed` writes); the server accepts slower client values always, faster only inside a 1 s grace. The owning client runs its own soft hold on a crate it holds alone (skipped when the server target is within 150 cm); client-held height gap p95 2.7-3.9 cm.

Co-op, crates and characters (`UToTheMoonCharacterMovementComponent`, `ACargoCrate`): a client's copy of a moving crate is never where the server's is, so near physics bodies the server trusts the client's position instead of correcting it. Rules: only while touching or standing on a physics body, or with one within 25 cm, or within 0.75 s of those (holding a crate alone does not open it); error up to 100 cm and 30 cm vertical; a capsule sweep to the new spot must hit no walls or static geometry; an adopted-distance budget of 300 cm/s; walking vs falling mismatches are accepted, other modes are corrected. The server teleports the capsule there (so its body does not ram crates) and refreshes floor and base. Log: `[Move] ... trusted client position`. The owning client's shoved crate copy ignores server positions for 0.35 s while within 100 cm, then converges. Server resets bump a replicated `ResetCount` and clients snap the crate to the server transform. A sleeping server crate sends nothing, so a client rest check (crate at rest and quiet 0.5 s on the server, copy more than 5 cm or 5 degrees off) glides it back, or snaps it after 0.5 s (gaps up to 15 cm snap at once; never while held or locally predicted).

Console variables: `cargo.Grab.DebugSkipClientCooldown 1` sends every grab press to the server so its cooldown can be tested (not in Shipping builds). `cargo.Move.ClientCrateStandIgnore` is OFF by default: it was tried to let the client ignore crate copies it stands on, and reverted because the client sank into the floor; leave it off.

Code: `Source/ToTheMoon/Physics/` (`GrabberComponent`, `GrabbableComponent`, `CargoCrate`), `ToTheMoonCharacterMovementComponent`, `ToTheMoonCharacter` (inputs, jump block, release on unpossess). Input assets `IA_Grab`, `IA_Throw`.

Fixed in the lag pass: A (solo drag corrections), B (restart while co-lifting), C (walking into loose crates: clean at 100 ms; at 200 ms a 3 s push has Z 133 and corrections up to 15.5 cm), E (no clamps), F (server cooldown verified), G (drag stays flat; a snag slips in 0.4-0.5 s).

Known issues (open): taps into a light crate give 28-39 cm backward hard snaps at 200 ms; a held crate pressing a stack gives 47-51 cm snaps; jumping onto the Small crate tips it and the pawn slides off with corrections (up to about 133 cm at 200 ms); grab-while-walking has many small corrections (max 8.9 cm). A held 0.9 m crate blocks most of the view.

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

What the player does: look at the green button just inside the hold door; the prompt shows the bound key (E / gamepad face button left). Hold it for 1 s (the bar fills over 1.1 s); the cap sinks while anyone holds. Any one crew member completing the hold ends Boarding and the phase moves to Pre-flight Checks. The prompt only shows during Boarding (`CanUse` reads the replicated phase); a press outside Boarding is still refused with a `[Mission]` message. The crosshair may slip off the button for 0.2 s before the hold lets go. The `ReadyToLaunch` console command does the same with no range or hold (not in Shipping).

Rules and co-op: the client traces and sends `ServerBeginUse`. The server checks reach (250 cm + 100) and line of sight (walls block, crew do not), then times the hold; each press carries an id, and the release carries the client's own hold time. The server credits that time up to its own count + (ping + 0.15 s), capped at 0.6 s and at half the hold, so a begin RPC delayed by packet loss no longer loses the hold, and a faked time can shorten a hold by at most half. A release after the server has counted the full hold still completes. A late answer for an old press id is ignored, so it cannot cancel the next press. Every Use decision is logged (`Use begin/end/complete #id`). Leaving, dying or being unpossessed mid-hold lets go. Two completions in the same second give one phase change; the second is refused.

Code: `ToTheMoonPlayerController.h/.cpp` (Use input and RPCs), `Cargo/LaunchReadyButton`, `Cargo/UseInteractable`, `ToTheMoonHUD`. Input `IA_Use`; `BP_LaunchReadyButton` (scaled 2.5x).

Fixed in the lag pass: D (Ready under loss: 30/30 completed) and H (prompt after Boarding). Open: the button cap blooms near-white.

## Pre-flight checklist, ship motion and launch

Status: **Built, needs playtest** (stage 3a-3d, 16 Dec 2026; code reviewed, editor-operator test pending). All numbers are PLACEHOLDERS (fees for economy-designer, forces for physics-netcode). Spec: `Docs/PreflightChecks_Plan.md`.

What the player does: after Ready to Launch the phase is Pre-flight Checks with a 90 s soft "launch slot" (late fee 300, once). The HUD shows `Checklist 2/5 signed | DOOR ok | STRAPS - ...`. Five jobs, each with a check button (Hi-Vis cap, hold Use to sign; turns green for everyone):
- CARGO DOOR: door button (instant, the leaf slides shut in 1.5 s) and a latch lever (hold 1.5 s; only on a shut door; the door button is refused while latched).
- CARGO STRAPS: push a crate next to a tie-down point (within 160 cm, moving under 20 cm/s, not held) and hold Use 1.5 s to strap it; hold 1 s to unstrap. A strapped crate is locked in place and cannot be grabbed.
- CART CLAMP: push the hold cart into its bay and hold Use on the lever for 1 s. Clamped with the cart in the bay locks it; clamped on nothing locks nothing.
- GYRO: toggle in the cockpit (instant).
- FUEL HOSE: hold Use 1 s on the port; the nozzle pops out and drops.
The pilot holds Use on the launch key: 1 s with every button green, 3 s with a buzzer otherwise (never blocked). An item is only on the list if its ship part is in the level.

Rules (the button records a signature, not the truth):
- Truth is read once, when Pre-flight Checks ends by any route (launch key, `MissionNext`, `MissionJump`, `LaunchNow`), or on entering a later phase without going through it. Outcome per item: done, done but not signed, faked (signed while false), came undone, skipped. Every item false at that moment is armed; fixing it before it fires lets it fizzle ("fixed in flight"). Backing out to Boarding with a jump also takes the snapshot, and the checklist stays closed until the next `MissionStart`.
- Lift-off (the snapshot moment): the ground crew take loose cargo that is outside the ship off the dock (fee: forfeit fee for a manifest crate, a per-prop fee for the cart, none for the nozzle) and shuttle players left outside to the `CrewQuarters` point (fee 100 each). Then the dock and its collision vanish, stars appear, and a pawn wall closes the doorway (crates and thrown things can still leave).
- Launch (12 s, from the ship volume's tuned shake; 16 s at double intensity with the gyro off, fee 250): loose crates and the cart get an aft push, random sideways jolts, and every screen shakes. Held crates get 30% of the push. Secured crates and players are never pushed. Then the director moves to Cruise by itself.
- Consequences, each once: hose still plugged = ripped off at lift-off (fee 400); door open at lift-off = open to space (fee 150); door shut but unlatched = pops open 8 s into Cruise with a burst draft (fee 150) unless someone latches it first; cart not clamped = kicked aft at T+2 s (fee 200) and nudged every 10 s in Cruise until clamped; each unstrapped crate that ends the Launch more than 100 cm from where it started = "Load shifted" fee 100.
- Lost overboard (every 0.25 s in flight): a crate or prop whose centre crosses the exterior volume beyond the open door is removed, flagged Lost on the manifest, and charged its declared value (cart 500). An open door starts a steady draft toward the doorway (a burst when it pops); shutting the door against it takes 2 s.
- The results line after Launch reads `Checks skipped: N (N faked) | consequences: N | fixed in flight: N`. Fees are in the `MissionStatus` ledger.
- Joining in flight: new and respawning players start at the `CrewQuarters` point. `MissionStart` puts everything back (door open, straps off, clamp off, nozzle plugged, gyro off, dock visible, shake and draft stopped).

Co-op: all of this runs on the server (fees, truth, shake, draft, overboard). Replicated: the checklist (on the game state), the launch state (exterior switch, lift-off, launch timer), the door state (server clock), strapped crate, clamp, plug, gyro and key; each crate's secured lock (kinematic on every machine, snapped to its exact spot); the ship volume's shake and draft state, so every screen shakes together within a ping. Late joiners get the checklist, the door and the dock/space state.

Debug (not in Shipping): `ChecklistStatus`, `CheckSign <Item|All>`, `PreflightAllDone`, `LaunchNow`, `DoorPop`, `LaunchStatus`, `ShipShake`, `ShipDraft`, `ShipStop`, `ShipKick`, `PropSecure`. They are no-ops in Shipping, but the Server RPCs still exist.

Code: `Source/ToTheMoon/Preflight/` (`PreflightChecklistComponent`, `LaunchSequenceComponent`, `HoldDoor`, `HoldDoorControl`, `TieDownPoint`, `CartBay`, `FuelPortSocket`, `GyroToggle`, `LaunchKey`, `PreflightCheckButton`, `ShipExteriorVolume`, `ShipMotionBridge`), `Physics/ShipInteriorVolume`, `Physics/HoldCart`, `Physics/ShipRumbleCameraShake`, `ACargoCrate::SetSecured/Kick`, `ToTheMoonGameMode` (crew quarters spawn), `UMissionTemplate::ConsequenceFees`. Content in `/Game/Preflight/`; test level `Lvl_CargoRun`.

Known issues (from code review, not yet tested):
- The server's trusted-position rule near crates could let a client be adopted into the pawn wall or a wall; confirm the wall sweep covers the pawn wall.
- Lost-overboard uses a segment test between 4 Hz samples: a crate teleported by the server (a reset, `CargoToHold`) can cross the exterior volume and count as lost.
- A crate swept off the dock while unstrapped may show as "fixed in flight" in the results line.
- Pre-snapshot truth (`true when signed`) replicates to clients inside the checklist struct; nothing player-facing shows it.
- Fee numbers are placeholders in code defaults (`FPreflightConsequenceFees`), not in `Data/`.
- Players standing on the doorway plane when the pawn wall appears may be pushed outside and fall out of the world (they respawn at the crew quarters).

## Arrival, docking, unload and crate damage

Status: **Built, needs playtest** (stage 4a-4c, 16 Dec 2026; code reviewed, editor-operator test pending). All numbers are PLACEHOLDERS (money for economy-designer, forces and impact speeds for physics-netcode). Spec: `Docs/ArrivalUnload_Plan.md`.

What the player sees and does:
- Flight length: Cruise ends by itself after 45 s and In-flight Events passes in 1 s (Cargo and Mixed runs). The HUD shows `Arriving at Gibby's Orbital Depot in 0:31`.
- Docking (Arrival, 12 s, automatic): a PA line ("Now docking ... hold on to something you are not delivering"), then `Docking T+3 s of 12 s` (amber). T+0.5 to T+7: a brake pushes loose crates toward the nose (the opposite of the launch) and every screen rumbles. T+8: the clamp clunk, one kick to every loose body (80 cm/s sideways to a random side, 30 cm/s up, up to 20 cm/s random) and a camera jolt. T+9: the stars outside the door are replaced by the depot berth, the pawn wall goes off and the doorway is open to walk through. T+12: Cargo Unload starts. Then the HUD reads `Docked at Gibby's Orbital Depot`. Held crates get 30% of the push and kick. Strapped crates are not moved.
- Cargo Unload (240 s soft slot, fee 750, once): `Delivery 2/3 on the pad | Aboard: C-02 | Damaged: C-03`. Unlatch, open the door, unstrap, and carry, drag, co-lift or throw each crate across the berth onto the DELIVERIES pad (`ADeliveryZone`, about 4 x 4 x 3 m). A crate counts while its centre is inside the box, also while held or stacked; if it rolls off it stops counting. The line turns green when every crate still to deliver is on the pad.
- Sign for delivery: hold Use on the SIGN FOR DELIVERY button on the depot desk. 1 s when every crate is on the pad, 3 s with a buzzer if any is not (`Sign with 1 undelivered (3 s)`). Never blocked, any crew member. The hold time is read from the tally when the first player starts holding and stays until nobody holds. The prompt shows only during Cargo Unload. Signing ends Cargo Unload and the director moves to Refuel.
- The receipt: frozen when Cargo Unload ends by any route (button, `MissionNext`, `MissionJump`, Complete), once per mission. Each crate gets one outcome: Delivered (on the pad), Undelivered (aboard, not lost, not on the pad: fee now = its type's forfeit fee x `UndeliveredFeeMultiplier` 1.0, ledger line "Undelivered: C-02 Standard (returned to sender)"), Lost (overboard, already charged) or Forfeited (left on the dock at Boarding, already charged). Delivered crates are stamped On time or Late (Late = not on the pad when the slot timer ran out) and Intact or Damaged (dent count). Damaged and Late cut pay at Payout (stage 6, x0.5 and x0.8); stage 4 only records them. HUD line from sign-off until `MissionStart`: `Receipt: delivered 3/3 (1 damaged, 1 late) | undelivered 0 | lost 0 | forfeited 1`.
- Jumping back into Cargo Unload after the receipt is frozen does not reopen it and charges nothing again.
- On entering Refuel or Payout the depot crew takes the delivered crates away (hidden, no collision, holders released) until `MissionStart`. Undelivered crates stay aboard.
- Crate damage: a hard knock dents a crate. The first dent makes it Damaged: its type's damaged material (red stencil) on every screen, a crunch sound, `Damaged: C-03` on the manifest line. More dents only raise the count. Tracked from `MissionStart` (Boarding throws count), reset to Intact at the next `MissionStart`. Placeholder thresholds (closing speed along the contact normal): Small 700, Standard 500, Fragile 300, Heavy 350 cm/s (the plan table says Heavy 400; physics-netcode tuned 350). For scale, a free fall of 50 cm lands at 313 cm/s and 100 cm at 443. Setting a crate down gently = look at the floor before Drop.
- Not dents: players never dent crates (walking into one, the holder, a crate thrown at a friend); a holder setting a crate down (contacts from below while held); a contact that was already touching in the last 3 frames; 1 s after a reset or any server teleport; 0.3 s after a grab; while strapped; outside a running mission; one dent per 0.5 s. A knock from a lighter body counts less (2 x its mass / both masses, full against walls and the floor). While the ship moves knocks count harder: launch x6, docking brake x4, for 1 s after the clunk x3 (loose crates only; held ones are not scaled), so a slow slide into the door still dents the Fragile crate.

Exterior (three states, replicated on the launch sequence): HomeDock until lift-off, Space until the clamp, then Depot until `MissionStart`. Actors tagged `ShipExterior_Dock`, `ShipExterior_Space` and `ShipExterior_Depot` are shown (with collision, except Space which never collides) only in their state. The pawn wall and lost overboard run only while the exterior is Space, so in Arrival they stay on until T+9 (a crate thrown out of the open door before the clamp is lost) and at the depot a crate carried across the berth is not lost. After lift-off, late joiners and respawns start at `CrewQuarters`, also at the depot. Tie-down points keep their in-flight strap range after lift-off. A debug jump into Arrival or later without a launch does the lift-off bookkeeping with no shake and docks at once; `MissionNext` mid-docking stops the brake, skips the clunk and docks at once.

Movement fix (same stage): after the server teleports a remote player (TeleportTo, the ground crew shuttle, any move over 30 cm between its own moves) the client-position trust near crates is off until the client's first in-sync move (at most 2 s), so the client's older moves cannot undo the teleport. Log line `[Move] ... server teleport`.

Co-op split: all of it runs on the server (docking timeline, brake, clunk, tally, receipt, fees, dents, crate removal). Replicated: the arrival state (docking flag, start time, length, destination) and the delivery receipt (one struct each, on the game state), the exterior value, each crate's condition and dent count (on its cargo item), the sign button's hold latch, and the crates themselves as usual. The damaged look and crunch run on every machine from the replicated count. HUD lines are debug lines, compiled out of Shipping.

Debug (not in Shipping; Server RPCs exist but are empty): `DockNow` (after lift-off, before the unload: docks with no motion and jumps to the phase after Arrival), `ArrivalStatus`, `DeliveryStatus` (live tally), `DeliveryReceipt` (frozen table with who signed and time left), `CargoToZone <Id|All>` (teleports crates onto the pad, only while docked, no dent), `SignDelivery` (no reach or hold), `CrateDamage <Id>` (one dent), `CrateStatus`; cvar `cargo.Crate.ImpactDebug 1` logs every knock of 100 cm/s or more and why it did or did not count (tuning aid, also exists in Shipping but only logs).

Code: `Source/ToTheMoon/Arrival/` (`ArrivalTypes.h`, `ArrivalSequenceComponent`, `CargoDeliveryComponent`, `DeliveryZone`, `DeliverySignButton`, `ArrivalMotionBridge`), `Cargo/CargoItemComponent` (condition), `Cargo/CargoCrateType` (`HardImpactThresholdCmS`, `DamagedMaterial`, `DamageSound`), `Cargo/CargoManifestComponent` (`RemoveDeliveredCrate`, reset), `Physics/CargoCrate` (`OnHardImpact`, `EvaluateHardImpact`), `Physics/ShipInteriorVolume` (`StartDockingBrake`, `KickAllLoose`, `GetImpactSpeedScale`), `Preflight/LaunchSequenceComponent` (exterior, `DockAtDepot`), `Mission/` (`AutoAdvanceSeconds`, `DestinationName`, `DockingTuning`, `DeliveryFees`), `ToTheMoonCharacterMovementComponent` (teleport trust), `ToTheMoonGameState`, `ToTheMoonHUD`, `ToTheMoonPlayerController`, `ToTheMoonGameMode`. The bridge compiled to the real physics-netcode APIs in this branch (brake, kick, hard impact event all present; the log says "physics-netcode API" at BeginPlay). Content: the depot berth, pad, desk and button in `Lvl_CargoRun`, one damaged material per crate type.

Known issues (from code review, not yet tested):
- A crate that falls out of the world while docked is reset to its placed spot (`ACargoCrate::FellOutOfWorld`), not marked Lost as the plan says; it reappears on the berth and the depot void is a Should.
- Lost overboard is not checked at the depot: a crate that ends up outside the pad is just Undelivered. A crate inside the exterior volume at the moment of the clamp is not lost.
- The sign hold time is latched from the tally (4 Hz plus ping): a client whose copy says "all delivered" can finish a 1 s hold while the server latched 3 s; the server refuses it and the player must hold again.
- A late joiner can hear one crunch per already damaged crate on joining (the "shown dent count" starts at 0 in BeginPlay, before the first update).
- Jumps back (`MissionJump Cruise` after docking) leave the exterior on Depot; jumping back into Cargo Unload after the receipt cannot sign again (use `MissionNext`).
- With no `ADeliveryZone` in the level the zone list is searched with an actor iterator for every crate on every 4 Hz tally (cheap, but wasteful); the log warns once.
- Fees are code defaults on `UMissionTemplate` (`DeliveryFees`) and the crate type's forfeit fee, not in `Data/`.
- Launch scale x6 means a Small crate dents only with a hard hit and the Fragile one dents on almost any slide: retune with `cargo.Crate.ImpactDebug 1` after the first test.

Playtest checklist: `Docs/ArrivalUnload_Plan.md`, "Review and playtest checklist".

## Refuel (milestone 3, stage 5)

Status: Built, needs playtest (code reviewed 16 Dec 2026, editor-operator testing in parallel). Plan: `Docs/RefuelPayout_Plan.md`. Numbers: `Docs/Economy.md` ("Refuel").

- What the players do: after signing for delivery the pump station at the depot opens. Take the depot nozzle out of its holster (grab it; it is locked until the refuel opens), carry it to the ship's fuel port and push the spout in (tip within 25 cm of the socket, within 35 degrees of straight, held 0.15 s, only while someone holds it: a thrown nozzle does not seat). Then hold Use on the pump handle to pump. The nozzle points where you look while you hold it.
- Pump: the handle is a continuous hold (full flow 40 L/s while E is down). The clip is an instant toggle that gives half flow (20 L/s) hands-free. Tank 2000 L, arrives at 25 percent, shuts off by itself at full. Readouts on the pump (tank percent, pump on or off, pressure lamp) and a ring lamp plus dial on the ship's port, all on every machine.
- Surges: the first one after 6 s of flow, then every 10 to 16 s of flow. The pressure lamp and ring lamp blink amber for 1.2 s (warning). If anyone is holding Use on the port or the seated nozzle ("Hold the nozzle in", any number of players) the surge is braced and the nozzle stays. If nobody is, the nozzle pops out about 1.5 m and sprays for 2 s (spill = current flow x 2 s). A warning cancels if the nozzle is pulled out first. Once warned, the surge comes even if the handle is let go.
- Hose: the depot nozzle is on a 12 m hose (`UHoseTetherComponent`, server pull plus a cosmetic cable on every machine). A held nozzle is kept inside the hose length on the holder's own machine too; walk on and it is pulled out of your hands and tugs back toward the pump. Players are never pulled.
- Use on the seated nozzle counts as Use on the fuel port (the "Use redirect"): same brace.
- Depart: during Refuel the launch key reads "Depart". Hold it 1 s when the tank is full, the hose is in the holster and everyone is aboard; 3 s with the buzzer if not. The prompt gives the reason (tank, hose, crew outside). The hold time is latched when the first player starts holding and replicated, like the launch key. Finishing the hold advances Refuel to Payout.
- Close (once, by any route: depart, `MissionNext`, `MissionJump`, jumping past it): all pump holds end, then the ledger gets, category Fuel (Economy.md prices): "Fuel: N L at <depot>" = litres x 0.4; one spill line per pop-out = litres x 0.4 + 60; "Emergency top-up" if the tank is short = litres short x 1.0 + 250 call-out; "Drove off with the depot's fuel hose" 400 if the nozzle is still seated (the nozzle is reeled back to the holster, camera jolt, message to everyone); "Hose left out" 150 if the nozzle is loose and not holstered. A depot crew shuttle (category Crew, 200 per player) moves anyone still outside the ship into crew quarters. A skipped Refuel closes as "arrived with 25 percent, nothing pumped": the whole shortfall is billed.
- Refuel slot: 120 s soft timer, late fee 100 (once). The pump stays usable after it runs out.
- Solo timer: with exactly one player connected when a timed phase starts, that phase's timer is x1.25 (`SoloTimerMultiplier` on the template). Read once at phase start; a player joining or leaving mid-phase does not change a running timer. Boarding starts at mission start, so a host who starts alone and is joined later has a solo Boarding timer.
- Fee categories: every `RecordFee` now names a statement group (Late fees, Cargo losses, Checklist consequences, Crew, Fuel, Bonuses, Other). `Other` logs a warning. `MissionStatus` prints the category.
- Held aim and grab-releases-lock (physics-netcode): a grab on the depot nozzle while it is secured in the holster or the port unlocks it into the grabber's hands, only while the refuel is open (the rule is set by the pump station and replicates). Launch shake scale is now x10 (was x6).
- Co-op split: everything runs on the server (flow, surges, seat, fees, depart). Replicated: the refuel state on the game state (open, closed, tank, pumped, flow, clip, handle held, seated nozzle, bracer list, surge state, spill counts), the latched depart hold, the nozzle's lock and grab rule, the hose and aim properties.
- Debug (not in Shipping; Server RPCs exist but are empty): `RefuelStatus` (any machine), `NozzleToPort`, `RefuelFill <pct>`, `FuelSurge`, `Depart` (like finishing the key hold, no reach), `HoseTether [status|attach|detach|length|aim|lockgrab]`.
- Code: `Source/ToTheMoon/Refuel/` (`RefuelTypes.h`, `RefuelComponent`, `FuelPumpStation`, `FuelPumpControls`, `RefuelBridge`), `Physics/HoseTetherComponent`, `Preflight/FuelPortSocket` (brace mode, seat), `Preflight/LaunchKey` (depart), `Preflight/LaunchSequenceComponent::ShuttleCrewAboardAtDepot`, `ToTheMoonPlayerController` (continuous hold, redirect, `ServerEndAllUsesOn`, `OnUnPossess`), `Cargo/UseInteractable.h` (`IsContinuousHold`, `CanContinueUse`).

Known issues (from code review, not yet tested):
- A player who disconnects while bracing may leave a dead bracer entry for up to about a minute (the player state is cleaned up before the hold ends, so the bracer is not removed; the tick only drops entries once garbage collection has nulled them). Surges count as braced meanwhile.
- A pop-out with the handle already let go (flow 0) costs only the 60 cleaning fee and no litres.
- A nozzle that falls out of the world is reset unlocked to its placed transform, not re-holstered (it re-holsters if put back in the cone, or at close with the 150 hose fee).
- Hose slack is measured from the station reel; past 5 m beyond the hose end the pull gives up and logs a warning (a teleport is not "pulled back").
- Solo scale uses the player count at phase start (see above).
- Fees and tuning are code defaults on the template (`RefuelTuning`, `FuelPrices`), not in `Data/`.

Playtest checklist: `Docs/RefuelPayout_Plan.md`, "Review and playtest checklist".

## Payout and the results screen (milestone 3, stage 6)

Status: Built, needs playtest. Plan: `Docs/RefuelPayout_Plan.md`. Numbers: `Docs/Economy.md` ("Payout", "Crates").

- The run summary (`FRunSummary`, replicated on the game state's `UPayoutComponent`) is built on the server on entering Payout, after the delivery receipt is frozen and the refuel is closed (it waits up to a few seconds, then builds with what there is). It is rebuilt whenever the ledger, receipt, refuel or checklist changes while in Payout, and marked final when the mission completes (`OnRunCompleted`, fired once).
- Pay per crate = the crate type's `DeliveryPay` x the template's `ContractPayMultiplier` x 0.5 if Damaged x 0.8 if Late, rounded per crate. Type values: Small 350, Standard 600, Fragile 950, Heavy 1200 (total 3100). Undelivered, lost, forfeited and smashed crates pay 0 (their fees are already on the ledger).
- Bonuses (not ledger lines): By the book +150 (all five checks Done, launched before the launch slot ran out); Quick turnaround (every crate delivered intact and on time, signed with enough time left, amount from `FDeliveryFees`).
- Net = pay + bonuses - all fees. It can be negative ("NET LOSS", red).
- Rating by net / best possible net, where best possible net = full delivery pay minus a full-fill fuel bill (3100 - 600 = 2500). EXEMPLARY at 0.85 or more with no crate lost, forfeited, undelivered or smashed. ADEQUATE at 0.25 or more. SEE ME below that or when net is negative. If the best possible net is 0 or less the rating is ADEQUATE unless net is negative. Gibby's line is chosen once per mission (same on every machine).
- The results screen (`URunResultsWidget`, built in code, no asset): shown on every machine while the phase is Payout or Complete and a summary exists (late joiners too). Header (contract, destination, run time, crew), crate table, bonuses, fees grouped by category, fuel line, checklist line, net, best possible net, the stamp with a slam sound. UI-only input with the mouse on; Esc does not close it. Only the host sees an enabled CONTINUE.
- Next run: the host's CONTINUE (`ServerRequestNextRun`) must come from the host's own controller. It finishes Payout, finalises the summary and starts a new mission of the same run type next tick. `NextRun` (console, not in Shipping) works from any player. A second press while it is queued is refused.
- HUD fallback line: `Payout: pay 3,100 | bonus 150 | fees 750 | NET 2,500 | EXEMPLARY | final`.
- Debug: `PayoutStatus` prints the whole statement from this machine's replicated copy, plus server flags on the host.
- Code: `Source/ToTheMoon/Payout/` (`PayoutTypes.h`, `PayoutComponent`, `RunResultsWidget`), `Mission/MissionTemplate` (`ContractName`, `ContractPayMultiplier`, `PayoutTuning`, `OrDefaults`), `Cargo/CargoCrateType.h` (`DeliveryPay`), `ToTheMoon.Build.cs` (SlateCore).

Known issues (from code review, not yet tested):
- With launch shake x10 the Fragile crate dents on nearly every launch: its pay halves (-475), net 2025 of 2500 = 0.81, under the EXEMPLARY line (0.85) unless By the book (+150) or a clean launch. Economy-designer to look at this.
- No persistent money yet: net profit is only shown, nothing is banked (milestone 4).
- The whole summary (strings, FText, arrays) is replicated again on every rebuild; fine for 3 to 6 crates, watch if runs get bigger.
- Debug RPC `ServerRequestNextRun(true)` is reachable from any client in non-Shipping builds (any player can start the next run); Shipping forces host-only.

Playtest checklist: `Docs/RefuelPayout_Plan.md`, "Review and playtest checklist".

## Sounds (placeholder)

Status: **Built** (16 Dec 2026). 25 synthesized placeholder effects (`Tools/Audio/synth_sfx.py`, sources in `Art/Audio/SFX/`, list in `Art/Audio/README.md`) imported to `/Game/Audio/SFX/`. Assigned: crate dents (Fragile has its own), pump thrum (loops), surge warning, brace thunk, pop spray, seat clunk, full ding, hose rip, pump handle clank, clip click, check-button sign, launch key and delivery buzzers (loop while held), results stamp (`/Game/Payout/WBP_RunResults`, set as `RunResultsWidgetClass` on `BP_FirstPersonPlayerController`). 3D sounds use `ATT_SFX_Small/Medium/Large`. Imported but not wired (no code slot yet): ClampClunk, LaunchRumble, PAChime, HoldDoorSlide/Bang/Latch, DraftWind, CrateBump, ButtonPress, KeyTurn. Verified in 2-player PIE with `au.Debug.ListWaves` (thrum loops and dents play on both machines). No pitch variation yet (needs a Modulator Sound Cue built by hand).
