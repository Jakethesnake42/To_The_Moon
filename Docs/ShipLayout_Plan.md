# Ship Layout Plan (the redesign: one rear door, the hold is the airlock, a cockpit for two, a pointed nose)

**Status (17 Dec 2026): spec only, nothing built.** Owner: game-designer. This is a layout pass on the shuttle that every
level and every 4F system sits in. It goes in **before the F6a PR ships** (F6a is written but not yet merged; its PR is
held until this layout is in). The roof pillbox blaster (section 11) is a later ship upgrade, after milestone 4F.

**Update (18 Dec 2026): section 19** grows the cabin one bay forward (the ship is about 28 m), moves the repair kit and
the Gibby Fizz, fixes reel 1's dial and adds two cockpit jump seats. Section 19 wins where it differs from sections 1, 17 and 18.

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
  the cabin damage zones stay in a real cabin and mixed runs (`Lvl_Shuttle`) are a copy, not a merge. (19 Dec 2026:
  no `Lvl_Shuttle`; mixed runs play in `Lvl_PassengerRun` with the cargo kit copied in, `Docs/MixedRuns_Plan.md`.)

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
**Build spec (25 Dec 2026): `Docs/RewardLoop_Plan.md`, "Pillbox build spec"** (stages P1-P3 against the ship as
built; it also lists where this section no longer fits the ship: the Earth launch, the 86 cm aisle, the gunner's body).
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

## 19. The bigger cabin and the cockpit jump seats (Jake, 18 Dec 2026)

**Status (18 Dec 2026): spec only, nothing built.** Queued for the build thread right after passenger stage 11
(Roadmap, milestone 4F). Owner: game-designer. This section wins over sections 1, 17 and 18 where they differ.

### What Jake asked for [Jake, 18 Dec 2026]

1. **A bigger crew and passenger cabin**, so the passenger seats get more room.
2. **Move the drink station** (the Gibby Fizz cabinet). It stands right in front of the docking controls.
3. **Refit the repair kit shelf.** It was built round one porthole, and the cabin it moved into has twin portholes,
   so the board now covers two windows.
4. **Fix the EVA reel whose gauge can't be read** from where you stand at it.
5. **Add a couple of crew seats in the cockpit**, along the wall by the door, so crew can strap in for evasive
   manoeuvres.

What the screenshots show (18 Dec 2026, `Lvl_PassengerRun`):
- The repair board (starboard, bay 1,500) has its one cut-out at the bay centre, but the cabin's twin portholes sit at
  HF X 1,450 and 1,550, so both portholes are half behind the slate.
- `PX_GibbyFizz` at world (165, -1,680) stands about 30 cm in front of the docking station (bulkhead A, starboard,
  `Stage9` socket). Anyone at the station has to reach over the cabinet.
- **The reel next to the suit locker** (reel 1, HF Y -150) has its dial plate tilted away from the cabin, so the
  needle can't be read. Reel 2, by the inner door, reads fine. Reel 1 is placed in the mirrored "aft end of the locker"
  pose (`build_ship.py` places it with `side='Aft'`). That made sense when the reels hung on the locker's two ends, but
  on a flat wall it turns the dial toward the bulkhead. This is my reading of "can't see the gauge from where it sits".
  If Jake meant a different reel, the fix is the same: both reels in the same pose.
- The cockpit's aft wall either side of the door is bare.

### Hard rules from the build thread (18 Dec 2026)

- **Grow the cabin forward only.** Bulkhead B, the cockpit and the nose move forward. The hold, bulkhead A, the inner
  door and the rear door stay where they are. Every depot feature is keyed to the rear door: the berth, the lounge, the
  shore leave post, the refuel port, the F7 dock station and the crate lanes.
- **Six seats in three rows**, with more pitch.
- **The aisle is at least 80 cm.** The passenger nav agent is 70 cm wide, and the built 66 cm aisle caused the stage 13
  NavMesh bugs (`Docs/Gotchas.md`).
- **The jump seats are crew only.** Belted crew in them are anchored against felt motion and the stage 11 pull, the same
  as the pilot and the copilot.

### 19.1 The new length [Claude, 18 Dec 2026]

**The cabin grows by one 2 m bay: HF X 1,230 to 2,000** (it was 1,230 to 1,800). That adds a new forward bay, bay
1,900, with a new rib at HF X 1,800. Everything from bulkhead B forward moves **+200 cm in HF X**, which is **-200 cm in
world Y**.

| Part | HF X before | HF X after | World Y after |
| --- | --- | --- | --- |
| Aft bulkhead, rear door, hold, bulkhead A, inner door | (unchanged) | (unchanged) | (unchanged) |
| Cabin | 1,230 to 1,800 | **1,230 to 2,000** | -1,630 to -2,400 |
| Bulkhead B (cockpit door) | 1,800 to 1,815 | **2,000 to 2,015** | -2,400 to -2,415 |
| Cockpit shell | from 1,815 | **from 2,015** | from -2,415 |
| Exterior hull tube (`SM_ShipExt_Hull`) | tail to 1,850 | **tail to 2,050** | to -2,450 |
| Nose cone joint and tip | 1,850, tip about 2,550 | **2,050, tip about 2,750** | tip about **-3,150** |

- **The ship is about 28 m long, up from 26 m.** It is still 4.4 m wide and about 9.5 m across the wings.
- **Why one whole bay:** the tube is built from 2 m segments with a rib at each end. One more segment keeps the rib
  rhythm, the seams and the dado line intact. Half a bay would need a new short segment and would still leave no room
  for the galley and the toilet.
- **Why not more:** the windshield job point is already 26.83 m of rail from the nearest D-ring (section 18). Each extra
  metre of cabin is another metre of tether.

### 19.2 The cabin, aft to fore [Claude, 18 Dec 2026]

Plan view, nose to the right (HF X). Port is the bottom row of each pair.

```
 HF X  1230      1400       1600       1800       2000
       |  bay 1300 |  bay 1500 |  bay 1700 |  bay 1900 |
 STBD  | DOCK STN  |  1B    .  |  2B    3B |FIZZ |  WC |  bulkhead B
       |  (clear)  |  1450     1600   1750 |     |     |  door on the centre line
 aisle |-----------|----- 86 cm aisle -----|-----------|
 PORT  | EVA corner|  1A       2A     3A   |REPAIR KIT |  FORE ext.
       | suits+reels                       |  board    |
```

**Bay 1,300 (HF 1,230 to 1,400): the work corner. Keep the floor clear.**
- Port: the EVA station as built. The suit locker is centred at HF 1,325 and spans HF 1,249 to 1,401. Both reels are on
  bulkhead A, with the viewing window above them.
- Starboard: the docking station and the CYCLE twin on bulkhead A, as built. **Nothing stands on the floor in front of
  the docking station:** keep a clear box from HF 1,230 to 1,330 and from world X +60 to +200. That box is where the
  operator stands.
- Starboard wall: the bay 1,300 porthole and `PX_Dawdle_Porthole`, as built. The porthole is clear now that the Gibby
  Fizz has gone.

**Seats (bays 1,500 and 1,700): three rows of two at a 150 cm pitch** (the pitch was 100).

| Row | HF X | World Y | Window |
| --- | --- | --- | --- |
| 1 | 1,450 | -1,850 | The porthole at HF 1,450, level with the seat |
| 2 | 1,600 | -2,000 | On rib 1,600, between the portholes at 1,550 and 1,650, each 50 cm away |
| 3 | 1,750 | -2,150 | The porthole at HF 1,750, level with the seat |

- **Seat centres sit at world X ±110** (they were ±100), all at yaw -90. The seat's simple collision reaches ±67 from
  its centre (`Docs/Gotchas.md`), which leaves an **86 cm aisle**: 16 cm more than the 70 cm agent. The seats' outer
  edges reach X ±177, which is 11 cm clear of the rib faces at ±188.
- **Why a 150 cm pitch:** it is the only pitch above 100 that puts rows 1 and 3 level with portholes. It also opens a
  76 cm gap between rows, so a crew member can step in from the aisle to buckle a belt, serve a drink or reach a wall
  zone panel. That was a squeeze at a 100 cm pitch. Row 1's seat backs (about HF 1,413) stay 12 cm clear of the suit
  locker's forward end. Row 3's fronts (about HF 1,787) stay clear of the forward bay.
- Leave `can_ever_affect_navigation` off on the seat meshes for now, as built. Turning it back on can be tried once the
  86 cm aisle is in. Test with `Tools/Tests/shore/s13_nav.py grid()`.
- **Zone panels stay where they are.** `DZ_CabinPort` stays on the port wall at HF 1,500, in the row 1 to row 2 gap.
  `DZ_CabinStarboard` stays on the starboard wall at HF 1,700, in the row 2 to row 3 gap. Both sit between portholes,
  as now. The outside `Zone_Cabin*_Out` sockets don't move.
- The ceiling hatch and the pillbox cap stay at HF 1,500, over the aisle between rows 1 and 2.

**Bay 1,900 (HF 1,800 to 2,000, new): the service bay. It has no portholes on either side.**
- **Port wall: the repair kit** (`F5_RepairLocker`) moves here, centred on the bay at HF 1,900 at yaw +90 (it faces into
  the cabin). See 19.3.
- **Starboard wall, aft half: the Gibby Fizz galley.** `PX_GibbyFizz` goes to about world (165, -2,245, 35) at yaw 180,
  facing the aisle. That is HF 1,810 to 1,880, a step forward of seat 3B.
- **Starboard forward corner: the stage 8 toilet cubicle**, 90 x 90 cm, from HF 1,905 to 1,995 and world X +110 to
  +200. Its folding door opens onto the aisle. This replaces the reserved port bay 1,700 spot, because seats now fill
  both walls there. `Docs/PassengerExtras_Plan.md` stage 8 had already offered the forward corner as the fallback.
  - The **FORE extinguisher** stays on bulkhead B's port side, as built. With the cubicle on the starboard side, it
    doesn't need to move.
  - The **purser's hooks** (stage 8) go on bulkhead B's cabin face, starboard, between the door frame and the cubicle
    (world X +65 to +105).
- **The joke:** the drinks are next to the toilet. On a Gopher Spacelines shuttle that is a feature: "Refreshment and
  Relief Centre", a cream stencil over the pair. art-director has the final word on the wording.
- **Why both walls are solid:** a window-free wall is the only kind the repair board can never be wrong for again. It
  keeps the exterior symmetrical too, with one blank bay on each flank (see 19.6).
- `PF_CrewQuarters` stays on bulkhead B's `CrewQuarters` socket, so it moves with the bulkhead. It lands in the aisle
  between the repair board and the galley. The tug pickup's clear-spot search there now has about 2.9 m of width.

**Bulkhead B, cabin face:** the cockpit door, the FASTEN SEAT BELTS sign above it, the FORE extinguisher on the port
side, the purser's hooks on the starboard side, and **`PF_Check_SeatBelts` above the extinguisher**, at about world
(-110, -2,385, 150) facing aft. It was on the port wall at (-199, -2,100), which is now the repair board.

### 19.3 The repair kit refit [Claude, 18 Dec 2026]

- **Where:** port wall, bay 1,900, pivot at world (-200, -2,300, 35), yaw +90. On the port wall the board's local +X
  points aft, so the **welder and the SHIP POWER outlet end up on the aft end** (outlet at about HF 1,821). Check that
  in the level.
- **The 8 m welder rule (F5.2)**, measured from an outlet at about world (-195, -2,221, 109):

  | Hole | Where | Straight line |
  | --- | --- | --- |
  | Hold | Port, bay 1,100 | about 7.2 m |
  | CabinPort | Port, HF 1,500 | about 3.2 m |
  | CabinStarboard | Starboard, HF 1,700 | about 4.1 m |
  | Windshield (copilot pane) | About HF 2,400 | about 6.5 m |

  All four are inside 8 m. On the starboard wall the outlet could not reach the Hold hole within 8 m, which is why the
  board goes on the port wall. editor-operator measures the real distances in the level.
- **The board mesh (`SM_RepairLocker`):** the porthole cut-out at (x 0, z 110) goes. It was sized for the old 27.5 cm
  ring, and the windows have since grown to a 38 cm ring, so no single cut-out fits any more.
  - Fill the hole with slate and put a cream **SHIP MAP / YOU ARE HERE** plate there (r 30). It is a small 60s ship
    plan with a red dot on the repair kit, and it reinforces "where the tools are".
  - Everything else on the board stays: the tools, the halos, the plate rack, the header and the outlet.
  - pipeline-artist re-exports the board. No new sockets are needed.
- **The Next step and HUD text** "repair locker (starboard, mid-ship)" becomes **"repair kit (port, by the cockpit
  door)"**. The text is gameplay-coder's; the string is in `Docs/Mechanics.md`'s F5 section.

### 19.4 The EVA reels [Claude, 18 Dec 2026]

- **Both reels get the same pose:** dial plate tilted 30 degrees toward the cabin, crank on the outboard (port) side,
  and the LOCK lever on the front.
  - Reel 1 (HF Y -150, next to the suit locker) stops using the mirrored `Aft` pose. That means `place_reel_at(...,
    'Fore')` in `build_ship.py` for both, and the same check on the in-level reel actors in
    `Tools/Tests/eva/layout_place.py` section 7.
- **Check the crank sweep.** Reel 1's crank knob sweeps a 22 cm radius about the axle. It must clear the suit locker's
  aft end (locker from HF 1,249) and the open locker door. If it doesn't, slide reel 1's mount up to 10 cm inboard on
  bulkhead A. The mount plates are at HF Y -150 and -94, and reel 2's mount must stay clear of the inner door surround
  at Y -65.
- **The test:** stand where an operator stands (in front of each reel, eye at about 165) and read both needles at
  1.5 m. Screenshot both dials from that spot with a spacewalker 10 m out.

### 19.5 The cockpit jump seats [Jake, 18 Dec 2026; details Claude]

**Two fold-down crew jump seats on the cockpit face of bulkhead B, one either side of the door, facing the nose.**

- **Where:** pan centres at about world X ±120 and HF X 2,040 (25 cm in front of bulkhead B's cockpit face, at HF
  2,015). The pans are 46 W x 42 D, with the top at 47 (the same seat height as every other seat).
  - Folded up, each seat is 12 cm deep, so the cockpit floor stays clear.
  - Folded down, it reaches about HF 2,060. That leaves the walking line from the door (X ±50) to the pilot seats
    clear.
- **Why the door wall, facing forward:** strapped-in crew see out the windshield and read the Hull Status Board, so
  sitting out a manoeuvre is still watching the action. Seats on the curved side walls facing inboard would only see
  each other.
- **Look:** a 60s airliner jump seat.
  - A slate back pad with a `CabinTeal` cushion, a cream fold-down pan on two chrome hinges, and an orange lap belt
    with a chrome buckle.
  - A small belt lamp on the pad, like the passenger seats.
  - Stencils **CREW ONLY** and **PLEASE RETURN SEAT TO THE UPRIGHT POSITION**.
  - About 1,200 tris. art-director briefs it, pipeline-artist builds `SM_Cockpit_JumpSeat` (back) and
    `SM_Cockpit_JumpSeat_Pan` (the moving part, hinge at its back edge).
  - Sockets: `SitPoint`, `EyePoint`, `UsePoint`.
- **How it plays (a new `ACrewJumpSeat : APilotSeat`, like `ACopilotSeat` and `ADockingStation`):**
  - **Use** on a folded seat: the pan flips down (0.3 s) and you sit. You are belted at once: the lamp lights and there
    is a buckle click.
  - Seat rules as for the pilot seat: held in place, camera at `EyePoint`, look ±110 degrees yaw and -45 to +50
    degrees pitch. **Space** or **Use** gets you up and the pan flips up behind you. The server gets you up if you
    are pushed 60 cm away. One person per seat.
  - **Anchored:** a seated jump-seat crew member is treated exactly like the seated pilot and copilot. They feel no
    felt-motion shove, no rock-hit throw, no bank tilt slide, and no stage 11 blowout pull or draft.
  - A gravity flicker doesn't float them either. That is for crew animation A4 to honour when it lands.
  - **Nothing to press from it.** The console is out of reach. The job is to be safe and shout.
  - **Crew only:** it is not an `APassengerSeat`, passengers never path to it, and a passenger can't open the cockpit
    door anyway. A passenger who somehow reaches it (a debug teleport, a throw) is refused.
  - **Drop and late join:** a seated player who drops is got up and the seat folds. Late join spawns at CrewQuarters,
    as now.
- **Co-op:** with 4 crew, everyone can be strapped in the cockpit for an asteroid field: pilot, copilot and two in
  the jump seats. Then nobody is free to patch the hole a rock just made. "Who unbuckles?" is the call the seats are
  for.
- **Should:** the console's seat belt switch also lights a small FASTEN lamp over each jump seat, so the pilot's "belts
  on" reaches the cockpit crew too.
- **Could:** a BRACE line on the PA when the threat bar goes red with someone standing in the cockpit.
- **Replication:** occupancy and the pan state are server-owned and replicated, the same as the copilot seat. The pan
  fold and the lamp are cosmetic on every machine, driven from the occupant.

### 19.6 Outside: what changes and what doesn't (ArtStyle)

- **The tube gets 2 m longer forward.** The flank stripe (Z 185 to 215), the Ink panel seams at every rib, the belly
  chine and the crown arc carry on unchanged over the new bay. **GOPHER SPACELINES** stays over the hold.
- **Bay 1,900 has no portholes on either side.** Each flank gets a **Gibby roundel** (the G badge, about 60 cm, cream
  on orange with an Ink ring), centred on the bay just above the stripe. It reads as deliberate livery, not a missing
  window. art-director confirms against `Docs/ArtStyle.md` (the livery rules) and may pick the fleet number instead.
- **Moves +200 cm in HF X with the nose:** the nose cone and windshield, the 5 NOSE hull camera (`HullCam_Nose`), the
  cone base rail ring and the windshield spurs, the nose job point and plate seat, and the F7 reticle.
- **Doesn't move:** the wings (root HF X 150 to 850), both engine pods and their pylons, the fin, the antenna mast,
  hull cameras 1 to 4 and DOCK, the rear door ring, and the pillbox cap (HF 1,500).
- **Rails:** the two flank lines and the crown line each get 2 m longer at their forward ends
  (`Art/FirstPlayable/ShipLayout_Rails.csv`).

### 19.7 Knock-ons: every number that moves

**Tether and reach [Claude, 18 Dec 2026]:**
- The windshield job point was already 26.83 m of rail from its D-ring. Two more metres of rail put it at about
  28.8 m, past the 27 m reach rule.
- **`TetherLengthCm` goes from 3,000 to 3,200** (physics-netcode, `FEvaPhysicsTuning`), and the reach rule goes to
  **29 m**. That is the same one-number fix section 1 used, for the same reasons.
- Knock-ons of the longer line:
  - A crank reel-in from the end takes about 21 s (was 20).
  - A self-reel takes about 53 s (was 50).
  - The 60 m adrift limit doesn't change.
  - The reel needle already reads the line length from code. The EVA brief's "2,500" formula text is stale.
- **Fallback:** if the rail path still measures over 29 m, add a short rail stub up the cone rather than lengthening
  the line again.

**Source (C++):**
- `Damage/FlyDamageFeedbackSubsystem.cpp:42`: in `FlyFeedbackHullBox`, Y min goes from -2,700 to **-2,900**. Fix the
  comment on line 41 too: the windshield is now near Y -2,870.
- `Passengers/PassengerAIController.cpp:38`: the comment about the row 3 path ending at (-19, -2,164) is stale once
  row 3's stand points are in the aisle. Comment only.
- `EVA/EvaPhysicsTypes.h`: `TetherLengthCm` goes to 3,200 (above).
- Repair HUD and Next step strings: "repair locker (starboard, mid-ship)" becomes "repair kit (port, by the cockpit
  door)".
- New: `ACrewJumpSeat`, plus the anchoring check that lists the pilot and copilot seats. Wherever code asks "is this
  pawn seated in a pilot seat" for felt motion, rock throws or the stage 11 pull, it should ask "seated in any
  `APilotSeat`" so the jump seats are covered without a special case.

**Level placement (`Tools/Tests/eva/layout_place.py`, the build thread applies these; world Y unless noted):**

| Item | Before | After |
| --- | --- | --- |
| `SM_Ship_BulkheadB` | `at_hf(1800)` | `at_hf(2000)` |
| New cabin segment | - | `at_hf(1800)`: `SM_Ship_CabinSegment_Solid` (no portholes; pipeline-artist) |
| `SM_Ship_CockpitShell` | `at_hf(1815)` | `at_hf(2015)` |
| Cockpit door sill | `at_hf(1799.5)` | `at_hf(1999.5)` |
| `FD_Klaxon` wall mount | Y -2,330 | **-2,530** (the trace re-finds the wall) |
| `FD_CockpitExposure` | (0, -2,445, 205) | (0, **-2,645**, 205) |
| `EVA_CrewOutsideLamp` | (0, -2,500, 150) | (0, **-2,700**, 150) |
| `F5_RepairLocker` | `at_hf(1500, 200, 0)`, yaw -90 | `at_hf(1900, -200, 0)`, yaw **+90** (world yaw 180) |
| `PX_Seat_1A` to `3B` | x ±100, HF 1,550 / 1,650 / 1,750 | x **±110**, HF **1,450 / 1,600 / 1,750** |
| Seat `StandOffset` | (70, 0, 0) default; row 3's lands in the cockpit doorway at Y -2,240 | **A seats (25, +110, 0), B seats (25, -110, 0)**: the aisle centre line, 25 cm nose-ward of the seat, 113 cm from the sit point (inside the 120 cm `OwnSeatSitRadiusCm`). Row 3's land at about Y -2,175, in the cabin |
| `PX_GibbyFizz` | (165, -1,680, 35) yaw 180 | (165, **-2,245**, 35) yaw 180 |
| `PX_Dawdle_Porthole` | (130, -1,765, 125) | unchanged |
| `PX_Dawdle_CockpitDoor` | (-50, -2,165, 125) | (-50, **-2,365**, 125) |
| `PX_CockpitPoint` | (0, -2,154, 125) | (0, **-2,354**, 125) |
| `PX_SeatBeltSign` | (0, -2,170, 300) | (0, **-2,370**, 300) |
| `PF_Check_SeatBelts` | (-199, -2,100, 150) on the port wall | about (-110, **-2,385**, 150) on bulkhead B, facing aft |
| `PF_CrewQuarters` | bulkhead B socket | unchanged (the socket moves with the bulkhead) |
| `PX_NavLink_CockpitDoor` | (-5, -2,200, 35) | **Delete it.** It existed only because row 3's stand points were in the cockpit. If a test still needs one, it goes to (-5, **-2,400**, 35) |
| `PX_NavMeshBounds` | centre Y -860, half 1,390 (to Y -2,250) | centre Y **-960**, half **1,490** (to Y -2,450) |
| `PF_ShipInteriorVolume` | (0, -1,550, 200), extent Y 1,150 (Y -400 to -2,700) | (0, **-1,650**, 200), extent Y **1,250** (Y -400 to **-2,900**) |
| Light check box (`layout_place.py` lines 622 and 633) | Y -2,700 to -380 | Y **-2,900** to -380 |
| New: `JS_JumpSeat_Port`, `JS_JumpSeat_Stbd` | - | on bulkhead B's cockpit face, about (±120, -2,440, 35), yaw -90 (facing the nose) |
| New: toilet cubicle spot (stage 8) | port, HF 1,700 | starboard forward corner, about (155, -2,350, 35) |

**The stage 11 grab handles (`Docs/Art/Brief_Stage11_Blowout.md` section 3, on the build branch).** Apply these to its
placement table when this lands:
- **Unchanged:** cabin wall aft end (1,250, ±200), rib 1,400 (both sides), and bulkhead A's cabin face.
- **Rib 1,600 (both sides):** keep. Row 2 now sits on this rib, so the handle is at the seated passenger's shoulder,
  which is good. Drop the "clear of the toilet cubicle (bay 1,700)" note.
- **New: rib 1,800, both sides, (1,800, ±188), world (±188, -2,200).** Port must clear the repair board's aft end (from
  HF 1,810). Starboard must clear the Gibby Fizz cabinet (from 1,810).
- **New: bulkhead B cabin face, port, (1,985, -180), world (-180, -2,385).** This covers the service bay and the
  cockpit door queue. It sits outboard of `PF_Check_SeatBelts` (about X -110) and above the FORE extinguisher.
- **Total: 24 + 3 = 27 handles.**
- Inside the cockpit the jump seats are the "hold on" spots. No handles are needed there.

**Test scripts with hard-coded cabin and cockpit Y.** Re-point these at the new numbers. Anything from Y -1,630
forward is cabin and moves only if it was at a moved item. Anything at Y -2,200 or further forward is the cockpit or
the door, and moves -200.
- `Tools/Tests/layout/` (lt_lib.sh, t1, t2, t3, t3b, t4, t10, t11, usetrace.py)
- `Tools/Tests/eva/` (shot_jakebugs, shot_dash, f6b_t13, f6c_t1/t2/t3/t5, f6d_t1/t3/t4/t5/t6/t8/t9)
- `Tools/Tests/flight/` (f7a_shots, f7a_junk, f7a_cap)
- `Tools/Tests/dock/` (f7_b, f7_c, f7r_auto, f7r_refuse)
- `Tools/Tests/shore/` (s13_nav.py, s13_lib.sh, s13_t2hat.sh)
- `Tools/Tests/passengers/px_probe.py`
- Any stage 11 scripts on the build branch.

A grep for `-1[7-9][0-9][0-9]\b|-2[0-9][0-9][0-9]\b` under `Tools/Tests` lists them all.

**Other docs (build thread or reviewer-qa, when it lands):**
- `Docs/Mechanics.md`: the cabin, F5 locker and seat text.
- `Docs/EVA_Plan.md`: the 32 m line.
- `Docs/PassengerExtras_Plan.md` stage 8: the toilet spot.
- `Docs/Art/InsideRepairs_Brief.md` section 1: the board's placement and cut-out.

**Economy:** no new prices. The walk from the inner door to the rows is a little shorter (row 1 is 1 m nearer), so
boarding times only gain slack. The longer nose adds a sliver of hit area: economy-designer re-runs the AUTO soak
histogram (L4) with the 28 m hull box.

### 19.8 Build stages

- **C1. Off-editor (pipeline-artist, art-director brief first):**
  - The solid cabin segment with the bay 1,900 roundels.
  - The hull tube to X 2,050.
  - The rails CSV.
  - `SM_RepairLocker` without the cut-out, plus the ship map plate.
  - Reel 1's pose in `build_ship.py`.
  - The jump seat meshes and the "Refreshment and Relief Centre" stencil.
  - Re-import.
- **C2. Code:**
  - gameplay-coder: `ACrewJumpSeat`, the HUD strings, and `StandOffset` per seat (already an instance property, so this
    may be level-only).
  - physics-netcode: the anchoring check for every `APilotSeat`, `TetherLengthCm` 3,200, and the hull box.
- **C3. editor-operator:**
  - Apply the 19.7 table in both test levels.
  - Rebuild the NavMesh. `s13_nav.py run()`, `stands()` and `grid()` must show an unbroken aisle and every stand
    point on the mesh.
  - Run the reach check and the welder distances, then do an Editor build.
- **C4. Retest (2 players, then 200 ms):**
  - [ ] A passenger boarding: all six seats reached and sat; a seated passenger stands up and walks out to shore
    leave from every row, including row 3. Nobody is stuck at the cockpit door.
  - [ ] Stand at the docking station: nothing in front of it. Pour a Gibby Fizz at the new galley and serve seat 1A.
  - [ ] The repair kit: no window behind it. A hole in the Hold, CabinPort, CabinStarboard and the copilot pane each
    gets patched and welded with the cable under 8 m.
  - [ ] Both reel dials read from the operator's spot. Crank reel 1 without hitting the suit locker.
  - [ ] Both jump seats: sit, belted lamp on; the host banks hard and fires a rock hit and `EventBlowout`: the seated
    crew don't move and the standing crew do. Get up, and the pan folds. A passenger can't use them.
  - [ ] A spacewalk to the windshield job point on the 32 m line; the reach check reads 29 m or under.
  - [ ] A full cargo run regression in `Lvl_CargoRun`: the empty cabin, the repair kit and the jump seats.
- **C5. Review:** reviewer-qa updates `Docs/Mechanics.md`; art-director does a style review of the service bay, the
  jump seats and the roundel.

**Smallest version worth playtesting:** C1 to C3 without the jump seat code. That means the longer cabin, the seats, the
galley and the repair kit. The jump seats can follow as their own small PR.

### 19.9 Calls made (18 Dec 2026, Claude; change any)

1. The cabin grows one 2 m bay forward (the ship is about 28 m). The hold and everything aft stay fixed.
2. Seats are at a 150 cm pitch (rows at HF 1,450, 1,600 and 1,750), x ±110, with an 86 cm aisle. Rows 1 and 3 line up
   with portholes.
3. Stand points are in the aisle centre, so row 3 no longer points into the cockpit and the cockpit nav link goes.
4. The new bay 1,900 is a windowless service bay: the repair kit on the port side, and the Gibby Fizz and the toilet
   cubicle on the starboard side.
5. The repair board moves to the port wall so the welder outlet sits aft and meets the 8 m rule. Its porthole cut-out
   is replaced by a ship map plate.
6. Reel 1 uses the same pose as reel 2, with the dial toward the cabin.
7. There are two fold-down jump seats on bulkhead B's cockpit face, facing the nose. Seated crew are belted and
   anchored like the pilot. There are no controls from them.
8. The tether goes to 32 m and the reach rule to 29 m.
9. Outside, bay 1,900 carries a Gibby roundel on each flank in place of windows.

### 19.10 C2 build notes (gameplay-coder) [Decided by Claude, 18 Dec 2026]

- **`ACrewJumpSeat : APilotSeat`** (`Source/ToTheMoon/Flight/CrewJumpSeat.h`). It uses the copilot's rules: it never
  takes the nav controls and has no flying keys. The anchoring predicate is the pilot seat's own:
  `APilotSeat::FindSeatOccupiedBy(Pawn) != nullptr` (the seated pawn is in movement mode None). Nothing jump-seat specific
  is needed.
- **No controls from it:** while seated, Use always targets the seat (gets up), and the server refuses any other Use
  target: "[Ship] You're strapped into the jump seat: nothing in reach. [Space] to get up."
- **Crew only:**
  - Leading or carrying a passenger: "[Ship] CREW ONLY: passengers ride in the cabin seats. Let go of them first."
  - Holding something: "[Ship] Put down what you're holding before you strap in."
  - Seat taken: "[Ship] <name> is strapped into that jump seat."
  - Prompts: "Pull down the jump seat and strap in", "Unbuckle and get up".
- **Look and sound:**
  - The pan's fold is +90 degrees pitch about `PanHinge` (`PanFoldedPitchDeg`; flip the sign in the level if it folds
    the wrong way). It flips in 0.3 s.
  - Placeholder sounds: `SFX_SeatClunk` for the pan, `SFX_FuseClick` for the buckle (no belt WAV exists).
- **Seated panel:**
  - "JUMP SEAT | belted in | hull 82% | AUTO ON | 120 m/s"
  - "[Space] or [E]: unbuckle and get up"
  - "Strapped in: bumps, rocks and the draft can't throw you. Nothing in reach: call out what you see."
- **Repair strings:** "repair locker (cabin, starboard)" now reads "repair kit (port, by the cockpit door)" in the Next
  step line and the hull hole refusal.

## Playtest checklist for Jake: the cabin refit (reviewer-qa, 18 Dec 2026)

**Solo**
- [ ] Walk the new cabin nose to tail: six seats in three rows, the aisle wide enough to walk without snagging, the service bay (Gibby Fizz, toilet, galley), the repair kit on the port wall by the cockpit door. The Fizz cabinet no longer blocks the docking controls.
- [ ] Both EVA reels: stand at each and read the needle from 1.5 m. Both look the same. Reel 1's crank clears the suit locker.
- [ ] Suit locker: the prompt names your colour and says the board is above; change colour at the board and look again. Put on the suit: the helmet view has a soft edge and no rivets or cream band.
- [ ] Jump seat: sit in each, try Use on a console, the Fizz cabinet and a door (all refused), get up with Space. Try with a crate in hand, and leading a passenger (both refused).
- [ ] Hull breach: the Next step line and the refusal say "repair kit (port, by the cockpit door)". Fix a hole with the welder from the new spot, including the windshield pane.
- [ ] Spacewalk to the nose and the windshield job: the 32 m line is enough, and the tether wraps round the new nose cone without cutting through it.

**Two players, with lag (100 ms / 2 % and 200 ms / 2 %)**
- [ ] Blowout with the inner door open: stand in the hold, row 1 and row 3, and the service bay. Hold and rows 1-2 go out, row 3 stays aboard, the bay and cockpit door only stumble. Nobody pins on the door frame, and nobody slides out a second after the burst. No rubber banding on the client.
- [ ] Someone strapped into a jump seat (and into the docking station) during a blowout and a hard bank: not pulled, not shoved. The other player sees them seated and the belt lamp lit; late join shows the same.
- [ ] Client sits in a jump seat and disconnects: the seat frees, the lamp goes off.
- [ ] Rocks: hit the nose; the zone matches where you aimed.

**Try to break it**
- [ ] Stand a passenger in each row and in the service bay for three blowouts; note who goes out and any who go out late (sliding after the burst). Row 3 should never go.
- [ ] Spam Space and Use on the seat during the warning and the burst.
- [ ] Take the second jump seat while the first is taken; two players press Use on the same seat together.
- [ ] Throw a crate at someone strapped in.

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

**Call [Claude, 18 Dec 2026]:** the docking station operator also counts as anchored, because `ADockingStation` is an `APilotSeat` and its operator is in movement mode None. They are holding the station's grips, so the blowout and the bumps don't move them, the same as a seated pilot. This is deliberate.

**Calls after C1 [Claude, 18 Dec 2026]:**
- **Suit locker moves 5 cm forward, to `at_hf(1330,-200,0)`.** The plan's fix (reel 1 10 cm inboard) still left 0 cm between reel 1's crank and the locker's old reel bracket. The 5 cm move gives 4.5 cm and keeps the row 1 seat backs clear.
- **The nose cone moves too:** `EVA_ShipExt_NoseCone` goes to `at_hf(200,0,0)`. Its socket children follow it +200: `HC_Cam_5_NOSE`, the nose job point and the plate seat. The 19.7 table left the cone out.
- **The spine rail still ends at HF 1,390,** because the pillbox cap at HF 1,500 doesn't move.
