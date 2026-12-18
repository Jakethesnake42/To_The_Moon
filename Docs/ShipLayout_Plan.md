# Ship Layout Plan (the redesign: one rear door, the hold is the airlock, a cockpit for two, a pointed nose)

**Status (17 Dec 2026): spec only, nothing built.** Owner: game-designer. This is a layout pass on the shuttle that every
level and every 4F system sits in. It goes in **before the F6a PR ships** (F6a is written but not yet merged; its PR is
held until this layout is in). The roof pillbox blaster (section 11) is a later ship upgrade, after milestone 4F.

Decisions are marked **[Jake, 17 Dec 2026]**. Every other call here was made by Claude and is marked
**[Claude, 17 Dec 2026]**; change any. Sizes are rough targets for art-director and pipeline-artist; the forces and
tuning are physics-netcode's, the money is economy-designer's.

Read with: `Docs/EVA_Plan.md` (F6a as built), `Docs/ShipFlightDamage_Plan.md` (zones, F1 deck, F4 hits, F5 repairs),
`Docs/PreflightChecks_Plan.md` (the cargo door check), `Docs/PassengerRuns_Plan.md` (stage 9 lever, stage 11 blowout),
`Docs/MixedRuns_Plan.md` (the one-ship level), `Docs/Art/EVA_Brief.md` section 10, `Docs/Art/FlightDeck_Brief.md`,
`Docs/Art/DamageZones_Brief.md` sections "The level layout" and 9.

## What Jake asked for [Jake, 17 Dec 2026]

1. **One door at the back, not a cargo door plus a side airlock.** The airlock entrance and exit is the rear door, so
   the ship is symmetrical. The pre-flight checks on securing the door stay. (The port airlock blister also blocked the
   cargo door's buttons and lever.)
2. **The hold is the airlock.** The rear cargo door is the outer hatch, the door from the hold forward into the ship is
   the inner door, and cycling vents the hold. (Proposed by the main session, confirmed by Jake: "Yes I like this idea
   let's do it".)
3. **Two thrusters at the back, under the wings**, instead of pods on the wingtips.
4. **Bigger windows you can really see out of.**
5. **The cockpit is its own room with a copilot chair.** The pilot dashboard stays mostly the same, widened for two.
6. **A pointed cone nose like the classic NASA shuttles**, with a slanted windshield instead of a flat window.
7. **Later, a ship upgrade:** a small glass dome on the roof (a pillbox). A player presses E, snaps into it and shoots
   asteroids to help the flight.

Rejected alternative (for the record): a small airlock room just inside the rear door (a vestibule). It kept cargo safe but
put a second cargo-sized door in the loading path and cost 2 m of hold. Jake chose the hold-as-airlock.

## Goal and player fantasy

"It's a real little spaceship." The shuttle should read at a glance from outside (a cream dart with a pointed nose, two
engines at the back and one big door between them) and from inside (cockpit up front, passengers in the middle, cargo at
the back, and one door to the stars). The changes buy three kinds of fun:
- **The hold becomes a place where things happen.** Going outside now means emptying the hold of people, sealing the
  inner door and watching the big rear door swing open on the stars, with the crates still in there. A pilot who guns the
  throttle with the door open watches the unstrapped crate slide out of the back.
- **The cockpit becomes a two-person job.** One flies, one reads the radar, the board and the lamps and shouts. The
  spotter role the docs keep promising finally has a chair.
- **Windows make the outside part of the inside.** Passengers watch rocks go by, the crew sees the smoking engine from
  the hold, and the spacewalker waves at the cabin.

## 1. The layout, nose to tail

### Frame and what stays where it is

Hull frame (HF, as in `Docs/Art/EVA_Brief.md`): cm, origin at the aft bulkhead's outer face on the centre line at floor
level, **+X toward the nose**, +Y to starboard, +Z up. World = (HF Y, -400 - HF X, HF Z + 35) in both test levels.

**The aft end does not move [Claude, 17 Dec 2026].** The aft bulkhead, the rear door opening (180 x 230), the door
controls, the fuel port and the junction box keep their world positions (aft face at world y -400). So the home dock,
the depot berth, the fuel hose and the dock-side placements are untouched. The ship grows **forward** instead.

### The rooms

| # | Section | HF X (cm) | Size inside (L x W x H, cm) | What it is |
| --- | --- | --- | --- | --- |
| 1 | **Nose cone** | 2,000 to tip at about 2,550 | - (no room; the cockpit reaches into it) | A pointed ogive cone, tip a little below the centre line (shuttle droop). The slanted windshield sits on its upper slope |
| 2 | **Cockpit** | 1,815 to about 2,250 (the console front) | about 430 x 400 at the door, narrowing to about 280 at the console x 260 under the glass | Its own room: pilot seat (port) and copilot seat (starboard), the widened console, the Hull Status Board overhead, the cockpit door aft |
| 3 | **Bulkhead B** (the cockpit door) | 1,800 to 1,815 | door 100 W x 200 H clear, on the centre line | A plain sliding door with a round porthole; not a pressure door |
| 4 | **Cabin** | 1,230 to 1,800 | 570 x 400 x 340 (bays 1,300, 1,500, 1,700) | Passenger seats (passenger level), luggage rack, repair locker, FORE extinguisher, the EVA station and the reel on its aft wall, crew spawn point. On cargo runs it is the empty crew cabin |
| 5 | **Bulkhead A** (the inner door) | 1,200 to 1,230, where the F1 nose wall stands today (world y -1,600) | inner wheel door 110 W x 200 H clear (round-ended), on the centre line | The pressure bulkhead between cabin and hold. Its cabin face carries the EVA station, the CYCLE twin, the docking station (F7), a viewing window into the hold and (place to be re-picked) the stage 9 lever |
| 6 | **Hold = the airlock** | 15 to 1,200 (today's whole tube) | 1,185 x 400 x 340 (bays 100 to 1,100, as built) | Cargo, tie-downs, cart bay, READY button, the plate rack and outside tool board, the D-rings, the CYCLE panel by the door |
| 7 | **Aft bulkhead and rear door** | 0 to 15 | door opening 180 x 230 (as today) | The cargo door and the outer hatch, one sliding leaf (`AHoldDoor`) |

Overall: about **26 m** from the engine nozzles to the nose tip (today about 15 m), 4.4 m wide at the hull, about 9.5 m
across the wings. The nose tip lands near world y -2,950; editor-operator checks nothing in the levels sits there. The
interior tube keeps today's profile (4 m wide, walls straight to 1.4 m, then the arc to the 3.4 m crown); art-director
may raise the straight wall to 1.5 m for the bigger portholes (section 4).

**Why these sizes [Claude, 17 Dec 2026]:**
- **Hold 11.85 m, today's whole tube, untouched:** cargo runs are a core loop. The manifests, the six tie-down points,
  the cart bay, the pre-flight checks, the refuel layout and the economy numbers all assume today's hold, so it keeps
  its length and every placement in it. The ship grows forward to fit the cabin and the cockpit instead.
- **Cabin 5.7 m:** three rows of two seats at 1 m pitch take 3 m; the luggage rack, the repair locker and (stage 8) the
  toilet cubicle take the rest.
- **Cockpit about 4 m of floor:** two seats side by side, a standing crew member between and behind them, the door.
- **The same shell in both test levels:** `Lvl_CargoRun` gets the cabin too (empty, the crew's space) and
  `Lvl_PassengerRun` gets the full hold. This replaces the "cargo-only ship" idea (flight deck straight into the hold) so
  the cabin damage zones stay in a real cabin and mixed runs (`Lvl_Shuttle`) are a copy, not a merge.

### Inside, room by room (placement guide for editor-operator; move items along a wall if they clash, never between rooms)

**Hold (the airlock)**
- Aft bulkhead, inner face: the rear door in the middle; **port of it** the door button, latch lever and CARGO DOOR
  check (as built: x -122 to -170, no longer blocked); **starboard of it** the engine bay panel and junction box (as built).
- Door frame: **D-ring 1 on the port jamb, D-ring 2 on the starboard jamb**, both at 1.35 m (symmetrical; one per suit).
- Port hull wall, bay 100: the **CYCLE panel** (within 1.5 m of the door frame, readable from both D-rings), the hull
  plate rack and the outside tool board above it.
- Starboard hull wall, bay 100: the READY button (as built, (200, -445, 145)) and the **AFT extinguisher**.
- Everything cargo stays as built: the six tie-downs (x +-80 at world y -650, -950, -1,250), Check_Straps (-199, -950),
  Check_Cart (199, -1,180), the CartBay (199, -1,235).
- **The Hold zone panel moves forward** from port bay 300 to **port bay 1,100** (world (-200, -1,500), just aft of
  bulkhead A) **[Claude, 17 Dec 2026]**, so one repair locker in the cabin still meets F5's 8 m welder rule for every hole.
  Its popped tie-down becomes the nearest one, port at world (-80, -1,250).
- Portholes on both sides of every bay (the airlock room no longer eats one).
- Ceiling: two vent grilles for the cycle hiss, the tether conduit from bulkhead A along the crown to the door frame.

**Bulkhead A, cabin face (the "door to the stars")**
- The inner wheel door on the centre line, seal lamps above it on both faces.
- **Port of the door: the EVA station** (suit locker with suits 1 and 2, reel 1 and reel 2 on its ends). The reels must
  be on the pressurised side: whoever minds the reel stays in the cabin while the hold is vacuum.
- **Starboard of the door:** the CYCLE twin, and outboard of it the **docking station** (Jake, 18 Dec 2026: the rear
  camera monitor, dials, stick and lever that back the ship into the station; `Docs/ShipFlightDamage_Plan.md`, "F7 spec:
  docking from the docking station"). It takes the spot reserved here for the stage 9 Express Disembarkation lever; stage
  9's spec re-picks the lever's place.
- **A viewing window** (round, about 70 cm) above the EVA station, so the reel operator sees down the hold to the door.
  The door's own porthole is the second view.

**Cabin**
- Passenger level: three rows of two seats, x +-100, centre aisle (as built, moved forward into bays 1,300-1,700), the
  FASTEN SEAT BELTS sign and lamp, the SEAT BELTS check.
- **LUGGAGE rack moves into the cabin** (aft starboard corner, bay 1,300) **[Claude, 17 Dec 2026]**: bags are cargo
  items, and a rack in the hold would sit in the airlock every time someone goes out.
- **Repair locker:** starboard wall, mid-cabin (bay 1,500, world y -1,900), keeping the F5 rule (every hole point within
  8 m in a straight line of the welder outlet: the Hold hole at bay 1,100 is about 4 m away, the cabin holes 2 m, the
  windshield about 7.5 m). Seats leave that bay's wall clear.
- **FORE extinguisher:** on bulkhead B by the cockpit door (port side).
- **CrewQuarters spawn point:** the cabin aisle by bulkhead B. **Never in the hold** (it can be vacuum).
- Reserved: the stage 8 toilet cubicle (port, bay 1,700); the pillbox ladder and ceiling hatch (crown, bay 1,500, see
  section 11).

**Cockpit**
- Pilot seat on the port side, copilot seat on the starboard side, both facing the nose, about 110 cm apart centre to
  centre.
- The console and the Hull Status Board: section 2.
- The cockpit door aft, with its porthole (passengers peek in; the "cockpit door" dawdle point stays).

### Outside

- **Symmetrical.** No blister. The rear door is the only way in or out: a hazard-striped ring round its frame and an
  **AIRLOCK / CARGO** stencil above it (the "home" landmark the blister used to be). The airlock's "bolted on" joke moves
  to the door: a rough row of chrome rivets round the frame and a small **NOW WITH AIRLOCK!** decal.
- **Wings** moved aft: delta wings with the root along the belly chine from about X 150 to 850, the tip at Y +-450.
  Roots below the porthole line, as before.
- **Two engines ("thrusters") at the back, under the wings** [Jake, 17 Dec 2026]: one pod under each wing near the
  trailing edge, at about Y +-310, hanging on a short pylon, nozzle mouth just behind the aft face (about X -80). Bigger
  than the old wingtip pods because they are the main engines now: about 240 long, radius 40. They keep the F6b "bend
  back and bolt" job (the pod turns about a kink in its pylon).
- **No centre engine bell** above the door **[Claude, 17 Dec 2026]**: the two pods are the engines. The EngineBay zone's
  outside face is its access plate on the aft face (starboard of the door, as built) and the `bScorched` look goes there.
  (Open question 1.)
- **Tail fin** on the crown at the tail (X 0 to 400), as built.
- **Antenna mast moves aft to the spine over the hold** (about X 450, ahead of the fin) **[Claude, 17 Dec 2026]**, so it
  is not in the pillbox's forward view and is a short climb from the door.
- **Pillbox mount reserved now:** a round capped plate on the crown over the cabin (X 1,500, about r 80) with a **FUTURE
  OPTION** stencil, and a matching ceiling hatch inside. The roof never needs a second rebuild for the upgrade.
- **Nose:** a pointed cone, the windshield on its upper slope (section 3); the fleet number **GS-112** either side of it.
- **Portholes:** chrome rings on both flanks at every bay, see-through (section 4).

### Grab rails and reach

Every job point stays within 60 cm of a rail. The reach rule keeps its 3 m of slack but grows with the line: **the
tether goes from 25 m to 30 m** (`TetherLengthCm`, physics-netcode's tuning) and every outside job point must be within
**27 m of rail path from its D-ring** **[Claude, 17 Dec 2026]**. The new network is symmetrical:
- A ring round the rear door frame (both D-rings start on it).
- Short spurs from the door ring to each engine pod (about 3 m).
- A rail up each side of the aft face to a **flank line** on each side at about Z 250, running forward to the cone.
- A **crown line** from the top of the aft face over the antenna mast and the pillbox mount to the cockpit roof.
- A ring round the cone base and a short spur up each side of the windshield.

Rough path lengths from a D-ring: pods 3 m, engine bay plate 2 m, antenna 6 m, Hold zone plate about 13 m, cabin zone
plates about 17 m, pillbox mount about 17 m, windshield about 26 m. That is past the old 22 m, so the longer line is
part of the layout pass, not a fallback.

**Why a 30 m line and not a second clip ring part-way [Claude, 17 Dec 2026]:** it is one number. A ring outside has no
reel, so nobody inside could crank that spacewalker in. And moving between rings means unclipping outside, which
EVA_Plan call 11 counts as adrift (the spacewalk report), so it would need a new "clip on before you unclip" rule. The
cost of the longer line: a shaken-off spacewalker yo-yos further out, a crank reel-in from the end takes 20 s (was
about 17 s) and a self-reel 50 s (was about 42 s). The 60 m adrift tug limit is unchanged. **Fallback:** if the
windshield still comes out over 27 m when built, shorten the cone or the cockpit first; a second clip ring with a
clip-before-unclip rule is the last resort.

## 2. The cockpit and the copilot seat

### The console [Jake, 17 Dec 2026: mostly the same, widened for two]

The F1 console keeps its look and its controls; it is rebuilt wider (about 260 cm) to sit under the slanted glass:
- **Pilot's half (port), unchanged in layout:** the hood row of hull dial, speed dial, course ball and fuel dial; the
  yoke; the left wing with the launch key, gyro toggle and seat belt switch and plate. The pilot's eye point moves from the
  centre line to the port seat; every F1 sightline is checked again from there.
- **Centre pedestal (between the seats, both reach it):** the **throttle lever** (the pilot's right hand, as now), the
  **AUTO button** (moved from left of the yoke, so both seats and anyone standing between them reach it), the **radar
  scope** with its RANGE knob, and the **threat bar** on the glare shield above it. The radar is about 30 degrees to the
  pilot's right, as today.
- **Copilot's half (starboard):** the **CREW OUT / ADRIFT bar** (moves here from left of centre; the pilot still sees
  it), and a **door and air panel** (Should, see below). Blank plates for the later jobs.
- **Hull Status Board:** hangs from the cockpit ceiling above the centre post of the windshield, tilted down, readable
  from both seats and from the cockpit door.

### The copilot seat: now (Must, built in this pass)

The copilot uses only systems that already exist. The job is "eyes and hands for the pilot":
- **Sit:** Use on the copilot seat. Same rules as the pilot seat (held in place, camera at the seat's eye point, look
  limits, Space or Use on a non-control to get up, the server gets you up if pushed 60 cm away). It never takes the nav
  controls. One person per seat.
- **Radar:** turn the RANGE knob (FAR and NEAR), read the threat bar, call out the rocks: "Two left, one high!"
- **AUTO:** press AUTO from the seat so the pilot can leave, or to steady the ship for a spacewalker.
- **Hull Status Board:** call damage to the crew: "Hole in the cabin, port side!"
- **CREW OUT / ADRIFT:** watch the spacewalkers and shout "Brace!" when the threat bar goes red.
- **Copilot panel line** on the HUD (seated copilot only): the pilot panel's status line, read-only (AUTO, speed, fuel,
  hull, CREW OUTSIDE), so the copilot reads what the pilot reads.

That is deliberately small: it makes the seat worth sitting in during an asteroid field and an EVA, and costs one seat
class and a panel line.

**Should (in this pass if cheap):**
- **Door and air panel** on the copilot's half: REAR DOOR (shut and latched / shut / open), INNER DOOR (sealed / open),
  HOLD (air / cycling / vacuum), LOOSE CARGO (lit while anything loose is in the hold). Lamps only, from replicated state.
  It makes the hold-as-airlock readable from the front of the ship.
- **Shared throttle:** the seated copilot may move the throttle lever too (it is on the pedestal). Pilot steers, copilot
  works the speed in the docking approach.

**Later (after 4F, each its own small spec):**
- **F7 docking callouts:** the copilot calls the speed into the approach gate ("too fast!"). The final back-in is flown
  from the docking station by the airlock, not the cockpit (F7 spec, 18 Dec 2026).
- **The PA microphone:** the copilot makes announcements to the cabin (a mood lever for economy-designer).
- **Hull camera monitor** for EVA (the EVA_Plan open question; still "no" for now: the shouting is the game).
- **Dual controls (Could):** a second yoke on the copilot's side and an "I have control" handover, so the seats can swap
  without getting up.

### The cockpit door

A plain sliding door (crew Use to open or close, 0.6 s, kinematic like the cargo door leaf), not a pressure door, open
at mission start **[Claude, 17 Dec 2026]**. Passengers cannot open it: a closed door blocks their path, and a dawdling
passenger knocks on it. With the door shut the cockpit cannot see the cabin, so the Hull Status Board and the shouting
matter more. **Could:** a LOCK button on the console ("Pilot can lock doors from the bridge", Vision event 5).

## 3. The nose and the slanted windshield [Jake, 17 Dec 2026]

- **Shape:** a pointed ogive cone from the cockpit's tube section (X 2,000) to a tip at about X 2,550, the tip a little
  below the centre line. No flat nose wall any more.
- **Windshield:** a wrap-round set of panes on the cone's upper slope, slanted back about 50 degrees from vertical: **two
  front panes** (pilot's and copilot's, about 90 W x 70 H each, either side of a centre post) and **two side panes**
  (about 60 x 50). The pilot looks out of the port front pane, the copilot out of the starboard one. Each side pane gives
  its seat a view sideways and down at the cone.
- The glass keeps `M_Windshield_Glass` and its cartoon glints. Each pane has a thin collision box at the glass.
- **The F7 reticle** is painted on the pilot's front pane (it was the centre pane). Since 18 Dec 2026 it lines up the
  approach gate; the docking itself is backed in from the docking station.
- **Damage (Nose zone):** cracked, shattered, patched and taped overlays are remade for the slanted panes. The F3 "holed
  right pane" becomes the **copilot's front pane** **[Claude, 17 Dec 2026]**: the pilot keeps a clear view, the copilot
  gets the draught in the face. Junk can stick to any front pane. The F5 plate seat (seat cone 55 degrees today) is
  checked again on the slanted glass; the outside rivet seat moves with the pane.
- **Sightline rule:** from each seat's eye point, looking level, the glass fills the upper view; the cone's sides and the
  centre post may frame it but never hide the middle 60 cm of the pilot's pane (where rocks and the approach gate are).

## 4. Windows you can see out of [Jake, 17 Dec 2026]

- **Every porthole is real glass** (the windshield's material), not the opaque `DeepSpaceGlass` disc: hold, cabin and
  the cockpit door. Through them you see the real exterior: stars, planets, the station, the asteroid rocks, the wings,
  the engine pods and spacewalkers.
- **Bigger:** glass about 64 cm across (today about 44), chrome ring about 76 cm, centre about 110 cm above the floor so a
  seated passenger looks straight out and a standing crew member looks out and down at the wing. One per bay per side;
  **Should:** a second porthole in the middle of each cabin bay so every seat row has a window.
- **Viewing window** in bulkhead A (section 1) and the porthole in the inner door: the reel operator watches the hold.
- **Exposure:** the view out must read at the outside's swatch values from inside (art-director's exterior exposure rule
  in the EVA brief applies to porthole views too).
- **What it changes in play:** a spotter at a cabin porthole sees side-on rocks coming; the crew sees "the left engine is
  smoking"; passengers react to near misses they can see (Should: a "look!" mood bark); spacewalkers and passengers wave.
- No new damage zone in this pass: rocks do not crack portholes. (Could later: a cracked porthole as a cabin dent look.)

## 5. The hold is the airlock [Jake, 17 Dec 2026]

### The doors and the panel

- **Outer hatch = the rear cargo door** (`AHoldDoor`, the existing sliding leaf, 180 x 230). On the pad and at the depot
  it is the cargo door and works exactly as today.
- **Inner door = the wheel door in bulkhead A.** Seal and unseal as built (hold Use 2 s). It is **open by default** in
  flight (crew walk through it all the time); it is sealed for an EVA cycle.
- **CYCLE panel** by the rear door and its twin on the cabin face of bulkhead A, as built (one button, SEALED / CYCLING /
  OPEN lamps).
- **One extra lamp on both panels: LOOSE CARGO** (amber, steady) while any unsecured manifest crate, bag, cart or tool
  is inside the hold **[Claude, 17 Dec 2026]**.

### Cycling out (in Flight only, as built)

Refused, as built, with the room box now covering the whole hold: the inner door open; **any unsuited person in the hold**
(crew, passenger or stowaway; the mixed-run passenger who walked aft to fret about their crate blocks it too); any
suited person in the hold not clipped on; any nav mode but Flight.

On a good press: the hold is **pumped down** (5 s, PLACEHOLDER: hiss, the lamps step, frost on the hold portholes), the
door **unlatches and slides open by itself**. The hold is now vacuum.

**No draft on the safe cycle** **[Claude, 17 Dec 2026]**: the air was pumped out first, so nothing is blown out when the
door opens. That is what makes the CYCLE the safe way out.

### Loose cargo: warned, not refused, and not blown out [Claude, 17 Dec 2026]

When CYCLE is pressed with loose things in the hold, the LOOSE CARGO lamp is lit and every player gets a [Ship] line
("2 loose crates in the hold. Strap them or wave goodbye."); the cycle still runs. With the door open, loose things are
**not sucked out** (no air), but the ship's felt motion still moves them: a bank, a throttle push or a rock hit slides a
loose crate, and one that slides out of the open door is lost overboard (existing rule, billed at its declared value).

Why warned rather than refused or silently allowed:
- **Refused** would block EVA on any cargo run with one loose thing in the hold, including a crate knocked loose by a
  popped tie-down that can't be re-strapped until the rail is bolted. The crew could be locked out of the one job that
  fixes the ship. It also takes away the best story.
- **Allowed silently** makes a free, "safe" button cost a crate with no warning: that reads as a bug.
- **Warned** keeps it fair and turns it into a co-op call: "Strap the heavy one before we open up!" and, once the door is
  open, "Fly gently, the fragile crate is loose!" The danger comes from flying and physics, not from a rule.
- No exploit: nothing in the hold is worth throwing away (lost cargo is billed), and people still block the cycle.

### Cycling in

CYCLE (either panel) closes the door, **latches it** and repressurises (5 s). Then the inner door can be unsealed.
Closing and repressurising is always allowed except while a clipped tether runs out past the door or someone is in the
doorway (as built); an unsuited person in the hold does not block closing (closing is always safe). A cycle-in that
latches the door also fixes a skipped latch check ("fixed in flight").

### The door's own controls in Flight [Claude, 17 Dec 2026]

The CYCLE panels own the rear door in Flight:
- The **door button** can always **close** the door in Flight (closing is always safe: it is the in-flight fix for an
  open or popped door, 2 s against the draft, as built). Opening it with the button in Flight is refused: "[Ship] Use
  CYCLE to open the door in flight."
- The **latch lever** can always latch a shut door; unlatching in Flight is refused.
- On the pad, during the launch window and at the depot, both work as today.

### The pre-flight check stays [Jake, 17 Dec 2026]

The **CARGO DOOR** check is unchanged: shut the door with the button, hold Use on the latch, sign the check. The
consequences are unchanged too: door open at lift-off = open to space; shut but unlatched = it pops in Cruise. What the
new layout adds to the pop: **the inner door decides how bad it is.** With the inner door open (the usual state), the
pop's burst and draft reach the cabin as they do today; with it sealed, only the hold vents.

### Other airlock rules (as built, now in the hold)

- Suits are put on at the EVA station in the cabin, then the spacewalker walks into the hold, seals the inner door (or a
  friend seals it from the cabin), clips on at a D-ring by the rear door and presses CYCLE.
- The hatch plane for `EVA_Float` is the rear door's plane; the tether is measured via the rear door.
- The arrival reel-in and the MissionStart set-down put spacewalkers down **in the hold, by the rear door**.
- Unsealing the inner door still needs air (the door shut and the hold repressurised).
- Nobody suffocates: there is no health. An unsuited person in a hold vented by a pop or the stage 9 lever is handled by
  the draft and the outside system, as today.
- **Could:** a vented hold starves an engine bay fire (out after 3 s of vacuum). Funny and physical ("Fire in the
  engine bay! Vent the hold!"), but it lets the crew skip the depot fire crew fee: economy-designer to check first.
- **Could:** a crate stowaway (MissionFlow "crate stowaways on cargo runs") blocks the cycle as an unsuited person: "Why
  won't it cycle?" is the clue.

## 6. Co-op: 1, 2, 3 and 4 players

| Crew | The ship in play |
| --- | --- |
| **1** | AUTO most of the time. For an EVA: strap the loose crates (or accept the warning), suit up in the cabin, seal the inner door behind you, clip on, cycle, self-reel. The radar is on the centre pedestal, in the pilot's reach. The copilot seat stays empty; nothing needs it. |
| **2** | One flies, one fixes or goes out. In a field, the second player can sit as copilot and call the rocks (the spotter edge F4 already counts on). |
| **3** | Pilot, copilot or reel-minder, and the spacewalker. The reel-minder stands at the EVA station watching through the bulkhead window. |
| **4** | Pilot, copilot, two out on the two suits, or one out and one on the reel. Later, the pillbox gunner is the fourth seat. |

**Join late:** spawn at CrewQuarters in the cabin (never the hold). **Drop:** a seated copilot is got up and the seat
freed (the pilot seat rule); a suited player's suit goes back to the locker (as built).

## 7. Controls

Nothing new for walking players. Seated copilot: mouse to look, Use on a control within reach (AUTO, RANGE knob, later
the throttle), Space to get up. Cockpit door: Use. Pillbox: section 11.

## 8. What it changes in every built system and doc

| System or doc | Today | After the layout pass | Owner |
| --- | --- | --- | --- |
| **Damage zones (F3)** | 8 zones, pivots on the 12 m tube | Same 8 zones, same ids, same states. CabinPort/Starboard move to a cabin bay (bay 1,500 suggested), Hold moves from port bay 300 to port bay 1,100 (the welder rule), EngineBay stays on the aft bulkhead, Nose is the slanted windshield. Zone actors only move | editor-operator |
| **Thrusters L/R** | Pods on the wingtips; board lamps on the tips | Pods under the wings at the tail. Same zone ids, same Broken/bent states, same F6b job. F7's "broken thruster pulls to one side" makes more sense with two aft engines (one side's thrust is missing) | pipeline-artist (pods), editor-operator (job points) |
| **Hull Status Board** | Drawing: bulbous nose, pods on wingtips, mast forward | Redraw: pointed nose, wings aft, pods under the wings at the tail, mast aft on the spine, pillbox mount optional. Move the `Zone_*` sockets to match; mount it from the cockpit ceiling | art-director brief, pipeline-artist |
| **F4 rock hit shape** | One capsule r 3.2 m x 15 m, zone from the angle around the axis plus a per-rock roll on the sides | **A compound shape from the new exterior:** the fuselage (r about 2.3 m, aft face to the cone), the cone, two pod capsules at the tail, the wings as thin boxes. **Zone from the contact point** (F4's `ContactShipCm` already exists): pods: Thruster on that side; from behind: EngineBay; cone and cockpit section: Nose; top: Antenna; side of the hold section or the belly: Hold; side of the cabin section: Cabin on that side; a wing: the Thruster on that side half the time, else Hold. physics-netcode tunes the rule to stay near today's target shares (Nose 25, Antenna 15, Hold 15, each cabin 11, each thruster 9, EngineBay 5 percent) and logs the histogram; economy-designer re-runs the AUTO soak, because a 26 m ship is a bigger target | physics-netcode, economy-designer |
| **F5 repair locker and tools** | Starboard wall y -900; extinguishers aft (y -565) and at the flight deck door (y -1365) | Locker on the cabin's starboard wall, bay 1,500 (the 8 m rule holds with the Hold zone at bay 1,100). AFT extinguisher in the hold by the door (the engine bay fire), FORE on bulkhead B by the cockpit door (the cabin fires). The welder cable is cosmetic and may pass the inner door; sealing the inner door with the welder in the hold is allowed (accepted look) | editor-operator; gameplay-coder for HUD text |
| **F5 HUD text** | "repair locker (starboard, mid-ship)", "Extinguishers: aft wall and flight deck door" | "repair locker (cabin, starboard)", "Extinguishers: by the rear door and by the cockpit door" | gameplay-coder |
| **F5 tie-down rail** | L1 at (-80, -650) | The popped point follows the Hold zone: the port tie-down at (-80, -1,250), set on the zone actor. The tie-downs themselves do not move | editor-operator |
| **F6a `AEvaAirlock`** | Its own room box, outer hatch leaf and inner door in a port-side room | **The room box becomes the hold** (sized by editor-operator over the hold). **The outer hatch becomes the rear cargo door:** the airlock drives `AHoldDoor` (open, close, latch) instead of its own leaf, and owns the door in Flight (section 5). The inner wheel door moves to bulkhead A. New: the LOOSE CARGO check and lamp, the [Ship] warning line | gameplay-coder |
| **F6a CYCLE panels** | One by the outer hatch in the room, a twin on the hold side of the inner door | One in the hold by the rear door, the twin on the cabin face of bulkhead A | editor-operator |
| **F6a suit locker, reels, D-rings** | EVA station in the hold's port bay -700; D-rings in the room by the hatch | EVA station on the cabin face of bulkhead A (the reel must be on the pressurised side). D-rings on the rear door's jambs. The tether conduit runs along the hold's crown | editor-operator; pipeline-artist for the conduit |
| **F6a plate rack and tool board** | In the airlock room | On the hold's port wall by the door | editor-operator |
| **F6a rails and reach** | Rails from a port blister; 22 m reach to the nose ring and the far pod | New symmetrical network (section 1). Tether 25 m to 30 m, reach rule 22 m to 27 m of rail path; windshield about 26 m | editor-operator; physics-netcode (`TetherLengthCm`) |
| **F6a exterior hull** | Built: fuselage, bulbous nose, wings mid-ship, wingtip pods, port blister, centre nozzle, mast forward | Rebuilt: pointed cone, slanted glass, wings aft, pods under the wings, no blister, no centre nozzle, mast aft, pillbox mount plate, hazard ring at the rear door | art-director, pipeline-artist |
| **Felt motion, draft, lost overboard (F2, pre-flight)** | Ship-wide draft toward the door when it is open in flight | **No draft while the hold is vented by CYCLE.** Lost overboard past the door works as today (a crate sliding out goes). Should: a pop or a lever cycle with the inner door **sealed** drafts only the hold | physics-netcode |
| **Pawn wall at the door** | Closes the doorway for pawns after lift-off | Lets **suited** pawns through while the CYCLE has the door open (the EVA exit); stays closed to everyone else (stage 11's burst rule unchanged) | physics-netcode |
| **Air leak (F5)** | A Holed hold zone leaks | No leak from the hold while it is vented (no air) | physics-netcode |
| **Interior and hold volumes** | `AShipInteriorVolume`, hold volume, loose-body guard sized for the 12 m tube | The interior volume grows to cover hold, cabin and cockpit; the manifest's hold volume stays as built (the hold is today's tube); the guard's floor and walls follow the new shell (the cone floor narrows) | editor-operator |
| **F1 pilot seat and console** | One seat on the centre line ("the yoke, course ball and reticle need the pilot in the middle", F1 call) | **Superseded:** pilot seat to port, copilot seat to starboard, a centre pedestal. The `PilotEye` socket, seated look limits and the default -8 degree pitch are re-checked from the port seat | gameplay-coder (copilot seat class or flag, panel line), pipeline-artist (console, seat), editor-operator |
| **F4c radar, threat bar, RANGE knob** | On the pilot's hood row and glare shield | On the centre pedestal and glare shield, same components and sockets on the new console | pipeline-artist (sockets), editor-operator |
| **Passengers stage 7 boarding** | Through the rear door into the front of the hold | Through the rear door, the hold and the inner door into the cabin. NavMesh must pass the 110 cm inner door. The walk to the seats is about 8-9 m longer (the full hold, then the cabin): economy-designer checks the boarding timer | editor-operator, economy-designer |
| **Passengers stage 9 lever** | In the small airlock room (reserved spot on its aft wall) | On the cabin face of bulkhead A (its exact place re-picked in the stage 9 spec: the docking station took the starboard spot). A lever cycle vents the **whole hold** with a burst (no pump-down): everyone and everything loose in the hold goes out. The faulty interlock (inner door not sealed) blows the cabin out through the hold. Stage 9's no-farming rules stand; lost cargo is billed, so the lever is a big, expensive hammer | game-designer (stage 9 spec), economy-designer |
| **Passengers stage 11 blowout** | "Cabin door blowout": the cargo door's seal fails, the draft pulls people in the cabin to the door | Now the **rear door blowout**. With the inner door open, the burst reaches the cabin through the hold, as before. New co-op save: **seal the inner door during the 3 s warning** (a 2 s wheel) and the cabin is safe. economy-designer: fewer ejections when the crew is quick, check the rescue sims | game-designer (stage 11 spec), economy-designer |
| **Mixed runs** | A cargo net between cabin and hold | Bulkhead A with the inner door replaces the net (crates can't cross it; walkers use the door). The net-bulge gag goes; the "rigid bulkhead" upgrade is moot. The hold is now as long as a cargo run's, so the mixed-run cap of 3 crates (set because the cabin took the front of the hold) can go back up: economy-designer's call, not needed for this pass | game-designer (MixedRuns note), economy-designer |
| **Pre-flight CARGO DOOR** | Door button, latch, check on the aft bulkhead, port side | Unchanged, no longer blocked. In Flight the button only closes and the latch only latches (section 5) | gameplay-coder |
| **HUD and PA** | Next step lines name places | Update place names (READY stays "back of the hold, starboard wall"); EVA line "Suit up at the EVA station (cabin, by the hold door)" | gameplay-coder |
| **Test levels** | `Lvl_CargoRun`, `Lvl_PassengerRun` (copies, each with its own ship) | Both rebuilt on the new shell. Build it once in `Lvl_CargoRun` in outliner folders ("Ship", "Hold", "Cabin", "Cockpit", "Exterior", "Rails", "Airlock"), then rebuild the passenger level's ship by copying those folders. `Lvl_CargoBoarding` is left as it is (grab regression only) | editor-operator |

## 9. Physics objects and failure states

| Object | Rough size and mass | What goes wrong (the comedy) |
| --- | --- | --- |
| Rear door leaf (existing) | 180 x 230 kinematic | Left unlatched, it pops in Cruise; opened by CYCLE, it frames the stars while a loose crate creeps toward it |
| Inner wheel door (existing) | 110 x 200 | Someone is always standing in it when it needs sealing; seal it in 2 s during a blowout warning or the cabin empties |
| Cockpit door | 100 x 200 kinematic slider | A passenger knocks on it mid-field; it shoves a rolling cup |
| Crates in a vented hold | as today | Not blown out, but they slide in banks and go out of the open door; the LOOSE CARGO lamp warned you |
| Engine pods | about 240 long, r 40, on a pylon | A hit bends one; the ship pulls to that side (F7) and smokes where the hold portholes can see it |
| Copilot seat | as the pilot seat | Two people fight over who sits; the copilot presses AUTO "to help" mid-dodge |

## 10. Economy hooks (numbers to economy-designer)

- **No new fees or prices in the layout pass.** The safe cycle stays free (Economy decision 3).
- **Lost overboard from the open door** uses the existing declared values. It should feel like "our fault, fair".
- **Check:** the F4 hit shares and hits per field with the bigger ship (AUTO soak); the boarding timer with the longer
  walk; stage 11 rescue sims with the inner-door save; the Could "vacuum puts out the engine bay fire" against the depot
  fire crew fee.

## 11. Later: the roof pillbox asteroid blaster (ship upgrade, after milestone 4F)

**Status: Later (milestone 5, the reward loop).** A stage-level spec. **The full spec is `Docs/Pillbox_Plan.md`
(18 Dec 2026)**, which wins where the two differ (rope ladder, the whole bubble turns, ring bolts, the netcode).
Vision's "dorsal rock-blaster turret" Could and ShipFlightDamage's "Could: dorsal rock-blaster" become this.

**Player fantasy:** "Leave the rocks to me!" One crew member sits in a glass bubble on the roof with a 60s ray-gun
turret, popping rocks before they reach the ship while the pilot dodges what's left.

**How it plays:**
1. In the cabin, a short ladder under the ceiling hatch (crown, bay 1,500). Press E on it: "Man the Rock-Buster". You
   snap up into the gunner's seat; your head is in the dome (the pilot seat's rules: held in place, camera at the dome's
   eye point, Space to drop back down to the cabin floor).
2. Inside the dome: look anywhere above the hull (full turn round, about -5 to +85 degrees up). The fin blocks a slice
   behind; the hull blocks everything below the rim. A mechanical "safety collar" stops the barrels short of the hull.
3. Fire (left mouse): the twin barrels fire fast bolts. **Heat:** a gauge fills with each shot; full = 4 s cooldown with
   a steam hiss into the cabin (PLACEHOLDER).
4. **Small rock:** one hit shatters it. **Medium:** 3 hits break it into 2 small rocks on new paths (which can still hit:
   "you made it worse!"). **Large:** can't be broken; 6 hits nudge its path a little (Should). **Galley junk:** one hit,
   before it sticks to the windshield.
5. Bolts pass through crew outside with a harmless ZAP and a "Hey!" (Could: a shove that breaks an unbraced grip, as a
   prank within limits).

**Co-op:** the gunner sees close and fast; the copilot sees far on the radar and calls "Big one, twelve o'clock, leave it
to the pilot!"; the pilot dodges the large ones the gun can't break. **1 player:** AUTO plus the gunner is a real solo
strategy in a field (AUTO never dodges, the gun clears crossers). **2:** pilot plus gunner. **4:** pilot, copilot,
gunner, one on repairs.

**Ties to the asteroid field (F4):** the field's rocks are generated from the seed and the wake on every machine, and
their positions are a function of time and the nav state, so the server can test a shot against where the rocks were at
the shooter's moment (a cheap rewind). A broken rock becomes a hit record, like a rock that hit the ship; the split
smalls are seeded from the rock's id. Later fields (Bramblewick's debris field) get denser so the gun earns its keep.
physics-netcode owns the shot test, the split and the replication; gameplay-coder the seat, the dome, the heat and the HUD.

**Progression and economy (numbers to economy-designer):** bought from the milestone 5 upgrade shop once unlocked (for
example after the first few asteroid-field runs). It should feel like the first "big toy" upgrade: a few runs of savings,
not one. It cuts the repair bill but must not make a field free: target roughly half of AUTO's hits with a busy gunner
(about 4 down to about 2), and under 1 with pilot, copilot and gunner. No cash per rock in the first version (it would
reward loitering in the field; the late arrival fee is the only brake); the results card shows "Rocks busted: 7". Upgrade
tiers (Could): faster cooling, a second pair of barrels, a "flak" spread.

**Damage:** the dome is not a damage zone in the first version (top hits still go to Antenna). Could: a cracked dome that
blurs the gunner's view.

**Build stages (each testable on its own):**
- **P1:** the dome, ladder, gunner seat, snap in and out, free look, behind a mission template flag `bHasPillbox`
  (before the shop exists). [gameplay-coder; pipeline-artist dome, turret, ladder]
- **P2:** shots, heat, the server shot test, rock shatter and split, replicated hit records. [physics-netcode,
  gameplay-coder]
- **P3:** the upgrade in the shop, its price and unlock. [economy-designer, gameplay-coder]
  **Set 18 Dec 2026** (`Docs/RewardLoop_Plan.md` section 6, stage R3): 7,500 credits, unlocked after 3 runs through
  an asteroid field; fitted in the Hangar by Gibby's Fit-Out Crew; `bHasPillbox` becomes "the company owns `UPG_Pillbox`".

**Smallest version worth playtesting:** P1 + P2 with small rocks only, AUTO through the starter field, one gunner.

## 12. UI needed

- CYCLE panels: the LOOSE CARGO lamp; the [Ship] lines for loose cargo, the door button in Flight and the latch.
- Seated copilot: the read-only panel line. Should: the door and air panel lamps.
- Next step and PA text with the new place names.
- Later: pillbox heat gauge and crosshair, "Rocks busted" results line.

## 13. Content needed (art-director brief first)

- **Brief:** a new `Docs/Art/ShipLayout_Brief.md` with a sketch (plan, side and rear views, as `EVA_Sketch.png`), plus
  short changes to `EVA_Brief.md` (sections 1-3, 6, 7, 9, 10), `FlightDeck_Brief.md` (two seats, pedestal, slanted glass,
  board mount, reticle on the pilot's pane), `DamageZones_Brief.md` (the board drawing, nose overlays, outer hull rule 4)
  and ArtStyle "The shuttle, from the board".
- **Interior:** tube segments for the new lengths, bulkhead A (inner door frame, viewing window, mounts), bulkhead B
  (cockpit door frame, door leaf with porthole), the cockpit shell inside the cone, bigger porthole segment, hold portholes.
- **Cockpit:** the widened console with the centre pedestal, a copilot seat (a sibling of the pilot seat with a "CO" plate),
  the overhead board mount, four windshield panes and their damage overlays.
- **Exterior:** fuselage, pointed cone, wings moved aft, two engine pods with pylons, fin, mast aft, the rear door's hazard
  ring and stencils, bigger see-through porthole rings, the pillbox mount plate; rails re-laid on the new hull.
- **Dropped from F6a's kit:** `SM_ShipExt_AirlockBlister`, `SM_Airlock_Room`, the airlock outer hatch frame and leaf,
  the centre `SM_ShipExt_Nozzle` (keep the files; they go unused).
- **Sounds:** the rear door's cycle uses the existing cycle hiss and door sounds; the cockpit door slide.
- **Later (pillbox):** dome, turret, ladder, ceiling hatch, bolts, shatter and split effects, heat steam.

## 14. Order of work and owners

**F6a's PR is held until this lands [main session, 17 Dec 2026].** The layout pass and the F6a changes it forces go in
together, then F6b and F6c continue on the new ship.

| Step | What | Owner | Can run with |
| --- | --- | --- | --- |
| 0 | This plan; Roadmap and doc notes | game-designer | - |
| 1 | Check the plan's money hooks (nothing new to price; flag the re-checks in section 10) | economy-designer | 2 |
| 2 | Art brief and sketch: `ShipLayout_Brief.md` and the brief changes in section 13 | art-director | 1 |
| 3 | **Rebuild the ship** headless: shell, cockpit, nose and glass, console and copilot seat, exterior, pods, portholes, board drawing; import | pipeline-artist | 4 |
| 4 | **Code:** the airlock drives the rear door (`AEvaAirlock` + `AHoldDoor`), door controls in Flight, LOOSE CARGO, set-down in the hold, copilot seat and panel line, cockpit door, HUD and PA text, CrewQuarters | gameplay-coder | 3 |
| 4 | **Code:** no draft while vented, the pawn wall for suited pawns, hatch plane on the rear door, air leak off while vented, the F4 compound hit shape and zone rule | physics-netcode | 3 |
| 5 | **Re-place both test levels** on the new shell (folders, volumes, NavMesh, zone actors and job points, EVA kit, rails, reach check, exposure), Editor build with the editor closed | editor-operator | - |
| 6 | **Retest:** the cargo run and passenger boarding regressions, the F5 repairs, the F6a checklist (2 players, client goes out, 200 ms), the new section 5 rules, the F4 hit histogram | editor-operator | - |
| 7 | Review, `Docs/Mechanics.md`, playtest checklist; style review of the screenshots | reviewer-qa, art-director | - |

### Build stages (each small enough to test on its own)

- **L1. The new shell, nothing new in behaviour.** Rooms, bulkheads, doors, nose, windows, exterior, both levels
  re-placed; the inner door just opens and shuts. Test: a full cargo run and a passenger boarding in the new ship, 2
  players; F3 damage on every zone; F5 repairs; look out of every porthole. [pipeline-artist, editor-operator]
- **L2. The hold is the airlock.** The airlock on the rear door, the Flight door rules, LOOSE CARGO, no draft while
  vented, the pawn wall for suits, the EVA kit and rails re-placed. Test: the F6a checklist through the rear door, plus
  section 5's rules (below). [gameplay-coder, physics-netcode, editor-operator]
- **L3. The copilot seat and the cockpit door.** Test: two seated at once, copilot presses AUTO and turns RANGE, both see
  the board and lamps, a passenger stopped by the shut cockpit door. [gameplay-coder, pipeline-artist, editor-operator]
- **L4. The new hit shape.** Test: `NavRock` on each pod, the cone, the fin and each wing hits the expected zone; the AUTO
  soak histogram near the target shares. [physics-netcode, economy-designer]

L2 needs L1. L3 and L4 need L1 only. **Smallest version worth playtesting: L1 + L2** (a spacewalk out of the back of
the new ship, with a crate the crew forgot to strap).

**L2 tests (2-player PIE, client goes out, then 200 ms and 2 percent loss):**
- [ ] CYCLE with a passenger, a stowaway or an unsuited crew member anywhere in the hold: refused. With the inner door
  open: refused. In Flight only.
- [ ] CYCLE with a loose crate in the hold: LOOSE CARGO lamp and the [Ship] line on both screens; the door opens; the
  crate does not move. The host banks hard: the crate slides; one that leaves the door is "Lost overboard" and billed.
- [ ] The door opens with no draft (nothing light moves); the suited client walks out through the pawn wall; an unsuited
  player cannot.
- [ ] CYCLE in from the cabin twin: the door closes and latches, the hold repressurises, the inner door unseals.
- [ ] Door button in Flight: opens refused, closes allowed. Latch: unlatch refused. On the pad: both as today.
- [ ] Skip the latch, launch, inner door open: the pop's draft reaches the cabin. Again with the inner door sealed: only
  the hold drafts (Should).
- [ ] Arrival with the client outside: reeled in and set down in the hold by the door. MissionStart with someone outside:
  same.
- [ ] Respawn and late join land in the cabin, never in the hold.

## 15. Design calls made (17 Dec 2026, Claude; change any)

1. The aft end stays where it is and the hold keeps today's 11.85 m and every cargo placement; the ship grows forward to
   about 26 m (cabin 5.7 m, cockpit about 4 m
   plus the cone).
2. One shell for both test levels: the cargo level gets an empty cabin in front of its full hold. The Hold zone panel
   moves to port bay 1,100 so one repair locker (cabin, bay 1,500) meets the 8 m welder rule. The tether goes to 30 m
   (reach rule 27 m) rather than adding a second clip ring.
3. The EVA station (suits and reels) and the stage 9 lever live on the cabin face of bulkhead A (the pressurised side);
   the D-rings sit on the rear door's jambs; the plate rack and tool board on the hold's port wall.
4. The safe cycle pumps the hold down first: no draft, nothing blown out.
5. Loose cargo is warned (LOOSE CARGO lamp and a line), not refused; with the door open it is lost only if the flying
   slides it out.
6. In Flight the CYCLE panels own the rear door: the door button only closes it and the latch only latches. A cycle-in
   latches the door.
7. The inner door is open by default in flight; sealing it during a blowout warning saves the cabin.
8. The luggage rack moves into the cabin; the repair locker stays mid-ship in the cabin; extinguishers by the rear door
   and by the cockpit door; CrewQuarters in the cabin.
9. Pilot to port, copilot to starboard; throttle, AUTO and the radar on a centre pedestal; CREW OUT bar on the copilot's
   half; the board hangs from the cockpit ceiling.
10. The copilot only reads and presses existing things in this pass (radar, RANGE, AUTO, board, crew lamps); door and air
    lamps and a shared throttle are Should; docking callouts, the PA mic and dual controls are later.
11. The cockpit door is a plain crew door, not a pressure door; passengers can't open it.
12. No centre engine bell: the two pods under the wings are the engines; the mast moves aft over the hold.
13. Every porthole is see-through, about 64 cm of glass; no porthole damage in this pass.
14. The F3 holed pane is the copilot's front pane.
15. The F4 hit shape follows the new exterior and picks the zone from the contact point, tuned to today's target shares.
16. The pillbox mount and ceiling hatch are built now (capped), the pillbox itself in milestone 5.
17. The pillbox: E on a cabin ladder snaps you in; heat, not ammo; mediums split into smalls; no cash per rock; not a
    damage zone in its first version.

## 16. Jake's answers (17 Dec 2026)

Jake confirmed every default:
1. **Engines:** only the two under the wings. No centre engine.
2. **Seats:** pilot on the left, copilot on the right.
3. **Copilot controls:** spot plus AUTO, the radar range and the status lights. No yoke for now.
4. **Cockpit door:** a plain sliding door that passengers can't open.
5. **Nose:** a rounded, shuttle-style point.
6. **Loose crates when cycling:** a warning only. A crate only goes out if the flying slides it out.
7. **Pillbox:** bought from the shop once it is unlocked.

## 17. Calls after the art brief (17 Dec 2026, Claude)
- The art-director's ten layout calls in `Docs/ArtStyle.md` question 18 are accepted.
- **Luggage rack:** it moves to the cabin's port wall, forward of the EVA corner (suit locker bay 1,300), and the seat rows shift forward to make room. Seat rows sit 50 cm either side of each bay centre, so the twin-porthole cabin segments line up. The aft starboard corner stays clear for the L2 CYCLE panel twin and the stage 9 spot on bulkhead A.
- **Seated look limits:** pilot ±120° yaw, copilot ±110° yaw (so the copilot reaches AUTO on the pedestal, about 88° to the left), both -45° to +50° pitch, so both seats can read the roof-hung Hull Status Board.

## 18. Calls after the first in-level placement (17 Dec 2026, Claude)
- **Luggage rack moves to the hold** (supersedes the section 17 rack spot). The 2.0 x 1.56 m rack blocked the cabin aisle on the port wall (NavMesh failed for every seat). Checked bags ride in the hold, like a real airline. It goes along the starboard hold wall at the forward end, clear of the cargo tie-down rails, the portholes, and the walking line to the inner door. Bags racked on it count as secured: they don't light LOOSE CARGO and don't slide out when the hold is vented. A bag left on the floor is loose like any crate. Economy note: the bag walk is shorter than the cabin-rack timing in the layout pass, so the 220 s mixed boarding has slack. No number changes.
- **Pods clear the dock.** In the first placement the underwing pods hung 80 cm aft of the hull's aft face and sank into the dock deck and berth. The pods move forward so no part is aft of the aft face, and they must clear the dock deck, depot berth deck and berth hull rails.
- **Nose job reach.** The nose cone's JobPoint / PlateSeat_Out measured 27.3 m along the rails from the nearest D-ring, over the 27 m rule. It moves aft on the cone (or a rail stub extends) so the path is within the 27 m rule (final: 26.83 m, still over the inside hole on the copilot pane).

## Review and playtest checklist for Jake (reviewer-qa, 17 Dec 2026, reading only)

Reviewed `git diff 92472d8..HEAD -- Source`. No must-fix found. Known limits (accepted): the drawn tether line clips the fin root, mast and wing in rare spots; the engine bell is not a wrap obstacle; `NavRock` pod aim to check; the reel actors tick about 0.7 ms.

**Solo (a few minutes)**
- [ ] Walk nose to tail: cockpit (two seats, console, pedestal), cockpit door, cabin, inner door, hold with the luggage rack on the starboard wall, rear door. Nothing blocks the aisle; every seat is reachable.
- [ ] Shut and open the cockpit door; stand in the doorway and try to shut it (refused). Sit in the pilot seat, get up, sit in the copilot seat: press AUTO and turn RANGE, read the panel and the board overhead, get up with Space.
- [ ] Suit up at the cabin locker, seal the inner door, clip on at a rear-door D-ring, CYCLE out in Flight: the hold depressurises (5 s), the rear door opens, no draft. Climb out, walk the rails to the nose and both wings, hold R to come back (you slow down at the door), CYCLE in.
- [ ] CYCLE on the pad and while docked: refused with a line. Door button in Flight: opens refused, closes allowed; latch lever: unlatch refused.

**Two players, with lag (200 ms), client outside**
- [ ] Both seated at once (pilot and copilot) on a run with rocks: the copilot calls them, presses AUTO; both screens agree on lamps and the board.
- [ ] Client goes out, climbs the flank and the crown, the host banks hard: thrown off, bounces at the end of the 30 m line, no snapping. The line goes round the hull, not through it (apart from the known clips).
- [ ] Host cranks the reel, client braced: LINE JAMMED. LOCK holds the length.
- [ ] A passenger run: a passenger knocks on the shut cockpit door; a passenger wandering into the hold blocks the CYCLE ("unsuited person in the hold").
- [ ] DOORS & AIR lamps and the CYCLE panel lamps match on both screens (REAR DOOR, INNER DOOR, HOLD, LOOSE CARGO).

**Try to break it**
- [ ] Leave one crate loose in the hold and CYCLE out: warning on every screen, LOOSE CARGO lit, the crate stays; bank hard with the door open: it can slide out and is billed "Lost overboard". A bag on the luggage rack stays put; a bag on the hold floor is loose.
- [ ] Skip the latch, launch, open-door pop: the draft reaches the cabin; with the inner door sealed only the hold drafts. A hole in the Hold while vented: no pull; after CYCLE in the leak pulls again.
- [ ] Rocks: hit each pod, a wing, the fin and the cone (`NavRock`); the zone is the one you aimed at (pod aim is the one to check).
- [ ] Dock with someone outside: reeled in, set down in the hold clear of the cart. Start a new mission (debug) with someone outside and suited: they are set down, the suit goes back in the locker, no one is stuck or on top of the cart.
- [ ] Drop the client while outside, while seated in the copilot seat, and while holding the locker: the suit returns, the seat frees, the line frees, the hatch can shut. Late-join into a cycled-out hold: the door and lamps show the right state.
- [ ] Two players suit up for the last suit at once; two players press CYCLE together; one presses the door button while the other presses CYCLE.
