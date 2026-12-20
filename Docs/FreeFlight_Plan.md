# Free Flight Plan: navigation that matters (stages N0-N7)

**Status (20 Dec 2026): spec only, nothing built. Waiting for Jake's review (the PR that adds this file). The build does
not start these stages until he approves it.** Owner: game-designer (this spec). Physics and nav: physics-netcode.
Instruments, fees, events and UI: gameplay-coder. Money and balance: economy-designer (stage N0, before any code).
Look: art-director (`Docs/Art/` brief), pipeline-artist (meshes), editor-operator (wiring and the 2-player tests).

Decisions are marked **[Jake, 20 Dec 2026]**. Every other call was made by Claude while Jake was away and is marked
**[Claude, 20 Dec 2026]**; change any. All numbers are PLACEHOLDERS for playtest and for economy-designer's sims.

**Read with:** `Docs/ShipFlightDamage_Plan.md` ("The key decision", "F1 API", "F4 spec", "F7 spec", "F7a spec"),
`Docs/MotionIllusion_Plan.md` (lane beacons V2, the sun sweep), `Docs/EarthLaunch_Plan.md` (the climb hands over to
Cruise), `Docs/DomeTerminal_Plan.md` (the station end), `Docs/RefuelPayout_Plan.md` (the refuel bill),
`Docs/EVA_Plan.md` (tethers and the tow rule, used by salvage and the distress call), `Docs/Economy.md`.

## 1. What Jake asked for [Jake, 20 Dec 2026]

Today you cannot miss the destination: the ship follows a straight lane from the climb to the station, and the pilot's
job is a smooth ride, not navigation. Jake wants navigation to matter. He first suggested flying the ship as an object
above a rotating sphere, then decided against changing the flight model. His call:

> "I don't think we should change the current flight mechanics to my suggestion. However, I do like these ideas you
> have suggested for freer flying feel. I think we could implement these without changing the current flight physics
> too much. I think we should try to implement all of these freer flying ideas."

The five ideas, all in this plan:

1. **A course to hold:** a nav chart with a course line. Drifting off costs time, and correction burns cost fuel.
2. **Hazards you steer around:** asteroid fields, debris and solar flares, where the pilot picks the path.
3. **Manual docking:** the final approach to the station flown by hand, with a real chance to overshoot.
4. **Optional detours:** distress calls, floating salvage and a shortcut through a rough patch, so a risk pays off.
5. **Fuel as the limit:** fly freely, but a wasteful pilot runs low and pays for a tow.

## 2. Goal and player fantasy

"Navigator to pilot: we're drifting two hundred to port, the solar wind's picked up. Burn right... gently... the
Captain's coffee... there it goes." The ship is still a cheap 1960s shuttle on a Gopher Spacelines route, but now the
route is a line on a chart, space pushes you off it, and every metre of correction comes out of a fuel tank that the
company filled to the brim with exactly enough. The crew argues over the shortcut through the Static Patch, whether to
answer a distress call from a stranded ice cream van, and who forgot to bring the ship's speed down before the station
went sailing past the windshield.

Pillars served (`Docs/Vision.md`): **Friends are the crew** (a pilot and a navigator, a third person on the radar or
outside on a tether), **Every flight tells a story** (a different chart, current and detour every run), and **Wobbly
physics is the comedy** (every correction burn is felt in the cabin).

## 3. The key rule still holds: the ship never moves [Jake, 20 Dec 2026]

Nothing in this plan moves the ship or changes how it flies. The 15 and 16 Dec 2026 rules stand:

- The interior never moves as a physics body. The pilot flies the server-owned nav state (`UShipNavComponent`), and
  `AShipExteriorRoot` draws the outside around the still ship from it on every machine.
- The flight model is unchanged: throttle sets a target speed (40-200 m/s), the yoke sets turn rates with a 0.9 s lag,
  banking adds a turn, attitude limits stay (`MaxPitchDeg` 25, `MaxRollDeg` 40, `MaxYawOffRouteDeg` 50), felt motion goes
  through `ShipMotionBridge` with today's tuning.
- What changes is **the route the nav state is measured against**: today a straight line, from N1 a bending course on a
  chart. Everything that reads "along the route" or "off the route" keeps working, because it now reads "along the
  course" and "off the course".

So "freer" comes from four things that need no new flight physics: **the course bends** (the stars wheel and the sun
sweeps through the cabin), **the lane is wider than the course** (there is room to be wrong), **space pushes back**
(currents that drift you), and **choices on the chart** (forks, detours, hazards you route round).

## 4. The chart and the course (stage N1)

### 4.1 Chart space [Claude, 20 Dec 2026]

- **Chart space** is a flat-ish 3D frame for one leg (the Cruise from the climb to the station's approach), in metres.
  The course is a polyline of **course segments** through it, joined by gentle bends.
- The nav state keeps today's numbers but measures them against the segment it is on: **S** (metres along the current
  segment, was "route distance"), **lateral and vertical offset** (was "lane offset"), and **attitude relative to the
  segment's heading** (was "relative to the route"). The 50 degree yaw limit is relative to the segment, so the pilot
  can never point the ship backwards.
- **Bends** are arcs between straight segments, at most **35 degrees** each, turned at no more than **1.5 deg/s** at
  cruise speed (an arc of about 2.8 km radius at 120 m/s), and at most **4 bends** per leg. Within a bend the segment
  heading turns with S, so a ship holding "straight along the course" turns with it. Following a bend is the pilot's job
  (the course ball's gopher slides off the line if you don't turn); AUTO turns by itself.
- **Up and down:** bends are mostly in the horizontal plane; at most one per leg climbs or dives (at most 15 degrees),
  so the lane's 80 m half height still reads.
- **Exterior:** the exterior root computes the ship's chart pose = segment pose at S, plus the offsets, plus the
  attitude. Far layer (stars, planets, sun) rotates by the full chart heading, so a bend wheels the sky and the sun
  sweeps across the cabin (it feeds MotionIllusion V3's sun sweep for free). Near layer things (rocks, beacons, debris,
  points of interest) are placed in chart space and drawn with the full inverse pose, with today's depth compression.
- **Asteroid fields stay on straight segments.** F4's field lives in a straight "nav space" frame; a field is only ever
  placed on a straight segment, so its frame is a rigid transform of chart space and the F4 code is reused as is.
- **Seed:** the chart is generated from `hash(mission seed, leg index)` and the contract's `FChartSpec` (section 13), the
  same way F4 seeds its field. Every machine builds the same chart from the seed; only the seed and a few states replicate.
- **Regression rule:** a contract with `FChartSpec::bEnabled = false` (the default until N7 passes) builds a single
  straight segment, and every system behaves exactly as today. Scripted tests that check today's Cruise lengths call
  `NavChart off`.

### 4.2 Course length and the AUTO schedule [Claude, 20 Dec 2026]

- The **main line** (the course AUTO flies) is exactly `AutoCruiseSpeedMs x Cruise seconds` long, measured along the
  bends, as today. AUTO on for the whole leg still ends Cruise at exactly the old time (45 s cargo, 120 s passenger, 90 s
  with a field), so the mission timing and the economy sims keep their anchor.
- **Progress** is measured along the course: ETA and "Arriving at ... in 0:31" read the remaining course length from the
  ship's projection onto it. Flying off to the side does not count as progress, so drifting costs time by itself.
- The 4x backstop stays.

### 4.3 The lane: on course, off course, the chart edge [Claude, 20 Dec 2026]

The lane today is 120 m half width with soft walls you can never leave. It becomes two bands:

| Band | Half width (lateral / vertical) | What it means |
| --- | --- | --- |
| **On course** | 120 m / 80 m (today's lane) | Course ball green, OFF COURSE lamp dark, lane beacons pass on both sides. |
| **Off course** | 120-600 m / 80-300 m | OFF COURSE lamp lit, the course ball scolds, the chart shows the gap in metres. No push: you can fly here freely. Detours and hazards' "go-round" routes live here. |
| **Chart edge** | beyond 600 m / 300 m | Today's soft wall, moved out: pushes back, turns the nose in, shakes the screens, bumps above 3 m/s. "You are leaving Gopher Spacelines' licensed airspace." |

- Off course costs **time** (no progress for the sideways part, and the way back), and **fuel** (section 6).
- Off course for more than **20 s** in a row: Gibby's PA nags once ("Folks, we're taking the scenic route"), and on
  passenger runs every passenger gets one **-1 mood** "Are we lost?" (once per leg). [economy-designer to check]
- Lane beacons (MotionIllusion V2) mark the **on course** band's walls, so drifting toward a wall is visible out of the
  window. V2 moves into this plan's N3 if it is not built by then.

## 5. Drift and correction burns (stage N3)

### 5.1 Currents [Claude, 20 Dec 2026]

Space pushes back. Each leg has 1-3 **current zones** along the main line, each a stretch of course (800-3,000 m) with a
**current**: a velocity added to the ship's lateral and vertical motion, the same on every machine (from the seed).

- **Cross-current ("solar wind"):** 3-8 m/s sideways (rarely up or down). Left alone it drifts the ship off course in
  15-40 s. Shown on the chart as a striped band with an arrow; outside, a faint sideways sheen in the space dust (V1)
  and the beacons drifting off true.
- **Tailwind stream (Should):** a ribbon along part of the course, about 100 m wide and set off the course line by
  150-400 m, that adds +15 to +30 m/s forward while the ship is inside it. A pilot who leaves the course to ride it arrives
  sooner and burns less, but has to cross back. AUTO never rides it.
- **Gusts:** inside a cross-current the push varies by up to plus or minus 40% over 5-10 s, so holding course is a
  steady little job, not a set-and-forget trim.
- Off AUTO the existing per-mission yaw bias and wobble stay; currents stack on top.

### 5.2 Correction burns: the fuel cost of steering [Claude, 20 Dec 2026]

The arcade answer to "burns": **the side thrusters burn fuel whenever the ship is fighting sideways.**

- **Main engine:** as built (fuel per metre rises with speed).
- **Thrusters (new):** fuel per second = `ThrusterBurnPerSec x` the yoke's magnitude, plus the share of lateral speed
  the ship is cancelling against a current. Holding the yoke hard over is expensive; a gentle early correction is cheap; a
  late panicky one costs three times as much for the same gap. That is the lesson the chart teaches.
- **The burn is felt:** a correction over half yoke gives a small sideways felt push (today's F2 path), so a sloppy
  navigator slides the drinks cart. Nothing new: it is the existing turn push.
- **AUTO crabs.** AUTO holds the course centre against any current, burning thruster fuel to do it. It is never lost,
  but on a windy leg it uses more fuel than a good crew, who drift with the gust inside the on-course band and correct
  once. (AUTO stays the safe, wasteful option, like AUTO docking.)

### 5.3 The nav chart instrument: the Plot-O-Matic [Claude, 20 Dec 2026]

A new instrument on the **copilot's half** of the console (one of the blank plates, `Docs/ShipLayout_Plan.md` section 2):
a backlit glass plotting table, tilted up, readable from both seats and from the cockpit door. It gives the copilot seat
a proper job: **navigator**.

- **Shows (top-down, north-up = the course ahead up, 4 km ahead and 1 km behind, scrolls with the ship):** the course
  line (a bold dashed Shuttle Orange line, bends drawn as arcs); the on-course band as two thin lines; the ship as a little
  gopher-shaped grease-pencil glyph with a **drift arrow** (where you will be in 10 s at this heading and current); current
  zones (striped bands and arrows); tailwind streams; known hazards (section 7) as hand-drawn outlines; forks and
  points of interest (section 8) with their labels; the station's approach gate at the end.
- **A forecast, not a radar.** The chart knows where fields, debris and currents are, not single rocks. Single rocks are
  still the radar's job (F4.6), so the navigator and the radar watcher are different jobs.
- **ZOOM knob:** LEG (the whole leg on one plate) or NEAR (4 km). Anyone can turn it; replicated, clicks on every machine.
- **PLOT button (Should):** draws a dotted grease-pencil line from the ship back to the course that costs the least fuel
  from here (a gentle curve, not straight). It fades in 10 s. The navigator presses it and reads it out; the pilot
  can't see the plate well while flying.
- **The course ball** (pilot's hood row, built) gains a small drift needle: which way and how fast you are sliding off.
- **HUD:** none beyond the pilot panel's existing OFF COURSE hint, which now adds the gap ("OFF COURSE: 260 m port").
  The chart lives in the world, per the quiet-HUD budget (`Docs/UI_Plan.md`).
- **Damage:** a Heavy Nose hit or a power surge (later) flickers the plate for 3 s. A broken antenna (F4) does not
  affect the chart: it is a printed chart plus dead reckoning, so it works even when the radar is dead. That gives the
  crew something to fly by after the dish is gone.
- **Build:** `UNavChartComponent` on the console draws to a 512x512 canvas render target at 15 Hz on every machine, from
  the chart (built locally from the seed) and the nav render state. Nothing new replicates for drawing except the zoom.

## 6. Fuel as the limit (stage N2)

### 6.1 The tank finally matters [Claude, 20 Dec 2026]

Today fuel is a dial: the refuel bill assumes the ship always arrives at 25%. From N2:

- **The refuel bill reads the real arrival level.** The depot fills the tank from whatever it is at docking. A frugal crew
  arrives at 35% and pays less; a wasteful one arrives at 5% and pays more. (economy-designer: the fuel price may need to
  rise so the spread is felt; today a full fill is 600.)
- **The budget** (PLACEHOLDERS): 100% on the pad, the taxi and climb cost about 40% as today, AUTO's main line on a calm
  leg costs about 30%, a windy leg on AUTO about 35%. A good crew on a windy leg: about 25-28%. A crew that takes every
  detour, flies flat out and corrects late: over 60%, so it runs dry.
- **The fuel dial** gets a red **RESERVE** band below 10% and a lamp; the pilot panel hint turns amber
  ("FUEL LOW: 8%, ease off").

### 6.2 Running dry [Claude, 20 Dec 2026]

- As built: with the tank dry the thrust stops and the ship coasts down to 40 m/s, the yoke still steers. New: **the
  thrusters stop too**, so a dry ship in a current drifts off course and can't correct. That is the real scare.
- **The reserve valve (co-op, Must):** a red wheel valve in the engine bay ("RESERVE: COMPANY USE ONLY"). Hold Use 3 s
  (the wheel squeals) to open it: **+8% fuel**, once per mission. It is in the engine bay, not the cockpit, so in a crisis
  someone has to run aft. Opening it adds a **"Reserve fuel used: 150"** line to the bill. (economy-designer)
- **Dry with the reserve gone:** the **Gopher Recovery Tug** comes (it already exists for people and the hull): after
  **20 s** dry, PA "Gibby's Roadside Assistance is on the way!", the tug arrives 30 s later and tows the ship along the
  course at 60 m/s to the approach gate (the tug flies the rest; no detours, no docking by hand that leg, AUTO docks).
  Ledger: **"Recovery tug: fuel run" 1,200** (category Fuel), and the arrival level is set to 0% (the full fill is billed).
  The run never fails from fuel (the 16 Dec rule: nothing outside fails a mission except a refused berth). TOWED for
  fuel blocks EXEMPLARY.
- On the pad the tank is always full (no carry-over between missions). The reward loop may sell a bigger tank later
  (`Docs/RewardLoop_Plan.md`; economy-designer to decide).

## 7. Hazards you steer around (stage N4)

The pilot now **chooses a path** through or round hazards, reading the chart.

### 7.1 Asteroid fields, routed [Claude, 20 Dec 2026]

The F4 field is built and stays as it is. What changes is where it sits:

- A field can sit **on the course** (today: fly through it) or **straddle it off centre**, so one side of the field
  ends 150-300 m off the course line. Going round means leaving the on-course band for 20-40 s: more time and fuel, no
  rocks. Going through is quick and risky. The chart shows the field's outline; the radar shows the rocks.
- AUTO always flies the course line, so it goes through.
- The F4 economy rule (hits per field by who flies) is unchanged for a field on the course.

### 7.2 Debris drifts (Must) [Claude, 20 Dec 2026]

A slow cloud of Gopher Spacelines junk (old cargo nets, galley carts, a vending machine, a lost suitcase) drifting
across the course at 2-5 m/s, 200-400 m across.

- Uses the F4 hit code with a new "junk" rock set: hits are **Light only** (it is soft), but each one rolls the F4.7
  windshield junk (35%), so the pilot loses the glass more often than in a rock field.
- Slow, so a good pilot can wait for it to pass (throttle down) or go round. The chart shows its outline and its drift
  arrow: the navigator calls whether it will clear the course in time.
- **Salvage inside:** 1-2 debris clouds per mission carry a **salvage crate** (section 8.3).

### 7.3 Solar flares: "Show the sun your belly" (Must) [Claude, 20 Dec 2026]

The ship's belly has the cargo hold and its heavy plates; the cabin windows don't. A flare is a timed event, not a place:

- **Warning:** the flare lamp on the console lights and Gibby's PA calls it: "Solar weather advisory! Kindly point the
  belly of the vehicle at the sun." 25 s warning. The sun's direction comes from the chart (the sun is a Far object, so
  the bends change where it is).
- **Cover:** for the 10 s flare, the ship is safe if its belly faces the sun (the sun within 45 degrees of straight
  down in ship space; a roll and a bit of pitch, inside today's 40 / 25 degree limits, or a turn off course in a bend), or
  if a **Large** asteroid or the planet is between the ship and the sun (a line test from the sun to the hull).
- **Uncovered:** the cabin lights flicker, the radio crackles, the radar fills with static for 15 s (like a dented
  antenna), every unbelted passenger gets -2 mood ("My fillings are humming!"), and the copilot's chart flickers. No hull
  damage. [economy-designer: -2 mood to all, no fee]
- **Partly covered:** cover for at least 6 of the 10 s counts as covered.
- Rolling to cover tilts the cabin (up to 25 degrees as built): crates slide, so the loadmaster has to strap first. That
  is the co-op beat.
- AUTO never takes cover. At most one flare per leg, 25% of legs (PLACEHOLDER).

## 8. Optional detours (stage N5)

A detour is **always optional**, always shown on the chart before it is reached, and always **pays off a risk**: it
costs time and fuel and can go wrong, and done well it pays more than it costs. AUTO never takes one.

### 8.1 Forks [Claude, 20 Dec 2026]

The chart becomes a small graph: the main line plus at most **2 branches** per leg. A branch leaves the main line at a
**fork** and rejoins it at a **merge** further on (no dead ends: you always come back to the course).

- A fork is marked by a striped buoy pair in space and a "Y" on the chart, 1,500 m ahead. The ship is on whichever
  branch it is nearer to 200 m past the split; until then the pilot can change their mind. The chart and the course ball
  follow the branch the ship is on.
- On a branch the lane bands, currents and progress work exactly as on the main line. ETA is the branch's length to the
  merge plus the main line's remaining length.

### 8.2 The shortcut through a rough patch (Must) [Claude, 20 Dec 2026]

A branch **shorter** than the main line (it cuts a bend: about 70% of the main line's length between the fork and
merge) through a **Static Patch**, a cloud of charged dust:

- Turbulence: a felt shake every 4-7 s (today's Turbulence motion impulse, `Sway` for passengers), cross-current gusts
  doubled, the radar at half range with static, the chart's drift arrow jittery.
- Saves time and fuel if flown steadily; costs mood (each shake -1 to standing or unbelted passengers) and a rough ride
  for the cargo. The "Fasten seat belts" sign is the team's job before the fork.

### 8.3 Salvage (Must) [Claude, 20 Dec 2026]

A **salvage crate** (a Gopher Spacelines crate stencilled "PROPERTY OF ANOTHER AIRLINE", a cargo crate with its own
mesh) floats in a debris drift or on a short branch.

- **Get it aboard:** come to a stop within **40 m** of it (station-keeping: the throttle's low end reaches 0 near a
  point of interest, as in the F7 approach), then a suited crew member goes out of the rear door on the tether (F6, built),
  grabs it (the F6c tow rule, built: a tethered spacewalker can tow a body) and reels in. Inside the hold it is a loose
  crate like any other and must be strapped.
- **Pays:** delivered at the depot with the cargo (the unload pad accepts it), **"Salvage: 350"** (category Bonuses).
  Lost overboard on the way, no fee: it was never yours. On a passenger run with no cargo unload, it is signed for by
  the depot desk at the Turnaround or the shore leave post. [economy-designer]
- **Goes wrong:** the ship drifts in a current while someone is outside (the pilot must hold station with thrusters:
  fuel), a debris hit while stopped, the crate tumbling into the hold door frame.

### 8.4 The distress call (Should) [Claude, 20 Dec 2026]

At most once per mission, 30% of legs: a crackly call on the radio ("Mayday, mayday, this is Captain Cone's Orbital
Ice Cream Parlour, we've lost our engine and the stock is melting!"), and a flashing beacon appears on the chart on a
branch 400-800 m off the course.

- **Answer it:** fly to it, stop within 40 m, a spacewalker clips a **tow line** from the hold to the van (the F6c tow
  rule, a new anchor point on the van), and the van is towed behind the ship to the merge, where its own tug takes over.
  While towing: the ship's top speed is capped at 80 m/s and the felt pushes from hard turns are doubled (the van yanks
  the ship). Or: the castaway (one alien in an apron) is brought aboard through the hold and rides in a jump seat
  to the station, if there is a seat free.
- **Pays:** **"Good Samaritan bounty: 600"** (category Bonuses) and every passenger aboard **+5 mood** ("What heroes!").
  Ignoring it costs nothing (Gibby: "Not our airline, not our problem!").
- **Goes wrong:** the tow line snaps on a hard turn (no bounty), the castaway gets lost in the cabin, the time cost
  makes the run late.
- A **side gig hook** for later (`Docs/SideGigs_Plan.md`): the van can be a smuggler's pick-up for a dossier holder.
  Not in this plan.

## 9. Manual docking, freer (stage N6)

F7 already lets the pilot fly the approach to the gate and a crew member back the ship in from the docking station.
This stage makes the approach **navigation** instead of a funnel.

- **No funnel** [Claude, 20 Dec 2026]: the last course segment ends 2,500 m from the station in open space, and the
  station's **approach gate** sits 80 m off the berth on a side that depends on the station's slow turn (any of 4 sides,
  from the seed; shown on the chart and by the gate's beacons). The pilot has to pick a line to it and bleed off speed in
  time: the throttle's low end reaches 0 in Docking (as built), and braking from 120 m/s to the gate's 15 m/s takes about
  25 s and fuel.
- **Overshoot is possible.** F7's rule that AUTO grabs a ship that is too fast still applies, but only to a ship that
  goes **through** the gate's ring. Pass outside the ring, or reach the station still above the gate speed without
  having threaded it, and you have missed it: Gibby's approach
  control calls "Go around!", AUTO takes the ship through a wide loop (reusing the F7 turnaround code; the yaw is still
  limited to 50 degrees off the approach line, so the loop is a scripted AUTO move, not pilot flying), and the
  approach starts again from 1,500 m. Each go-around costs about **35 s and 3% fuel**. Three overshoots: approach
  control flies the rest (no fee, the time is already lost).
- **No docking fees** [Jake, 18 Dec 2026]: a scrape or bump costs its damage and its kick, never a fee, and AUTO's
  back-in keeps its odds (F7D.5a). This plan adds no docking fee.
- **Traffic (Should):** another Gopher shuttle (and the odd tug) sits in the holding pattern. Approach control gives you
  a slot: arrive more than 20 s before your slot and you are told to hold (circle the station on AUTO for the time, or
  station-keep by hand, burning fuel). Clipping the other shuttle is an F7 bump.
- **The back-in from the docking station is unchanged** (F7D.3 to F7D.5b).

## 10. AUTO, in one place [Claude, 20 Dec 2026]

AUTO stays the safe, dull, wasteful option. It:
- flies the main line, follows every bend and crabs against every current (more thruster fuel than a good crew);
- never rides a tailwind, never takes a branch, never takes cover from a flare, never dodges;
- brakes early and never overshoots the station;
- on the default chart never runs dry.

So a crew that leaves everything on AUTO arrives on time, a bit poorer in fuel, with F4's AUTO hit rate in any field
on the course, flare static on 25% of legs, and no detour pay. A good crew beats it on fuel and pay; a reckless one loses
to it. That is the balance target for N0.

## 11. Co-op: 1, 2, 3 and 4 players

| Players | How it plays |
| --- | --- |
| **1** | AUTO for most of the leg; take the yoke for a shortcut, a field or the approach. The chart can be read from the pilot seat by leaning (it is in view, just small). Salvage needs AUTO station-keeping (AUTO holds still when the ship is stopped near a point of interest) while you go out. |
| **2** | Pilot and navigator. The navigator reads the chart and the radar and calls the corrections; one of you goes out for salvage while the other holds station. |
| **3-4** | Pilot, navigator, a spacewalker for salvage and the distress call, and someone in the back strapping cargo before a flare roll or the shortcut, or running to the reserve valve. |

Solo scaling: currents are 25% weaker when one player is connected at the start of Cruise (like F4's 6 crossers).

## 12. Server and client

- **Server (authority):** the chart seed and the branch the ship is on, the nav sim (currents, thruster fuel, bands),
  flare cover tests, salvage and distress states, the tug, every fee and bonus, mood changes.
- **Replicated:** `FNavChartNetState` on `UShipNavComponent`: chart seed, active segment index, branch choices made,
  flare state (none, warning, active, done) and its start time on the server clock, the distress state, the salvage
  crate's state. About 20 bytes; nothing per frame beyond today's nav state. The salvage crate and the van are ordinary
  replicated physics bodies outside the ship, which get the felt pushes like any body outside (F1 rule 4).
- **Every machine, cosmetic:** the chart built from the seed, the exterior placement, the chart instrument, the beacons,
  the current sheen, the flare lighting. A late joiner builds the same chart from the seed and the active segment.

## 13. Data: `FChartSpec` on `UMissionTemplate` [Claude, 20 Dec 2026]

One struct per contract (category "Mission|Chart"), all off by default:

| Field | Default | What it does |
| --- | --- | --- |
| `bEnabled` | false | Off: one straight segment (today). |
| `BendCount` | 2 (0-4) | Bends on the main line. |
| `MaxBendDeg` | 35 | Largest bend. |
| `CurrentZones` | 1 (0-3) | Cross-current zones. |
| `CurrentSpeedMs` | 3-8 | Range for the cross-currents. |
| `bTailwind` | false | A tailwind stream (Should). |
| `FieldPlacement` | OnCourse | OnCourse or OffCentre for the F4 field. |
| `DebrisDrifts` | 1 (0-2) | Debris clouds. |
| `FlareChance` | 0.25 | A flare on this leg. |
| `ShortcutChance` | 0.5 | A Static Patch shortcut branch. |
| `SalvageCount` | 1 (0-2) | Salvage crates. |
| `DistressChance` | 0.3 | A distress call (Should). |
| `bFreeApproach` | false | N6: no funnel, the gate's side from the seed. |

Later destinations (the Moon, Mars, `Docs/Vision.md` destination ladder) tune these: a calm tutorial lane, a windy
Mars run, a debris-heavy station route.

## 14. Debug (not in Shipping; server-run like the `Nav*` commands)

`NavChart on|off|template`, `NavChart seed <n>`, `NavChartStatus` (segment, S, band, current, fuel per second on
thrusters, branch), `NavCurrent <ms> [deg]` (force a current), `NavFlare` (start the warning now), `NavDistress`,
`NavSalvage`, `NavFuel <percent>` (built), `NavTowFuel` (call the fuel tug now), `NavGoAround`.
`NavStatus`'s line gains `seg 2/5 S 1840 m | ON COURSE | current 5 m/s port | thr fuel 0.3%/s`.

## 15. Test plan (editor-operator, 2-player PIE, listen server + 1 client, then `Net PktLag=100` and 200 with 2% loss)

1. `NavChart off`: a cargo and a passenger run fly exactly as today (Cruise 45 / 120 / 90 s on AUTO). The regression
   gate for every stage.
2. `NavChart on`, AUTO all the way: the bends wheel the stars the same way on both screens, the sun sweeps, Cruise ends at
   the AUTO time, AUTO crabs through the current, fuel on arrival matches the N0 sim within 2%.
3. The client pilots: leave the course on purpose, ride off course for 30 s (nag once, mood -1 once), come back; hit
   the chart edge; the ETA grows by the right amount on both machines.
4. The navigator (host) on the copilot seat reads the drift arrow and PLOT; the pilot (client) follows the call.
5. Run dry: `NavFuel 3`, fly hard: thrusters stop, drift in the current, open the reserve valve (client), run dry again,
   the tug comes and tows, the bill shows the fuel run and a full fill.
6. A flare: roll belly-to-sun in time (covered), then a second run uncovered (static, mood, no damage); behind a Large
   rock (covered).
7. Each detour: the shortcut, salvage with a client spacewalker and the host holding station, the distress tow and a
   snapped line, the castaway in a jump seat.
8. Free approach: a clean one, an overshoot and the go-around, three overshoots.
9. Late join mid-leg on a branch: the same chart, the same branch, the same flare state.
10. 4 players: one each on pilot, navigator, spacewalker and loadmaster, a full mixed run.

## 16. Build stages

Each stage is small enough to test alone. Editor-operator wires and tests each one; reviewer-qa reviews and updates
`Docs/Mechanics.md` after each. **Queued after milestone 4E (Earth launch E1-E6 and the dome terminal T1-T4).** Nothing
starts before Jake approves this plan.

- **N0. Numbers and sims.** economy-designer sets every PLACEHOLDER in sections 4-9 (fuel budget and price spread,
  thruster burn, the reserve and fuel tug fees, salvage, the bounty, mood numbers), adds a `Data/Milestone4N_Nav.csv`,
  and runs the checks in section 17. [economy-designer]
- **N1. The chart and the bending course.** Chart space, course segments and bends, the nav state measured against the
  segment, the exterior in chart pose, AUTO following bends, the three lane bands, progress and ETA along the course,
  `FChartSpec` (bends only), debug. Regression: a straight chart is today. [physics-netcode; editor-operator]
- **N2. Fuel as the limit.** The refuel bill reads the arrival level, the thruster fuel, the RESERVE band and lamp, the
  reserve valve, the fuel tug. [gameplay-coder: bill, valve, tug, fees; physics-netcode: fuel sim and thrusters off when
  dry; editor-operator]
- **N3. Drift and the Plot-O-Matic.** Currents and gusts, AUTO crabbing, the off-course nag, the chart instrument on
  the copilot half with ZOOM, the course ball's drift needle, lane beacons (V2) if not built; PLOT and the tailwind are
  Should. [physics-netcode: currents; gameplay-coder: the chart instrument and nag; pipeline-artist: the plate, knob and
  beacons from the art brief; editor-operator]
- **N4. Hazards to steer around.** Off-centre fields, debris drifts (junk set, windshield rolls), solar flares (warning,
  cover test, effects). [physics-netcode: debris and the cover test; gameplay-coder: flare lamp, PA, moods;
  pipeline-artist: junk meshes, flare look; editor-operator]
- **N5. Detours.** Forks and branches, the Static Patch shortcut, salvage (crate, station-keeping, the pay), then the
  distress call (Should: the van, the tow line, the castaway). [physics-netcode: branches, station-keeping, the tow;
  gameplay-coder: radio, bounty, salvage pay, castaway; pipeline-artist: crate, van, buoys; editor-operator]
- **N6. The free approach.** No funnel, the gate's side from the seed, overshoot and the go-around, traffic (Should).
  [physics-netcode; gameplay-coder: approach control's PA and the slot; editor-operator]
- **N7. Review.** 2- and 4-player tests (section 15), turn `FChartSpec` on in the contracts, art review, the Mechanics
  entry, Gotchas. [reviewer-qa, art-director, editor-operator]

Order: N0, then N1, then N2 and N3 (N2 is mostly gameplay-coder, N3 mostly physics-netcode plus the instrument; they can
run in parallel if they keep to separate files), then N4 and N5, then N6, then N7. N3's art (the plate, beacons) can
start during N1.

## 17. For economy-designer: what to check (N0)

Rules the numbers must keep:

1. **AUTO all the way is safe but not best:** a clean crew on AUTO nets less than a clean crew that flies well, by a
   visible margin (aim 150-300 a run), and never fails or runs dry on any chart the spec allows.
2. **Detours pay on average when done well, and lose when done badly.** Salvage and the distress bounty beat their time
   and fuel cost for a competent pair; a crew that loses the crate, snaps the line or runs dry on a detour loses money.
3. **The shortcut is a real trade:** it saves time and fuel, and costs about as much in mood and cargo knocks as it saves
   for a sloppy crew.
4. **Running dry is worse than flying carefully, always:** the fuel tug plus a full fill beats any saving from flying
   fast. The reserve valve fee is less than the tug but not free.
5. **Flares are a mood hit, not a money sink:** an uncovered flare costs less than a near miss in a field.
6. **The fuel price spread** between a frugal and a wasteful crew is visible on the results (aim at least 200).
7. **Pay a minute (M2)** still holds for every run type with the longer windy legs and the detours.

Add a nav section to `Docs/Economy.md` and the rows to a new `Data/Milestone4N_Nav.csv`.

## 18. Art for the art-director brief

- **The Plot-O-Matic:** a 60s backlit plotting table on the copilot's half: glass plate, brass bezel, grease-pencil
  graphics (Shuttle Orange course, Hull Cream bands, cyan currents), a chunky ZOOM knob and a PLOT push button.
- **Course buoys:** fork markers (striped Orange and Cream, a "Y" sign), the approach gate's beacons (built in F7).
- **Currents:** a sideways sheen in the space dust, never a solid ribbon; the tailwind stream a soft glowing ribbon.
- **Debris drift:** low-poly galley carts, cargo nets, a vending machine, suitcases, in Gopher colours, faded.
- **Static Patch:** a purple-grey dust cloud with lightning ticks, readable from 2 km.
- **Solar flare:** the sun swells, the cabin goes over-bright amber through the windows, the shadows of the window
  frames sweep; the belly plate is the "safe side".
- **Salvage crate**, **Captain Cone's ice cream van** (a little retro space van with a giant cone on its roof), the
  castaway in an apron.
- **Reserve valve:** a red wheel valve with a "COMPANY USE ONLY" tag on a wire.

## 19. Calls made (Claude, 20 Dec 2026, while Jake was away; change any)

1. The course bends (up to 4 bends, 35 degrees each, 1.5 deg/s) instead of letting the ship turn anywhere: freer views and
   real navigation with no change to the flight model, and no backwards flying.
2. A wide off-course band (600 m) between the course and the chart edge: room to be wrong and to route round things.
3. Correction burns are the side thrusters burning fuel while you steer; no separate "burn" control.
4. The navigator gets a chart instrument on the copilot's half, a forecast rather than a second radar.
5. Fuel reads into the refuel bill, the reserve valve sits aft, and the tug tows a dry ship (1,200); fuel never fails a
   run.
6. Solar flares are dodged by showing the sun the belly or hiding behind a big rock.
7. Detours always rejoin the course, are always optional and AUTO never takes them.
8. The free approach can overshoot; a go-around is AUTO's loop and costs time and fuel. No docking fees (Jake's
   18 Dec rule stands).
9. The whole plan is off by default per contract until N7 passes, so today's runs keep working.

## 20. Open questions for Jake (defaults chosen; change any)

1. **Build order.** Default: these stages go right after the Earth launch and the dome terminal (milestone 4E), before
   milestone 5 resumes with stage 17 (vitals and death). Or after stage 17?
2. **How lost can you get?** Default: 600 m off the course is the edge. A wider edge (2 km) means more freedom and more
   time lost; a narrower one keeps runs tight.
3. **The distress call** is a Should (after salvage). Keep it, cut it, or make it Must?
4. **Holding-pattern traffic** at the station is a Should. Worth it?
5. **Does fuel carry over** between missions (arrive low, start the next one low unless you refuel fully)? Default: no,
   every mission starts full.
