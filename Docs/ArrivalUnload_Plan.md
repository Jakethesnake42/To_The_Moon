# Arrival and Unload Plan (milestone 3, stage 4: docking at Gibby's Orbital Depot and the timed cargo unload)

**Status: built, pending test (16 Dec 2026).** Stages 4a-4c are in code on branch `claude/arrival-unload` (see "Review and playtest checklist" at the end); 4d (level and Blueprints) is editor-operator's test run; 4e (Should items) is not built. Expands stage 4 of `Docs/MissionFlow_Plan.md` (section 7 Arrival, section
8a Cargo unload, Build stages). Builds on stage 2 (`Docs/CargoBoarding_Plan.md`: grab/carry, manifest, hold volume,
Ready button) and stage 3 (`Docs/PreflightChecks_Plan.md`: straps, door, exterior switch, lost overboard, consequences
settling at Arrival), as recorded in `Docs/Mechanics.md`.

Jake was away and asked Claude to make the design calls. Every call he has not made himself is marked
**[Claude, 16 Dec 2026]** = "Decided by Claude while Jake was away (16 Dec 2026)". The list is repeated under
"For Jake to review" at the end. All numbers are placeholders: money for economy-designer, forces, masses and impact
speeds for physics-netcode.

## Goal and player fantasy

The flight is over. A clang, a lurch, and the depot's rusty docking arm has the ship. Through the cargo door: Gibby's
Orbital Depot, a painted DELIVERIES pad at the far end of the berth and a big clock that started the moment the clamps
closed. The slot is rented by the minute. Unlatch the door, undo the straps, get every crate across the berth onto the
pad, set the fragile one down like it's made of eggs (it is), and sign for the lot before the clock runs out.

The fantasy: "Okay, okay, who strapped this one? It won't come off. Wait, why is the glass crate cracked? Who threw
the glass crate at launch?" Stage 4 is where the earlier stages send their bill: the throw at Boarding, the skipped
strap at Launch and the open door in Cruise all show up on the delivery receipt.

The lessons the numbers must teach:
- **Late is always better than undelivered** (same lesson as Boarding).
- **Gentle is worth it:** a damaged crate still pays, but noticeably less, so carrying the fragile crate slowly is the
  right call even against the clock.

## How it plays (2 players, cargo run "Depot Run 001")

1. **Cruise ends by itself.** The HUD shows `Arriving at Gibby's Orbital Depot in 0:31`. When it reaches zero the
   director moves through In-flight Events (empty until the events stage) into **Arrival** **[Claude, 16 Dec 2026]**.
2. **Docking (Arrival, about 12 s, automatic).** A PA line ("Now docking at Gibby's Orbital Depot. Please hold on to
   something you are not delivering."), a red DOCKING lamp, every screen rumbles. The ship brakes: everything loose
   slides toward the **nose** (the opposite of the launch). At T+8 s the clamps close with a CLUNK: a sharp sideways
   jolt for every loose body and every camera. At T+9 s the stars outside the cargo door are replaced by the depot
   berth, and the doorway is open to walk through. At T+12 s the director moves to **Cargo Unload** by itself.
3. **Cargo Unload (240 s soft slot timer, fee 750, existing).** The HUD shows
   `Delivery 0/3 on the pad | Aboard: C-01, C-02, C-03 | Damaged: C-03`.
4. The crew opens the hold: unlatch (hold 1.5 s) and press the door button (existing). Strapped crates are locked and
   cannot be grabbed ("Strapped down"): hold Use on each tie-down point for 1 s to unstrap (existing).
5. Carry, drag, co-lift or throw each crate out of the door, across the berth and onto the DELIVERIES pad. A crate
   counts the moment its centre is over the pad. The tally updates live on both screens.
6. Hard knocks dent crates. A dented crate turns red-stencilled ("DAMAGED") for everyone and shows on the manifest
   line. The fragile crate dents from a drop at carry height: look at the floor before letting go to set it down.
7. If the slot clock runs out: the existing one-off late fee, amber OVERTIME. Every crate not yet on the pad at that
   moment will be stamped **Late** on the receipt. Unloading carries on.
8. Someone holds the **SIGN FOR DELIVERY** button on the depot desk beside the pad: 1 s when every crate aboard is on
   the pad, 3 s with a buzzer if any are not ("Sign with 1 undelivered (hold 3 s)"). Cargo Unload ends, the receipt is
   frozen and printed (HUD line and `DeliveryReceipt`), and the director moves to **Refuel** (stage 5 placeholder).
9. On entering Refuel, the depot crew takes the delivered crates away (removed for everyone). Undelivered crates stay
   aboard: "returned to sender".

## Decisions

### 1. Ending the flight

- **Cruise lasts a fixed flight time** (placeholder 45 s for Depot Run 001), then the director advances by itself.
  **In-flight Events** passes straight through (placeholder 1 s) until the events stage gives it content
  **[Claude, 16 Dec 2026]**. Built as a generic director field, `AutoAdvanceSeconds` on `FMissionPhaseEntry`
  (0 = never; the crew or another system ends the phase). Set per phase in the template; the built-in fallback
  (`MakeDefaultPhases`) gets the same values for Cargo and Mixed.
- 45 s leaves time for the unlatched door to pop (Cruise + 8 s) and for the crew to fix things or prepare for unload.
- The HUD shows `Arriving at Gibby's Orbital Depot in 0:31` during Cruise and In-flight Events (time left of the
  auto-advance, summed over both phases). The destination name is a new template field `DestinationName`.
- Not a soft timer: no fee, no OVERTIME. It is the length of the trip.

### 2. The docking moment (Arrival)

Automatic in the Must version **[Claude, 16 Dec 2026]**: no new pilot control, so the smallest stage 4 is all about
the unload. The ship never moves; the sky and forces fake it.

| Time (placeholder) | What happens | Who sees it |
| --- | --- | --- |
| T+0 | Arrival entered. PA line, DOCKING lamp (Should), docking HUD line `Docking T+3 s of 12 s`. | Everyone |
| T+0.5 to T+7 | **Brake:** a nose-ward push on every unsecured body in the ship volume, about 0.25 g with small jolts, ramped in and out. Camera rumble on every client. | Everyone |
| T+8 | **Clamp clunk:** one kick to every unsecured body in the ship (about 80 cm/s sideways plus a 30 cm/s hop), a sharp camera jolt, a loud clang. | Everyone |
| T+9 | **Exterior switch to the depot:** starfield hidden, depot set shown with collision, pawn wall off. | Everyone (replicated) |
| T+12 | `AdvancePhase` to the next phase (Cargo Unload on a cargo run; Shore Leave on a passenger run later). | Director |

- **Why the brake points at the nose:** at Launch loose cargo piles against the cargo door. Braking sends it back up
  the hold, away from the door the crew now needs it at. Crews who unstrapped everything during Cruise to save time
  get their crates slid to the far end and bumped by the clunk. That is the trade-off: unstrap early and chase the
  crates, or unstrap on the clock.
- **Held crates** get the same reduced push as in the Launch (physics-netcode's existing held scale). Holding a crate
  through the docking is a legitimate "brace".
- **The door during the approach:** the exterior is still space until T+9 s, so the pawn wall stays on and lost
  overboard keeps checking until the clamp (see 3). The draft stops at Arrival as now (stage 3 `Land`). Opening the
  door during the approach is allowed and saves a few seconds.
- **Checklist consequences** still settle on entering Arrival (existing stage 3 behaviour, unchanged).
- **`MissionNext` during Arrival** skips the rest of the approach: brake stopped, clunk skipped, exterior switched to
  the depot at once, then the next phase. A **debug jump into Cargo Unload or later** without passing Arrival docks
  at once with no motion.
- **A debug jump into Arrival or later without lift-off** (for example `MissionJump CargoUnload` from Boarding) first
  runs lift-off bookkeeping with no shake (manifest close, checklist snapshot, ground crew sweep), exactly as stage 3
  does for a jump into Cruise, then docks at once. So every test can start from `MissionJump CargoUnload`.

### 3. Three exteriors: home dock, space, depot

- Stage 3 has two sets: `ShipExterior_Dock` and `ShipExterior_Space`. Stage 4 adds a third, `ShipExterior_Depot`
  **[Claude, 16 Dec 2026]**. The replicated launch state becomes one value, `Exterior = HomeDock | Space | Depot`:
  - **HomeDock:** not lifted off (Boarding, Pre-flight Checks, or after `MissionStart`).
  - **Space:** lifted off and not docked (Launch, Cruise, In-flight Events, and Arrival until the clamp).
  - **Depot:** docked (Arrival after the clamp, Cargo Unload, Refuel, Payout).
- **Change from stage 3:** entering Arrival no longer brings the home dock back. The home dock stays hidden from
  lift-off until the next `MissionStart`.
- **The depot berth stands where the home dock stood**, outside the same cargo door, deck flush with the hold floor.
  Only one of the two sets ever has collision on. This keeps the level small and every distance from stage 2 the
  same.
- **Pawn wall and lost overboard follow the exterior, not the phase:** both are on only while the exterior is Space.
  Once docked, `AShipExteriorVolume` (which overlaps the berth just outside the door) must not remove crates the crew
  carries out. This is the one rule most likely to be missed; see Gotchas to add after the build.
- Like every exterior switch, it runs on every machine from the replicated value, in the OnRep and in BeginPlay
  (`Docs/Gotchas.md`, non-replicated level actors).
- **Late joiners and respawns** after lift-off always spawn at `CrewQuarters` inside the ship, also at the depot
  (they walk out of the door) **[Claude, 16 Dec 2026]**. `IsShipInFlight` becomes "lifted off this mission".

### 4. Crate condition: intact or damaged

Stage 2 promised that throwing the fragile crate would come back in stage 4. Condition starts here
**[Claude, 16 Dec 2026]**.

- **Two states for Must: Intact and Damaged.** A crate is damaged by its first hard impact. Each further hard impact
  adds a dent to its count (shown on the receipt, no extra effect in Must).
- **Tracked all mission long**, from `MissionStart`: drops and throws at Boarding, the launch slide into the door, the
  cart running into a stack, the docking clunk, the carry across the berth. Reset on `MissionStart`.
- **Hard impact (server only):** the crate hits anything (floor, wall, door, another crate, the cart) with an impact
  speed along the contact normal above its type's threshold. One impact per crate per 0.5 s (one crash = one dent).
  Ignored: while secured (strapped), for 1 s after a server teleport or reset, and contacts with the crate's own holder.
- **What each type should survive (physics-netcode turns these into thresholds; placeholders in brackets):**

  | Type | Survives | Dented by | Placeholder threshold |
  | --- | --- | --- | --- |
  | Small | Throws onto the floor, drops | A full-speed throw into a wall or door frame | 700 cm/s |
  | Standard | Drops from carry height, the docking clunk | The launch slide into the door, a fall off a stack | 500 cm/s |
  | Fragile | Being set down by looking at the floor first, slow pushes | A drop from carry height, any throw, the launch slide | 300 cm/s |
  | Heavy | Being dragged, co-lift set-downs | A fall from more than about half a metre | 400 cm/s |

- **Setting a crate down gently** uses what already exists: the hold point is 1.2 m along the view, so looking at the
  floor lowers the crate to just above it before Drop. The prompt or a loading-screen tip teaches it ("Look down to
  set it down"). No new input.
- **What players see:** the damaged crate swaps to its type's damaged material (a red "DAMAGED" stencil look) on every
  machine, with a crunch sound (Fragile: crunch and glass tinkle). The manifest line lists `Damaged: C-03`.
- **Should:** Fragile becomes **Smashed** on its second hard impact: it pops open, a few cosmetic bits spill, it is
  still carried and delivered for the paperwork but pays nothing. Dented mesh variants instead of a material swap.
- **Not in stage 4:** damage from being crushed under a stack, from players walking into crates, or wear over time.

### 5. The delivery zone, tally and sign-off (the Boarding mirror)

The unload reuses the boarding pieces turned around **[Claude, 16 Dec 2026]**:

| Boarding (stage 2) | Unload (stage 4) |
| --- | --- |
| Hold volume, centre-inside rule | `ADeliveryZone` (the DELIVERIES pad), same centre-inside rule |
| Live manifest line, 4 Hz check during Boarding | Live delivery line, 4 Hz check during Cargo Unload |
| Ready to Launch button, hold 1 s | SIGN FOR DELIVERY button, hold 1 s (3 s with undelivered crates) |
| Freeze on leaving Boarding by any route | Receipt frozen on leaving Cargo Unload by any route |
| Forfeit fee per crate left on the dock | Undelivered fee per crate left aboard |
| Ground crew remove left-behind crates at Launch | Depot crew remove delivered crates at Refuel |

- **Which crates the receipt covers:** every crate on the manifest. Crates forfeited at Boarding and crates lost
  overboard in flight are already settled; they appear on the receipt for the full picture and never count toward
  the tally. The tally is `on the pad / still to deliver` where "to deliver" is every crate aboard at lift-off and not
  lost.
- **Delivered rule:** the crate's centre is inside the zone box (floor to about 3 m), whether moving, held or
  stacked. Generous and readable like boarding ("it's on!"). A crate that topples off a sloppy stack and rolls off the
  pad stops counting. Strapped crates cannot be on the pad (they are locked in the hold).
- **One zone in the test level.** Labelled pallets per consignee (read the label, pick the right pallet; wrong pallet
  = re-sort fee) are a Should, for a second reading-and-sorting job.
- **The SIGN FOR DELIVERY button** stands on a small depot desk beside the pad, outside the ship, so somebody has to be
  on the berth to finish. Any crew member. Hold Use 1 s when the tally is complete; 3 s with a buzzer when any crate
  is still to deliver (the launch key rule). Never blocked: signing with crates aboard is the "we give up" option.
  Refused outside Cargo Unload with a `[Mission]` message, and the prompt only shows during Cargo Unload.
- **The receipt is frozen when Cargo Unload ends by any route** (button, `MissionNext`, `MissionJump`, Complete),
  once per mission, like the manifest freeze. Each crate gets one outcome:

  | Outcome | When | Stamps | Money now (ledger) | Money at Payout (stage 6) |
  | --- | --- | --- | --- | --- |
  | Delivered | On the pad at sign-off | Intact or Damaged (n dents); On time or Late | none | Delivery pay, cut if Damaged and/or Late |
  | Undelivered | Aboard at lift-off, not lost, not on the pad at sign-off | Intact or Damaged | "Undelivered: C-02 Standard (returned to sender)" = that type's forfeit fee | No pay |
  | Lost | Lost overboard in flight (stage 3) | - | Already charged in flight | No pay |
  | Forfeited | Left on the dock at Boarding (stage 2) | - | Already charged at Boarding | No pay |

- **On time or Late:** when the slot timer runs out (the director's timer-expired event), the server notes which
  crates are on the pad at that moment. A crate delivered at sign-off that was not on the pad at expiry is Late. If
  the timer never ran out, every delivered crate is on time.
- **Jumping back into Cargo Unload** after the receipt is frozen does not reopen it and charges nothing again.
- **The receipt line** (HUD, from sign-off until `MissionStart`):
  `Receipt: delivered 3/3 (1 damaged, 1 late) | undelivered 0 | lost 0 | forfeited 1`. `DeliveryReceipt` prints the
  full table: id, type, outcome, condition, dents, on time or late, signed by, sign time and time left or overtime.
  Stage 6 reads the same replicated receipt for the payout screen.
- **Should: the paper receipt.** A slip (about 0.2 kg card, grabbable) pops out of the stamp machine on the desk with
  the same lines, so the crew can carry it, drop it, or wave it at each other.

### 6. Leaving the depot: hooks for stages 5 and 6

- **Refuel (stage 5):** the sign-off advances to Refuel, which stays untimed and empty in stage 4 (`MissionNext` to go
  on). Entering Refuel by any route removes delivered crates (the depot crew's forklift, off-screen), using the
  manifest's existing removal path. The exterior stays Depot, so stage 5 can put its pump and hose on the berth
  (tagged `ShipExterior_Depot`).
- **Payout (stage 6):** reads the frozen receipt (outcome, condition, dents, late) plus the fee ledger. Stage 4 adds no
  pay lines itself; it only records what stage 6 needs.
- **Mixed runs (milestone 5):** Cargo Unload and Shore Leave run side by side; the sign-off closes the cargo side only.
  Noted as a hook, not built here.

### 7. Co-op: 1, 2 and 4 players

- **2 players:** the natural split is Loadmaster in the hold (unlatch, unstrap, push crates to the door) and a runner
  on the berth (carry to the pad, stack, keep the stack from toppling). Both meet for the Heavy co-lift across the
  berth. Whoever is on the pad last signs. During docking, both grab a loose crate to "brace" it, or shout.
- **1 player:** same job, one pair of hands: unstrap, carry, drag the Heavy solo (about a third of walking speed). The
  240 s slot is tight solo with four crates; it is soft, so going over costs one fee and some Late stamps.
- **4 players:** two unstrap and feed the door, two run the berth; the Heavy needs two of them. More crates later.
- **Join late:** spawns at `CrewQuarters` in the ship, sees the tally, damage stamps, door state and the depot
  outside (all replicated). **Drop out:** whatever they held is released (existing); a co-lifted Heavy falls back to a
  drag; a hold on the sign button lets go.
- **Why it needs a friend:** straps, the door and the carrying all happen in different places at once, and the Heavy
  needs two to lift. Unstrapping the bottom crate of a stack while your friend holds the top one is the funny bit.

### 8. Mission restart

`MissionStart` (from anywhere, including mid-docking and after the receipt) puts everything back: exterior to the
home dock, docking motion stopped, conditions back to Intact (damaged materials off), the tally and receipt cleared,
delivered crates back on their dock spots (existing manifest reset), the on-time set cleared. Per-mission state
resets in `OnMissionStarted`, and "leaving Cargo Unload" uses an own open flag, never `OldPhase`
(`Docs/Gotchas.md`).

## Server / client split

| Piece | Runs on | Notes |
| --- | --- | --- |
| Auto-advance of Cruise and In-flight Events | Server (director timer) | HUD reads the replicated phase state and template time |
| Docking timeline, brake, clunk kick, `AdvancePhase` | Server | Bodies replicate as now; replicated docking state (start time, length) drives the HUD line |
| Camera rumble and clunk jolt | Each client, from the replicated shake state | Existing ship volume pattern |
| Exterior value (HomeDock / Space / Depot), pawn wall | Server decides; every machine applies from the replicated value | OnRep plus BeginPlay |
| Lost overboard | Server, while exterior is Space | Existing 4 Hz check |
| Hard impacts, dents, condition | Server (physics hit events) | Condition and dent count replicate on the crate's item component; the damaged material is applied on each machine from it |
| Tally (4 Hz during Cargo Unload), on-time set, receipt freeze, undelivered fees | Server | Receipt replicated as one struct on the game state; fees through `RecordFee` |
| Sign button press | Client Use input, existing Server RPCs | Server checks phase, reach, line of sight; hold time read from the tally on the server when the hold starts |
| Delivered crate removal at Refuel | Server | Existing removed flag replicates |
| HUD lines | Each client from replicated state | Debug lines, compiled out of Shipping |

## Controls

No new inputs. Everything uses the existing Grab, Throw and Use.

| Thing | Input | Hold |
| --- | --- | --- |
| Latch lever (unlatch) | Use | 1.5 s (existing) |
| Door button | Use, instant (existing) | - |
| Tie-down point (unstrap) | Use | 1 s (existing) |
| Crates | Grab, drop, throw; look at the floor before Drop to set down gently | - |
| SIGN FOR DELIVERY button | Use | 1 s, or 3 s with any crate undelivered |

## Physics objects and failure states

| Object | Rough mass / size | Notes and failure |
| --- | --- | --- |
| Crates | as stage 2 (Small 10 kg, Standard 35, Fragile 20, Heavy 120) | Slide to the nose on the brake; dented by hard impacts; stacks on the pad topple and roll off it; a crate wedged in the doorway blocks everyone. |
| Hold cart | about 70 kg (stage 3) | Not cargo. Unclamped it rolls on the brake. Emergent use: load crates on it and push them across the berth (sloppy, funny, allowed). |
| Door leaf | kinematic | Must be unlatched and opened. Shutting it on a crate in the doorway shoves the crate (existing). |
| Depot berth deck | static, about 10 x 8 m, flush with the hold floor | Railings on the open sides in Must, so nothing falls off. |
| Delivery zone | volume, about 4 x 4 m, floor to 3 m | No lip: a sloppy stack tips off it. |
| Sign button, depot desk | fixed | Use target only. |
| Paper receipt (Should) | about 0.2 kg card | Grabbable; can be dropped, thrown, lost. |

Failure states, from funniest down: the fragile crate thrown at launch arrives cracked; the stack on the pad topples
and two crates roll off just before sign-off; the crew signs at 1 s with a crate still strapped in the hold; crates
unstrapped early slide to the nose during the brake; the Heavy jams in the doorway; the clock runs out (Late stamps).

**Should: an unrailed berth edge** over the depot's open bay. A crate whose centre falls below the berth into a
"depot void" volume is lost ("Dropped into the depot void: C-02", fee = declared value, like lost overboard). Until
then the test berth has railings, and a crate falling out of the world while docked counts as lost, never as a reset
to its home-dock spot.

## Economy hooks (placeholders for economy-designer)

| Line | When | Placeholder |
| --- | --- | --- |
| Unload slot late fee | Cargo Unload timer runs out, once (existing) | 750 |
| Undelivered, per crate ("returned to sender") | Sign-off | That type's forfeit fee (Small 150, Standard 300, Fragile 500, Heavy 600) |
| Damaged crate delivery pay | Payout (stage 6) | x0.5 of the crate's delivery pay |
| Late crate delivery pay | Payout (stage 6) | x0.8 of the crate's delivery pay |
| Smashed fragile (Should) | Payout | x0 |
| Dropped into the depot void (Should) | When it falls | The type's declared value |
| Quick turnaround bonus (Should) | Sign-off with every crate delivered intact and at least 60 s left on the slot | 200 |

How they should feel:
- The order a crew should learn, best to worst: intact on time > intact late > damaged on time > damaged late >
  undelivered > lost. Every step down should be visible on the payout.
- **Damaged** should sting enough that the slow fragile carry is clearly worth it, but a dented crate on the pad must
  always beat leaving it aboard.
- **Late** is a smaller cut than damage: rushing and breaking things is worse than being slow.
- **The slot fee** is the same weight as the boarding late fee: a nudge.
- **Undelivered** must always cost more than delivering late and damaged, so signing early is never a trick.
- **Quick turnaround:** small, a pat on the back for a clean run.

Stage 2's known issue I (some forfeit fees cheaper than the late fee) carries over to undelivered fees; it is fine
only because Payout adds lost pay. economy-designer to check both together.

## UI needed

Must (debug HUD lines, compiled out of Shipping, plus world labels):
- Cruise and In-flight Events: `Arriving at Gibby's Orbital Depot in 0:31`.
- Arrival: `Docking T+3 s of 12 s`, then `Docked at Gibby's Orbital Depot`.
- Cargo Unload: `Delivery 2/3 on the pad | Aboard: C-02 | Damaged: C-03` (the manifest line keeps showing
  `Lost:` and `Forfeit:` as now).
- After sign-off: the receipt line (section 5).
- Sign button prompt: "Sign for delivery (hold)" / "Sign with 2 undelivered (hold 3 s)"; `[Mission]` refusal outside
  Cargo Unload.
- World text: "GIBBY'S ORBITAL DEPOT - DELIVERIES" sign over the pad; "SIGN FOR DELIVERY" label on the button.

Should: DOCKING / DOCKED lamp by the cargo door (red / green); the paper receipt; live digits on the depot clock.
Could: a foreman cut-out with a clipboard who "stamps" each crate as it lands on the pad.

## Content needed

- **Must, no new art (editor-operator from the FirstPlayable kit):** a second `SM_Dock_Platform` as the depot berth
  with a depot-coloured material instance (orange and teal company paint), railings from engine cubes, the delivery
  pad as a flat plane with a Hi-Vis material instance, a desk from an engine cube with `SM_Ctrl_Button_Base` +
  `_Cap_Green` on top, `SM_Dock_Clock` copy, TextRender signs. One damaged material instance per crate type (a red
  tint is enough for the first test).
- **Should (art-director brief, then pipeline-artist):** `SM_Depot_Berth` (rusty station berth with a docking collar,
  railings and an open bay edge), `SM_Depot_Desk` with a stamp machine and receipt slot, `SM_Receipt_Slip`, a depot
  approach backdrop (a big station silhouette card outside the door, shown only during the approach: tagged
  `ShipExterior_Approach` and toggled by the arrival sequence), damaged crate variants (dents and a crack decal for Fragile), a DOCKING/DOCKED lamp.
- **Sounds (placeholders fine):** brake roar (reuse the launch rumble), clamp clang, PA chime and line, crate crunch,
  glass tinkle, sign buzzer, stamp thunk, receipt printer chatter.
- **VFX (Could):** sparks at the clamp, dust puff when a crate lands hard.

## Test level (editor-operator)

**Extend `/Game/Maps/Test/Lvl_CargoRun`** (it was made to grow through stages 3-6) **[Claude, 16 Dec 2026]**.
`Lvl_CargoBoarding` stays the stage 2 regression level. Exact positions are editor-operator's call; check with a
top-down screenshot. The kit is mirrored in Y on import (`Docs/Gotchas.md`).

Additions:
- **Depot berth** at the home dock's spot outside the cargo door, deck flush with the hold floor, all tagged
  `ShipExterior_Depot` and hidden at start: berth deck, railings on every open side, depot clock, desk, sign button,
  signs. Group them in an outliner folder "Depot" so the overlap with the home dock stays editable.
- **Delivery zone:** `ADeliveryZone` (about 4 x 4 x 3 m) on the far side of the berth, about 6-8 m from the door, with
  the Hi-Vis pad plane under it (pad also tagged `ShipExterior_Depot`).
- **Sign button:** `BP_DeliverySignButton` on the desk beside the pad at about 1.1 m, label "SIGN FOR DELIVERY".
- **Check:** `AShipExteriorVolume` overlaps the berth. With the exterior on Depot, a crate carried through it must
  not be lost (the main thing to verify).
- **Template (Cargo):** Cruise `AutoAdvanceSeconds` 45, In-flight Events 1, Cargo Unload 240 s / fee 750, destination
  "Gibby's Orbital Depot", the delivery fee and pay placeholders.
- **Crate type assets:** damage threshold and damaged material on each `UCargoCrateType`.

### 2-player PIE test (listen server + 1 client)

Speed-ups: `CargoToHold All`, `ReadyToLaunch`, `PreflightAllDone`, `LaunchNow`, then let Cruise run or `MissionNext`.
`DockNow` skips the approach; `MissionJump CargoUnload` starts at the depot. Each test starts with `MissionStart Cargo`.

1. **Clean run.** All four crates aboard, everything strapped, door latched, launch. Cruise counts down from 0:45 on
   both screens and ends by itself; In-flight Events blips past. Docking: both cameras rumble, loose items slide to
   the nose, clunk at T+8, depot appears outside the door at T+9 on both screens, Cargo Unload at T+12. Unlatch,
   open, unstrap all four. Client carries C-01 and C-02, host sets C-03 (Fragile) down by looking at the floor, both
   co-lift C-04 across. Tally `4/4` on both screens. Client signs: 1 s. Receipt:
   `delivered 4/4 (0 damaged, 0 late)`. `MissionStatus`: no new fees. Phase is Refuel; the crates vanish on both
   screens.
2. **Damage.** Throw C-03 at Boarding (one dent at once, red on both screens, `Damaged: C-03`). Drop C-02 from a stack
   onto the floor (dent if over the threshold). Deliver all: receipt shows 2 damaged with dent counts.
3. **Late.** Deliver two crates, `MissionExpire`: one fee 750, OVERTIME. Deliver the rest, sign: the last two are
   Late, the first two on time.
4. **Sign early.** Leave C-02 strapped in the hold, deliver the rest, hold the sign button: needs 3 s with the buzzer.
   Receipt: `undelivered 1`; ledger has "Undelivered: C-02 Standard (returned to sender)". C-02 stays aboard in Refuel.
5. **Unstrap early.** Unstrap everything during Cruise and pile it at the door. Docking: the pile slides up the hold
   toward the nose and gets the clunk; the Fragile crate may dent.
6. **The whole bill.** Leave C-04 on the dock at Boarding, skip the straps and leave the door open so one crate goes
   overboard. At the depot, deliver what is left. Receipt: `forfeited 1`, `lost 1`, the rest delivered.
7. **Exterior check.** Carry a crate through the doorway and across the old exterior volume while docked: not lost.
   During the approach (before T+9), throw a crate out of the open door: lost overboard as in flight.
8. **Stacks.** Stack three crates on the pad, knock the stack so one rolls off: the tally drops on both screens.

**Break it:** both players hold the sign button in the same frame (one receipt, one advance); sign outside Cargo
Unload (refused); `MissionNext` from Cargo Unload (same freeze as the button); `MissionJump CargoUnload` from
Boarding (lift-off bookkeeping, depot at once, forfeits correct); `MissionJump CargoUnload` again after the receipt
(no reopen, no second fees); `MissionNext` mid-docking (depot at once, no clunk); `MissionStart` mid-docking, mid-unload
and after the receipt (home dock back, crates back and intact, receipt cleared); a crate held on the pad at sign-off
(counts); a crate half on the pad (centre outside, not counted); a strapped crate (cannot be grabbed, counts as
undelivered); client quits while co-lifting the Heavy on the berth; late joiner during docking and during unload
(spawns in crew quarters, sees depot and tally); `Net PktLag=200` with `Net PktLoss=2` (the 3 s sign hold completes,
dent stamps arrive on both screens, depot switch on both screens within a ping); a crate teleported by `CargoToZone`
or a reset is not dented by the teleport.

## Work split (parallel, separate files)

Start after the stage 3 branch (`claude/preflight-checklist`) is merged: 4a edits `LaunchSequenceComponent`, and 4b
touches `ACargoCrate` again.

**physics-netcode** (`Source/ToTheMoon/Physics/` only):
- `AShipInteriorVolume`: a docking brake, either a direction option on `FShipShakeParams` (push toward the nose) or a
  `StartDockingBrake(const FShipShakeParams&)`; and `void KickAllLoose(const FVector& DeltaVelocityCmS, float
  RandomSpreadCmS)` (server, skips secured bodies, held bodies at the held scale) for the clamp clunk. Camera rumble
  and jolt from the existing replicated state.
- `ACargoCrate`: a server-side hard impact event, for example
  `DECLARE_MULTICAST_DELEGATE_TwoParams(FOnCrateHardImpact, ACargoCrate*, float /*ImpactSpeedCmS*/)` raised for
  contacts above `MinReportedImpactSpeedCmS` (one per 0.5 s per crate), never while secured, never within 1 s of
  `ResetToTransform` or any server teleport, never for contacts with the crate's own holder.
- Tune the per-type thresholds in section 4 against the "survives / dented by" table, including the launch slide,
  the docking brake and the clunk.
- Should: the depot void rule (falling out of the world while docked = lost, not reset).

**gameplay-coder** (new `Source/ToTheMoon/Arrival/`, plus small edits listed below):
- `ArrivalTypes.h`: exterior enum (HomeDock, Space, Depot), crate condition enum (Intact, Damaged, Smashed), delivery
  outcome enum, replicated receipt entry and receipt struct, `FDeliveryFees` and `FDockingTuning` (placeholders).
- `UArrivalSequenceComponent` (game state): the docking timeline (brake, clunk, exterior to Depot, `AdvancePhase`),
  `MissionNext` / jump handling, replicated docking state, `DockNow`, `ArrivalStatus`.
- `UCargoDeliveryComponent` (game state): finds `ADeliveryZone`s, 4 Hz tally during Cargo Unload, on-time set at
  timer expiry, receipt freeze on leaving Cargo Unload, undelivered fees, delivered crate removal on entering Refuel,
  reset in `OnMissionStarted`, `DeliveryStatus`, `DeliveryReceipt`, `CargoToZone <Id|All>`, `SignDelivery`.
- `ADeliveryZone` (box actor, like `AHoldVolume`), `ADeliverySignButton` (`IUseInteractable`, 1 s / 3 s hold, built
  like `ALaunchKey` on `APreflightControlBase` or like `ALaunchReadyButton`, coder's call).
- `ArrivalMotionBridge.h/.cpp` in `Arrival/`: the only file that calls the new ship volume and crate impact APIs,
  with a logging fallback until physics-netcode lands (pattern of `Preflight/ShipMotionBridge`).
- Small edits: `UCargoCrateType` (damage threshold, damaged material), `UCargoItemComponent` (replicated condition and
  dent count, applies the damaged material, listens to the impact event via the bridge), `UCargoManifestComponent`
  (`Damaged:` on the manifest line, removal of delivered crates), `ULaunchSequenceComponent` (three-state exterior,
  home dock hidden after lift-off, lost overboard and pawn wall only while Space, lift-off bookkeeping on a jump into
  Arrival or later), `FMissionPhaseEntry` and the director (`AutoAdvanceSeconds`), `UMissionTemplate`
  (`DestinationName`, delivery fees, docking tuning, `MakeDefaultPhases`), game mode (crew quarters spawn whenever
  lifted off), HUD lines, controller Exec commands (`DockNow`, `ArrivalStatus`, `DeliveryStatus`,
  `DeliveryReceipt`, `CargoToZone`, `SignDelivery`, `CrateDamage <Id>`, `CrateStatus`), all compiled out of Shipping.
- The HUD and controller are shared files: one gameplay-coder runs 4a, 4b (its half) and 4c in order, or they are
  serialised. physics-netcode runs in parallel throughout.

**editor-operator:** the level, Blueprints, material instances, template and crate type changes above; the 2-player
test, screenshots and logs.

**art-director:** a short brief for the depot berth, desk, receipt and damaged crates (Should content), in
`Docs/Art/`. **pipeline-artist:** builds them from the brief.

**economy-designer:** the placeholders above, a check that the outcome order holds with stage 2 and 3 fees, and the
delivery pay per crate type that stage 6 will use.

## Build stages

Each stage tests on its own. editor-operator wires and tests each; reviewer-qa reviews and updates `Docs/Mechanics.md`.

- **4a. End of flight and docking.** [gameplay-coder: `AutoAdvanceSeconds`, `UArrivalSequenceComponent`, three-state
  exterior in `ULaunchSequenceComponent`, crew quarters rule, HUD lines, `DockNow`; physics-netcode: docking brake
  and `KickAllLoose`] Parallel, joined by the bridge. Test: launch, Cruise ends at 45 s by itself, loose crates slide to
  the nose, clunk, depot on both screens, pawn wall off, a crate carried through the exterior volume is not lost,
  Cargo Unload starts.
- **4b. Crate condition.** [physics-netcode: hard impact event and thresholds; gameplay-coder: condition on the item
  component, damaged material, manifest line, `CrateDamage`, `CrateStatus`] Can start with 4a. Test: throw the
  Fragile crate (dented), set it down looking at the floor (intact), throw the Small crate onto the floor (intact),
  launch with loose crates (some dented), `MissionStart` (all intact), `CargoToHold` teleport (no dent).
- **4c. Delivery zone, sign-off and receipt.** [gameplay-coder] `ADeliveryZone`, `UCargoDeliveryComponent`,
  `ADeliverySignButton`, on-time set, receipt freeze, undelivered fees, removal at Refuel, HUD lines, debug commands.
  Testable alone from `MissionJump CargoUnload` with `CargoToZone`; the full test needs 4a and 4b.
- **4d. Test level, Blueprints, template.** [editor-operator] Alongside 4a-4c as each piece lands.
- **4e. Should items.** Paper receipt, DOCKING lamp, depot approach backdrop, Fragile smash, unrailed edge and depot
  void, labelled pallets with a re-sort fee, quick turnaround bonus [gameplay-coder, physics-netcode for the void,
  art-director brief and pipeline-artist for the depot set and damaged crates].
- **Numbers.** [economy-designer] Any time after 4c.

**Must:** 4a-4d (automatic docking, three exteriors, Intact/Damaged, one delivery zone, sign button, receipt line,
undelivered fees, Late stamps, removal at Refuel). **Should:** 4e. **Could:** a pilot docking control (hold the
throttle steady or line up the collar; a sloppy docking makes the clunk harder), a foreman cut-out who stamps crates,
the depot clock's live digits, a "docked with the door open" safety fine, clamp sparks.

**Smallest version worth playtesting:** 4a + 4c with condition for the Fragile crate only, in `Lvl_CargoRun` with
the depot built from the kit. If "unlatch, unstrap, run everything across the berth, don't drop the glass crate, sign
before the clock" is funny with two players, the unload works; the other crate types, the paper receipt and the
pallets are more of the same.

## For Jake to review

All decided by Claude while Jake was away (16 Dec 2026):
1. **The flight has a fixed length:** Cruise ends by itself after 45 s (placeholder); In-flight Events passes in 1 s
   until the events stage. Built as a generic `AutoAdvanceSeconds` per phase.
2. **Docking is automatic** (about 12 s): a brake that slides loose cargo toward the nose, a clamp clunk that jolts
   everything, then the depot appears. No pilot control in Must; a docking control is a Could.
3. **Three exteriors:** home dock, space, depot. The depot berth stands at the home dock's spot outside the same cargo
   door; the home dock stays hidden from lift-off until the next mission.
4. **The pawn wall and lost overboard stay on until the clamp** (while the exterior is space); once docked the doorway
   is open and nothing carried out is lost.
5. **Crate condition starts in stage 4:** Intact or Damaged from hard impacts, per-type thresholds, tracked from
   Boarding on (stage 2 throws count). Fragile smashing is a Should. Gentle set-down = look at the floor before Drop.
6. **Delivered = the crate's centre is over the DELIVERIES pad at sign-off** (generous, like boarding). One zone for
   now; labelled pallets are a Should.
7. **A SIGN FOR DELIVERY button on the berth ends Cargo Unload:** any crew member, 1 s, or 3 s with a buzzer if crates
   are still undelivered. Never blocked; the director never ends the unload by itself.
8. **Late is per crate, as a pay cut, not a fee per crate.** The existing one-off slot fee (750) stays; crates not on
   the pad when the clock ran out are stamped Late and paid less at Payout. This refines MissionFlow 8a ("late fee
   per crate").
9. **Undelivered crates** (signed off while not on the pad) cost their forfeit fee now and their pay at Payout; they
   ride home ("returned to sender").
10. **Damage and lateness cost pay at Payout, not fee lines now;** the receipt records them for stage 6.
11. **Delivered crates are taken away by the depot crew on entering Refuel.**
12. **After lift-off, late joiners and respawns always start in crew quarters,** also at the depot.
13. **Debug jumps into Arrival or later without a launch** do the lift-off bookkeeping (no shake) and dock at once.
14. **Test level:** extend `Lvl_CargoRun` with the depot berth.
15. **The receipt is a HUD line and a console table for now;** the grabbable paper slip is a Should.

Still open for Jake:
- **Docking as a skill:** Vision lists the depot's hazard as "line up with the dock while the cargo shifts". Should a
  later stage give the pilot a real docking job (and a harder clunk for a sloppy one), or stay automatic?
- **Damage and reputation:** only money for now. Should damaged or undelivered crates also hurt reputation once it
  exists (same open question as stage 2 forfeits)?
- **The depot as a place:** a cargo-only berth for now. Is the "vending-machine lounge" from Vision wanted at the depot
  later (a short shore leave for passenger runs), or does the depot stay cargo-only?

## Review and playtest checklist (reviewer-qa, 16 Dec 2026)

### Stage status

| Stage | Status |
| --- | --- |
| 4a End of flight and docking (auto-advance, docking timeline, three-state exterior, crew quarters rule, HUD, `DockNow`) | Built, pending test. Bridge uses the real brake, kick and impact event. |
| 4b Crate condition (hard impact event, thresholds, dents, damaged material, `CrateDamage`, `CrateStatus`) | Built, pending test. Thresholds are placeholders (Heavy 350, not 400). |
| 4c Delivery zone, sign button, receipt, undelivered fees, removal at Refuel, debug commands | Built, pending test. |
| 4d Level, Blueprints, template, damaged materials | editor-operator, in test. |
| 4e Should items (paper receipt, lamp, approach backdrop, Smashed, depot void, pallets, quick turnaround) | Not built. `Smashed` exists in the enum only. |

### Open review points (code vs this spec)

- Falling out of the world while docked: the spec says lost, never a reset to the home-dock spot. The code resets
  (`ACargoCrate::FellOutOfWorld`), so the crate reappears on its placed spot (on the berth). Harmless, but it is not
  the specified rule. Decided by Claude while Jake was away (16 Dec 2026): keep the reset for Must, because the berth
  is railed on every open side; the depot void (4e Should) will mark such crates Lost.
- Lost overboard stops at the clamp, as specified; a crate inside the exterior volume at that moment is neither lost nor
  moved.
- The sign hold (1 s or 3 s) is latched from a 4 Hz tally; a stale client can try the short hold while the server
  latched the long one and has to hold again.
- Late joiners may hear a crunch for every already damaged crate (the shown-dent counter starts at 0 in BeginPlay).
- Jump-backs after docking leave the exterior on Depot and cannot reopen the receipt: debug only, document in tests.

### Playtest checklist

Start each test with `MissionStart Cargo`. Useful: `CargoToHold All`, `ReadyToLaunch`, `PreflightAllDone`, `LaunchNow`,
`DockNow`, `MissionJump CargoUnload`, `CargoToZone <Id|All>`, `DeliveryStatus`, `DeliveryReceipt`, `CrateStatus`,
`cargo.Crate.ImpactDebug 1`.

Solo:
- Full run: launch, Cruise counts down 0:45 and ends by itself, In-flight Events blips, docking T+0..12 s with brake,
  clunk at T+8, depot at T+9, Cargo Unload at T+12. Log shows "physics-netcode API" for brake, kick and impact.
- Carry every crate onto the pad, tally goes `n/n`, line turns green. Sign: 1 s. Receipt shows 0 damaged, 0 late,
  no new ledger lines. Phase is Refuel and the crates vanish.
- Sign with one crate left strapped: needs 3 s with the buzzer; ledger has one "Undelivered" line; the crate stays aboard.
- Throw the Fragile crate at Boarding: one dent at once, red look, `Damaged: C-03`. Set the Fragile crate down while
  looking at the floor: no dent. Drop the Standard crate from carry height onto the floor: check against threshold 500.
- Carry a crate through the old exterior volume after the clamp: not lost. Throw a crate out of the open door before T+9:
  lost overboard with its fee.
- `MissionExpire` during Cargo Unload: one fee 750, OVERTIME; crates delivered afterwards are Late.
- `CrateDamage C-01`, then `MissionStart`: crate intact again, red look gone.
- `CargoToZone All`, `CargoToHold All`, a reset: no dents from the teleports.

With 2 players (listen server + client):
- Cruise countdown, docking line, rumble and clunk jolt on both screens; the depot appears on both within a ping.
- Client carries, host carries, both co-lift the Heavy. Tally the same on both. Client signs, host signs: both work.
- A dent from the host's throw shows red and plays the crunch on the client. Client throws: same on the host.
- Receipt line identical on both screens; `DeliveryReceipt` shows who signed.
- A player standing in the doorway when the pawn wall goes off at T+9 and when the clamp closes: nobody is stuck or
  pushed out.
- Late joiner during docking and during unload: spawns in crew quarters, sees the depot, tally and damaged crates
  (listen for one crunch per damaged crate).

With lag (`Net PktLag=200`, `Net PktLoss=2`):
- The 3 s sign hold completes; the depot switch and dent stamps arrive on both screens; walking across the berth
  after the clamp gives no rubber-banding into a wall (the trust window is on again after a teleport).
- Teleport a client with `CargoToZone` while it is leaning on a crate: no snap back to the old spot.

Break it:
- Both players hold the sign button in the same frame: one receipt, one advance, one set of fees.
- Press `MissionNext` from Cargo Unload with one crate aboard: same fee as signing; sign outside Cargo Unload: refused.
- `MissionJump CargoUnload` from Boarding, then again after the receipt: no reopen, no second fee.
- `MissionNext` during docking: depot at once, no clunk, no brake left running. `MissionStart` mid-docking, mid-unload
  and after the receipt: home dock back, crates back and intact, receipt cleared.
- Hold a crate over the pad at sign-off (counts), half on the pad (centre outside, not counted), throw a crate off the
  berth (reappears on its spot, counted Undelivered), stack three crates on the pad and knock one off.
- Client quits while co-lifting the Heavy on the berth or while holding the sign button.
- Open the door and unstrap everything during Cruise, pile the crates at the door: the brake slides them toward the
  nose, the clunk jolts them, the Fragile crate may dent; none fly out of the ship.
- Spam `DockNow`, `CrateDamage` and `CargoToZone` from both players at once.
- Check the log for `[Move] ... server teleport` lines that appear without a teleport (a mover pushing a player
  more than 30 cm in one frame).

### Final retest notes (16 Dec 2026)
- Round 2 retest: docking slide 2.2-2.8 m (tilt 1 deg), dent regression, late-join crunch, sign hold at 200 ms with a crate knocked off the pad, re-jump fees, the new economy fees and a clean full run all pass.
- Decided by Claude while Jake was away: the cart's docking slide of about 4 m (spec 3-3.5 m) is accepted; it is a cart.
- Known issue (physics-netcode, tune in stage 5): launch dents are too rare. Fragile dented in 1 of 6 loose launches and Standard in 0 of 6; the intent is Fragile most launches, Standard some. Counted knocks peak at about 200-330.
- Known issue (gameplay-coder, stage 5a): the receipt line prints the end reason twice ("signed by X | signed by X").
- Debug only: jumping back into Cargo Unload after an on-time receipt and forcing MissionExpire charges a first late fee. Accepted, since normal play can't reach it.
