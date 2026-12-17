# EVA Plan (milestone 4F, stage F6: the airlock and outside repairs)

**Status (17 Dec 2026): spec only, nothing built.** Owner: game-designer. Build spec for stage F6 of
`Docs/ShipFlightDamage_Plan.md` (section 6, "Outside repairs (EVA)"), which stays the summary; this doc is the detail
the coders build from. Numbers marked PLACEHOLDER are starting values for playtest; money numbers belong to
economy-designer (`Docs/Economy.md`, "Ship damage"). Every design call here was made by Claude while Jake was away and is
marked **[Claude, 17 Dec 2026]**; change any of them.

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
  the room go out too (lost overboard, existing).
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
- **Brace:** hold Crouch while on a rail: you stop moving and grip with both hands (the tool hangs from its lanyard).
  A braced crew member is never shaken off. This is the "Rocks! Brace!" callout. **[Claude, 17 Dec 2026]**

### Floating (the scary way)

- Off a rail you float in a straight line, at most **300 cm/s PLACEHOLDER relative to the ship** (the felt push and
  puffs can't build up past it). **Suit puffs:** Jump gives a small puff toward where you look, 80 cm/s
  each, 6 puffs per 10 s PLACEHOLDER (stage 11 gives an unsuited floating crew member 3 per 10 s; the suit has
  better jets). A puff gauge on the wrist strip.
- Pass within 80 cm of a rail while holding Grab and you catch it (a clunk and a lurch).
- You can bump off the hull (soft bounce, no damage).

### The tether

- **25 m PLACEHOLDER** of line from the reel to your suit. It behaves like the fuel hose (a maximum-length tether, not a
  physics rope), but it is a **new constraint on a character**, modelled on `UHoseTetherComponent` rather than reusing
  it (that component pulls a physics prop, its `TetheredActor`). Inside the length nothing happens; at the end you stop and bounce back a
  little (a yo-yo, 30% of your outward speed). A cosmetic cable is drawn from the D-ring to your back, sagging with the
  slack (it never collides, never wraps; wrapping round a thruster is a Could).
- **The reel** (inside, hold side): hold Use on the crank to reel in at 150 cm/s PLACEHOLDER: the tether's maximum
  length shrinks, pulling the spacewalker in (off their rail if they aren't braced). Flip the **LOCK** lever: the
  maximum length is held at the current length, so a shaken-off spacewalker only floats as far as the line already
  out. Unlocked, the line pays out freely as they move. **[Claude, 17 Dec 2026]**
- **Self-reel:** the spacewalker can hold Reload (R) to reel themselves in at 60 cm/s PLACEHOLDER, so solo works. A
  friend on the crank is 2.5x faster.
- **Reach [Claude, 17 Dec 2026]:** one tether reaches every job on the current ship. editor-operator places the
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
| Crouch (hold) | Crouch | Brace on the rail |
| Use | Use | Use the tool in hand on the job point |
| Reload (hold) | - | Self-reel the tether |
| Mouse | Look | Look; while prying, pull back |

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
- **Flight console:** CREW OUTSIDE lamp (Signal Blue diamond; see `Docs/Art/HazardsEVA_Brief.md`).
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
   the rail; Crouch braces; AUTO never shakes anyone off; a CREW OUTSIDE lamp tells the pilot.
7. The CYCLE button won't open the hatch on an unclipped suited player, and unclipping outside is a 1.5 s deliberate
   hold. Hazards never cut a tether in F6.
8. A Holed zone can't be riveted (patch inside first). Dents can be banged out from outside (accepted 16 Dec 2026).
   The nose uses the same hull plate. The scorched nozzle stays cosmetic.
9. Outside tools hang from lanyards; hull plates don't (the rack has spares).
10. At Arrival, clipped spacewalkers are reeled in automatically and set down in the airlock, no fee.
11. Adrift suited crew get a 60 s beacon before the tug; F6c builds the shared outside-state minimum that stage 11
    extends. Unclipping outside always counts as adrift (spacewalk report), so it can't be farmed.
12. The free CYCLE refuses with an unsuited person in the room; the stage 9 lever refuses during an EVA; the airlock
    sits on the port side of the hold, replacing stage 9's location.

## Open questions for Jake

None blocking. One to react to when you play it: should the pilot also see the spacewalker on a small "hull camera"
monitor (easier, less shouting), or only through the windshield and portholes (more shouting)? Spec says no monitor
for now: the shouting is the game.
