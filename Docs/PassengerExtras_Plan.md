# Passenger Extras Plan (milestone 4: shore leave, the rear door blowout, the ticket check and stowaway, Express Disembarkation, on the new ship)

**Status (18 Dec 2026): spec only, nothing built.** Owner: game-designer. This is the build spec for the four passenger
stages that are left in milestone 4, rewritten for the ship as it is now built (`Docs/ShipLayout_Plan.md`, built and
retested 17 Dec 2026): about 26 m long, cockpit and cone nose forward, then the cabin, then **bulkhead A with the inner
wheel door**, then the **hold, which is the airlock**, with **one rear door** at the aft end that is both the cargo door
and the outer hatch.

It **replaces the build detail** of these sections of `Docs/PassengerRuns_Plan.md`, which were written for the old
15 m ship with a side airlock room:
- Stage 13, shore leave and the round-up
- Stage 11, the cabin door blowout and the rescue (now **the rear door blowout**)
- Stage 8, the ticket check and one stowaway
- Stage 9, the ticket offer, the airlock and Express Disembarkation

`Docs/PassengerRuns_Plan.md` stays the source for the passenger NPC, stages 7 and 12 (built), the goal, the Economy
hooks table and the no-farming rules. Where this doc and that one disagree, this doc wins for stages 8, 9, 11 and 13.

Jake asked Claude to make the design calls while he is away. Every call that is new here is marked
**[Claude, 18 Dec 2026]** and listed again, with a one-line reason each, in "Design calls made" at the end. Change any.
Calls carried over from the old spec keep their old tags. **All money comes from the numbers economy-designer already
set** (`Docs/Economy.md` "Passenger runs", `Data/Milestone4_Passengers.csv`). This spec adds **no new money line**.
Forces, speeds and times are PLACEHOLDERS for physics-netcode and playtest.

Read with: `Docs/ShipLayout_Plan.md` (sections 1, 5, 8), `Docs/EVA_Plan.md` (the suit, the tether, "Adrift (F6c)"),
`Docs/Mechanics.md` ("Passenger boarding", "Passenger moods", "Ship layout redesign", "EVA"), `Docs/MissionFlow_Plan.md`
(sections 4, 4a, 6, 8b), `Docs/MixedRuns_Plan.md` (the Turnaround), `Docs/Economy.md` ("Passenger runs", "Ship layout
pass").

**Hull frame (HF)** coordinates as in `Docs/ShipLayout_Plan.md`: cm, origin at the aft bulkhead's outer face on the centre
line at floor level, +X toward the nose, +Y to starboard, +Z up. World = (HF Y, -400 - HF X, HF Z + 35) in both test
levels. The rear door plane is HF X 0; bulkhead A (the inner door) is HF X 1,200 to 1,230; the cabin runs to bulkhead B
(the cockpit door) at HF X 1,800.

---

## Contents

1. What the new ship changes, in one table
2. Build order and what each stage needs first
3. Stage 13: shore leave and the round-up
4. Stage 11: the rear door blowout and the rescue
5. Stage 8: the ticket check and one stowaway
6. Stage 9: the ticket offer and Express Disembarkation
7. Shared pieces: grab handles, the people pull, the outside state, the counters
8. Server and client split
9. Controls
10. Money: every line, all existing numbers
11. UI, content and owners
12. Build stages (one PR each, split into parts)
13. Design calls made
14. Open questions for Jake

---

## 1. What the new ship changes, in one table

| Topic | Old spec (15 m ship) | Now (26 m ship, hold = airlock) |
| --- | --- | --- |
| Way off the ship at the depot | The cargo door, straight out of the cabin | Cabin, **inner door**, the full 12 m hold, the **rear door**, the berth, then the lounge archway. About 20 m from seat to berth |
| Inner door during shore leave | Did not exist | Must be open. A sealed inner door stops passengers: they queue at it and knock |
| Aboard counter | Above the cargo door | On a **shore leave post** on the berth by the rear door, with a repeater over the inner door in the cabin |
| The blowout | The cargo door's seal, right next to the cabin | **The rear door's seal**, 12 m behind the cabin. The burst reaches the cabin only through the open inner door |
| New co-op save | None | **Seal the inner door during the 3 s warning** and the cabin is safe; only the hold vents |
| Life ring | Hook and reel by the cabin door | **In the hold, by the rear door** (starboard wall), because that is where people go out |
| Shutting the door after | Door button, 2 s against the draft | Door button as built, **or CYCLE from the cabin twin**, which now also closes a blown door |
| Stowaway hiding spots | Cabin toilet, cabin luggage rack | Cabin toilet, or **the luggage rack in the hold** (it moved there in the layout pass). A rack stowaway blocks the EVA CYCLE: that is a clue |
| Cornering the stowaway | Two crew in the cabin | Its lap is the whole cabin and hold. **Seal it in the hold** with the inner door, or shut the cockpit door |
| The airlock | A small room off the cabin with its own lever | **The hold.** The lever is on the cabin face of bulkhead A, starboard of the inner door. A lever cycle vents the whole hold with a burst |
| Faulty interlock | The cabin blows out into the small room | The lever pulled with the inner door open fires the **same burst as the blowout**, through the whole ship |

---

## 2. Build order and what each stage needs first

The order stays the one the Roadmap names: **13, 11, 8, 9** (`Docs/PassengerRuns_Plan.md`, "Milestone 4 scope").

| Order | Stage | Needs before it starts | Can be built at the same time as |
| --- | --- | --- | --- |
| 1 | **13. Shore leave and round-up** | Stage 7 and 12 (built). The depot berth and refuel (built). Nothing from 4F | Anything in 4F; it touches `Passengers/` and the depot set, not `EVA/` |
| 2 | **11. Rear door blowout and rescue** | **F6c's shared outside state and the tug** (`Docs/EVA_Plan.md` "Adrift (F6c)"). If F6c has not merged when stage 11 starts, stage 11's part 11a builds that minimum first, exactly as F6c specs it, and F6c then adds only the suit beacon and the shake-offs | Stage 8 (different files) |
| 3 | **8. Ticket check and one stowaway** | Stage 7 and 12. Uses stage 13's counter if it is in, works without it | Stage 11 |
| 4 | **9. Ticket offer and Express Disembarkation** | Stages 8 and 11 (the offer needs a stowaway; the lever needs the people pull, the outside state and the tug) | - |

Nothing in this plan needs the Unreal editor until each stage's wiring part. The editor-operator parts go in the usual
queue (one editor-operator at a time).

**Milestone 4 is playable** (the Roadmap's definition: boarding, moods, one destination attraction with a shore-leave
round-up) once stage 13 is in.

---

## 3. Stage 13: shore leave and the round-up

### Goal

The run's turnaround at Gibby's Orbital Depot. The passengers get off for some free time in **Gibby's Starview Lounge**;
when the horn sounds, the crew has to get all of them back through the lounge, across the berth, through the long hold
and into the cabin before departure. One refuels while the other keeps an eye on the lounge.

### What stays from the old spec

The lounge and its attractions, the free time and its mood gain, the recall horn, the five round-up behaviours and their
chances, the late back mood hit, the tug fetch for anyone left ashore and every number
(`Docs/PassengerRuns_Plan.md` stage 13; `Docs/Economy.md` stage 13 rows).

### The place [Claude, 18 Dec 2026]

```
           +-------------------- Gibby's Starview Lounge (about 12 x 10 m) --------------------+
           |  [ big viewing window with the planet and stars ]                                  |
           |   (T1)        (T2)        (T3)        coin telescopes                              |
           |                                                                                    |
           |   [bench]               [bench]              [photo booth + Gibby cut-out]         |
           |                                                                                    |
           |   [vend][vend][vend]  <- STAFF ONLY door behind the last machine -> corridor (6 m) |
           +--------------------------------+   archway (3 m)   +-------------------------------+
                                            |                   |
   (ship)  rear door  ===>  depot berth (10 x 8 m)  ......  shore leave post .......  pump (far corner)
                                                                    DELIVERIES pad (far side, mixed runs)
```

- **The lounge** is a set tagged `ShipExterior_Depot`, about 12 x 10 m, through a **3 m archway on the port side of the
  berth, near the ship** (the side away from the pump at the far corner and the DELIVERIES pad on the far side). The
  archway's centre is 5 to 7 m from the rear door, so the crew at the door cannot see into the whole lounge: they have to
  go and look.
- **Inside:** a big viewing window along the far wall with **three coin telescopes**, **two benches**, a **photo booth with
  a Gibby cut-out**, a row of **three vending machines** and a **STAFF ONLY door** behind the last vending machine into a
  6 m dead-end corridor (crates, a mop bucket, a flickering light). The corridor is where people get lost.
- **The shore leave post** (new): a waist-high 60s pillar on the berth, 2 m port of the rear door's frame and 1.5 m out
  from the hull, holding the **aboard counter** (big flip digits, `ABOARD 3/4`), the **recall horn button** (a big red
  mushroom, Use) and a small **free time clock** (`FREE TIME 1:12`, then `RECALL`). One prop, so the door is the one place
  the crew watches.
- **The repeater counter** inside: a small flip-digit plate over the inner door on the cabin face of bulkhead A, the same
  digits. In flight stage 8 reuses it (section 5).
- **NavMesh:** one walkable path from the cabin seats, through the inner door (110 cm), the hold (along the centre line,
  between the tie-down rails), the rear door, the berth, the archway, to every attraction and the STAFF ONLY corridor.
  Passengers never walk onto the DELIVERIES pad or behind the pump (nav modifiers).
- **[Corrected to the F7 berth, 18 Dec 2026]** (art-director; the ASCII above is the old guess). The depot as built (world
  cm, the ship exterior frame: world = (HF Y, -400 - HF X, 35 + HF Z); world -X is port, +Y is aft over the berth):
  - **The pump is on the port side**, in the far corner (-310, 540), not across from the lounge. The archway still goes on
    the port side, near the ship: centre (-410, -20), 5.6 m from the rear door, 5.6 m short of the pump. The hose runs
    from the port far corner to the starboard fuel port and never crosses the passengers' walk.
  - **The DELIVERIES pad is mid-deck** (X -200 to 200, Y 200 to 400), not on the far side. Crates go straight aft from
    the door; passengers turn to port just past the collar ring.
  - **The shore leave post stands at (-140, -140, 35)** (HF (-260, -140)), yaw -60 (face A to the rear door, face B 36
    degrees off the archway). Moved there in the art Review 3 from (-170, -220), yaw -45, which hid the archway from the
    rear door. The spot before that, 2 m port of the door frame and 1.5 m out, is inside the pocket between the F7
    collar wall, its arms and the port pylon.
  - The lounge is world X -410 to -1,410, Y -340 to 860; the STAFF ONLY corridor runs aft from it (Y 860 to 1,460). The
    port rail is cut for the archway. Layout, sockets and sizes: `Docs/Art/Brief_Stage13_Lounge.md`.

### How it plays (4 passengers, 2 players)

1. **Docking ends** (existing), Shore Leave starts with its soft timer (300 s, existing fee 200). The FASTEN SEAT BELTS
   sign goes off by itself at the start of Shore Leave **[Claude, 18 Dec 2026]**. PA: "Welcome to Gibby's Orbital Depot.
   You have ninety minutes of shore leave." (It is 90 seconds.) The depot pump opens (stage 13 rule, already in the
   old spec).
2. **Unbuckle.** Belted passengers cannot leave. The crew unbuckles each one (hold Use 1 s, built). An unbuckled passenger
   stands, says a line ("Finally!") and walks off: down the aisle, through the inner door, down the hold, out of the rear
   door, across the berth and through the archway. That is about 30 m, about 14 s at 220 cm/s.
3. **The way must be open.** The rear door is open (the crew opens it at the depot with its button, as built; it stays
   shut and latched after docking). The inner door must be **unsealed**: a sealed inner door is a wall. A passenger who
   reaches a shut door waits in front of it and knocks (the cockpit door's knock, built: a line and a sound every 4 s,
   "Hello? Is this the way out?"), and loses 2 mood per 20 s of waiting ("Waiting at a shut door", new delta, same size as
   the call button's) **[Claude, 18 Dec 2026]**.
4. **Free time** starts when the first passenger steps onto the berth (90 s, existing). Each passenger picks one or two
   attractions (weighted: telescope 35%, vending machine 25%, photo booth 20%, bench 20%) and gains mood there (+2 per
   10 s, cap +20, existing). The free time clock on the post counts down on every machine.
5. **Recall horn.** It sounds by itself when free time ends. Any crew member can sound it early with the post's button
   (Use, instant); an early recall costs each passenger the mood they would still have gained (existing). The PA: "All
   Gopher Spacelines passengers, please return to your shuttle. Now. Please."
6. **Round-up.** On the horn each passenger ashore rolls one behaviour (existing chances, every run with 4 passengers has
   at least one who needs fetching and at most one asleep):

   | Behaviour | Chance | What they do | How to get them back |
   | --- | --- | --- | --- |
   | Comes back | 50% | Walks back aboard (slowly, maybe via a vending machine) to their own seat and sits | Nothing |
   | Engrossed | 20% | Stays glued to a telescope or the photo booth | Hold Use 1 s on them ("Time to go!"), then they walk back |
   | Stubborn | 15% | "Five more minutes!" | Take their hand and lead them; they drag (leader x0.7) |
   | Asleep | 10% | Asleep on a bench, snoring | Carry them (Throw, built). The only way |
   | Lost | 5% | Walked through the STAFF ONLY door into the corridor | Find them, then lead them |

   **Lead them all the way or just to the door [Claude, 18 Dec 2026]:** a Stubborn or Lost passenger who is let go
   **inside the ship** (capsule centre inside the ship interior volume) gives up and walks to their seat by themselves.
   Let go anywhere outside the ship, they go back to their attraction. So the crew only has to drag them as far as the
   rear door, not 20 m to the cabin. A carried sleeper put down inside the ship wakes ("Put me down!") and walks to their
   seat; put down outside, they fall asleep again where they are.
7. **Aboard counter** `ABOARD 3/4`. Aboard = capsule centre inside the ship interior volume (the hold counts). When every
   passenger is aboard after the horn: PA "All aboard!" and the director moves on to Refuel by itself (existing).
8. **Seats and belts after shore leave [Claude, 18 Dec 2026]:** returning passengers walk to their own seat and sit
   **unbelted**. Buckling them is **not required**: the run ends at the depot (no played return flight, Jake's rule), so a
   belt does nothing. The departure ready check does not look at belts.
9. **Departure:** the launch key departs in Shore Leave and Refuel (existing old spec rule). Ready in 1 s when the tank is
   full, the nozzle is holstered, and every crew member and every passenger is aboard; otherwise 3 s with the buzzer and
   the first reason ("Depart with Mr. Vandersnoot ashore"). Departing from Shore Leave closes the refuel as a jump past it
   does today. **The rear door does not have to be shut to depart** (the run ends at the depot; the results screen comes
   up). **[Claude, 18 Dec 2026]**
10. **Soft timer:** when the Shore Leave timer runs out, the existing one-off fee (200), and every passenger still ashore
    gets the Late back mood hit (-10, existing).
11. **Left at the depot:** a passenger still ashore at departure is fetched by the Gopher Recovery Tug: ledger line
    `Gopher Recovery Tug: fetched Mr. Vandersnoot from the lounge` (400, category Airlock and recovery), fare refunded
    (pays 0), results line "Arrived home by tug. Furious." Nobody is lost for good.

### Rules for the long walk [Claude, 18 Dec 2026]

- **Passengers walk in single file through doors.** At the inner door and the rear door, a passenger waits for one
  already in the doorway (the built nudge and stuck rules handle the rest).
- **One way at a time is not enforced.** People going out and people coming back pass each other in the hold (it is 4 m
  wide). The built nudge steps an idle one aside.
- **Wanderers in the hold:** a passenger never stops in the hold on purpose. The hold is not an attraction.
- **Should: "I forgot my hat".** A passenger who came back by themselves has a 10% chance, once per run, to turn round at
  their seat and walk back out to the lounge ("I left my hat at the telescope!"). It gives the 4-player "door minder" a
  job. Never for someone the crew led or carried back.

### On a mixed run (the Turnaround) [Claude, 18 Dec 2026]

Shore leave runs inside the Turnaround at the same time as the unload (`Docs/MixedRuns_Plan.md`). On the new ship the
crates and the passengers use **the same rear door and the same hold**. That is meant to be busy and funny:
- Passengers walking out meet crew carrying crates down the hold. Both sides use the built nudge: an idle passenger steps
  aside, a walking one waits behind a crew member in the doorway.
- **A thrown crate that hits a passenger** knocks them down (the existing knocked down -10 and tumble). Server rule: a
  crate moving faster than 300 cm/s whose capsule contact is with a standing passenger. Should in stage 13, Must in the
  mixed-run stage.
- Passengers never pick up, push or carry crates.

### Server and client

The server owns the behaviours, the rolls, the free time, the horn, the counter and the departure rule. Replicated:
each passenger's `FPassengerNetState` gains `ShoreState` (Aboard, WalkingOut, Ashore, AtAttraction, WalkingBack) and
`RoundUpBehaviour`; the manifest gains `ShoreLeave` (free time end time on the server clock, horn sounded, aboard count).
Every machine draws the post's digits, the clock and the repeater from that. The horn and the PA play from a counter.

### Code hooks (gameplay-coder)

- `Passengers/ShoreLeaveComponent` (new, on the game state next to the manifest): free time, horn, behaviours, aboard
  count, the Late back hit, the tug fetch at departure.
- `Passengers/ShoreLeavePost` (new actor): counter, horn button (`IUseInteractable`, instant), clock.
- `Passengers/PassengerPoints`: `APassengerAttractionPoint` (new, with a type: Telescope, Vending, PhotoBooth, Bench,
  StaffOnly) for the lounge. The passenger AI walks to one and plays the idle there.
- `PassengerCharacter`: the new shore states, "let go inside the ship walks to the seat", the door knock at a sealed
  inner door (reuse the cockpit door's knock rule, with the inner wheel door as the blocker).
- Refuel: `URefuelComponent` opens when Shore Leave starts on runs that have it (existing old spec hook).
- Launch key depart rule: learns Shore Leave and passengers ashore.
- Payout: reads ashore and fetched passengers.
- Mission template: Shore Leave on passenger runs stops being the 1 s placeholder: 300 s soft timer, no auto-advance
  (the "All aboard" rule moves it on). `ShoreLeaveLateFee` 500 → **200** (`Data/Milestone4_Passengers.csv`).

### Debug (server, not in Shipping)

`ShoreFree` (start free time now), `ShoreHorn`, `PaxBehaviour <Id> <Back|Engrossed|Stubborn|Asleep|Lost>` (forces the
next roll), `PaxAshore <Id|All>` (teleport to an attraction), `PaxToShip <Id|All>` (teleport to their seat),
`ShoreStatus`. HUD debug line: `Shore: free 0:41 | ashore 3 (Ploom telescope, Fitch bench asleep) | aboard 1/4`.

### Build notes and calls (gameplay-coder) [Decided by Claude, 18 Dec 2026]

Built on `claude/passenger-stage13` (DebugGame compiles). Calls made while building:

- **Where the state lives.** The shore leave's own state (free time end, horn, aboard count, PA and horn counters) is
  `FShoreLeaveNetState` on `UShoreLeaveComponent` (game state), not inside `FPassengerManifestState`. Each passenger's
  `FPassengerNetState` gains `ShoreState`, `RoundUpBehaviour`, `AttractionType` and `bAsleep`; the manifest entry copies
  them and adds `bFetchedByTug`. Status `Ashore` = off the ship after lift-off.
- **Sending them out.** Before the horn, the server sends one unbelted passenger inside the ship (seated, standing or
  walking to their seat) every 1.5 s (`ShoreSendIntervalSeconds`), so they leave in a line, not a clump. "Finally!"
- **Free time at the attractions.** A stay of 25 to 45 s (`AttractionStayMin/MaxSeconds`), then a 50% chance
  (`SecondAttractionChance`) of a second attraction; otherwise they stay put until the horn. Points with room first
  (`Capacity`); when all are full, any point. All three are placeholders for economy-designer.
- **Before the horn, let go inside the ship:** they stand and are sent out again by the next send. After the horn: they
  walk to their seat (as specced).
- **Round-up targets.** Engrossed walks to the nearest telescope or photo booth if not at one; Asleep walks to the nearest
  bench point (none: falls asleep where they stand); Lost walks to the nearest StaffOnly point. With no telescope / booth
  or StaffOnly point in the level, Engrossed and Lost become Stubborn (logged). Comes back: "Coming, coming!" and walks to
  the seat (no vending stop yet).
- **The guarantee** (at least one to fetch, at most one asleep) applies when the run's roster is 4 or more
  (`RoundUpGuaranteeMinPassengers`), counting only the passengers ashore at the horn; `PaxBehaviour` forced rolls are
  never re-rolled.
- **Anyone still inside the ship at the horn** (walking out) turns round ("Already? I only just got off!") and goes home;
  they do not roll.
- **Engrossed recall:** hold Use 1 s (`RecallHoldSeconds` on the passenger) "Time to go! (Ploom)" → "Oh! Is it that time
  already?", they walk home. Counts as handled (no hat).
- **The hat** (Should): rolled once per passenger per run, when they sit in their own seat after the horn having come back
  by themselves (not led, carried or recalled) and before "All aboard!". 1.5 s later they stand: "I left my hat at the
  telescope!", walk to the last attraction, "Found it!", walk home. "All aboard!" waits for them. Leading or carrying them
  on the way cancels the trip.
- **"All aboard!"** needs everyone inside the ship volume after the horn and nobody walking out or about to go for a hat.
- **Shut doors.** The inner door counts as shut while sealed; the rear door while it is more than 35% closed. The waiting
  spot is 90 cm in front of the door on the passenger's side. Knock line going out "Hello? Is this the way out?", coming
  back "Hello? Let us back in!". Single file: a walker within 2.2 m of a doorway waits 0.5 s while another walking
  passenger is within 60 cm of its centre.
- **The tug fee** is recorded under the Shore Leave phase. A fetched passenger's mood is set to 0 (Furious) and they say
  "You LEFT me there?!"; the results row reads "Arrived home by tug. Furious." with fare 0.
- **Departing from Shore Leave** jumps to Payout (as a Refuel jump does); the pump opens at the start of Shore Leave on
  runs with a Refuel phase and stays open into Refuel. The not-ready reason "Depart with {name} ashore" comes after the
  crew reason.
- **Mixed runs** keep CargoUnload, then Shore Leave, in sequence (the Turnaround is not built). Shore Leave no longer
  auto-advances on either run type.
- **The post** shows (with collision) only while the depot exterior shows on a run with a Shore Leave phase; the
  `ALoungeShutter` is down at the depot otherwise (art brief). Neither is tagged `ShipExterior_Depot`. Before the card
  meshes are imported the post draws two text lines instead.
- **The horn** plays from the post's `HornSpeaker` socket and every actor tagged `ShoreLeaveHornSpeaker`; 2D when there
  are none. Placeholder sound until `SFX_ShoreHorn` exists: `SFX_TugHonk`.
- **Crate knock** (Should): the passenger's server `NotifyHit` (and a public `OnStruckByCargo` for physics-netcode): a
  cargo actor moving at 300 cm/s or more (`CrateKnockMinSpeedCmS`) knocks down a standing passenger (not seated, led or
  carried), at most once per 2 s: the existing knocked down (-10, a tumble), "Ow! Watch the luggage!". Any phase.
- **Stubborn drag:** `APassengerCharacter::GetLeadSpeedMultiplier()` returns 0.7 for a Stubborn passenger; physics-netcode
  applies it to the leader.
- **Review fixes (after f5245d9):**
  - A shore leave with nobody eligible to go ashore (no passengers, or all left behind, removed or fetched) moves on to
    Refuel at once. It no longer sits there until the 300 s fee.
  - The tug only fetches on a departure **from the Shore Leave phase**. After "All aboard!" (Refuel), a passenger who
    ends up outside is not fetched or billed. The "Depart with {name} ashore" reason shows only in Shore Leave.
  - Led or carried outside counts as Ashore before the horn and WalkingBack after it, never AtAttraction (a carried
    sleeper).
  - The crate knock ignores a crate someone is holding.
- **Matched to the imported lounge art (stage 13 art pass):**
  - The post's Aboard cards sit at scale 1.4 (clock, word and lamp cards and all repeater cards at 1.0).
  - After the horn the three clock digit cards hide and the RECALL word card shows in their place.
  - Tagged horn speakers (`ShoreLeaveHornSpeaker`) use the `HornSpeaker` socket (the horn prop) or `HornSpeaker_Out`
    (the archway) on any of the actor's meshes.
  - New cosmetic `ALoungeCorridorLamp`: the STAFF ONLY corridor's tube. Lamp_1 drops out at random (lit 1.5-7 s,
    out 0.04-0.3 s, 40% stutter), swaps `_On`/`_Off`, its light and the tube buzz go with it, and each dropout
    crackles. Lamp_2 (`bFlickers` off) is always Off. Local on every machine, not replicated, so players see
    different flicker beats.
  - Not done (left for later): the attraction one-shots (VendingUse, TelescopeCoin, TelescopeTick, PhotoBooth) and the
    photo booth flash. Which attraction a passenger is at is server-only, so these need a small replicated hook.
- **The post moved** (art Review 3) to world (-140, -140, 35), yaw -60: from the rear door, the old spot (-170, -220),
  yaw -45, hid the archway. No code holds the spot; the placement script (`Tools/Tests/eva/layout_place.py`, the post
  and its NavMesh null box) and the late-join look in `Tools/Tests/shore/s13_net.sh` are updated.
- **The cabin repeater hides on runs with no Shore Leave phase** (cargo runs, and before a run is picked), as the spec
  says ("Hidden on cargo runs"). It shows on any run with a Shore Leave phase, in flight too. Visibility only: it has no
  collision.
- **No more endless straight steps (2-player playtest fix):**
  - When a walk's goal is off the NavMesh, a straight step is allowed only for the last bit: within 250 cm and 100 cm
    level, and inside the ship or already at the end of the NavMesh path. The rows 3A/3B cockpit-door threshold still
    works this way: the path ends at (-19, -2164) and the last bit is straight.
  - Otherwise the goal is snapped to the nearest NavMesh point (within 300 x 300 x 200 cm) and the passenger walks
    there; the next try does the last bit. A passenger standing off the mesh steps back onto it (up to 250 cm). With
    nothing sensible they stand, and the stuck rule tries again later.
  - The stuck rule's straight step at the seat happens only inside the ship within 250 cm of the stand point, and a
    straight step that also sticks is followed by a real NavMesh re-path, never another straight step.
- **Corridor lamp flicker fixed (stage 13 retest):** it ran inverted (lit about 0.2 s, dark for seconds) because
  `SetActorTickInterval` inside `Tick` applies a tick late. It now runs on one-shot timers: lit 1.5-7 s, out 0.04-0.3 s,
  40% of dropouts stutter (back on 0.05-0.15 s, then out again).
- **Lead lost-grip rule, as intended:** the server lets go only after the passenger is more than `LostGripDistanceCm`
  (250 cm, 3D) from the leader for `LostGripSeconds` (0.5 s) in a row. A single 278 cm sample at 100 ms / 2% loss,
  with 166 and 189 cm samples 0.5 s either side, is under that grace, so no drop is right.
- **Calls from the stage 13 retest (coordinator):**
  - The post at (-140, -140) still hides the archway's aft leg from the rear door's centre; the opening, the forward
    leg and the STARVIEW sign show. Accepted: moving it further aft runs into the crate lane and the fuel hose.
  - The lounge window glass stays hidden in the level. It reflected the bright room and washed out the painted sky
    (sky grey 134-148 with the glass, 60 or less without). A lounge-only low-reflection glass is a later art item.
  - The cockpit door nav link (`PX_NavLink_CockpitDoor`) lets row 3 stand up into the cockpit and still path out.
    Row 3's StandOffset pointing into the cockpit is a known item for later.
  - The horn plays from the two lounge horn speakers and the post only. The code also supports the archway's
    `HornSpeaker_Out` socket, but the archway is left untagged.

#### Stage 13 known limits (reviewer-qa final review, 18 Dec 2026; none block the merge)
- Free time against the 300 s timer: a slow unbuckle plus open-the-door can eat the timer before the horn (fee 200,
  Late back hit). Economy to confirm.
- A leader's Dragging speed follows a passenger turning Stubborn within about 0.25 s (the server re-checks 4 times a
  second), not instantly. Each switch is a mode change, covered by the 2 s grace window on the server.
- The crate knock has two paths (the crate's physics hit and the passenger's `NotifyHit`); the 2 s per-passenger guard
  and the reaction lock stop a double fire. Every crate now has hit events on and ticks every frame on the server
  (a small cost per crate; watch it on a run with many crates).
- Corridor lamp flicker is local, so players see different beats. Cosmetic.
- Attraction one-shots (VendingUse, TelescopeCoin, TelescopeTick, PhotoBooth and its flash) are not done.
- The post hides the archway's aft leg from the rear door's centre; the window glass is hidden; row 3's stand offset
  points into the cockpit (nav link covers it).
- `SFX_ShoreHorn` and `SFX_PaxSnore` may be missing: the horn falls back to `SFX_TugHonk`, the snore is silent.

#### Placeholder tuning invented in code (not in `Data/Milestone4_Passengers.csv` yet; economy-designer to adopt)

| Number | Where | Value |
| --- | --- | --- |
| Send-out interval (one passenger at a time) | `FPassengerRunTuning::ShoreSendIntervalSeconds` | 1.5 s |
| Stay at an attraction during free time | `FPassengerRunTuning::AttractionStayMinSeconds` / `AttractionStayMaxSeconds` | 25 to 45 s |
| Chance of a second attraction | `FPassengerRunTuning::SecondAttractionChance` | 0.5 |
| Attraction weights (spec numbers, not yet CSV rows) | `FPassengerRunTuning::AttractionWeight*` | 35 / 25 / 20 / 20 |
| Snore interval | `FPassengerRunTuning::SnoreSeconds` | 4 s |
| Crate knock speed (spec number, not yet a CSV row) | `FPassengerRunTuning::CrateKnockMinSpeedCmS` | 300 cm/s |
| Stubborn leader multiplier (spec number, not yet a CSV row) | `FPassengerRunTuning::StubbornLeadSpeedMultiplier` | 0.7 |
| Guarantee roster size (spec number, not yet a CSV row) | `FPassengerRunTuning::RoundUpGuaranteeMinPassengers` | 4 |
| Knock interval at a shut door (spec number, not yet a CSV row) | `FPassengerRunTuning::DoorKnockSeconds` | 4 s |
| Recall hold on an Engrossed passenger | `APassengerCharacter::RecallHoldSeconds` | 1 s |
| Rear door counts as shut when more than this closed | `TTMShoreLeaveLocal::ShoreRearDoorShutAlpha` (code constant) | 0.35 |
| Wait spot in front of a shut door | `TTMShoreLeaveLocal::ShoreDoorWaitOffsetCm` (code constant) | 90 cm |
| Delay before the hat trip | `APassengerCharacter::SitIn` (code literal) | 1.5 s |
| Single file at doorways: busy / approach / yield | `TTMPassengerCharLocal::PaxDoorway*` (code constants) | 60 cm / 220 cm / 0.5 s |
| Cargo knock cooldown per passenger | `TTMPassengerCharLocal::PaxCargoKnockCooldownSeconds` (code constant) | 2 s |
| Post cap press | `AShoreLeavePost::CapPressSeconds` | 0.15 s |

### Tests (2-player PIE, listen server + 1 client)

1. Full passenger run to the depot. At the dock, the inner door is open. Unbuckle all four; they walk out through the
   hold and the rear door to the lounge. The counter steps down on both screens.
2. Seal the inner door before unbuckling: the first passenger stops at it and knocks; unseal it, they carry on.
3. The client refuels during free time; the host sounds the horn early.
4. Force one of each behaviour with `PaxBehaviour`. Get everyone back. Lead the Stubborn one only as far as the hold and
   let go: they walk to their seat alone. Carry the sleeper and put them down on the berth: asleep again; put down in the
   hold: wakes and walks.
5. `ABOARD 4/4` on both screens, PA, the director moves to Refuel by itself. Depart.
6. Again, depart with one passenger ashore: the tug fetch line, the refund, Furious on the results.
7. Let the Shore Leave timer run out with two ashore: the fee once, -10 mood each.
8. Lag (200 ms, 2% loss): leading the Stubborn passenger across the berth and through the rear door, no snapping.
9. Cargo run regression: the lounge is shut (the LOUNGE CLOSED shutter is down), no post shown, nothing else changes.

### Playtest checklist (reviewer-qa, 18 Dec 2026)
Tools: `ShoreStatus`, `ShoreFree`, `ShoreHorn`, `PaxBehaviour <Id|All> <Back|Engrossed|Stubborn|Asleep|Lost>`, `PaxAshore`, `PaxToShip`, `MissionJump ShoreLeave`.

**Solo**
- [ ] Passenger run to the depot. Open the rear door, unbuckle all four: they leave one every 1.5 s, down the hold, out of the door, to the lounge. The aboard counter steps down. Free time (90 s) starts when the first one is outside.
- [ ] Refuel from the pump during free time, sound the horn early from the post: mood gain stops, PA plays, the round-up rolls. Count the five behaviours over a few runs: with 4 passengers there is always at least one to fetch and never two asleep.
- [ ] Force each behaviour. Engrossed: hold Use 1 s, they walk home. Stubborn: lead them to just inside the rear door and let go: they walk to their seat alone. Let go on the berth: they go back to the attraction. Lost: find them in the STAFF ONLY corridor. Asleep: a hand-hold is refused; carry them in, put down inside (wakes, walks home), put down on the berth (asleep again).
- [ ] "All aboard!" with everyone back, Refuel opens by itself (it was already open), depart. Results show the fares.
- [ ] Depart with one passenger still ashore: "Depart with X ashore" and the 3 s buzzer; then the ledger line (400, Airlock and recovery, once), their fare 0, "Arrived home by tug. Furious."
- [ ] Depart straight from Shore Leave with nobody out, and with all four still seated: allowed, no fee, nobody fetched.
- [ ] Let the 300 s timer run out with two ashore: fee 200 once, -10 each once; keep playing, nothing repeats.
- [ ] Seal the inner door before unbuckling: first passenger waits and knocks every 4 s, -2 mood per 20 s. Open it: they carry on. Same at the rear door (shut, and half shut).
- [ ] Hat (set `HatChance` to 1 to test): a passenger who came back alone goes out again once, "All aboard!" waits for them, they never do it twice.
- [ ] Cargo run regression: no lounge, no post, no Shore Leave phase, nothing else changes. Refused berth (F7): no shore leave, no tug fee, fares refunded once only.

**Two players**
- [ ] One refuels, one watches the lounge. The post's digits, clock, horn and PA match on both screens; the horn sounds once per machine.
- [ ] Host leads a Stubborn passenger while the client carries the sleeper through the same doorway. Single file at the doors, no one stuck or pushed out.
- [ ] Both players press the horn button at once; both grab the same passenger (lead, carry): one wins, nobody is duplicated or lost.
- [ ] Late join in the middle of free time and in the middle of the round-up: the joiner sees the right counter, clock and passenger poses, and does not hear the old horn or PA again.

**Lag (about 200 ms, 2 % loss on the client)**
- [ ] Lead a Stubborn passenger across the berth and through the rear door: no snapping, they do not pop back to the attraction at the doorway. Carry a sleeper through the same door.
- [ ] The aboard counter and "All aboard!" never flicker on the client or announce twice.

**Try to break it**
- [ ] Restart the mission in the middle of free time, the round-up, a hat trip and a carry: new passengers, counter 0, no horn, the pump closed, nobody left walking.
- [ ] Depart while a crew member is leading a Stubborn passenger on the berth, and while a sleeper is carried outside: both are fetched once, the crew's hands are free.
- [ ] Sound the horn before anyone is outside, and again after: the second is refused.
- [ ] Throw a crate hard at a standing passenger (and a seated one, a led one): only a standing free passenger is knocked down, at most once per 2 s; a crew member running with a held crate through the doorway: check it does not knock people over.
- [ ] Close the rear door on a passenger standing in it; shut the inner door behind someone in the hold; knock them out of the ship on the berth.
- [ ] Packaged build: `SFX_ShoreHorn`, `SFX_PaxSnore` and the Zzz icon are missing: nothing errors (horn uses the tug honk).

### Content (art-director brief first, then pipeline-artist)

The lounge set (window card with the planet and stars, three coin telescopes, three vending machines, a photo booth with
the Gibby cut-out, two benches, the STAFF ONLY door and corridor dressing, the archway with a **GIBBY'S STARVIEW LOUNGE**
sign), the shore leave post (counter digits, horn mushroom, clock), the repeater plate, the horn sound, PA lines, the idle
animations (look through a telescope, press a vending button, pose in the booth, sit on a bench, asleep), snoring.

---

## 4. Stage 11: the rear door blowout and the rescue

### Goal

The first scripted in-flight event, and the "someone is outside who shouldn't be" system that the lever reuses later.
On the new ship the door that fails is 12 m behind the cabin, so the blowout is a two-room problem: **the cabin crew can
save the cabin by sealing the inner door in time; whoever is in the hold is on their own.**

### When it happens [Claude, 18 Dec 2026, extends the old spec]

- **The roll:** on a passenger run the template schedules one blowout on **about half of the runs** (confirmed
  16 Dec 2026, Economy "The blowout rolls on about half of passenger runs"). The server rolls at MissionStart
  (`BlowoutChance` 0.5 on the template). Mixed runs use the same roll. Cargo runs: none (later templates may add it).
- **In-flight Events** on a passenger run lasts **30 s** (was a 1 s placeholder). The blowout's warning starts at
  **T+10 s**.
- **It only fires when it makes sense.** At T+10 s the server checks: the rear door is shut and latched, the hold is
  pressurised (not cycling, not vented), nobody is outside (tethered or adrift) and the nav mode is Flight. If any check
  fails it tries again every 2 s until T+25 s, then skips the blowout for this run (logged:
  `[Blowout] skipped: rear door open`). So an EVA in progress never gets a blowout on top of it.
- It never fires in a nav mode other than Flight (not while docking).

### The event

1. **Warning, 3 s.** A hiss at the rear door. The **SEAL WARNING** lamp flashes red on the rear door frame, on both CYCLE
   panels and on the DOORS & AIR panel in the cockpit. The FASTEN SEAT BELTS sign comes on by itself (whatever the switch
   says) **[Claude, 18 Dec 2026]**. PA: "Please remain seated with your seat belt fastened. Which it already is. Right?"
   The crew grabs a handle, a passenger, or **the inner door's wheel**.
2. **Burst, 3 s.** The rear door pops open (the built door pop: the bang, the burst draft on loose bodies). In addition,
   **the people pull** (section 7) carries every unanchored person on the flow path toward the rear door. Anyone whose
   capsule centre crosses the rear door's plane during the burst is **ejected** (cause `Event`). The rear door's pawn wall
   is off for the burst only.
3. **After.** The steady draft (built) continues until the door is shut. Loose bags out of the rack and cups go out (lost
   overboard, existing bill). **People are only ejected during the 3 s burst**; the steady draft moves things, not people.
   A person still on the hold floor when the burst ends tumbles where they are (passengers: knocked down, -10 mood, 3 s;
   crew: a 1 s stumble) and the pawn wall closes the doorway again.

### The inner door save [Claude, 18 Dec 2026]

- **Sealed before the burst starts** (the 2 s wheel finished inside the 3 s warning): the burst and the draft reach **only
  the hold**. The cabin and the cockpit feel a thump and nothing more. People in the hold are pulled as usual.
- **Still turning when the burst starts:** the wheel is torn out of their hands ("The wheel spins out of your hands!"),
  the seal fails and the door stays open. So a crew member who starts turning in the last second does not make it.
- **During the burst:** the wheel cannot be turned (the draft holds the door).
- **After the burst, during the steady draft:** the wheel works but takes **4 s** (against the draft, like the rear door
  button's 2 s against the draft). Sealing it then stops the draft in the cabin at once; the hold keeps venting.
- The inner door is open by default in flight (layout call 7), so in most runs someone has to run for it. The cabin face
  of the wheel is the one that counts; a crew member in the hold can also seal it from the hold side (and seals
  themselves in with the open door, a bad idea).

### Who is anchored (never pulled)

- A **belted passenger**.
- A **seated pilot or copilot**.
- A crew member **holding a grab handle** (hold Use, continuous; section 7).
- A **suited crew member clipped on** at a D-ring (the tether holds them; they swing but stay).
- A crew member in the cockpit with the **cockpit door shut** (the cockpit is not on the flow path).

Everyone else on the flow path is pulled: standing or seated-unbelted passengers, stretching passengers, the Furious one
at the cockpit door, crew walking about, crew leading or carrying a passenger (the passenger slips out of the hand; the
carrier drops the carried one), a suited crew member who is not clipped on (they go out suited and are **Adrift**, F6c,
with suit puffs and the 60 s beacon, cause `Event`).

### Outside

- An ejected passenger or unsuited crew member gets a **bubble helmet and an orange float ring** at once, on every machine,
  from replicated state. They drift away from the rear door at about 30 cm/s, mostly aft (20 degrees of yaw, 10 of pitch, fanned by their side of the doorway; see "Build notes (physics-netcode)" in section 7) with
  a slow spin, against the starfield. Through the hold portholes and the open rear door they can be seen waving.
- **The pilot sees them on the hull camera monitor** (built for EVA): the monitor shows anyone outside, not only suited
  crew, with the aft camera when they are behind the ship **[Claude, 18 Dec 2026]**. The pilot panel line reads
  `2 outside (1 passenger)`.
- **The float timer:** the ring deflates over **45 s** (shown on the ring itself and in the HUD over the person). When it
  runs out the Gopher Recovery Tug honks and collects them 10 s later (F6c tug).
- **Floating unsuited crew** use the built `EVA_Float` mode with **3 puffs per 10 s** (the suit has 6). They can Grab the
  life ring and can puff back through the rear door themselves (that counts as rescued).
- **The tug pickup:** a passenger is set down in the hold by the rear door (the built set-down lanes), Furious, fare
  refunded, tow fee; a crew member respawns at CrewQuarters (cabin, by bulkhead B) after a 10 s wait, crew tow fee.
- **At Arrival T+0** anyone still outside without a tether is collected by the tug at once (same fees), so nobody floats
  outside when the depot appears (matches EVA "When the ship arrives").

### The cause tag

The outside state (F6c) tags each person outside with what put them there. F6c defines `Self` and `Event`. Stage 11 adds
**`Consequence`**: the pre-flight door pop (a door left unlatched at launch pops in Cruise, built) now also has the people
pull and the inner door rule. It has no 3 s warning (only the built pop timing), so a crew that skipped the latch pays for
it. Only `Event` can earn a rescue bonus. Stage 9 adds `Lever` and `Interlock`.

### The rescue: two ways

**1. The life ring on a rope** (the quick way, anyone can do it).
- **[Corrected by art-director, 18 Dec 2026]** The spot below is taken by the built AFT extinguisher. The station moves to bay 300 starboard: the board on the arc facet above the porthole, centre HF (300, +191, 208) = world (191, -700, 243), pitched 17 degrees; the reel at HF (232, +200, 95) = world (200, -632, 130). It is 3 m from the door plane, not 1.8 m. See `Docs/Art/Brief_Stage11_Blowout.md`.
- **Where [Claude, 18 Dec 2026]:** the **LIFE RING station** on the hold's starboard wall, about HF (180, +190, 110), world
  about (190, -580, 145): forward of the READY button and the AFT extinguisher, 1.8 m from the door plane. A hook with the
  ring, the rope reel below it, a stencil **IN CASE OF PASSENGER**.
- `ALifeRing` (2 kg, 70 cm) on a **15 m** rope from the reel (`UHoseTetherComponent`-style maximum-length tether, the hose
  rule, plus a cosmetic rope). Never lost overboard.
- Throw it (built throw) out of the open door. If it passes within 120 cm of a floating person they grab it (server).
- **Reel in:** anyone holds Use on the rope reel (continuous hold): the rope shortens at 150 cm/s and pulls the ring and
  the person back. When their centre crosses back inside the rear door's plane they are **rescued**: set down inside the
  hold, dazed 2 s.
- Reach: the ring reaches about 13 m past the door. A person drifting at 30 cm/s is in reach for about 40 s, which is
  enough for one miss and a second throw (the old spec's target).
- The thrower stands in the hold at the open door. The hold may be in vacuum (after the inner door save). Nobody
  suffocates (no health, `Docs/ShipLayout_Plan.md` section 5). The pawn wall keeps an unsuited thrower inside.

**2. The spacewalker** (the slow way, for someone out of the ring's reach or a crew member adrift).
- A suited crew member clipped on at a D-ring can go out of the **blown** door: the pawn wall lets a suited, clipped
  person through whenever the rear door is open in flight, not only when the CYCLE opened it **[Claude, 18 Dec 2026]**.
- Grab the floating person (Grab on a person outside, the F6c rescue rule), then self-reel or have someone crank. They
  are rescued when they cross the door plane.

### Shutting the door after [Claude, 18 Dec 2026]

- The **rear door button** shuts it (built: closing is always allowed in flight, 2 s against the draft). It needs someone
  in the hold.
- **New: CYCLE on either panel closes a blown door.** Today the CYCLE refuses with "The rear door is already open: shut it
  with the door button first". After this stage, CYCLE pressed while the rear door is open in flight (blown, popped or
  vented) runs the built cycle-in: close, latch, repressurise 5 s. Same refusals as the cycle-in (someone in the doorway,
  a clipped line out past the door). So a crew that sealed the inner door can fix everything from the cabin side.
- Shutting the door while someone is still floating outside is allowed (neither the button nor the CYCLE checks for
  it), but nobody can throw the ring through a shut door, so that person is left to the tug. Leaving the door open to
  finish a rescue has its own cost: luggage and cups keep leaving on the steady draft (the old spec's joke). The crew
  chooses.

### Money and mood (all existing numbers)

- **Spacewalk report** 150 per person who goes outside, any cause, once per person per mission; never for a stowaway.
- **Rescue bonus** (category Bonuses), only for `Event`, once per person per mission: passenger **125**, crew **50**.
  Self-rescue by puffing counts.
- **Tow fee** passenger **200** plus the fare refunded; crew **100**, respawn after 10 s.
- `Consequence`, `Self`, `Lever` and `Interlock` rescues pay no bonus; rescuing still saves the tow fee and the refund.
- **Mood:** ejected -30, rescued +15 back, witnesses -5 (every passenger aboard who was not ejected), towed = Furious.
- **Luggage overboard** at the declared value (350 / 400 / 450). Racked bags never go (the rack secures them, built).

### Co-op

- **1 player:** belt everyone and keep the sign on before In-flight Events; on the warning, run for the inner wheel or a
  handle. If someone goes out: throw the ring, then hold the reel yourself.
- **2 players:** the pilot is seated (anchored) and can't leave the seat in time; the other seals the inner door or grabs
  a handle. Rescue: one throws, one reels.
- **3-4 players:** one on the inner wheel, one on a handle in the hold to throw the ring, one keeps passengers back from
  the doorway after; a spacewalker for anyone out of reach.

### Server and client

- The event schedule, the checks, the warning, the burst state and every ejection: server.
- The people pull on **passengers**: server (passengers are server-driven).
- The people pull on **crew**: a **predicted movement modifier** on the owner and the server from the replicated burst
  state (burst start time on the server clock, inner door sealed flag), like the F5 leak drift. physics-netcode.
- The outside state, cause tag, float timer, tug, respawn: server, replicated on each person (F6c component).
- The ring tether and reel: server tether, cosmetic rope everywhere (the hose pattern).
- The SEAL WARNING lamps and the forced seat belt sign: every machine from replicated state.

### Code hooks

- `Passengers/InFlightEventComponent` (new, on the game state): the roll, the T+10 schedule, the checks, the warning and
  burst state (`FBlowoutNetState`: phase, start time, inner door sealed at burst start). Calls the built door pop for the
  door and the loose-body draft.
- The **people pull** (section 7) as one shared piece with an origin and a "reach the cabin" flag, so stage 9's lever
  and interlock reuse it.
- The F6c outside-state component: add `Consequence`, `Lever`, `Interlock` to the cause enum (add at the end, stored by
  value), the float ring timer for unsuited people, the passenger tug path.
- `AEvaAirlock`: CYCLE in on a blown door; the wheel refusals during the burst and the 4 s wheel against the draft;
  the pawn wall rule for suited and clipped people through a blown door (physics-netcode's `SyncDoorPawnWall`).
- `ALifeRing`, `ALifeRingReel` (new, `Passengers/` or `EVA/`; the reel is a continuous-hold Use like the EVA crank).
- Grab handles (section 7).
- Payout: spacewalk report, tow, refund and bonus lines; the results gag lines.

### Debug (server, not in Shipping)

`EventBlowout` (start the warning now, skipping the checks), `EventBlowoutRoll <on|off>` (force the run's roll),
`PaxEject <Id> [Event|Consequence|Lever|Interlock|Self]`, `CrewEject <player> [cause]`, `RingTimer <seconds>`,
`OutsideStatus`. HUD debug line: `Blowout: warning 1.8 s | inner door OPEN | outside: Vandersnoot (Event, ring 31 s)`.

### Build notes and calls (gameplay-coder) [Decided by Claude, 18 Dec 2026]

- **Where it lives:** `UInFlightEventComponent` on the game state (server: the roll at MissionStart, the T+10 check with
  2 s retries to T+25, the warning, the burst, the after; replicated `FBlowoutNetState`; every machine plays the cues from
  it). The people pull is physics-netcode's `UPeoplePullComponent`; this component calls `StartPull` and binds
  `OnPersonEjected`. Passengers carry a `UOutsideStateComponent` now (the same F6c state as the crew).
- **Passengers outside fly on the pull's drift, not the EVA float.** On the server "outside" for a passenger is
  `UPeoplePullComponent::IsPassengerOutside` (or the EVA float); clients read the replicated outside state. Back in
  through the rear door (the pull's return) = rescued. The tug calls `ReleaseOutsidePassenger` before the set-down.
- **The wheel:** locked both ways while any burst runs (the blowout's, the pop's, a lever's: "The draft holds the door");
  unsealing is refused while the rear door is open in flight; sealing against that draft takes `InnerSealAgainstDraftSeconds`
  (4 s), the time locked at the start of the hold. A hold still running at the burst is ended unfinished with "The wheel
  spins out of your hands!".
- **CYCLE on a popped or blown rear door in flight** (the cycle still Pressurised): inner door sealed = the built cycle in
  (the door shuts and latches, the hold repressurises over 5 s); inner door open = the door just shuts and latches (no
  step). Refused during the burst, with the doorway and line-out refusals of the cycle in. The prompt says "CYCLE: shut
  the open rear door".
- **The seat belt sign** is forced on through the warning and the burst only.
- **Witnesses:** -5 once per burst, to every aboard passenger not ejected (a debug eject batches them over 0.5 s).
- **SEAL WARNING lamps** blink 1 Hz, on-phase first, from the warning's server start, through the 3 s warning only (off
  for the burst), on every lamp (`ASealWarningLamp`, Door or Tile style) and the DOORS & AIR REAR DOOR lens (its off phase
  on `SM_Airlock_Lens_Red_OffInk`).
- **Sounds:** the event's pop (`SFX_BlowoutPop`, none until imported; the pre-flight pop keeps the door's bang), the rush
  bed 2D (0.3 and low-passed 800 Hz outside the hold when the inner door was sealed), `SFX_DraftWind` looped at the rear
  door through the After phase.
- **Results:** a towed passenger's fare is refunded (`bTowedFromSpace`), "Towed back by the tug. Furious."; one OUTSIDE gag
  line per trip outside; the rescue bonus is a Bonuses line from the run's outside records.
- **Spacewalk rewards ignore ejections (Docs/Economy.md item 73):** the `SpacewalksCompleted` unlock counter and the
  Human Cannonball gig are not built yet. Whoever builds them must count a spell only when
  `UOutsideStateComponent::CountsForSpacewalkRewards(Cause, bPlannedUnclip)` is true (cause Self, straight from clipped
  on outside, suited, crew): `FOutsideRunRecord::bPlannedUnclip` or `IsPlannedUnclipAdrift()` carry it.
- The burst can straddle the end of In-flight Events (25 + 3 + 3 = 31 s against 30 s): fine, the arrival tug rule
  collects anyone still out.
- **Hands on a grab handle** refuse taking a passenger's hand and picking one up ("let go first").
- **Rescued during the tug's 10 s wait (the coordinator's call, recorded 18 Dec 2026):** back inside before the pickup
  (the life ring, a spacewalker, puffing in) cancels the tug: no tow fee, no refund, not Furious; the normal rescue rules
  apply (the Event bonus if due, +15 mood). The honk has already played; the notice says "Gopher Recovery Tug #7 turns
  around, disappointed. No tow today." and the results' OUTSIDE line ends "The tug turned around, disappointed." Clipping
  back on outside during the wait does not cancel it (only back inside does).
- **Crew ejections float by their own predicted move** (the pull's `ComputeEjectDrift`, the same on both sides). The
  server does not force the float for a pull ejection; it keeps the cause pending and floats them with the same drift only
  if they have not floated 0.5 s plus their round trip later (logged as a safety net). A debug `CrewEject` floats them at
  once.
- **The phase end uses the component's own "In-flight Events is open" flag** (cleared at MissionStart), not `OldPhase`.
- **"Dazed 2 s" after a rescue** is a stand-still, not a knock-down (a knock-down would cost mood and a tumble for being
  saved). In flight a rescued passenger stands where they were set down until the crew leads them, as after any upset.
- **EXEMPLARY:** a passenger towed back from space, or fetched from the depot by the tug (stage 13, which missed it),
  blocks the stamp; a rescued one does not (Docs/Economy.md).
- **The tug is seen (the coordinator's call, built 18 Dec 2026):** `ARecoveryTugVisual` (`SM_RecoveryTug`, no collision,
  never replicated) is spawned by every machine from the replicated tug call, for crew and passengers alike. It sets off
  1 s after the honk from 60 m aft (8 m up, 15 m to the floater's side of the door), curves in nose-first to the floater
  and, over the last 0.6 s, sweeps 35 degrees round them and back with the `Net` socket on them. Half way through the
  sweep (0.3 s before the pickup) `SFX_TugScoop` plays at the floater and they hide on that machine (the whole person,
  bubble and ring included); they show again when the server's pickup puts them inside, and the tug turns and leaves aft
  and up. If they are rescued before the sweep, it turns away slowly with its nose drooping and dawdles off. No pickup
  seen 3 s after the arrival time: it leaves and shows them anyway. A late joiner sees it part way in. The honk is
  unchanged. An immediate pickup (arrival) has no tug flight.
- **Blowout skip reasons name the EVA first:** the T+10 check asks "anyone outside" and "an EVA under way (airlock
  cycling or cycled out)" before the rear door, so an EVA logs "someone is outside (Zib)" instead of "rear door open".
- **The HUD pill (art Review 3 item 4):** one label per person outside: the passenger's seat and belt tag hides while they
  are outside or the tug is coming. The pill reads the surname (passengers) or the player name, upper case, and the
  clock: "PLOOM 0:41" with the blinking red chip, "PLOOM TUG 0:10" with the orange chip. 22 px tall at 1080p up to 6 m,
  down to 16 px at 15 m and never smaller; text 70% of the pill; 100% opaque up to 8 m, 70% beyond (the red chip stays
  100%); anchored 30 cm above the top of the bubble; the farther of two overlapping pills moves up by its height plus
  2 px. The pill hides while the tug's net has them. The passenger's mood face, want bubble and mood text hide with the
  seat tag while they are outside (the pill is the one label) and come back once they are inside.
- **A MissionStart is a reset, never a rescue:** someone outside at MissionStart who is back inside within 2 s (the
  airlock sets crew down 0.3 s in; the pull's reset lets passengers go) goes plainly to Inside: no rescue, no bonus, no
  record, no mood, no tug. The world's records are cleared at the reset, so their one rescue bonus is still there for a
  real rescue in the new mission.

### Tests (2-player PIE, listen server + 1 client)

1. Host holding a grab handle in the cabin, client standing in the aisle, inner door open: `EventBlowout`. The client is
   carried down the hold and out. The host walks to the LIFE RING station, throws, reels in: rescued; crew bonus 50 and the
   report 150 on the results.
2. A passenger unbelted in the aisle goes out; rescue with the ring: passenger bonus 125, report 150.
3. **The inner door save:** client standing at the inner wheel when the warning starts seals it in 2 s. Two unbelted
   passengers in the cabin stay put; a third standing in the hold goes out.
4. Seal too late (start the wheel 0.5 s before the burst): torn out of the hands, the cabin is pulled.
5. Let one time out: tug honk, tow fee, refund, Furious.
6. `PaxEject P-01 Lever`, rescued: no bonus.
7. Skip the latch check so the door pops in Cruise with a passenger standing: tagged Consequence, rescue pays no bonus.
8. Shut the blown door from the cabin with CYCLE on the twin panel (inner door sealed first): door shuts, latches,
   repressurises.
9. A suited, clipped client goes out of the blown door and fetches a passenger beyond the ring's reach.
10. Blowout skipped: start an EVA before In-flight Events; the blowout never fires; the log says why.
11. Lag 200 ms: the pull, the ejection and the reel look the same on both screens; a client floating outside puffs
    without rubber-banding; the client's own pull has no corrections above the usual.

### Playtest checklist (reviewer-qa, 18 Dec 2026)

**Solo**
- Force the roll on (`EventBlowoutRoll on`), take a 4-passenger run, fly to In-flight Events. At T+10 s the hiss, PA and flashing lamps come on and the belt sign lights even if the switch is off.
- Belt everyone, sit at the controls: nobody moves, the belted passengers stay, the door pops, the bill shows no tow.
- Unbelt one passenger in the aisle and stand at a grab handle in the hold: they go out, you stay. Throw the ring, reel it in with Use held. Check the results: report 150, rescue bonus 125 (Bonuses), "hauled back in" line, no EXEMPLARY loss.
- Let the float ring run out (or `RingTimer 5`): tug honk, set down in the hold, tow fee 200, fare refunded, "Towed back by the tug. Furious." and no EXEMPLARY.
- Shut the blown door with the rear door button, then with CYCLE (inner door sealed, then open): the door shuts, latches, the hold refills in 5 s only with the inner door sealed.
- `EventBlowoutRoll off`: no event, no lamps, no belt sign change.

**Two players**
- Host on the inner wheel, client in the hold with no handle: the client is carried out and floats (bubble, ring, puff controls), the host seals the door in time (2 s wheel started inside the warning). Cabin passengers stay.
- Start the wheel half a second before the burst: torn out of the hands, the cabin is pulled too.
- Client holds a handle, host stands in the aisle: the host goes out, the client stays and throws the ring; the host grabs it, the client reels. Crew rescue pays 50 against the 150 report.
- Suited clipped client goes out of the blown door and fetches a floating passenger beyond the ring.
- Both players check the same ring step, the same drift direction and the same ejected passengers on both screens.

**With lag (100 ms / 2 % and 200 ms / 2 %)**
- Client pulled out of the door: the pull and the float entry look the same on both screens, with no snap-back at the moment of ejection (the server forces the float at the plane).
- Client grabs a handle within a quarter second of the burst: they may get tugged a little, but must not be ejected after holding on.
- Client hanging on the ring while it is reeled: no rubber band, the server and client agree they came back in.
- Client wheel hold of 4 s against the draft completes on both sides.

**Late join**
- Join during the warning: lamps blink, belt sign on, no PA or hiss replay if the warning was over. Join mid-burst and with a passenger floating: you see the float ring deflating, the helmet, and the person at the same place.
- Join with someone holding a handle or hanging on the ring: they show holding on.

**Try to break it**
- Unbelt a passenger on purpose, let the blowout take them, rescue them: the net must be a loss (125 against 150), never a gain. Do it for yourself: 50 against 150.
- Rescue the same passenger twice (second blowout with `EventBlowout`, or `PaxEject P-01 Event` twice): the bonus is paid once.
- `PaxEject P-01 Consequence`, `Lever`, `Interlock`, `Self` and rescue them: no bonus, the report still applies.
- Throw the ring so it sits outside and reel it empty, throw it at the ship wall, leave it in the ship at rest, jump out with it: it always ends back on its hook, never lost overboard.
- Shut the rear door while a passenger floats outside, then throw: the tug takes them. Shut it during the burst with the button.
- Disconnect the client who is floating, holding a handle, on the wheel mid-hold, or on the ring: nobody left stuck, no leftover anchor or wheel lock, the ring lets go.
- Restart the mission in the middle of the warning, burst and After: no leftover lamps, belt sign, drift, ignored door wall or fee; the next run rolls fresh (watch for the OldPhase item in the limits).
- Rescue a floater during the 10 s tug wait: note what you are billed.
- Make the door pop in Cruise with the latch skipped: Consequence tag, no bonus, same pull and the same wheel rules.
- Hold the wheel while someone else holds the other pair of hands and a burst starts.
- Press CYCLE during the burst and with someone in the doorway.
- Cargo run and mixed run: cargo never rolls; mixed rolls.

### Content

SEAL WARNING lamps (rear door frame, both CYCLE panels, DOORS & AIR lens), the bubble helmet and float ring, the LIFE RING
station (hook, ring, rope reel, stencil), grab handles, the tug silhouette and honk, seal hiss, blowout pop and wind,
"whump" of the ring catch, the reel ratchet. art-director reviews the tone: nobody is harmed, the float is comic, the PA
is cheery.

---

## 5. Stage 8: the ticket check and one stowaway

### Goal

A short in-flight job for the cabin crew: punch every ticket, and notice that there is one more person aboard than
there are tickets.

### When

- **Ticket Check** runs after Launch (existing phase order) and lasts **60 s** of flight on passenger runs, then moves on by
  itself (auto-advance) (old spec call). The check can carry on into Cruise; punching works in any flight phase.
- **Unverified passengers cost nothing.** Only a missed stowaway does.

### The props

- **The purser's hooks [Claude, 18 Dec 2026]:** a small hook board on the cabin face of bulkhead B, **starboard** of the
  cockpit door, about HF (1,795, +110, 120) (the FORE extinguisher is on the port side). It holds the **ticket punch**
  (0.3 kg), the **manifest clipboard** (0.5 kg) and, from stage 9, the **walk-up fare ticket book** (0.4 kg). Each is a
  grabbable prop with a hook home (put it back with Grab near its hook) and is reset at MissionStart. If they are lost
  overboard, the hook board gets a spare at the next MissionStart (no fee: cheap stationery).
- **Clipboard:** held, it shows a card in the lower half of the screen of whoever holds it: the four names, their seats
  and a tick for each verified passenger; at the bottom, **MANIFEST 4**.
  **Superseded [Claude, 18 Dec 2026]:** every crew member now has their own manifest clipboard on M
  (`Docs/UI_Plan.md`), which lists the names, seats, belts, moods and a punched hole for each verified passenger, with
  **MANIFEST 4** in its footer. The hook board keeps the punch and the ticket book; no clipboard prop or held card is
  built. The stowaway clue is unchanged (the M clipboard never lists a stowaway).
- **The souls counter [Claude, 18 Dec 2026]:** stage 13's repeater over the inner door reads, in flight,
  `SOULS ABOARD 5`: every passenger **and stowaway** inside the ship (not crew). It is the clue: the clipboard says 4. If
  stage 13 is not in yet, stage 8 places the plate itself.

### Checking

- Holding the punch, hold Use 1 s on a passenger (seated or standing, not led, carried or on the floor): they hold out
  their pass, it shows on the puncher's screen (name, seat, a little drawing, 2 s, does not block movement), the punch
  clicks, and the passenger is **verified** (a small tick by their mood face on every machine).
- Already verified: "Already punched".
- Should: the pass prop flutters out of their hand and can be lost overboard (no fee).

### The stowaway

- **Template:** `StowawayCount` 0 or 1. **"Depot Shuttle 002"** has 1. The stowaway is placed at MissionStart, already
  hidden (it never walks in through the gate).
- **Two hiding spots** (the server rolls 50/50):
  1. **The cabin toilet cubicle [Claude, 18 Dec 2026, placement]:** a 90 x 90 cm cubicle with a folding door and an
     OCCUPIED slider, at the reserved spot (`Docs/ShipLayout_Plan.md` section 1: cabin, port, bay 1,700). If seat row 3
     or the NavMesh to seat 3A needs that spot, it goes in the **forward port corner against bulkhead B** and the FORE
     extinguisher moves to bulkhead B's starboard side, below the purser's hooks. editor-operator measures and picks.
     Clue: the slider reads OCCUPIED and nobody is missing from a seat.
  2. **The luggage rack in the hold:** a suitcase **with legs**, standing in the rack with the checked bags. It is not on
     the bag manifest (the HUD debug line counts it as `1 unknown bag`). Clue for a sharp crew: it has a luggage tag that
     says "MINE".
- **The airlock clue [Claude, 18 Dec 2026]:** a stowaway in the hold is an **unsuited person in the hold**, so it blocks
  the EVA CYCLE out exactly like any person (built refusal: "UNSUITED PERSON IN THE HOLD: suit up ... or step out";
  `AEvaAirlock::GetCharactersInRoom` already counts every character). The refusal does not say who. "Why won't it cycle?" is the clue (`Docs/ShipLayout_Plan.md` section 5, "Could: a crate stowaway").
- **Found by:** Use on the toilet door (it rattles 1 s, then bursts open and the stowaway runs), or Grab on the fake
  suitcase (it stands up, sheds the case and runs). The punch is not needed to find it.

### When found it bolts

- It runs at **x0.9 crew walk speed** for **15 s**, then tires: it stands panting for **8 s**, when a Grab takes its hand.
  Not caught in those 8 s, it bolts again for another 10 s. Repeat.
- **Its lap [Claude, 18 Dec 2026]:** the cabin aisle and the hold, through the inner door, end to end. It runs away from
  the nearest crew member along the NavMesh, preferring the longer room.
- **Cornering:**
  - **Seal it in the hold:** with the stowaway in the hold, seal the inner door (2 s wheel). It is trapped in a 12 m room
    and two crew can corner it there; one crew alone can still catch it when it tires.
  - **Shut the cockpit door:** it never enters the cockpit while the door is shut. Should: with the door open it can run
    into the cockpit and hide under the console ("Who's flying this thing?"); the pilot gets a "[Ship] There's someone
    under the console" line and can take its hand from the seat (Grab, it is in reach).
  - Two crew coming from both ends of a room catch it (the "corner" job): when a crew member is within 150 cm and the way
    ahead is blocked by another, it gives up and stands.
- It can't go out of the rear door in flight (the pawn wall, and the door is shut anyway). It never touches the CYCLE,
  the lever or the wheel.
- It does not push, steal or break things in this stage. Should: it knocks a cup out of a crew member's hand as it passes.

### Caught (stage 8 alone)

Led to any free seat and buckled. No fare, no fine. It sits sulking with a mood face like a passenger, but its mood pays
nothing. Stage 9 adds the offer and the lever.

### Missed

At the docking clamp (Arrival end), a stowaway still hidden or loose is found by **depot security**: ledger line
`Stowaway found by depot security` (**400**, category Passengers). A caught stowaway seated in the cabin is not fined.

### Server and client

Server: the spawn, the spot roll, the hidden state, the reveal, the bolt AI, the catch, verified flags and the souls
count. Replicated: `FPassengerNetState` gains `bVerified` and `bStowaway` and `StowawayState` (Hidden, Bolting, Tired,
Caught, Seated); the manifest gains the souls count. The pass close-up is local to the puncher, from the server's
confirm.

### Code hooks (gameplay-coder)

- `PassengerCharacter`: stowaway flag, hidden pose in the cubicle or as a suitcase (a swap of the mesh: the suitcase with
  legs), the bolt and tired states.
- `Passengers/ToiletCubicle` (new, `IUseInteractable`: rattle and open), `Passengers/TicketPunch`, `ManifestClipboard`
  (grabbable props with a held HUD card), the souls counter on the repeater plate.
- Payout: the missed stowaway fine; stowaways listed apart from passengers on the results.
- `AEvaAirlock`: nothing new (a stowaway is a person; the room check already sees it). Check that the room check counts
  a hidden stowaway in the rack (it is a character in the hold).

### Debug

`StowawaySpawn [Toilet|Rack]`, `StowawayReveal`, `PaxVerify <Id|All>`, `TicketStatus`. HUD debug line:
`Tickets 3/4 verified | souls 5 | stowaway: Rack (hidden)`.

### Tests (2-player PIE)

1. "Depot Shuttle 002": one reads the clipboard (MANIFEST 4), the other sees SOULS ABOARD 5; punch all four.
2. Stowaway in the toilet: Use the door; it bolts down the aisle into the hold; seal the inner door behind it; corner
   it in the hold with two players; lead it to a seat and buckle it. No fine.
3. Stowaway in the rack: try an EVA CYCLE out: refused; find the suitcase with legs.
4. Leave it hidden: the security fine at the clamp.
5. Lag 200 ms: the bolt and the catch look the same on both screens.

### Content

Ticket punch, clipboard and the held card, boarding pass close-up, verified tick, the toilet cubicle (door, OCCUPIED
slider, rattle), the suitcase with legs, the stowaway (a 60s trench coat, sunglasses, hat low; art-director brief), its
bolt and panting animations, the punch click, the toilet door rattle, the souls counter plate.

### Build notes and calls (gameplay-coder) [Decided by Claude, 18 Dec 2026]

- **Where it lives:** `UTicketCheckComponent` on the game state (server: the spawn at MissionStart, the 50/50 spot roll,
  the reveal, the punches, the clamp fine, the debug commands; local: the pass card and the HUD debug line). The stowaway
  is an `APassengerCharacter` with `bStowaway`, kept in the passenger manifest's own `Stowaways` list: no manifest
  entry, no fare, never on the clipboard. The hands (Grab, lead, carry, seat, belt), the ship's jolts and the souls count
  include it; the moods, wants, shore leave and gate rules do not.
- **Count:** the template's `StowawayCount` (0 or 1), aboard only if the run's one `StowawayChance` roll passes
  (default 0.5, logged). With no template asset (today) a Passenger run plays as "Depot Shuttle 002" (1, chance 0.5);
  a Mixed run gets 0. The spot roll falls back to the other spot if one is missing in the level. `StowawaySpawn`
  ignores the chance. A stowaway towed back by the tug is never billed the tow fee.
- **Ticket Check** auto-advances after 60 s (was 1 s), so passenger runs fly about 59 s longer.
- **The punch** is an `ARepairTool` (`ATicketPunch`, kind TicketPunch, 0.3 kg, no lost fee) on `APursersHookBoard`
  (an `ARepairToolHome`, reset at MissionStart like the lockers). Holding it, Use on a passenger is the punch (it wins
  over Serve and Calm while held). Refusals: "Already punched.", "{name} has no ticket!" (a stowaway), "Tickets are
  punched in flight." (Launch to Arrival), "Let {name} get back up first." (on the floor). Led or carried passengers are
  not in the Use trace. The hold length on the client is the default tuning (1 s): the run tuning is server-only.
- **The pass card** shows on the puncher's machine when the replicated `bVerified` arrives with `VerifiedBy` = its
  player (a late joiner sees no old card). Its click plays 2D at 0.35 s; the other machines hear it at the punch's
  `Die` socket. The held-tool strip under it waits while it shows. Text stands in until the textures are imported.
  The 2-degree tilt turns the tiles and moves the text anchors; the glyphs themselves are not tilted.
- **The bolt AI:** NavMesh samples (14 in 15 m) inside the ship, at least 3 m away, never on the cockpit side of its
  door (open or shut: the console hide is a Should, not built), never across a sealed inner door. Scored by the nearest
  crew member's distance from the spot, minus a big penalty for a run past a crew member (within 1.2 m of the line),
  plus 3 m for a spot in the cabin (the longer room). Re-planned every 0.8 s. Speed 0.9 x the first crew pawn's
  MaxWalkSpeed (500 fallback). Cornered = a crew member within 1.5 m and another within 5 m on the far side: it gives
  up and is Tired (8 s). Knocked down by a jolt, let go or put down, it is Tired too; then it bolts again for 10 s.
- **Caught:** taking its hand (Tired only; a running one "slips out of your hands") or a pick-up makes it Caught; sat
  in any free seat it is Seated, mood 30 once ("Fine. I'll sit. But I'm not paying."). Its face shows from Caught on;
  no tick, ever.
- **The fine:** on the first phase change out of Arrival (the clamp), each stowaway still Hidden, Bolting or Tired is
  fined 400 (`MissedStowawayFine`, Passengers) and walked off by depot security (removed from play). A Caught one being
  led at the clamp is not fined (in hand counts as caught).
- **Hidden:** in the toilet it is out of the world (hidden, no collision) and the cubicle reads OCCUPIED; in the rack
  the body hides, `SM_Stowaway_Case` shows (`SM_Bag_Suitcase` until imported) and the capsule is 34 x 52, so the
  hold's CYCLE room check sees it and a Grab finds it. Both count in SOULS ABOARD.
- **Reveal beats (simplified):** the toilet rattles 1 s (`CubicleRattleSeconds`), bursts, the stowaway appears at the
  shell's `ExitPoint` and runs 0.3 s later. The rack case: `SM_Stowaway_Case_Open` appears standing (pitch -90) and
  tips back flat over 0.3 s about its back bottom edge (`OpenCaseOffset` on the spot places it); it runs 0.6 s later
  (no hop animation).
- **The punch's art** is `SM_Tool_TicketPunch_Body` with `SM_Tool_TicketPunch_Lever` on its `Lever` socket; the lever
  squeezes to pitch +12 and back (0.25 s) on every machine at each punch. The hook fallback is the `Home_Punch` pose
  (6, 10, 30.8), P 81 Y -90 R 180. The pass card textures carry a 4 px shadow margin (drawn 504 x 224 at -4, -4).
- **The pass prop (Should, built):** the passenger holds `SM_Pax_BoardingPass` out on `PassHand` (hand_r until the
  socket is added) while the punch is held, it swaps to `_Punched` when verified and goes away after the card's 2 s
  (replicated `bPassOut`).
- **The stowaway's look:** `MI_Pax_RockDust`, `SM_Pax_Hat_SnapBrim` on the passenger hat, posed low by its own
  `StowawayHatTransform` on the head bone (loc 10.74, 2.07, -0.48; rot P -4.07, Y 82.71, R -91.43; on the character,
  since the run tuning is server-only and every machine poses the hat), the coat skirt, coat top, collar and shades on `CoatSocket`, `CoatTopSocket`,
  `CollarSocket`, `ShadesSocket` (pelvis, spine_03, neck_01, head until the sockets exist).
- **SOULS ABOARD** comes from the manifest's replicated `SoulsAboard`: passengers inside the ship (not left behind,
  removed or outside) plus stowaways inside. The repeater shows on every passenger and mixed run and hides on cargo.
- **Results:** a STOWAWAYS section after the passenger manifest ("Caught and seated" / "Found by depot security" with
  the fine marked "(fees)"); the fine itself is the ledger line.
- **The outside state:** `SetStowaway(true)` at the spawn; a caught stowaway keeps it (stage 9 clears it on a sale).
- **Debug:** `StowawaySpawn [Toilet|Rack]`, `StowawayReveal`, `StowawayTire` (added), `PaxVerify <Id|All>` (punches as
  you, so your machine shows the card), `TicketStatus`; HUD line `Tickets 3/4 verified | souls 5 | stowaway: Rack (hidden)`,
  plus `| 1 unknown bag` while the rack stowaway is hidden (in flight too).
- **Physics:** nothing new for physics-netcode. The lead and the carry are the built ones; there is no struggle.
- **2P test fixes (18 Dec 2026):**
  - The cubicle's door leaves ignore pawns while the door is open (they block while shut); the shed open case never
    blocks pawns. Every machine sets it from the replicated state.
  - The bolt commits to a flee target for `StowawayFleeCommitSeconds` (3 s). It re-plans sooner only when the walk
    ends, the target is reached (80 cm) or a crew member is within `StowawayFleeBlockedAheadCm` (2 m) ahead toward it.
  - **Pinched** counts as cornered: two crew in its room (hold or cabin), both within `StowawayPinchRadiusCm`,
    on opposite sides of it. It gives up and pants. (Retest 2 tightened this; see below.)
  - **Led through the inner door** (every led passenger, not only the stowaway): with the leader across the
    hold/cabin doorway, it paths to a line-up point 80 cm from the door's centre on its own side, then steps straight
    through to the matching point on the far side, then follows again.
  - **The pant (every machine, cosmetic):** the tired stowaway leans 8 degrees forward from the feet and bobs 2 cm at
    2.4 breaths a second. The pant / scamper loop restarts when its wave ends, so a wave imported without Looping
    still keeps going. A warning is logged if `SFX_StowawayPant` did not load.
  - **Rack reveal:** it stands facing the spot's +X and first steps 110 cm straight along it (at most 1.5 s). Then it
    flees as normal.
  - **Pass card:** the name and the destination are drawn 4 px lower.
- **Retest 2 fixes (19 Dec 2026):**
  - **Led through the inner door:** the walk to the line-up point now stops only when the follower's centre is
    within 20 cm (not on capsule overlap). Phase 2, the straight step through, starts within 80 + 20 cm + a capsule
    radius of the door along its axis and 50 cm off it.
  - **"Stuck while led"** counts only while the follower is walking and the leader is more than the follow distance
    + 90 cm away. A follower standing because it arrived is not stuck.
  - **Pinch:** both crew within 3 m (`StowawayPinchRadiusCm`), on opposite sides, in its room, and at least one
    closing in at 50 cm/s or more (`StowawayPinchClosingSpeedCmS`, from the crew pawn's velocity on the server).
  - **Second wind:** for `StowawaySecondWindSeconds` (4 s) after a tired spell ends, cornering and the pinch can't
    tire it.
  - **The inner door:** it crosses at most once per `StowawayDoorCrossGapSeconds` (5 s); flee targets in the other
    room are skipped until then.
  - **Reversal:** a new flee run pointing back the way it came (cos < -0.3), with no crew within
    `StowawayDuckFlushRadiusCm` (3 m), makes it duck instead. It picks a NavMesh spot in its own room, scored by
    distance from the crew + 2 x distance off the aisle (the line through the inner door's centre along the
    airlock's X). It waits there until a crew member comes within 3 m, then plans a normal run. Its state stays
    Bolting (the scamper loop plays) and the bolt timer keeps running.
  - **Stall guard:** under 30 cm of headway in 1 s while it means to move, it logs `[Stowaway] ... stalled at`,
    steps 120 cm straight away from the nearest crew member (shortened to the first pawn on the line), and plans
    again 0.6 s later. Flee and duck searches start from the NavMesh point under it, so standing just off the mesh
    between seat rows no longer fails every plan. A failing plan logs `no flee target` once.
  - **Rack step-out:** shortened to clear the first pawn on its line, skipped under 30 cm, and cut off after 0.4 s
    with under 30 cm of headway.
  - **Bags:** while it bolts, its capsule's moves ignore every luggage actor (crate type `bIsLuggage`) within 2 m.
    It walks through and its kinematic body shoves the bag. Cleared when it tires.
  - **`TicketStatus`** prints a found stowaway's state, its seat if it has one, and where it was found.
- **Retest 3 fixes (19 Dec 2026):**
  - **Stalls:** stalled off the aisle (25 cm or more from it), it steps straight toward the nearest NavMesh point on
    the aisle line. If a second stall in a row comes within 30 cm of the last one, it paths there instead and plans
    again 1.5 s later. In the aisle it still steps away from the nearest crew member.
  - **Window-side seat gaps** (in the cabin, within 130 cm of a seat and more than 100 cm off the aisle) are never
    flee or duck targets.
  - **Duck spots:** at least 80 cm off the aisle where it stops (the walk ends within 10 cm of the spot, so the spot
    itself is at least 90 cm off). Never within 1.5 m of the inner door's centre, the cockpit door or a toilet cubicle
    (the cubicle or its exit point). The best 6 candidates get a NavMesh path check; a partial path, or one that
    ends more than 10 cm short, is rejected.
  - **Rack step-out:** the clear length now also checks every pawn's capsule by geometry, as well as the sweep, and
    the clear length is logged.
  - **Call (Claude):** a just-found stowaway (rack or toilet) gets the 4 s second wind from the moment it runs. A
    crew member standing beside the rack or the toilet door can't tire it on its first step; it has to be caught
    on the run. If the step out of the rack is blocked, it skips the step and paths round instead (the other way is
    into the rack).
- **Review fixes (19 Dec 2026):**
  - **Caught once is caught:** seating sets the replicated `bStowawayCaught` and makes that seat its `AssignedSeat`.
    From then on it is never loose (`TicketIsStowawayLoose`) and never fined. Thrown, let go or put down, it says
    "Watch the driving! I'm going back to my seat." and walks there (state Caught). If the seat is taken, it takes
    any free seat; with none free it stands.
  - **A hidden stowaway** (toilet or rack) is skipped by the blowout pull and counts as anchored, so it is never
    pulled or ejected.
  - **Fined stowaway:** after `RemoveFromPlay` it is parked 200 m below where it was (already hidden, no collision),
    so the hold's room check no longer counts it.
  - **The open case:** the shed's server time replicates with it. A client more than 0.5 s late sees the case
    lying flat, with no tip and no sound.
  - The stall streak and the bag ignores are reset at every new run. The bag ignores are also cleared on caught
    (led, carried, seated) and on removal.
- **Retest 4 fixes (19 Dec 2026):**
  - **Trapped in a seat row:** in a seat gap (in the cabin, by a seat, more than 70 cm off the aisle) with a crew
    member in the aisle (within 80 cm of its line) within 1.5 m of the gap's mouth, it goes tired, as if cornered.
    Logged as "is trapped in a seat row". The second wind still blocks it.
  - **Unstick ladder:** each stall at the same spot tries the next way out, and never re-issues a goal tried from
    that spot. The order is: a straight step toward the aisle (first stall only); a path to the aisle beside it;
    the aisle 1 m fore, then aft; another flee target; a step clear of the crew. Steps under 10 cm are skipped, and
    "no way out left; it waits" is logged when nothing is left.
  - **Flee targets:** random NavMesh samples plus points down the aisle every 1.5 m. Never in the seat rows more
    than 70 cm off the aisle. "No flee target" now logs why: counts too close, outside the ship, cockpit side, other
    room, and in the seat rows.
  - **Second wind holds:** a bolting stowaway is never knocked down by cargo (it shoves through the bags). Knocked
    over mid-run by anything else (a jolt), it gets up and keeps running until its own bolt timer ends. Only that
    timer tires it inside the second wind. A Grab during a bolt still slips.
- **Round 5 fixes (19 Dec 2026):**
  - **Each rung once per stuck spot:** the flee target and the step clear of the crew are each tried once per
    stuck spot, like the aisle goals.
  - **Ladder used up:** with a crew member within 1.5 m, it is cornered and goes tired (not inside the second
    wind). Otherwise it logs "no way out left; it waits" and stands. When a crew member moves 1 m from where they
    were, the ladder starts again. A crew member coming within 1.5 m while it waits corners it.
  - **Runs past a crew member:** with a crew member within 2 m (`StowawayFleeBlockedAheadCm`), the best 6 flee
    targets get a NavMesh path check. A path whose first 4 m passes within 90 cm of that crew member is rejected
    (logged as "past a crew member" in "no flee target"). The old straight-line penalty skipped crew under 75 cm
    away, so a run straight past the client beside it scored as clear.
  - Duck spots keep 1.75 m from the doors.
- **Round 6 fixes (19 Dec 2026):**
  - **One stuck spot:** every stall within 1 m of another stall in the last 4 s counts as the same spot, so the
    unstick ladder runs out when it shuffles along a wall. With a crew member within 1.5 m it is then cornered.
    The corner rule never saw a wall: both crew in front of it are neither "ahead on the far side" nor "on
    opposite sides".
  - **Boxed in** (the call): two reversals within 4 s, or every flee candidate rejected for running past a crew
    member (or none far enough), make it duck if a duck spot passes. Otherwise it cowers: it stands facing the
    nearest crew member and logs "is boxed in (why); it cowers". While cowering, a crew member within 1.5 m
    corners it after the second wind, and a crew member moving 1 m lets it try again.
  - **Duck spots:** the NavMesh path there must not pass within 90 cm of any crew member.
- **Round 7 (19 Dec 2026), "It slips past at the reveal":**
  - At a toilet or rack reveal the server sets the replicated `bSlipPastCrew` until the reveal's second wind ends
    (4 s after the run starts). Every machine then makes the stowaway's capsule and each crew pawn's capsule
    ignore each other (`UpdateSlipPastCollision`, the same way as the leader ignore), so it runs through a crew
    member and a client's predicted walk never snags on it.
  - When the second wind ends (or it stops running), the server clears the flag only once its capsule overlaps
    no crew capsule. Led, carried or removed clears it at once.
  - While slipping: flee routes may pass crew (no path-past-crew check, no past-crew score penalty), no
    "crew ahead" re-plan, never boxed in, no reversal duck or cower, no waiting when the unstick ladder runs out
    (it starts again), and the step-out and step-clear ignore crew in their way.
  - One bark, "Pardon me! Coming through!", on the first crew member within 1 m, no sooner than 1 s after the
    reveal, so the reveal line is read first. Log: "slips past a crew member" and "stops slipping past the crew".
  - The tired spell's second wind (the rebolt) never slips past.
- **Round 8 fixes (19 Dec 2026):**
  - **Client shoved at the rack step-out:** the server now applies the slip-past ignore inside StowawayReveal,
    before the teleport out and the step-out. Every machine checks both sides of the ignore every tick while the
    flag is set, puts back one that other code removed, and logs it ("the ignore with X was gone"). Each machine
    logs "slip-past: ignoring X both ways (server/client)" when it applies the ignore.
  - **Never a base:** the passenger capsule has CanCharacterStepUpOn = No, and the movement component never treats
    a non-player pawn as walkable floor, so nobody stands or rides up on a passenger.
  - The server's passenger-contact trust check skips pawns the client's capsule ignores, so a client overlapping
    the stowaway on purpose is not refused.
  - **Reversals:** a reversal counts toward boxed in only with a crew member within 5 m. Farther away it ducks
    (if a spot passes) or runs for the new target.

### Playtest checklist (stage 8, reviewer-qa, 19 Dec 2026)

Solo (run with `StowawaySpawn Toilet` and `StowawaySpawn Rack` as well as the natural roll; the roll is only 50%):
- Take the punch off the hook, punch all four passengers in flight; try punching on the ground in Boarding ("Tickets are punched in flight").
- Punch the same passenger twice ("Already punched"). Punch a led or fallen passenger (refused).
- Read the clipboard (MANIFEST 4) against the plate (SOULS ABOARD 5). Try an EVA CYCLE with the stowaway in the rack: refused, and the debug line says `1 unknown bag`.
- Open the toilet door when it reads OCCUPIED: 1 s rattle, burst, run. Open it when it reads VACANT: just a door.
- Grab the suitcase with legs: it stands up and runs. Chase it alone: it should tire after 15 s; take its hand while it pants; lead it through the inner door to a seat; belt it. No fine at the clamp.
- Let it go and run out the clock: 400 at the clamp, results show "Found by depot security".

Two players:
- One at each end of the room walking in on it: it should give up (pinch). Two standing guard at the two doors should not catch it.
- Seal the inner door with it in the hold, then corner it. Shut the cockpit door: it never goes in.
- Both hold Use on the toilet door at once, or one punches while the other grabs the stowaway: nothing doubles.
- Watch the chase from the client: the bolt, pant, the case tipping and the door burst look the same on both screens; the pass card shows only for the puncher.
- Lead it while the other player walks past: it follows through the inner door without snagging.

With lag (100 ms / 2% and 200 ms / 2%):
- Grab it from the client while it pants (should work or say "slips out of your hands", never a ghost grab). Punch from the client.
- The rattle and the burst should start together on both machines. Join a client late (after the reveal): the toilet reads VACANT and open, the open case lies flat, the stowaway is visible and the tick marks are right.

Try to break it:
- Throw bags at the stowaway while it runs; throw the punch overboard (a spare hangs at the next MissionStart).
- Leave a seated stowaway unbelted through the docking clunk: is it fined at the clamp? (open issue)
- Lead it across the clamp, then let go: it should not be fined twice, and it should not wander out of the rear door.
- `EventBlowout` with the stowaway hidden in the rack: it should stay hidden and not be announced.
- `MissionStart` while it is hiding, mid-rattle, mid-chase and while being led: the next run starts clean, no leftover stowaway, the cubicle reads VACANT, the case is gone.
- Disconnect the player who is leading it, or who is carrying it: it should be let go or put down.
- Jump past Arrival with `MissionJump` with it still loose: one fine only.
- Play a cargo run and a mixed run straight after: no stowaway, no SOULS ABOARD plate on cargo.

---

## 6. Stage 9: the ticket offer and Express Disembarkation

### Goal

What to do with a caught stowaway: sell them a ticket, or use Gopher Spacelines' patented Express Disembarkation. On the
new ship the airlock is the whole hold, so the lever is a big, expensive hammer: it vents everything loose in the hold.

### The offer

- Hold the **walk-up fare ticket book** (from the purser's hooks) and hold Use 1 s on a caught stowaway (seated, standing
  or led). A 3 s "thinking" beat (pats pockets), then the server's hidden roll (**80% buys**; the odds are never shown,
  Jake's call).
- **Buys:** a pay line on the statement, `Walk-up fare: stowaway` (**500** x `ContractPayMultiplier`); they are seated and
  buckled like a passenger and become an ordinary passenger with a mood from then on, **starting at 60** (Fine, the bottom
  of it) **[Claude, 18 Dec 2026]**, so the band multiplier applies to the walk-up fare. A buyer is never jettison-safe:
  jettisoning them now is a wrongful jettison (they paid).
- **Refuses:** folds arms ("I'll take my chances."). **One offer per stowaway**: the roll is final, the book refuses a
  second try ("They already said no.").

### Express Disembarkation: the lever

- **Where:** on the cabin face of bulkhead A, **starboard of the inner door**, the reserved spot (`Docs/ShipLayout_Plan.md`
  sections 1 and 8), beside the CYCLE twin. A chrome lever under a **flip-up red guard**, an **air gauge** dial beside it,
  an **INTERLOCK** lamp (green = inner door sealed, red = open) and the cheery sign: **EXPRESS DISEMBARKATION. Gopher
  Spacelines thanks you for flying with us.**
- **Pull:** hold Use **2 s** (the guard flips up at the start of the hold, a two-tone alarm plays during it; release to
  cancel).
- **Refused:**
  - The nav mode is not Flight ("Docked: please use the door like a normal airline." / "Not during launch.").
  - The air gauge is not full (it refills over **60 s** after every lever cycle): "The air tank is still refilling."
  - The rear door is already open or the hold is cycling or vented: "The hold is already open to space."
- **Everything else is allowed.** The lever has no other safety checks. That is the joke and the risk.

### A lever cycle with the inner door sealed (Express Disembarkation)

1. **No pump-down.** The rear door unlatches and slides open at once with a **burst** (the built door pop's bang and
   burst draft, plus the people pull limited to the hold).
2. **Everyone unanchored in the hold goes out**, cause `Lever`: the stowaway, any passenger left in the hold, **any crew
   member in the hold** who is not holding a handle or clipped on. Suited and clipped crew stay. Unsuited people get the
   bubble helmet and ring (stage 11 outside system: float timer, tug).
3. **Everything loose in the hold goes out**: unstrapped crates and bags off the rack, the cart if unclamped, tools off
   their hooks (billed by the existing lost overboard lines). Strapped crates and racked bags stay (built rules).
4. **After:** the airlock is left **exactly as after a CYCLE out**: hold vented, rear door open. Cycle in from either
   panel as usual. **If nobody is clipped out past the door, the hold cycles itself in after 30 s** (the door shuts,
   latches, repressurises) **[Claude, 18 Dec 2026]**, so a crew that forgets isn't flying with the door open.
5. The air gauge empties and refills over 60 s; the **recharge fee** for this cycle goes on the bill.

**How to get a stowaway into the hold [Claude, 18 Dec 2026]:** lead them by the hand (or carry them) into the hold and let
go. A refuser let go in the hold stands sulking for **5 s**, arms folded, then walks back to the cabin. That is the
window: the leader walks out through the inner door and someone seals it (2 s). Seal it with the leader still inside,
and the leader goes out too.

### A lever cycle with the inner door open (the faulty interlock)

- The INTERLOCK lamp is red and the alarm during the 2 s hold is the urgent one ("INTERLOCK OPEN"). The lever still
  fires (it is faulty).
- It fires **the stage 11 burst with the inner door open**: the whole ship's unanchored people are pulled down the
  hold and out of the rear door, cause **`Interlock`** (never a bonus). The cockpit is safe if its door is shut.
- After the burst it behaves as a blowout: the steady draft until the door is shut (rear door button, or CYCLE on either
  panel, the stage 11 change), the life ring and the spacewalker rescues both work.
- It counts as a lever cycle (recharge fee, gauge).

### Rescuing a lever victim

- After an Express Disembarkation the hold is vented and the inner door can't be unsealed without air (built), so only a
  **suited** crew member can go after them: a suited, clipped one in the hold at the pull stays and can throw the ring or
  go out on the tether; or cycle in from the cabin twin (5 s), enter, seal, clip on, cycle out (5 s) and go.
- After an interlock cycle anyone can throw the ring, as after a blowout.
- **Rescuing a lever or interlock victim never pays a bonus.** It saves the tow fee and, for a paying passenger, cuts the
  wrongful jettison penalty from 500 to 150 (the refund stands).

### The no-farming rules (Jake's call; all existing numbers, `Docs/Economy.md` "Rules the numbers keep")

1. Lever and interlock victims never earn a rescue bonus.
2. **Stowaway bounty** once per stowaway id per mission: **200** if they refused the offer, **50** if jettisoned with no
   offer made (one or the other, never both). Reeling them back in and jettisoning them again pays nothing more.
3. A **paying passenger** (including a stowaway who bought a ticket) jettisoned by the lever or the interlock: fare
   refunded plus the **wrongful jettison penalty 500**; **150** if rescued. The spacewalk report applies.
4. **Recharge fee** per lever cycle in the mission: **100, 250, 500, 1,000**, then 1,000 for every later cycle. The 60 s
   refill stops spamming.
5. **Witness mood:** every passenger aboard and not in the hold loses **15** for each lever cycle that puts at least one
   person outside, stacking **[Claude, 18 Dec 2026: per cycle, not per person; matches the sim's reading]**. They hear
   the *fwoomp* and see it through the inner door's porthole.
6. **Crew jettisoned:** no bonus ever, the spacewalk report, a crew tow fee if not rescued.
7. Stowaways get no spacewalk report, no tow fee and no rescue bonus (they were never on the manifest).

The sim already checks these with the lever, the reel-in loop and the interlock (`passenger_sim.py` P1-P1e): the only
chain above zero is the sanctioned one (a refuser, jettisoned once, +100), less than the 500 walk-up fare. The new ship
only adds costs to a lever cycle (loose cargo in the hold goes too), so the rules hold.

### Results

Lines for walk-up fares, bounties, recharge fees, tows, refunds, penalties and the reports, with the gag fates
("Picked up by Gopher Recovery Tug #7. Invoiced for the tow.", "Disembarked early. Very early.").

### Tone

Nobody is ever harmed on screen (MissionFlow section 4a). The jettisoned float off waving in their bubble helmet and
float ring, and the tug always collects them. art-director reviews the lever animation, the sign, the sounds and the PA
lines before it ships.

### Server and client

Server: the roll (never sent to clients before it lands), the lever hold, the refusals, the burst, the cause tags, the
bounty and penalty bookkeeping, the auto cycle-in. Replicated: the stowaway's offer state (None, Thinking, Bought,
Refused), the lever's gauge (refill end time on the server clock), the INTERLOCK lamp from the airlock's inner door
state, the burst state (stage 11's struct with a `Lever` or `Interlock` source).

### Code hooks

- `EVA/ExpressDisembarkationLever` (new, `IUseInteractable`, 2 s hold), talking to `AEvaAirlock`:
  `ServerLeverCycle(APlayerController*)`: checks, then either the hold-only burst (inner door sealed) or the stage 11
  burst (open), then sets the airlock to HatchOpen and arms the 30 s auto cycle-in.
- `Passengers/WalkUpTicketBook` (grabbable, Use on a stowaway), the hidden roll on the passenger manifest component.
- Payout: walk-up fare pay line, bounty bonus lines, recharge fees and penalties (category Airlock and recovery /
  Passengers as in `Data/Milestone4_Passengers.csv`).

### Debug

`OfferRoll <Buy|Refuse>` (forces the next roll), `AirlockLever` (pull now, skipping the hold and the gauge),
`AirlockRefill`, `AirlockStatus` (gauge, cycles this mission, next fee). HUD debug line:
`Lever: gauge 41/60 s | cycles 1 (next 250) | interlock OPEN`.

### Build notes and calls (gameplay-coder) [Decided by Claude, 19 Dec 2026]

**Where the code is**
- `Passengers/WalkUpTicketBook` (new): a repair tool of kind `TicketBook` (0.4 kg, lost value 0) on hook B of the
  purser's board (`Home_TicketBook`). Without the art, the placeholder book hangs at board local (2.6, -10, 35).
- `EVA/ExpressDisembarkationLever` (new): an `APreflightControlBase` with the guard, the lever, the gauge needle, the
  INTERLOCK tile and placeholder words. The look is in the art brief's panel frame (+X out of the wall, +Z up).
- `AEvaAirlock`: `GetLeverRefusal`, `ServerLeverCycle`, `ServerLeverRefill`, the replicated `FEvaLeverNetState`
  (refill times, cycles, last fee, auto cycle-in time, lever down) and the HUD and debug lines.
- `UInFlightEventComponent`:
  - `EBlowoutSource` gains `Lever` and `Interlock`, started by `ServerStartLeverBurst`;
  - the people pull gets the matching `ETTMPullSource`;
  - the rear door pops for every source except the pre-flight pop.
- `UPassengerManifestComponent`: `ServerStartTicketOffer` (the thinking timer, then the roll), `ServerNoteJettisoned`
  (bounty or refund plus a pending penalty) and `ServerSettleJettison` (bills the penalty when they are back).

**Calls**
1. **Placement:** the panel goes above the CYCLE twin, per `Docs/Art/Brief_Stage9_Lever.md` section 2: world (110, -1625,
   273), yaw -90, or bulkhead A's `ExpressLever` socket. The spot "beside the CYCLE twin" in this section went to the
   docking station on 18 Dec.
2. **Refusal order:** nav mode first, then "the hold is already open to space" (door open, cycling, hatch open, vented, a
   burst running), then the blowout warning ("The rear door alarm is already sounding. Hang on to something."), then the
   gauge. The warning check is new: the blowout's burst is coming anyway.
3. **Sealed cycle:**
   - the door pops (the built pop: bang, jolt, burst draft), then the airlock goes to HatchOpen, the hold is vented, and
     the door is not slid open again;
   - the stage 11 steady draft wind does not loop afterwards (the hold is as after a CYCLE out);
   - the auto cycle-in is due 30 s later; while a CYCLE refusal holds (a line out past the door, someone in the
     doorway), it tries again every 2 s;
   - any CYCLE in cancels it. CYCLE in is refused while the burst still blows ("The draft holds the door").
4. **Interlock cycle:** the airlock stays Pressurised with the rear door open, as after a blowout: there is no auto
   cycle-in, and CYCLE or the door button shuts it.
5. **The lever's down state** (`bLeverDown`) lasts until the hold is back at pressure with the rear door shut; then the
   lever returns. A lever cycle never uses up the run's scheduled blowout: its checks wait for the door to be shut.
6. **Witnesses:** in a lever or interlock round, -15 (`MoodWitnessJettison`) replaces the blowout's -5 for each
   passenger aboard and not inside the hold, once per cycle that put someone out.
7. **Bounty:** set when the stowaway goes out, once per stowaway: 200 after a refusal, 50 with no offer or one still
   being thought over, 0 after a buy (it is a passenger then). It is listed under Bonuses.
8. **Wrongful jettison:**
   - the fare is refunded when they go out, and the penalty is billed when they are back (150 rescued, 500 towed);
   - each jettison bills one penalty;
   - category Passengers, "Wrongful jettison: P-02 Mrs. Ploom (rescued, fare refunded)".
9. **Buy:**
   - the stowaway pawn moves off the stowaway list onto the passenger list (a new entry, `bWalkUp`). Its stowaway entry
     stays as `Bought` and is skipped for souls and on the results;
   - its ticket is verified by the seller, and it shows the punched pass after the cash wad;
   - mood 60, and it is no longer a stowaway (spacewalk report and tow fee apply);
   - seated: buckled at once. Standing: it walks to its seat (else the nearest free one) and buckles when it sits. Led:
     it buckles when it is sat down;
   - it is never fined at the clamp.
10. **Offer:**
    - allowed on a stowaway that is caught: seated once, led, carried, seated now, or state Caught or Seated;
    - starting the offer marks it caught (it never bolts again);
    - in flight only (Launch to Arrival);
    - if it is outside or removed when the 3 s end, the offer lapses (None, no answer).
11. **Sulk:** a refuser let go inside the hold sulks 5 s (`Sulk` goal, replicated `bSulking`), then walks to its seat. It
    sulks again only after it is taken by the hand or picked up again.
12. **Beats:** all procedural, every machine, from the replicated offer state:
    - Thinking: the 1-2-3 dot bubble, the four pats and `SFX_PocketPat`;
    - Bought: the hat lift, `SM_Stowaway_CashWad` on PassHand to 2.0 s, then the punched pass to 3.5 s, `SFX_WalkUpFare`;
    - Refused: a 35 degree turn and a 5 degree lean back for 3 s;
    - Sulk: the turn plus a 1 degree sway;
    - no arms-folded pose yet (a Should).
13. **Hats on the bubble:** while the bubble is on, every passenger's hat moves to the bubble's `HatTop` socket (the
    stowaway's rolled 8 degrees). Nothing moves until the bubble mesh has the socket.
14. **Sounds** (soft, with fallbacks):
    - `SFX_ExpressAlarm` / `SFX_InterlockAlarm` (fall back to `SFX_AirlockBuzz`), stopped on release;
    - `SFX_GuardFlip` (falls back to `SFX_ButtonPress`; 0.85 pitch on the drop);
    - `SFX_ClampClunk` at the fire, `SFX_FullDing` when the tank is full;
    - `SFX_ExpressFwoomp` (falls back to `SFX_HoldDoorBang`) at the door, plus muffled 2D in the sealed cabin;
    - `SFX_ExpressJingle` (falls back to `SFX_PAChime`) 0.6 s later carries Gibby's line, "Gopher Spacelines thanks you
      for flying with us!".
15. **Results:** "Disembarked early. Very early." only follows the line that says they are safe: "Vandersnoot took the
    Express Disembarkation: picked up by Gopher Recovery Tug #7, unharmed. Disembarked early. Very early. Fare refunded."
    A towed stowaway's line ends "Declined our fare. Accepted our tug."
16. **The bought wad and pass are held up** [Decided by Claude, 19 Dec 2026, from the 2P editor round]. In the seat the
    right hand rests inside the armrest, so a prop on `PassHand` cannot be seen from the aisle or the front. During the
    buy beats (the wad from 0.8 to 2.0 s, then the punched pass to 3.5 s) each one is placed 30 cm in front of the chest
    bone (`spine_05`, else `spine_03`) and 10 cm toward the seat's stand side. It turns 35 degrees from facing front
    toward that side, so a face reads from the front and from the aisle. After the beat the pass goes back to the hand at
    identity, as any punched pass. This runs on every machine from the replicated offer state, the same clock as the
    other beats. It places the prop only: the hand doesn't move (no AnimBP), so the prop floats at chest height.
17. **Stowaway ids:** each stowaway gets the next id from the run's stowaway manifest (S-01, S-02, ...). A buyer keeps
    its line, so a later `StowawaySpawn` never reuses S-01.
18. **The Express gauge needle** runs -135 (empty) to +135 (full) about the `GaugeNeedle` socket's face normal. That is
    the opposite way to the dock dials, because the socket frame is turned.

**Known limits**
- A paying passenger still outside when the mission ends (no tug pickup, no rescue) is never billed the penalty. The
  refund stands.
- The offer's "faces the offerer" turn is not built: offerer is not replicated.
- A stowaway with no offer, bolting when it goes out and towed back uncaught, can still be fined at the clamp (stage 8's
  rule).

### Tests (2-player PIE)

1. Force a buy: walk-up fare on the results, the new passenger has a mood face.
2. Force a refusal; lead the refuser into the hold, step out, the client seals the inner door within the 5 s sulk; pull
   the lever: they go out, bounty 200, recharge 100. The cycle-in happens by itself 30 s later.
3. Leave a loose crate and a bag off the rack in the hold on a mixed run; pull the lever: both lost overboard and billed;
   a strapped crate stays.
4. Jettison a paying passenger, rescue them with a suited spacewalker: penalty 150, refund, report, no bonus.
5. Pull the lever with the inner door open (interlock): the cabin is pulled; the host on a handle stays.
6. Jettison and reel in the same stowaway three times: the results show a net loss against seating them.
7. Refusals: docked, gauge refilling, door already open.

### Content

The lever with its guard, the air gauge, the INTERLOCK lamp, the EXPRESS DISEMBARKATION sign, the ticket book, the
"thinking" and pay / refuse animations, the Express Disembarkation jingle and *fwoomp*, Gibby's "Thank you for flying
with us!".


### Playtest checklist (stage 9, reviewer-qa, 19 Dec 2026)

Solo (a passenger run with a stowaway; `StowawaySpawn` if the roll misses):
- Catch the stowaway, take the walk-up ticket book from the hook board, hold Use on it for 1 s: it pats its pockets for 3 s with dots in the bubble, then buys (hat, wad, punched pass, "One ticket, please") or refuses (turns away). Use `OfferRoll Buy` and `OfferRoll Refuse` to see both. Check the buyer buckles itself, shows on SOULS ABOARD and the clipboard, and the results show "Walk-up fare" near 425 at Content.
- Offer to one still hidden or running, one already asked, in Launch, and outside the ship: each is refused with a message.
- Refuser let go in the hold: sulks 5 s, seal the inner door, pull the lever (2 s hold). Bounty 200 and recharge fee 100 on the results. Pull again later in the run: fee 250, no second bounty.
- Lever while docked, in launch, with the rear door open, during the blowout warning, and within 60 s of the last pull: each refused with a buzz and a line, the 2 s hold does not start.
- Wait 30 s after a sealed pull: the hold cycles itself in and the lever goes back up. Stand clipped out past the door: it waits and retries.
- A paying passenger in the hold when the lever goes: fare refunded, penalty 150 if you rescue, 500 if you tow, nothing extra for a rescue bonus. Check the loose cargo billing.

Two players:
- One offers, the other watches from across the cabin: the pocket pats, dots, hat and wad show on both screens at the same time; the lever's needle, lamp and fwoomp match on the client.
- The client pulls the lever while the host holds the stowaway or stands in the hold. Both see the burst, the client gets the buzz when refused.
- Lever with the inner door open (red lamp): the whole ship vents, passengers in the cabin go out, witness mood -15 shows on the rest.
- Join late (after a pull): the gauge, lamp and cycle count are right; check Gibby's jingle does not play on join.

With lag (200 ms, 2 percent loss):
- The 2 s hold with a client far from the host: no double pull, no free pull on a refused lever. The bounty and the fee appear once.
- Offer beats on a client when the buy lands: the passenger is not left in a half-turned pose, the pass is not stuck in the hand.

Try to break it:
- Offer a ticket and yank the stowaway out of the hold and pull the lever inside the 3 s think: no answer, bounty 50 not 200.
- Throw the stowaway out of the rear door repeatedly: one bounty only, and each lever cycle still costs a fee.
- Pull the lever at the moment the scheduled blowout is due (about 20 s into In-flight Events): does the blowout still come? (Known risk: it can be dropped.)
- Pull the lever while someone is carrying cargo or a passenger through the doorway, while a crew member is on a clipped line out the door, or with someone mid-CYCLE.
- Disconnect the client who is mid-hold on the lever, or the one who offered the ticket during the 3 s think: no stuck think state, no stuck lever.
- Jettison a walk-up buyer and a normal passenger, rescue them, re-seat them: the fare stays refunded, no rescue bonus.
- Spend money (the shop) at the same moment as a pull: the balance matches the ledger.
---

## 7. Shared pieces

### Grab handles [Claude, 18 Dec 2026]

`AGrabHandle` (new, continuous-hold Use, like the pumps and the EVA crank): hold Use to hang on. While held, the holder is
**anchored** against the people pull and is never ejected. The holder can still look around and talk; they cannot walk,
grab or throw (one hand on the handle, one free for a held tool to dangle). Release Use to let go.

Placement (chrome loop handles at Z 140, the standing hand height):
- **Cabin:** both walls at each seat row (between the portholes), 6 handles.
- **Bulkhead A:** both faces, on both sides of the inner door, 4 handles.
- **Hold:** both walls at bays 100, 300, 500, 700, 900 and 1,100 (on the ribs, above the tie-down rails), 12 handles.
- **Rear door:** one on each jamb, beside the D-rings (not the D-rings themselves), 2 handles.
- Every spot in the hold and the cabin is within about 2 m of a handle, so a crew member who reacts at the warning can
  reach one.

Should: a crew member who holds a handle and leads a passenger by the hand anchors that passenger too (needs both inputs
held; physics-netcode decides if the hand link can carry the pull).

### The people pull (physics-netcode)

One piece, used by the blowout (stage 11), the pre-flight door pop (stage 11, Consequence) and the lever (stage 9).

- **Inputs:** a source (Blowout, Pop, Lever, Interlock), a start time on the server clock, and whether the inner door was
  sealed at the start. The burst lasts **3 s**.
- **The flow path:** a person in the hold is pulled toward the rear door's opening. A person in the cabin is pulled
  toward the inner doorway, then on down the hold. A person in the cockpit is pulled toward the cockpit doorway only if
  the cockpit door is open. With the inner door sealed (or the lever's hold-only burst), the path is the hold only.
  The pull also centres people on the path, so they funnel through the doorways instead of pinning on a wall.
- **Tuning targets (not forces):**
  - An unanchored person standing **anywhere in the hold**, or in the **aft two thirds of the cabin**, is out of the door
    by the end of the burst.
  - One at the **front of the cabin** or in the cockpit doorway ends up somewhere in the hold or the cabin aisle,
    tumbles and stays aboard ("Front row seats saved Mr. Fitch").
  - A crew member who starts running for a handle at the start of the warning always reaches one.
  - A rough start: accelerate at about 600 cm/s² up to 800 cm/s along the path. physics-netcode tunes it and logs the
    distance each person travelled.
- **Passengers** (server-driven): the server adds the pull to their movement each tick; seats, bags and crates in the
  way stop them (the aisle is the path).
- **Crew:** a predicted modifier added to the input acceleration from the replicated burst state, like the F5 leak drift
  and recoil, so the owner and the server compute the same thing. Walking against it is possible but slow (a crew member
  can make 1 m in the burst toward a handle, not 5).
- **Ejection:** a person whose capsule centre crosses the rear door's plane outward during the burst is handed to the
  outside system with the source's cause tag. The pawn wall at the rear door is off for pawns during the burst only.
- **The pop** (Consequence) uses the same pull and the same inner door rule, with no warning.

### Build notes (physics-netcode) [Decided by Claude, 18 Dec 2026]

- **Eject drift (art review: floaters lined up on the door axis):** 30 cm/s, up to **20 degrees of yaw** off dead aft and
  **10 degrees of pitch**, both from the person's seed and the burst's serial (the same on client and server). Someone who
  crosses the door plane off its centre line turns toward their own side (a random share of the 20 degrees, plus
  **5 degrees per metre** of offset), so two people leaving side by side stay side by side and fan apart (about 1.5 m or more
  at 15 m). Within **15 cm** of the centre line the seed picks the side (blended, so a few cm of client/server difference
  never flips it). `FPeoplePullTuning`: `EjectSpreadDeg` 20, `EjectPitchSpreadDeg` 10, `EjectFanDegPerMetre` 5,
  `EjectCentreBandCm` 15.
- **The catch:** the ring keeps the caught person's velocity plus 10% of the difference, capped at 30 cm/s
  (`CatchVelocityShare` 0.1, `CatchMaxHandoffCmS` 30), then damps hard while someone hangs on it outside
  (`HeldLinearDamping` 1.5): the caught person ends up about where they were.
- **The reel steers, the rope only limits:** outside, the ring backs straight off the hull, lines up on the door's axis
  at the mouth (`DoorMouthOutCm` 150 out, within `DoorAxisCaptureCm` 35), waits there until the person hangs within
  `PersonAxisCaptureCm` 120 of the axis (at most `DoorWaitSeconds` 3), then comes straight in to `DoorThroughCm` 200 inside
  and waits for the person to cross; then home to the reel. It slows into each point (`ReelArriveGain` 3/s) at up to
  150 cm/s. While reeling the rope is kept `RopeReelSlackCm` 100 longer than the straight line, so it never drags anyone
  through the hull.
- **The ring throw is charged:** hold Throw, 200 cm/s on a tap up to 500 cm/s at 1 s, straight along the view
  (`UGrabbableComponent::ChargedThrow*`; other props keep the fixed 900 cm/s throw).
- **The door funnel:** anyone floating in toward the open rear door within 250 cm of the plane and 260 cm of its axis is
  steered onto the axis (up to 150 cm/s sideways) and comes in at 40 cm/s at most while still more than 25 cm off it
  within 80 cm of the plane (`FEvaPhysicsTuning` `DoorFunnel*`). Crew in the predicted float move, passengers on the server.
- **Retuned for the cabin refit (Docs/ShipLayout_Plan.md 19.1, cabin to HF X 2,000):** `PullAccelCmS2` 800 (was 600),
  `PullMaxSpeedCmS` 880 (was 700), `BurstSeconds` 3 (unchanged). The old cabin's aft end travelled 1,317-1,356 cm and
  stopped 12-50 cm short of the door. The new numbers aim the out/aboard line at about HF X 1,700, the gap between rows 2
  and 3, so rows 1 and 2 go out and row 3, the service bay and the cockpit doorway (HF 2,000) stay aboard. Each 10 cm/s
  of `PullMaxSpeedCmS` moves that line about 15 cm. To be confirmed in the C4 retest.
- **C4 retest: the pull reached too far; now shaped by distance.** At 800 / 880 the line sat at about HF X 1,830-1,880
  (row 3 out in 2.9 s, HF 1,900 and 2,000 stopped 36-46 cm short): about 0.8 of the speed turns into straight-line
  progress, not the 0.92 the first estimate used. The cap now fades with the distance from the rear door plane:
  `PullMaxSpeedCmS` 1,000 up to `PullFullSpeedDepthCm` 1,300, falling linearly to `PullFarMaxSpeedCmS` 100 at
  `PullFarDepthCm` 1,700; `PullAccelCmS2` 1,000. Simulated at 0.74-0.86 efficiency: the hold and rows 1-2 are out by
  1.9-2.6 s, HF 1,680 by 2.6-3.0 s, row 3 (1,750) ends 2-6 m inside, HF 1,900 and 2,000 are dragged only 2-4 m. The
  line sits at about `PullFarDepthCm` and moves with it about one for one; `PullFarMaxSpeedCmS` above about 200 lets
  row 3 slide out again (the cap rises as they move aft). A flat cap cannot give both: with any one speed, everyone
  ends the same distance further aft, so 40 cm short at the door means 1.5 m short at row 3.
- **200 ms client lag (C4):** the server does not clip the client's pull. It accepts the client's Pull flag within
  0.3 s + RTT of the window and only forces it deep inside the burst. The client starts pulling about one one-way
  latency late (the burst state reaches it late; with lag on the client alone, its server clock estimate also runs
  ahead by about RTT/2), so it pulls about 0.1-0.2 s less than the host, about 1-1.5 m less reach near the line, plus
  tumble noise. The shaped pull gets row 2 out 0.4-0.7 s before the burst ends (0.2-0.5 s with that loss), so no start
  lead was added; if row 2 stays aboard on a lagged client, raise `PullMaxSpeedCmS` before adding one.
- **Round 2 (shaped pull retest):**
  - **Door funnel.** People who stopped about 40 cm inside were pinned about 100 cm to port, on the port jamb, the
    open leaf and the inside door button. The opening is X -85..+85, and a crew capsule (r 55) passes only within
    about 30 cm of the centre line. Within `DoorFunnelDepthCm` 500 of the door plane, the pull now steers onto the
    centre line: a sideways speed of 4/s times the offset, up to 400 cm/s, reached at 4,000 cm/s^2. Until someone is
    centred (within 85 - capsule radius - 8 cm: 22 for crew, 43 for passengers), the speed toward the door is held
    to 150 + 6/s times the distance left. This is position-based in `ApplyPeoplePullVelocity`, so client and server
    agree.
  - **Nobody leaves silently.** After the burst, people who were pulled and stayed within 8 m of the door are
    watched for 3 s. Anyone whose leftover speed carries them over the plane is ejected like the burst's own (log
    "sliding on after the burst"; `OnPersonEjected` with the burst's source).
  - **No outward stumble by the door.** Within 4 m of the door the after-burst tumble pushes no one along the path:
    crew get no stumble shove, passengers are knocked down in place. The old 150 cm/s stumble along the path carried
    people out after the burst.
  - **Line pulled back.** `PullMaxSpeedCmS` is now 1,100 and `PullFarDepthCm` 1,650 (simulated at 0.82-0.9):
    - rows 1-2 are out by 2.0-2.3 s;
    - HF 1,680 is out at 2.7-2.9 s;
    - row 3 ends 3.7-6 m inside;
    - HF 1,900 and 2,000 are dragged 2.5-3 m before the tumble.
  - **LIFE RING rope.** It now starts at the reel body's `LineExit` socket (the fairlead), falling back to (12, 0, -20)
    under the drum.
- **Round 3 (after-burst phase):**
  - **The settle.** For `PullSettleSeconds` 0.6 after the burst's end (the replicated start + `BurstSeconds`, on
    each machine's own clock, the same one that ends the pull), anyone on the path and not anchored brakes their flat
    speed at `PullSettleDecelCmS2` 5,000 and cannot walk. 1,200 cm/s stops in about 1.4 m, 800 in about 0.6 m. It is
    a third move flag (`TTMPeopleMoveFlag::Settle`, 3 bits per move), so the owner's prediction and the server brake
    on the same moves. Passengers get it from the server's clock. It also brakes over a stumble-shove slide.
  - **Why lagged clients were corrected after the burst.** The server judged the owner's Pull flag by its own clock
    at processing time. That trails the owner's clock by the upstream lag plus the error in the owner's estimate of
    server time, so a lagged owner's last Pull moves were refused: the owner kept pulling and funnelling, the server
    stopped, and corrections of up to 185 cm followed. Now:
    - the server accepts Pull and Settle within the grace plus `ClockSlackSeconds` 1.0 of the window;
    - an owner is bounded by length: at most `BurstSeconds` + `PullClaimToleranceSeconds` 0.25 of Pull moves per
      burst;
    - Pull is forced only within the grace plus 0.5 s of the window's middle.
  - **Late moves are still the burst.** A lagged owner's last Pull moves reach the server after its "Burst over". A
    crossing on those moves logs "at the end of their burst (late moves)"; a crossing after them logs "sliding on
    after the burst". Both count.
  - **Line.** `PullMaxSpeedCmS` 1,200, `PullFarDepthCm` 1,600. Simulated at the host's measured 0.94 efficiency:
    - row 2 (HF 1,600) is out at 2.07 s;
    - HF 1,680 is out at 2.9 s (on the line);
    - row 3 ends 6+ m inside (4-6 m after the settle and tumble);
    - HF 1,900 and 2,000 are dragged about 2.9 m.
- **Seats that anchor:** any `APilotSeat` occupant (pilot, copilot, docking station, the crew jump seats) is anchored
  against the pull, felt motion and shoves (`UToTheMoonCharacterMovementComponent::IsSeatAnchored`).

### The outside state (from F6c)

Stage 11 extends F6c's per-person component (`Docs/EVA_Plan.md` "Adrift (F6c)"): states `Inside`, `OutsideTethered` (a
planned EVA, never counts for fees), `Adrift`; cause tags `Self`, `Event` (F6c), `Consequence` (stage 11), `Lever`,
`Interlock` (stage 9); the timer (60 s suit beacon for suited people, **45 s float ring** for unsuited); the
rescue-bonus-paid and report-filed flags; the `bStowaway` exemption for fees. Passengers get the component in stage 11.

### The counters

One flip-digit plate type, two jobs:
- **Shore leave (stage 13):** `ABOARD 3/4` on the shore leave post and the repeater over the inner door.
- **In flight (stage 8):** the repeater reads `SOULS ABOARD 5`.
- Hidden on cargo runs (no passengers).

---

## 8. Server and client split (all four stages)

| Piece | Runs on | Notes |
| --- | --- | --- |
| Shore leave: free time, horn, behaviours, aboard count, departure rule, tug fetch | Server | Passenger state and manifest replicate; post and repeater drawn from it |
| Blowout roll, checks, warning, burst, inner door save, ejection | Server | `FBlowoutNetState` replicates |
| People pull on passengers | Server | |
| People pull on crew | Owner and server (predicted modifier) | physics-netcode |
| Outside state, cause, timers, tug, respawn, fees | Server | F6c component, replicated per person |
| Life ring tether and reel | Server tether, cosmetic rope everywhere | Hose pattern |
| Grab handles | Client input → Use hold RPC, server decides "anchored" | The anchored flag also goes into the predicted move so the owner agrees |
| Ticket punch, clipboard card | Client input → Use RPC; card local from the server's confirm | |
| Stowaway hide, reveal, bolt, catch | Server | Pawn movement replicates |
| Offer roll | Server only | Never replicated before it lands |
| Lever hold, refusals, lever burst, auto cycle-in | Server | Gauge and lamps from replicated state |
| Lamps, signs, counters, PA | Every machine from replicated state and counters | |

---

## 9. Controls

No new input actions.

| Thing | Input | Hold |
| --- | --- | --- |
| Recall horn button | Use | - |
| Engrossed passenger ashore | Use: "Time to go!" | 1 s |
| Grab handle | Use: hang on | Continuous |
| Inner wheel during the steady draft | Use | 4 s (2 s otherwise, built) |
| Life ring | Grab, Throw | - |
| Life ring reel | Use: reel in | Continuous |
| Ticket punch on a passenger | Use | 1 s |
| Toilet cubicle door | Use | - (1 s rattle) |
| Fake suitcase | Grab | - |
| Tired stowaway | Grab: take its hand | - |
| Ticket book on a stowaway | Use: offer | 1 s |
| Express Disembarkation lever | Use | 2 s |
| Floating outside, unsuited crew | Jump: puff (3 per 10 s); Grab: the ring | - |

---

## 10. Money: every line, all existing numbers

Nothing here is new; each line is in `Data/Milestone4_Passengers.csv`. The only new mood delta is "waiting at a shut door"
(-2 per 20 s), which costs mood, not money directly.

| Line | Amount | Category | Stage |
| --- | --- | --- | --- |
| Shore leave late fee (one-off) | 200 | Late fees | 13 |
| Late back (each passenger ashore at the timer) | -10 mood | - | 13 |
| Tug fetch from the depot | 400 + fare refunded | Airlock and recovery | 13 |
| Spacewalk report (per person outside, any cause, not stowaways) | 150 | Airlock and recovery | 11 |
| Rescue bonus (Event only, once per person) | 125 passenger / 50 crew | Bonuses | 11 |
| Tow fee | 200 passenger + fare refunded / 100 crew | Airlock and recovery | 11 |
| Luggage overboard | 350 / 400 / 450 | Passengers | 11 |
| Missed stowaway (depot security) | 400 | Passengers | 8 |
| Walk-up fare | 500 x contract multiplier x mood band | Pay | 9 |
| Stowaway bounty (refused / no offer) | 200 / 50 | Bonuses | 9 |
| Airlock recharge per lever cycle | 100, 250, 500, 1,000, then 1,000 | Airlock and recovery | 9 |
| Wrongful jettison penalty (not rescued / rescued) | 500 / 150 + fare refunded | Passengers | 9 |
| Witness mood per lever cycle | -15, stacking | - | 9 |

**For economy-designer (checks, not new numbers):**
1. **Blowout on the 26 m ship.** Fewer passengers go out than on the old ship (the long hold, the front row stays aboard,
   and the inner door save). Update `passenger_sim.py`'s blowout model: P(inner door sealed in time) per crew profile
   (guess: clean 50%, sloppy 20%, chaotic 5%), front-row survival, and re-run rules P2 and P3 (rescue farming and crew
   farming must still lose). Expect the rescue bonus to be paid less often; that is fine.
2. **Shore leave walk.** The way out and back is about 30 m each way (was about 10 m): about +18 s per passenger round
   trip, and carrying the sleeper about 30 m at x0.5. Check the Shore Leave timer (300 s) still has slack for clean crews,
   and the mixed Turnaround with both clocks.
3. **Belts after shore leave** are no longer needed (section 3, point 8): remove any re-buckle time from the sim's
   shore leave.
4. **The lever on a mixed run** vents loose crates too: already costed by the lost overboard lines; just confirm the
   no-farming chains with a loose crate in the hold (only costs more).

---

## 11. UI, content and owners

**UI (diegetic first; debug HUD lines compiled out of Shipping):**
- Stage 13: the shore leave post (counter, horn, free time clock), the repeater, the knock line at a shut inner door, the
  `ABOARD 3/4` HUD fallback line.
- Stage 11: SEAL WARNING lamps, the forced seat belt sign, the float ring deflating on the person, an edge-of-screen arrow
  toward anyone outside with their ring time, the pilot's `2 outside (1 passenger)` line and monitor.
- Stage 8: the clipboard card, the pass close-up, the verified tick, `SOULS ABOARD 5`, the OCCUPIED slider.
- Stage 9: the lever's guard, air gauge and INTERLOCK lamp, the sign.

**Briefs:** art-director writes one brief per stage in `Docs/Art/` (`ShoreLeave_Brief.md`, `Blowout_Brief.md`,
`Stowaway_Brief.md`, `ExpressDisembarkation_Brief.md`), from the swatch sheet and the existing passenger briefs
(`PassengerBoarding_Brief.md`, `PassengerMoods_Brief.md`), then pipeline-artist builds.

**Owners per stage:**

| Stage | gameplay-coder | physics-netcode | editor-operator | pipeline-artist / art-director | economy-designer | reviewer-qa |
| --- | --- | --- | --- | --- | --- | --- |
| 13 | Shore leave component, post, behaviours, attraction points, depart rule, payout | Thrown crate knocks a passenger down (Should) | Lounge set, archway, post, NavMesh through both doors, 2-player test | Lounge props, post, idles | Walk time check | Review, Mechanics.md, playtest list |
| 11 | Event schedule and checks, outside state for passengers, tug path, fees, results, handles as Use, CYCLE on a blown door | People pull (passengers, crew prediction), pawn wall rules, ring tether and reel, unsuited float | Handles, LIFE RING station, lamps, tests with lag | Helmet, float ring, life ring station, handles, lamps; tone review | Blowout sim update | Same |
| 8 | Stowaway states, cubicle, punch, clipboard, counter, fine | - | Cubicle placement, purser's hooks, NavMesh lap | Cubicle, suitcase with legs, stowaway look, props | - | Same |
| 9 | Offer, lever, refusals, auto cycle-in, fees and results | Hold-only burst, interlock reuse | Lever and sign on bulkhead A, tests | Lever, gauge, sign, ticket book; tone review | Re-run the no-farming chains | Same |

---

## 12. Build stages (one PR each, split into parts)

Each PR is tested on its own in 2-player PIE with the debug commands; editor-operator wires and tests; reviewer-qa reviews
and updates `Docs/Mechanics.md`; art-director reviews visuals.

| PR | Stage | Parts | Testable alone because |
| --- | --- | --- | --- |
| 1 | **13. Shore leave and round-up** | 13a free time, attraction points, walk out and back through both doors, the post (placeholder meshes); 13b horn, behaviours, counter, depart rule, tug fetch, late back; 13c the lounge set and idles | A passenger run already reaches the depot and Payout |
| 2 | **11. Rear door blowout and rescue** | 11a outside state for passengers (or F6c's minimum if it has not merged), timers, tug, respawn, fees, results; 11b the event, the people pull, the inner door save, handles, pawn wall rules; 11c the life ring and reel, CYCLE on a blown door | `EventBlowout` and `PaxEject` run it without a full flight |
| 3 | **8. Ticket check and stowaway** | 8a punch, clipboard, verified, souls counter; 8b stowaway spawn, the two spots, reveal, bolt, catch, fine | "Depot Shuttle 002" and `StowawaySpawn` |
| 4 | **9. Offer and Express Disembarkation** | 9a ticket book, offer roll, walk-up fare; 9b lever, gauge, refusals, hold-only burst, interlock, auto cycle-in, bounty, fees, penalties | `OfferRoll`, `AirlockLever`, and stage 8's stowaway |

---

## 13. Design calls made (18 Dec 2026, Claude while Jake was away; change any)

1. **This doc replaces the build detail of stages 8, 9, 11 and 13** in `Docs/PassengerRuns_Plan.md`; that doc keeps the
   NPC, stages 7 and 12, and the money rules. Reason: those four sections were written for a ship that no longer exists.
2. **The lounge archway is on the port side of the berth, near the ship**, 5-7 m from the rear door. Reason: away from the
   pump and the DELIVERIES pad, and far enough that the crew has to go and look.
3. **One shore leave post on the berth** holds the counter, the horn and the free time clock; a repeater over the inner
   door. Reason: one place to watch, and the door is where the crew counts heads.
4. **The seat belt sign goes off by itself at the start of Shore Leave.** Reason: otherwise the built "standing under a
   lit sign" rules fight the walk out.
5. **A sealed inner door blocks passengers; they queue and knock (-2 mood per 20 s).** Reason: the door is real, and it
   gives the crew a reason to leave it open.
6. **Lead or carry a straggler only as far as the ship.** Let go inside, they walk to their seat. Reason: the long hold
   would make a 30 m drag a chore, not a laugh.
7. **No belts needed after shore leave; the door need not be shut to depart.** Reason: no played return flight, so
   neither does anything.
8. **Mixed runs: crates and passengers share the one rear door**, and a thrown crate can knock a passenger down. Reason:
   the busy doorway is the comedy of the turnaround.
9. **The blowout rolls on half of passenger and mixed runs, at In-flight Events T+10 s (phase now 30 s), and is skipped
   if the door is not shut and latched, the hold is not pressurised or anyone is outside.** Reason: never on top of an
   EVA, never on an open door.
10. **The inner door save:** sealed before the burst saves the cabin; a wheel in progress is torn out of the hands; 4 s
    wheel against the steady draft. Reason: a clear, fair co-op save with a hard edge.
11. **People are only ejected during the 3 s burst**, and the front of the cabin stays aboard. Reason: the 12 m hold makes
    distance matter; the front row gets a near miss instead.
12. **The LIFE RING station is in the hold by the rear door**, a 15 m rope. Reason: you throw it where people go out.
13. **A suited, clipped crew member may go out of a blown door.** Reason: the rescue of last resort; the door is open
    anyway.
14. **CYCLE closes a blown door from either panel.** Reason: a crew that sealed the inner door can fix the rest from the
    cabin side.
15. **The pilot's hull camera monitor shows anyone outside**, passengers too. Reason: the pilot can call "he's behind us".
16. **The purser's hooks on bulkhead B (starboard)** hold the punch, clipboard and ticket book. Reason: the cabin's
    forward wall is free and in view of every seat.
17. **The souls counter** (the repeater in flight) is the stowaway clue against the clipboard's 4. Reason: a diegetic
    count, no HUD needed.
18. **Stowaway spots: the cabin toilet or the hold's luggage rack**; a rack stowaway blocks the EVA CYCLE. Reason: the
    rack moved to the hold; "why won't it cycle?" is a good clue.
19. **The stowaway laps the cabin and the hold; seal the inner door to trap it in the hold.** Reason: uses the new door
    as a co-op tool.
20. **A stowaway who buys a ticket starts at mood 60.** Reason: Fine, but only just: they were caught.
21. **After a lever cycle the hold is left vented like a CYCLE out, and cycles itself in after 30 s** if nobody is clipped
    out. Reason: reuse the built airlock states; never fly on with the door open by accident.
22. **A refuser let go in the hold sulks 5 s before walking back.** Reason: the window for the leader to step out and the
    partner to seal the door.
23. **The interlock fires the stage 11 burst through the whole ship**, with a red INTERLOCK lamp and an urgent alarm
    during the 2 s hold. Reason: one burst system, and the puller is warned.
24. **Witness mood -15 per lever cycle** that ejects someone, not per person. Reason: matches the sim's reading.
25. **Grab handles in every room within about 2 m of every spot**; a held handle anchors you. Reason: the warning must be
    survivable by reacting.
26. **No new money lines.** Reason: every outcome already has a price; economy-designer only re-runs checks.

---

## 14. Open questions for Jake

None block the build; each has a default above.
1. **Should the blowout also happen on cargo runs** (the Roadmap's "survive two events")? Default: not yet; Economy notes
   it would close the sloppy-crew parity gap.
2. **Is the lounge the right first attraction**, or would you rather the first passenger destination be the Moon with a
   bounce house? Default: the lounge at the depot (no new destination needed).
3. **Should the stowaway ever get off the ship by itself** (sneak out at the depot during shore leave)? Default: no in
   milestone 4; a Could for the side gigs ("Stowaway's Friend").

**Stage 8 calls after the economy check [Claude, 19 Dec 2026]:**
- **The stowaway shows up on about half of passenger runs.** The template gets `StowawayChance`, default 0.5 on passenger runs, so the SOULS ABOARD clue stays a puzzle and crews don't just check the toilet and the rack every run. The money passes either way (Economy.md item 76).
- **Ticket Check stays 60 s,** on mixed runs too. M2 still holds at 230 / 208 / 153. If passenger runs feel underpaid in playtests, shorten the check to 30-40 s rather than raising fares (item 78).
- **Punching tickets carries no money in stage 8** (item 77). Stage 9 may give it a role.
- **A stowaway is never billed the tug tow fee,** the same as the report and the rescue bonus.

**Stage 8 calls after the 2P retest [Claude, 19 Dec 2026]:**
- **Pinch is tighter.** Two crew pinch the stowaway only when both are within 3 m of it, on opposite sides, and at least one of them is closing in. Standing guard at two doors is not a catch; the crew have to walk in on it.
- **Second wind.** For 4 s after a tired spell ends, the stowaway can't be tired again by cornering or a pinch. Grab it while it pants, or it gets away for a moment.
- **No ping-pong through the inner door.** With crew at both ends, a bolting stowaway that has just reversed picks a spot off the aisle (a seat row or a corner, farthest from the crew) and ducks there until someone comes within about 3 m. It then bolts past them. It crosses the inner door at most once every 5 s.

**Stage 8 calls after the review [Claude, 19 Dec 2026]:**
- **Caught once is caught.** A stowaway that crew have seated counts as caught for the rest of the run, belted or not. If a jolt throws it out of its seat, it gets up and sits back down in the same seat, grumbling. It doesn't bolt again and isn't fined.
- **A hidden stowaway is never pulled by a blowout.** The rack stowaway is wedged in among the bags until it is found.
- **Trapped in a seat row is cornered.** A stowaway stuck in a window-side seat gap, with a crew member in the aisle within about 1.5 m of the gap, has no way out. It gives up and goes tired, as if cornered. The second wind still applies.
- **Boxed in means it cowers.** When a bolting stowaway has nowhere to run (every run would pass a crew member, or it keeps turning back), it ducks if a duck spot is free. If none is free, it stands still and cowers, facing the nearest crew member. A crew member within 1.5 m of a cowering stowaway corners it once the second wind is over. It never paces back and forth.
- **It slips past at the reveal.** For the 4 s second wind right after a reveal (toilet or rack), the stowaway can slip past crew: it ignores crew collision, and its routes may pass close to them ("Pardon me! Coming through!"). One crew member at the hiding spot can't catch it there. The chase starts at the reveal, and boxed in or cowering only counts once the second wind is over. It rewards a second crew member waiting down the aisle.

**Stage 8 status [19 Dec 2026]: built and tested in 2P PIE (0 lag and 200/2), retest rounds 1-9.** Known limit, left for the playtest: bags the stowaway shoves out of the rack can land under a crew member who is standing at the rack. That causes 30-60 cm client corrections at 0 lag (4 of 10 runs in rounds 8-9; none at 200/2). This is physics-netcode's area: loose bag contact with predicted players.

**Stage 9 call after the economy check [Claude, 19 Dec 2026]:** the walk-up fare is a side job, like a gig. It stays at 500. The passenger vs cargo per-run band (P5c) is judged without it, and a new rule (P5d) caps what it adds at 10% of a clean run (it adds 7-8%). Cutting the fare to about 300 would keep P5c as it was, but catching a stowaway would feel much less worth it (Economy.md items 79-81).

**Stage 9 calls after the review [Claude, 19 Dec 2026]:**
- A lever or interlock burst that is still running when the run's blowout check comes due no longer drops the blowout. The check waits and retries like a failed condition, until its last try (`ServerTryStartWarning`). Built, compiled, not yet run in the editor; it's on the playtest checklist ("a pull at the scheduled blowout time").
- The interlock pull keeps no auto cycle-in, as the spec says: the door button or the stage 11 CYCLE shuts it. A crew that leaves the rear door open can't pull again until they shut it. That is the punishment for pulling with the inner door open.
