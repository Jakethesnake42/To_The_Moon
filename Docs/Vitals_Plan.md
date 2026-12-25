# Vitals, Death and Spectating Plan (milestone 5, stage 17)

**Status (25 Dec 2026): spec, split into build stages V1-V5. V1 merged (PR 63) and V2 merged (PR 64), both need playtest. V3 built on `claude/vitals-v3`, reviewed by reading, not yet built or tested; one blocker open (see `Docs/Mechanics.md`). V5 (look and sound) built on `claude/vitals-v5`, reviewed by reading, needs playtest.** Owner:
game-designer. Build spec for stage 17 of `Docs/MissionFlow_Plan.md`. It comes first in the side gig block because the
Saboteur and the Foil (stage 20), the bomb and the alien (stages 19-20) and the rough-housing tether unhook (stage 18)
all need people who can die. Numbers marked PLACEHOLDER are starting points for economy-designer and playtest. Design
calls made while Jake was away are marked **[Claude, 19 Dec 2026]** (the first spec) or **[Claude, 24 Dec 2026]** (this
update, to fit what was built since); change any.

## Jake's direction (19 Dec 2026)

"Players should be able to die so there should be a vitals system. Like if you run out of air during a space walk, or
freeze/choke outside without a suit. Players that die should be able to spectate the players still alive."

This **drops the old rule "the crew wins or loses together; nothing can lose a crew member for good"** (MissionFlow
section 11, 15 Dec 2026). Death is now part of the chaos. It still never ends the *company*: a death lasts until the
end of the mission, and everyone is back in uniform at the next `MissionStart`.

## What has been built since the 19 Dec spec (and what it changes here)

| Built | What it is (see `Docs/Mechanics.md`) | What it changes in this plan |
| --- | --- | --- |
| **F6e Gibby Jets** (PRs 60-62, 24 Dec) | A suit thruster tank (100 %, 2.5 %/s burn) in the movement, predicted, owner-only; wrist strip `JETS 72%  \|  HOLD` in place of PUFFS | The jets tank and the air tank are **separate** tanks. Jetting never uses air; air never feeds the jets. |
| **Locker refill** (F6e-2) | Suited with the jets under 99.5 %, Use on the suit locker is "Refill your Gibby Jets (72%)", hold 4 s (`LockerRefillSeconds`), `EvaLockerRefillWanted` is the test | **One 4 s hold refills both tanks.** The old 10 s "Top up your air" is dropped (V1). |
| **JET TOP-UP valve** (F6e-2) | Hold's port wall by the rear-door CYCLE panel, 6 s, works in a vented hold | **Jets only.** Air is refilled at the locker, by a canister, or by breathing ship air. |
| **Pilot line** (F6e-2) | "CREW OUTSIDE: 1 (Zib, jets 40%)" | Gets the air time too (V1, Should). |
| **Wrist strip** (F6a-F6e) | One line above the tool strip, fitted to 960 px: `TETHER 12/32 m  \|  JETS 72%  \|  HOLD  \|  BRACED  \|  DENT 2/5`, ADRIFT and BEACON lines | AIR does **not** go into that line. It gets its own short row on the wrist, directly above it (see "The vitals row"). The built line keeps every string, so tests that read it still pass. |
| **Ship layout** (L1-L4) | The hold is the airlock (rear door = outer hatch, bulkhead A wheel door = inner door), suit lockers on the cabin side of bulkhead A | Two air spaces: the **hold** and **fore** (cabin, service bay, cockpit). See "Rooms and air". |
| **Stage 11 blowout, life ring, F6c adrift, tow and tug** | As in Mechanics; the crew blown out get a bubble helmet and float ring (`FOutsideNetState::bFloatRing`), ring 45 s, tug honk then pickup 10 s later | Kept exactly as built. Vitals only *read* them in V1; V2 adds what a blacked-out or dead person does in them. |
| **Vented hold and the airlock cycle** | `AHoldDoor::IsAirlockVented` (`bAirlockVented`), `TTMEvaAccess::IsHoldVented`, `IsRearDoorOpenInFlight`, `IsHoldSealedOff`, `IsInAirlockRoom` | These are the room pressure lookups. Nothing new is replicated for rooms. |
| **Air leaks** (F5c) | `UAirLeakComponent::IsZoneLeaking(Zone)`; a plate, tape, plug or human cork seals a hole; stops when docked | A leaking zone drains the air space it opens into. |
| **Mission director** | `JumpToPhase` exists; the hull-0 tow (`bTowed`, the TOWED stamp) exists | The all-dead end (V3) reuses both. |
| **Hull-O-Vision camera** (F6d) | The pilot's hull camera | The spectator view when nobody is alive (V3). |

## Goal and player fantasy

Space is trying to kill you, Gibby's safety budget is not helping, and your friends might be helping it. Vitals turn
the existing outside, blowout and hull systems into real danger, and give the saboteur and smuggler gigs teeth. Dying
should be funny and short, not a punishment: you black out, your friends get a few seconds to save you, and if they
don't you float around as a spectator heckling them until the payout.

**What your hands do:** watch the wrist, decide when to come in, haul a limp friend over your shoulder through the
inner door, slap a canister on a spacewalker, crank the reel like your life depends on it (theirs does).
**What goes wrong:** the spacewalker who forgot to refill, the cabin crew who left the inner door open during a
blowout, the pilot who noticed the hull hole only when the screen went grey.
**Why a friend:** you can never revive yourself. Every save needs someone else.

## The three vitals [Claude, 19 Dec 2026]

Every crew member has three vitals, owned by the server and shown only to that player (plus a heartbeat sound the
people next to you can hear when you are low, V5).

| Vital | Full | Drains when | Refills when |
| --- | --- | --- | --- |
| **Air** | 100 | Your air space has bad air and your suit isn't feeding you (no suit, or the suit tank is empty) | Your air space has good air; or your suit tank feeds you |
| **Warmth** | 100 | Unsuited in bad air (outside, vented, drafted) | Unsuited or suited in good air (steady); the suit heats, so suited Warmth never drains |
| **Health** | 100 | Hard hits only. **Nothing in stage 17 hurts you** except debug: the hits come with rough-housing and the gigs (stages 18-20) [Claude, 24 Dec 2026] | 1 per s after 10 s without a hit |

### The suit tank and your Air [Claude, 24 Dec 2026]

Two numbers, so the suit is a real lifeline and running dry is a scramble, not an instant death:
- **Suit air tank** (0-100 %, only while suited): full when the suit goes on (and at `MissionStart`, which puts the suits
  back). **4 min** of breathing (0.42 %/s PLACEHOLDER). It is used whenever your air space is bad (outside, a vented or
  drafted hold, a holed room); in good air the helmet vents and the tank is not used.
- **Air** (your lungs, 0-100): while the tank has air, it feeds you and your Air stays full. When the tank is empty you
  are on the no-hood rate: **10 s** to 0. That is the "AIR EMPTY" panic window to reach good air or a friend with a
  canister.

### Drain and refill rates (PLACEHOLDER; the worst one that applies wins, holes add up)

| Situation | Air | Warmth |
| --- | --- | --- |
| Good air (inside, pressurised, no leaking hole; or off the ship at a depot or on Earth) | refills to full in 5 s (+20/s) | refills to full in 10 s (+10/s) |
| Suited, bad air, tank not empty | tank 4 min; Air stays full | no drain |
| Suited, bad air, tank empty | 10 s (-10/s) | no drain |
| Unsuited, outside, with the float ring and bubble hood (blown out: burst, pop, lever) | **30 s** (-3.3/s): the crew get the economy hood ("Passenger hoods are for passengers.") | 45 s (-2.2/s) |
| Unsuited, outside, no ring (walked out of an open rear door) | **10 s** (-10/s) | 30 s (-3.3/s) |
| Unsuited, hold vented or drafted, or fore drafted | 60 s (-1.7/s) | 90 s (-1.1/s) |
| Unsuited, room with leaking holes | 3 min per hole (-0.56/s each) | no drain |

- **Vitals never drain** outside a running mission (no mission, `MissionStart`, Payout, Complete), when the nav mode is
  anything but Flight or Docking (Parked, Taxi, takeoff roll, climb, Ascent, Docked: Earth and the depot have air), or
  for a player in the crew quarters respawn moment. Refills always run.
- **Cold** is the slower killer: unsuited outside you choke before you freeze. It matters in the vented hold, where both
  drop and the frost on the screen (V5) is the warning.

## Rooms and air [Claude, 24 Dec 2026]

The server works out each crew member's **air space** and its **condition** ten times a second from state that already
exists and replicates (so every machine can show the same cause):

| Air space | How it is found | Condition |
| --- | --- | --- |
| **Outside** | `UOutsideStateComponent` state is not Inside (OutsideTethered or Adrift), or `TTMEvaPhysicsBridge::IsOutside` | Always bad. Ring or not comes from `FOutsideNetState::bFloatRing`. |
| **Hold** | `TTMEvaAccess::IsInAirlockRoom` (the airlock room volume) | **Vented** if `IsHoldVented`; else **Drafted** if `IsRearDoorOpenInFlight`; else **Holed (n)** if `CargoHold` is leaking; else **Good**. |
| **Fore** (cabin, service bay, cockpit; one air space, the cockpit door does not seal) | Inside `AShipInteriorVolume::ContainsPoint` and not in the hold | **Drafted** if the hold is Vented or Drafted **and** the inner door is not sealed (`!IsHoldSealedOff`); else **Holed (n)** counting leaking `Nose`, `CabinPort`, `CabinStarboard`; else **Good**. |
| **Off ship** | None of the above (the depot, the Earth gate, the terminal) | Good. |

- "Leaking" is `UAirLeakComponent::IsZoneLeaking`: a hole sealed by a plate, tape, a plug or a human cork doesn't drain.
- A hold that is cycling in counts as Vented until `bAirlockVented` clears (the 5 s repressurise ends).
- **Fore Drafted is new pressure on the inner door:** during a blowout with the wheel open, the cabin crew start losing
  air too, so sealing it is urgent for the crew, not only for the passengers.
- Passengers have no vitals in stage 17 (see "Passengers and NPCs").

## The HUD: the vitals row [Claude, 24 Dec 2026]

The wrist strip is full, so AIR gets its own short row on the wrist, drawn **directly above the wrist strip** in the
same font (on an unsuited person, where there is no wrist strip, in the same place above the tool strip). It is never
longer than about 45 characters.

| When | The row reads |
| --- | --- |
| Suited, good air | `AIR 4:00` (the tank's time left at the nominal rate, white, dim) |
| Suited, bad air, tank feeding you | `AIR 2:41  \|  hold vented` (counting down; the cause in grey) |
| Tank empty, or unsuited in bad air | `AIR 0:08  \|  outside, no suit` (seconds until your Air is 0 at the current rate, red) |
| Warmth below full | `COLD 55` added after AIR (only while not full) |
| Health below full | `HURT 80` added (only while not full) |
| Unsuited, everything full, good air | Hidden |
| Seated pilot | Shown when anything is draining or not full (the wrist strip itself stays hidden for the pilot, as built) |

- Under 30 (or the tank under 25 %), that section blinks red at 2 Hz. At 0 it is solid red: `AIR 0`.
- Causes, shortest form: `outside`, `outside, no suit`, `hold vented`, `hold open`, `cabin draft`, `hull hole`,
  `2 hull holes`.
- The countdown runs on the owner's machine from the replicated values, rate and stamp, so it ticks smoothly and never
  jumps more than the ping.

## The suit locker: one hold for both tanks [Claude, 24 Dec 2026]

- Suited with the jets **or** the air tank under 99.5 %, Use on any suit locker is a refill: hold **4 s**
  (`LockerRefillSeconds`, unchanged), both tanks full at the end, nothing if let go early.
- Prompt: jets only low: "Refill your Gibby Jets (72%)" (the built text, so the F6e-2 tests still pass). Air low:
  "Refill your suit (air 40%, jets 72%)".
- With both full, Use takes the suit off, as built. A part-empty suit is refilled before it can come off.
- `EvaLockerRefillWanted` also returns true for the air tank; the completion also fills the air tank through the vitals
  component (server).
- The lockers are on the cabin side of bulkhead A. A spacewalker in a vented hold has to cycle in to reach one, so on a
  long job the friend with a **spare air canister** (V2) is the faster refill.

## Blackout, revive, death (V2) [Claude, 19 Dec 2026; details 24 Dec 2026]

1. **Low:** under 30, the row blinks (V1); screen edges and heartbeat come in V5.
2. **Blackout:** Air or Warmth at 0 blacks you out for **15 s** PLACEHOLDER. You drop what you hold, let go of a rail,
   a grab handle or a led passenger, leave a seat (the seat's normal exit: a blacked-out pilot leaves the ship to AUTO or
   nobody, as if they had stood up) and go limp. Screen fades to black with a slow heartbeat; a "BLACKED OUT 0:12" line
   is the only HUD. Drains and refills keep running.
3. **Revive (you never revive yourself):**
   - **Good air:** a crewmate carries you into good air (Throw on a blacked-out crewmate lifts them over the shoulder,
     the passenger carry: walk x0.5), cranks you in on the tether, tows you to the hatch (F6c tow), or reels you in on
     the life ring. Good air refills you at the normal rate; when the vital that hit 0 is back to **25**, you wake.
   - **Spare air canister:** hold Use **2 s** on a blacked-out crewmate while holding a canister: Air and Warmth go to at
     least 50 and you wake at once. Suited, it also puts +50 % in their suit tank (2 min). One canister, one use.
   - **The tug:** a blacked-out person the tug picks up is woken in the crew quarters (good air there).
4. **Waking:** on the spot, 2 s to stand, then **3 s woozy** (walk x0.5, cannot black out again: the vital stays at 1
   or more). Then the normal rules.
5. **Death:** a blackout that runs out, or **Health at 0** (no blackout for Health). You go limp for good. In V2 the
   dead player keeps the view from the body with "You are deceased." (spectating is V3). A halo and the PA come in V5.
6. **The body** is the dead player's own pawn, limp, carryable like a blacked-out person (70 kg feel), and stays where
   it fell. Outside it drifts like an adrift person (the drift brake stops it going far) and the tug collects it at the
   beacon end or at Arrival like anyone else: the tug brings it to the crew quarters and it counts as **recovered**. A
   body back aboard (any good-air space) before Payout is recovered too (V4 halves the fee).

**Spare air canister (new prop, V2):** about 4 kg, 50 cm, two per ship on a **SPARE AIR** rack on the hold's
starboard wall beside the LIFE RING station, back on the rack and full at every `MissionStart`. Full rules, the
"rescue in progress" pause and every revive path: see "V2: blackout, revive, death" below, which supersedes this
summary where they differ [Claude, 24 Dec 2026].

**Not deaths:**
- A knock-out from a thrown object (stage 18) is 1-3 s and never kills.
- Falling inside the ship never hurts. Falling out of the world stays a respawn (a level bug, not a death).
- A player leaving is never a death (see "When everyone is dead").

## Spectating (V3) [Claude, 19 Dec 2026]

> Superseded in detail by "V3: spectating, the dead list, the all-dead end" below (25 Dec 2026).

- A dead player becomes a **spectator** at once. The camera moves to the first living crew member's eyes (or a
  shoulder view, toggle with Jump); Next/Prev (left and right mouse) cycles through the living crew. With nobody alive,
  the camera is the Hull-O-Vision hull camera.
- A small banner: "You are deceased. Gibby is sorry for your loss. Watching: Zib". Dead players keep voice chat and can
  heckle; they never see another player's vitals row, dossier or wrist card (owner-only stays owner-only).
- Dead players stay dead until the mission ends. A dead player who disconnects and rejoins in the same mission comes
  back as a spectator (the server keeps the dead list keyed by unique net id, the same way the gigs keep assignments),
  so leaving and rejoining is not a free life. A brand-new player joining mid-mission spawns alive in the crew quarters
  as today. A player who leaves while blacked out is put on the dead list (their blackout would have run out)
  [Claude, 24 Dec 2026: so quitting is not an escape].
- At `MissionStart` every dead player respawns in the crew quarters in uniform, all vitals full.

## When everyone is dead (V3) [Claude, 19 Dec 2026; leave rule 24 Dec 2026]

> Superseded in detail by V3.8 below (25 Dec 2026): money waits for V4, solo gets Gibby's Lone Crew Policy by default.

The mission can now end early for the first time. When a **death** leaves no connected crew member alive (solo
included):
- The phase jumps straight to Payout (`JumpToPhase`, forward only; never a phase inserted in the middle, per
  `Docs/Gotchas.md`). Gopher Recovery Tug #7 tows the ship home (the existing hull-0 `bTowed` path: TOWED stamp and its
  tow fee), cargo still aboard is delivered Late and Damaged as it stands, passengers aboard are delivered Furious, and
  the results get a red **TOTAL LOSS** stamp (V4) and a "Crew: 0 of 3 reported for duty" line.
- ~~This never happens because a player *left*: the dead respawn ("HR found your paperwork.")~~ [Claude, 24 Dec 2026],
  replaced [Claude, 25 Dec 2026]: quitting and rejoining must never dodge TOTAL LOSS. If the last living player leaves
  while dead players are still connected, before Payout, that is the all-dead end too, the same as a death (TOTAL LOSS,
  towed if in flight), with the leaver's line "Kit: the last one out didn't turn off the lights." "HR found your
  paperwork." is now only the `MissionStart` notice when the dead come back.

## Money and the results (V4) [Claude, 19 Dec 2026, PLACEHOLDERS for economy-designer]

> Numbers set by economy-designer on 25 Dec 2026: see "V4 economy, as decided" just below. The 300 and "halves it"
> placeholders are replaced.

- **Crew death:** "Crew replacement and paperwork" 300 per dead crew member, category Airlock and recovery, shown as
  **Accidents and recovery** from V4 (display name only; `EMissionFeeCategory::AirlockRecovery` keeps its value).
  "Body recovered" halves it.
- **Any crew death blocks EXEMPLARY** [Claude, 24 Dec 2026].
- **Results card:** a CREW row ("Crew 2/3 | Zib: ran out of air, 4:12 into the flight") and gag cause lines ("Kit:
  froze solid in the cargo hold. Brave, though."). A blackout you were revived from gets a small line too ("Zib had a
  little nap outside. Kit brought a canister.").
- **What it should feel like:** a death costs about as much as a bad late fee, so it stings without ruining a run.
  The canister and the locker are free.
- Dying costs the dead player nothing personally, except what their gig says (most gigs need you alive, see
  `Docs/SideGigs_Plan.md`).

### V4 economy, as decided (economy-designer) [Claude, 25 Dec 2026]

Full reasoning, tables and sim results: `Docs/Economy.md`, "Vitals and death: the money". Rows:
`Data/Milestone5_Vitals.csv` (new) and `OutOfFuelTowFee` in `Data/Milestone4F_Damage.csv`. Check:
`Tools/EconomySim/vitals_sim.py`, 18 V rules, all pass.

- **Death:** "Crew replacement and paperwork" **250** per death record, plus "Body not recovered" **150** when the body
  is neither aboard nor tug-collected at Payout. So: hauled in 250, collected by the tug 350 (its crew tow 100), lost
  400. Category Airlock and recovery, shown as "Accidents and recovery".
- **Revive:** free, every path. A tug wake bills only the existing crew tow and spacewalk report.
- **Rescue bonus:** crew stays **50** (Event only, under the passenger's 125, under the 150 report). **Never for a
  body** (as built, a body reeled in after a blowout would earn it), never from the tug, never for a canister revive.
- **Canister:** refill free; lost overboard **50**, confirmed.
- **Gibby's Lone Crew Policy:** **500**, one line replacing the death lines; adrift adds the crew tow. Dearer than the
  dearest co-op death (it gives the hand back) and than the 70 s it can save adrift at the best solo pay plus a late
  fee (439). [Jake, 25 Dec 2026] three solo lives: **500 per use**, one line each (two uses at the most).
- **EXEMPLARY:** blocked by any death record (Lone Crew Policy, left mid-nap, last leaver).
- **TOTAL LOSS pays nothing and bills everything.** No contract pay, fares and walk-up fares refunded, **no hazard
  pay, no bonuses** (By the book included). Bills every fee so far, fuel actually pumped, the death lines, everything
  not delivered returned to sender **wherever the ship is**, and in flight the **4,500** tow that replaces the repair
  bill (as built). **No emergency fuel top-up** (the pad's 1,750 goes). Always SEE ME.
- **Quitting:** leaving mid-nap and the last leaver bill as a death with no body (400). **New: the abandoned flight.**
  [Jake, 25 Dec 2026] solo, it bills every life still left: the uses left x 500, then 400 (1,400 / 900 / 400 after
  0 / 1 / 2 uses). Co-op stays 400 per living crew member.
  A host who quits after lift-off gets the TOTAL LOSS bill, with no body recovered, as a statement on the next load.
  It is kept in the save from lift-off and refreshed at every phase change. A save shape change: see Economy.md.
- **The leftovers:** the out-of-fuel tow stays **400** and moves to Accidents and recovery. The EVA trip is re-timed
  for the jets (out 31 s, in 15 s; one trip with a rivet 66 s, still inside the 74 s after the field).
- **Exploit checks** (`vitals_sim.py`):
  - Every crew's mean finish is at least 7,414 above the kindest TOTAL LOSS. With hindsight, at most 0.1% of finished
    runs end below it.
  - Against the worst finish the crew cannot avoid, from every subset of the manifest aboard, a TOTAL LOSS is always
    worse (by 350 at the least).
  - Quitting never costs less than dying in the same place.
  - The Lone Crew Policy is never cheaper than being careful.

## Passengers and NPCs [Claude, 19 Dec 2026; scope 24 Dec 2026; open question 1 for Jake]

**Stage 17 gives passengers and stowaways no vitals at all** [Claude, 24 Dec 2026]. The only things that should kill an
NPC are the gig threats (the bomb's blast, the alien's bites, ray gun shots) and being outside with no hood, and none of
those exist yet (crew cannot carry a passenger out: F6c known limits). NPC Health comes with the threats in stages
19-20. So the passenger hood, the float ring, the tug and Express Disembarkation stay exactly as built and tested.

Jake's Saboteur gig counts "survivors, which could include NPCs", so stages 19-20 add: Health on passengers and
stowaways (same numbers as crew), death from those threats only, and a dead passenger as a 70 kg body.

## Co-op roles and player counts

| Players | How it plays |
| --- | --- |
| **1** | You watch your own wrist. Nobody can revive you: a blackout is a death and the death ends the run (TOTAL LOSS). The solo 1.25x timer stays; tank and hood times are the same. The canister is useless solo, on purpose. |
| **2** | The classic pair: one outside, one inside on the crank with a canister in their pocket. Every save is a sprint. |
| **3-4** | Someone is "the medic" by habit: canister on the belt, watches the pilot line for air times. A blowout with three people means the inner door, the ring and the canister all at once. |

- **Join in flight:** alive in the crew quarters, full vitals, no suit.
- **Drop:** a dead or blacked-out player leaving: their body goes with their pawn; the suit returns (built `EndPlay`).
  Dead list rules above.

## What this changes in things already built (knock-on effects)

| Built today | Changes to | Stage |
| --- | --- | --- |
| **Suit locker refill** (4 s, jets only) | Refills both tanks; new prompt only when air is low | V1 |
| **Pilot line** "CREW OUTSIDE: 1 (Zib, jets 40%)" | "(Zib, air 2:10, jets 40%)" | V1 |
| **F6c adrift and the tug** | Kept; the tank keeps draining, so air can run out first. The tug collects what it finds: alive, blacked out (woken on pickup) or a body (recovered). | V1 reads, V2 changes |
| **Stage 11 blowout** | Crew blown out: 30 s of Air on the ring. If nobody reels them in they black out at 30 s and die at 45 s, so the tug (honk at 45 s, pickup at 55 s) collects a body. Passengers unchanged. | V1 drains, V2 deaths |
| **The inner door during a blowout** | Left open, the cabin is Drafted: unsuited crew in it lose air at the 60 s rate | V1 |
| **Life ring and tow** | Work on a blacked-out person (a blacked-out floater can't grab the ring: the ring catches them by itself, Should) | V2 |
| **Passenger carry** (Throw on a passenger) | Also lifts a blacked-out or dead crew member | V2 |
| **Crew respawn at the crew quarters** (lift-off shuttle, tug pickup, out of the world) | Still used for moves, not deaths. Dead players do not respawn until `MissionStart`. | V2, V3 |
| **"The mission never ends early"** | Still true for timers and for players leaving. New exception: a death that leaves nobody alive jumps to Payout. | V3 |
| **The vented hold, holed zones** | Now drain unsuited crew (and the suit tank) | V1 |
| **Payout categories and EXEMPLARY** | Death fee, "Accidents and recovery" label, a death blocks EXEMPLARY | V4 |

## Server and client split

| Piece | Runs on | Replicated as |
| --- | --- | --- |
| Vitals values, suit air tank, drains, refills (V1); blackout, revive, death (V2) | Server, 10 Hz | `UCrewVitalsComponent` on the character: Air, Warmth, Health, suit tank, the current Air rate and the cause, with a server-time stamp, **owner-only**; `EVitalState` (Fine, Low, BlackedOut, Dead) **to everyone** (the limp body, the revive prompt, the heartbeat, the halo) |
| Air space and condition | Any side, from existing replicated state (outside state, airlock and hold door, leak states, interior volume) | Nothing new |
| The locker refill | Server (as built), plus the air tank | The tank in the owner-only vitals state |
| Limp body: no input, carry, float (V2) | Server decides; the owner's movement stops predicting input while limp | `EVitalState`, the existing carry and tow states |
| Canister use (V2) | Server (reach and sight checked there, like the punch) | The canister is a normal prop; the revive is the state change |
| Dead list (V3) | Server, keyed by unique net id | `bIsDead` on the player state (everyone) |
| Spectator camera (V3) | Owning client only (view target on a living crew member or the hull camera) | Nothing new |
| All-dead end (V3) | Server (mission director) | The phase change, as today |
| Fees and results (V4) | Server (payout) | The run summary, as today |
| Screen edges, heartbeat, halo, PA (V5) | Every machine from `EVitalState` (heartbeat for others within 3 m) and, for the owner, the vitals | Nothing new; PA lines as the built PA |

## Debug (not in Shipping)

V1: `Vitals [player]` (values, tank, air space, condition, rates, state), `VitalsSet <Air|Warmth|Health> <0-100>
[player]`, `SuitAir <0-100> [player]`, `VitalsGod [on|off]` (no drain, for other tests), `AirShow` (draws the hold and
fore spaces and their condition). V2: `Blackout [player]`, `Kill [player]`, `Revive [player]`, `Hurt <amount> [player]`.
V3: `SpectateNext`. All through the existing server debug RPC path, like `EvaStatus`. HUD debug line on the owner:
`Vitals: Air 64 (-3.3/s, outside, ring) | Warmth 90 | Health 100 | tank 41% | Fine`.

---

# Build stages (one PR each)

Each stage builds and tests on its own. Every stage ends with editor-operator's 2-player PIE round (listen server + 1
client, the client does the risky part), a 100 ms / 2 % lag pass, the regression list for the systems it touches, and
reviewer-qa's read and `Docs/Mechanics.md` entry.

| Stage | What | Owners | Touches (do not break) |
| --- | --- | --- | --- |
| **V1** | Vitals component, suit air tank, air spaces, drains and refills, the vitals row, locker hold, pilot line, debug. **No blackout, no death.** | gameplay-coder (all); editor-operator (tests) | Suit locker (F6e-2 refill), wrist strip HUD area, pilot line, MissionStart reset. Reads only: outside state, airlock, hold door, leaks, interior volume, nav mode. |
| **V2** | Blackout, revive (good air, crank, tow, ring, canister, tug), death, the limp body and its carry, the canister prop and rack | gameplay-coder (states, rules, canister, prompts); physics-netcode (limp movement, carrying a crew pawn, limp float, ring auto-catch); pipeline-artist (placeholder canister and rack, Could); editor-operator (rack placement in `Lvl_CargoRun` and `Lvl_PassengerRun`, tests) | Grabber carry, F6c tow and tug pickup, life ring, tether crank, people pull, seats (pilot, copilot, passenger seats untouched), suit `EndPlay`, MissionStart |
| **V3** | Spectating, the dead list, rejoin rules, the all-dead end, the solo Lone Crew Policy, the last-leaver rule, the CREW row, cause lines and TOTAL LOSS stamp (text) | gameplay-coder; physics-netcode (ship at rest, eye-view smoothing, re-possess); editor-operator | Player controller camera and input, HUD, Hull-O-Vision, game mode login and respawn, mission director `JumpToPhase`, hull-0 tow path, docking, payout and results |
| **V4** | Death fee and "Body recovered", category label, EXEMPLARY rule, the all-dead end money, the Lone Crew Policy price | economy-designer (numbers, `Data/` rows, `Docs/Economy.md`, balance check); gameplay-coder (payout and results code); editor-operator | `UPayoutComponent`, run summary, `RunResultsWidget`, the TOWED stamp, EXEMPLARY rules |
| **V5** | Look and sound: frost, grey and red screen edges, blackout fade art, heartbeat, wake gasp, halo, economy hood look, canister final mesh, PA lines, row blink polish | art-director (brief `Docs/Art/Brief_Vitals.md` first); pipeline-artist (assets); gameplay-coder (hooks); editor-operator (shots, 2P sound check) | Helmet frame drawing, stage 11 bubble helmet (crew only get the hood swap), PA system |

The smallest version worth playtesting is **V1 + V2**: tanks that run out and friends who can save you. V3 makes it
fair for the dead; V4 and V5 make it funny.

## V1: vitals, air and the HUD row (ready to build)

**Goal:** every crew member has Air, Warmth, Health and (suited) a suit air tank that drain and refill by the rules
above; the owner sees them on the vitals row; the locker refills both tanks. At 0 nothing happens yet except a log line
and a solid red `AIR 0`.

**Must**
1. `UCrewVitalsComponent` on `AToTheMoonCharacter` (crew only, never on passengers), server ticks at 10 Hz.
   - Floats on the server: Air, Warmth, Health (0-100), SuitTank (0-100, meaningful only while suited), seconds since
     the last hit.
   - `EVitalState` enum, append-only: Fine, Low, BlackedOut, Dead. V1 only sets Fine and Low (any vital under 30, or the
     tank under 25 % while in use). Replicated to everyone.
   - Owner-only replicated struct: the four values quantised (a byte each is enough; the tank needs about 0.5 % steps),
     the current Air rate and tank rate (signed, per second), the cause enum, and the server time of the sample. Sent
     on a change of rate or cause at once, and at least once a second. The owner's HUD extrapolates from it.
   - `ServerApplyHit(Amount, Cause)` and `ServerSetVital` (debug) exist from V1 so stages 18-20 only call them.
2. **Air space lookup** (`TTMShipAir` or similar, any side): returns air space (Outside, Hold, Fore, OffShip), condition
   (Good, Holed n, Drafted, Vented, Space), ring flag, and the short cause text, exactly per "Rooms and air". Reads only
   existing state; adds nothing to replication.
3. **Rates** per the drain table, worst wins, holes add. Gate: mission running (not None, `MissionStart` moment,
   Payout, Complete) and nav mode Flight or Docking; refills always run. All numbers in one tuning struct
   (`FCrewVitalsTuning`) with PLACEHOLDER defaults; economy-designer may move them to `Data/` later.
4. **Suit tank:** 100 when the suit goes on; dropped when it comes off; `MissionStart` fills everyone (suits go back).
   Used only in bad air.
5. **Resets:** `MissionStart` sets everyone to full and Fine. Late joiners start full.
6. **Locker:** `EvaLockerRefillWanted` true when jets or air tank is under 99.5 %; completion fills both; prompt text
   per "The suit locker". The valve is unchanged (jets only).
7. **Vitals row** on the HUD per "The HUD: the vitals row", above the wrist strip (or the tool strip), plain text, red
   blink under 30. Owner only.
8. **Debug:** the V1 commands and the HUD debug line.

**Should**
9. Pilot line: "CREW OUTSIDE: 1 (Zib, air 2:10, jets 40%)". The pilot reads the spacewalker's tank time, so the tank
   time (only, not Air, Warmth or Health) of a crew member who is outside is also replicated to everyone in 10 s steps
   [Claude, 24 Dec 2026: the pilot calling "Zib, you've got a minute" is good co-op talk].
10. `AirShow` draws the spaces.

**Could**
11. Health regen display polish; a "+" tick on the row while refilling.

**Server/client:** server owns every value and the tank; the lookup runs anywhere; the owner's HUD draws from the
owner-only state; nothing in the movement or prediction changes (the jets tank stays where it is).

**V1 test list (2-player PIE; the client is the spacewalker)**
- [ ] New mission: both players 100/100/100, Fine, no row while unsuited in good air. Suit on: `AIR 4:00`, dim.
- [ ] Client cycles out: the row counts down from `AIR 4:00` with `hold vented` then `outside`; host's `Vitals
  <client>` agrees within 1 %. Back in and cycled in: the tank stops when the hold repressurises.
- [ ] `SuitAir 5`: the tank empties in about 12 s, then `AIR 0:10` red counts down to `AIR 0` and stays at 0 (log line,
  no blackout). Back into good air: Air full in 5 s.
- [ ] Locker: tank 40 %, jets 72 %: "Refill your suit (air 40%, jets 72%)", 4 s, both full; let go at 3 s: nothing.
  Jets low only: the old prompt, and the F6e-2 headless and PIE locker tests still pass unchanged. Valve: jets fill,
  air tank does not.
- [ ] `EventBlowout`, client unsuited in the hold, host unsuited in the cabin with the inner door open: host's row shows
  `cabin draft` at the 60 s rate; host seals the wheel: Fore goes Good and Air refills. Client ejected with the ring:
  `outside` at 30 s; ring rescue back inside: refills. Passengers: nothing changes (hood, ring, tug as built).
- [ ] Unsuited client walks out of an open rear door without a ring: 10 s rate, `outside, no suit`.
- [ ] Hole in `CargoHold` (debug), unsuited in the hold: `hull hole` at the 3 min rate (the hold is one zone, so one hole at most there). Two holes fore (two of Nose, CabinPort, CabinStarboard), unsuited in the cabin: `2 hull holes` at double. Plate or tape
  on it: Good. Suited in the holed hold: the tank is used, Air stays full.
- [ ] No drain with the rear door open while Docked, on Earth (Taxi, climb) and in Shore Leave.
- [ ] F6c: client unclips and drifts; the beacon, tug pickup and fees are unchanged; the tank keeps draining until the
  pickup sets them down in good air.
- [ ] Pilot line shows the air time for an outside crew member (Should).
- [ ] Late join mid-flight: full vitals. `MissionStart` mid-EVA: everyone full, suits back.
- [ ] Owner-only: the host's values do not appear on the client (reviewer reads the replication conditions; editor-
  operator checks the client's `Vitals` with no player name shows only its own).
- [ ] Lag 100 ms / 2 %: the countdown is smooth, never jumps more than 1 s.
- [ ] Regression: F6e headless jets, lag and valve tests; stage 11 blowout tests (pull, ring, tug); F6c tug and tow
  tests. All unchanged: V1 adds no death.
- [ ] Perf: vitals tick for 4 players under 0.05 ms on the server.

**V1 as built (gameplay-coder, 24 Dec 2026)**
- Files: `Source/ToTheMoon/Vitals/` `CrewVitalsTypes.h` (EVitalState, the air space and condition enums,
  `FTTMAirReading`, `FCrewVitalsTuning`, the owner-only `FCrewVitalsOwnerNet`), `ShipAir.h/.cpp` (`TTMShipAir::Read`,
  `CauseText`, `AirShow`), `CrewVitalsComponent.h/.cpp` (default subobject `CrewVitals` on `AToTheMoonCharacter`),
  `VitalsTest.cpp` (`ttm.VitalsTest`, `Tools/Tests/vitals/vitals_headless.sh`).
- Replication: `OwnerNet` (COND_OwnerOnly: the four values in 0.5 steps, their rates in 0.01/s, the packed air reading,
  gated and suited flags, the server time of the sample; resent on any rate, air or suit change and at least once a
  second), `State` (everyone), `OutsideTankStep` (everyone, one byte: an outside spacewalker's tank time / 10 s, 255 =
  not outside). The owner's row counts the sample forward on `GetServerWorldTimeSeconds` (at most 5 s).
- The tank is read "low" for the locker under 99 % (see below), so any use of the tank brings up "Refill your suit
  (air N%, jets M%)"; jets only: the old "Refill your Gibby Jets (72%)". With infinite jets: "Refill your suit (air N%)".
  One locker hold fills both; the ding plays once. [Claude, 24 Dec 2026]
- The row's suited time is the tank's time at the nominal 4 min rate (`AIR 3:50` dim in good air with a 96 % tank).
  Draining Air (tank empty or unsuited in bad air) shows the seconds to 0 at the current rate, red, blinking under 30.
  Unsuited with Air not full and nothing draining: `AIR 64`. The seated pilot sees the row only when it isn't dim.
  [Claude, 24 Dec 2026]
- **The economy hood only comes with a blowout ejection** [Claude, 24 Dec 2026, the coordinator's call after review]:
  stage 11 gives every unsuited person adrift the float ring (`bFloatRing`), including crew who walk out of an open
  rear door. The vitals use the ring's slower rates (30 s Air, 45 s Warmth) only when the outside cause is a blowout
  ejection (Event, Consequence, Lever, Interlock; `TTMShipAir::HasEconomyHood`); out on your own (Self) is the bare
  `outside, no suit` rate (10 s, 30 s). The physical float ring is unchanged.
- Low stays on while the tank is your air: suited in bad air with drains on and the tank under 25 % or empty (no flicker
  to Fine when it runs dry). Drafted counts with the rear door open in Flight or Docking (the drain gate's modes).
  VitalsGod lasts only for the world it was set in. Tank empty in good air: the row shows `AIR 64` coming back, then
  hides. The locker reads the air tank on the owner's 0.5 steps on both sides, "low" under 99 %.
- The suit tank fills to 100 on suit-up whatever it was (a suit from the locker is a full one). The gate also stops
  drains in `VitalsGod`. The HUD debug line is shown with `AirShow` (one switch for both). [Claude, 24 Dec 2026]

### V1 playtest checklist (reviewer-qa, 24 Dec 2026; on top of the V1 test list)

**Solo**
- [ ] `SuitAir 3` in a vented hold: watch the row and `Vitals` as the tank runs dry (the state should stay Low).
- [ ] Empty tank, then cycle in: what the row says while Air comes back.
- [ ] Walk out of an open rear door unsuited: note the rate (the list says 10 s; the code gives the ring's 30 s).
- [ ] `AirShow`: stand by each hold wall, both doorways and in the pilot seat; the space named is right.

**2 players**
- [ ] Client is the pilot: the CREW OUTSIDE line with air, jets and a beacon still fits, with three spacewalkers if possible.
- [ ] The row does not overlap the adrift or ring text, the tool strip or the use prompt, in the seat too.
- [ ] One refills at the locker while the other is outside; both lockers at once.

**With lag (100 ms / 2 %, then 200 ms / 2 %)**
- [ ] Cycle out and in, and open the inner door in a blowout: the row's cause and countdown change within the ping.
- [ ] Locker with the tank just used: the prompt and hold time match what happens.

**Try to break it**
- [ ] Take the suit off and on to dodge an empty tank (only possible in good air).
- [ ] Disconnect while adrift with air draining, then rejoin: fresh vitals, no stuck pilot line.
- [ ] `MissionStart` during a locker hold and while adrift.
- [ ] Leave `VitalsGod` on, stop PIE, start again: it stays on until turned off.
- [ ] Throw the rear door open during the Docking approach: note what the hold reads.

## V2: blackout, revive, death (built, needs playtest)

**Status (24 Dec 2026): built on claude/vitals-v2 (5aa8c5c), reviewed by reading, needs playtest; rack placement and the 2P test were still open at review. Builds on V1 as merged (PR 63).** Every call here is **[Claude, 24 Dec 2026]**
unless marked. Where this section and the summaries above differ, this section wins.

**Goal:** running out of air or warmth knocks you out instead of just turning the row red; a friend has 15 s (plus the
time they spend actively hauling you) to get you to air or slap a canister on you; otherwise you die and your body
becomes a 70 kg thing to carry home. You never save yourself.

**Smallest version worth playtesting:** blackout, the good-air wake, the canister, death, the limp body inside (carry)
and outside (tow, crank, tug). The ring auto-catch, the drag and the pilot tag are Should.

### V2.1 The states and timers

`EVitalState` already has Fine, Low, BlackedOut, Dead (V1). V2 adds two server timers and a public struct.

| State | Enters when | Leaves when |
| --- | --- | --- |
| **BlackedOut** | Air or Warmth reaches 0 during a server step, the person is Fine or Low, drains are on, not woozy | Wakes (V2.3) or dies (V2.5) |
| **Waking** (a sub-phase of Fine/Low, not a new enum value) | The wake rule fires | 2 s later: control comes back, woozy starts |
| **Woozy** (sub-phase) | 2 s after waking | 3 s later |
| **Dead** | The blackout clock runs out, or Health reaches 0 from any state | Only `MissionStart` (or a debug Revive) |

- **The blackout clock:** 15 s (`BlackoutSeconds`). It counts down on the server in real time, **except while a rescue
  is in progress** (V2.4), when it stops. The total stopped time in one blackout is capped at 30 s
  (`BlackoutPauseCapSeconds`); after that the clock runs whatever happens. So a friend who is actively cranking, towing,
  carrying or reeling you in buys you time, but a forgotten ring does not keep you alive for ever.
- **While blacked out the vitals keep stepping** (V1 rates; refills in good air), so getting you to good air is what
  wakes you. A vital at 0 stays at 0. While Dead nothing steps; the values freeze.
- **Woozy and Waking:** Air and Warmth cannot go below 1 (no second blackout), Health can (Health 0 still kills).
- **New public replicated struct** on `UCrewVitalsComponent`, to everyone (`FCrewVitalsPublicNet`): state (already
  there), blackout seconds left (0.1 s steps), clock stopped flag, the wake/woozy phase, the server time of the sample,
  and the death cause (an append-only enum: None, Air, Cold, Health, Debug). Sent on every change and once a second
  while blacked out. Everyone needs it for the "Zib is blacked out (0:09)" prompt and the limp body; it carries no
  vital values, so owner-only values stay owner-only.

### V2.2 What a blackout does (server, at the step it happens)

In this order, each through the built system's own server path so its replication and sounds stay as they are:
1. **Cancels any Use hold** the person has running (locker, valve, CYCLE, crank, wheel door, a passenger action, the
   D-ring unclip). The crank's cranker count drops at once.
2. **Drops what is in the hands** (grabber release with zero throw velocity, the same as letting go). A held repair
   tool, a crate, a bag, a canister: all just fall or float.
3. **Lets go of people:** a led passenger is let go (`StopFollow`), a carried passenger is set down (the existing
   set-down), a carried limp crewmate (V2.6) is set down, a crewmate they were towing outside is let go
   (`ServerEndEvaTow`, no throw).
4. **Lets go of the ship:** a grab handle (`ServerSetAnchorHandle(nullptr)`), a rail (into `EVA_Float`, still
   clipped if clipped), STATION HOLD off (it switches off by itself when the jets are not live).
5. **Leaves a seat:** pilot, copilot or crew jump seat, through `ServerLeave(..., bMoveToExit = true)`. A blacked-out
   pilot leaves the ship to AUTO or nobody, exactly as if they had stood up. Seated passengers are not involved.
6. **Goes limp** (V2.6): no input from now on, on any machine.
7. **Stays where it is otherwise:** clipped stays clipped, a person on the life ring stays on it, a towed person stays
   towed (someone else is holding them), a human cork stays a cork (a limp body at a hole keeps plugging it: "Your
   unconscious colleague is doing a great job as a hull patch." Should, physics-netcode checks the cork rule needs no
   input).
8. Logs `[Vitals] Zib BLACKED OUT (Air) 15.0 s` and sets the public struct.

**The blacked-out player's own screen (owner client, from the public struct):** fades to 90 % black over 1 s (they can
just make out shapes: being carried over a shoulder is part of the joke), the vitals row and wrist strip are hidden,
and one centred line reads `BLACKED OUT  0:12` with `hang on, help is coming` under it; while the clock is stopped:
`BLACKED OUT  0:12  (someone's got you)`. Mouse look is locked (the camera follows the head). Sound is muffled to the
V2 placeholder (master low-pass on the owner only, if cheap; else nothing until V5). Voice chat stays on.

**What others see:** the limp body (V2.6) and, aiming at it within 3 m: `Zib is blacked out (0:09)` and, holding a full
canister, `Hold E: give air`; empty hands inside, `RMB: carry`. The pilot line (Should): `Zib, BLACKED OUT 0:09`.

### V2.3 Waking (server)

**The wake rule:** in any server step while BlackedOut, if **Air >= 25 and Warmth >= 25** (`WakeThreshold`), the
person wakes. That single test covers every path; each path below just gets their vitals there.

- **Waking (2 s):** state goes to Fine or Low by the V1 rule, the screen fades back in over 1 s, still no input (inside
  they get up off the floor; outside they float). A carried person is set down in front of the carrier at once; a towed
  one stays towed.
- **Woozy (3 s):** control comes back with walking, jets and puffs at x0.5 (`WoozySpeedMultiplier`), no jump, no
  sprint; Air and Warmth cannot drop below 1. The row shows `WOOZY` in front of its usual text.
- Then the normal V1 rules. A new blackout later in the mission gets the full 15 s again (open question 5).

### V2.4 Every revive path, and how the server knows

| Path | What the friend does | How the server detects it | Wakes how |
| --- | --- | --- | --- |
| **Good air** | Gets you into good air by any means (carry through the inner door, cycle the hold in, shut the rear door after a blowout, the tug) | The V1 air reading for the person is Good in the step: V1 refill rates (+20 Air/s, +10 Warmth/s) | Wake rule: from 0 that is about 2.5 s (Warmth is the slower) |
| **Cranked in** | Holds Use on the reel crank (or the arrival reel-in hauls them) | Rescue in progress: the person is clipped and their reel's cranker count is above 0, or `IsArrivalReeling` | The clock stops while the line moves; they wake once they are in good air (the hold must be cycled in or the door shut) |
| **Towed in** | A spacewalker takes their hand (F6c tow) | Rescue in progress: `GetEvaTowRescuer()` is set | Clock stops; wake in good air |
| **Life ring** | Throws the ring; reels it in | Rescue in progress: `GetLifeRingHold()` is set (any time on the ring). The ring's rescue set-down in the hold is not by itself a wake: after a blowout the hold is still drafted, so someone shuts the door or uses a canister | Clock stops on the ring; wake in good air or by canister |
| **Carried** | Lifts them over the shoulder (V2.6) | Rescue in progress: the carry state on the limp pawn is set | Clock stops; wake in good air |
| **Tug pickup** | Nothing: the tug fetches them (F6c rules, unchanged triggers) | `UOutsideStateComponent::ServerTugPickup` calls `UCrewVitalsComponent::ServerOnTugPickup` after the set-down | Air and Warmth set to at least 25 at once, so the wake rule fires in that step ("Gopher Recovery Tug #7 gave you a whiff of the good stuff.") |
| **Canister** | Holding a full canister, aims at the blacked-out crewmate within 200 cm (in sight) and holds Use 2 s | The canister's Use, on the server, like the ticket punch: start and continue checks every tick (V2.7) | At the end: Air and Warmth to at least 50, suited: suit tank +50 (to 100 at most); wake rule fires in that step |
| **Drains switched off** | Nothing: the ship docks (Docked), or the mission leaves the drain gate (Payout) | The V1 gate turns off while someone is BlackedOut | Air and Warmth to at least 25: wake. Nobody dies at the depot or during the payout |
| **Debug** | `Revive [player]` | The debug command | Air, Warmth to 100, Health to at least 25, wake at once (no woozy) |

"Rescue in progress" is worked out by the server in every vitals step from state that already exists on the server
(cranker count, arrival reel flag, tow rescuer, ring hold, carry state); none of it is new replication.

### V2.5 Death (server)

- **Triggers:** the blackout clock reaches 0; or Health reaches 0 in any state (only from debug in stage 17: `Kill
  [player]` is `ServerApplyHit(Health, "Debug")`, `Hurt <amount> [player]`, and `VitalsSet Health 0`). No blackout for
  Health.
- **On death:** everything in V2.2 that has not already happened (a Health death from Fine runs steps 1-6 now), state
  Dead, death cause and the mission time stored, log `[Vitals] Zib DIED (Air) 4:12 into the flight`. A server-only
  record (`FCrewDeathRecord`: who by unique net id, name, cause, mission time, where (hold, fore, outside), recovered
  flag) is kept on the game state's vitals records for V3 and V4. No money yet (V4).
- **The dead player's own view until V3 (owner client):** the camera leaves the head and becomes the **deceased cam**:
  a fixed spot 250 cm above the body and 150 cm behind it, looking down at it, following the body as it is carried or
  drifts (a soft follow, 0.5 s lag, never through walls: it slides in like a spring arm). The screen is normal colour.
  One banner: `You are deceased. Gibby is sorry for your loss.` No other HUD, no input except the menu and voice. The
  pawn stays possessed by its controller in V2 (V3 swaps this for spectating).
- **Others** see the limp body; aiming at it: `Zib (deceased)` and `RMB: carry`; a canister refuses: "Too late for
  that. Gibby is sorry."

### V2.6 The limp body (blacked out and dead)

The body is the player's **own character pawn** in a limp mode, not a new actor. It behaves like a 70 kg prop.

| Where | What it does | How it is moved by others |
| --- | --- | --- |
| **Inside, standing ground** | Falls to the floor: capsule shrunk to crouch height, the mesh goes to a **cosmetic ragdoll** on every machine (the Manny physics asset; the capsule is the truth, the ragdoll only drawn). It slides with the felt push and ship shakes like a loose body (people pull, launch shake, docking brake), never walks. | **Carry:** empty hands, Throw (RMB) on it within reach: over the shoulder, carrier at x0.5 and no jump (the passenger carry's numbers and `ReplicatedPassengerCarryMode` Carrying). Throw tap: set down in front. Throw held: a toss at half the passenger throw (yes, through the inner door). Grab on it (Should): drag by the hand at x0.85. |
| **Inside, blowout** | Not anchored: the people pull takes it like anyone, and the rear door can eject it | As above |
| **Outside, clipped** | `EVA_Float` with zero input; the tether limit holds it; swings on the line | The crank reels it in (150 cm/s); the arrival reel-in hauls it |
| **Outside, unclipped (adrift)** | `EVA_Float` with zero input, the drift brake (soft 6.5 m, hard 9 m as built), the suit beacon and the tug rules as built; dead bodies too (the beacon doesn't know) | **F6c tow:** a spacewalker takes its hand; the tow rules unchanged (towed puffs are 0 since a limp body has no input). **Ring:** the auto-catch (Should, V2.9). |
| **Crossing the rear door plane while carried** | A carrier cannot float out carrying (Should: the carry turns into a tow at the plane; Must for V2: the carry is set down at the plane with "Grab their hand outside") | |

- **Mass and feel:** a carried body slows the carrier as a 70 kg carry (x0.5 walk is the passenger number; physics-
  netcode may tune it). A thrown body is a 70 kg throw.
- **The limp pawn must work with no controller** (V3 will move a dead player's controller to a spectator and leave the
  body behind). Test it with the debug `BodyUnpossess [player]` (V2 debug only).
- **Placeholder look:** the cosmetic ragdoll; no halo, no sound until V5. A limp suit shows no jet plumes.

### V2.7 The spare air canister and the SPARE AIR rack

**The canister:** a new repair tool kind, **Air Canister** (appended at the end of `ERepairToolKind`), about 4 kg,
50 cm long, grabbable, carried, thrown, lost overboard and billed like a tool (lost value PLACEHOLDER 50 until V4's
numbers). Placeholder mesh: a chrome cylinder with a red cap (engine shapes are fine; pipeline-artist Could). Two
states: **Full** and **Empty** (an empty one has an "EMPTY" tag and does nothing; it stays a prop).
- **Use:** holding a full canister, aim at a **blacked-out** crewmate within 200 cm and in sight, hold Use 2 s
  (`CanisterHoldSeconds`): "Give Zib air". The server checks at the start and every tick: user holds a full canister,
  target is crew and BlackedOut, within reach and sight (inside or outside, floating or not, carried by someone else or
  not). Let go early: nothing used. At the end: V2.4 canister row, the canister is Empty, a hiss and a gasp (placeholder
  sound). Holding the canister, Use on a crewmate wins over any other Use on them (the punch rule).
- **Refusals:** a conscious crewmate: "Zib is breathing fine. Save it." (open question 2); a dead one: "Too late for
  that. Gibby is sorry."; a passenger: "Passenger hoods are for passengers. And this is for crew."; yourself: not a
  target (you are never in your own Use trace).

**The SPARE AIR rack (`ASpareAirRack`):** a wall rack with two clip bays and a SPARE AIR label, on the **hold's starboard
wall, just aft of the LIFE RING station**: about (200, -600, 120) in `Lvl_CargoRun` and `Lvl_PassengerRun` (the ring
station is at bay 300, about y -700). editor-operator picks the exact spot: inside the hold (y less than -445), clear of
the ring reel, the ring's hook and its throw line, below any porthole, and reachable from the floor. Why there: the
person running to the ring grabs a canister on the way, and a spacewalker in a vented hold can reach it without
cycling in.
- Grab a canister off its bay like a tool off the hook board; put one back by holding it near a free bay (snap, like the
  board). The rack replicates which bays hold a canister (for everyone's view).
- **Refills: only at `MissionStart`.** Every canister (on the rack, in a hand, on the floor, lost overboard) is reset
  full on its own bay. No refill station during a mission: two saves per run, on purpose.
- Passenger runs and cargo runs both get the rack (any run can have a spacewalk or a blowout).

### V2.8 Joins, leaves and MissionStart

- **Late joiner:** alive, full, in the crew quarters (as V1). They see blacked-out and dead bodies already in the world
  from the replicated state; no old blackout sounds replay.
- **Disconnect while blacked out or dead:** the pawn goes away as today (the body with it; built `EndPlay` returns the
  suit). Before it goes: a carrier's carry ends cleanly (their carry mode back to None), a rescuer's tow ends, a ring
  lets go, a crank count is cleaned. The server notes the unique net id in a **left-while-down** list (blacked out or
  dead) for V3 to use. In V2 a rejoiner comes back alive (V3 makes them a spectator), and an unrecovered body that left
  is recorded as not recovered.
- **Disconnect of a carrier or rescuer:** the body is set down where it is (inside) or let go (outside).
- **MissionStart:** before the built set-downs (`ServerSetDownEveryoneOutside` and the suits going back), every
  blacked-out or dead crew member is returned to normal: limp off, camera back to the head, state Fine, vitals full
  (V1), carry and tow cleared, moved to the crew quarters if they were dead or limp anywhere. The death records clear.
  Every canister is reset full on the rack. Order matters (the limp mode must be off before the airlock's set-down
  teleports them), so the vitals component hooks `MissionStart` first or the airlock calls it.
- **Solo:** a blackout with nobody to help ends in death; the run carries on with nobody alive until V3's all-dead end
  (V2 test builds only; the debug `Revive` gets you back).
- **Host:** the listen server host can black out and die like anyone.

### V2.9 Build split by owner

| Owner | Work |
| --- | --- |
| **gameplay-coder** | The state machine (blackout clock, pause cap, wake rule, Waking and Woozy timers, the 1-floor while woozy, death); `FCrewVitalsPublicNet`; the blackout side effects V2.2 steps 1-5 through each system's server API; the rescue-in-progress test (reads the reel, tow, ring and carry state); tug pickup hook; the drain-gate wake; death records and the left-while-down list; the owner's dark screen, BLACKED OUT line and the deceased cam (camera manager); prompts on limp crewmates; the Air Canister tool kind, its Use and refusals; `ASpareAirRack` (bays, snap, `MissionStart` reset); `MissionStart` order; pilot line tag (Should); debug `Blackout`, `Kill`, `Revive`, `Hurt`, `BodyUnpossess`; extend `ttm.VitalsTest` and `vitals_headless.sh` |
| **physics-netcode** | The limp movement: input zeroed on the owner and ignored on the server while limp (one bit in the saved move or a server-set flag with the usual grace; no corrections at the blackout moment beyond the ping); the limp pawn with **no controller**; capsule shrink and the cosmetic ragdoll on every machine, blended back on wake; the limp body as a loose body for the felt push, shakes and people pull; **carry of a crew pawn** (server-placed at the carrier's shoulder, the owner stops predicting, smoothing on all machines, set-down, toss) using the passenger carry mode on the carrier; the woozy x0.5 factor in the move (predicted, server-checked with grace); limp `EVA_Float` (zero input, drift brake, tether limit, crank, arrival reel-in); the F6c tow of a limp target; the ring auto-catch (Should: the server holds a limp floater in the ring's catch radius through `ServerSetLifeRingHold`); the limp cork (Should); carry at the rear door plane |
| **pipeline-artist** (Could) | Placeholder canister (full, empty) and rack meshes; engine shapes are fine for V2 |
| **editor-operator** | Place `ASpareAirRack` with two canisters in `Lvl_CargoRun` and `Lvl_PassengerRun`; build; the tests below |
| **reviewer-qa** | Review (owner-only values still owner-only; no stuck carry or tow on every leave path), `Docs/Mechanics.md` entry |

gameplay-coder and physics-netcode can work in parallel: the interface between them is the limp flag (gameplay sets
it on the server; physics reads it on every machine), the carry start and end calls, and the rescue-in-progress
queries (physics provides `IsBeingCarried`, gameplay reads the rest from built getters).

### V2.10 Server and client split

| Piece | Server | Owner client | Other clients |
| --- | --- | --- | --- |
| Blackout clock, pause, wake, woozy, death | Decides and steps (10 Hz) | Reads the public struct | Reads the public struct |
| Side effects (drop, let go, leave seat, cancel use) | Each built system's server path | Sees the built replication | Same |
| Limp movement | Ignores input; simulates the pawn (also with no controller) | Sends no input; predicts the limp float and fall | Smooths the replicated pawn; draws the cosmetic ragdoll |
| Carry of a limp crewmate | Places the body at the carrier's shoulder; sets the carrier's carry mode | The carrier predicts x0.5; the carried owner only renders | Smooth the body |
| Woozy speed | Validates the factor in the move | Predicts it | Nothing |
| Tow, crank, ring on a limp body | Built paths (tow trust, reel, ring hold) | The limp owner's client still simulates its tow and ring follow, with zero input (as built) | As built |
| Canister Use | Checks, timer, effect, canister state | Prompt and hold bar | See the canister go Empty |
| SPARE AIR rack | Bays, resets | Prompt | Bay contents |
| Dark screen, BLACKED OUT line, deceased cam | Nothing | Draws from the public struct | Nothing |
| Death records, left-while-down list | Server only | Nothing | Nothing |

### V2.11 Touched built systems and their regression checks

| Built system | What V2 does to it | Regression check (must still pass) |
| --- | --- | --- |
| **V1 vitals** | New states and the 1-floor | `ttm.VitalsTest` / `vitals_headless.sh` (the 35 V1 checks) |
| **Grabber and the passenger carry** (`ReplicatedPassengerCarryMode`) | A second kind of carried thing: a crew pawn | Lead, carry, set down and throw a passenger at 0 and 100 ms; `Physics/CarryTest` headless; carrying a crate |
| **F6c tow** | Target can be limp | Tow a conscious adrift crewmate both ways, drops and breaks (the F6c 2P test); tow lag test |
| **F6c tug pickup** | Hook after set-down; a body is set down lying | Tug for a conscious adrift crewmate: beacon, honk, set-down in the crew quarters, fee 100 once |
| **Stage 11 life ring and reel** | Limp holder; auto-catch (Should) | Passenger ring rescue at 0/100/200 ms; crew ring rescue; rescue bonus once |
| **Stage 11 people pull** | A limp pawn is pulled | One-person blowout pull tests (`Docs/Gotchas.md`: one person per burst); anchored crew not pulled |
| **Tether reel, crank, arrival reel-in** | Limp target | Crank a conscious spacewalker; braced jam; arrival reel-in and set-down |
| **EVA airlock CYCLE** | No rule change (limp people block or don't by the built rules: an unclipped or unsuited body in the hold refuses CYCLE out; a body in the doorway refuses closing) | The F6a cycle refusals and the stage 11 CYCLE on a blown door |
| **EVA movement, jets, puffs** | Input zeroed while limp; woozy factor | F6e headless jets, lag and valve tests; `EvaJetTest` |
| **Seats** (pilot, copilot, jump) | `ServerLeave` on blackout | Sit, fly, leave normally; AUTO picks up when the pilot leaves |
| **Grab handle** | Let go on blackout | Blowout anchor on a handle |
| **Air leak cork** | Limp cork (Should) | Cork and wriggle free (F5c) |
| **Repair tools** (`ERepairToolKind`, lost overboard) | New kind appended | Hook board tools and the ticket punch; lost-overboard bill for a tool |
| **Suit locker, `EndPlay`** | A leaver's suit returns | Suit on and off, refill hold, leave while suited |
| **MissionStart set-downs** | Vitals reset runs first | `MissionStart` mid-EVA and mid-blowout (F6a, stage 11) |
| **Camera manager** | Deceased cam | Helmet view, Hull-O-Vision in the pilot seat |
| **Passengers** | Nothing (no vitals) | A passenger-only blowout and the lever: hood, ring, tug, alive |

### V2.12 V2 test list (2-player PIE, listen server + 1 client; the client goes down unless it says otherwise)

- [ ] **Blackout inside:** `VitalsSet Air 1` on the unsuited client in a drafted cabin: blackout at 0, it drops a held
  crate, lets go of a led passenger, the screen goes 90 % dark with `BLACKED OUT 0:15` counting; the host sees the limp
  body and `Zib is blacked out (0:14)`.
- [ ] **Good air wake:** the host carries the client (RMB) through the inner door into the cabin: the clock stops while
  carried; in good air the client wakes about 2.5 s later, is set down, stands after 2 s, is woozy for 3 s (x0.5, no
  jump), then normal.
- [ ] **Crank:** client suited outside, `SuitAir 1`: tank empty, `AIR 0:10`, blackout; the host cranks: the clock
  stops while the line moves, restarts when the host lets go; in the hold, cycle in: wake.
- [ ] **Tow and canister outside:** client unsuited walks out of an open rear door (10 s) and blacks out; the host,
  suited and clipped, takes a canister from the rack, floats out, tows the client (clock stops), and gives air: woken
  at 50, woozy, puffs at half strength.
- [ ] **Life ring after a blowout:** client ejected, blacks out at 30 s, on the ring (auto-catch if built, else a
  conscious catch before blacking out): the clock stops on the ring; set down in the drafted hold, the clock runs again;
  the host shuts the door (good air: wake) or uses a canister.
- [ ] **Tug:** client adrift with an empty tank, nobody helps, `EvaTugNow now` before the clock ends: woken at the crew
  quarters. Again after death: the body is set down lying in the crew quarters, recorded recovered.
- [ ] **Death:** nobody helps: dead at 15 s, the deceased cam above the body and the banner; the host carries the body
  and the camera follows; a canister on the body is refused.
- [ ] **Pause cap:** a blacked-out client left on the ring with nobody reeling dies at 15 s plus 30 s.
- [ ] **Health:** `Kill <client>` while Fine: dead at once, no blackout; `Hurt 50` then wait: Health back by 1 a second.
- [ ] **Seat:** the client flying as pilot, `Blackout <client>`: leaves the seat, AUTO or nobody flies.
- [ ] **Drains off:** a blacked-out client when the ship reaches Docked: woken at 25.
- [ ] **Rack:** both canisters taken and used (Empty tags); `MissionStart`: both back full on the rack, a canister lost
  overboard too.
- [ ] **Leaves:** a carried, a towed and a ringed blacked-out client disconnects: the host's carry, tow or ring ends
  cleanly; the suit is back in the locker; the client rejoins alive. The carrier disconnects: the body is set down.
- [ ] **No controller:** `BodyUnpossess <client>` on a dead body: it still falls, floats, can be carried and towed.
- [ ] **MissionStart** with one dead and one blacked out: both alive, full, in the crew quarters, cameras normal.
- [ ] **Late join** while a body is in the hold: the joiner sees it limp; no sounds replay.
- [ ] **Lag 100 ms / 2 %, then 200 ms / 2 %:** blackout, wake and death show on both machines within the ping; the carry
  doesn't rubber-band more than the passenger carry does; the woozy start brings no correction burst.
- [ ] **Owner-only:** the client still cannot read the host's Air, Warmth, Health or tank; the public struct has none of
  them.
- [ ] **The regression list** in V2.11.
- [ ] **Perf:** vitals step for 4 players with one blacked out, one dead, under 0.08 ms on the server.

### V2 numbers (all PLACEHOLDER, `FCrewVitalsTuning`)

| Number | Value |
| --- | --- |
| `BlackoutSeconds` | 15 s |
| `BlackoutPauseCapSeconds` | 30 s (stopped time per blackout) |
| `WakeThreshold` | Air and Warmth 25 |
| `WakeStandSeconds` / `WoozySeconds` | 2 s / 3 s |
| `WoozySpeedMultiplier` | 0.5 (walk, jets, puffs) |
| `CanisterHoldSeconds` / `CanisterReachCm` | 2 s / 200 cm |
| `CanisterFloor` / `CanisterSuitTankAdd` | Air and Warmth to 50 / +50 % tank |
| `TugWakeFloor`, `GateWakeFloor` | 25 |
| Body carry speed / toss | x0.5 / half the passenger throw (physics-netcode) |
| Canister mass, lost value | 4 kg, 50 (V4) |
| Deceased cam | 250 cm up, 150 cm back, 0.5 s follow lag |

### V2 gameplay as built (gameplay-coder, 24 Dec 2026)

- **Where it lives.** The state machine, side effects, revive paths and death are in `Vitals/CrewVitalsComponent`
  (server). `FCrewVitalsPublicNet` replicates to everyone: the clock in 0.1 s steps, the clock-stopped flag, the wake
  phase, the death cause and the server times, with no vital values. It is resent on every change and once a second while
  blacked out. The screen, the deceased cam, the look lock and the limp labels are in `Vitals/VitalsHud` (local,
  cosmetic). The canister and rack are in `Vitals/AirCanister`. New tuning fields: `WakeFloor` 1 (the Air and Warmth floor
  while waking and woozy) and `DeceasedCam*`.
- **Deviation: the records.** The death records and the left-while-down list live in a world subsystem,
  `UCrewVitalsRecords`, not on the game state. It has the same server lifetime and leaves the game state alone. A dead
  body's recovered flag follows it every step (true while it lies in the hold or fore). A body whose player left is
  recorded as not recovered. [Claude, 24 Dec 2026]
- **The tug.** `UOutsideStateComponent::ServerTugPickup` calls `ServerOnTugPickup` itself, as V2.4 says (the immediate
  tug too). An earlier build inferred the pickup in the vitals step and woke anyone towed or ringed inside before the tug
  came; fixed after review.
- **MissionStart order.** `UMissionDirectorComponent::OnMissionStarting` is a new native delegate, broadcast just before
  `OnMissionStarted` (dynamic delegates run in no fixed order). The vitals bind it. It ends any carry or tow, takes off
  limp and woozy, moves a down person to the crew quarters (each crew pawn its own spot, 60 cm apart), fills everyone up and clears the
  records. All of this happens before the airlock's set-down.
- **The canister is its own Use target**, like the extinguisher. While held and aimed at a crewmate (a cone round the view
  plus a sight trace, because crew capsules don't block Visibility) or at a passenger, the use trace returns it, so it
  wins over any other Use there. Refusals:
  - empty: "The canister is empty. The rack refills at the next flight."
  - aimed at nothing usable: "Aim it at a crewmate."
  - the spec's lines for a conscious crewmate, a dead one and a passenger.
- **Carry input.** Throw (RMB) runs `HandleCrewBodyThrowInput` before the passenger code, which goes to
  `ServerCrewBodyAction`.
  - Lifting checks: grab reach + 100 cm slack, empty hands, the body down, then `CanBeginCrewCarry`.
  - A press-release up to the grabber's `OutsideThrowTapSeconds` (0.25 s if unset) is a tap: set down. Longer is a toss
    along the view.
- **Down guards.** A blacked-out, waking or dead player can't Use (client and server), Grab, Throw, take a passenger's
  hand or look around.
- **Hands full.** Carrying a crewmate refuses taking a passenger's hand or carrying one ("Your hands are full."), the
  pilot seat and the jump seats, and a grab (server side). A carry that ends at the rear door plane tells the carrier
  "Grab their hand outside." The body keeps its player's name (a replicated `CrewName`) after BodyUnpossess.
- **Editor-round fixes (25 Dec 2026).**
  - The canister keeps its target through `OnUseStopped(true)`, which the controller calls before `OnUseCompleted`.
  - A use aimed at nobody is refused at the start: "Aim at a blacked-out crewmate."
  - `RMB: carry` shows only within lift reach. The name label still shows from 3 m.
  - A death record keeps the full air reading from the blackout (or from the death, if they died from Fine or Low).
  - Logs name the body by its kept `CrewName`.
  - `ttm.VitalsTest` drives the canister's use path on a second blacked-out body.
- **Lift reach [Claude, 25 Dec 2026].** Measuring the lift from the eye meant a standing carrier could only lift a body
  within about 1 m of floor distance. A crew-body lift now measures the gap between the carrier's capsule and the body's
  capsule across the floor: at most `CrewLiftReachCm` 150 cm, with `CrewLiftServerSlackCm` 50 cm of lag slack on the
  server. Both are PLACEHOLDER tuning in `FCrewVitalsTuning`. You still pick the body by aiming within 3 m, and the
  `RMB: carry` prompt uses the same test.
- **Carrier view [Claude, 25 Dec 2026].** The carried body's legs filled the carrier's downward view, so the floor and jump seats could not be aimed at. The carried body's mesh is hidden on the carrier's own machine only (its shadow stays); everyone else sees the shoulder pose. The carrier's cues are the shadow, the x0.5 walk and the HUD.
- **Canister prompts.** An empty canister aimed at someone reads `[E] Canister empty`, with no hold; a press gets the
  refusal. Holding a canister aimed at nothing usable shows a quiet hint where the prompt goes: `Aim at a blacked-out
  crewmate`, or `Canister empty`.
- **Pilot tag.** The tag goes on the CREW OUTSIDE names only (`Zib, BLACKED OUT 0:09`, `Zib, DECEASED`). An inside crew
  member who is down has no pilot line yet.
- **Debug Blackout** sets Air to 0 and blacks out at once, with drains on or off. With drains off the gate wakes them on the
  next step.
- **Deceased cam.** On the dead owner's machine, the body mesh is shown to its owner and the first-person arms are hidden.
  First person comes back when they are back up.

### V2 playtest checklist (reviewer-qa, 24 Dec 2026; on top of V2.12)

**Solo**
- [ ] `Blackout` while holding a crate, sitting as pilot, on a grab handle and halfway through a locker hold: each lets go.
- [ ] `Blackout`, then mash move, jump, E, LMB, RMB and the mouse: nothing happens.
- [ ] `Kill`, then `MissionStart`: first-person view, arms and body visibility back to normal.
- [ ] `Blackout` then `EvaTugNow now` while adrift: does the person wake?

**2 players**
- [ ] Client adrift and blacked out, tug honked; tow or ring them into the vented hold before it arrives: they should stay down (known issue: they wake).
- [ ] Carry the body and sit in the pilot seat, then a jump seat; carry it and take a passenger's hand.
- [ ] Aim a canister at a body on the floor, looking down and level: the prompt should not flicker or vanish.
- [ ] Toss a body at the inner door, into a corner, onto crates and at the rear door plane: nothing launches or clips through a wall.
- [ ] Vent or pop the rear door while one player carries another.
- [ ] Two dead bodies at `MissionStart`: both in the crew quarters, not inside each other.
- [ ] Dead host at payout: the results screen and CONTINUE work.

**With lag (100 ms / 2 %, then 200 ms / 2 %)**
- [ ] Black out while sprinting and while jumping: no rubber band beyond the ping; the same on waking and when woozy ends.
- [ ] Lift and set down quickly, several times; tap and hold RMB: the client's tap is never read as a toss.

**Try to break it**
- [ ] Both players press RMB on the same body at once.
- [ ] Carrier or body disconnects mid-carry; rescuer disconnects mid-canister hold and mid-tow.
- [ ] Black out the carrier; black out someone while they reel the ring.
- [ ] Four players down at once: frame rate, and bodies settling without twitching.
- [ ] Packaged build: canister and rack visible, ragdoll works.

## V3: spectating, the dead list, the all-dead end (ready to build)

**Status (25 Dec 2026): spec ready; builds on V2 as merged (PR 64).** Every call here is **[Claude, 25 Dec 2026]**
unless marked. Where this section and the summaries above ("Spectating", "When everyone is dead", "Money and the
results") differ, this section wins.

**Goal:** dying stops being a dead end for the player. You watch your friends (and heckle them), you can see what they
see, the ship knows who is gone, the results screen tells the story, and if nobody is left the run ends at once with a
TOTAL LOSS. Nobody gets a free life by leaving and coming back.

**Smallest version worth playtesting:** the spectator view with Next/Prev over the living crew, the dead list with
rejoin, the all-dead end to the results with TOTAL LOSS, and `MissionStart` bringing everyone back.

**Built hooks V3 uses (from V2):** `UCrewVitalsRecords` (death records with net id, cause, time, place and recovered,
and the left-while-down list); `BodyUnpossess` (the body already falls, floats, is carried, towed and tug-picked with
no controller, and keeps its replicated `CrewName`); the deceased cam (replaced here); the `OnMissionStarting` native
delegate (the vitals' MissionStart reset runs before the airlock's set-downs); the F7D.5b berth-refused path
(`UDockingControlComponent`), which already jumps from Arrival straight to Payout; the hull-0 tow (`bTowed`, the TOWED
stamp).

### V3.1 Dying makes you a spectator (server)

1. At the death step (V2.5) the server waits **2 s** (`SpectateDelaySeconds`) so the dead player sees their own body go
   limp from the deceased cam, then:
2. **Unpossesses the body** through the same path as `BodyUnpossess`. The body stays in the world as an unpossessed
   limp pawn with its `CrewName` (V3.3).
3. **Marks the player dead:** `bIsDead` on `AToTheMoonPlayerState` (replicated to everyone), and the death record's net
   id joins the server's **dead list** (V3.5).
4. **Puts the controller in spectating with no pawn.** No spectator pawn and no free flying: the controller's view
   target is set **by the server** (`SetViewTarget`, which the engine sends to the owner) to the first entry of the
   watch list (V3.2). Server-set because the server must know where a pawnless player is looking: replication relevancy
   and sound both go by the view target, so a dead player watching a spacewalker 60 m out still gets that spacewalker.
5. Tells everyone with a notice: `[Ship] Kit has died (ran out of air). Gibby is sorry for your loss.`

The 2 s wait is skipped for a player who rejoins dead (V3.6) and does not apply to the solo near-death (V3.8).

### V3.2 What they can watch, and how they cycle

**The watch list** (server-built, in this order):
1. **Living crew** (connected, has a pawn, not Dead; blacked-out crew count as living), in the player state order
   (`PlayerArray`), skipping yourself.
2. **The ship's cameras:** the hull camera mounts `AHullCamMount` for DOOR, TAIL, PORT, STBD and NOSE (not DOCK), as
   "SHIP CAM: TAIL" and so on. The camera actor itself is the view target; this needs no render target and does not
   touch the pilot's monitor.
3. **Your body** ("YOUR REMAINS"), if it still exists.

- The first view after death is the first living crewmate; with nobody alive, the TAIL camera.
- **Controls while dead** (a small spectate input context the controller adds while `bIsDead`, priority above the
  default one; it is built at runtime the same way as the EVA fallback keys if no assets are set):
  - **LMB:** next.
  - **RMB:** back.
  - **Space:** for a crewmate, toggles **EYES** (their first-person view, the default) and **SHOULDER** (250 cm behind
    and 60 cm above them, a spring arm that never goes through walls).
  - **E:** the heckle ping (Should, V3.4).
  - Esc: the menu, as always.
- The client sends `ServerSpectateStep(+1 or -1)`; the server moves along the current watch list and sets the view
  target. The EYES or SHOULDER choice is local to the dead player's camera manager (no RPC).
- **The list keeps up by itself:** when the person you watch dies, leaves, or (V3.8) the run ends, the server moves you
  to the next entry within 0.5 s. A new player joining is added at their place in the order.
- **EYES on a remote crewmate:** the camera sits at their eye height and uses their replicated aim pitch
  (`RemoteViewPitch`) and yaw. The watched pawn's own body mesh is hidden on the spectator's machine only (like the
  owner's view), their held item stays. physics-netcode smooths the remote eye view so a simulated proxy's corrections
  don't shake the camera (V3.10).

### V3.3 What the dead player sees and hears (owner client only)

| Piece | Shows |
| --- | --- |
| **Banner** (top centre, small) | `You are deceased. Gibby is sorry for your loss.` |
| **Watching line** (bottom centre, where the vitals row was) | `WATCHING: Zib  (BLACKED OUT 0:09)  |  EYES   [LMB] next  [RMB] back  [SPACE] view` (the state tag comes from the public vitals struct: nothing, `LOW`, `BLACKED OUT 0:09`; never the values), or `WATCHING: SHIP CAM: TAIL`, or `WATCHING: YOUR REMAINS` |
| **Shared HUD** | The Next step line, notices, PA subtitles and the phase timer, as everyone sees them |
| **Never** | Anyone's vitals row, wrist strip, Use prompts, dossier or wrist card (owner-only stays owner-only), the helmet frame, the crosshair |
| **Sound** | The audio listener follows the view (the engine default for the view target). The V2 muffle on the dead player is off |

- **Talking and emotes: nothing new.** The game has no in-game voice chat; players use their own voice app, so the
  dead keep talking as they were. No emotes. The heckle ping (Should) is the only way the dead act in the world.

### V3.4 The heckle ping (Should)

- E while watching a crewmate in EYES or SHOULDER: a small Gibby-blue `!` marker appears for 3 s at the point the
  watched view is aimed at (a line trace from the view, 20 m), seen by everyone, with a soft "boop". One ping per 3 s
  per dead player. The marker reads `Kit says: look!`.
- Server: `ServerHecklePing`, rate-limited, traces from the dead player's current view target; a multicast (unreliable)
  draws it on every machine. It never moves anything.
- Purpose: the dead can point at the hole, the drifting crate or the forgotten canister. Being dead should feel like
  being the annoying back-seat driver, not being benched.

### V3.5 The body, and the dead list

**The body** stays an unpossessed limp pawn, all V2 rules: it can be carried, tossed, towed, cranked and tug-picked, its
recovered flag follows it (V2: true while it lies in the hold or fore), and the limp label reads `Kit (deceased)`. No
halo until V5. A body that falls out of the world is destroyed and stays "not recovered". The dead player owns nothing
in it any more (their controller has no pawn).

**The dead list** (server, `UCrewVitalsRecords`): every death record has the unique net id (or the name with no id).
"Is this id dead this mission?" is one lookup used by the rejoin rule and the all-dead check. `bIsDead` on the player
state is the replicated copy for every screen.

**The pilot panel:** a new line under CREW OUTSIDE, shown only when someone is down:
`CREW DOWN: Kit DECEASED (hold) | Zib BLACKED OUT 0:09 (cabin)`. Down crew outside keep their V2 tags on the CREW
OUTSIDE line and are not repeated here. Place names: `hold`, `cabin` (any fore space), `outside`. The line is built on
every machine from replicated state (player state `bIsDead`, the public vitals struct, the body's position, the V1 air
space lookup).

**The results screen (text only in V3; V4 adds the money lines):**
- A **CREW** row on the run summary: `Crew 2/3 reported for duty`, then one line per death:
  `Kit: forgot that the hold is the airlock. 4:12 into the flight. Body recovered.`
- Cause lines (by cause and place; PLACEHOLDER copy for the art-director's tone pass):

| Cause | Place | Line |
| --- | --- | --- |
| Air | outside | "{Name}: ran out of air outside. The view was lovely." |
| Air | hold | "{Name}: forgot that the hold is the airlock." |
| Air | cabin | "{Name}: couldn't find the hole in time." |
| Cold | any | "{Name}: froze solid. Brave, though." |
| Health | any | "{Name}: had an accident." (stages 18-20 add the real causes) |
| Debug | any | "{Name}: deleted by management." |
| Left while blacked out | any | "{Name}: left mid-nap. Presumed deceased." |

- Then `Body recovered.` or `Body not recovered.` (from the record; a player who left is never recovered).
- The run summary is built on the server by `UPayoutComponent` from `UCrewVitalsRecords` and replicates as today
  (the records never leave the server). It must build the same lines however many times the summary is rebuilt
  (`Docs/Gotchas.md`: "The run summary can be built more than once").
- **Stamps:** a red **TOTAL LOSS** stamp beside Gibby's (next to TOWED when both apply), only for the all-dead end
  (V3.8). Placeholder look: the TOWED stamp's style in red; the final art is V5.
- Should: a revive line per rescue ("Zib had a little nap outside. Kit brought a canister."), which needs a small
  blackout record (who, cause, woken how, by whom for a canister or a carry) added to `UCrewVitalsRecords`.

### V3.6 Rejoining, and leaving while down

- **A dead player who leaves:** their body stays (it is already unpossessed). On rejoin, the game mode looks the new
  login's net id up in the dead list. Dead: no pawn is spawned; the controller goes straight into spectating (no 2 s
  wait) and `bIsDead` is set on the new player state.
- **A player who left while blacked out** (V2's left-while-down list): their body left with them (V2). On leaving, V3
  turns this into a **death record** at once: cause "left while blacked out", place where they were, not recovered.
  That death is checked by the all-dead rule as a leave, not a death (V3.8). On rejoin: spectator, as above.
- **Players without a net id** (PIE, LAN with no online subsystem): keyed by the player name, as V2 does. A rename
  between leaving and rejoining in PIE is a known gap, not a cheat worth closing.
- **A spectator who leaves:** nothing changes in the world.

### V3.7 Late joiners

- A brand-new player (id not on the dead list) joins as today: alive, full vitals, in the crew quarters (the game mode's
  CrewQuarters spawn after lift-off). They join the watch lists at their place in the order.
- A new player joining during the all-dead card or Payout spawns alive as today and sees the results; they do not undo
  the TOTAL LOSS.

### V3.8 Who is left: the all-dead end, solo, and the last leaver

**The check** (server, `UCrewVitalsComponent` or the records subsystem), run after every death and every leave:
count **connected crew who are alive** (have a pawn and are not Dead; blacked out counts as alive).

| Case | When | What happens |
| --- | --- | --- |
| **All-dead end** | A **death** leaves 0 alive and the mission is running and before Payout | The end below |
| **Solo near-death** (default, see open question 4) | The mission has exactly one connected crew member and they die for the first time this mission | Gibby's Lone Crew Policy, below. A second solo death is the all-dead end. |
| **Last leaver** [Claude, 25 Dec 2026, replaces the respawn] | A **leave** leaves 0 alive while at least one dead player is connected, before Payout | The all-dead end below, the same as a death (TOTAL LOSS, towed if in flight). The results add "Kit: the last one out didn't turn off the lights." and the leaver does not count as reporting for duty. A rejoin during the end or its Payout spectates until `MissionStart`. |
| Nobody connected | A leave leaves no one | Nothing (the session ends as today) |
| Payout or later | Any | Nothing: no deaths happen then (drains are off; Health hits are not built) |

**The all-dead end:**
1. The server waits **3 s** after the death (the PA line and the body landing). Late joiners in those 3 s don't cancel
   it [Claude, 25 Dec 2026: simpler than re-checking, and the joiner sees the card].
2. Sets a new mission flag **`bCrewLost`** (replicated with the mission state) and stores the time.
3. **If the ship has lifted off and is not Docked:** the ship is towed. A new entry point on the ship damage component
   (`ServerTowForCrewLoss`) sets `bTowed` exactly as the hull-0 tow does (TOWED stamp, its notice text replaced by
   "Gibby has called the Gopher Recovery Tug. Nobody answered the radio."). The ship's flight is ended the way the
   F7D.5b berth refusal ends it before its jump, so nothing flies, docks or bumps a lane wall during the payout
   (gameplay-coder: reuse that path's nav handling; physics-netcode checks the ship comes to rest without a jolt).
   **Docked or still on the pad:** no tow.
4. **`JumpToPhase(Payout)`**, forward only, from any phase between Boarding and Refuel (never a phase inserted in the
   middle, `Docs/Gotchas.md`). Systems that act on leaving their phase (In-flight Events, Arrival, the unload) see an
   ordinary jump, as with the berth refusal.
5. **Every client** shows a 3 s card over the spectator view, then the results: `CREW LOST` big, and under it
   `Gopher Recovery Tug #7 is towing the ship home.` (towed), `The ship never left the pad.` (pad) or `The ground crew
   will see to the ship.` (docked).
6. **The results:** TOTAL LOSS stamp (and TOWED if towed), `Crew: 0 of 3 reported for duty` (the count is the crew who
   were aboard at lift-off or joined later), and the death lines.
7. **Money until V4** (replaced by "V4 economy, as decided" above, 25 Dec 2026): the payout reads `bCrewLost` and, until economy-designer sets V4's rules, pays the run exactly as
   the F7D.5b berth refusal does (no contract pay, the existing refusal fees and refunds), plus the tow when towed. V4
   replaces this with its own rules (the earlier plan's "cargo delivered Late and Damaged, passengers Furious" is
   economy-designer's call to confirm). No new numbers in V3.
8. CONTINUE works for dead players (the V2 checklist's dead host case); the next `MissionStart` respawns everyone
   (V3.9).

**Gibby's Lone Crew Policy (the solo near-death, default; flagged for Jake as open question 4):**
- Solo only (exactly one connected crew member at the moment of death). [Jake, 25 Dec 2026] **A solo crew member has 3
  lives a mission** (`FCrewVitalsTuning::LoneCrewLives` 3 = `Data/Milestone5_Vitals.csv` LoneCrewLives): deaths 1 and 2
  each apply the policy, death 3 is the all-dead end (TOTAL LOSS). (Was: once per mission.)
- [Claude, 25 Dec 2026] The uses are a count on `UCrewVitalsRecords` (`GetLoneCrewPolicyUses`, cleared at MissionStart);
  the policy applies while uses < LoneCrewLives - 1. The death's record is flagged as a policy use at the death, not after
  the 2 s delay (off the dead list at once; a debug CrewLostNow in the delay, or a body that is someone else's pawn by
  then, puts it back on the list).
- [Claude, 25 Dec 2026] The solo player's vitals row ends with **LIVES 2** and three pips (filled for the lives left,
  this one included; faint for the used ones), from Boarding to Payout, only while solo with the policy on. Alone in the
  row it is drawn dim and the seated pilot does not see it. Server: `UCrewLossSubsystem::GetLoneCrewLivesLeft`; it goes
  to the owner only in the owner-only vitals sample (`LoneCrewLives`, `LoneCrewLivesMax`).
- Instead of becoming a spectator, after the 2 s deceased cam the screen fades and you are **respawned alive in the
  crew quarters** at Air and Warmth 25 and Health 50, woozy for 3 s, with no suit. Your old body is removed (so there is
  no body to recover). PA: "Gibby's Lone Crew Policy has been applied. Please try harder."
  [Claude, 25 Dec 2026] with the lives left: "Gibby's Lone Crew Policy has been applied. 2 lives left. Please try
  harder." after the first, "... That was your last spare. Please try much harder." after the second.
- The death record stays (cause and place as usual) with a `LoneCrewPolicy` flag; the results line reads
  `Kit: {cause line} Revived under Gibby's Lone Crew Policy.` V4 decides whether it costs money.
- ~~A second solo death that mission is the all-dead end.~~ The third ([Jake, 25 Dec 2026]). Every use has its own
  results line (`... Revived under Gibby's Lone Crew Policy.`) and its own 500 bill line.
- If a second player joins later, the uses so far stay with the mission (and come back if they leave again); with two or
  more connected crew it never applies and LIVES is hidden.
- Why: solo has nobody to revive you; one death ending a long solo run felt too harsh to ship as the default, but a
  second death still ends it, so the danger stays real.

### V3.9 MissionStart: everyone back in a pawn

Inside the V2 `OnMissionStarting` handler (before the airlock's set-downs), for every connected crew controller:
- **Dead with a body still in the world:** the body is reset by V2 (limp off, full, moved to its crew quarters spot);
  then the controller **re-possesses its own body**. The view goes back to first person, the spectate input context is
  removed, `bIsDead` clears.
- **Dead with no body** (left and rejoined, fell out of the world, the solo policy removed it): `RestartPlayer` at the
  crew quarters spot (a new pawn in uniform, no suit).
- **Bodies of players who are not connected** are destroyed.
- The dead list, the records, `bCrewLost`, the Lone Crew Policy use and the heckle timers clear (V2 already clears the
  records).
- A `MissionStart` after an all-dead Payout in mid-flight must leave the ship and the nav exactly as a normal
  `MissionStart` does (back at home). This is the riskiest join of systems in V3 and gets its own test.

### V3.10 Build split by owner

| Owner | Work |
| --- | --- |
| **gameplay-coder** | The spectate step after death (delay, unpossess, `bIsDead`, the dead list lookup); the server watch list and `ServerSpectateStep`; the spectate input context; the local EYES and SHOULDER camera modes and hiding the watched mesh on the spectator's machine; the dead player's HUD (banner, watching line, hiding the private HUD); the death notice; the heckle ping (Should); the pilot CREW DOWN line; the run summary CREW row, cause lines and the TOTAL LOSS stamp; rejoin and late-join in the game mode; the left-while-blacked-out death record; the all-dead check, the end, `bCrewLost`, the card, the payout's stand-in rules; `ServerTowForCrewLoss`; the Lone Crew Policy; the `MissionStart` re-possess and `RestartPlayer`; debug; headless test (`ttm.VitalsTest` V3 cases) |
| **physics-netcode** | The ship coming to rest at the all-dead end with no jolt or lane-wall bump; the remote EYES view smoothing (a simulated proxy's corrections and the aim pitch, so watching a spacewalker isn't jittery); re-possessing a body at `MissionStart` with no correction burst (the V2 `SetBodyState` and no-controller physics flags turned back cleanly); relevancy of far adrift bodies and spacewalkers for a pawnless viewer at 60 m and more |
| **economy-designer** | Confirms the V3 stand-in money (berth-refusal rules plus the tow) is acceptable until V4; whether the Lone Crew Policy costs money (V4) |
| **art-director** | A tone pass on the cause lines, the banner, the card and the PA copy (V5 does the look) |
| **editor-operator** | Builds, the 2P and 3P tests, the spectate input assets if they are made as assets (a script like `Tools/Input/make_eva_jet_inputs.py`) |
| **reviewer-qa** | Review (no private HUD leaks to a spectator; every leave and rejoin path; the all-dead jump from each phase), `Docs/Mechanics.md` entry |

### V3.11 Server and client split

| Piece | Server | Owner client (the dead player) | Other clients |
| --- | --- | --- | --- |
| Becoming a spectator | Delay, unpossess, `bIsDead`, dead list | Sees the view change | See the body, the notice |
| Watch list and stepping | Builds the list, sets the view target | Sends `ServerSpectateStep`; EYES or SHOULDER locally | Nothing |
| Watched view | View target drives relevancy and sound | Camera at the target; hides the watched mesh locally | Nothing |
| Spectator HUD | Nothing | Banner and watching line from replicated state | Nothing |
| Heckle ping (Should) | Rate limit, trace, multicast | Presses E | Draw the marker |
| Pilot CREW DOWN line | Nothing new | Built from replicated state | Same |
| Dead list, left-while-down death record | Server only | Nothing | Nothing |
| Rejoin as spectator | Game mode login | Spectates at once | `bIsDead` on the new player state |
| All-dead end, solo policy, last leaver | Server (director, damage, records) | The card and results | Same |
| Results CREW row, TOTAL LOSS | Run summary built on the server | Results widget | Same |
| MissionStart re-possess or restart | Server | View back to first person | See the pawn stand up |

### V3.12 Touched built systems and their regression checks

| Built system | What V3 does to it | Regression check |
| --- | --- | --- |
| **V2 vitals, body and carry** | Unpossess at death; re-possess at `MissionStart` | `ttm.VitalsTest`, `crewbody_headless.sh` at 0/100/200 ms; carry and tow a body |
| **V2 deceased cam** | Kept for the first 2 s only | `Kill` shows it for 2 s, then the spectator view |
| **Game mode login and spawn** (CrewQuarters after lift-off) | Rejoin as spectator; `RestartPlayer` at `MissionStart` | Join in flight (alive, crew quarters); join on the pad; two joiners at once |
| **Player controller input** (default and EVA fallback contexts, Use, debug RPCs) | A spectate context while dead | Living players' every key unchanged; debug commands still run from a dead host and client |
| **HUD** (Next step line, notices, prompts, helmet frame) | A pawnless owner path | Living HUD unchanged; nothing in the HUD crashes or draws stale with no pawn |
| **Hull-O-Vision** (mounts, selector, monitor) | Mounts used as view targets | The pilot's monitor and selector still work while a spectator watches a mount |
| **Mission director** `JumpToPhase` | Jump to Payout from every phase | The berth-refusal jump (F7D.5b); a normal full run; the In-flight Events phase-change trap (`Docs/Gotchas.md`: test an all-dead end during a blowout) |
| **Ship damage tow** (hull 0) | New entry point | Hull-0 tow on its own: TOWED stamp, bill |
| **Docking and arrival** | Ended flight at the all-dead end | AUTO approach and docking in a normal run; nothing docks during an all-dead Payout |
| **Payout, run summary, results widget, company save** | CREW row, TOTAL LOSS, `bCrewLost` stand-in | A clean run's results and EXEMPLARY; TOWED alone; the bank after an all-dead run matches the bill |
| **Pilot panel line** | CREW DOWN line | CREW OUTSIDE with jets, air and the V2 tags still fits with three spacewalkers |
| **Passengers** | Nothing | Boarding and a passenger run to the end (no dead crew) |
| **MissionStart** (airlock set-downs, suits back, canisters) | Re-possess first | `MissionStart` mid-EVA, mid-blowout, mid-carry, after an all-dead Payout in flight |

### V3.13 Test list

**2 players (listen server + 1 client)**
- [ ] `Kill <client>`: deceased cam 2 s, then the client watches the host in EYES; Space: SHOULDER; LMB and RMB cycle:
  host, SHIP CAM DOOR, TAIL, PORT, STBD, NOSE, YOUR REMAINS, host. The banner and the watching line show; the client
  never sees the host's vitals row, wrist strip or prompts.
- [ ] The host goes outside and drifts 60 m: the client watching sees them smoothly (no pop, no lost relevancy).
- [ ] The host carries the client's body through the inner door; the client watches it from YOUR REMAINS.
- [ ] The pilot panel shows `CREW DOWN: Kit DECEASED (hold)`; moving the body to the cabin changes it to `(cabin)`.
- [ ] Client leaves and rejoins: spectator at once, no pawn, `bIsDead` set; the old body still lies where it was.
- [ ] Client blacks out and leaves; rejoins: spectator; results line "left mid-nap".
- [ ] Both die in flight (client first, then `Kill` host): 3 s, CREW LOST card on both, TOWED and TOTAL LOSS,
  `Crew: 0 of 2`, two death lines; nothing flies or docks during the Payout; CONTINUE works; `MissionStart`: both alive
  in the crew quarters in first person, ship at home.
- [ ] All dead while docked (`Kill` both during Shore Leave): Payout, no TOWED, TOTAL LOSS.
- [ ] All dead during a blowout (In-flight Events): the jump works and the next mission's blowout roll is not broken.
- [ ] The client is dead and the host (the only one alive) quits: the session ends for the client as it does today, with
  nothing stuck on its screen.
- [ ] Heckle ping (Should): the dead client pings a hole; the host sees `Kit says: look!` for 3 s; spam E: one per 3 s.
- [ ] Lag 100 ms / 2 %, then 200 ms / 2 %: the view steps within the ping; EYES on a moving host doesn't shake.

**Solo**
- [ ] First death: Gibby's Lone Crew Policy: respawn in the crew quarters at 25/25/50, woozy, old body gone, PA line.
- [ ] Second death: CREW LOST, TOTAL LOSS, `Crew: 0 of 1`, both lines (the first with the policy note).

**3 players (listen server + 2 clients)**
- [ ] Two die: the survivor finishes the run; the dead cycle the survivor and the ship cameras only (not each other).
- [ ] The survivor blacks out: the dead see `BLACKED OUT 0:09` on the watching line; the survivor dies: the all-dead end.
- [ ] Client A dead, client B (the only living client) leaves while the host is dead: the all-dead end (CREW LOST card,
  TOTAL LOSS, towed if in flight), B's "last one out" line in the results; B rejoins as a spectator.
- [ ] A new player joins while two are dead: alive in the crew quarters, added to the dead players' watch lists.
- [ ] `MissionStart` with one body carried, one body outside and one dead player whose body fell out of the world:
  all three alive in the crew quarters, nobody inside anyone.
- [ ] The regression list in V3.12.
- [ ] Perf: two spectators watching a spacewalker, server frame time within the V2 budget.

### V3 numbers (all PLACEHOLDER)

| Number | Value |
| --- | --- |
| `SpectateDelaySeconds` | 2 s (deceased cam before spectating) |
| `CrewLostDelaySeconds` | 3 s (last death to the end), card 3 s |
| SHOULDER view | 250 cm behind, 60 cm up, spring arm |
| Heckle ping | 3 s marker, 1 per 3 s, 20 m trace |
| Lone Crew Policy respawn | Air 25, Warmth 25, Health 50, woozy 3 s, solo only; `LoneCrewLives` 3 a mission (two uses) [Jake, 25 Dec 2026] |
| Watch list re-target | within 0.5 s |

### V3 as built (gameplay-coder, 25 Dec 2026; awaiting the Editor build and the 2P tests)

- Code: `Source/ToTheMoon/Vitals/CrewSpectate.h/.cpp` (`UCrewSpectateComponent` on the player controller,
  `AHecklePingMarker`, `UCrewLossSubsystem`, the `TTMCrewSpectate` HUD helpers) and `Vitals/SpectateViewBridge.*` (the EYES
  view seam, physics-netcode's body). Numbers are on `FCrewVitalsTuning` ("Vitals|Spectate", PLACEHOLDER).
- Seams: `UCrewLossSubsystem::OnCrewLostBegin` (Where), `OnCrewUnpossessed` / `OnCrewRepossessed`, `ServerRepossessBody`;
  `UCrewSpectateComponent::ServerSetWatchTarget` and the static `OnWatchTargetChanged`; `TTMSpectateView::GetRemoteEyeView`.
- [Claude, 25 Dec 2026] One 10 Hz server poll runs the 2 s and 3 s delays and the watch re-target (0.25 s), not a timer per
  death; `TestFlushPending` runs them at once for the headless test.
- [Claude, 25 Dec 2026] The Lone Crew Policy reuses the body (reset, moved to the crew quarters, suit off, 25/25/50, woozy
  3 s) instead of destroying it and calling RestartPlayer: the player sees the same thing, there is still no body to
  recover, and nothing has to re-possess. Its PA line is a notice (`[Gibby] ...`) until the PA has a server path.
- [Claude, 25 Dec 2026] The CREW row reads `Crew: X of N reported for duty` in both cases (the spec had `Crew 2/3` for
  the normal run). N is everyone seen this mission (MissionStart, a join, a death); X leaves out the dead list. A debug
  Revive takes a player off the dead list, and their line then ends "Revived.".
- Stand-in money: `bCrewLost` sets no contract pay and refunds fares (as the refused berth). Before the unload in flight,
  everything aboard is returned to sender (`UDockingControlComponent::ServerBillReturnedToSender`, extracted from
  `FinishRefusal`), even when towed, plus the tow line. A crew loss is always SEE ME.
- The heckle "boop" has no sound yet (no asset). The marker is drawn by the HUD for 3 s.
- Debug: `DeadList`, `CrewLostNow`, `Spectate [next|back|ping|list]`; `Revive <player>` also brings a spectator back
  into their body.
- Headless: `ttm.VitalsTest` V3 cases. The solo first death triggers the Lone Crew Policy. The second death in Cruise
  gives spectating, CREW LOST, TOWED and Payout. The results line is checked, then MissionStart, with the body back in
  first person, the ship at the home dock and the nav Parked.

**Review fixes (gameplay-coder, 25 Dec 2026):**
- [Claude, 25 Dec 2026] Last leaver: the respawn is gone (see V3.8). `UCrewLossSubsystem::ServerNoteLeave(Key, Name)`
  (the game mode takes the key and name at `Logout`, runs it the next tick) starts the same 3 s wait as a death; the
  records keep the leaver (`NoteLastLeaver`) for the results line and the crew count. Death and leave in one frame both
  start that one wait, in either order.
- Pending steps are never dropped before they run (no reset on a leave). A debug Revive of someone still in their dead
  body (the 2 s delay, or a pending Lone Crew Policy) resets that body (`ServerRepossessBody(PC, PC->GetPawn())`) and
  drops only their own pending step. `MissionStart` does the same for anyone still in a dead body. The all-dead end
  turns a pending Lone Crew Policy into spectating.
- The 3 s wait recounts at its end: anyone alive again (a debug Revive) cancels the end.
- Berth refusal and crew loss bill returned-to-sender once: `FinishRefusal` does nothing once the run has left Arrival
  (the crew-lost end has jumped and billed). If the refusal reaches Payout first, the crew-lost end still marks TOTAL
  LOSS (no second jump, tow or bill) and asks `UPayoutComponent::ServerRebuildSummary(Why, true)`, which also takes the
  CREW row again. The card still shows for 3 s.
- `AToTheMoonGameMode::PlayerCanRestart` refuses a spectator, anyone on the dead list, and anyone who joined during the
  end; spectating clears `bPlayerIsWaiting`. `MissionStart` and a debug Revive call `RestartPlayer` directly.
- The dead-list lookup tries the net id, then the name whenever the id misses (name collisions accepted on a listen
  server).
- [Claude, 25 Dec 2026] A Lone Crew Policy death while adrift calls the tug at once first (`ServerCallTug(.., true)`):
  the normal crew tow fee, never a rescue or its bonus.
- V3 editor round follow-ups (25 Dec 2026): the `[Gibby]` notice shows on screen; a dead player with no body comes back
  at `MissionStart` (or a debug Revive) in the crew quarters on their own 60 cm spot
  (`UCrewVitalsComponent::ServerMoveToCrewQuarters`), not at the boarding PlayerStart; the front results card shows the
  CREW row (the line, the first 2 death lines, "+N more"; the card grows to fit) and `PayoutStatus` prints it with every
  death line; everyone dead during BERTH CLOSED is "refused at the berth" (`ECrewLostWhere::RefusedAtBerth`, card line
  "Refused at the berth. The depot tug will see to the ship."), not docked.
- Headless additions in `ttm.VitalsTest`: revive inside the spectate delay (back in the own body, off the dead list),
  the wait's recount cancels the end, the last-leaver start (with the death's wait dropped first) and its results line
  (`Crew: 0 of 2`), `PlayerCanRestart` false for a spectator, the name fallback, a join during the end's Payout
  spectates. Not covered headless (needs 2 players or a dock): the refusal plus crew-lost single bill, a real leave.

### V3 playtest checklist (reviewer-qa, 25 Dec 2026)

Solo:
- [ ] Die once mid-flight: 2 s deceased view, then back in the crew quarters at 25 / 25 / 50, woozy, unsuited, first person, normal controls.
- [ ] Die a second time: CREW LOST card, TOTAL LOSS and TOWED, `0 of 1 reported for duty`, two death lines. The same lines stay if the results rebuild.
- [ ] Die adrift after a blowout (first death): where you come back, any tow fee, any rescue bonus on the results.
- [ ] Die on the pad and while docked: no tow, the right card line.
- [ ] Start the next mission after TOTAL LOSS in mid-flight: ship home, nav parked, no spectator keys or banner left.

2 players (try each with the host dead and with the client dead):
- [ ] Spectate: LMB / RMB through crew, the five cameras and your body; Space; E marker seen by both; the ping rate limit.
- [ ] No vitals row, wrist strip or use prompts while spectating; Use does nothing.
- [ ] Watched player crouches, sits, carries, goes outside, and leaves the game.
- [ ] Both die: card and results on both screens, CONTINUE from a dead host, both respawn at `MissionStart`.
- [ ] Dead player quits and rejoins: spectator, no pawn (test in a packaged build as well as PIE, ids can differ).
- [ ] Blacked-out player quits: "left mid-nap" line, rejoins as a spectator.
- [ ] A third player joins while someone is dead, during the 3 s wait, and during Payout.

With lag (100 and 200 ms):
- [ ] EYES view of a walking, jumping and turning crewmate is smooth; SHOULDER does not clip badly.
- [ ] Far apart (one adrift, spectator watching them): the watched player and nearby props keep updating.
- [ ] Re-possess at `MissionStart`: no rubber-banding, no stuck crouch or limp.

Try to break it:
- [ ] The living player quits within 2 s of the other's death (known blocker: the dead player is stuck).
- [ ] The living player quits at 5 s after the death, then rejoins.
- [ ] Both die in the same instant (hull vented, both unsuited).
- [ ] Everyone dies during a BERTH CLOSED countdown: count the returned-to-sender lines.
- [ ] Die while seated in the pilot seat, at the docking station, holding a crate, leading a passenger, carrying a crewmate.
- [ ] Die with the tug already on the way.
- [ ] `CrewLostNow` in each phase from Boarding to Refuel.

## V4: money and the results

**Must (economy-designer sets the numbers first):** the death fee and "Body recovered" half, the category label, the
EXEMPLARY block, the money rules of the all-dead end (replacing V3's berth-refusal stand-in), whether Gibby's Lone Crew
Policy costs anything; a balance check that one death costs about one bad late fee. The CREW row, cause lines and the
TOTAL LOSS stamp text moved to V3 [Claude, 25 Dec 2026]; V4 adds the money lines beside them.
**Tests:** one death recovered and one not; all dead (TOTAL LOSS with TOWED); a revive only (line, no fee); the saved
company bank matches the bill; regression: a clean run still gets EXEMPLARY.
**Found in the V3 editor round (25 Dec 2026), left for V4's money rules:**
- An all-dead run on the pad still bills the 1,750 emergency fuel top-up. (Fixed in V4 below.)
- "By the book +150" is still paid on a TOTAL LOSS. (Fixed in V4 below.)

### V4 as built (gameplay-coder, 25 Dec 2026; awaiting the editor round)

- Numbers on `FPayoutTuning` (mission template, "Payout|Crew"): `CrewDeathFee` 250, `BodyNotRecoveredFee` 150,
  `LoneCrewPolicyFee` 500, the defaults = `Data/Milestone5_Vitals.csv` (the usual way: C++ defaults kept in step with the
  CSV, no runtime import).
- `UPayoutComponent::BuildCrewFeeLines`: per death record "Crew replacement and paperwork: <Name>", plus "Body not
  recovered: <Name>" when the record is not recovered or left mid-nap; a Lone Crew Policy record only "Gibby's Lone Crew
  Policy: <Name>"; the last leaver 250 + 150. Category `AirlockRecovery`, shown as "Accidents and recovery".
  [Claude, 25 Dec 2026] These lines are not on the director's ledger: they are taken with the CREW row (first build, or a
  CREW refresh) and added to the statement's fees, so a body carried in during Payout changes neither the line nor the
  fee. A debug-revived death record still bills (it was a death).
- Any crew fee line blocks EXEMPLARY. On `bCrewLost`: no hazard pay, no bonus lines (By the book, Quick turnaround,
  stowaway bounties, rescue bonuses; the outside gag lines stay, without "+$ rescue bonus").
- `URefuelComponent` skips the emergency top-up when the director `IsCrewLost()`. Known edge: a berth refusal that
  reached Payout before the all-dead wait ended has already billed it.
- `UDockingControlComponent::ServerBillReturnedToSender`: now guarded once a mission (`bReturnedToSenderBilled`, reset
  at MissionStart; there was no guard before, the refusal's phase check did it); the all-dead end calls it wherever the
  ship is with "(crew lost)". Passengers count as delivered once the ship latched (or in Cargo Unload, Shore Leave,
  Refuel); on the pad, passengers aboard now count. Crates go through the existing rules: left on the dock is the
  forfeit (ForfeitFee), aboard is the skipped unload's Undelivered (x UndeliveredFeeMultiplier).
- `UOutsideStateComponent::ServerRescued`: no crew rescue bonus for a Dead crew member (blacked out still earns it).
- "Towed in: out of fuel" is filed under `AirlockRecovery`.
- **Abandoned flight**: `FCompanyData::PendingFlight` (`FCompanyPendingFlight`: amount, contract name, crew names, run
  type), `SaveVersion` 2 (a version 1 save loads with none). `UCompanyComponent` refreshes it at every phase change
  (written only when it changed) from the first away phase (Launch, the off-block) until Payout, clears it at MissionStart
  and when Payout banks the statement. On load a leftover one is applied (`ApplyAbandonedFlight`: through Easy Credit and
  the debt floor, solo floor for one crew name; not counted as a completed run) with the notice "[Company] Abandoned
  flight: <contract> billed <n>. SEE ME. Bank <n>." Amount (`ComputeAbandonedFlightBill`, [Claude, 25 Dec 2026] after
  the V4 review): the ledger so far; the repair bill as the all-dead end would freeze it (`EstimateOpenBill`: nothing
  once frozen, the tow in flight outside the docked phases and the berth refusal or after a hull-zero tow, else the
  zone repairs); `EstimateReturnedToSender`; the crates still aboard as undelivered (`EstimateUndeliveredFees`, the
  freeze's own tally and fee); `BuildCrewFeeLines` for every death record (players who left included); and 400 for each
  living connected crew member. [Jake, 25 Dec 2026] Solo under the policy, the living one bills every life left instead
  (`UCompanyComponent::EstimateLivingCrewBill`: the uses left x `LoneCrewPolicyFee`, then 400): with the death lines the
  crew part is 1,400 at 3 lives whatever the uses, so quitting is never cheaper than dying out. Refreshed at every phase change and 0.5 s after a join or a leave. `CompanyStatus`
  prints it. [Claude, 25 Dec 2026] The statement is a notice and the bank change, not a results
  card (there is no run to show one for). [Claude, 25 Dec 2026] Not in PIE, editor worlds, commandlets or -nullrhi test
  runs (stopping PIE mid-flight is routine): there the record is not written, a leftover one found on load is not
  applied (logged, then dropped at the next refresh), unless `ttm.Company.AbandonedFlightInEditor 1` (default 0; `ttm.VitalsTest` turns it on only for its
  Cruise check). A packaged or standalone game always writes it.
- Headless (`ttm.VitalsTest`, V4 cases, 130 checks pass): the TOTAL LOSS bill in flight (Lone Crew 500, three death
  lines, the last leaver's body line, all under Accidents and recovery; no bonus, hazard pay, pay or top-up); the
  abandoned-flight bill in Cruise (7,100 solo) and none in Boarding; the pending record through a save round trip (in
  memory) and applied on load once (to the floor); a body hauled in after a blowout: rescued, no bonus; a pad TOTAL LOSS
  (no top-up, the forfeits, returned to sender once).
- V4 review fixes [Claude, 25 Dec 2026]: a leaver already on the dead list (left mid-nap) is not noted again as the last
  one out (`NoteLastLeaver`: billed and listed once). On a TOTAL LOSS the results' stowaway rows read "bounty not paid".
  Headless (not run yet: the editor was open; needs the Editor build): the exact abandoned total in Cruise on a cargo run
  with the crates aboard (solo after the Lone Crew Policy: 500 + 400), the crate estimate equal to what the TOTAL LOSS
  billed, the hull-zero tow billed once, a blacked-out last leaver billed 250 + 150 once.

### V4 playtest checklist (reviewer-qa, 25 Dec 2026)

Turn the abandoned flight on for editor tests with `ttm.Company.AbandonedFlightInEditor 1` and set it back to 0.

Solo:
- [ ] Die once and finish: one 500 line, not EXEMPLARY, bank matches the statement.
- [ ] Die once adrift after a blowout: 500 plus the crew tow, no rescue bonus.
- [ ] TOTAL LOSS in flight and on the pad: no pay, bonus, hazard pay or top-up; crates, bags and passengers billed once.
- [ ] Quit after lift-off (cargo run), reload: compare the abandoned bill with the TOTAL LOSS bill from the same spot.

2 players (host dead, then client dead):
- [ ] One body aboard (250) and one adrift or gone (400); statement and bank match on both screens.
- [ ] Carry a body in during Payout: lines and fees do not change on rebuild.
- [ ] Revive from a blackout: no fee, EXEMPLARY still possible.
- [ ] Haul in a dead crewmate after a blowout: no bonus. Haul in a blacked-out one: 50.
- [ ] Client quits mid-flight, host carries on: nothing billed for an awake leaver.

With lag (200 ms):
- [ ] Death during Arrival and during the berth refusal countdown: each line appears once on the client.

Try to break it:
- [ ] One dead, the other blacks out and quits: one death bill for the quitter, not two.
- [ ] Refusal plus everyone dead, in both orders: returned to sender once.
- [ ] Quit while hull-towed, while latched at the depot, during the taxi, and during the CREW LOST card.
- [ ] Lone Crew Policy, then quit: the bill should not be less than dying again.
- [ ] Load the same company twice after a quit: charged once.

## V5: look and sound

**Must (art-director brief first):** frost (Warmth), narrowing grey (Air) and red flash (Health) screen edges under 30;
blackout fade and wake; the heartbeat (owner, and others within 3 m from `EVitalState`); the halo over a body; the PA
line ("Gopher Spacelines regrets to announce a sudden vacancy in the crew."); the crew economy hood in place of the
passenger bubble helmet; the final canister and rack; tone cheery, corporate, never gory.
**Tests:** shots of each edge state and the halo on both machines; the heartbeat heard by the near player only; no cue
replayed for a late joiner; art-director review against `Docs/ArtStyle.md`.

Status: **Built, needs playtest (25 Dec 2026).** As built: `Docs/Mechanics.md`, "Look and sound (stage 17 V5)".

### V5 playtest checklist (reviewer-qa, 25 Dec 2026)

Solo:
- [ ] `VitalsSet` each vital under 30: its edge, the row triangle and the heartbeat; all gone when it recovers. Half strength in the pilot seat.
- [ ] `Blackout`, wait, then `Revive`: switch-off, stand-by clock, switch-on, woozy roll; sound is normal afterwards.
- [ ] `ttm.ReducedMotion 1`: no pulsing and no roll.

2 players (swap who is host):
- [ ] Near and past 3 m of a Low or blacked-out crewmate: heartbeat only when near. Stars, halo and poses match on both screens.
- [ ] Heckle ping: both hear the boop (the host is a known miss).
- [ ] Give a canister: both hear hiss and pop and see the puff and EMPTY tag.
- [ ] Carry a body inside and outside; watch from both sides for backward knees or jitter.

With lag (200 ms):
- [ ] Each sting and card plays once; the carried player's camera glides with no snapping.

Try to break it:
- [ ] Die, quit to menu and reload while blacked out: the muffle never sticks, no loop keeps playing.
- [ ] Join while a crewmate is dead: halo shows, no sting, chime or PA.
- [ ] Release the canister hold early, black out or disconnect mid-hold: the hiss stops.
- [ ] Carrier disconnects with a dead body on the shoulder: halo and pose recover.
- [ ] Packaged build: textures, sounds and meshes appear.

## Owners (summary)

- **gameplay-coder:** V1 all; V2 states, rules, canister, prompts; V3; V4 code; V5 hooks.
- **physics-netcode:** V2 limp movement, carrying a crew pawn, limp float and tow, ring auto-catch.
- **economy-designer:** V4 numbers and the balance check; may move `FCrewVitalsTuning` numbers to `Data/` after V1.
- **art-director / pipeline-artist:** V5 brief and assets; V2 placeholder canister and rack.
- **editor-operator:** every stage's 2P and lag tests; V2 rack placement.
- **reviewer-qa:** each stage's review (owner-only replication first), then `Docs/Mechanics.md`.

## Design calls made (19 Dec 2026, Claude while Jake was away; change any)

1. Three vitals: Air, Warmth, Health. Air and Warmth black you out at 0; Health kills at 0.
2. A 15 s blackout before death, with ways to revive (carry to air, reel or tow in, a spare air canister).
3. Suit tank 4 min, crew economy hood 30 s, no hood 10 s; vented holds and holed rooms drain slowly.
4. Dead players spectate the living crew until the mission ends; rejoining doesn't revive you.
5. Everyone dead ends the mission at once: towed home, TOTAL LOSS.
6. Passengers die only from the gig threats and from being outside with no hood; the lever, the blowout and the tug
   stay non-lethal for them.
7. Death costs the team a fee (300 crew, 1,000 plus the fare for a passenger), halved for a recovered crew body.

## Design calls made (24-25 Dec 2026, Claude while Jake was away; change any)

1. One 4 s locker hold refills the jets and the air tank; the 10 s "Top up your air" is dropped. The valve stays jets
   only.
2. Two numbers for breathing: the suit air tank (4 min, used only in bad air) and your Air (10 s once the tank is dry).
3. AIR gets its own vitals row above the wrist strip; the built wrist strip line is unchanged.
4. Two air spaces, hold and fore, read from built state; fore is drafted when the hold is open to space and the inner
   door is not sealed.
5. Suited people use the tank in any bad air (holed rooms too) and never lose Warmth.
6. Nothing hurts Health in stage 17 except debug; the hits come with stages 18-20.
7. Passengers and stowaways get no vitals in stage 17; NPC Health arrives with the bomb, the alien and the ray gun.
8. You never revive yourself; the canister works only on a blacked-out crewmate.
9. After waking: 2 s to stand, 3 s woozy with no second blackout.
10. A blacked-out pilot leaves the seat.
11. A body brought back aboard or collected by the tug counts as recovered.
12. A player who leaves while blacked out goes on the dead list; if only the dead are left after a leave, they respawn.
13. Any crew death blocks EXEMPLARY.
14. The pilot line shows an outside crew member's tank time (replicated to everyone in 10 s steps).
15. V2: the blackout clock stops while a friend is actively rescuing you (carrying, towing, cranking, the ring), at
    most 30 s per blackout.
16. V2: one wake rule for every path: Air and Warmth both back to 25. The tug and the drain gate (docking, payout) set
    them to 25; the canister to 50.
17. V2: the ring's rescue set-down after a blowout is not a wake by itself; the drafted hold still needs the door shut
    or a canister.
18. V2: a blackout cancels every Use hold, drops what you hold, lets go of people and the ship, and leaves a seat; a
    clip, a tow, the ring and a cork stay.
19. V2: the blacked-out screen is 90 % dark, not black; the dead get a deceased cam above the body until V3.
20. V2: the limp body is the player's own pawn with a cosmetic ragdoll, carried with RMB like a passenger, tossable,
    and works with no controller.
21. V2: the canister is a repair tool kind, revive-only, used with Use like the ticket punch; the SPARE AIR rack is on
    the hold's starboard wall just aft of the LIFE RING station, refilled only at `MissionStart`.
22. V2: a carrier can't float out carrying; at the rear door plane the body is set down (Should: turns into a tow).
23. V2: a player who leaves while blacked out or dead is noted for V3; in V2 they rejoin alive.
24. V2: woozy is x0.5 for walking, jets and puffs, no jump.

25. V3: a dead player spectates with no pawn; the server sets the view target (so relevancy and sound follow it) after a
    2 s deceased cam.
26. V3: the watch list is the living crew, then the five hull cameras, then your own body; LMB next, RMB back, Space
    EYES or SHOULDER.
27. V3: the spectator HUD is a banner and a watching line with the watched person's state tag only, never their values
    or prompts.
28. V3: no in-game voice or emotes (there is no voice chat in the game); the heckle ping is the only way the dead act
    (Should).
29. V3: the body stays an unpossessed V2 body; the dead player re-possesses it at `MissionStart`, or gets a new pawn if
    it is gone.
30. V3: a pilot panel CREW DOWN line for down crew inside; the results CREW row, cause lines and TOTAL LOSS stamp
    (text) move from V4 to V3.
31. V3: leaving while blacked out becomes a death record at once; rejoining dead (or "left while down") is a spectator.
32. V3: the all-dead end waits 3 s, tows the ship if it is flying, jumps to Payout and pays by the F7D.5b
    berth-refusal rules until V4.
33. V3: solo gets Gibby's Lone Crew Policy by default (the first solo death respawns you at 25/25/50; the second ends
    the run). Flagged for Jake (open question 4).
34. V3: ~~the last leaver rule respawns the connected dead and keeps their deaths on the bill.~~ Replaced [Claude, 25 Dec
    2026]: the last living player leaving with dead crew connected is the all-dead end ("the last one out didn't turn
    off the lights"); a rejoin during it spectates.

## Open questions for Jake

1. Should NPCs (passengers, stowaways) die only from the gig threats, as planned, or also from the blowout and the
   lever? (Kept non-lethal so far: those are built, tested and funny as they are.)
2. Should the canister also top up a conscious friend (e.g. pass one out to a spacewalker), or stay a revive-only item?
3. Is 4 min of suit air right, or should a long hull job force one trip in? (Playtest V1 first.)
4. **Solo death. Default chosen, please confirm [Claude, 25 Dec 2026]:** Gibby's Lone Crew Policy. The first solo
   death in a mission respawns you in the crew quarters (Air and Warmth 25, Health 50, old body gone, a PA quip); a
   second one ends the run with TOTAL LOSS. The alternative is the strict rule: one solo death ends the run.
5. Should a second blackout in the same mission be shorter (15 s, then 10, then 5), so the same person can't keep
   being saved? V2 gives the full 15 s every time.

#### Limp body settling (reviewer-qa, 25 Dec 2026; c034d32, 1be9bf1)

- [ ] Solo: `Blackout` while standing and at a full sprint, 10 times, at `t.MaxFPS` 30 and 120: lies flat, face not down, no visible pop or late second flop; watch the own-camera view during the roll or tip.
- [ ] Solo: black out on a crate, the luggage rack, a step and beside a wall or the pilot seat: no thrashing, asleep within a few seconds.
- [ ] 2 players: carry, set down on a crate and on the floor, set down again after a few seconds; both screens look reasonable.
- [ ] 2 players: a jolt or people pull on a resting body: it wakes, slides and settles again.
- [ ] With lag (200 ms): the client faints while running; each screen ends with a body near the capsule.
- [ ] Break it: black out and leave the ship within 4 s; blow the body out of the airlock; disconnect the carrier mid-carry; wake while rolling.

### V5 polish leftovers (25 Dec 2026, from the editor rounds)
- When the body goes to sleep, its limbs drop from 80-200 cm/s to 0 in one step, so it can look like a small freeze (physics-netcode).
- A blackout at a run takes 1.2-1.5 s to settle, against a target of about 1 s. Standing deaths settle in about 1 s.
- The dizzy stars (7 cm) and the EMPTY tag (7 cm) are specks from 2-3 m away (pipeline-artist). The economy hood's band crosses the face at eye level.
- The stars' height inside NS_DizzyStars is now z 8 (the brief said 22), with a 14 cm code offset above the head bone.
- One of six 100 ms crewbody runs gave two corrections of up to 69 cm on re-possess. It did not happen again; watch for it.
