# Passenger Runs Plan (milestone 4: boarding, moods, shore leave and round-up, in-flight rescue, ticket check and the airlock)

**Status (16 Dec 2026): stage 7 (passenger boarding) is built and reviewed, needs playtest (see "Playtest checklist (stage 7)" and `Docs/Mechanics.md`, "Passenger boarding"); stages 8, 9, 11, 12 and 13 are spec only.** **(18 Dec 2026: stages 7 and 12 are built; the build specs for stages 13, 11, 8 and 9 on the new ship are in `Docs/PassengerExtras_Plan.md`.)** Expands milestone 4 of `Docs/MissionFlow_Plan.md` (sections 1 Boarding,
4 and 4a ticket check and Express Disembarkation, 5 moods, 6d recovery, 8b shore leave, 10 payout, Build stages 7-13).
Builds on everything milestone 3 built, as recorded in `Docs/Mechanics.md`: the mission director and its soft timers,
the cargo manifest and hold volume, the Use hold and continuous hold, grab/carry/throw, the pre-flight checklist, the
launch shake and door draft in `AShipInteriorVolume`, the three exteriors (home dock, space, depot), docking, the
depot refuel with its tether hose, the categorised fee ledger, `FRunSummary` and the results screen.

Jake was away and asked Claude to make the design calls. Every call he has not made himself is marked
**[Claude, 16 Dec 2026]** = "Decided by Claude while Jake was away (16 Dec 2026)". The list is repeated, with a
one-line reason each, under "Design calls made" near the end. All numbers are PLACEHOLDERS: money for
economy-designer, forces, speeds and masses for physics-netcode.

Facts this plan keeps (Jake's calls): passengers are humans, the crew are aliens; timers are soft (a fee, never a game
over); no played return flight; the ship stays still in the world and the sky moves; anyone can go out the airlock;
nobody is lost for good (the Gopher Recovery Tug); jettisoning people must never turn a profit; the rescue bonus is
paid only for people thrown out by an event, never by the lever; rescuing a crew member pays less than rescuing a
passenger; the stowaway's buy chance is never shown.

## Goal and player fantasy

Four passengers are waiting at Gate 1 with their luggage. The flip-board says BOARDING and the clock is running. They
are slow, they stop to look at posters, one of them sits in the wrong seat and refuses to move, and none of them can
fasten Gopher Spacelines' patented seat belt without a crew member. The crew hauls bags, steers people by the hand,
buckles everyone in and launches. Whoever wasn't buckled ends up in the aisle. In flight they want drinks and
reassurance, and when the cabin door seal fails, the one who got up to stretch sails out of the door in a bubble
helmet and an orange float ring, and somebody has to throw the life ring. At the depot they head off to Gibby's
Starview Lounge for some free time, and when the recall horn sounds, the crew has to pry one off the coin telescope,
carry one who fell asleep on the bench, and find the one who wandered behind the vending machines.

The fantasy: "Has anyone seen Mr. Vandersnoot?" "He's outside." "Outside the LOUNGE?" "Outside the SHIP."

The lessons the numbers must teach:
- **Happy passengers pay.** Mood at the end of the run is the biggest swing in passenger pay (Vision).
- **Belts are cheap insurance:** a few seconds of buckling saves a tumble, a mood crash and maybe a spacewalk.
- **Nobody is ever lost for good, but losing track of people is expensive:** left at the gate, towed by the tug or
  fetched from the depot, each costs more than the minute it would have taken to do it right.
- **You can never make money by throwing people out of the ship.**

## Milestone 4 scope: what is in, what slips

**In milestone 4** **[Claude, 16 Dec 2026]**, in build order:

| Order | Stage (MissionFlow number) | What it adds | Scope |
| --- | --- | --- | --- |
| 1 | **7. Passenger boarding** | Passenger NPCs, bags, seats, belts, lead by the hand, carry, departure board, left behind, the SEAT BELTS check, tumbles at launch and docking, fares at Payout | Must |
| 2 | **12. Moods** (moved up) | Mood meter and face icon, mood from flight events and belts, two wants (Drink, Calm), one Furious behaviour, mood to pay | Must |
| 3 | **13. Shore leave and round-up** | Gibby's Starview Lounge at the depot, free time, recall horn, round-up behaviours, aboard counter, depart with someone missing | Must |
| 4 | **10 + 11. In-flight blowout and rescue** | The first in-flight event (cabin door blowout), the outside state and its cause tag, float timer, life ring on a rope, reel, rescue bonus, tug and tow fee, crew respawn | Must (the tug) and Should (the rest), built as one stage |
| 5 | **8. Ticket check and one stowaway** | Ticket punch, boarding passes, manifest clipboard, verified flag, one hidden stowaway who bolts | Should |
| 6 | **9. Ticket offer, airlock, Express Disembarkation** | Walk-up fare book and hidden buy roll, airlock with wheel door and guarded lever, ejection, faulty interlock decompression, the no-farming rules | Should |

**Milestone 4 is playable** (the Roadmap's definition: "boarding, moods, one destination attraction with a
shore-leave round-up") after stages 7, 12 and 13. Stages 11, 8 and 9 finish it.

**Why this order (changed from the suggested 7, 12, 10+11, 13, 8, 9):** shore leave moves ahead of the rescue.
1. It completes the passenger run end to end (gate to payout) and is the Roadmap's own definition of milestone 4 and
   a Jake decision in Vision ("destinations have attractions ... round them up"). The rescue is a Should in
   MissionFlow.
2. Shore leave is the big stress test of stage 7's lead-by-the-hand and carry, in a big open space; better to find
   their problems before the rescue adds floating people and ropes.
3. The rescue gains from having moods (stage 12) and a full run to put the event in. It must still come before the
   airlock (stage 9), which reuses its outside state, tug and cause tag.
4. Ticket check and airlock stay last: they are the most content (props, airlock room, ticket gags) and the most
   tone-sensitive, and nothing earlier depends on them.

**Slips to milestone 5 or later** **[Claude, 16 Dec 2026]**: the galley cart round, coffee pouring and liquid blobs,
meal trays and the Food want (stage 21 polish), duty-free; the net gun and EVA; overhead bins (Should inside stage 7
if time allows); the luggage scale and overweight fee (Should inside stage 7); passenger types beyond the generic
passenger (nervous first-timer, VIP, family with a kid; Should in stage 12 for one type); fake-ticket variants and
crate stowaways (Should in stage 8); the lock-in-closet option (Could); the Moon and its Lunar Bounce House (the second
destination); persistent money, reputation and reviews that count for anything (the Roadmap puts the reward loop in
milestone 5); mixed runs (milestone 5, stage 14).

## How it plays (2 players, passenger run "Depot Shuttle 001")

1. **Boarding (180 s soft window, existing fee).** The flip-board at Gate 1 reads `GS-101 GIBBY'S ORBITAL DEPOT
   BOARDING 2:55`. Four passengers walk in one by one at the far end of the home dock. Their bags already sit on the
   BAG DROP mat, each with a luggage tag.
2. Each passenger walks to the ramp, up through the cargo door and toward their seat in the cabin. Some stop to look
   at things on the way (a Gibby poster, a porthole, the cockpit door). Some sit in the wrong seat.
3. The crew: one carries bags from the mat into the LUGGAGE rack in the cabin, one works the cabin. Grab a passenger to
   **take their hand**: they follow you. Walk them to their seat and let go: they sit. Hold Use on a seated passenger:
   **click**, belted. A passenger in someone else's seat gets led to their own; the rightful owner stands in the aisle
   saying "That's my seat!" until their seat is free.
4. Last 30 s: the board reads FINAL CALL and passengers still outside hurry.
5. Someone holds the Ready to Launch button (existing). Boarding closes: passengers outside the ship are **left
   behind** (rebooking fee, no fare), bags not in the ship are **lost luggage** (fee).
6. **Pre-flight Checks** has a new item, **SEAT BELTS**, with its check button in the cabin. Signed or not, the truth is
   read at the snapshot (existing rule).
7. **Launch.** Belted passengers rattle in their seats. Unbelted ones are thrown out of their seats into the aisle and
   slide aft; standing ones fall over. They get up a few seconds later and stand in the aisle complaining. The SEAT
   BELTS consequence charges a fee per passenger thrown.
8. Cruise and the rest of the flight (later stages fill them), docking at the depot (the clunk throws unbelted people
   again), then Shore Leave, Refuel and Payout. The results screen lists every passenger and their fare.

Later stages add, in order: the mood faces and wants (stage 12), the lounge and round-up (stage 13), the blowout and
rescue (stage 11), the ticket check and stowaway (stage 8), the airlock (stage 9).

## Decisions: the passenger NPC (all stages)

### 1. What a passenger is

- **A server-driven character, not a physics body** **[Claude, 16 Dec 2026]**. `APassengerCharacter` is an
  `ACharacter` (capsule plus `CharacterMovement`) with a server-only AI controller. It walks on a NavMesh with simple
  `MoveTo` goals. Clients see it through normal replicated character movement (simulated proxies, smoothed). No client
  ever predicts a passenger.
- **Why not physics or ragdolls:** 4-6 replicated ragdolls in a moving cabin are the exact desync and correction storm
  `Docs/Gotchas.md` warns about (crates needed a trust window, rest checks and shove prediction; a ragdoll is a dozen
  crates glued together). A character is one capsule and a few floats, and the engine already replicates it well.
- **Physics comedy is kept** through reactions, not simulation: stumble (a short animation and a stop), knocked down
  (a fall animation, 3 s on the floor, then up), thrown from the seat (the server launches the capsule along the push,
  it lands knocked down), pulled toward a blown door, floating outside. Should: a cosmetic ragdoll on each client's
  mesh while the capsule stays server-driven, blending back when the passenger gets up (never replicated, never
  affects gameplay).
- **Size and weight:** about 1.75 m tall, capsule radius about 34 cm, nominal 75 kg (used only by the carry rule).
  Walk 220 cm/s, hurrying 330 cm/s (crew walk is much faster, so herding works).
- **Never a crew member:** passengers never get a `PlayerState` (the crew loops for the shuttle, crew names and the
  results header read `PlayerArray`). The pawn wall, Use trace and Grab trace treat them as pawns (they must block the
  Visibility channel so they can be used and grabbed).
- **Spawned per mission:** on `MissionStart` of a passenger run the server destroys last run's passengers and spawns
  the template's roster at the gate. Cargo runs spawn none.

### 2. Identity: the passenger manifest

Like crates (C-01..C-04), passengers have ids and a manifest **[Claude, 16 Dec 2026]**.

- **Roster on the template** (`FPassengerRunTuning::Roster`): per passenger an id (P-01..P-06), a display name, an
  assigned seat (1A..3B), the bag they own (placed bag id L-01..), and two behaviour chances (dawdle, wrong seat). A
  random tint and hat from a small list so they read apart.
- **Names** are 60s and silly, never real people: Mrs. Dorothy Ploom, Mr. Chet Vandersnoot, Bev Kowalski, Dr. Ambrose
  Fitch, Gladys Okafor, Hank Pemberton (text, easy to change).
- **The passenger manifest** (`UPassengerManifestComponent` on the game state, replicated as one struct, like the cargo
  manifest): per passenger: status (At gate, Walking, Aboard standing, Seated, Belted, Left behind, Ashore, Outside),
  seat they sit in, own seat or not, belted, led by / carried by, tumbles, and later mood, verified ticket, outside
  cause. Late joiners get it in the first update.
- **How many:** 4 in the first contract, 6 seats in the cabin **[Claude, 16 Dec 2026]**. Contracts set the count (up to
  the seat count). A handful you know by name, not a crowd (Vision open question 1, see Open questions).

### 3. How the crew handles passengers

No new inputs. Grab, Throw and Use do everything **[Claude, 16 Dec 2026]**.

| Action | Input | What happens | Notes |
| --- | --- | --- | --- |
| **Take their hand** | Grab on a standing passenger | They hold your hand and follow about 1.1 m behind you, at your speed up to 400 cm/s. You walk at x0.85 (you're towing a person). | One passenger per crew member, one crew member per passenger. Grab again lets go. |
| **Let go** | Grab again | They stop. Near a free seat (within 150 cm) they sit in it, own seat or not. Otherwise they go back to what they were doing. | |
| **Pick up** | Throw while holding a hand, or Grab on a knocked-down or asleep passenger | Over the shoulder. You walk at x0.5, cannot jump. | Passengers hate it (mood, stage 12). The only way to move an asleep or refusing passenger. |
| **Put down** | Throw (or Grab) while carrying | Set down standing in front of you (sitting if next to a free seat; lying if asleep). | Never thrown. Tone rule: people are carried, not thrown. |
| **Buckle / unbuckle** | Use on a seated passenger (or their seat), hold 1 s | Belt clicks on or off. | Passengers never buckle themselves (Decision 5). |
| **Nudge** | Walk into a standing passenger | They step aside. | No forces, no shoves. |
| Later stages | Use (hold) on a passenger | Calm them (stage 12), recall them (stage 13), punch their ticket (stage 8), offer a ticket (stage 9). | Prompt names the action. |

- **Lost grip:** if a led passenger ends up more than 250 cm from you for 0.5 s (a doorway, a crowd, a jolt), they let
  go ("Oh! Where did you go?").
- **Carry speed and the no-jump rule go through the predicted move**, exactly like crate carry speed
  (`UToTheMoonCharacterMovementComponent` saved move, never `MaxWalkSpeed`; `Docs/Gotchas.md`). physics-netcode adds a
  "passenger" source to the carry state.
- **A carried passenger** has its capsule collision and movement off and is attached to the carrier's shoulder on
  every machine (replicated "carried by"). Put down = the server finds a free spot in front of the carrier (capsule
  sweep), re-enables collision and movement.
- **Drop out:** whoever you were leading or carrying is let go or put down at your last spot.

### 4. Seats

- **`APassengerSeat`** (placed): seat id ("1A"), a sit point, a replicated occupant and belt state, a label plate. It is
  the Use target for buckling (the passenger's capsule also redirects Use to its seat while seated, like the
  `GetUseRedirect` used for the seated nozzle).
- **Sitting:** a passenger walking to its own seat sits within 120 cm of it. A seated passenger is attached to the sit
  point with movement off.
- **Wrong seat:** a passenger who rolls "wrong seat" sits in the first free seat it passes. When the rightful owner
  arrives and finds it taken, the owner stands in the aisle beside it ("That's my seat!") until it is free. Lead the
  wrong one to their own seat (or any free seat) and the owner sits.
- **Seat belt sign** (a lamp and sign in the cabin, on every machine from replicated phase state): on from Boarding to
  the end of Launch, during Arrival and whenever an event warning sounds. Standing passengers go back to a seat when it
  comes on (stage 12 and later; in stage 7 nobody stands up on their own in flight).

### 5. Seat belts

- **Only crew can buckle** **[Claude, 16 Dec 2026]**: Gopher Spacelines' patented belt needs a crew key ("for your
  safety and our liability"). Passengers sit and wait. This keeps buckling a real job at every phase and gives the
  cabin crew something to do in flight.
- Belted passengers never get up, are never thrown, never pulled out of a blown door.
- Later stages: passengers may unbuckle themselves in Cruise when the sign is off and they get restless (stage 12),
  which is what sets up the blowout (stage 11).

### 6. Reacting to the ship moving

The ship never moves; `AShipInteriorVolume` fakes it by pushing physics bodies and shaking cameras. Characters are
never pushed by it today. Passengers need a reaction hook **[Claude, 16 Dec 2026]**:

| Moment | Belted | Seated, not belted | Standing |
| --- | --- | --- | --- |
| Launch shake | Rattle (animation) | **Thrown from the seat** at the first strong jolt after T+1 s: launched aft out of the seat, lands knocked down in the aisle | Knocked down at a jolt (50% per jolt, at most once per 3 s), slides aft at most at the launch slide speed |
| Docking brake (T+0.5 to T+7) | Rattle | Stays seated | Stumbles toward the nose |
| Docking clunk (T+8) | Rattle | **Thrown from the seat** sideways | Knocked down |
| Rough ride (gyro off) | as above, more jolts | as above | as above |

- **After a fall** they get up after 3 s and stand where they landed, complaining. They do not go back to their seat
  by themselves: the crew re-seats them (lead by the hand) and buckles them. That is the job a tumble creates.
- The server counts tumbles per passenger (results line; mood in stage 12).
- **Server only:** the passenger listens on the server to the volume's jolts, brake and clunk (physics-netcode adds a
  server event for them on `AShipInteriorVolume`, used through a bridge file as before) and moves the capsule itself
  (launch and fall). Clients see the replicated movement and play the matching animation from a replicated reaction
  state (none, stumble, knocked down, thrown, getting up).
- Passengers stay inside: the pawn wall at the cargo door blocks them like crew in Space. Nothing in stage 7 can put a
  passenger outside the ship in flight.

### 7. Navigation

- A NavMesh covers the home dock, the ship interior, the depot berth and (stage 13) the lounge. The home dock and the
  depot set occupy the same spot and swap with the exterior, so the NavMesh must update when the exterior switches:
  runtime generation Dynamic with small bounds is the first try; if that is slow or flaky, two static areas toggled by
  nav modifiers (gameplay-coder's call, tell editor-operator).
- Passengers walk only on the server; their path goals are authored points (gate queue, ramp foot, door, aisle, seat,
  dawdle spots, lounge spots).

## Stage 7 in full: passenger boarding (the first PR)

### Rules

1. **Spawn.** On `MissionStart Passenger` the server spawns the roster's passengers at the `PassengerSpawn` points at
   the far end of the home dock, but only lets them walk in one at a time: the first at Boarding T+5 s, then one every
   10 s (PLACEHOLDER). Until then they stand in the gate queue ("At gate").
2. **Bags** are placed props on the BAG DROP mat by the departure board, each a cargo item with an id (L-01..L-04), a
   bag type and an owner (the passenger id), shown on a luggage tag. They use the existing cargo crate code: grab,
   carry, throw, dents, the manifest's aboard rule, forfeits, lost overboard and reset on `MissionStart`.
   - Bag types (PLACEHOLDER masses): Carry-on 6 kg (0.45 x 0.3 x 0.2 m), Suitcase 14 kg (0.7 x 0.45 x 0.25 m),
     Trunk 25 kg (0.9 x 0.55 x 0.5 m). All single-carry and throwable (the existing throw rule).
   - The **LUGGAGE rack** is an `AHoldVolume` in the cabin by the door. A bag counts as aboard when its centre is in a
     hold volume, the same rule as crates. A bag anywhere else in the ship is aboard but loose, so it slides at launch
     (Should: a loose bag still in the aisle at launch trips a passenger).
   - The cargo manifest **carries bags on passenger runs** (today it is empty on passenger runs) and only bags: crates,
     if any are in the level, are not on a passenger run's manifest.
3. **Walking aboard.** Each released passenger walks: queue, ramp foot, cargo door, aisle, own seat. Two rolls when
   released (PLACEHOLDER chances, per roster entry):
   - **Dawdle** (35%): stops at one dawdle point on the way (a Gibby poster on the dock, a porthole, the cockpit door)
     for 10-20 s, then carries on. Leading them by the hand cancels it.
   - **Wrong seat** (25%): sits in the first free seat it passes.
4. **Final call** (the last 30 s of the Boarding timer): the board flips to FINAL CALL, a PA line plays, and passengers
   still outside the ship walk at the hurry speed. A dawdler outside the ship stops dawdling.
5. **Boarding never waits for passengers.** The crew ends Boarding with the Ready to Launch button as now. If the timer
   runs out first: the existing one-off late fee and OVERTIME; passengers keep walking.
6. **Boarding closes** by any route (button, `MissionNext`, `MissionJump`, Complete), once per mission, with an own open
   flag (`Docs/Gotchas.md`):
   - Every passenger whose capsule centre is **outside** the ship interior is **Left behind**: ledger line
     "Left at the gate: P-04 Dr. Ambrose Fitch (rebooked)", category Passengers. They pay no fare.
   - Every bag not aboard is forfeited as crates are today, with the line "Lost luggage: L-04 Fitch's trunk (left at
     the gate)", category Passengers, the bag type's forfeit fee.
   - The manifest freezes. Jumping back to Boarding does not reopen it or charge again.
7. **At lift-off** (the existing lift-off moment): left-behind passengers are walked off by the ground crew (hidden,
   collision and AI off, for everyone) like forfeited crates. A passenger standing in the doorway with its centre
   inside is nudged one step in (server teleport, a passenger is never shuttled to crew quarters). The ground crew
   sweep and shuttle must keep reading `PlayerArray` only.
8. **SEAT BELTS check** (new pre-flight item, `EPreflightItem::SeatBelts`), listed only on a run with passengers and a
   level with seats. Check button in the cabin. Truth at the snapshot = every passenger aboard is seated and belted.
   Consequence (once per passenger thrown, only if the item was false at the snapshot): "Passenger thrown from seat:
   Mrs. Ploom", category Consequences. A passenger thrown while the item was true (buckled, then someone unbuckled
   them after the snapshot) is thrown but not charged (the checklist was honest at the time).
   - In a passenger level without tie-down points the STRAPS item drops off the list by itself (existing rule: an item
     is listed only if its ship part is in the level). The hold cart stays as the galley cart, so CART CLAMP stays.
9. **Launch and docking reactions** as in Decision 6. Tumble count per passenger.
10. **Flight phases until later stages:** Ticket Check passes through (auto 1 s), Cruise auto-advances after 45 s,
    In-flight Events after 1 s, Arrival docks at the depot as now. **Shore Leave is a placeholder:** auto 1 s, passengers
    stay seated, until stage 13. Refuel and the depart key work as now. Payout adds the passenger lines.
11. **Payout (stage 7 version):** each passenger aboard at lift-off pays the contract's fare x `ContractPayMultiplier`.
    Left-behind passengers pay 0 (their fee is already on the ledger). Mood multipliers come in stage 12. The best
    possible net adds every fare; EXEMPLARY also needs no passenger left behind and no lost luggage.
12. **Mission restart:** `MissionStart` (from anywhere) destroys the passengers, frees every seat and belt, puts bags
    back on the mat, clears the manifests and tumble counts, and spawns the roster again.

### Numbers (all PLACEHOLDER)

| Number | Value | Owner |
| --- | --- | --- |
| Passengers in "Depot Shuttle 001" | 4 (6 seats) | game-designer |
| Release: first / interval | Boarding T+5 s / every 10 s | game-designer |
| Walk / hurry / led max speed | 220 / 330 / 400 cm/s | physics-netcode |
| Crew speed leading / carrying | x0.85 / x0.5, no jump while carrying | physics-netcode |
| Lead follow distance / lost-grip distance and time | 110 cm / 250 cm for 0.5 s | physics-netcode |
| Dawdle chance and length / wrong-seat chance | 35%, 10-20 s / 25% | game-designer |
| Sit radius own seat / any free seat after let-go | 120 / 150 cm | gameplay-coder |
| Buckle and unbuckle hold | 1 s | game-designer |
| Final call | last 30 s of Boarding | game-designer |
| Knocked down time / standing fall chance per launch jolt | 3 s / 50%, once per 3 s | physics-netcode |
| Bag masses | 6 / 14 / 25 kg | physics-netcode |
| Boarding window and late fee | existing (180 s, Economy.md) | economy-designer |
| Fare per passenger | 700 | economy-designer |
| Left at the gate (rebooking), per passenger | 300 | economy-designer |
| Lost luggage, per bag left at the gate | Carry-on 100, Suitcase 150, Trunk 200 | economy-designer |
| Lost luggage overboard (declared value), per bag | Carry-on 150, Suitcase 250, Trunk 350 | economy-designer |
| Passenger thrown from seat (SEAT BELTS consequence), per passenger | 150 | economy-designer |

### Co-op: 1, 2 and 4 players

- **2 players:** ramp and cabin. The ramp player carries bags to the rack (the Trunk is the slow one) and collects
  dawdlers on the dock; the cabin player fixes wrong seats and buckles. Both meet at the end to buckle the last two
  before the button. Why it needs a friend: bags, people and belts are in three places at once, and a passenger you
  let go of wanders off while you fetch a bag.
- **1 player:** the same job alone with the solo timer (x1.25, existing). Lead each passenger, buckle, run back for
  bags. Tight but fair; some bags may be left (a fee, never a failure).
- **4 players:** one on bags, one on the dock herding, two buckling and fixing seats. More passengers come with bigger
  contracts later (up to 6 seats now).
- **Join late:** before lift-off a late joiner spawns at the dock (existing) and sees passengers, bags, seats and belts
  (all replicated). **Drop out:** a led passenger is let go, a carried one put down, a Use hold on a belt ends.

### Server and client split (stage 7)

| Piece | Runs on | Replicated as |
| --- | --- | --- |
| Spawning, release timing, AI goals, MoveTo, dawdle and wrong-seat rolls | Server | Passenger pawns (replicated character movement), a small replicated state on each passenger (status, seat, reaction, led by, carried by) |
| Passenger manifest, aboard check (4 Hz while Boarding is open), freeze, left-behind fees | Server | One struct on the game state |
| Bags (aboard, forfeits, overboard, dents) | Server (existing cargo manifest and crate code) | Existing cargo manifest and crate replication |
| Take hand, let go, pick up, put down | Client Grab and Throw input → Server RPCs (new targets for the existing grab request) | "Led by" and "carried by" on the passenger; carry speed in the predicted move |
| Buckle and unbuckle | Client Use input → existing Use RPCs | Belt state on the seat |
| Launch, brake and clunk reactions | Server (volume event → passenger) | Replicated movement plus reaction state; animations play on every machine |
| SEAT BELTS item, snapshot and consequence | Server (existing checklist) | Existing checklist struct |
| Departure board text, seat belt sign | Each machine, from the replicated phase state and timer | - |
| Fares on the run summary | Server (`UPayoutComponent`) | `FRunSummary` |
| HUD lines | Each machine from replicated state | Debug lines, compiled out of Shipping |

### HUD debug lines (compiled out of Shipping)

- Boarding: `Passengers 2/4 aboard | seated 2 (own seat 1) | belted 1 | At gate: P-04 Fitch | Bags 3/4 in rack`
- Boarding closed: `Passengers (closed) 3/4 aboard | Left behind: P-04 Fitch | Lost luggage: L-04 Trunk` (amber)
- In flight and docked: `Cabin: seated 3/3 | belted 2 | standing: P-02 Vandersnoot | tumbles 1`
- Prompts: "Take Mrs. Ploom's hand" (Grab hint, Should), "Let go", "Pick up" / "Put down", "Buckle Mrs. Ploom (hold)",
  "Unbuckle (hold)". Over each passenger's head (debug TextRender, Must): name, seat, and `BELT` / `NO BELT` once
  seated.

### Debug console commands

`UFUNCTION(Exec)` on `AToTheMoonPlayerController` forwarded to Server RPCs, not in Shipping (`Docs/Gotchas.md`).
Ids take `Id|All`.

| Command | Does |
| --- | --- |
| `PaxStatus` | Prints the passenger manifest on this machine (status, seat, own seat, belt, led/carried by, tumbles) |
| `PaxRelease <Id|All>` | Lets queued passengers start walking now |
| `PaxAboard <Id|All>` | Teleports passengers into their own seats, unbelted |
| `PaxSeat <Id> <SeatId>` | Puts a passenger in a given seat (makes a wrong-seat case) |
| `PaxBelt <Id|All>` / `PaxUnbelt <Id|All>` | Buckles or unbuckles, no hold |
| `PaxStand <Id|All>` | Stands passengers up into the aisle (unbelted) |
| `PaxToGate <Id|All>` | Puts passengers back in the gate queue |
| `PaxTumble <Id>` | Throws a seated passenger out of the seat as at launch |
| `PaxDawdle <Id>` | Sends a walking passenger to a dawdle point |
| `CargoToHold <Id|All>` | Existing; works on bag ids (L-01..) on passenger runs |

### Test level (editor-operator)

**A new level `/Game/Maps/Test/Lvl_PassengerRun`, copied from `Lvl_CargoRun`** **[Claude, 16 Dec 2026]**, using the
`save_map` route in `Docs/Gotchas.md` (never `duplicate_asset` then `load_level`). Reason: the cargo level stays a clean
regression level, and a passenger run has no use for the crates or tie-downs. Cost: ship fixes have to be made in both
maps until mixed runs (milestone 5) merge them back into one ship level; keep passenger additions in their own
outliner folders ("Cabin", "Gate", later "Lounge") so the merge is a copy.

In the copy:
- **Remove** the four crates and the tie-down points (STRAPS drops off the checklist). Keep the hold cart and its bay
  (CART CLAMP: it is the galley cart for now), the door, latch, gyro, launch key, fuel port, the depot berth and pump.
- **Cabin** in the forward half of the hold: six `BP_PassengerSeat` (1A-3B) in three rows of two, a clear aisle about
  1.2 m wide down one side (or down the middle, whichever fits the 4 m hold), seat labels, the FASTEN SEAT BELTS sign
  and lamp, the SEAT BELTS `BP_CheckButton`.
- **LUGGAGE rack:** an `AHoldVolume` (about 2 x 1.5 x 2 m) near the door, a Hi-Vis floor plane and a cube frame.
- **Gate** on the home dock (all tagged `ShipExterior_Dock`, folder "Gate"): the departure board (a copy of
  `SM_Dock_Clock` plus TextRender rows), the BAG DROP mat (a plane) with four placed bags (L-01..L-04, owners P-01..P-04),
  four `PassengerSpawn` points in a queue at the far end of the dock, a "GATE 1 - GOPHER SPACELINES" sign, a Gibby
  poster dawdle point.
- **Dawdle points** (`PassengerDawdlePoint`, tagged): the poster on the dock, a porthole in the cabin, the cockpit door.
- **NavMesh bounds** over the dock, ship and depot berth (see Decision 7). Check that passengers path through the door
  and down the aisle, and that the closed door leaf blocks the path.
- **Template:** a `DA_Mission_Passenger` asset (or `MakeDefaultPhases(Passenger)` code defaults, coder's call):
  Boarding, Pre-flight Checks, Launch, Ticket Check auto 1 s, Cruise auto 45 s, In-flight Events auto 1 s, Arrival,
  Shore Leave auto 1 s (placeholder), Refuel, Payout; `ContractName` "Depot Shuttle 001"; the roster; fares and fees
  above. Add it to the game mode's Mission Templates list.

### 2-player PIE test (listen server + 1 client)

Speed-ups: `PaxRelease All`, `PaxAboard All`, `PaxBelt All`, `CargoToHold All`, `ReadyToLaunch`, `PreflightAllDone`,
`LaunchNow`, `DockNow`. Each test starts with `MissionStart Passenger` in `Lvl_PassengerRun`.

1. **Clean boarding.** Passengers walk in one at a time on both screens. Client carries all four bags to the rack
   (`Bags 4/4`). Host leads a dawdler aboard by the hand, fixes a wrong seat, buckles everyone. Ready to Launch. HUD
   `4/4 aboard, belted 4`. Pre-flight: sign everything. Launch: nobody is thrown; everyone rattles.
2. **Unbelted at launch.** Leave P-02 unbuckled, sign SEAT BELTS anyway. Launch: P-02 is thrown into the aisle on both
   screens, gets up after about 3 s and stands. Ledger: "Passenger thrown from seat: P-02", category Consequences.
   Lead P-02 back and buckle in Cruise.
3. **Left behind.** `PaxToGate P-04`, press Ready: P-04 is Left behind, one rebooking line; at lift-off P-04 vanishes
   on both screens. Their bag, if aboard, flies (Should: the bag's owner is gone, no extra rule).
4. **Lost luggage.** Leave L-03 on the mat: one lost luggage line at Boarding close, the bag vanishes at lift-off.
5. **Wrong seat.** `PaxSeat P-01 2A`, release P-03 (owner of 2A): P-03 stands by 2A complaining. Lead P-01 to 1A: P-03
   sits in 2A.
6. **Carry.** Pick up a standing passenger (Throw while holding their hand): the carrier is slow and cannot jump on
   both machines, no corrections (`[Move]` log). Put them down next to a free seat: they sit.
7. **Docking clunk.** Unbuckle one passenger in Cruise (`PaxUnbelt P-01`): at the clunk P-01 is thrown sideways.
8. **Payout.** Run to Payout: the results screen lists four passengers with their fares, or three plus "Left at the
   gate" for test 3. `PayoutStatus` matches.

**Break it:** both players grab the same passenger in the same frame (one wins; test at `Net PktLag=100`); grab a
seated, belted passenger (refused: "Unbuckle first"); grab a seated unbelted one (they stand and take your hand); a
client quits while carrying a passenger in the doorway (they are put down inside, not in the wall); lead a passenger
into the doorway at lift-off (centre inside: nudged in; outside: left behind); `MissionStart` while carrying and
leading (everyone resets, no stuck attachments, carrier speed back to normal); `MissionJump Launch` from Boarding
(Boarding closes once, left-behind fees once); late joiner during Boarding and during Cruise (sees the same passengers,
seats and belts); `Net PktLag=200 PktLoss=2` (lead, carry and buckle all still work; passengers move smoothly on the
client; a carried passenger stays on the carrier's shoulder on both screens); 20 minutes of passengers walking into
crew and each other (no pawn stuck in a wall, no passenger pushed through the hull).

### Content needed (stage 7)

art-director writes a short brief in `Docs/Art/` (passenger, seat, bags, gate); pipeline-artist builds.

- **Must (placeholders are fine):**
  - Passenger body: the First Person template's mannequin as a placeholder, tinted in muted palette colours with a hat
    mesh per passenger so they read apart; sit, walk, idle, stumble, knocked-down-and-get-up, held-hand walk and
    carried poses from the placeholder mocap packs in `Docs/Art/AssetSurvey.md` (Interaction, Movement).
  - `SM_Cabin_Seat`: molded plastic seat in Cabin Teal with a Gibby badge on the back, armrests, a belt in two states
    (open, buckled; a mesh toggle or material swap), a seat label plate. Simple enough to add to
    `Art/FirstPlayable/build_first_playable.py`.
  - Bags: `SM_Bag_CarryOn`, `SM_Bag_Suitcase`, `SM_Bag_Trunk` with a handle and a luggage tag (owner name as
    TextRender on the placed actor). Hi-Vis handle, 60s colours.
  - Departure board (a copy of `SM_Dock_Clock` plus TextRender), BAG DROP mat, LUGGAGE rack floor plane and frame, FASTEN
    SEAT BELTS sign and lamp, GATE 1 sign, a Gibby poster card.
- **Should:** a low-poly 60s human passenger (one base body, three outfits: suit and hat, dress and handbag, tour
  shirt and camera), net luggage rack, overhead bins, luggage scale.
- **Sounds (placeholders fine):** belt click and unclick, boarding chime and PA ("Now boarding Gopher Spacelines
  flight 101 to Gibby's Orbital Depot"), final call PA, flip-board clatter, passenger lines ("That's my seat!",
  "Put me down!", a cartoon "oof" on a fall), thud on landing in the aisle.

### Work split (stage 7)

Start from master after milestone 3 (this branch). Shared files (controller, HUD, template, `MissionTypes.h`, game
state) are touched by gameplay-coder only, as in stage 5a.

- **gameplay-coder (7a and 7b):** new `Source/ToTheMoon/Passengers/`: `PassengerTypes.h` (statuses, roster entry,
  `FPassengerRunTuning`, replicated passenger state, manifest struct), `APassengerCharacter`, its AI controller,
  `APassengerSeat` (`IUseInteractable`), `UPassengerManifestComponent` (game state: spawn, release, aboard check,
  freeze, left-behind fees, lift-off removal, reset), dawdle and spawn point actors, `PassengerMotionBridge.h/.cpp` (the
  only file calling physics-netcode's new APIs, with a logging fallback; prove the real path with a temporary
  `static_assert`, `Docs/Gotchas.md`). Edits: `EMissionFeeCategory` gets `Passengers`; the cargo manifest carries bags
  on passenger runs; `EPreflightItem::SeatBelts` with its truth and consequence; `MakeDefaultPhases(Passenger)` auto
  advances; `UMissionTemplate` gets `PassengerTuning`; the grab request learns passenger targets (take hand, pick up,
  put down); `FRunSummary` gets passenger lines and the payout reads them; HUD lines and Exec commands.
- **physics-netcode (7c):** the passenger source for carry speed and the no-jump bit in the predicted move; a server
  event on `AShipInteriorVolume` for jolts, brake and clunk with their direction and strength; the throw-from-seat and
  knock-down launch of a passenger capsule (server) and its tuning; check that passenger capsules never launch crates
  or bags (the mass-aware shove or no push) and that crew walking into passengers gives no corrections worth fixing.
- **editor-operator (7d):** the level, Blueprints (`BP_PassengerCharacter`, `BP_PassengerSeat`, bag crates and their
  crate type assets), NavMesh, template asset; the 2-player test, screenshots, logs.
- **art-director and pipeline-artist:** the content above. **economy-designer:** the stage 7 numbers and a sim line for a
  passenger run.

### Review and playtest checklist (stage 7)

reviewer-qa checks, beyond the test above:
- No passenger ever has a `PlayerState`; the crew names on the results screen and the depot shuttle list only players.
- Passengers never block a crew member's Use trace to a control (a passenger standing in front of the launch key or a
  check button): Should be fine, note any case.
- Every per-mission reset happens in `OnMissionStarted`; "leaving Boarding" uses an own open flag, not `OldPhase`.
- Bag forfeits and passenger left-behind lines appear once per mission whatever the route out of Boarding.
- Carry speed is never written to `MaxWalkSpeed`.
- A passenger thrown at launch never ends up outside the hull or inside a seat mesh (capsule sweeps on the server).
- Passengers in the gate queue at lift-off are removed for everyone, including a late joiner who arrives after.
- With 6 passengers and 2 clients, server frame time and bandwidth stay reasonable (note the numbers).
- `Docs/Mechanics.md` gets a "Passenger boarding" section. (Done, 16 Dec 2026.)

### Playtest checklist (stage 7, reviewer-qa, 16 Dec 2026)

The scripted 2-player test above stays the main test. This list is what to try by hand, and how to break it.

**Solo (one player, solo timer x1.25):**
- `MissionStart Passenger`. Four passengers wait at the gate and walk in one at a time (first after 5 s, then every
  10 s). Do they queue, walk the ramp, the cargo door and the aisle, and sit in their own seats? Does a dawdler wander
  to a poster and come back? Does a wrong-seat passenger leave the owner standing and complaining?
- Take a hand (Grab on a passenger), walk (x0.85 speed), let go next to a free seat (they sit). Pick up (Throw while
  leading): you are slow (x0.5) and cannot jump. Put down (Grab or Throw). Do they ever end up in a wall or the floor?
- Carry bags to the LUGGAGE rack, buckle everyone (hold Use on the passenger or the seat for 1 s), press Ready. The HUD
  line should read `4/4 aboard`, `belted 4`, `Bags 4/4 in rack`.
- Leave one bag on the mat and one passenger at the gate, press Ready: one "Lost luggage" line and one "Left at the
  gate" line, once each. They vanish at lift-off.
- Launch with one passenger unbuckled and SEAT BELTS signed false (leave it unsigned): "Passenger thrown from seat"
  once. Sign it when it is true, then unbuckle: the passenger is thrown and nothing is charged.
- Fly to Payout: the results list every passenger and the fare; the stamp is not EXEMPLARY if anyone or any bag was left.

**Two players (listen server + client):**
- Both screens see the same passengers, seats, belts, the departure board and the FASTEN SEAT BELTS sign.
- One player on bags and one on people, as in the plan: do they get in each other's way in the doorway?
- Client takes a hand, carries, buckles, presses Use on a seated passenger: all work, nothing snaps back.
- The client leads a passenger while the host walks into them: any rubber-banding?
- Docking clunk with one passenger unbuckled: thrown sideways on both screens, no fee.

**With lag (`Net PktLag=100`, then `PktLag=200 PktLoss=2`):**
- Take a hand, carry, put down, buckle: all still work. The carrier's speed drops on the first step, with no big
  correction (watch the log for `[Move] ... passenger carry mode`, `trusted client position near passengers`).
- A carried passenger stays on the shoulder on both screens; a led one trails the crew member without teleporting.
- Walk into a walking passenger at 100 ms: a small correction at most (the NPC trust allows 60 cm).

**Break it:**
- Both players Grab the same passenger in the same frame (one wins; the other sees "Someone else has ...").
- Grab or Throw a passenger who is belted ("Unbuckle first"), asleep or on the floor (Throw works, Grab does not).
- Spam Grab, Throw and Use on a passenger (no double fees, no stuck attachment).
- A client quits while leading, and while carrying, a passenger (the passenger is let go or put down inside the ship,
  not in a wall; the survivor's speed is normal).
- `MissionStart` while someone is carrying (everyone reset, carrier speed back to normal, no passenger on a shoulder).
- `MissionJump Launch` and `MissionNext` out of Boarding: one set of left-behind and lost-luggage fees, not two. Jump
  back to Boarding: nothing reopens, nothing is charged again.
- Lead a passenger into the doorway at lift-off (centre inside: stepped in; outside: left behind, one fee).
- Throw bags out of the open door in flight (declared value, once, under Passengers). Throw a bag at a passenger.
- Stand a passenger in front of the launch key or a check button (they block the Use trace: lift them out of the way).
  Leave a knocked-down passenger in the aisle (does the crew get stuck? There is no nudge yet).
- Late joiner during Boarding, and during Cruise: sees the same passengers, belts and board; a passenger left behind at
  the gate is not visible after lift-off.
- Run `MissionStart Passenger` four times in a row (second and later runs): no clunk sound at the start of a run.
- With 6 passengers and 2 clients, note server frame time and bandwidth (not measured yet).

## Stage 12: moods (second PR)

**Goal:** make passengers care, so belts, smooth flying and service pay off.

- **Mood meter:** 0-100 per passenger, on the server, replicated in the passenger state. Start 70. Five bands with the
  ArtStyle colours and icons (Happy 80+, Fine 60+, Uneasy 40+, Upset 20+, Furious below) **[Claude, 16 Dec 2026]**.
  The face icon floats over each head on every machine (world-space widget or a sprite; diegetic, not HUD).
- **What moves it** (PLACEHOLDER deltas, game-designer and playtest tune; economy-designer checks the pay effect):

  | Event | Delta |
  | --- | --- |
  | Thrown from the seat | -20 |
  | Knocked down while standing | -10 |
  | Stumble | -3 |
  | Rough ride (launch with the gyro off), everyone | -10 |
  | Being picked up and carried (once per carry) | -10 |
  | Sat in by someone else ("That's my seat!") / led out of a wrong seat | -8 / -3 |
  | Own bag lost (left at the gate or overboard) / own bag dented | -25 / -8 |
  | Waiting unbelted under the lit seat belt sign, per 30 s | -3 |
  | Smooth flight: belted and the sign off, per 30 s in Cruise | +2 (cap +10 per flight) |
  | A want served on time / ignored for 60 s | +15 / -10 |
  | Calmed | +10 |

- **Two wants (Must)** **[Claude, 16 Dec 2026]**, shown as a bubble over the head, at most one at a time, rolled in
  Cruise every 30-50 s per passenger:
  - **Drink:** take a paper cup from the Gibby Fizz dispenser in the galley nook (Use on the dispenser puts a cup in your
    hands; a 0.3 kg prop that can be dropped, thrown and lost overboard), walk it to the passenger and hold Use on them
    (0.5 s, "Serve"). The cup is gone. A cup served with no Drink want gives +3.
  - **Calm:** appears after a tumble, a blowout warning or seeing someone go out of the ship. Hold Use on the passenger
    2 s ("There, there").
- **Restless passengers (Must):** with the seat belt sign off, a belted passenger may ask to stretch (a Stretch want
  bubble). They cannot unbuckle themselves (Decision 5), so if nobody comes within 30 s they press the call button (a
  ding and a lamp over the seat, -2 mood to their neighbours every 20 s until someone comes). If a crew member unbuckles
  them they stand and stretch in the aisle for 20-40 s, then sit and need buckling again. This is what puts people on
  their feet for the blowout (stage 11).
- **Furious behaviour (Must, one):** a Furious passenger who is unbelted walks to the cockpit "to speak to the
  captain" and stands in the cockpit doorway (blocks it). Calm them (hold 3 s) or lead them back.
- **The seat belt sign switch** goes into the cockpit (a toggle): the pilot turns the sign off in Cruise (wants start,
  +2 smooth-flight ticks) and on for events and arrival (standing passengers head back to a seat and wait for a buckle).
- **Mood to pay:** fare x the band multiplier at the end of the run (Happy x1.1, Fine x1.0, Uneasy x0.85,
  Upset x0.6, Furious x0.3). Results: one line per passenger with face, band and pay; Should: a one-line review
  ("Lovely crew. The aisle was very comfortable. 2 stars.").
- **Hooks:** `FRunSummary` passenger lines get mood; best possible net uses the Fine multiplier so EXEMPLARY is reachable
  without perfect service; HUD `Moods: Ploom Happy 84 | Vandersnoot Upset 31 (wants: Drink)`.
- **Debug:** `PaxMood <Id|All> <value>`, `PaxWant <Id> <Drink|Calm|Stretch>`, `PaxFurious <Id>`.
- **Test (2 players):** fly with one passenger unbuckled and the gyro off: their face drops to Upset on both screens;
  serve a drink and calm them back up; let a want time out; make one Furious and watch the cockpit walk; payout pays by
  band.
- **Content:** five face icons and want bubbles (Drink, Calm, Stretch) from the ArtStyle mood colours, Gibby Fizz
  dispenser and paper cup, call button lamp and ding, seat belt sign toggle, passenger grumble and "ahh" sounds.
- **Owners:** gameplay-coder (mood, wants, behaviours, pay); physics-netcode (cup prop settings only);
  pipeline-artist (icons, dispenser, cup); economy-designer (band multipliers and the pay check).
- **Should:** one passenger type (the Nervous First-Timer: double mood loss from shakes, needs Calm more); reviews.

**Status (16 Dec 2026, reviewer-qa):** code written and compiled, reviewed, **not yet placed in the level or played**
(dispenser, seat belt sign switch and cockpit point are not in `Lvl_PassengerRun`). The Happy multiplier is **1.1**
(economy-designer, `Docs/Economy.md`; the first draft of this plan said 1.2). Review findings and fixes wanted are in `Docs/Mechanics.md`,
"Passenger moods", Known issues.

### Playtest checklist (stage 12, reviewer-qa, 16 Dec 2026)

Set up first: place one `AGibbyFizzDispenser`, one `ASeatBeltSignSwitch` (cockpit) and one `APassengerCockpitPoint`
(cockpit doorway) in the level; set the icon material and textures on `BP_PassengerCharacter` (without them the mood shows
as coloured text, which is fine for a first pass). Use `PaxStatus` and the `Moods:` HUD line to read the numbers.

Solo (host):
- Start a passenger run, board everyone, belt them, launch. Mood faces (or band text) show over every head; the HUD
  `Moods:` line matches. The sign is lit; flip the switch off in Cruise (click, repeater lamp goes dark, sign goes dark).
- Wait in Cruise (120 s on a passenger run): a want bubble should open on someone (Drink, or Stretch for a belted one). `PaxWant <Id> Drink`
  to force it. Pour a Gibby Fizz, hold Use on that passenger 0.5 s: the cup is gone, "Ahh, Gibby Fizz!", +15 (watch the
  log line `mood +15`). Pour a second cup and serve someone with no want: +3. Serve the same person again: no more (cap).
- `PaxWant <Id> Calm`: hold Use 2 s with empty hands: +15. `PaxMood <Id> 10`: Furious; hold Use 3 s: +10, "Thank you,
  dear"; from 10 they reach Upset (20), from 5 they stay Furious and can be calmed again.
- `PaxWant <Id> Stretch` on a belted passenger: seat prompt reads "Unbuckle X to stretch". Do nothing for 30 s: the lamp
  lights over the seat and dings, neighbours lose 2 every 20 s. Unbuckle them instead: +15, they stand 20-40 s, walk back,
  sit unbelted; buckle them again.
- `PaxMood <Id> 5` with the passenger unbelted in flight: they march to the cockpit point and block the doorway. Calm
  them (3 s): they walk back; 45 s later they march again if still unbelted and Furious.
- Fly the launch with the gyro off: everyone aboard loses 10 at lift-off, once. Fly to payout: each passenger row shows band,
  mood, multiplier and fare; the fare equals base fare x multiplier.

Two players (host and client):
- The client must see the same face, want bubble, speech line, lamp and sign as the host, and hear the ding, the pour and
  the switch click. The client pours a cup (it should land in their hands once `ServerGiveToHands` is built; otherwise on the
  tray), serves a passenger, calms one. Both players hold Use on the same passenger at once: only one want is served.
- The client joins late (after a few speech lines and a lit lamp): no old speech line pops up, no ding, the lamp and faces
  are right at once.
- The client flips the sign switch while the host flies: both see the sign and the repeater change.
- Host holds a cup, client holds nothing: the same passenger reads "Serve" for the host and "There, there" (or the seat's
  "Buckle") for the client.

With lag (100-200 ms and some packet loss in PIE network settings): serve and calm holds still complete (the server counts
the hold); a hold released a little early is refused; the face, bubble and speech update within a second and the speech
sound plays once, not twice.

Try to break it:
- Hold Use on a passenger to serve, drop the cup (or throw it) before 0.5 s: nothing should be served. (Known gap: with a
  Calm want or Furious the hold completes as a calm after 0.5 s instead of 2-3 s.)
- Start calming, then have the other player pick the passenger up: the calm should not land on a carried passenger.
- Pour 8 cups and throw them out of the open door, then walk to the dispenser: it should still pour (known gap: it says
  "Out of cups" until the next MissionStart if they stay out in space). Quit to the next mission: cups are gone.
- Serve cups to one passenger over and over: only the first +3 counts. Serve while he wants a drink: +15 once.
- Tumble a passenger on purpose with the gyro off and calm him each time: mood should not climb (a knock-down is -10, the
  calm want +15, so a standing passenger nets +5 a time; watch that it does not run away).
- Make everyone Furious and unbelted at once: all march to the one doorway; the pilot must still be able to calm them and
  reach the cockpit controls. Hold a cup while trying: the Furious passenger is "Serve", not "Calm", and blocks Use behind them.
- Disconnect the client mid-hold on a passenger, or mid-pour: no errors, no stuck passenger, the next hold works.
- Flip the sign switch every second, buckle and unbuckle a Stretch passenger in a loop, leave a want open to Arrival,
  dock with a want and a lit lamp: the lamp goes off and no penalty lands after docking.
- Left at the gate with a bag: owner (if aboard) -25 once; dent a bag three times: -8 each, no double counting.
- Finish the run with a Furious passenger standing in the doorway: Payout still builds, pay x0.3 for them.

## Stage 13: shore leave and the round-up (third PR)

> **Superseded for building (18 Dec 2026):** the build spec for stage 13 on the new ship (one rear door, the hold is
> the airlock) is `Docs/PassengerExtras_Plan.md`. This section is kept for history; where they differ, that doc wins.

**The attraction** **[Claude, 16 Dec 2026]**: **Gibby's Starview Lounge** at Gibby's Orbital Depot, next to the berth
(the "vending-machine lounge" Vision promised the depot). One more set tagged `ShipExterior_Depot`, about 12 x 10 m,
through an archway off the berth: a big viewing window with three coin telescopes, a row of vending machines, a photo
booth with a Gibby cut-out, two benches, and a STAFF ONLY corridor behind the vending machines (where people get lost).
Reason: it reuses docking, the depot exterior and the refuel; a second destination (the Moon) is milestone 5 or later.

**How it plays**
1. Docking ends (existing), Shore Leave starts with its soft timer (300 s, existing fee). PA: "Welcome to Gibby's
   Orbital Depot. You have ninety minutes of shore leave." (It is 90 seconds.)
2. Belted passengers cannot leave: the crew unbuckles everyone (the job that starts the stage). Each unbuckled
   passenger walks out of the door to the lounge once the door is open.
3. **Free time** (90 s PLACEHOLDER, from the first passenger stepping ashore): passengers pick one or two attractions and
   gain mood there (+2 per 10 s, cap +20). **The pump opens when shore leave starts** **[Claude, 16 Dec 2026]**, so the
   natural split is one refuels while the other keeps an eye on the lounge.
4. **Recall horn:** sounds by itself when free time ends; the crew can sound it early (a big horn button by the door,
   Use). An early recall costs each passenger the mood they would still have gained.
5. **Round-up.** On the horn each passenger rolls one behaviour (PLACEHOLDER chances; every run with 4 passengers has
   at least one who needs fetching and at most one asleep):

   | Behaviour | Chance | What they do | How to get them back |
   | --- | --- | --- | --- |
   | Comes back | 50% | Walks back aboard (slowly, maybe via the vending machine) and sits | Buckle them |
   | Engrossed | 20% | Stays glued to a telescope or the photo booth | Hold Use on them ("Time to go!"), then they walk back |
   | Stubborn | 15% | "Five more minutes!" | Take their hand and lead them; they drag (leader x0.7) |
   | Asleep | 10% | Asleep on a bench | Carry them (the only way) |
   | Lost | 5% | Wandered into the STAFF ONLY corridor | Find them, then lead them |

6. **Aboard counter** above the cargo door, big flip digits on every machine: `ABOARD 3/4`. Aboard = capsule centre
   inside the ship. When all are aboard after the horn, PA "All aboard!" and the director moves to Refuel by itself.
7. **Departure:** the launch key departs in Shore Leave and Refuel. Ready (1 s) = tank full, nozzle holstered, all crew
   and all passengers aboard; otherwise 3 s with the buzzer and the first reason ("Depart with Mr. Vandersnoot
   ashore"). Departing from Shore Leave closes the refuel as a jump past it does today.
8. **Soft timer:** when Shore Leave's timer runs out, the existing one-off fee, and every passenger still ashore gets a
   "Late back" mood hit (-10) **[Claude, 16 Dec 2026]**, like the crate Late stamp, instead of a fee per passenger.
9. **Left at the depot:** a passenger still ashore at departure is fetched by the Gopher Recovery Tug: "Gopher Recovery
   Tug: fetched P-02 from the lounge", category Airlock and recovery; their fare is refunded (pays 0); results line
   "Arrived home by tug. Furious." Nobody is lost for good.

- **Co-op:** 2 players: one refuels during free time, the other watches the lounge and starts the round-up; both carry
  the sleeper. 1 player: refuel first, then round up (most come back by themselves). 4 players: one at the door
  counting and keeping the returned ones from wandering back out, three searching.
- **Hooks:** `URefuelComponent` opens on entering Shore Leave on runs that have it; the launch key's depart rule
  learns Shore Leave and passengers; the payout reads ashore and towed passengers.
- **Debug:** `ShoreFree` (start free time now), `ShoreHorn`, `PaxBehaviour <Id> <Back|Engrossed|Stubborn|Asleep|Lost>`,
  `PaxAshore <Id|All>`, `PaxToShip <Id|All>`, `ShoreStatus`.
- **Test (2 players):** full run to the depot; unbuckle all, they go ashore; client refuels, host sounds the horn
  early; force one of each behaviour; get everyone back; counter `4/4` on both screens, auto to Refuel; depart. Again
  departing with one ashore: tug line and refund.
- **Content:** the lounge set (window card with the planet and stars, telescopes, vending machines, photo booth and
  Gibby cut-out, benches, STAFF ONLY door), recall horn button and horn sound, aboard counter flip digits, PA lines,
  passenger idle animations at each attraction (look through telescope, press vending button, pose), snoring.
- **Owners:** gameplay-coder (behaviours, counter, horn, depart rule, refuel opening); editor-operator (lounge set,
  NavMesh); art-director brief and pipeline-artist (lounge props); economy-designer (tug fetch fee, late back, recall).
- **Should:** the tour flag (passengers within 5 m follow a crew member holding it, up to 3 at once); a tally clicker
  prop; passengers buying a snack and littering. **Could:** a passenger from another airline's tour tries to board.

## Stage 11 (MissionFlow 10 and 11): the cabin door blowout and the rescue (fourth PR)

> **Superseded for building (18 Dec 2026):** the build spec for stage 11 on the new ship (one rear door, the hold is
> the airlock) is `Docs/PassengerExtras_Plan.md`. This section is kept for history; where they differ, that doc wins.

(17 Dec 2026, ship layout pass: the door that blows is the rear door at the back of the hold, and the hold is the airlock.
With the inner door open the burst reaches the cabin as below; sealing the inner door during the 3 s warning saves the
cabin. `Docs/ShipLayout_Plan.md` section 8.)

**Goal:** the first in-flight event, and the whole "someone is outside" system that the airlock reuses later.

**The event** **[Claude, 16 Dec 2026]**: **Cabin door blowout.** The cargo door's seal fails on its own ("the latch was
fine, the door wasn't"). On a passenger run the template schedules one blowout in In-flight Events (which now lasts
30 s, the blowout at T+10 s); later templates roll events. It reuses the stage 3 door pop:
1. **Warning (3 s):** hissing, SEAL WARNING lamp, the seat belt sign comes on, PA "Please remain seated with your seat
   belt fastened. Which it already is. Right?" Crew grab a handle or a passenger.
2. **Burst (3 s):** the door pops open with the existing burst draft. In addition, every person who is **not belted**
   (standing or seated unbelted passengers, crew) and **not holding a grab handle** within the draft range is pulled
   toward the doorway (strength falls off with distance). Anyone whose centre crosses the doorway plane during the
   burst is **ejected**. The pawn wall lets the burst through (it is off for pawns for the burst only).
3. **After:** the steady draft continues until someone shuts the door (existing: 2 s against the draft). Loose bags
   and cups go out (lost overboard, existing).

**Grab handles:** wall handles along the cabin and by the door. Hold Use (continuous hold, the pump handle mechanism) to
hang on; a crew member holding a handle is never pulled. Holding a passenger's hand does not anchor them (Should:
it does if you hold a handle with the other hand).

**Outside** (the system):
- An ejected person gets a bubble helmet and an orange float ring at once (every machine, from replicated state) and
  drifts away from the door at about 30 cm/s with a slow spin, against the starfield (the ship stays still; the person
  moves in the space exterior beyond the door).
- **The cause tag:** the server tags each person outside with what put them there: `Event` (the blowout, later
  asteroids), `Consequence` (the stage 3 door pop from a skipped latch), `Lever` (Express Disembarkation, stage 9),
  `Interlock` (the faulty interlock, stage 9), `Self` (walked out on purpose during a burst). Only `Event` can earn a
  rescue bonus **[Claude, 16 Dec 2026]**.
- **Float timer:** the ring deflates over 45 s (shown on the ring and in the HUD). When it runs out the Gopher Recovery
  Tug honks and collects them after 10 s.
- **Tug pickup:** a passenger is handed back inside the door, Furious, fare refunded, tow fee; crew respawn at
  `CrewQuarters` after a 10 s wait, a smaller tow fee. At Arrival T+0 anyone still outside is collected by the tug at
  once (same fee), so nobody is outside when the depot appears.
- **Floating crew** float in a predicted flying mode; Jump is a suit puff (a small push toward where you look, 3 puffs
  per 10 s). They can Grab the life ring and can puff back through the doorway themselves (that counts as rescued).

**The life ring on a rope:** `ALifeRing` (2 kg, 0.7 m) hangs on a hook by the door on a 15 m rope from a reel by the
door. It reuses the fuel hose's tether (`UHoseTetherComponent`: server max-length pull plus a cosmetic cable) and is
never lost overboard. Throw it (existing throw). If it passes within 120 cm of a floating person they grab it (server).
Then anyone holds Use on the **rope reel** (continuous hold): the tether shortens at 150 cm/s and pulls the ring and the
person back. When their centre crosses back inside the doorway they are **rescued**: set down inside, dazed 2 s.

**Money and mood:**
- Rescue bonus (category Bonuses), only for `Event` ejections, once per person per mission: passenger bigger, crew
  smaller (Jake's call). Self-rescue by puffing counts as rescued.
- `Consequence`, `Self`, `Lever` and `Interlock` rescues pay no bonus; rescuing still saves the tow fee and (passengers)
  the refund.
- Mood: ejected -30, rescued +15 back; witnesses -5; towed = Furious.

**Co-op:** one throws, one reels; a third shuts the door after (or not, while someone is still outside: luggage keeps
leaving). Solo: throw, then hold the reel yourself. 4: one keeps the passengers back from the open door.

**Hooks:** an outside-state component on every person (crew and passengers): cause, start time, ring time left, grabbed
ring, rescue-bonus-paid flag; the arrival sequence calls the tug for anyone outside; fee category **Airlock and
recovery** for tow fees; rescue bonuses as `FRunSummary` bonus lines.

**Debug:** `EventBlowout` (warning now), `PaxEject <Id> [Event|Consequence|Lever|Self]`, `CrewEject <player>
[cause]`, `RingTimer <seconds>`, `OutsideStatus`.

**Test (2 players):** (1) Host holding a grab handle, client standing in the aisle: blowout, the client goes out, the
host throws the ring and reels in: rescued, crew bonus on the results. (2) A passenger unbuckled in the aisle
goes out; rescue: passenger bonus. (3) A passenger ejected with `PaxEject P-01 Lever`, rescued: no bonus. (4) Let one
time out: tug honk, tow fee, refund, Furious. (5) Skip the latch check so the stage 3 door pops with a passenger
standing: tagged Consequence, rescue pays no bonus. Lag test at 200 ms: the pull, the ejection and the reel on both
screens; a client floating outside puffs without rubber-banding.

**Owners:** physics-netcode (the people pull as a predicted movement modifier for crew and a server push for
passengers, the pawn wall rule for the burst and for people being reeled in, floating movement and puffs, the ring on
the tether, the reel shortening the tether); gameplay-coder (event scheduling, outside state and cause tag, timers,
tug, respawn, bonus and fees, results lines, handles as continuous Use); pipeline-artist (bubble helmet, float ring,
life ring and reel, grab handles, SEAL WARNING lamp, tug silhouette); art-director (tone review: nobody harmed, comic
float, cheery PA); economy-designer (bonus and tow sizes, the anti-farming check).

**Should:** crew jump seats (Use to sit and belt); a passenger holding a crew member's hand is anchored if the crew member
holds a handle. **Could:** a second event type (asteroid hit) using the same outside system.

## Stage 8: ticket check and one stowaway (fifth PR)

> **Superseded for building (18 Dec 2026):** the build spec for stage 8 on the new ship (one rear door, the hold is
> the airlock) is `Docs/PassengerExtras_Plan.md`. This section is kept for history; where they differ, that doc wins.

- **When:** Ticket Check runs after Launch (existing order) and now lasts 60 s of flight (auto-advance) **[Claude,
  16 Dec 2026]**; the check carries on into Cruise. Unverified passengers at arrival cost nothing (only a missed
  stowaway does).
- **Props:** a ticket punch (0.3 kg) and the manifest clipboard (0.5 kg, readable when held: names and seats; it
  lists 4 names). Both hang by the galley.
- **Checking:** holding the punch, hold Use on a seated passenger 1 s: they hold out their pass, it shows on screen
  (name, seat, a little drawing), the punch clicks, verified (a tick over the head). Should: pass props that flutter.
- **The stowaway** (template `StowawayCount` 0 or 1; 1 on "Depot Shuttle 002"): spawns hidden during Boarding in one of
  two spots: the cabin toilet cubicle, or the luggage rack pretending to be a suitcase (a suitcase with legs that is
  not on the bag manifest). Clues: the cabin counter reads `Aboard 5 / manifest 4`; a punch-holder's clipboard lists 4.
  Found by Use on the toilet door (it rattles, then bursts open) or Grab on the fake suitcase (it stands up).
- **When found it bolts:** runs laps of the cabin at x0.9 crew speed for 15 s, then tires; caught by taking its hand.
  Two crew corner it faster (the corner job). It cannot go out of the door in flight (pawn wall).
- **Missed stowaway:** found by depot security at arrival: fine (category Passengers), "Stowaway found by depot
  security".
- **Caught stowaway** in stage 8 alone: led to any free seat and buckled; no fare, no fine (stage 9 adds the offer and
  the airlock).
- **Hooks:** passenger state gets `bVerified` and `bStowaway`; the payout lists stowaways separately.
- **Debug:** `StowawaySpawn [Toilet|Rack]`, `StowawayReveal`, `PaxVerify <Id|All>`, `TicketStatus`.
- **Test (2 players):** one reads the clipboard, one punches; the counter gives the stowaway away; open the toilet; it
  bolts; corner it with two players; seat it. Again leaving it hidden: the security fine at arrival.
- **Owners:** gameplay-coder; pipeline-artist (punch, clipboard, toilet cubicle, suitcase-with-legs); economy-designer
  (security fine). **Should:** fake tickets (crayon, cereal-box coupon), crate stowaways on cargo runs.

## Stage 9: the ticket offer, the airlock and Express Disembarkation (sixth PR)

> **Superseded for building (18 Dec 2026):** the build spec for stage 9 on the new ship (one rear door, the hold is
> the airlock) is `Docs/PassengerExtras_Plan.md`. This section is kept for history; where they differ, that doc wins.

(17 Dec 2026, ship layout pass: the airlock is the hold, not a small room. The lever sits on the cabin face of the
cabin-hold bulkhead and a lever cycle vents the whole hold with a burst. `Docs/ShipLayout_Plan.md` sections 5 and 8.)

- **The offer:** hold the walk-up fare ticket book and hold Use on a caught stowaway: a 3 s "thinking" beat (pats
  pockets), then the server's hidden roll (start 80% buy). Buys: the walk-up fare goes on the statement as a pay line
  ("Walk-up fare: stowaway"); seat and buckle them; an ordinary passenger with a mood from then on. Refuses: folds arms.
  The odds are never shown (Jake's call).
- **The airlock** (a small room off the cabin, new in `Lvl_PassengerRun`): inner door with a wheel (hold Use 2 s to
  seal, 2 s to open), a seal lamp (red/green), an outer door, the Express Disembarkation lever under a flip-up guard
  (hold 2 s), an air gauge that refills over 60 s after each cycle (the lever is refused until full), the cheery sign.
- **A cycle:** everyone inside the airlock room is ejected (cause `Lever`) into the stage 11 outside system: helmet,
  ring, float timer, tug. A stowaway who refused the ticket earns the bounty once.
- **Faulty interlock:** pulling the lever with the inner door not sealed blows the cabin toward the airlock for 3 s:
  the stage 11 people pull with its origin at the airlock; everyone pulled out is tagged `Interlock` (no bonus).
- **The no-farming rules** (Jake's call; the numbers must keep them, see Economy hooks):
  1. Lever and interlock victims never earn a rescue bonus; rescuing them only saves the tow fee or cuts the penalty.
  2. One stowaway bounty per stowaway id per mission, and only for one who refused the offer; a smaller bounty for a
     stowaway jettisoned without an offer. Reeling a stowaway back in and throwing them out again pays nothing.
  3. A paying passenger jettisoned is always a loss: fare refunded plus a penalty; a rescue cuts the penalty, never to
     zero.
  4. Every lever cycle bills an airlock recharge fee that grows with each cycle in the same mission, and the 60 s
     refill stops spamming.
  5. Every jettison drops the mood of every passenger who can see the airlock (-15, stacking).
  6. Crew jettisoned on purpose: no bonus ever, a crew tow fee if not reeled in.
- **Results:** lines for walk-up fares, bounties, recharge fees, tows, refunds and penalties, with the gag fates ("Picked
  up by Gopher Recovery Tug #7. Invoiced for the tow.").
- **Tone:** nobody is ever harmed on screen (MissionFlow section 4a rules); art-director reviews the animation, sounds
  and PA lines before it ships.
- **Debug:** `OfferRoll <Buy|Refuse>` (force the next roll), `AirlockCycle`, `AirlockRefill`, `AirlockStatus`.
- **Test (2 players):** force a buy, then a refusal; jettison the refuser (bounty, first recharge fee); jettison a
  paying passenger (refund and penalty), rescue them (penalty cut, no bonus); pull the lever with the inner door open
  (interlock, both players holding handles or not); jettison and reel in the same stowaway three times: the results
  must show a net loss against doing nothing.
- **Owners:** gameplay-coder (offer, airlock state, fees, results); physics-netcode (the airlock-origin pull);
  pipeline-artist (airlock room, wheel door, guarded lever, gauge, ticket book); art-director (tone review);
  economy-designer (fares, bounty, recharge ladder, penalties, the sim).

## Server / client split (all stages)

| Piece | Runs on | Notes |
| --- | --- | --- |
| Passenger AI, goals, behaviours, wants, mood | Server | Pawns replicate their movement; a small passenger state struct replicates (status, seat, belt, reaction, mood, want, outside, verified) |
| Passenger and bag manifests, freezes, fees | Server | One struct each on the game state |
| Lead, carry, buckle, serve, calm, recall, punch, offer | Client input → existing Grab, Throw and Use RPCs | Carry speed in the predicted move |
| Reactions to launch, brake, clunk | Server, from a volume event | Reaction state replicates; animations everywhere |
| Blowout pull on passengers | Server | |
| Blowout pull on crew | Server and owning client (predicted modifier from replicated burst state) | physics-netcode |
| Outside state, cause tag, float timer, tug, respawn | Server | Replicated on each person |
| Life ring tether and reel | Server tether, cosmetic rope everywhere | Existing hose tether |
| Seat belt sign, departure board, aboard counter, face icons | Each machine from replicated state | Diegetic |
| Run summary passenger lines | Server | `FRunSummary` |

## Controls

No new input actions.

| Thing | Input | Hold |
| --- | --- | --- |
| Passenger (standing) | Grab: take hand / let go | - |
| Passenger (led, knocked down or asleep) | Throw while leading, or Grab when down: pick up; Throw or Grab again: put down | - |
| Seated passenger or seat | Use: buckle / unbuckle | 1 s |
| Passenger with a Drink want, cup in hand | Use: serve | 0.5 s |
| Upset or scared passenger | Use: calm | 2 s (3 s for Furious) |
| Engrossed passenger ashore | Use: "Time to go!" | 1 s |
| Seated passenger, punch in hand | Use: punch ticket | 1 s |
| Caught stowaway, ticket book in hand | Use: offer a ticket | 1 s |
| Gibby Fizz dispenser | Use: take a cup | - |
| Recall horn button | Use | - |
| Seat belt sign toggle (cockpit) | Use | - |
| Grab handle | Use: hang on | Continuous |
| Rope reel | Use: reel in | Continuous |
| Life ring | Grab, Throw | - |
| Floating outside (crew) | Jump: suit puff; Grab: the ring | - |
| Airlock wheel / lever | Use | 2 s / 2 s |

## Physics objects and failure states

| Object | Rough mass / size | Failure it creates |
| --- | --- | --- |
| Passenger | ~75 kg nominal, 1.75 m capsule (character, not a physics body) | Thrown from the seat, knocked down, wanders, sits in the wrong seat, pulled out of a blown door, asleep in the lounge |
| Carry-on / Suitcase / Trunk | 6 / 14 / 25 kg | Left at the gate, slides at launch, lost overboard in the blowout, dented |
| Paper cup | 0.3 kg | Dropped, thrown, lost overboard |
| Life ring on a rope | 2 kg, 15 m tether | Misses, drifts back, catches a suitcase instead (Should) |
| Ticket punch, clipboard, ticket book | 0.3 / 0.5 / 0.4 kg | Dropped, lost under a seat |
| Hold cart (galley cart) | existing | Unclamped it runs down the aisle at launch into standing passengers |

Failure states, funniest first: a passenger nobody buckled launches out of seat 1A and slides down the aisle to the
door; the blowout takes the one who was stretching, and the life ring catches his suitcase first; the asleep passenger
is carried back and wakes up at the door ("Put me down!"); two passengers both insisting on seat 2A; the stowaway who
was a suitcase all along; leaving the depot with Mr. Vandersnoot still at the telescope.

## Economy hooks (for economy-designer)

economy-designer puts the numbers in `Docs/Economy.md` and a data file, and extends `Tools/EconomySim/`. Every line
needs a number; placeholders are only a starting point.

| # | Number | Stage | Placeholder | Category | What it should feel like |
| --- | --- | --- | --- | --- | --- |
| 1 | Fare per passenger (contract) | 7 | 700 | Pay | A full cabin pays about what a full cargo contract pays |
| 2 | Contract pay multiplier for passenger contracts | 7 | 1.0 (existing field) | Pay | Same knob as cargo |
| 3 | Left at the gate (rebooking), per passenger | 7 | 300 | Passengers | Clearly worse than the boarding late fee, so waiting is always better than leaving someone |
| 4 | Lost luggage at the gate, per bag type | 7 | 100 / 150 / 200 | Passengers | Small, frequent, plus the owner's mood |
| 5 | Lost luggage overboard (declared value), per bag type | 11 | 150 / 250 / 350 | Passengers | A bit worse than left at the gate |
| 6 | Passenger thrown from seat (SEAT BELTS consequence) | 7 | 150 | Consequences | Same weight as other consequences; the 1 s buckle is always worth it |
| 7 | Mood band multipliers on the fare | 12 | Happy 1.1, Fine 1.0, Uneasy 0.85, Upset 0.6, Furious 0.3 | Pay | The biggest swing on a passenger run (Vision) |
| 8 | Mood start, band thresholds, event deltas | 12 | 70; 80/60/40/20; table in stage 12 | - | economy-designer checks the pay effect; game-designer owns the deltas |
| 9 | Best possible net for passengers (which band counts as "best") | 12 | Fine | - | EXEMPLARY reachable without perfect service |
| 10 | Shore leave soft timer and fee | 13 | existing 300 s / Economy.md fee | Late fees | A nudge |
| 11 | Late back (mood hit per passenger ashore at the timer) | 13 | -10 mood | - | Like the crate Late stamp |
| 12 | Recall early (mood they would still have gained) | 13 | up to +20 lost | - | Early is allowed, slightly costly |
| 13 | Tug fetch from the depot, per passenger, plus fare refunded | 13 | 400 + refund | Airlock and recovery | Clearly worse than waiting another minute |
| 14 | Rescue bonus, passenger (event only, once per person) | 11 | 300 | Bonuses | A "we're heroes" moment |
| 15 | Rescue bonus, crew (event only, once per person) | 11 | 100 | Bonuses | Less than a passenger (Jake's call) |
| 16 | Tow fee, passenger (plus fare refunded) | 11 | 250 | Airlock and recovery | Noticeable, smaller than the refund |
| 17 | Tow fee, crew / respawn wait | 11 | 100 / 10 s | Airlock and recovery | Cheaper than a passenger tow |
| 18 | Float ring time | 11 | 45 s | - | Enough for one miss and a second throw |
| 19 | Walk-up fare | 9 | 500 | Pay | More than the bounty |
| 20 | Stowaway buy chance (hidden) | 9 | 80% | - | Every offer is a gamble |
| 21 | Stowaway bounty (refused the offer) / without an offer | 9 | 200 / 100 | Bonuses | A small consolation prize, less than the walk-up fare |
| 22 | Airlock recharge fee per cycle in a mission | 9 | 100, 250, 500, 1000 | Airlock and recovery | The first barely registers, the fourth hurts |
| 23 | Wrongful jettison penalty (plus fare refunded) / after a rescue | 9 | 500 / 150 | Passengers | Clearly worse than missing a stowaway |
| 24 | Missed stowaway security fine | 8 | 400 | Passengers | Worse than the time a check takes |
| 25 | Witness mood hit per jettison | 9 | -15, stacking | - | The cabin is watching |
| 26 | Solo scaling for passenger runs | 7 | timers x1.25 (existing), same count and pay | - | Same rule as cargo (Economy.md) |

**Rules the numbers must keep (check them in the sim):**
1. **No jettison is ever profitable** (Jake's call): any chain of jettisons and rescues, of any person (passenger,
   stowaway, crew), in any order, ends below doing nothing. The only jettison that nets above zero on its own is the
   bounty for a stowaway who refused a ticket, after the first recharge fee, and it is less than the walk-up fare.
2. **No rescue farming:** a passenger who is unbelted on purpose, ejected by the blowout and rescued still pays less
   than one who stayed belted (fare x mood loss from the ejection and the witnesses' mood loss together exceed the
   passenger rescue bonus). Crews cannot trigger the blowout; the skipped-latch door pop is tagged Consequence and pays
   no bonus.
3. **Crew rescue bonus < passenger rescue bonus**, once per person per mission. The sim also checks that a crew who all
   stand by the door at the blowout on purpose and get rescued does not out-earn a crew who held handles (luggage lost
   through the open door and passenger mood should cover it; if it does not, cut the crew bonus).
4. **Order a crew should learn**, best to worst: belted and happy > unbelted but fine > thrown from the seat > towed or
   fetched by the tug > left at the gate.
5. A passenger run pays about the same as a cargo run with a clean crew, so neither run type is the "right" one.

## UI needed

Prefer diegetic UI. Debug HUD lines are compiled out of Shipping.
- **Stage 7:** departure board (BOARDING, FINAL CALL, DEPARTED), FASTEN SEAT BELTS sign, debug name and belt text over
  heads, HUD lines (stage 7 section), prompts, passenger lines on the results screen.
- **Stage 12:** face icon and want bubble over each head, call-button lamp, seat belt sign toggle, mood on the results.
- **Stage 13:** aboard counter over the door, recall horn button, lounge signs, `ABOARD 3/4` HUD fallback.
- **Stage 11:** SEAL WARNING lamp, float ring deflation on the person, an edge-of-screen arrow toward anyone outside,
  ring time on the HUD.
- **Stages 8-9:** boarding pass close-up, clipboard text, verified tick, airlock seal lamp, air gauge, Express
  Disembarkation sign.

## Content needed (all stages)

art-director writes the briefs (stage by stage) in `Docs/Art/`; pipeline-artist builds; editor-operator places.
- **Models:** passenger body and outfits, cabin seat with belt, three bags, departure board, bag drop mat, luggage rack,
  seat belt sign, Gibby Fizz dispenser and cup, call-button lamp, lounge set (telescopes, vending machines, photo booth,
  Gibby cut-out, benches, STAFF ONLY door, window card), recall horn, aboard counter, grab handles, bubble helmet,
  float ring, life ring and reel, SEAL WARNING lamp, tug silhouette, ticket punch, clipboard, boarding pass, toilet
  cubicle, suitcase with legs, airlock room with wheel door, guarded lever and gauge, ticket book.
- **Icons:** five mood faces, want bubbles (Drink, Calm, Stretch), verified tick.
- **Animations (placeholder mocap first):** walk, hurry, sit, idle seated, rattle, stumble, knocked down and get up,
  thrown from the seat, held-hand walk, carried, complain, asleep, telescope, vending machine, pose, float and wave,
  bolt (stowaway), thinking then pay or refuse.
- **Sounds:** belt click, boarding chime and PAs, flip-board clatter, passenger lines and grumbles, "oof", call-button
  ding, cup fizz, recall horn, snoring, seal hiss, blowout pop and wind, life ring splash-less "whump", reel ratchet, tug
  honk, ticket punch, toilet door rattle, airlock wheel, the Express Disembarkation jingle and *fwoomp*, Gibby's "Thank
  you for flying with us!".
- **Text:** passenger names, PA lines, results gag lines and reviews, ticket gags.

## Build stages (one PR each, in this order)

Each stage tests on its own in 2-player PIE. editor-operator wires and tests each; reviewer-qa reviews and updates
`Docs/Mechanics.md`; art-director reviews visuals.

| PR | Stage | Owners | Testable alone because |
| --- | --- | --- | --- |
| 1 | **7. Passenger boarding** (7a passenger pawn, seats, belts, lead and carry; 7b manifest, bags, board, left behind, SEAT BELTS, reactions, fares; 7c physics hooks; 7d level) | gameplay-coder (7a, 7b), physics-netcode (7c), editor-operator (7d), pipeline-artist (content), economy-designer (numbers) | A full passenger run already reaches Payout through the placeholder phases |
| 2 | **12. Moods** (12a meter, icons, flight-event deltas; 12b Drink, Calm, restless, Furious, sign toggle; 12c mood to pay) | gameplay-coder, pipeline-artist (icons, dispenser), economy-designer (bands) | Needs only stage 7 |
| 3 | **13. Shore leave and round-up** (13a lounge set and free time; 13b horn, behaviours, counter, depart rule, tug fetch; 13c pump opens at shore leave) | gameplay-coder, editor-operator (lounge, NavMesh), art-director and pipeline-artist (lounge props), economy-designer | Needs stage 7; uses mood if stage 12 is in, works without it |
| 4 | **11. Blowout and rescue** (11a outside state, cause tag, timers, tug, respawn, fees; 11b blowout pull, pawn wall rule, handles, floating; 11c life ring tether and reel) | gameplay-coder (11a), physics-netcode (11b, 11c), pipeline-artist, art-director (tone), economy-designer | Needs stage 7; `EventBlowout` and `PaxEject` start every test |
| 5 | **8. Ticket check and one stowaway** | gameplay-coder, pipeline-artist, economy-designer | Needs stage 7 |
| 6 | **9. Ticket offer, airlock, Express Disembarkation, faulty interlock, no-farming rules** | gameplay-coder, physics-netcode (airlock pull), pipeline-artist, art-director (tone review), economy-designer (sim) | Needs stages 8 and 11 |

**Must:** stages 7, 12, 13 and the tug half of 11. **Should:** the rest of 11, stages 8 and 9. **Could:** the
cosmetic client ragdoll, the tour flag, a second event, fake tickets, crate stowaways, lock-in-closet.

**Smallest version worth playtesting:** stage 7 with 4 passengers, belts and the launch tumble, in
`Lvl_PassengerRun`. If "carry the bags, steer people by the hand, buckle everyone before the clock, and watch the one
you forgot fly out of his seat" is funny with two players, passengers work; everything after it is more jobs for the
same hands.

## Code and docs that disagree (found while writing this spec)

- `UMissionTemplate::MakeDefaultPhases(Passenger)` gives Cruise and In-flight Events no auto-advance and Ticket Check
  no timer, so a passenger run today sits in Ticket Check until `MissionNext`. Stage 7 sets the auto-advances.
- MissionFlow's table puts the ticket check on cargo runs ("crate inspection") and skips Cruise; the code does the
  reverse for cargo (already a known limit in `Docs/Mechanics.md`). Passenger runs have both, which matches.
- Vision ("NPC passengers": "each one is a physics body, a ragdoll-ish, wobbly character") and MissionFlow (passengers
  "ragdoll-ish") describe passengers as physics bodies. This spec makes them server-driven characters with physical
  reactions (Design call 1). Vision should be updated if Jake agrees.
- Mood bands: MissionFlow section 5 has four (Delighted, Fine, Grumpy, Furious); `Docs/ArtStyle.md` has five (Happy,
  Fine, Uneasy, Upset, Furious) with colours. This spec uses ArtStyle's five.
- `Docs/Economy.md` and `Docs/RefuelPayout_Plan.md` say milestone 4 adds the company bank, upgrades and reputation;
  `Docs/Roadmap.md` puts the reward loop (cosmetics, upgrades) in milestone 5 and milestone 4 is passenger runs. This
  spec keeps persistent money and reputation out of milestone 4; the main session should settle which doc is right.
- MissionFlow 8b charges "a fee for each passenger not yet aboard" when the shore-leave timer runs out; this spec uses
  the one-off phase fee plus a per-passenger mood hit (Design call 15), as stage 4 did for crates.
- MissionFlow 4a lists "a popped cargo door" among the events that earn a rescue bonus. This spec splits it: the
  random blowout pays, the stage 3 skipped-latch door pop does not (Design call 18). Jake should confirm.
- `UCargoManifestComponent` gives passenger runs an empty manifest; stage 7 changes it to carry bags.
- `AShipInteriorVolume` never moves characters (players are never pushed); passengers need a new server event from it.
- `ULaunchSequenceComponent`'s ground crew sweep, shuttle and doorway clearing read `PlayerArray` only, so they ignore
  passengers today (good), but nothing removes or nudges passengers at lift-off yet.

## Design calls made

All decided by Claude while Jake was away (16 Dec 2026). One line of reason each.

1. **Passengers are server-driven characters, not physics bodies.** Ragdolls in co-op are the desync storm the crate
   work already fought; a capsule replicates cleanly, and reactions keep the comedy.
2. **4 passengers in the first contract, 6 seats, each with a name and an id.** A handful you know by name makes
   "where is Mr. Vandersnoot?" possible; a crowd would not.
3. **Grab takes a passenger's hand; Throw while leading picks them up; nobody is ever thrown.** No new inputs, and
   carrying (not throwing) people keeps the tone light.
4. **Only crew can buckle belts** (the patented crew-key belt). Keeps buckling a job in every phase.
5. **Bags are cargo items on the existing manifest, already on the BAG DROP mat.** Reuses grab, carry, aboard, forfeit,
   overboard and dents with no new system.
6. **The cabin is the front of the hold in a new test level, `Lvl_PassengerRun`, copied from `Lvl_CargoRun`.** The cargo
   level stays a clean regression level; one ship again at mixed runs.
7. **Passengers walk in one at a time and two of them dawdle or sit wrong.** Slow, dumb passengers are the job;
   without that boarding is just "press Ready".
8. **Left-behind passengers are judged by capsule centre inside the ship at Boarding close**, like crates.
9. **A SEAT BELTS pre-flight item** with a per-passenger "thrown from seat" consequence. Belts fit the existing
   signed-vs-true checklist exactly.
10. **Unbelted passengers are thrown at launch and the docking clunk, then stand complaining until re-seated.** Each
    tumble creates a job instead of fixing itself.
11. **Moods move ahead of shore leave and rescue** (stage 12 second) and use the ArtStyle's five bands. Moods turn
    every later stage into money.
12. **Two wants for milestone 4: Drink (a cup from a dispenser) and Calm (hold Use).** Smallest service that needs
    walking and hands; the galley cart and coffee slip to milestone 5.
13. **The first attraction is Gibby's Starview Lounge at the depot.** Reuses docking, the depot and refuel; the Moon
    comes later.
14. **The pump opens when shore leave starts**, so one player refuels while the other watches the lounge.
15. **Shore leave timer: the one-off fee plus a per-passenger "Late back" mood hit**, not a fee per passenger. Mirrors
    the crate Late stamp.
16. **The crew can recall early (mood cost) and depart with someone missing (tug fetch, refund).** Soft timers, nobody
    lost for good.
17. **Shore leave ends by itself when everyone is aboard; the launch key departs from Shore Leave or Refuel.** One
    button ends every run.
18. **The rescue bonus pays only for the random blowout (cause `Event`); the skipped-latch door pop is a
    `Consequence` and pays none.** Otherwise a crew could skip the latch and unbelt people to farm bonuses.
19. **The first in-flight event is a cabin door blowout that reuses the stage 3 door pop and draft.** The cheapest
    event that can put people outside.
20. **Grab handles (continuous Use) protect the crew from the blowout;** jump seats are a Should.
21. **The life ring reuses the fuel hose tether and a continuous-hold reel.** No physics rope, no new replicated
    bodies.
22. **Anyone still outside at Arrival is collected by the tug at once.** Nobody is floating when the depot appears.
23. **Stage order 7, 12, 13, 11, 8, 9** (shore leave before the rescue). See "Why this order".
24. **Persistent money, reputation, reviews that count, mixed runs, the Moon, the galley cart and the net gun are out of
    milestone 4.** Keeps milestone 4 about passengers.

### Calls from the economy pass (main session, 16 Dec 2026)

- Stage 7 numbers replaced by `Docs/Economy.md` "Passenger runs": fare 775, left at the gate 500, lost luggage 300/350/400 (overboard 350/400/450), thrown from seat 200. The tables above still show the original placeholders; Economy.md and `Data/Milestone4_Passengers.csv` win.
- New "spacewalk report" fee (150, anyone who goes outside, any cause, once per person per mission, never stowaways), with rescue bonuses 125 passenger / 50 crew. Reason: the only way "jettisoning never profits" holds on money alone.
- The cabin door blowout (stage 11) rolls on about half of passenger runs, not every run. Reason: a sloppy crew otherwise earns far less on passenger runs than on cargo (sim: 579 vs 1310).
- Passenger looks are fixed per roster entry (art brief), not random. Reason: players learn who is who, and no dark-on-dark rolls.
- The LUGGAGE rack zone is Signal Blue (an objective), not Hi-Vis (which means grab or use).
- Bank, upgrades and reputation stay in milestone 5.
- Stage 12: Cruise on passenger runs lasts 120 s (set on `DA_Mission_Passenger`), not 45 s. Reason: wants roll every 30-50 s, so 45 s gave about one want per passenger and let open wants time out at Arrival. Cargo runs keep 45 s.
- Stage 12 coder calls accepted: want chance 75% per roll, Stretch 40% of rolls for belted passengers, unasked-drink bonus capped at +3 per run, Furious passengers roll no wants, passengers walk back to their seat under the lit sign only from Ticket Check on.
- Stage 12 economy recheck (16 Dec 2026): with 120 s Cruise, Cruise service is worth only about 40-170 per run to a clean crew (sign on all Cruise wins 10% of runs vs the 25% limit). Call: smooth-flight mood ticks don't count for a passenger with an open want, so ignoring wants costs more. This goes in with the stage 13 code batch; the sim gets the same rule then.
- Stage 12 art review follow-ups go in the stage 13 code batch: cap the mood/want icons at 90 px tall at 1080p (shrink together when closer than ~3.5 m, no fade); solid brushes on the results CONTINUE button; and the cockpit repeater lens shows the switch position (lit when the switch is ON, even while docked), so the pilot always gets feedback. The cabin sign itself still lights only in flight. Also: the lit call lamp clips to white under the cabin's auto exposure (shape still tells it apart from the belt lamp, so play isn't blocked); pipeline-artist adds EyeAdaptationInverse to the sign-glow emissive, as M_PaxIcon does, then re-shoot. physics-netcode checks why racked bags dent on a normal gyro-on launch.
- Sloppy crews earn less on passenger runs than on cargo runs (about 924 vs 1,310 for 2 players): accepted. Passenger runs pay more for careful crews and punish sloppy ones; cargo stays the forgiving contract. Revisit if playtests say otherwise.
- Bags dented at launch on a gyro-off run cost their owner -8 even when racked: intended, the rough ride is the crew's fault.
- The blowout rolls on about half of passenger runs (the earlier call stands); the stage 11 "every passenger run" schedule and the sim follow this when stage 11 is built, with a blowout chance setting in the sim.

## Open questions for Jake

1. **Passengers per flight** (Vision question 1): this spec uses a handful (4-6) you know by name. Right, or do you
   want crowds later?
2. **Passengers as characters, not ragdolls:** fine with physical reactions (thrown from seats, knocked down,
   floating) instead of full ragdoll bodies? A cosmetic ragdoll can be added on top.
3. **The skipped-latch door pop pays no rescue bonus** (only random events do). This narrows "a popped cargo door" in
   your rescue rule; OK?
4. **Shore leave length and leaving early** (Vision question 10): 90 s of free time, the crew may sound the horn early
   and may depart with someone missing (tug fetch). Good?
5. **The first attraction is a lounge at the depot.** Or would you rather the first passenger run goes to the Moon's
   Lunar Bounce House (a bigger build: landing, low gravity)?
6. **Only crew can buckle belts.** Funny and keeps the job, but passengers never buckle themselves, ever. OK?
7. **Bank and reputation:** in milestone 4 or 5? (The docs disagree; see above.)
