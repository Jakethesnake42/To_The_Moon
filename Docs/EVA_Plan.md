# EVA Plan (milestone 4F, stage F6: the airlock and outside repairs)

**Status (17 Dec 2026): F6a (airlock, suit, tether, rails, floating) is written in C++ and reviewed by reading, not yet placed or
PIE tested (see "Review and playtest checklist F6a" at the end). F6b (outside jobs) is built and passed most of the editor-operator's 2-player test, fixes in 6931b85, retest running (see "Playtest checklist F6b"). F6c: the gameplay half (outside state, unclip, beacon, tug, fees) is written, not yet PIE tested (18 Dec 2026, see "F6c build split and interface").** Owner: game-designer. Build spec for stage F6 of
`Docs/ShipFlightDamage_Plan.md` (section 6, "Outside repairs (EVA)"), which stays the summary; this doc is the detail
the coders build from. Numbers marked PLACEHOLDER are starting values for playtest; money numbers belong to
economy-designer (`Docs/Economy.md`, "Ship damage"). Every design call here was made by Claude while Jake was away and is
marked **[Claude, 17 Dec 2026]**; change any of them.

> **Layout change (Jake, 17 Dec 2026): the hold is the airlock.** There is no airlock room on the port side any more.
> The rear cargo door is the outer hatch, the wheel door in the new bulkhead between cabin and hold is the inner door,
> and CYCLE vents the whole hold. The suit locker and reels move to the cabin side of that bulkhead, the D-rings to the
> rear door's jambs, and the rail network is rebuilt for a symmetrical hull with the engines under the wings at the back.
> The rules in this doc (refusals, suits, tether, rails, floating, jobs, adrift) stand; where this doc says "airlock
> room", read "the hold", and where it says "outer hatch", read "the rear door". Locations, the loose-cargo rule and the
> rear door's controls in Flight: `Docs/ShipLayout_Plan.md` sections 1, 5 and 8. **The F6a PR is held until that layout
> is in.**

Read with: `Docs/ShipFlightDamage_Plan.md` (the key decision, sections 3-6, the F1 and F3 APIs),
`Docs/PassengerRuns_Plan.md` (stage 11 outside state and life ring, stage 9 airlock), `Docs/MissionFlow_Plan.md` 6c and
6d, `Docs/Economy.md` "Ship damage" (decisions 2 and 3: dents banged out outside, a planned EVA is free).

## Goal and player fantasy

"Somebody has to go out there." Going outside is the scariest, slowest and funniest job on the ship: you suit up,
clip on, cycle the airlock, and clamber hand over hand along a rail while the stars wheel past because your pilot
can't fly straight. Outside you finish what the inside crew started: the patched hole gets a proper plate, the bent
thruster gets bent back, the dish goes back on its mast, the junk comes off the windshield.

What makes it co-op: **the spacewalker depends on the pilot** (every hard turn yanks them off the rail), **on the
inside crew** (a hole must be patched inside before it can be riveted outside) and **on whoever minds the reel**
(reel them in, lock the line short when the pilot shouts "rocks!").

What makes it funny: the stars spin because the pilot is dodging; the spacewalker floats out to the end of their
tether and bounces back like a yo-yo; a dropped mallet dangles from their belt and bonks the hull; passengers wave
through the porthole.

## What F6 builds (in three PRs)

| PR | What | Scope |
| --- | --- | --- |
| **F6a. Airlock, suit, tether, moving outside** | Suit locker and suit, airlock room with the inner wheel door, CYCLE panel and outer hatch, the tether and reel, grab rails, floating and suit puffs, felt motion and grip break, brace, the CREW OUTSIDE lamp, the arrival reel-in | Must |
| **F6b. The outside jobs** | Bang out a dent (mallet), rivet a plate over a patched hole, scrape the windshield, bend and bolt a thruster, re-seat the antenna dish; tool lanyards | Must (dent, rivet, scrape), Should (thruster, dish) |
| **F6c. Adrift and the tug** | Unclipping, adrift crew, the minimal shared outside state, suit beacon timer, Gopher Recovery Tug pickup and crew respawn; asteroid shake-offs | Must (tug, so nobody is lost), Should (shake-offs) |

F6a and F6b can be tested on their own with the debug commands (no damage source needed: `ShipDamage <Zone> <State>`
from F3). F4 (asteroids) and F5 (inside patching) make the full loop, but F6 does not wait for them: rivet testing
uses `ShipDamage CabinPort Patched`.

**Order with F4/F5 [Claude, 17 Dec 2026]:** build F4, F5, then F6a-c, then F7, as the plan lists. If F5 slips, F6a can
start in parallel (different files: F6 lives in `Source/ToTheMoon/EVA/`).

## The airlock room

**Superseded location (17 Dec 2026):** the room is now the hold; see the note at the top and `Docs/ShipLayout_Plan.md`
section 5. The location bullets below (port side of the hold, the room's walls, "Where the room goes") no longer apply.

One small room, about 2.5 x 2 x 2.4 m, off the **port side of the hold, aft of the cabin door** (editor-operator picks
the exact spot so every outside job point is within 22 m of the outer hatch; see "Reach"). It is the airlock stage 9
of `Docs/PassengerRuns_Plan.md` uses later, so it is built once, here.

- **Inner door:** a round door with a wheel. Hold Use 2 s to seal, 2 s to unseal and open. A red/green seal lamp
  above it on both sides. (Stage 9's spec; F6 builds it.)
- **CYCLE panel** (inside the airlock room, by the outer hatch, and a twin on the hold side of the inner door): one big
  button and three lamps, SEALED / CYCLING / OPEN. Press: if the inner door is sealed, the room cycles (5 s
  PLACEHOLDER: hiss, the lamps step, frost on the porthole) and the outer hatch swings open. Press again to close the
  outer hatch and repressurise (5 s), after which the inner door can be opened. **This is the safe cycle**: it is
  refused while the inner door is open ("INNER DOOR OPEN" buzz), and refused while **any unsuited person** (crew,
  passenger or stowaway) is in the airlock room ("UNSUITED PERSON IN AIRLOCK"), so the free cycle can never be used as
  a free jettison that dodges the stage 9 recharge ladder. Closing the hatch is refused while a clipped tether is out
  past the hatch ("CREW OUTSIDE"); an adrift crew member doesn't block it. The unsafe Express Disembarkation lever with the
  faulty interlock is a different control that stage 9 adds to the same room. **[Claude, 17 Dec 2026]**
- **The safe cycle costs nothing** (Economy decision 3): no recharge fee, no air gauge, no limit. Only the stage 9
  lever has the recharge ladder.
- **When the hatch may open:** only while the nav mode is **Flight** (Cruise and In-flight Events). Parked, Ascent,
  Docking and Docked refuse with a [Ship] line ("Outer hatch locked: we're docked. Use the door like a normal
  person."). **[Claude, 17 Dec 2026]**
- **Air:** with the outer hatch open the airlock room is vacuum. An unsuited person who **walks in** while the hatch is
  open is pulled out (the stage 11 outside system, cause `Self`; F6c builds the minimum, see "Adrift"). Loose props in
  the room go out too (lost overboard, existing). (17 Dec 2026: changed for the hold-as-airlock. The safe cycle pumps
  the hold down first, so nothing is blown out; loose things are warned about (LOOSE CARGO) and are lost only if the
  flying slides them out of the open door. `Docs/ShipLayout_Plan.md` section 5.)
- **The stage 9 lever and an EVA:** the Express Disembarkation lever (stage 9) is refused while the EVA hatch is open
  or any tether is clipped on ("SPACEWALK IN PROGRESS"). The lever's cycle uses the same outer hatch, which shuts by
  itself after a lever cycle.
- **Where the room goes [Claude, 17 Dec 2026]:** this location (port side of the hold, aft of the cabin door) replaces
  stage 9's "a small room off the cabin" in `Docs/PassengerRuns_Plan.md`; stage 9 builds on this room.
- **Hull plate rack:** on the airlock wall, 4 hull plates (1 m square, 6 kg PLACEHOLDER). The rack refills at
  MissionStart. Four is more than any run needs; running out is a sign the crew is riveting the wrong things.
- **Tether reel:** a drum with a crank handle and a LOCK lever on the hold side of the inner door, its line running
  through the wall to a **D-ring clip point** beside the outer hatch. One tether per suit (two reels on a 2-suit ship).
- **Suit locker:** beside the inner door, hold side. Two suits **[Claude, 17 Dec 2026]**: in a 4-player crew at most two
  are outside at once, which keeps two inside (pilot and reel).

**Authority:** server owns the inner door seal, the cycle state, the hatch, the rack count, who wears which suit.
Clients animate doors and lamps from replicated state.

## The suit

- **Put it on:** hold Use on the suit locker 5 s PLACEHOLDER (a wiggle into the suit, helmet clunks down). Take it off:
  hold Use on the locker 3 s.
- **What it changes inside:** walk x0.8, no sprint, the helmet frame narrows the view a little (a vignette with rivets,
  not a hard mask), your voice gets a radio crackle filter (Could). You can still carry, grab and work.
- **What it gives outside:** you don't need a bubble helmet and ring; you have suit puffs and a tether D-ring; your
  suit beacon counts down only if you come adrift (F6c).
- **Suit colour (Jake, 17 Dec 2026):** each player has their own suit colour, picked from eight: **red, yellow, green,
  blue, purple, white, black and orange**. The colour is the player's, not the suit's: whoever puts on a locker suit
  wears their own colour (the suit body material takes a per-player colour parameter). Two players never share a
  colour in one crew: each player picks a colour in their profile and keeps it (saved locally), and a joining player
  whose colour is taken gets the next free one in the list order. The server assigns and replicates it on the player
  state. The helmet band and pips from the art brief stay as a second marker for colour-blind players. The black suit
  needs a light trim and its chest lamp to stay visible against space (art-director's call).
- **Suit lamp:** a chest lamp so others can see you against the stars; it blinks amber while you are unclipped.
- **Drop and join:** a player who drops while suited leaves the suit in the locker (server returns it). A suited
  player who drops while outside is removed with the pawn; nothing to rescue, and the suit and tether go back to the
  locker and reel.
- **Not on the pad:** suits work in any phase, but the outer hatch only opens in Flight, so a suit on the pad is a
  costume. That is fine (Mascot Duty-style side gigs can use it later).

## Getting out: the sequence

1. Suit up at the locker (5 s).
2. Step into the airlock room, seal the inner door (2 s on the wheel; someone inside or you yourself).
3. **Clip on:** hold Use on the D-ring clip point 1 s. Your tether now runs from the reel to your suit. The wrist
   strip shows `TETHER 0/25 m`. The CYCLE button refuses to open the hatch if anyone suited in the room is **not**
   clipped on ("CLIP ON FIRST"), so the first trip out is always safe. **[Claude, 17 Dec 2026]**
4. Press CYCLE (5 s). The hatch opens onto the stars.
5. Grab the rail by the hatch (Grab, see "Moving outside") and pull yourself out.

Coming back is the same in reverse: float or climb into the room, press CYCLE (closes the hatch, repressurises, 5 s),
unclip (1 s, optional: the tether reels back into the wall when you unclip inside), unseal the inner door.

Best case from locker to hull is about 15 s; a typical job trip (out, one or two jobs, back in) is 45-70 s. That is why
a cargo leg with an asteroid field gets about 90 s of Cruise (accepted 16 Dec 2026, set in F4).

## Moving outside

Outside, the crew member is a real pawn next to the still ship (the ship never moves; the starfield, planets and
hazards move around it from the nav state). There is no gravity outside the hull. **Two movement modes plus the
tether** **[Claude, 17 Dec 2026]**:

### On a rail (the safe way)

- **Grab rails** run along the hull: a line along each flank, a ring round the nose, short spurs to each thruster pod,
  the antenna mast and the engine nozzle. They are spline actors (`AGrabRail`) with junctions.
- **Grab** (the existing Grab input) within 80 cm of a rail: your hands lock on. W / S move along the rail at 150 cm/s
  PLACEHOLDER, hand over hand (a looping arm animation, the camera bobbing gently). At a junction the branch closest to
  where you look wins. A / D lean to the side of the rail (to reach a job point next to it) but don't move you.
- **Your hands are busy:** while on the rail you can hold one tool (it is in your free hand) and use it on a job point
  within 1.5 m of where you hang. That is enough for every job; you never need to let go of the rail to work.
- **Let go:** release Grab: you stay where you are with whatever velocity you had (almost none). Jump while holding a
  rail = **push off** toward where you look at 250 cm/s PLACEHOLDER, the fast way across a gap.
- **Brace:** hold Brace (Left Ctrl) while on a rail: you stop moving and grip with both hands (the tool hangs from its lanyard).
  A braced crew member is never shaken off. This is the "Rocks! Brace!" callout. **[Claude, 17 Dec 2026]**

### Floating (the scary way)

- Off a rail you float in a straight line, at most **300 cm/s PLACEHOLDER relative to the ship** (the felt push and
  puffs can't build up past it). **Suit puffs:** Jump gives a small puff toward where you look, 80 cm/s
  each, 6 puffs per 10 s PLACEHOLDER (stage 11 gives an unsuited floating crew member 3 per 10 s; the suit has
  better jets). A puff gauge on the wrist strip.
- Pass within 80 cm of a rail while holding Grab and you catch it (a clunk and a lurch).
- You can bump off the hull (soft bounce, no damage).
- **Planned (Jake, 20 Dec 2026): F6e "Suit thrusters", the Gibby Jets.** Clipped-on spacewalkers get continuous thrust
  on all axes, a station hold and a propellant tank; the puffs above stay as the emergency mode (unclipped or an empty
  tank). See "F6e: Suit thrusters, the Gibby Jets" at the end of this doc.

### The tether

- **25 m PLACEHOLDER** (30 m from the layout pass, `Docs/ShipLayout_Plan.md` section 1; the 25 m figures in the tests
  below become 30 m and the 22 m reach checks become 27 m) of line from the reel to your suit. It behaves like the fuel hose (a maximum-length tether, not a
  physics rope), but it is a **new constraint on a character**, modelled on `UHoseTetherComponent` rather than reusing
  it (that component pulls a physics prop, its `TetheredActor`). Inside the length nothing happens; at the end you stop and bounce back a
  little (a yo-yo, 30% of your outward speed). A cosmetic cable is drawn from the D-ring to your back, sagging with the
  slack (it never collides, never wraps; wrapping round a thruster is a Could).
- **The reel** (inside, hold side): hold Use on the crank to reel in at 150 cm/s PLACEHOLDER: the tether's maximum
  length shrinks, pulling the spacewalker in (off their rail if they aren't braced). Flip the **LOCK** lever: the
  maximum length is held at the current length, so a shaken-off spacewalker only floats as far as the line already
  out. Unlocked, the line pays out freely as they move. **[Claude, 17 Dec 2026]**
- **Self-reel:** the spacewalker can hold Reel (R) to reel themselves in at 60 cm/s PLACEHOLDER, so solo works. A
  friend on the crank is 2.5x faster.
- **Reach [Claude, 17 Dec 2026]:** (the new ship is about 26 m long, so the layout pass raises the tether to 30 m and the
  reach rule to 27 m of rail path from the rear door's D-rings: `Docs/ShipLayout_Plan.md` section 1.)
  One tether reaches every job on the current ship. editor-operator places the
  airlock and the rails so the furthest job point (the nose ring, the far thruster) is no more than 22 m of rail path
  from the D-ring. A longer ship later gets a second clip ring part-way along (re-clip to move on), not a longer line.

### Felt motion: why the pilot matters

The plan's point 4: bodies outside the hull get the same felt push as loose things inside. Concretely:

- Every tick, a crew member outside gets the nav state's felt push as an acceleration, the same push F2 gives loose
  bodies inside. physics-netcode: `GetFeltPushWorldCmS2()` is the smoothed render value; prediction needs a value both
  the owner and the server compute the same way from the replicated nav state (your call which). On a rail it shows as a sway of the camera and arms; floating,
  it moves you (a turn left drifts you to the right of the ship).
- **Grip break:** a felt push above `GripBreakCmS2` (300 cm/s², PLACEHOLDER, the same as the inside
  `HardManoeuvreThresholdCmS2`, so "a hard turn that kicks crates inside" = "a hard turn that shakes you off the rail")
  throws an unbraced spacewalker off the rail with that push as velocity. They float to the end of the tether and
  bounce. A braced one only sways. AUTO never kicks inside, so AUTO never shakes anyone off. **[Claude, 17 Dec 2026]**
- Lane wall bumps shake everyone outside off their rail (unless braced), same as they kick inside.
- **The CREW OUTSIDE lamp:** a Signal Blue diamond lamp on the flight console (status info, not damage: orange glow means "damaged but holding" on the hull board), lit while anyone is outside
  the hatch, and the pilot panel line "2 crew outside". Clipped and on the hull = steady; anyone adrift = flashing with a
  buzzer. The pilot always knows.
- **The hull camera monitor (Jake, 17 Dec 2026):** a small round 60s monitor on the flight console beside the CREW
  OUTSIDE lamp shows the spacewalker. It is a scene capture from one of three fixed hull cameras (nose, mid-ship
  dorsal, aft by the engine nozzle) and switches by itself to the camera closest to whoever is outside (with two
  outside, the one furthest from the hatch; the pilot can flip cameras with a toggle beside it). It is dark when nobody
  is outside, shows static while the antenna zone is Broken (the same rule as the radar scope), and renders at low
  resolution and low rate (about 10 fps) on the pilot's machine only, so it costs little. It shows where the spacewalker
  is; the pilot still has to warn them about rocks, so the shouting stays.

### Hazards while outside (F6c, Should)

- An asteroid hit on a zone within 4 m PLACEHOLDER of a spacewalker shakes them off (unless braced) with a push away
  from the hit. A near-miss shove (F4) counts as a felt push and can break grip like a hard turn.
- Rocks never hit a person directly and never cut a tether in F6 **[Claude, 17 Dec 2026]**: losing someone outside has to
  come from a choice (unclipping, a side gig, a prank within limits), not bad luck. A Could: a micrometeor squall nicks
  the tether and the reel lamp warns "LINE FRAYED: reel in".

### When the ship arrives

When Arrival starts (nav mode Docking), the PA calls "All spacewalkers, return to the ship", the hatch stays open,
and every clipped-on spacewalker is reeled in automatically at 300 cm/s PLACEHOLDER (rails ignored, a funny limp tow).
Whoever is still outside when the docking brake fires is set down inside the airlock room, the hatch closes, and the
results get a funny stat ("Hauled in by the tether: Zib"). No fee. Anyone adrift is collected by the tug at once
(existing stage 11 rule: nobody is outside when the depot appears). **[Claude, 17 Dec 2026]**

## The outside jobs (F6b)

Every job sits at a **job point** on the outer hull of a zone actor (new: `AShipDamageZoneActor::GetOuterJobWorldTransform()`,
the twin of the inside `GetHoleWorldTransform()`; an editor-placed scene component `OuterJob` on each zone actor). Job
points show nothing special: the damage itself is the marker (a dent, a riveted patch, a bent pod, an empty mast, junk
on the glass). A small floating tool icon appears when you hang within 1.5 m holding the right tool.

**Tools outside** live in the airlock room on a tool board: hull mallet, rivet gun, scraper, pry bar, and the wrench
(the inside repair kit's wrench works too). Each outside tool has a **lanyard**: picked up in the airlock it clips to
the suit belt; let go outside and it dangles on a 60 cm cord, bonking the hull, instead of drifting off. Grab it again
to take it back in hand. Hang it back on the board to unclip it. **[Claude, 17 Dec 2026]**

| Job | Zone states it fixes | Tool | What you do | Time (PLACEHOLDER) | Result |
| --- | --- | --- | --- | --- | --- |
| **Bang out a dent** | Dented, any zone (hull and parts) | Hull mallet (2 kg) | Swing at the dent: 5 hits (Use, 0.6 s apart). Each hit clangs and visibly flattens the panel a step | about 5 s at the point, about 15 s with the trip | Fixed |
| **Rivet a plate** | Patched (nose, cabins, hold, engine bay) | Hull plate (6 kg) + rivet gun (3 kg, battery) | Bring a plate from the rack. Hold it over the patch: it snaps flush when within 40 cm and 30° (the aim-and-push snap of the fuel nozzle). Then 4 rivets: Use the rivet gun on each corner, 1.5 s each | about 10 s at the point | Fixed |
| **Scrape the windshield** | Nose junk (`JunkTray`, `JunkTape`, `JunkFoil`) | Scraper (1 kg, long handle) | Hold Use and drag across a piece: 3 strokes per piece. Each piece peels off and tumbles away into space | about 3 s per piece | `ClearNoseJunkPiece` |
| **Bend and bolt a thruster** | Broken (left or right thruster) | Pry bar (3 kg) + wrench | Pry: hold Use on the pod while braced or on a rail, pull back (mouse down) for 3 s; the pod creaks back into line. Then 3 bolts with the wrench, 1 s each | about 8 s | Fixed |
| **Re-seat the antenna dish** | Broken (antenna) | Your hands + wrench | The broken dish hangs off the mast on its cable (a 3 m tether, the hose rule). Grab it (10 kg, slow to swing), line it up with the mast socket and push: it clunks in (the nozzle snap). Then 2 bolts with the wrench | about 10 s | Fixed |

**Rules [Claude, 17 Dec 2026]:**
- **A Holed hull zone cannot be riveted.** The air rushing out blows the plate off the hull ("the plate won't seat
  against the draft"). Patch it inside first (F5), then rivet it outside. This is the inside-outside two-step of the
  plan, and the reason the inside crew and the spacewalker need each other. The plate drifts away from the hole on a
  failed try. A plate let go outside drifts away and is lost: plates have no lanyard because they are big and the
  rack has spares.
- **A broken part (thruster, antenna) has no inside step.** Outside only, as the plan says.
- **Dents are the cheap, common outside job** (Economy decision 2): the reason a spacewalker goes out even when no hole
  needs riveting. A run with three dents is worth one trip.
- **The nose** is riveted with the same hull plate; Fixed swaps in the clean windshield mesh (F3 art). No separate
  windshield pane prop.
- **The scorched engine nozzle** (F3 `bScorched`) stays cosmetic in F6: nothing to do outside. F7 may tie it to the
  throttle cap.
- **Two-person speed-up:** a second crew member outside at the same job halves the time of the hold-type step (holding
  the plate while the other rivets, bracing the pod while the other pries). Without them the plate sticks itself on
  with magnetic clamps after 2 s (solo mode), and the pod can be pried alone while on a rail. Solo is slower, never
  blocked.
- **Fire is inside only.** A zone that is burning can still be riveted from outside (the fire is inside the wall); the
  bill counts the fire separately (F3).
- **A Fixed zone can be hit again** (F3: Fixed goes to Dented on a Light hit).
- **Repairs after the clamps lock don't change the bill** (F3: the bill freezes at Docked). The hatch can't open once
  Docking starts anyway.

**Server:** each job point has a server-side progress (hits, rivets, strokes, bolts, pry seconds). The tool use is
sent as the existing Use RPC with the job point; the server checks the tool, the zone state, the distance (1.5 m)
and the cooldown, then advances progress and calls `UShipDamageComponent::SetZoneState(Zone, Fixed, "EVA")` or
`ClearNoseJunkPiece`. Progress resets if the zone's state changes under you (a new hit). Clients play the swing, sparks
and clangs at once (predicted) and the panel steps from replicated progress.

## Adrift (F6c)

A suited crew member comes **adrift** when they are outside the hatch with no tether clipped.

- **Unclipping:** hold Use on your own D-ring 1.5 s (the wrist strip warns "UNCLIPPING..."). Why would anyone? A side
  gig ("Human Cannonball"), showing off, or to swap to the second clip ring on a longer ship later. Nobody is ever
  unclipped by accident in F6. **[Claude, 17 Dec 2026]**
- **Adrift you** float with your puffs (6 per 10 s) and can grab any rail to get back on the hull. Inside the hatch
  again = safe. Grab the D-ring outside the hatch to clip back on (1 s).
- **The outside state (the shared minimum):** F6c builds the outside-state component that stage 11 of
  `Docs/PassengerRuns_Plan.md` extends: on every person (crew now, passengers in stage 11), replicated: `Inside`,
  `OutsideTethered` (a planned EVA: never counts as "outside" for fees or the tug), `Adrift` with a cause tag and a
  timer. F6 uses causes `Self` (unclipped yourself) and `Event` (shaken off by a hazard **while** unclipped). Unclipping
  outside is **not** a planned EVA: the Economy "spacewalk report" (150) applies to anyone who has been adrift, even if
  they clip back on a second later. Stage 11
  adds the life ring, passengers and the rescue bonus on top; stage 9 adds `Lever` and `Interlock`.
- **Suit beacon timer:** an adrift spacewalker's suit beacon blinks and counts down 60 s PLACEHOLDER (longer than the
  45 s float ring of an unsuited person: the suit is better kit). Back on the hull or inside before it ends = no tow
  fee (the spacewalk report still stands). Adrift more than 60 m PLACEHOLDER from the hull = the tug comes at once
  (keeps everyone inside the level bounds). When it ends, the Gopher Recovery Tug honks and collects them 10 s later: the crew member respawns in the crew
  quarters after a 10 s wait, still suited, the suit's tether reel resets. Fees as stage 11 (spacewalk report and crew
  tow; Economy "Airlock and recovery"), because that is a person adrift, not a planned EVA.
- **Rescue without the life ring:** before stage 11 exists, a friend can go out on their own tether, grab the adrift
  crew member (Grab on a person, the carry rule) and climb back. After stage 11, the life ring works on them too.

## Co-op: 1, 2, 3 and 4 players

| Crew | How it plays |
| --- | --- |
| **1** | AUTO on (no kicks), no hazard running: suit up, clip on, go out, fix, self-reel back if you float off. Slower but always possible. If a field is coming, the radar warns; brace or get in. |
| **2** | The natural split: one flies, one goes out. The pilot flies gently or puts AUTO on, calls "Rocks! Brace!" from the radar. The spacewalker self-reels. Patch-then-rivet means the pilot sometimes has to patch inside first (AUTO on). |
| **3** | Pilot, spacewalker, and the inside crew member who patches holes and minds the reel (and locks it short when the pilot shouts). |
| **4** | Pilot, reel-and-patch, and two outside on the two suits: one holds the plate, one rivets; or two jobs at once. |

**Join late:** a player joining mid-flight spawns in the crew quarters (existing) and can take the free suit.
**Drop:** see "The suit".

## Server and client split

| Piece | Runs on | Replicated as |
| --- | --- | --- |
| Inner door seal, CYCLE state, hatch, rack count, suit ownership | Server | Small replicated state on the airlock actor |
| Tether attach, length, LOCK, reel speed | Server | Tether component state (as the hose) |
| Movement outside (rail, float, puffs, brace) | Owning client predicts, server authoritative | Character movement custom modes (physics-netcode) |
| Felt push outside | Every machine computes it from the replicated nav state; server corrects | Nothing new |
| Grip break and shake-offs | Server decides | Forced movement-mode change, corrected on the owner |
| Job progress and the zone result | Server | Per-job-point progress; zone state through F3 |
| Outside state, beacon timer, tug | Server | Per-person outside-state component |
| CREW OUTSIDE lamp, wrist strip | Every machine, from the above | Nothing new |

**For physics-netcode (proposal; your call):** two custom movement modes on `UToTheMoonCharacterMovementComponent`,
`EVA_Rail` (position = rail id + distance along it + lean, so it predicts and corrects cheaply) and `EVA_Float`
(no gravity, no friction, felt push as acceleration, puff impulses as predicted saved-move flags with a server-checked
budget). The tether is a maximum-length constraint applied inside the movement update (the hold-target constraint the
hose already uses), so the owner never stretches past the end and snaps back a ping later. Grip break: the server sets
a replicated "shaken" serial; the owner applies the same change on receipt and the correction covers the rest. Test at
200 ms: a client spacewalker on a rail while the host pilots hard turns.

## Controls (outside)

| Input | Inside (unchanged) | Outside |
| --- | --- | --- |
| W / S | Walk | Along the rail |
| A / D | Strafe | Lean to the side of the rail |
| Grab (hold) | Grab | Hold a rail; release to let go |
| Jump | Jump | On a rail: push off. Floating: suit puff |
| Brace, Left Ctrl (hold) | - | Brace on the rail |
| Use | Use | Use the tool in hand on the job point |
| Reel, R (hold) | - | Self-reel the tether |
| Mouse | Look | Look; while prying, pull back |

(Planned F6e, Jake 20 Dec 2026: floating and clipped on, W / S / A / D thrust, Left Shift up, Left Ctrl down (Jake's
binding), Space toggles the station hold. See "F6e: Suit thrusters, the Gibby Jets".)

## Debug (not in Shipping)

- `EvaSuit [on|off]` (instant suit for the local player), `EvaCycle [open|close]` (skips the 5 s), `EvaOut` (teleport the
  local player, suited and clipped, to the rail by the hatch), `EvaIn` (back into the airlock room), `EvaTether
  <metres>`, `EvaLock [on|off]`, `EvaShake` (force a grip break on everyone outside), `EvaUnclip`, `EvaJob <Zone|Junk>`
  (complete the job at that zone now), `EvaStatus [server]`.
- HUD debug line: `EVA suits 1/2 | hatch OPEN | Zib: rail R2 3.4 m, tether 12/25 m LOCK off | puffs 4/6 | Kit: adrift
  0:41 beacon`.
- Log category `LogEVA` (`[EVA]`).

## Tests (2-player PIE, listen server + 1 client; the client goes outside at least once)

**F6a**
- [ ] Client suits up (5 s), seals the inner door, clips on, CYCLE: the hatch opens on both screens; the CREW OUTSIDE
  lamp lights when the client crosses the hatch.
- [ ] CYCLE with the inner door open: refused with the buzz. CYCLE with an unclipped suited player in the room:
  refused "CLIP ON FIRST". CYCLE while Docked: refused with the [Ship] line.
- [ ] Client climbs the rail to the nose and back; the host sees the same position within a ping; no rubber-banding at
  200 ms lag.
- [ ] Host flies a hard left (yoke full) with the client on a rail, unbraced: the client is thrown off, floats to 25 m
  and bounces; same on both screens. Again braced: the client only sways. Again on AUTO: nothing.
- [ ] Host cranks the reel: the client is pulled in from the end of the line. LOCK at 5 m, hard turn: the client stops
  at 5 m.
- [ ] Solo: self-reel from 25 m back to the hatch.
- [ ] Arrival with the client outside: PA, auto reel-in, set down in the airlock room by the docking brake.

**F6b**
- [ ] `ShipDamage CabinPort Dented`: the client bangs it out with the mallet, 5 hits: Fixed on the board on both screens.
- [ ] `ShipDamage CabinPort Holed`: the plate won't seat (blown off). `ShipDamage CabinPort Patched`: the plate snaps,
  4 rivets: Fixed; the patch line is gone from the bill at docking.
- [ ] `ShipDamage Nose Junk tray`, `... tape`: scrape both; the pieces tumble away; the pilot's windshield is clear.
- [ ] `ShipDamage ThrusterLeft Broken`: pry and bolt. `ShipDamage Antenna Broken`: catch the dangling dish, plug it in,
  bolt: radar static gone.
- [ ] Drop the mallet outside: it dangles on its lanyard, grab it back. Let go of a plate outside: it drifts off.
- [ ] Two players outside on one rivet job: faster than one.

**F6c**
- [ ] Client unclips outside (1.5 s): adrift, beacon counts down, CREW OUTSIDE flashes for the pilot. Puff back to a rail
  and into the hatch: no fee.
- [ ] Again, let the beacon run out: tug honk, respawn in crew quarters, spacewalk report and crew tow on the results.
- [ ] Host as a second spacewalker grabs the adrift client and climbs back in: no fee.
- [ ] (With F4) a rock hits the cabin next to an unbraced client: shaken off onto the tether; braced: stays.

**Break it:** both players fight over one suit; cycle with someone unsuited in the airlock room (refused); try to
close the hatch with a tethered spacewalker outside (refused); pull the stage 9 lever during an EVA (refused, once it
exists); the client drops while outside; the host quits with the client
outside (no crash); mash CYCLE from both sides of the inner door; reel in a spacewalker who is holding a plate on the
hull.

## Content needed

art-director brief, pipeline-artist builds (the art thread of 17 Dec 2026 is already modelling most of these):
- **Airlock room:** inner wheel door with seal lamps, outer round hatch, CYCLE panel with three lamps (twin on the hold
  side), hull plate rack (4 plates), tether reel with crank and LOCK lever, D-ring clip point, outside tool board,
  porthole with frost.
- **Suit:** suit locker (2 suits), the suit as attach parts on the crew mannequin (helmet, backpack with puff jets,
  chest box with lamp, belt with clips), the tether cable look.
- **Outside tools:** hull mallet (2 kg), rivet gun (3 kg, battery), scraper (1 kg, long handle), pry bar (3 kg), the
  existing wrench; lanyard cord; hull plate (1 m, 6 kg) and a riveted-plate decal set for Fixed zones.
- **Hull exterior:** grab rail kit (straight, 90° corner, T-junction; Hi-Vis yellow with Cabin Teal bands, since Hi-Vis is the one "grab this" colour), rail spurs to the
  thrusters, antenna mast and nozzle; antenna dish (10 kg) with its cable and a mast socket; bent and straight thruster
  pod variants (F3 has the states).
- **Flight console:** CREW OUTSIDE lamp (Signal Blue diamond, steady, beside a red ADRIFT lamp that blinks with the buzzer; see `Docs/Art/EVA_Brief.md` section 11).
- **VFX:** puff jets, rivet sparks, mallet clang dust, junk peeling off and tumbling, frost on the airlock porthole, the
  airlock cycle hiss.
- **Sounds:** muffled outside sound (only your own breathing, clangs through the suit, radio crackle), airlock cycle,
  clip-on click, reel ratchet, mallet clang, rivet gun, the tug honk (exists in stage 11).
- **Text and PA:** "All spacewalkers, return to the ship." "Gopher Spacelines reminds you: the tether is not optional.
  It is, however, not included." Wrist strip labels.

## Owners

- **physics-netcode:** EVA movement modes, rails, puffs, tether constraint and reel, felt push outside, grip break and
  brace, shake-offs, the auto reel-in at arrival, the dangling lanyard tools, the plate and dish snaps.
- **gameplay-coder:** airlock state and CYCLE rules, suit locker and suit state, plate rack, job points and progress,
  the calls into `UShipDamageComponent`, the outside-state component (minimum), beacon timer, tug and respawn, the CREW
  OUTSIDE lamp, the wrist strip, debug commands, results lines.
- **pipeline-artist:** the content list above (from an art-director brief).
- **editor-operator:** the airlock room in `Lvl_CargoRun` (folder "Airlock", so stage 9 and the mixed-run merge can copy
  it), the rail network on the hull, job points on each zone actor, the reach check (22 m), the 2-player tests.
- **economy-designer:** confirm no new money lines are needed (a planned EVA is free; adrift uses the existing spacewalk
  report and crew tow).
- **reviewer-qa:** review each PR, update `Docs/Mechanics.md`.

## Design calls made (17 Dec 2026, Claude while Jake was away; change any)

1. F6 ships as three PRs (F6a movement and airlock, F6b jobs, F6c adrift and tug).
2. The airlock room is built once in F6 and reused by passenger stage 9; F6 has a **safe** CYCLE button (refused with
   the inner door open, free), and the unsafe Express Disembarkation lever stays a stage 9 addition.
3. The hatch only opens in Flight (Cruise and In-flight Events).
4. Two suits on the ship.
5. Moving outside is rails first (hand over hand), floating second (6 puffs per 10 s), with a 25 m maximum-length
   tether (the hose mechanism, no physics rope), a reel with a crank and a LOCK lever, and a self-reel for solo.
6. A hard manoeuvre that kicks loose things inside (the same 300 cm/s² threshold) shakes an unbraced spacewalker off
   the rail; Brace (Left Ctrl) braces; AUTO never shakes anyone off; a CREW OUTSIDE lamp tells the pilot.
7. The CYCLE button won't open the hatch on an unclipped suited player, and unclipping outside is a 1.5 s deliberate
   hold. Hazards never cut a tether in F6.
8. A Holed zone can't be riveted (patch inside first). Dents can be banged out from outside (accepted 16 Dec 2026).
   The nose uses the same hull plate. The scorched nozzle stays cosmetic.
9. Outside tools hang from lanyards; hull plates don't (the rack has spares).
10. At Arrival, clipped spacewalkers are reeled in automatically and set down in the airlock, no fee.
11. Adrift suited crew get a 60 s beacon before the tug; F6c builds the shared outside-state minimum that stage 11
    extends. Unclipping outside always counts as adrift (spacewalk report), so it can't be farmed.
12. The free CYCLE refuses with an unsuited person in the room; the stage 9 lever refuses during an EVA; the airlock
    sits on the port side of the hold, replacing stage 9's location. (Superseded 17 Dec 2026 by Jake's call: the hold is
    the airlock, `Docs/ShipLayout_Plan.md`.)

## Art brief calls (main session, 17 Dec 2026)

The art brief is `Docs/Art/EVA_Brief.md`. All six departures from this plan listed in its "Clashes" section are
accepted:
1. A round-ended 100 x 200 inner door.
2. Only red lamps blink:
   - the suit has a steady white chest lamp and a red backpack beacon while adrift
   - the console has a steady blue CREW OUT diamond and a red blinking ADRIFT lamp
3. The suit locker and the reels sit together as one unit in the next bay.
4. A 1 m hull plate with 4 rivets.
5. A pod that pivots about a kink in its strut.
6. The F4 asteroid hit shape grows to cover the pods and the airlock module. physics-netcode does this when the
   exterior hull lands. (17 Dec 2026: there is no airlock module now; the hit shape follows the new exterior with the
   pods at the tail, `Docs/ShipLayout_Plan.md` section 8.)

Further calls:
- **The exterior hull** (fuselage, wings, pods, fin, nozzle, mast and outer zone plates) is built in F6a, because the
  rails and jobs need it. (17 Dec 2026: rebuilt in the layout pass: no blister, no centre nozzle, pods under the wings at
  the tail, mast aft, pointed nose; `Docs/ShipLayout_Plan.md`.)
- **A second wrench** hangs on the outside tool board. The repair locker keeps its own.
- **Fixed by mallet** looks different from riveted (plain inside, chalk "OK" outside). Zones get a `FixedBy` value in F6b.
- **The nose after riveting** keeps a riveted gasket round the clean glass (Should).
- **The Recovery Tug model** waits for passenger stage 11. F6c uses the honk, a notice and the 10 s wait.
- **Suits are numbered 1 and 2** with a teal stripe until player colours are decided (ArtStyle open question 17).
- **Things out of the open hatch** (from the F6a review): anything not held that ends past the open outer hatch,
  outside the ship, is lost overboard by the existing rules (crates, tools, props). A held item is never lost; it is
  checked again when it is let go, so a spacewalker can carry a crate out, but letting go of it outside loses it. F6b's
  lanyard tools are exempt.
- **MissionStart with someone outside** sets them down in the airlock room before the hatch resets.
- **Gentle drop while floating** (from the F6a test): floating with an item in hand, Grab catches a rail only if one is
  in reach; otherwise it lets the item go at your own speed with no spin. Throw still throws.
- **Rail bends and ends** (from the F6a test): moving along a rail, you keep at least half speed through a bend that turns
  across your view (`RailBendCarry`); look back more than about 70° to turn round. At the end of an open rail you carry on
  onto any rail that continues from there.
- **Behind the hatch plane** the tether wraps over the hatch rim, and self-reel aims out in front of the hatch first, so
  nobody is pulled into the hull beside the airlock.

## F6a build split and interface (main session, 17 Dec 2026)

physics-netcode and gameplay-coder build F6a at the same time, so this section fixes the seam between them. All new
code goes in `Source/ToTheMoon/EVA/`, log category `LogEVA`. A coder who needs to change the interface says so in the
report and also updates this section.

**Brace and self-reel inputs.** The character has no crouch (CanCrouch is false) and no Reload input. F6a adds two
digital hold inputs on the character:
- `IA_Brace` on Left Ctrl, which replaces "Crouch (hold)" everywhere in this doc.
- `IA_Reel` on R.

gameplay-coder adds the `UInputAction*` properties and the bindings, with a code fallback if the asset is missing.
editor-operator makes the assets and maps them in IMC_Default.

**physics-netcode owns:**
- `AGrabRail`: the spline rail actor, with junctions, and an id that replicates cheaply.
- The `EVA_Rail` and `EVA_Float` custom movement modes on `UToTheMoonCharacterMovementComponent`, plus:
  - puffs, as saved-move flags with a budget the server checks
  - push-off
  - brace, as a saved-move flag from `IA_Brace`
  - the outside felt push
  - grip break, through a replicated shaken serial
- `UEvaTetherComponent` (on the character, server-authoritative, a maximum-length constraint inside the movement
  update):
  - `ServerClipOn(AEvaTetherReel*)`, `ServerUnclip()`, `IsClipped()`
  - `GetLineOutCm()`, `GetMaxLengthCm()`
  - self-reel from `IA_Reel`
  - the cosmetic cable from the D-ring to the back
- `AEvaTetherReel`: the crank (hold Use to reel in at 150 cm/s), the LOCK lever and the D-ring point. It is a
  Use-interactable, like the existing pumps.
- `ArrivalReelIn()`, called by gameplay-coder when nav mode turns Docking. It reels in at 300 cm/s with the rails
  ignored, then sets the player down in the airlock room at the docking brake.
- Entering and leaving the EVA modes:
  - Crossing the open outer hatch puts a suited pawn into `EVA_Float`.
  - Re-entering the airlock room's interior volume returns it to walking.
  - An `IsOutside(ACharacter*)` helper.
- **As built (physics-netcode, 17 Dec 2026):** the D-ring is its own actor, `AEvaTetherClipPoint` (hold Use 1 s to
  clip on or unclip; needs a suit and a free line), linked to its `AEvaTetherReel` (set either link, the other fills in).
  `UEvaTetherComponent` is a default subobject on `AToTheMoonCharacter` ("EvaTether"); `ArrivalReelIn` is static
  (`UEvaTetherComponent::ArrivalReelIn(UWorld*)`), and `UEvaTetherComponent::OnArrivalSetDown` (server, native) fires for
  each spacewalker set down at the docking brake, for the results line. On the movement component: `ShakeOff(FVector)`
  is the forced debug throw (ignores a brace); hazards (F6c) call `TryGripBreak(FVector, Why)`, which a brace resists.
  Grab outside is a hold: the character's Grab press goes to `HandleEvaGrabPressed` first (rails win outside and at the
  open hatch), release to `HandleEvaGrabReleased`. Every number is in `FEvaPhysicsTuning` (EVA/EvaPhysicsTypes.h); the
  defaults live in the struct, and Config/DefaultGame.ini can override them in `[/Script/ToTheMoon.EvaPhysicsSettings]`
  (no such section yet).

**gameplay-coder owns:**
- `AEvaAirlock`: the inner wheel door seal, the CYCLE panel and its hold-side twin, the outer hatch, and the
  interior volume. It also holds the replicated cycle state and every refusal rule in "The airlock room".
  - It asks the tether component whether anyone suited in the room is unclipped, and whether a clipped line is out
    past the hatch.
- `AEvaSuitLocker` and `UEvaSuitComponent` on the character:
  - `IsSuited()`, replicated
  - the 5 s suit up and 3 s suit off
  - walk ×0.8 with no sprint (exposed for physics-netcode to read)
  - the helmet vignette
  - the chest lamp
  - returning the suit to the locker on drop or leave
- The CREW OUTSIDE lamp and the pilot panel line.
- The wrist strip HUD (tether, puffs).
- The PA lines.
- The debug commands and the HUD debug line, calling into physics-netcode's API.
- The hull plate rack (F6b uses it; it is built now because it lives in the room).
- The Docking hook that calls `ArrivalReelIn()`.

**Outside world:** the ship is still. The existing `AShipExteriorVolume` marks the outside, so a pawn outside every
exterior volume is inside the ship.

## F6b build split and interface (gameplay-coder, 17 Dec 2026)

gameplay-coder and physics-netcode build F6b at the same time. This section fixes the seam. New code goes in
`Source/ToTheMoon/EVA/`, log `LogEVA`. Whoever changes a name here updates this section and says so in the report.
The rule is the same as F6a, with one twist:
- gameplay calls physics through `TTMEvaPhysicsBridge`.
- Physics calls gameplay's server functions on `UEvaJobComponent` directly. Those already exist, so both sides
  compile on their own.

**gameplay-coder owns:**
- **`UEvaJobComponent`** (`EVA/EvaJobComponent.h`), on `AToTheMoonGameState`. Server-side progress per zone:
  - hits, rivets, junk strokes per piece, bolts, pry progress
  - the plate seated, clamped and held flags, and the dish seated flag
  - who did the last step, and a step serial for the one-shot sounds

  All of it replicates as `FEvaZoneJobNetState` (one per zone) plus the `FEvaJobTuning` numbers
  (`UMissionTemplate::EvaJobTuning`). Progress resets when the zone's state or its junk changes under it.

  It also does:
  - every rule (tool, state, 1.5 m, cooldowns, Holed refusal, Docked freeze, two-person speed-up, solo clamp)
  - the HUD next-step line, the floating tool marker, the PA lines and `EvaJob <Zone|Junk>`
- **`AEvaOuterJobPoint`**: one replicated Use target per zone. The server spawns it at
  `AShipDamageZoneActor::GetOuterJobWorldTransform()`. Its Use box is on only while the zone's next step is a Use on
  the surface:
  - dent
  - scrape
  - pry
  - bolts

  It is off while the step is placing a plate or catching the dish, so it never blocks a grab.
- **The `OuterJob` scene component** on every `AShipDamageZoneActor`. Optional `OuterJobMountActor` /
  `OuterJobMountSocket` snap it onto an exterior mesh socket (in the editor with `SnapOuterJobToMount`, again at
  BeginPlay). `AShipPartZoneActor` is a zone actor with no inside art, for `ThrusterLeft`, `ThrusterRight` and
  `Antenna`.
- **`FixedBy`**:
  - `EShipZoneFixedBy` has the values None, Riveted, BangedOut, Bolted and Reseated. It is stored on
    `FShipZoneNetState` and set with `UShipDamageComponent::SetZoneFixed(Zone, FixedBy, Source)`.
  - A plain `SetZoneState(Fixed)` keeps the old look: Riveted for the hull, Bolted or Reseated for the parts.
  - BangedOut shows `_Intact` inside and `SM_ZoneOut_BangedOut` outside. Riveted shows `_Riveted` inside and
    `SM_ZoneOut_RivetedPlate` outside.
- **The tools**:
  - New `ERepairToolKind` values (at the end): Mallet, RivetGun, Scraper, PryBar, HullPlate.
  - `AEvaMalletTool`, `AEvaRivetGunTool` (battery = its charge, one per rivet) and `AEvaScraperTool`.
  - `AEvaPryBarTool`.
  - `AEvaHullPlateTool` (6 kg, no lanyard). While seated, the Use trace on it is redirected to its zone's job point
    (`UEvaJobComponent::GetUseRedirect`, read by the controller like the refuel nozzle's), and it shows its rivet heads.
  - `AEvaToolBoard` (an `ARepairToolHome`: mallet, rivet gun, scraper, pry bar, wrench). When a tool goes back on
    its hook, the board calls `UnclipToolLanyard`.
  - The hull plate rack's `PlateClass` defaults to `AEvaHullPlateTool`.
- **Overboard**: the airlock-hatch rule skips a tool for which `TTMEvaJobs::IsKeptOutside(Tool)` is true (its lanyard
  is clipped, or it is a plate seated on a job). A plate let go and drifting is lost by the normal rule.
- **The junk lift**: each stroke tips the piece 10° about `PeelEdge` on the nose zone actor, every machine, from the
  replicated strokes. The piece is hidden when its bit clears.
- **Client prediction**: on the local Use press the mallet clang plays at once, and so do the rivet sparks and the
  scrape. The step serial skips the sound on the machine that predicted it.

**physics-netcode owns** (gameplay reads their state through the bridge):
- **Lanyards**: clip to the belt when a suited pawn takes a lanyard tool, a 60 cm dangle when let go outside, grab it
  back, the bonk.
  - The lanyard kinds are `TTMEvaJobs::HasLanyard(Tool)`: mallet, rivet gun, scraper, pry bar and wrench.
  - Put the same `IsKeptOutside` exemption in `URepairPhysicsComponent`'s cargo-door rule. In hold mode the rear door
    is the hatch.
- **The plate's aim-and-push snap and drift-away**. When a held plate comes within 40 cm and 30° of
  `UEvaJobComponent::GetPlateSeatWorldTransform(Zone)`, call `ServerTrySeatPlate(Zone, Plate, By)` and do what it
  answers:
  - `Seat`: snap it flush and keep it there while someone holds it.
  - `BlowOff`: the zone is Holed. Push it off and let it drift. Gameplay has already sent "the plate won't seat
    against the draft" and the leak burst serial.
  - `NoJob`: nothing.

  When a seated plate leaves the seat, call `ServerPlateUnseated(Zone, Plate, Why)`. That covers a plate let go before
  the clamps, pulled off, or knocked loose.
- **The dish**: the dangling dish on its 3 m cable and the mast-socket snap. Call `ServerDishSeated(true, By)` on the
  snap, and `false` if it is pulled out before the bolts are done. Call `RegisterJobProp(EShipDamageZone::Antenna,
  DishActor)` once on every machine (BeginPlay; it is a local lookup for the Use trace) so that Use on the dish counts
  as Use on the antenna's job point. Show the dish on the mast while
  `UEvaJobComponent::IsDishOnMast()` is true (Antenna not Broken, or reseated by the job); otherwise it hangs.
- **The junk tumble**: when a JunkMask bit clears, throw that piece's mesh off the glass. Read it from
  `UShipDamageComponent::GetZoneState(Nose).JunkMask`, every machine. The piece's start pose is the nose zone actor's
  junk component (`AShipNoseZoneActor::GetJunkComponent(Bit)`).
- **The pod creak**: the pod tip's angle eases from 25° to 0° as `GetPryProgress01(Zone)` goes from 0 to 1, with a
  wobble while `IsPrying(Zone)`, and stays at 0 at Fixed. Also the `SFX_PryCreak` loop and `NS_PryCreak`.

**Bridge calls gameplay makes** (new F6b block in `EVA/EvaPhysicsBridge.h`):
- The bodies are in `EVA/EvaPhysicsBridgeJobs.cpp`. gameplay-coder wrote them as safe stubs (they log once and return
  false). physics-netcode replaces those bodies and owns that file from then on.
- `IsOnRail` goes in `EvaPhysicsBridge.cpp`, because the movement component already has it.

| Call | Side | What gameplay expects |
| --- | --- | --- |
| `bool IsOnRail(const ACharacter*)` | any | The pry counts while braced or on a rail. |
| `bool IsToolLanyardClipped(const ARepairTool*)` | any | Clipped to someone's belt (overboard exemption, HUD). |
| `bool UnclipToolLanyard(ARepairTool*, const TCHAR* Why)` | server | The tool went back on the board. |
| `bool ClampPlate(ARepairTool* Plate, EShipDamageZone, bool bClamped)` | server | The solo clamps hold the seated plate with nobody holding it. Called with `true` after 2 s seated, and with `false` when the job ends (Fixed: the plate is used up and hidden) or the plate is knocked off. |
| `bool KnockPlateOff(ARepairTool* Plate, const FVector& PushCmS, const TCHAR* Why)` | server | A new hit on the zone (its state changed) throws a seated plate off. Physics sets it loose with that push. |

**Gameplay API physics may call or read** (`UEvaJobComponent::Get(WorldContext)`):
- Server: `EEvaPlateSeatAnswer ServerTrySeatPlate(EShipDamageZone, ARepairTool*, APawn* By)`,
  `ServerPlateUnseated(EShipDamageZone, ARepairTool*, FName Why)`, `ServerDishSeated(bool, APawn* By)`.
- Every machine: `RegisterJobProp(EShipDamageZone, AActor*)` (pass nullptr to clear it).
- Any side:
  - `GetJob(Zone)` returns `const FEvaZoneJobNetState&`
  - `GetPlateSeatWorldTransform(Zone, FTransform&)`: the plate's pose at the seat, plate +X out of the hull and +Z up
    the face (the Gotchas seating rule)
  - `GetJobPointWorldTransform(Zone, FTransform&)`
  - `GetPryProgress01(Zone)`, `IsPrying(Zone)`, `IsDishOnMast()`
  - `TTMEvaJobs::HasLanyard`, `TTMEvaJobs::IsKeptOutside`

**Timing** (PLACEHOLDER, all in `FEvaJobTuning`):
- Dent: mallet, 5 hits, 0.6 s apart.
- Rivet: 4 rivets, 1.5 s held each, one battery charge each (16 to a battery: the rack's 4 plates; Jake's call, 17 Dec 2026). The solo clamps take 2 s.
- Scrape: 3 strokes a piece, each a 0.8 s hold with at least 6° of drag.
- Pry: 3 s while the view is held 10° or more below where the hold started, braced or on a rail. Twice as fast with a
  second suited crew member within 1.5 m.
- Bolts: the wrench, 1 s each (3 on a pod, 2 on the dish).
- Reach: 1.5 m from the job point.
- Repairs stop when the bill freezes (Docked).

**As built, physics half (physics-netcode, 17 Dec 2026).** No delegates: physics calls the API above directly.
- Lanyards: `UEvaToolBeltComponent` (EVA/EvaToolBelt.h) on every character. The server clips a lanyard tool when a
  suited pawn holds it and replicates only the list of clipped tools. Every machine runs the 60 cm cord pull on the
  tool's own body, and the owner predicts it (`NoteLocalShove`). The cord is drawn from SM_Tool_LanyardCoil segments,
  and bonks play `SFX_LanyardBonk_01/02`. A tool is unclipped when it goes on a hook or board, gets lost or used up,
  or an unsuited player takes it.
- Plates, dish weight and junk: `UEvaJobPhysicsSubsystem` (EVA/EvaJobPhysics.h).
  - The server runs the plate snap cone (gameplay's 40 cm / 30°, held for 0.12 s), the seat glide, the clamps, the
    knock-off and blow-off, and the drift. A let-go plate outside drifts for 3 s, then is lost.
  - Every machine makes lanyard tools (wearer outside), plates outside and the loose dish weightless in exterior space.
  - Every machine throws a cleared junk piece off PeelEdge as a cosmetic tumbler (no collision, 4 s, the same throw
    on each machine).
- Dish and pods: `AEvaAntennaMount` (spawns the replicated 10 kg `AEvaAntennaDish` on a 3 m hose-rule cable) and
  `AEvaThrusterPod` (the bend, wobble and creak, local), in EVA/EvaOutsideParts.h.
- Extra bridge calls: `IsToolDriftingAway(Tool)` (OR it into the airlock's hatch-overboard skip so the drift is seen),
  `GetLanyardWearer(Tool)`, `GetJobPhysicsDebugLines`.
- Knobs: `FEvaJobPhysicsTuning` (Project Settings, EVA Physics, JobTuning).

**After the 2P test (gameplay-coder, 17 Dec 2026).**
- Grab outside with empty hands: a grabbable prop in the grab ray within the grabber's reach (the dish, a dangling
  lanyard tool, a crewmate's seated plate, a crate) is grabbed; with none, Grab is the rail grip as before. The job
  points' Use boxes let that one grab trace through.
- The antenna's job-point box stays off during its bolts while the dish is registered (Use on the dish reaches it), so
  the grab that pulls an unbolted dish out is never caught by it.
- `OuterUseExtent` zero (the new default) means the zone's default half size: hull 30x60x60, nose 30x125x60 (the junk
  tray), thrusters 60x110x110 (start the pry from the edge-drop rail), antenna 40x60x60. The 1.5 m job reach still applies.

## Playtest checklist F6b (reviewer-qa, 17 Dec 2026, reading only)

Code reviewed at 6931b85, nothing compiled or run by the reviewer. Mechanics are in `Docs/Mechanics.md` ("EVA: the outside
repair jobs"). Use the debug damage commands to set up each job (`ShipDamage <Zone> <State>`), fly in Flight, cycle out.
Numbers to watch are all PLACEHOLDER: 5 hits, 4 rivets, 3 strokes, 3 s pry, 3 and 2 bolts.

**Solo (host only)**
- [ ] Take the mallet from the tool board while suited: the belt clips it (the cord shows). `ShipDamage CabinPort Dented`,
  go out, 5 hits 0.6 s apart: the panel flattens a step each hit, Fixed on the Hull Status Board, Gibby's line.
- [ ] `ShipDamage CabinPort Patched`: bring a plate, hold it flat on the patch (it glides on), keep holding 2 s (clamps), then
  4 rivets with the rivet gun. Let go of the plate before the 2 s: it slides off and drifts. Fixed, plate used up.
- [ ] `ShipDamage CabinPort Holed`: the plate is blown off and drifts, with the "won't seat against the draft" line.
  Patch it inside (F5), then the plate seats.
- [ ] `NavJunk tray`, `tape`, `foil`: scrape each (hold Use and sweep the view, 3 strokes); each peels and tumbles; the last
  one gives the "windshield clear" line. A poke without a sweep does nothing.
- [ ] `ShipDamage ThrusterLeft Broken`: pry (brace with Left Ctrl or hold a rail, pull the view down), the pod creaks straight,
  then 3 bolts. `ShipDamage Antenna Broken`: the dish hangs on its cable; grab it, push it into the socket, 2 bolts.
- [ ] Wrong tool, too far, no plate, flat rivet battery: each shows a clear refusal. Rivet 16 times: the 17th says the battery is flat.
- [ ] Drop the mallet outside: it dangles on its cord and bonks the hull; grab it again. Let go of a plate outside: it drifts
  and is gone after 3 s ("Lost overboard: hull plate 100" on the results).
- [ ] Hang tools back on the board: they unclip. Come in through the rear door with a tool trailing: it is brought in.
- [ ] Dock with a job half done: nothing more can be fixed ("Docked: the yard has it now") and the bill is what the board showed.

**Two players (host and client; do the client outside, then swap)**
- [ ] The client does every solo job above; both screens agree on counts, the plate, the dish, the junk and the board.
- [ ] Both outside on one rivet job: the second holds the plate, the first rivets at once (no 2 s wait). Both on the pry: about 2 times as fast.
- [ ] Client grabs a dropped lanyard tool, the dish and the host's seated plate, including when the tool hangs in front of a
  dented panel or a bent pod.
- [ ] The pilot flies hard while the client rivets or pries: the client is thrown off the rail or hull, the plate is knocked off, nothing sticks.
- [ ] A rock hits the zone the client is working on: progress resets, a seated plate is knocked off.
- [ ] Join a second client after some jobs are done: it sees Fixed zones, the right plate and dish, and hears no replay of old clangs or Gibby lines (review flag).

**With lag (200 ms, 2 percent loss on the client)**
- [ ] Client mallet at full speed: clang plays at once, the server counts only the paced hits, the count never runs ahead for long.
- [ ] Client rivets, scrapes and bolts: one sound per step, not two; the count on the HUD matches the server.
- [ ] Client holds the plate onto a patch and lets go at the moment the clamps bite: it either holds or drifts, never both.
- [ ] Client pries while the host watches: the pod bend and creak match within a moment.

**Try to break it**
- [ ] Throw tools and plates out of the open door. A clipped tool should stay on its cord; an unclipped one, a plate or a
  tool taken out by an unsuited player is lost and billed once.
- [ ] Disconnect the client while they hold a plate on a patch, while prying, and while the dish is in the socket unbolted. Rejoin and look at the zone, the plate and the dish.
- [ ] Two players use the same job point at the same instant (both hit the last mallet hit, both place the last rivet): Fixed once, one PA line, one fee change.
- [ ] Hit the zone with `ShipDamage` while a plate is seated, while you pry, and in the middle of a scrape stroke.
- [ ] Try each job from inside the cabin and the cockpit against a wall or window (refused: "That's an outside job").
- [ ] Start a new mission (debug) with a plate seated, a tool clipped and the dish out: everything returns to its hook, rack and mast, and the zones are clean.
- [ ] Take a tool out unsuited (turn the suit off at the locker, carry it out the open door): it is lost, billed once.
- [ ] Throw outside: tap Throw with a tool or plate in hand (gentle let-go), then hold it and release (meter fills, faster and farther). Hold a plate on a patch and let go with Throw ("or [key] to let go" hint). Throw a crate out: lost and billed once.
- [ ] Hold a plate and push it into the hull from close: it stops short, and never ends up on the far side of the skin.
- [ ] Dock with a plate in hand outside: it comes in with you; let it slip during the reel-in: it still comes in, no fee.
- [ ] Disconnect a client who has tools clipped: the tools are back on the board, no lost fee.
- [ ] Spam Grab and Use on the dish and a plate at once; spam CYCLE while tools dangle outside.

## Open questions for Jake

None. Answered by Jake on 17 Dec 2026: the pilot gets a hull camera monitor, and every player has their own suit
colour (red, yellow, green, blue, purple, white, black, orange). Both are folded in above.

## Review and playtest checklist F6a (reviewer-qa, 17 Dec 2026, reading only)

Nothing was compiled or run by the reviewer. Code: `Source/ToTheMoon/EVA/*` plus the hooks listed in `Docs/Mechanics.md`
("EVA: airlock, suit, tether, rails, floating"). Findings are ranked in the review report; the open ones are also in
Mechanics under "F6a open issues". No crash, no money path and no free-jettison path was found. Spec and code differ in
three small places: the controls table above still says Crouch and Reload (built: Left Ctrl and R), "Every number is in
`Config/DefaultGame.ini`" is not true (defaults are in the structs, no ini section yet), and the room's "loose props go
out too" is not built.

**Before the first PIE (editor-operator)**
- Full editor build with the editor closed (new UPROPERTY and USTRUCT: no Live Coding). Place one `AEvaAirlock`, two
  `AEvaSuitLocker` and `AEvaTetherReel` with their `AEvaTetherClipPoint`s, the rails (level-placed, unique names: the
  wire index is the sorted actor name), and check `EvaStatus` shows the reels, lockers and no "no airlock".
- Set `IA_Brace` and `IA_Reel` or accept the runtime stand-ins (Left Ctrl, R). Check R and Left Ctrl do nothing else.
- Check at most 255 rails and that every job point is within 22 m of rail path from the D-ring.

**Solo (host only)**
- [ ] `EvaSuit`: wrist strip, vignette, walk slower, chest lamp. Hold Use on the locker: 5 s on, 3 s off; suit off unclips.
- [ ] Seal the wheel, clip on (1 s), CYCLE: hatch opens in 5 s. Flight only: try on the pad, Ascent, Docking, Docked.
- [ ] Out of the hatch: float, puff (6 per 10 s, the 7th does nothing), grab a rail from the hatch, walk the rail, lean,
  push off, let go, brace (hold Left Ctrl).
- [ ] Float to the end of the line: stop and bounce back a little. Hold R: reeled in at 60 cm/s. Back through the hatch:
  walking again, gravity.
- [ ] Hard bank on manual: thrown off an unbraced rail; braced: only sways; on AUTO: nothing. Lane wall bump throws too.
- [ ] Arrival with the player outside: PA line, reel-in, set down in the room at the brake, "Hauled in by the tether".
- [ ] `EvaCycle close` with nobody outside, then dock: hatch shut, inner door sealed, wheel opens it.

**Two players (host and client, the client goes outside)**
- [ ] The client does every solo step above. Both screens agree on door, hatch, lamps, CREW OUTSIDE line (pilot) and the
  console lamp. The client sees no rubber banding on the rail or while floating, and no correction at the hatch plane
  when walking out and back in.
- [ ] The host looks at the client on a rail and floating from inside the ship and from the windshield: no jitter, no
  falling off the rail on the observer (the rail index is not replicated, see open issues).
- [ ] Host cranks the reel: the client is pulled in from the end of the line. Client braced: "LINE JAMMED". LOCK at 5 m,
  hard turn: the client stops at 5 m.
- [ ] Two suits, two reels: both go out. A third player: "No suits left". Two players hold Use on the last suit at the
  same time: one gets "Too slow".
- [ ] CYCLE refusals: inner door open, an unsuited person in the room, a suited person not clipped, closing with a line
  out, closing with someone in the hatchway. Each refuses with the buzz and the [Ship] line, and the same on both screens.
- [ ] Pilot flies with a client outside: the CREW OUTSIDE line shows for the pilot only while seated; ADRIFT turns it red.

**With lag (200 ms, 2 percent loss, for the client)**
- [ ] Client on a rail while the host banks hard: thrown off, bounces at the line end, no snap-back at the end. Watch the
  log for `[EVA] ... past the end of the tether` (a false correction) and for client corrections near the hatch plane.
- [ ] Client puffs six times quickly: no correction on the first six, the seventh is refused without a snap.
- [ ] Client suits up and walks out as fast as possible after the suit clunk (suit flag lag).
- [ ] Client in the middle of a crank (host cranking, the limit shrinking): no rubber banding.

**Try to break it**
- [ ] Press CYCLE with an unsuited player standing in the room: refused. Walk an unsuited player into the room just as it
  seals; shove or carry a player into the room; stand in the doorway while the wheel turns.
- [ ] Press CYCLE out, then take the suit off at the locker while the hatch is opening (only possible if you are out of
  the room: confirm you cannot).
- [ ] Throw a crate and a tool out of the open hatch, and drop one while carrying it outside. Does it fall forever, stay
  on the hull, get billed, or break the manifest or the results?
- [ ] Disconnect the client while outside and clipped (the suit goes back to the locker, the reel frees, the lamp goes
  out, the hatch can close), while suited inside, while holding the crank, while holding the locker. Rejoin and look at
  the airlock state, the lockers and the lamp.
- [ ] Start a new mission (debug) with someone outside: they are set down in the airlock room (fixed after review; passed in the 2-player test).
- [ ] Two clients clip on to the same reel at the same moment. A client spams Grab at the hatch with a crate in hand.
- [ ] `EvaShake` on a braced and an unbraced person; `EvaTether 5` while someone is 20 m out (pulled back, not through
  the hull); `EvaOut` and `EvaIn` on the client.
- [ ] PIE: stop and start PIE twice, then dock with someone outside: the static `OnArrivalSetDown` delegate must not fire
  in a stale world (it is guarded by a world check; confirm the "Hauled in" line shows once).
- [ ] Packaged Development build: confirm none of the `Eva*` commands exist in Shipping.

## Helmet view (Jake, 17 Dec 2026)
- Jake asked for an elliptical visor with a soft vignette at the edges, not a square cut. `T_UI_HelmetFrame` is rebuilt that way (Art/FirstPlayable/build_eva_textures.py). The wrist strip stays where the HUD draws it (bottom centre, top at 0.80 of the height), not bottom-left as EVA_Brief section 8 says. The brief's "square rim band" wording is superseded.

## F6d build notes (gameplay-coder, 17 Dec 2026)

**Suit colours.** The colour index 0-7 lives on the new `AToTheMoonPlayerState` (server picks, replicated). A joining player
gets the first free colour in the order Shuttle Orange, Cobalt Blue, Moon White, Jet Black, then by index (the game mode's
`GenericPlayerInitialization`, so seamless travel keeps a colour that is still free).
- **Picking (call made here):** a small **SUIT COLOUR board** (`AEvaSuitColourBoard`) on the wall beside the suit locker:
  eight swatch tiles, instant Use (E) changes your colour to the next one nobody else wears (index order, wrapping). The
  prompt says "Suit colour: Shuttle Orange. Change to Harvest Gold". Your tile sticks out, tiles others wear sit flat. Works
  suited or not; the suit, tether and uniform change at once on every screen. Chosen over a hold on the locker (the locker's
  hold already means suit up / off) and over a menu (no menu exists yet).
- **Not built:** the "picked in your profile and saved locally" rule from "The suit" above. The colour is per session for
  now; a saved preference would be a client RPC at join asking for its colour (the server keeps the uniqueness rule).
- `UEvaCrewLookComponent` on the character does the look on every machine: suited, the body and first-person arms take the
  colour's body material and the gloves, boots and knee pads show; unsuited, the body's own materials come back and the
  uniform collar and cuffs show. Every static mesh on the character with an F6d slot name (PlayerColour, PlayerTrim,
  TetherPair, UniformBand, UniformPiping) gets that slot's material: the helmet crest, the pack and box stripes and the
  tether segments follow without their owners doing anything. Missing art and materials are skipped.
- HUD: a chip (body fill, 2 px trim border) at the wrist strip's left end and before each name in the EVA status line, the
  pilot panel's CREW OUTSIDE line (now "CREW OUTSIDE: 2 (chip Bob, chip Zib)") and the "still outside" next-step lines.
  Names keep the line's colour. Lines carry `[#5]` tokens that the HUD draws as chips.
- Debug: `EvaColour [name|0-7|next]`.

**Hull camera.** `AHullCamSelector` (knob, replicated position, Use cycles AUTO > 1 DOOR > 2 TAIL > 3 PORT > 4 STBD),
`AHullCamMonitor` (local: on/off, AUTO, the capture, the screen material) and four `AHullCamMount` cameras that snap to
their hull sockets. The selector and the monitor snap to the console's HullCamSelector / HullCamMonitor sockets. Anyone
may turn the knob. "In the cockpit" for the capture is the local player within 4.5 m of the monitor (there is no cockpit
volume). The game designer's three cameras (nose, mid-ship, aft) and the static while the antenna is Broken are replaced
by the brief's four channels and the clean-image rule; the antenna rule is not built.

**F6d fixes after the 2P test (gameplay-coder, 18 Dec 2026):**
- The feed has a fixed exposure: manual, `FeedExposureBias` -2 EV, tone curve on, local exposure highlight contrast 0.6,
  the rest of post processing off. Tune it live with `HullCamExposure <ev>`.
- AUTO only picks a camera with a clear line: a Visibility trace from the Lens to the walker's chest, then the head. Every
  pawn and its tether are ignored, Use boxes are stepped past, and a hit within 35 cm of the walker counts as their own kit.
  If no camera has a clear line to anyone, the cone-only pick is the fallback, then 1 DOOR. Still 2 Hz.
- First-person gloves are scaled x1.3 (`FirstPersonGloveScale`, on top of the offsets). While suited, the first-person
  arms' finger bones are hidden (`FirstPersonBonesHiddenWhileSuited`), so no bare fingers poke out of the glove.

## Playtest checklist F6d (reviewer-qa, 18 Dec 2026, reading only, at ebaab88)
**Solo (host):**
- [ ] You spawn Shuttle Orange. Use the SUIT COLOUR board: your tile sticks out, the prompt names the next colour. Suit up and the suit, crest, pack stripes and tether take the colour; suit off and the uniform collar and cuffs are back.
- [ ] First-person: the gloves cover your hands and no bare fingers poke out; take the suit off and the fingers are back.
- [ ] The Hull-O-Vision screen is off in the cockpit with nobody outside. Turn the selector knob: the screen powers on, rolls, shows the camera, goes off about 20 s after the last turn. Go outside: it powers on by itself with AUTO.
- [ ] Walk out of the cockpit (past 4.5 m): the picture stops updating on your machine. Come back: it runs again.
- [ ] `HullCamExposure -1` and `-3`: more negative is brighter (the header comment says the opposite).
**Two players:**
- [ ] Join order: host Orange, client Cobalt Blue. Each sees the other's suit in the right colour, and the chips in the EVA line, the CREW OUTSIDE line and the wrist strip match.
- [ ] Both press the board in the same second: you never end up with the same colour. Cycle until one free colour is left, then until none ("every other colour is worn").
- [ ] Client turns the knob: the host's knob turns and clunks and the host's screen wakes. Host turns it: same on the client.
- [ ] Client goes outside while the host sits in the cockpit: the host's AUTO picks a camera that sees the walker.
- [ ] Two players outside, one adrift: AUTO prefers the adrift one. Walker hidden behind the hull from a camera: AUTO moves to another one, and does not flick more often than the hold time.
**Lag (`Net PktLag=100 PktLoss=2`):**
- [ ] Press the board on the client: tile and suit change within about a second on both screens, no stuck wrong colour after 2 s.
- [ ] Knob turns while lagging: both machines end on the same position.
**Try to break it:**
- [ ] A client disconnects, then a new client joins: the new player gets the freed colour (join order). The same player rejoining within a few minutes gets their colour back if it is still free.
- [ ] Late join while someone is suited and outside: the late joiner sees the right colour, gloves, boots and tether colour on that player, and the knob in the right position, without the screen waking by itself.
- [ ] Press the board while holding cargo, and while suited.
- [ ] 4 players, screen on, in the cockpit: frame time stays flat (one capture at 24 Hz, 512 x 384, shadows on; about 1.3 ms GPU, 0.7 ms with `ttm.HullCam.Shadows 0`).
- [ ] Packaged build: colours, screen and chips work with cooked materials (RT_HullCam comes in through the screen material).

## Playtest checklist F6c (reviewer-qa, 18 Dec 2026, reading only, branch claude/f6c-adrift-tug, code 369a7e6)
**Solo (host):**
- [ ] Go outside clipped on. Look down at your chest and hold E: "Unclip your tether" with the warning, UNCLIPPING percent on the wrist strip, you drift. Let go of E early: nothing happens, still clipped.
- [ ] Adrift: beacon counts from 1:00 on the wrist strip and the pilot line. Grab a rail: ON HULL, the count stops. Let go: a fresh 1:00.
- [ ] Let the beacon run out: honk, radio line, PA, then pickup 10 s later. You land in the crew quarters, suited, with a "Picked up by Gopher Recovery Tug #7" line and a 100 fee. Payout shows an "Airlock and recovery" group with the 150 report and the 100 tow.
- [ ] Drift away fast (puff): past 60 m the tug is called at once; past about 65 to 90 m you stop gaining distance.
- [ ] Hold something (a crate) and get picked up: the crate stays outside, billed as lost.
- [ ] `EvaAdriftStatus`, `EvaBeacon 5`, `EvaTugNow now` work.
**Two players:**
- [ ] Client unclips and drifts: the host sees "name BEACON 0:xx" in the CREW OUTSIDE line, the lamp goes red, the client's own wrist strip shows the same time within a second.
- [ ] Host steps out clipped and looks at the drifting client, presses Grab: the client is towed. Walk the host back along the hull to the hatch: the client follows without snapping back, can puff only weakly and cannot grab a rail. Host presses Grab near a rail: the host holds the rail and the client stays in hand. Tap Throw: let go gently. Hold Throw: thrown.
- [ ] Swap roles: client rescues host (the towed side is the host).
- [ ] Asteroid field with someone on a rail, unclipped: shaken off, becomes adrift with cause Event. Same clipped: swings, no state change. Braced (Left Ctrl): holds on.
- [ ] Arrival with someone adrift: collected at once, tow fee billed.
**Lag (`Net PktLag=100 PktLoss=2`):**
- [ ] Tow in both roles: no rubber-banding on the towed side, no snap when you let go (the velocity you let go with is kept).
- [ ] Beacon clocks on both machines agree within about a second; honk and pickup happen once.
**Try to break it:**
- [ ] Press Grab twice quickly at an adrift crewmate; press Grab on someone clipped on, inside, or behind the hull: refused, nothing stuck.
- [ ] Two rescuers grab the same person in the same moment: only one holds them.
- [ ] While towing, pick up a tool or crate (refused), go in through the hatch with the towed person (the hold ends, they are not left stuck to you), let the towed person clip on (ends), have the tug pick up either person (the other is free within about a second and can grab things again).
- [ ] A towing or towed player disconnects: the other is free at once, no stuck "holding" state.
- [ ] Late join while one is adrift and another is towing: the joiner sees the beacon text, the towed body following, and the tug text.
- [ ] Disconnect while the tug is on its way: no tow fee. Rejoin (known issue: the report may bill again).
- [ ] Look at another player's chest and press E: nothing happens (only your own D-ring is a Use target); a crewmate is never a Use target; passengers still serve and calm.
- [ ] Unclip over and over: only one 150 report per person per mission; a new mission can bill it again.

## F6c build split and interface (gameplay-coder, 18 Dec 2026)

**gameplay-coder (built):** `EVA/OutsideStateComponent.h/.cpp`, `UOutsideStateComponent` ("OutsideState") on every
`AToTheMoonCharacter` (passengers get it in stage 11).
- **State (server, replicated `FOutsideNetState`, late joiners get it with the pawn):** derived 10 times a second from
  physics-netcode's EVA state: not outside (walking) = `Inside`; outside and clipped = `OutsideTethered` (a planned EVA:
  no fee, no tug); outside and unclipped = `Adrift`. Cause: `None`, `Self`, `Event` (stage 9/11 append `Lever`,
  `Interlock`, `Consequence` at the end; stored by value). Fields: adrift start, the timer end (the beacon; stage 11's
  float ring reuses it), on-hull, report filed, tug called and its arrival time. All times are server time.
- **Unclip (your own D-ring):** your own pawn is the Use target when you are outside, clipped, looking at least
  `UnclipLookDownDeg` 40 below level (from the body's up) and nothing else usable is in view. Hold Use
  `UnclipHoldSeconds` 1.5: the wrist strip shows "UNCLIPPING... n%", the prompt "Unclip your tether" warns in amber;
  looking up or letting go cancels. Done: the tether unclips (the reel stays at the hatch), `Adrift`, cause `Self`.
  Other crew are never Use targets. Not while the arrival reel-in is hauling you.
- **Clip back on:** the existing D-ring Use (1 s) works from outside too; no change in the tether code. (No Grab on the
  D-ring: Use only.)
- **"Back on the hull" (my call):** holding a grab rail (`IsOnRail`). The beacon stops while you hold one; letting go
  while still unclipped starts a fresh full count. Inside the hatch, or clipped again, ends the adrift spell (no tow).
- **Beacon:** `BeaconSeconds` 60. Runs out, or adrift farther than `TugCallRangeCm` 60 m from the nearest grab rail
  (the hatch when a level has no rails) = the tug is called: a honk (SFX_TugHonk, the delivery buzzer until it exists),
  a radio line on the PA subtitle and a notice to everyone, then after `TugWaitSeconds` 10 the pickup. Once called it
  is committed. At Arrival or later anyone adrift is collected at once.
- **Pickup:** hands emptied (the held thing stays outside: the overboard rules), unclipped (the reel is free and home),
  a carried or led passenger put down / let go where they are (the stage 7/12 release), walking, teleported to the
  CrewQuarters point (actor tag `CrewQuarters`, PF_CrewQuarters), still suited. Fix after the 2P test: the spot is the
  first free one on the point or on rings of 75 / 140 / 200 cm round it (sideways, then forward and back, then the
  diagonals), each needing floor at the point's height, no wall in between and room for the capsule; none free (or no
  point) = the airlock room's set-down spots.
- **Fees (category `Airlock and recovery`, new `EMissionFeeCategory::AirlockRecovery`, statement after Passengers):**
  spacewalk report `SpacewalkReportFee` 150 the first time a person is adrift in a mission ("Gopher Spacelines Safety
  Office: spacewalk report filed for Zib"); crew tow `CrewTowFee` 100 at the pickup ("Picked up by Gopher Recovery Tug
  #7: Zib. Invoiced for the tow."). Reset at MissionStart. Outside a mission nothing is billed. The "report filed"
  record lives on the world (`UOutsideStateRecords`, server), keyed by the player's unique net id (else their name), so
  a player who drops and rejoins is not billed a second report.
- **Shows:** the wrist strip ("ADRIFT  BEACON 0:41", "ADRIFT  ON HULL", "ADRIFT  TUG 0:08"), the pilot line's names
  ("Kit BEACON 0:41"; the ADRIFT line flashes red in step with the lamp), the ADRIFT lamp label ("ADRIFT 0:41",
  "ADRIFT TUG"), the airlock debug line. The tow: the rescuer's strip adds "HOLDING Kit"; the towed one's reads
  "ADRIFT  BEACON 0:41  TOWED BY Zib: hang on" (the beacon text hidden only while it is stopped on a rail).
- **Drop-out while adrift:** the component dies with the pawn; no timers (the tick is the clock), nothing billed, the
  reel is already free.
- Numbers live in `FEvaAirlockTuning` (the mission template's EVA airlock tuning), copied to clients by the airlock.
- Debug: `EvaUnclip` (= the own D-ring: adrift, Self), `EvaAdriftStatus`, `EvaBeacon [s]` (default 5),
  `EvaTugNow [now]`; `EvaShake` also reports the shake-off to the outside state.

**For physics-netcode (the hazards and the tow):**
- `UOutsideStateComponent::Get(Actor)`; any side: `IsAdrift()`, `IsOutside()`, `GetState()`, `GetCause()`,
  `IsTugCalled()`; `OnOutsideStateChanged` (native multicast: component, old, new; every machine).
- Server: `NotifyShakenOff(FVector Push)` after a shake-off: unclipped = the cause becomes `Event`; a clipped person
  swings (no change). Safe to call on anyone, from any side.
- Nothing to call for the tow: when the rescuer brings the adrift one back inside (walking) they read `Inside`; clipped
  on reads `OutsideTethered`. The spacewalk report still stands; no tow fee.

**Stage 11 extension points:** a rescue-bonus-paid flag and `bStowaway` (no report) go in `FOutsideNetState`; the
45 s float ring sets the timer for unsuited people; passengers call `ServerCallTug` and bill `TowFee.Passenger`
instead of the crew tow; new causes at the end of `EOutsideCause`.

**physics-netcode (built 18 Dec 2026, DebugGame builds pass; not PIE tested; header changes, so the Editor target needs a
full build):**
- **Asteroid shake-off** (`UEvaWorldSubsystem::ServerAsteroidHit`, called by `UAsteroidFieldComponent::ResolveContact`,
  server): a real hit (not glancing, not junk) shakes off every unbraced spacewalker **on a rail** within
  `AsteroidShakeRadiusCm` 400 of the touching point on the hull (the draw actor's ship frame, as the shatter cosmetic
  places it; else the zone's outside job point, else its hole). Push away from the hit at `AsteroidShakeLightCmS` 200 /
  `AsteroidShakeHeavyCmS` 280 through `TryGripBreak` (which adds the rail's out share, caps at 300 and respects the
  brace and the 1 s shake cooldown). Floaters are never pushed (rocks never touch a person); tethers are never touched.
  Each one thrown off is reported with `NotifyShakenOff(Push)` (unclipped = cause `Event`; clipped = they just swing out
  to the end of the line and yo-yo).
- **Near-miss shove** (`ServerAsteroidNearMiss`, from `ResolveNearMiss` and from glancing blows, which F4 already counts
  as near misses): a felt shove like a hard turn: every unbraced spacewalker on a rail is thrown off along the direction
  loose bodies are kicked inside (away from the rock) at `NearMissShakeCmS` 150 (0 = off), also reported with
  `NotifyShakenOff`. My call: lane wall bumps report too (a hazard); hard manoeuvres do not (the pilot's doing).
- **Tow an adrift crewmate** (`EVA/EvaTow.cpp`, members of `UToTheMoonCharacterMovementComponent`):
  - Grab (outside, empty hands, not held yourself) on a crew member who is floating, unclipped and not in a tow, within
    the grabber's 200 cm reach and a `TowGrabConeDeg` 25 view cone with no hull in between, wins over the rail grip.
    Server RPC `ServerEvaTowGrab`; the server re-checks (reach + `TowGrabExtraReachCm` 80, static line of sight).
  - Replicated: `EvaTowState` on the towed person (rescuer, serial, release velocity) and `EvaTowTarget` on the
    rescuer; any side `IsEvaTowing()`, `IsEvaTowed()`, `GetEvaTowTarget()`, `GetEvaTowRescuer()` (both halves must
    agree). Gameplay can read these for the HUD ("HOLDING Kit", "TOWED BY Zib").
  - **How it moves (my call: a soft hand-hold, not an attachment):** the towed person stays in their own predicted
    `EVA_Float` move. Their velocity turns toward the rescuer's at `TowDragPerSecond` 3/s, they never close in nearer
    than `TowMinDistanceCm` 75 and never trail farther than `TowLeashCm` 130 (a stretched hold is taken in at most
    `TowCatchUpSpeedCmS` 250 faster than the rescuer moves, so the grab never yanks). Cap `TowMaxSpeedCmS` 450 (the
    arrival reel-in still tows). The two capsules ignore each other in movement sweeps while towing (every machine).
  - **Prediction:** each machine tows against its own copy of the rescuer (the server: the real one; the towed owner:
    its simulated proxy, a ping late). The server takes the towed owner's position, without a correction, within
    `TowClientTrustCm` 250 of its own (a wall-checked adopt, like the crate trust), and for `TowReleaseTrustSeconds` 1 s
    plus the ping after the release; mode differences at the hatch are adopted too. No rubber-banding; other players see
    the towed body trail a little farther (lag x speed), which a hand-hold hides. An attachment was rejected: an
    attached autonomous pawn is corrected against the server's rescuer every frame, and the proxy's yaw jitter moves it.
  - **The rescuer** moves exactly as before: climbs rails (floating with someone in hand, Grab catches a rail within
    reach and keeps them), self-reels, is reeled by the crank or the arrival reel-in.
  - **The towed person:** own puffs at `TowedPuffScale` 0.35 of their push (still costs a puff; 0 = blocked), no rail
    catching while held, felt push as usual.
  - **Let go:** the throw button: a tap (< `OutsideThrowTapSeconds` 0.3) lets go at their own drift + 30 cm/s ahead; held
    longer is a throw along the view at the grabber's outside throw speed (150-400 by charge) x `TowThrowScale` 0.75,
    from the rescuer's velocity, capped at 300. Grab while floating with no rail in reach also lets go gently. The
    release velocity replicates (`EvaTowState`), the towed owner applies it when it hears of it.
  - **Ends by itself (server, each tick):** the towed person is back inside (crossing the hatch plane into the hold puts
    them in falling, so the outside state reads `Inside`; the tug pickup does the same), clips on, is on a rail, the
    rescuer took a prop, the rescuer or the towed person leaves (EndPlay), or the hold stays stretched past
    `TowBreakDistanceCm` 350 for `TowBreakSeconds` 1 (snagged on the hull). Logs `[EVA] Tow: ...`.
  - **Grabber routing** (`Physics/GrabberComponent.cpp`): while towing, `RequestGrabOrDrop` is the tow's Grab press,
    `BeginThrowCharge`/`EndThrowCharge` charge and release the person, and `ServerGrab` refuses props. No change in
    `ToTheMoonCharacter.cpp`: the existing Grab and Throw bindings reach these.
- **Adrift floating:** unclipped floaters have no tether pull (no `Clipped` flag in the move), keep their drift (no
  damping) and keep the 6 puffs per 10 s bucket (unchanged). New gentle drift cap in the predicted move: past
  `AdriftDriftSoftCm` 65 m from the box round every grab rail (never farther than the nearest rail the tug's 60 m rule
  uses, so the tug is always called first) the speed away from the ship dies out at `AdriftOutwardBrakePerSecond`
  1.5/s; past `AdriftDriftHardCm` 90 m there is none. Speed along or back toward the ship is untouched.
- **Perf:** new `ttm.Eva.PerfLog` slots "tow and drift" (the hand-hold and drift cap per move, the server's tow
  checks) and "rock shake-off" (per hit or near miss). Expected well under 0.01 ms a frame on top of the measured
  0.05 ms; editor-operator to confirm.
- **Debug (host console):** `ttm.Eva.TestRockHit [metres] [heavy]` fakes a hit that many metres along the rail from
  the first spacewalker on a rail (default 2; no damage, same code path as a real hit); `ttm.Eva.TestNearMiss` fakes a
  near-miss shove. Real rocks: F4's `NavRock`.
- All numbers are in `FEvaPhysicsTuning` (`UEvaPhysicsSettings`, Project Settings), PLACEHOLDER.

## F6e: Suit thrusters, the Gibby Jets (Jake, 20 Dec 2026)

**Status (24 Dec 2026): F6e-1 built, needs playtest (reviewed by reading at 9915c6d; checklist at the end of this doc);
F6e-2 (refills, pilot line) built, needs playtest (reviewed by reading at dd0f72c); F6e-3 (look and sound) built, needs
playtest (reviewed by reading at 180334b).** Owner: game-designer. Built after the Earth launch (E1-E6) and the
dome terminal (T1-T4); the main session slots it in `Docs/Roadmap.md`. Every number is a PLACEHOLDER for playtest.
Design calls are marked **[Claude, 20 Dec 2026]**; change any.

### What Jake asked for [Jake, 20 Dec 2026]

"For the space walk there needs to be some Omnidirectional thrust on the EVA suit to control your float when doing
repair work."

### What is built today (F6a-F6d)

- Off a rail a spacewalker floats in `EVA_Float`: no gravity, the felt push as acceleration, a 300 cm/s cap relative to
  the ship (`FloatMaxSpeedCmS`). **Jump = a puff** of 80 cm/s toward where you look (`PuffSpeedCmS`), 6 per 10 s suited
  (3 unsuited, 35 % while towed). The wrist strip shows `PUFFS 4/6`.
- On a rail (`EVA_Rail`): W / S along it, A / D lean, Jump pushes off at 250 cm/s, Left Ctrl braces (never shaken off).
- Tether 32 m with a yo-yo at the end; crank 150 cm/s, self-reel (R) 60 cm/s; LOCK.
- Adrift (unclipped): the beacon (60 s), the tug (beacon out or 60 m from the hull, `TugCallRangeCm`), the drift brake
  past 65 m soft / 90 m hard (`AdriftDriftSoftCm` 6,500, `AdriftDriftHardCm` 9,000; `Docs/Mechanics.md` says 6.5 m and
  9 m, a units slip in that doc).

**The problem:** puffs are a hop, not control. You can't hover beside a dent, you overshoot a job and have to wait for
the cooldown, and every job wants a rail within 1.5 m. Repair work floating is a chore instead of a skill.

### Goal and player fantasy

"Strap on the Gibby Jets and fly like a 60s comic-book hero. Mostly." A clipped-on spacewalker flies freely round the
hull on a cheery chrome backpack of cold-gas jets, parks beside the job with the station hold, and works with both hands.
The jets are wobbly enough to overshoot, the tank is small enough to watch, and the rail stays the free, safe way. The
co-op moments: "Hold still, I'm riveting!", "You're drifting off the nose!", and the pilot's hard turn that blows the
hold and sends a spacewalker sailing off with a yelp.

### How it works

**Who gets jets [Claude, 20 Dec 2026]:** a suited crew member who is **floating and clipped on**. On a rail the jets
are off (no gas used). Unsuited people (stage 11 hood and ring) never have jets: they keep today's 3 puffs.

**1. Thrust on all axes (Must).**
- **W / S:** forward and back along where you look (pitch included, so look at the dent and press W).
- **A / D:** strafe left and right (along the view's level right).
- **Left Shift / Left Ctrl:** up and down along the **ship's** up, whatever your pitch ("rise along the hull").
  **Jake's default binding, 20 Dec 2026.** Left Ctrl is also Brace, with no clash: Brace only works on a rail, and the
  jets are off on a rail, so Ctrl means brace on a rail and down while floating.
- Each held direction adds `JetThrustCmS2` 120 cm/s²; combined inputs are normalised so a diagonal is no faster. The
  speed cap stays 300 cm/s relative to the ship; past it thrust does nothing.
- **The wobble (the comedy, deterministic):** jets take `JetSpoolUpSeconds` 0.2 s to come to full and
  `JetSpoolDownSeconds` 0.4 s to die away after you let go, so you always glide a little past where you meant to stop
  (about 25 to 60 cm at working speeds). The camera gets a small cosmetic shudder while any nozzle fires; it never
  moves the body, so prediction stays exact.
- Holding a heavy thing (a hull plate, the antenna dish) thrusts at x0.8; towing an adrift crewmate (F6c) at x0.6.

**2. The station hold (Must).** **Space (Jump) toggles STATION HOLD** while the jets are live; when they are out
(unclipped or an empty tank) Space is the emergency puff, as today [Claude, 20 Dec 2026, after Jake moved up/down to
Shift/Ctrl]. (wrist strip `HOLD`, a two-note "ding-ding").
- On: the jets brake you relative to the hull at up to `HoldBrakeCmS2` 180 cm/s² until you are under 3 cm/s, then pin
  you to that spot (the anchor) with a soft spring (back within 15 cm). The hull is the frame: the felt push is what it
  fights.
- While it is on, thrust still moves you; when you let go the hold brakes you and re-anchors where you stop (after the
  0.4 s spool-down: so you still overshoot a little, then settle back).
- **It counts as braced for tool work** [Claude, 20 Dec 2026]: you can pry, hammer, rivet and bolt without a rail. Each
  mallet hit and each pry pull kicks you back 20 cm/s (`ToolRecoilCmS`); the hold soaks it (gas), so with the hold off
  every swing pushes you away from the dent. Before F6e the pry needed a rail or a brace; now the hold is the third way.
- **It is not a rail brace.** A felt push stronger than 180 cm/s² (any hard turn that breaks grip, 300+) overpowers it:
  you slide, the hold re-anchors where you end up, and it burns gas the whole time. An asteroid shake-off is applied as
  today (a velocity), then the hold brakes it. Only Left Ctrl on a rail is "never shaken off". So "Rocks! Brace!" still
  means "grab a rail".
- The hold switches off by itself on a rail, on the arrival reel-in, when the tank is empty, and when you unclip.

**3. The propellant tank (Must).** Wrist strip `JETS 72%`, replacing `PUFFS 4/6` while the jets work.
- A suit comes out of the locker with a full tank (100 %). The tank belongs to the suit you are wearing; MissionStart
  puts every suit back full.
- Full thrust burns `JetBurnPerSecond` 2.5 % a second (40 s of thrust in a tank; about 4,800 cm/s of speed change in
  all). The station hold costs `HoldIdlePerSecond` 0.3 % a second while holding still, plus the thrust rate for the
  braking it does. Coasting is free. (Billing since 24 Dec 2026: braking bills its useful braking, never above the
  full-thrust rate; on the anchor against a steady push it bills at most 0.8 %/s. See the F6e-1 tank-cost follow-up.) A typical job trip (out, one or two jobs, back) should use about half a tank with
  the hold on (playtest target).
- **Low (25 %):** the gauge turns amber and the backpack beeps every 2 s. **Under 10 %:** the jets sputter (thrust
  comes in 0.3 s on / 0.2 s off pulses from when you press; deterministic). **Empty:** a dry "click-click"; you are in
  the emergency mode below.
- Free to refill (no money line) [Claude, 20 Dec 2026]: the cost is the trip back.

**4. Refilling (Must).**
- **The suit locker** (cabin, bulkhead A): suited, hold Use 4 s, "Refill your Gibby Jets": full. When vitals (stage 17,
  `Docs/Vitals_Plan.md`) are built the same 4 s hold refills both tanks ("Refill your suit"; settled in Vitals V1,
  [Claude, 24 Dec 2026]: the old 10 s "Top up your air" is dropped).
- **The JET TOP-UP valve** (new, on the hold's port wall by the rear-door CYCLE panel, within reach of both D-rings): a
  60s brass hose bib with a dial. Hold Use: 0 to 100 % in 6 s (any fraction counts). It works in a vented hold, so a
  spacewalker refuels without cycling in. You must be inside the hold (behind the rear door plane): pull yourself in on
  the door ring, top up, go back out. A pit stop.

**5. The old puffs: kept as the emergency mode (Must) [Claude, 20 Dec 2026].** The suit's puffs are not removed; they
are what you have when the jets don't work:
- **Unclipped (adrift, or a Human Cannonball dare): the jets cut out at once.** A cough, a sad descending whistle, the
  wrist strip `JETS: TETHERED USE ONLY`, and the backpack's stencil says the same. You get today's suited puffs (Jump,
  80 cm/s toward the view, 6 per 10 s). Clip back on (or grab a rail and get back on a line) and the jets come back.
- **Empty tank:** the same puffs, clipped or not.
- Why: the adrift game (beacon, tug, tow, life ring, spacewalk report) is built, tested and priced on puffs. Jets for
  adrift people would let anyone fly home from 60 m in seconds and make the tug a formality. With the cut-out, F6e
  changes nothing about being adrift: **never worse than today, never a way round the tug.** It also keeps the
  "unclipping is a choice" rule meaningful.

### How it fits the built rules

| Built rule | With the Gibby Jets |
| --- | --- |
| Felt push (F2) | Still applies to every floater; the jets add to it; the station hold fights it up to 180 cm/s². A gentle pilot (or AUTO) means a cheap hold; hard flying burns your gas |
| Grip break on a rail | Unchanged. Thrown off, you are floating: thrust or the hold can stop you (gas), the line catches you if you don't |
| Asteroid shake-off and near miss (F6c) | Unchanged push; then the hold brakes it if it is on |
| Tether, 32 m, yo-yo | Unchanged: thrust never stretches the line; jetting into the end yo-yos as today. Self-reel and the crank need no gas |
| LOCK, crank, self-reel | Unchanged. Out of gas and clipped = self-reel home (60 cm/s) or shout for the crank |
| Arrival reel-in | Jets and hold off for the limp tow, as today ("Hauled in by the tether") |
| Adrift, beacon, tug, drift brake | Unchanged: unclipped means puffs only (above) |
| The tow (F6c) | A clipped rescuer with jets can fly an adrift crewmate home (thrust x0.6): the best rescue in the game, and it costs the rescuer's gas |
| 300 cm/s cap | Unchanged, relative to the ship |
| Outside jobs (F6b) | Reach and times unchanged. The hold counts as braced for the pry; tool recoil 20 cm/s per hit or pull. Two-person speed-ups unchanged |
| Vitals (stage 17, planned) | A separate tank: jetting never uses your air. Refilled in the same locker hold |

### Co-op roles and player counts

| Crew | How it plays |
| --- | --- |
| **1** | The station hold is the solo player's second pair of hands: park at the dent, hammer, go. AUTO on keeps the hold cheap. Out of gas: self-reel |
| **2** | The pilot flies gently because a hard turn now costs the spacewalker gas as well as their grip. "I'm holding, don't turn!" |
| **3** | The reel minder watches the JETS figure on the pilot's CREW OUTSIDE line and calls the pit stop: "You're on 20, come and top up" |
| **4** | Two spacewalkers: one hovers holding the plate on station hold, the other rivets; or one flies a shaken-off friend back on the tow |

**Join late:** take the free suit; its tank is full. **Drop:** the suit goes back to the locker as today (full again
next time it is put on).

### Physics objects and failure states (exact tuning to physics-netcode)

| What | Rough numbers | What goes wrong (the comedy) |
| --- | --- | --- |
| The spacewalker with Gibby Jets | 120 cm/s² thrust, 0.2 s spool up, 0.4 s down | Overshoots the job and glides past the nose; spins round to look back and flies the wrong way (thrust follows the view) |
| The station hold | 180 cm/s² brake, 15 cm spring | Holds until the pilot banks hard, then lets go and you sail off yelling, dragging the tether |
| The tank | 40 s of thrust | Sputters in the middle of the windshield scrape; dies with a click halfway back to the door |
| Mallet and pry recoil | 20 cm/s a hit | With the hold off, five mallet hits walk you away from the dent ("hit, drift, swear, jet back") |
| Unclipping | jets cut out at once | Human Cannonball dares: the jets cough the moment you unclip |

### UI needed

- Wrist strip: `TETHER 12/32 m | JETS 72% | HOLD | BRACED`; `JETS` amber at 25 %, red and blinking at 10 %; `JETS: TETHERED
  USE ONLY | PUFFS 4/6` unclipped; `JETS EMPTY | PUFFS 4/6` empty. (Gameplay-coder.)
- Prompts: "Refill your Gibby Jets" (locker, valve), the valve's fill percent.
- Pilot panel CREW OUTSIDE line: each spacewalker's jets percent after the name ("Zib 32 m, jets 40%").
- Debug line: `EVA jets 72% | hold on (anchor 4 cm) | thrust F+U | spool 0.6`.

### Content needed (art-director brief first: `Docs/Art/Brief_F6e_GibbyJets.md`)

- **The Gibby Jets backpack** (pipeline-artist): replaces or bolts onto the suit's backpack. Twin chrome bottles with
  little tail fins, a curved orange-and-teal housing, **eight nozzles** at the corners (two each forward, aft, up,
  down; strafe uses a pair from the sides), each a named socket for the VFX. A decal: "GIBBY JETS: Go Further, Faster,
  Free-er!" with Gibby riding a rocket, and a small red "TETHERED USE ONLY" stencil. Low poly, readable from across the
  hull.
- **Nozzle VFX** (pipeline-artist): short white cold-gas puffs per nozzle (Niagara, cheap, one emitter per socket), a
  thin sputter version, a cough and grey wisp at the cut-out. Every machine plays them from the replicated firing bits,
  so friends can see which way you are about to overshoot.
- **Sounds:** a soft "fwip" per firing nozzle (looped while held), sputter, cut-out cough and whistle, empty
  click-click, the hold's "ding-ding", the low beep, the valve's hiss and dial tick.
- **The JET TOP-UP valve** prop: brass hose bib on a hazard-striped plate, a round dial, a short hose with a bayonet end.

### Server and client split

| Piece | Runs on | Replicated as |
| --- | --- | --- |
| Thrust, spool, station hold, anchor, tool recoil, sputter | Owning client predicts, server authoritative (`EVA_Float`) | The thrust input (three axes, a few levels each) and the HOLD flag ride in the saved move; the anchor is set by both from the same moves |
| The tank level | Simulated on the owner and the server from the moves (as the puff budget is today); the server's value wins | A refill or reset sends a "tank serial" plus level (owner-only), so the owner's simulation jumps with it |
| Jets cut-out on unclip, emergency puffs | Both, from the replicated Clipped flag already in the move | Nothing new |
| Refill at the locker and the valve | Server (Use hold) | Tank serial and level as above |
| Nozzle VFX and sounds for other players | Every machine | A 6-bit "firing" mask on the movement component, sent for simulated proxies |
| Wrist strip, pilot line | Every machine from the above | The owner shows its predicted tank and the server its authoritative one, both in whole percent (they can differ by about 1 %, a round trip of burn; a correction brings the server's). Other players' machines get it in 5 % steps (for the pilot line) |

The server keeps today's checks: it accepts a client position only if its own simulation agrees within the budget, and
a client claiming thrust with an empty server tank is corrected.

### Debug (not in Shipping)

`EvaJets <0-100>` (set your tank), `EvaJetsInfinite [on|off]`, `EvaHold [on|off]`, `EvaStatus` prints thrust, tank,
hold and anchor; `ttm.Eva.JetDebug 1` draws the anchor and the thrust vector.

### Economy hooks (economy-designer: checks, no new money)

- No new fee or price: refills are free, the jets are standard kit (a better backpack is a later upgrade idea, Could:
  "Gibby Jets Deluxe", a bigger tank, in the Wish Book).
- Check: job trips get shorter. Re-time the EVA trip in `damage_sim.py` (today 45-70 s) and say whether the 90 s field
  Cruise still fits; nothing should get easier to the point of a free EXEMPLARY.
  - **Done [Claude, 25 Dec 2026], economy-designer, stage 17 V4.** The trip is out 31 s (locker, suit, clip, seal,
    CYCLE, door, 8 s of jets) and in 15 s; it was 25 and 20. One trip with a rivet takes 66 s (was 65), so it still
    fits in the 74 s after the field. No damage rule moves and there is no free EXEMPLARY. See `Docs/Economy.md`,
    "Vitals and death: the money".
- Check: tug and tow rates unchanged (adrift play is unchanged by design); spacewalk report unchanged.

### Build stages (one PR each, after the Earth launch and the dome terminal)

- **F6e-1. Jets, hold and tank (Must; the smallest playtestable stage).** physics-netcode: the thrust, spool, station
  hold, recoil and tank inside `EVA_Float` with prediction and server authority, the cut-out to emergency puffs, the
  firing mask, all numbers in `FEvaPhysicsTuning`. gameplay-coder: the input actions (`IA_EvaUp`, `IA_EvaDown`,
  `IA_EvaHold`, with the same runtime fallback mapping as Brace and Reel), the wrist strip, the debug commands.
  Test with `EvaJets` (no refill yet; MissionStart refills).
  - **F6e-1 gameplay side, as built (gameplay-coder, 22 Dec 2026).** Coded against a bridge, ahead of the movement API.
    - **Input** (`AToTheMoonCharacter`): new slots `EvaUpAction` (IA_EvaUp, Left Shift), `EvaDownAction` (IA_EvaDown,
      Left Ctrl) and `EvaHoldAction` (IA_EvaHold, Space).
      - Empty slots get runtime actions in the same `IMC_EvaFallback` context as Brace and Reel (priority 1).
      - The three never consume their key, so Space still reaches Jump and Ctrl still reaches Brace.
      - W/S/A/D also reach the jets: the Move action's Completed event zeroes them.
      - While the jets are live, Jump does not puff; Space toggles STATION HOLD instead.
      - The owner's inputs: `GetJetMoveInput()` and `GetJetVerticalInput()` on the character, and pushed through the bridge.
    - **Bridge** (`EVA/EvaPhysicsBridge.h`, F6e block):
      - `FEvaJetReadout` and `GetJets` are what everything shows.
      - Local: `SetJetMoveInput`, `SetJetVerticalInput` and `ToggleStationHold`.
      - Server: `SetJetTank`, `SetJetsInfinite` and `SetStationHold`.
      - `DescribeJets` gives the debug text.
      - The bodies are in `EVA/EvaPhysicsBridgeJets.cpp`, safe stubs (no jets, puffs as today). physics-netcode owns that file and fills it in.
    - **Wrist strip:** `JETS 72%`, plus `  |  HOLD`, replaces `PUFFS`.
      - `JETS 22% LOW` under the low level; red blinking under the sputter level.
      - `JETS EMPTY  |  PUFFS 4/6`; `JETS: TETHERED USE ONLY  |  PUFFS 4/6` unclipped.
      - The strip has one warning colour (red), so the spec's amber at 25 % is the word LOW for now.
    - **Debug:** `EvaJets <0-100>`, `EvaJetsInfinite [on|off]`, `EvaHold [on|off]` (server, your pawn).
      - The EvaStatus and HUD debug lines add `jets 72% | hold on (anchor 4 cm) | thrust F+U (120 cm/s2) | spool 0.6`.
      - `ttm.Eva.JetDebug 1` draws the anchor (green) and the thrust vector (orange) from the readout.
    - **Jobs** (after physics 752f629):
      - The pry's leverage is `HasToolLeverage`: braced, on a rail, or STATION HOLD. The hint reads "Brace (Ctrl), hold a rail or STATION HOLD (Space) for leverage."
      - Each mallet hit, and each pry pull that bites (the start of a pull with leverage), calls `ApplyToolRecoil`, away from the job point. Server only.
      - MissionStart needs no tank call: the airlock's MissionStart puts every suit back in its locker, and putting a suit on fills the tank.
    - **Physics** (physics-netcode, 752f629 and the follow-up; `EVA/EvaJets.cpp`, numbers in `FEvaPhysicsTuning` "Jets"):
      - Inside the predicted EVA_Float move. W/S/A/D come from the move's own input acceleration (as on a rail), so
        `SetJetMoveInput` stores nothing. Up, Down and Hold ride in the move as 3 bits; a tool-recoil kick adds an 8-bit id.
      - Spool: up 0.2 s, down 0.4 s. Reducing or reversing the push goes at the spool-down rate.
      - Sputter under 10 %: 0.3 s on / 0.2 s off from the press. An off pulse is a cough: the thrust stops at once, with no spool-down.
      - STATION HOLD: it waits for the spool to die, then brakes at up to 180 cm/s2 (fighting the felt push too). Under 3 cm/s
        it anchors. The spring is 2.5/s, at most 30 cm/s. Pushed more than 30 cm off, the anchor slides along with you.
        Idle cost: 0.3 %/s.
      - The tank burns in step with the push (full thrust 2.5 %/s; braking counts too). It is saved per move for replays.
        The server's tank wins: a set (suit on, `EvaJets`, the F6e-2 refills) goes to the owner as a serial plus level.
        The debug `EvaHold` request rides along with it to the owner.
      - Cut-out (unclipped, empty, the arrival reel-in, towed or on the ring): the spool and anchor reset at once, and the hold switches off.
        Self-reel suspends thrust and the hold (no gas).
      - Recoil: `ApplyToolRecoil` sends an additive 20 cm/s kick to the owner, like the F5d shove. The owner's next move adds it,
        and the server adds the same kick on that move. After 1 s without it, the server adds it itself (a correction).
      - Other players get the firing mask plus a hold bit, the tank in 5 % steps, and the jet state.
      - Headless test: `Tools/Tests/eva/jets_headless.sh` (`ttm.EvaJetTest`, host pawn, no prediction).
        - PASS at 30/60/120 Hz.
        - The six directions each point the right way (cos 1.000). A 0.4 s burst reaches 34-36 cm/s; the glide past is 26-31 cm; the hold anchors 0.7 s after the release.
        - The cap is 300.0 cm/s; the burn is 2.45 %/s.
        - The hold stops you from 300 cm/s in 2.05 s, using 6.7 % of the tank.
        - Three kicks with the hold on keep you within 1.4 cm of the anchor. With the hold off, a kick leaves you drifting at 20 cm/s.
        - A 5 % tank lasts 4.7 s with 20 firing flips, then Jump puffs and W does nothing.
        - Unclipping cuts out at once.
    - **2P follow-up** (physics-netcode, after the editor round on a18c0d8):
      - **The re-anchor correction burst** (15 small corrections at 100 ms / 2 % as the hold caught after a hard turn).
        A correction put back the position and velocity but not the jets' own state (tank, spool, hold anchor, the anchored flag).
        The replay then ran on from the owner's own predicted anchor and spool, so the next moves missed again and the corrections chained.
        Fix: on a correction of a floating spacewalker, the server sends its jets' state with it (`FToTheMoonMoveResponseDataContainer`).
        The replay starts from that state and rewrites the saved moves' start values as it goes.
      - **The hold gives up gracefully** (coordinator's call, 22 Dec 2026). The trigger is a felt push stronger than its 180 cm/s2 brake, held for `HoldGiveUpSeconds` 0.5 s.
        After that the hold fights at `HoldGiveUpBrakeCmS2` 25 (about 0.5 %/s), and its anchor follows you.
        It catches again once the push is under `HoldCatchShare` 0.9 x 180: it brakes normally, then anchors.
        Headless 300 cm/s2 for 6 s: 4.8 % during the push and 6.8 % to brake from the 300 cm/s cap, 11.6 % in all (it was about 50 %).
        Most of the remainder is the cost of stopping from the cap, which no setting avoids.
        It gives up on the felt push, not on brake saturation, so braking from your own 300 cm/s thrust still runs at full strength.
      - The tank figure: see the server and client split table (whole percent on the owner and the server, 5 % steps elsewhere).
      - Headless lag test: `Tools/Tests/eva/jets_lag_headless.sh` runs a listen server plus a client with `-PktLag` / `-PktLoss` on the command line, and `ttm.EvaJetTest turn` on the client.
        A scripted felt push (`ttm.Eva.TestFeltCmS2`, `TestFeltStartS`, `TestFeltSeconds`, by server time, set on both processes) stands in for the hard turn.
        It counts the client's corrections during and after the push.
        Result on 22 Dec 2026, at a measured ping of 15, 128 and 225 ms (2 % loss on the lagged runs), with a 500 cm/s2 kick 0.8 s after the push as a lane-wall bump: PASS, 0 corrections during and after, tank 9.4 %.
        The same run with the state-on-correction fix turned off also gave 0 corrections, so headless does not reproduce the 2P burst. The fix is reasoned from the code, not proven by this test.
        The client now logs `[EVA] <name>: correction with the server's jets (tank, anchor, gap)` at Log level for each jets correction, so the next 2P run shows whether any remain.
        2P re-test (editor-operator, bb1af3c): hard turn 0 corrections at 100/2 twice and 200/2 once (15 before). The burst fix is proven.
    - **Tank-cost follow-up** (physics-netcode, 24 Dec 2026, after the 2P re-test). A 2P hard turn (NavInput 0.5 1 1 0 for 6 s) still cost 20-22 % to re-anchor.
      On one 100/2 trace: about 5 % fighting at the full brake before it gave up, about 4 % for the slide, about 11 % for the catch, then about 7 % holding against the manual Cruise's leftover push.
      - Why the catch burned 3.6 %/s, above the 2.5 %/s full-thrust rate: the hold was billed by its push share of the jets' thrust, and its brake (180) is 1.5 x the thrust (120), so a full brake billed 3.75 %/s. Hold and thrust were not both billed (the spool is zero while the hold works).
      - It caught at a felt push of 158 (0.9 share), so the full brake netted only about 20-85 cm/s2 of slowing while it billed for 180.
      - Coordinator's calls, now in the code:
        - Catch once the push is under `HoldCatchShare` 0.5 x 180 (was 0.9), held for `HoldCatchSeconds` 0.2 s, so a one-move felt dropout or a bump does not end the give-up early.
        - Give up after `HoldGiveUpSeconds` 0.3 s over the brake (was 0.5). Not at once: a 0.25 s lane-wall bump should not trip it.
        - Bill the brake by its useful braking: braking or catching bills the slowing along your motion less the felt push driving you, never above the full-thrust rate (thrust plus hold together capped at 2.5 %/s).
        - On the anchor: idle 0.3 plus the push share, capped at `HoldAnchoredMaxPercentPerSecond` 0.8 %/s. Holding still does no useful braking, so this cap also covers the push ramping up before the give-up.
        - The given-up fight bills at its push; I lowered `HoldGiveUpBrakeCmS2` to 15 (about 0.3 %/s, was 25) to leave margin under 12 %.
      - The idle 0.4 %/s with zero push in 2P: headless measures exactly 0.30 %/s with no push. The 2P figure is most likely the whole-percent display over a short window, or a small leftover felt push (a 5 cm/s2 felt step bills about 0.1 %/s).
      - The test: `ttm.EvaJetTest turn` now uses a shaped push like the 2P trace (`TestFeltRampS`, `TestFeltDecayS`, `TestFeltTailCmS2`, `TestFeltTailSeconds`): host-only, a 2.5 s ramp to 260 cm/s2, 8 s in all, a 4 s decay to a 35 cm/s2 tail.
        It asserts the turn plus catch (push start to re-anchor) <= 12 %, idle with no push <= 0.32 %/s and on the anchor against the tail <= 0.82 %/s.
        Host result: 9.8 % (6.3 during the push, 3.5 for the catch), re-anchor 1.4 s after the decay, idle 0.30 %/s, tail 0.80 %/s.
    - **Review fixes** (physics-netcode, 24 Dec 2026, reviewer-qa's should-fixes at 9915c6d):
      - A shove while anchored (a bump or asteroid shake-off through `Launch`) knocks the anchor loose (`HandleLaunch`), and so does any speed over 2 x `HoldSpringMaxSpeedCmS` (60 cm/s; a 20 cm/s tool kick stays anchored).
        The hold then brakes and bills it as a stop (about 4.5 % from 300 cm/s), not at the anchored 0.8 %/s cap (about 1.4 %).
      - Leaving the float (a rail, inside, a correction) clears the jets' transient state: spool, push, firing mask, press clock, anchor, give-up (`OnMovementModeChanged`).
        Before, a rail grab mid-thrust kept the spool, and the push-off played it out for up to 0.4 s (about 24 cm/s) with no key held.
      - A tool-recoil kick is a one-shot: the move clears it once applied, so a server re-run of the move (ForcePositionUpdate) cannot add it twice.
      - Self-reel cuts the jets at once (the spool too), as the comment always said.
      - `ttm.EvaJetTest` checks both: `shove` (anchored, 300 cm/s across the line, the stop must bill at least 3 %) and `railgrab` (thrust, out of the float and back, no leftover speed).
    - **Known issue carried into F6e-2** (producer call, 24 Dec 2026): at 100/2 the first mallet hit on STATION HOLD gives one correction
      (2.3 cm on 46d5633, 7.8 cm on 9915c6d); hits 2-5 give 0. The kick timing is right; the client drifts about 5 cm before the kick,
      so something client-only (likely the held mallet's collision at the first swing) pushes it. It is one correction, inside the
      allowance, so F6e-1 ships. F6e-2's editor round logs the client position per frame from E-down (mallet, hold off, empty hand)
      and hands it to physics-netcode.
- **F6e-2. Refills and the pilot line (Must).** gameplay-coder: the locker refill hold, `AEvaJetTopUpValve`, prompts,
  the pilot panel's jets figure. editor-operator: place the valve in both levels (hold port wall by the CYCLE panel),
  bind the input assets, run the tests.
  - **F6e-2 gameplay side, as built (gameplay-coder, 24 Dec 2026).** All refills are on the server: `TTMEvaPhysicsBridge::SetJetTank` sends the serial and level to the owner.
    - **Suit locker:** suited with the tank under full (99.5 %), Use is "Refill your Gibby Jets (72%)". The hold is `LockerRefillSeconds` (4 s, `FEvaAirlockTuning`) and the tank is full at the end.
      - It works at any locker; the "other locker" rule is only for taking the suit off.
      - At full tank, Use is "Take off the space suit" as before.
      - **[Claude, 24 Dec 2026]** This means taking a part-empty suit off costs a 4 s refill first. It is one key on one locker; the suit comes back full next time anyway.
      - When vitals are built, their air joins the same test (`EvaLockerRefillWanted`).
    - **JET TOP-UP valve:** `AEvaJetTopUpValve` (`EVA/EvaJetTopUpValve.h`), an `APreflightControlBase` like the CYCLE panel.
      - Continuous hold. It fills empty to full in `ValveRefillSeconds` (6 s), sent every 0.25 s, so any fraction counts. The HUD shows "[E] Refill your Gibby Jets (hold)  72%" from the tank.
      - The hold ends when the tank is full, past the rear door plane (10 cm margin), or with the suit off.
      - Refused: unsuited, outside the rear door plane ("Pull yourself inside the rear door to top up."), full.
      - Placeholder: a plate, a knob that turns a quarter while held, and a JET TOP-UP label. No sound until F6e-3.
    - `TTMEvaPhysicsBridge::GetJetTankPercent` reads the tank anywhere, inside too (gameplay's, from the movement's public getters).
    - **Pilot panel:** the CREW OUTSIDE line gives each spacewalker's tank in 5 % steps, rounded down: "CREW OUTSIDE: 1 (Zib, jets 40%)".
      - **[Claude, 24 Dec 2026]** Rounding down stays: 59.x % shows 55 %, so the pilot never reads more gas than there is.
    - **Wrist strip:** unclipped, the jets section reads `JETS: TETHER ONLY  |  PUFFS 4/6` (was "TETHERED USE ONLY", which ran past 960 px after "ADRIFT BEACON ..." on the life ring).
      - The first build showed PUFFS for "clipped, floating, jets on standby" (towed or on the ring). That branch is gone: the tow and the ring only take unclipped crew.
        Clipping on ends both: the tow lets go (EvaTow), and since the F6e-2 review the life ring lets go too (`ALifeRing::ServerCheckHeldPerson`, "clipped on").
        Before that fix a crewman who clipped on at the D-ring while on the ring stayed on it until they went indoors: jets on standby the whole time, Space still puffing (the ring's own puff rules), and the strip not showing the puffs.
    - **Held keys from a rail (fix after the editor round):** Left Shift / Left Ctrl held while the jets are not live (on a rail, where Ctrl braces; inside; on standby) go stale. A stale key gives no thrust until it is released and pressed again, so pushing off a rail with Ctrl still down no longer thrusts down. Local, in the character's input (`DoEvaVerticalHeld`, every frame a key is held).
      - Space carries nothing over: STATION HOLD and the jump only act on the press.
    - **Use target check:** the client and the server log different names for the same outer job point (EvaOuterJobPoint_2 vs _0). The server spawns those points at run time, so each machine names its replicated copy itself; the RPC sends the actor, not its name. The server checks reach (UseReach + 1 m) and its own line of sight to that actor, and the job's zone comes from the server's actor.
    - **Pry hint:** "Hold a rail (Ctrl braces on it) or STATION HOLD (Space) for leverage."
    - **Input assets:** IA_EvaUp, IA_EvaDown and IA_EvaHold (Digital, Consume Input off) are mapped in IMC_Default.
      - Keys: Left Shift, Left Ctrl, Space. That is the same context as IA_Brace (Ctrl) and IA_Jump (Space), so both actions on a key fire.
      - They are set on BP_FirstPersonCharacter by `Tools/Input/make_eva_jet_inputs.py` (headless, editor closed).
      - The runtime fallback stays for empty slots; its Brace no longer consumes Ctrl.
    - **Headless check:** `Tools/Tests/eva/valve_headless.sh` (`ttm.EvaValveTest`, host pawn). PASS on 24 Dec 2026:
      - 46 % at 3 s (the 0.25 s send step lags it a little), full and the hold ended at 6.02 s;
      - 3 m outside the door refused, 3 m inside allowed.
- **F6e-3. The look and sound (Should).** art-director brief, pipeline-artist backpack, VFX and sounds; editor-operator
  hooks them up. Until then the nozzles are invisible and the HUD carries it.
  - **F6e-3 gameplay side, as built (gameplay-coder, 24 Dec 2026; since built and tested in 2P).** Brief: `Docs/Art/Brief_F6e_GibbyJets.md`.
    - `UEvaJetsFXComponent` (`EVA/EvaJetsFXComponent.h`) on every character. Cosmetic, every machine but a dedicated server, nothing replicated. It reads `TTMEvaPhysicsBridge::GetJets` (mask, sputter) and `GetJetCues` (the counters; the first look only learns them, so a late joiner hears no old cues).
    - **VFX:** one `NS_GibbyJet` per backpack `Jet_*` socket, made on first fire and kept for the suit (8 a suit at most). Active while its bits fire; `User.Thin` = 1 while sputtering, and each pulse re-activates it (the onset burst). `NS_GibbyJetCutOut` once at `Jet_Down_L` / `_R`. The wearer doesn't see the nozzles behind them; the `Jet_Fwd` pair stays visible.
    - **Sound:** one `SFX_JetFwipLoop` a suit (+3 dB and +5 % pitch per extra direction; none while sputtering). On a direction starting, a random `SFX_JetFwipStart` take, or `SFX_JetSputter` on a sputter pulse (one per 60 ms at most). Also `SFX_JetCutOut`, `SFX_JetHoldOn` / `Off` (none on the cut-out frame, where the hold goes off too), `SFX_JetLowBeep`, and `SFX_JetEmptyClick` for the wearer only.
      - The wearer hears their own jets 2D at -6 dB, low-passed at 3 kHz, and the beep and dings 2D.
      - Others hear everything 3D on the sound's attenuation, with the beep and dings at 0.4 volume.
      - All of it is tunable on the component.
    - **Valve:** BeginPlay swaps in `SM_JetValve_Base` and `SM_JetValve_Knob` (on the `Knob` socket) when they are imported, and hides the floating label.
      - Sounds: `SFX_ValveHissLoop` while anyone holds it (every machine). `SFX_ValveDialTick` every `ValveRefillSeconds` / 10 held, timed locally rather than from the tank.
      - `SFX_FullDing` when a tank fills, multicast from the server (unreliable).
      - **[Claude, 24 Dec 2026]** The ticks follow hold time, not the tank, so other players hear them without the tank being replicated finely.
    - The suit locker's refill plays `SFX_FullDing` at the locker too (`MulticastJetsFullDing`, every machine).
    - A late joiner hears the valve's hiss if someone is already holding it (BeginPlay replays the press).
    - **Backpack yaw:** ABP_Unarmed holds the Manny torso about 23 deg off the actor's facing at idle, and less in the walk blend (the pack swings -33 to 0 deg), and the pack inherits it.
      - A -23 deg socket offset (180334b) squared the pack but broke its fit (one edge 7 cm into the torso) and swung while walking. **[Coordinator, 24 Dec 2026]** It is undone: `BackpackSocketYawDeg` is 0 and the pack sits flush on the torso.
      - **[Coordinator, 24 Dec 2026]** The plumes aim in the actor's frame, because the thrust does. Each nozzle's Niagara component follows its socket's place, with absolute rotation set every tick to the actor's rotation times its design direction:
        - Aft_L/R yaw -/+135.
        - Fwd_L/R yaw -/+30, pitch -10.
        - Up pitch +90, Down pitch -90 (L = -Y).
        - The cut-out wisp spawns the same way.
      - Headless `ttm.EvaSuitYawTest` (`Tools/Tests/eva/suit_yaw_headless.sh`, `-RenderOffscreen` because Niagara won't spawn under -nullrhi): all 8 plumes within 3 deg of design, standing 3 s and walking 4 s (12 m). PASS at 0.00 deg. The pack's own yaw is logged as information.
    - **The wearer's braking cue [Coordinator, 24 Dec 2026]:** the wearer sees none of their real nozzles. While the Back bit fires, two NS_GibbyJet puffs sit in camera space for the wearer only, at the edges of a 90 deg FOV and never over the centre:
      - each 70 cm ahead, 35 cm out and 15 cm down, turned 15 deg out, with User.LifeScale 1.5;
      - the offsets are editable on the component (`WearerBrakePuff*`).
    - **Review nits:**
      - The valve hiss replays on a fresh press, even inside the last fade, and the dial clock resets only on the first holder.
      - The low-beep clock survives a rail grab and let-go; only a refill above Low resets it (EvaJets.cpp, physics-netcode's file, a one-line change).
      - A nozzle bit counts as stopped only after `StopHoldOffSeconds` (0.1 s), not while sputtering, so a hovering hold's mask flicker is one burn and one fwip.
    - The wearer's muffle sets the audio component's `bEnableLowPassFilter` / `LowPassFilterFrequency` before `Play()`: the setters only reach a sound already playing.

### Test checklist (2-player PIE, listen server + 1 client; the client is the spacewalker unless it says otherwise)

- [ ] Client clipped on, floating: thrust in all six directions, then diagonals; speed never passes 300 cm/s; the host
      sees the client move smoothly; count corrections at 0 ms, 100 ms / 2 % and 200 ms / 2 % (target: none in steady
      thrust, at most one when a thrust starts or stops).
- [ ] Let go of W at speed: the glide-past is the same on both screens (within 5 cm).
- [ ] Station hold beside a dent on AUTO: the client hammers it out without a rail; the hold soaks the recoil; tank
      use is about the playtest target.
- [ ] Same with the hold off: each mallet hit pushes the client away.
- [ ] Host flies a gentle turn: the hold holds. Host flies a hard turn (300+): the client slides, the hold re-anchors,
      the tank drops faster; no rubber-band at 200 ms.
- [ ] Asteroid shake-off (`ttm.Eva.TestRockHit`) with the hold on: pushed, then braked; on a braced rail: not moved.
- [ ] Jet into the end of the tether: the yo-yo as today; thrust never stretches the line.
- [ ] Run the tank dry (`EvaJets 5`): sputter, click, then Jump puffs work; self-reel home.
- [ ] Unclip outside: jets cut out at once ("TETHERED USE ONLY"), puffs only; beacon and tug exactly as F6c; clip back on
      at the door ring: jets back.
- [ ] Clipped rescuer tows an adrift host home with jets (x0.6); tug not called.
- [ ] Refill at the JET TOP-UP valve in a vented hold (inside the door plane only; refused outside it); refill at the
      locker suited.
- [ ] Arrival with the hold on: reel-in is the limp tow, jets off.
- [ ] Late joiner sees the other spacewalker's nozzle puffs and the pilot line; a drop mid-thrust returns the suit.
- [ ] Cargo run regression unchanged (no one outside): NET 2,850.

### Design calls (20 Dec 2026, Claude; change any)

1. Jets only while suited, floating and clipped on; never on a rail, never for the unsuited.
2. W / S along the view, A / D strafe, Left Shift / Left Ctrl along the ship's up (Jake's binding); Space toggles the
   station hold while the jets are live, otherwise it is the emergency puff. Grab, Throw, Use, Brace (Ctrl on a rail) and
   Reel keep their keys.
3. The station hold counts as braced for tool work but loses to any felt push over its 180 cm/s²; only a rail brace is
   "never shaken off".
4. One tank, 40 s of full thrust, free refills at the suit locker and a new JET TOP-UP valve in the hold.
5. The old puffs stay as the emergency mode: unclipped (the jets cut out) or an empty tank. Adrift play, the beacon
   and the tug are unchanged.
6. Deterministic wobble (spool times, sputter pulses) so it predicts; the shudder is camera-only.
7. Separate from the planned vitals air tank; one locker hold refills both once vitals exist.

### Open questions for Jake

None blocking. One he may want to change: unclipped, the jets cut out entirely (to keep the tug and the rescues
meaningful). A softer option is weak jets (25 %) for 5 s after unclipping, enough to catch a nearby rail.

### Numbers (all PLACEHOLDER, `FEvaPhysicsTuning` unless noted)

| Name | Value | What it is |
| --- | --- | --- |
| `JetThrustCmS2` | 120 cm/s² | Thrust per input, combined inputs normalised |
| `JetSpoolUpSeconds` / `JetSpoolDownSeconds` | 0.2 s / 0.4 s | Ramp to full and back to zero (the overshoot) |
| `FloatMaxSpeedCmS` | 300 cm/s (unchanged) | Cap relative to the ship |
| `JetCarryScale` / `JetTowScale` | 0.8 / 0.6 | Thrust while holding a plate or the dish / towing a person |
| `HoldBrakeCmS2` | 180 cm/s² | Station hold's strongest brake and the felt push it can resist |
| `HoldSettleCmS` / `HoldSpringCm` | 3 cm/s / 15 cm | Under this speed it anchors; pulled back within this distance |
| `ToolRecoilCmS` | 20 cm/s | Kick per mallet hit or pry pull (soaked by the hold) |
| `JetBurnPerSecond` | 2.5 % | Full-thrust burn (40 s a tank) |
| `HoldIdlePerSecond` | 0.3 % | Holding still; braking costs the thrust rate on top |
| `HoldAnchoredMaxPercentPerSecond` | 0.8 % | On the anchor against a steady felt push: idle plus push share, at most this |
| `HoldGiveUpSeconds` / `HoldGiveUpBrakeCmS2` | 0.3 s / 15 cm/s² | Overpowered this long: give up, fight at this, the anchor follows |
| `HoldCatchShare` / `HoldCatchSeconds` | 0.5 / 0.2 s | Catch again once the push is under 0.5 x 180 for 0.2 s |
| `JetLowPercent` / `JetSputterPercent` | 25 % / 10 % | Amber and beeps / sputter (0.3 s on, 0.2 s off) |
| `LockerRefillSeconds` (`FEvaAirlockTuning`) | 4 s | Suit locker, full |
| `ValveRefillSeconds` (`FEvaAirlockTuning`) | 6 s | JET TOP-UP valve, empty to full |
| Emergency puffs | 80 cm/s, 6 per 10 s (unchanged) | Unclipped or empty tank |

### F6e-1 playtest checklist (reviewer-qa, 24 Dec 2026)

Use real keys, not only the debug commands. `EvaJets <0-100>` sets the tank.

**Solo**
- [ ] W / S / A / D, Left Shift, Left Ctrl and diagonals; Space toggles HOLD and never puffs while the jets are live.
- [ ] Hammer a dent and pry a pod on HOLD with no rail; repeat with HOLD off (each hit drifts you away, no pry).
- [ ] `EvaJets 12`: LOW, then sputter and a blinking strip, then EMPTY; Space puffs; self-reel home.
- [ ] Grab a rail while thrusting, wait, push off: note any leftover shove. Push off with Ctrl held: note the downward thrust.

**2 players**
- [ ] The client does all of the above; the host sees smooth movement and the same glide-past.
- [ ] The host flies a gentle turn and a hard turn while the client holds: the hold holds, then gives up and catches; note the tank cost.
- [ ] Two spacewalkers hammering and prying together, both on HOLD.
- [ ] One tows the other home with the jets; while towed, Space still puffs.
- [ ] Suit off, suit on again: full tank. MissionStart with someone outside: suits back, full next time.
- [ ] A late joiner sees a spacewalker floating and holding normally.

**With lag (100 ms / 2 %, then 200 ms / 2 %)**
- [ ] Thrust, hold, hard turn, rock hit on HOLD, mallet hits with HOLD off: no rubber-banding.
- [ ] Let the tank run out mid-burn: one small correction at most, both screens agree.

**Try to break it**
- [ ] Unclip mid-burn; unclip with HOLD on; clip back on.
- [ ] Jet into the end of the tether and through the hatch or rear door and back in while thrusting.
- [ ] Hold Shift or Ctrl while opening the menu or alt-tabbing: no stuck thrust.
- [ ] Freeze the client window for a second right after a mallet hit: note a double kick.
- [ ] Disconnect mid-thrust: the suit returns to the locker and the next wearer has a full tank.

### F6e-2 playtest checklist (reviewer-qa, 24 Dec 2026)

**Solo**
- [ ] Locker with a part tank: 4 s refill, then Use takes the suit off. Let go early: tank unchanged. Try both lockers.
- [ ] Valve: a 1 s squeeze adds about 17 %; empty to full in 6 s; refused full, unsuited and outside the rear door.
- [ ] Grab a rail with Ctrl, push off still holding it: no down-thrust until pressed again. Same with Shift from indoors.

**2 players**
- [ ] Both hold the valve at once: both fill. One lets go: the other carries on.
- [ ] Client refills while the host flies; the client's figure does not jump back.
- [ ] Client is the pilot: compare the CREW OUTSIDE jets figure with the spacewalker's strip at 59 % and near empty.
- [ ] MissionStart during a locker hold and during a valve hold.

**With lag (100 ms / 2 %, then 200 ms / 2 %)**
- [ ] Fill from empty while holding W with STATION HOLD on: no rubber-banding.
- [ ] Release the valve early: both screens show the same tank.

**Try to break it**
- [ ] Mash Use on the valve and the locker: no extra gas, no stuck knob.
- [ ] Disconnect while holding the valve; the knob returns and the other player can fill.
- [ ] Fill at the valve and drift out past the rear door: the hold ends.
- [ ] Try the valve from outside the hull, through a wall or porthole.
- [ ] Catch the life ring, then clip on: note Space, HOLD and the strip.

### F6e-3 playtest checklist (reviewer-qa, 24 Dec 2026)

**Solo**
- [ ] Fire each direction and diagonals: the hiss rises, stops cleanly, and the braking puffs show at the edges of the view with S.
- [ ] STATION HOLD on and off, then anchored for 30 s while cargo or the ship moves you: no chatter of fwips.
- [ ] `EvaJets 26`, then fly: beep every 2 s under 25 %, coughing pulses under 10 %, one click per press when empty.
- [ ] Unclip while thrusting: one cough and wisp, no hold ding on top.
- [ ] Valve: hiss, ticks, one ding at full. Let go and press again very fast: does the hiss stay? Locker refill: one ding.

**2 players** (host watches client, then swap)
- [ ] Nozzles match the direction, seen from behind, the side and above. The pack sits flat on the back from above, standing, walking, jumping and floating.
- [ ] Each cue plays once on each machine; the muffle is on your own jets only.
- [ ] Both on the valve at once; one lets go: the other keeps the hiss.
- [ ] Join while the other player is holding the valve, flying, or low on gas: hiss and plumes right, no burst of old cues.

**With lag (100 ms / 2 %, then 200 ms / 2 %)**
- [ ] Sputtering crewmate: coughs still read as pulses, not a steady stream or silence.
- [ ] No doubled cut-out or hold dings; no plume left on after they stop.

**Try to break it**
- [ ] Take the suit off, die or drift out of sight, leave the game while firing: no hiss left playing, no puffs left in the air.
- [ ] Mash WASD, Space and the valve.
- [ ] Unclip and clip on again several times fast.
- [ ] 4 players all thrusting at once: listen for dropped or piled-up sounds, watch the frame time.
- [ ] Package the game once: plumes, valve art and sounds are all there.
