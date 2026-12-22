# Dome Terminal Plan: the space station's main terminal is a retro-future glass dome (stages T1-T4)

**Status (18 Dec 2026): spec only, nothing built.** Owner: game-designer. Moved up by Jake (20 Dec 2026): next for the
build thread right after mixed runs stage 14d merges, alongside the Earth launch (`Docs/EarthLaunch_Plan.md`); see `Docs/Roadmap.md`, milestone 4E.

Decisions are marked **[Jake, 18 Dec 2026]**. Every other call was made by Claude while Jake was away and is marked
**[Claude, 18 Dec 2026]**; change any. The look is art-director's (`Docs/Art/EarthLaunch_DomeTerminal_Brief.md`).

Read with: `Docs/ShipFlightDamage_Plan.md` ("F7 spec: docking from the docking station", the berth),
`Docs/Art/Docking_Brief.md` (the berth, the standoff target, the depot saucer), `Docs/PassengerExtras_Plan.md` section 3
and `Docs/Art/Brief_Stage13_Lounge.md` (the Starview Lounge and the shore leave post, built), `Docs/ArrivalUnload_Plan.md`
(the berth deck, unload, the Depot exterior state).

Concept art (rendered low-poly sketches, not final art):
- `Docs/Art/DomeTerminal_Exterior_Concept.png`: the ship backed into the collar, the glass gangway, the dome.
- `Docs/Art/DomeTerminal_Interior_Concept.png`: under the dome, the concourse and its info pylon.

## What Jake asked for [Jake, 18 Dec 2026]

"When we arrive at a space station as one of our destinations I want the main terminal where we dock and disembark to be
like a retro-future glass dome."

## Goal and player fantasy

The station is the first thing that makes the trip feel worth it: you back the ship in, the door drops, and through a glass
gangway you see a huge glass dome with the planet hanging over it, chrome ribs, egg chairs and a flip-board pylon
clacking out arrivals. It is the 1964 World's Fair idea of a space airport, run by an airline that bought it second hand.

Gameplay stays where it is today (unload on the berth deck, refuel at the pump, shore leave in the lounge). The dome is
the place it all happens in, and one more place for wandering passengers to wander to.

## Where it sits: keep the berth as built, put the dome behind it [Claude, 18 Dec 2026]

The berth, the docking collar, the deck, the DELIVERIES pad, the desk, the clock, the pump and the Starview Lounge are
built and tested (`Docs/Mechanics.md`). The dome must not move any of them. So:

```
   SHIP (backs in, tail first)
        ||
   [ collar ]  <- F7 collar ring and gantry, the standoff target (unchanged)
   +--------------------------+
   |  berth deck 8 x 10 m     |  <- DELIVERIES pad, desk, clock, pump: unchanged
   |  under a GLASS GANGWAY   |     a barrel-vault glass roof on chrome hoops over the deck
   |  (barrel vault)          |=====> archway in the port rail to the Starview Lounge (unchanged)
   +-----------+  +-----------+
               |  |  <- the far rail opens into an arch: GATE 1 (orange parabolic arch)
        .-------------.
      /   THE DOME      \     30 m across, 12.75 m tall, glass over chrome ribs
     |  info pylon,      |    the concourse ring, egg chairs, three arches out:
     |  egg chairs,      |    CONCOURSE B (attractions), CARGO & CUSTOMS, STARVIEW LOUNGE ->
      \  flip boards    /
        '-------------'
```

- **The gangway:** a glass barrel vault over the existing berth deck, from just behind the collar's gantry to the far
  rail: chrome hoops every 3 m, Panel Slate pane frames, glass panes (`M_Windshield_Glass`). The deck, the rails and
  everything on them stay exactly where they are. The port rail's lounge archway stays.
- **The dome:** centred about 15 m beyond the far rail (in the test levels' frame, about world (0, 2,110, 35); the far
  rail is at Y 600-610). The far rail's middle 4 m becomes an orange parabolic arch, GATE 1, into the dome.
  **As built (T1, 20 Dec 2026) [Claude]:** the dome sits at world **(0, 3,200, 35)**, r 15 m, 12.75 m high, reached by a
  straight 4 m glass tube (Y 605-1,714) from GATE 1. At 2,110 it overlapped the lounge's service corridor, and sliding
  starboard ran into the Googie saucer, so it slid straight back instead. The far rail is split for GATE 1, the berth
  sign is raised 190 cm, and the depot starfield is recentred at r 250 m. **One spire:** the station reads as one
  building, the dome's spire; the saucer's own spire and sign must not show beside it (T2 placement).
- **editor-operator checks before placing:** the dome's footprint against the Starview Lounge's (if they clash, slide the
  dome starboard; the gangway then gets a short bend), the NavMesh link from the deck through GATE 1, and the DOCK camera
  (below).

### The DOCK camera rule

`Docs/Art/Docking_Brief.md`: the standoff target is black on white so it survives the amber posterize, and **the station
never sits behind it.** The dome is now right behind it on the camera's axis. Fix: a **Panel Slate backboard** (a 2.4 m
disc on the gantry, 1 m behind the target) so the target always has a dark field, whatever the dome shows. art-director
checks it on the DOCK camera (pass: the target's rings read at the 35 m turnaround and at 3 m). **[Claude, 18 Dec 2026]**

## Under the dome

Must unless marked. Sizes are targets for art-director and pipeline-artist.

- **The dome:** a low-poly geodesic hemisphere (a 2-frequency icosphere cut at the floor, about 80 panes), squashed to
  0.85 of its radius so it reads as a 60s dome, not a ball. Chrome Trim ribs on every edge, glass panes. A slate cupola at
  the top with an orange spire and a Starlight starburst (the station's beacon, seen on the approach).
- **The view:** Earth, big and dramatic, hanging over the glass on one side (the "Orbit station: clean and calm, Earth
  below" mood), stars all round. This needs a sky at the depot: today the Space layers are hidden at the depot. **Add a
  Depot backdrop** (tag `ShipExterior_Depot`): the starfield copy and the Origin Earth placed for the dome view. Same
  meshes as Space, placed once. **[Claude, 18 Dec 2026]**
- **The floor:** Hull Cream terrazzo, a Cabin Teal ring with Shuttle Orange boomerangs (the cabin carpet's motif), Station
  Panel at the rim.
- **The info pylon (centre):** a walnut base, a chrome column, a four-faced **flip board** at head height plus a bit
  (mechanical Ink cards, Starlight figures, never lit) and an **atom sculpture** on top (Shuttle Orange nucleus, chrome
  orbits). PA horns under the board. The board reads arrivals and departures; on a mission it shows the crew's own flight:
  `GOPHER 7  FROM GIBBY FIELD  ARRIVED`, then the shore leave countdown in Shore Leave (it repeats the post's clock).
- **Egg chairs** on chrome stems in a ring facing the view, orange and teal alternating. Passengers sit in them on shore
  leave (attraction points, Should).
- **Three arches out** (orange parabolic arches, slate infill):
  - **CONCOURSE B: ATTRACTIONS.** Closed with a roll-down shutter for now ("OPENING SOON!"); later the way to each
    station's attraction.
  - **CARGO & CUSTOMS.** A shutter and a stamped sign; set dressing.
  - **GIBBY'S STARVIEW LOUNGE.** A signpost pointing back to the existing lounge (it's off the gangway).
- **Sputnik pendant lamps** hung from the ribs: warm practical light inside, the only lights in the dome besides the
  station sun.
- **The gag: PANE 14 ON BACKORDER.** One triangle of the dome is plywood, painted with stars and a cheerfully wrong
  planet (Sunset Haze), a strip of tape, and a plaque. It's the lounge's painted backdrop joke given a real dome to sit in.
  (One gag. The lounge already has seven.)
- **No plants** (the station rule from the lounge brief stands: in space the only greens are reserved).

## What it changes in play

| System | Change | Owner |
| --- | --- | --- |
| Docking (F7) | Nothing in the code. The backboard behind the standoff target. | editor-operator, art-director |
| Cargo Unload | Nothing: the deck, the pad, the desk and the clock stay. The deck is now under glass. | none |
| Refuel | Nothing: the pump stays on the deck. | none |
| Shore leave (stage 13) | Should: attraction points in the dome (egg chairs, the pylon's board, the painted pane), so some passengers walk all the way to the dome and the round-up gets longer. The recall horn plays from speakers in the dome too (`ShoreLeaveHornSpeaker` tags). Must: the NavMesh reaches the dome, so a passenger led or wandering there can walk back. | gameplay-coder, editor-operator, economy-designer (does a longer round-up need a longer timer?) |
| Express Disembarkation, the blowout, lost overboard | Nothing: they happen in Space, not at the depot. | none |
| The approach (Arrival) | The far destination model (`ShipExterior_Destination`) gets the dome: the glass dome with its spire on top of the Googie saucer, the gangway on the berth side. The spire's starburst is the thing the pilot aims at from far out. | pipeline-artist, editor-operator |
| Mood | Could: +2 for a passenger who sits in an egg chair under the dome (once). | economy-designer |

## Every station gets one [Claude, 18 Dec 2026]

The dome is the **Gopher Spacelines station terminal kit**: the same dome, gangway, pylon, chairs and arches at every
space station destination, re-dressed with that destination's palette (`Docs/ArtStyle.md`, Destination palettes) and
its own view through the glass. Planet-surface destinations (the Moon, Mars, the Teacup) get their own landing pads and
are not domes unless Jake says so.

## Server and client

All set dressing: placed in the level, tagged `ShipExterior_Depot` (shown only while docked, with collision), no new
replicated state. The flip board reads the replicated mission phase and the shore leave clock on every machine (like the
post). The attraction points in the dome are server-owned like the lounge's.

## Performance

One translucent mesh for all the panes (two materials: glass and the painted pane), ribs as one opaque mesh, lamps as
instances. Budget: under 1 ms GPU at 4 players docked. Translucency sorting: the gangway glass and the dome glass are
separate meshes with a fixed sort priority (dome behind gangway) so they never flicker.

## Test plan (editor-operator, 2-player PIE)

1. Back in with the docking station: the DOCK camera target reads against the backboard at 35 m and 3 m.
2. Unload, sign, refuel: nothing moved; the clock and pad still work under the glass.
3. Walk from the rear door down the gangway into the dome and round the pylon; the client sees the same flip board.
4. Shore leave: at least one passenger picks a dome attraction (Should stage), the horn is heard in the dome, everyone
   gets back aboard.
5. From the approach: the dome and spire read from the cockpit at 2 km and at the gate hoop.
6. Screenshots for art-director: the gangway from the rear door, the dome from GATE 1, the pylon, PANE 14, the approach.

## Build stages

- **T1. Gray box.** The gangway vault, GATE 1, the dome shell, the pylon and the floor as gray boxes in both test levels;
  the Depot backdrop (stars and Earth); the DOCK camera backboard; the NavMesh into the dome. [editor-operator]
- **T2. The art kit.** Dome glass and ribs, the cupola and spire, the gangway hoops and panes, the floor, the info pylon
  with the flip board and the atom, egg chairs, the three arches and shutters, sputnik lamps, PANE 14, and the far
  destination model with the dome. [art-director brief: `Docs/Art/EarthLaunch_DomeTerminal_Brief.md`; pipeline-artist;
  editor-operator places]
- **T3. Hooks.** The flip board's text from the mission state; the horn speakers in the dome; (Should) the dome's
  attraction points for shore leave. [gameplay-coder; economy-designer for any timer change]

  **T3 code, as built (gameplay-coder, 20 Dec 2026).** Two placeable actors in `Source/ToTheMoon/Station/`. Every machine runs them; they are cosmetic and not replicated.
  - **`AFlipBoard`**, the pylon's split-flap board. Its text is rebuilt 4 times a second from replicated state only: the mission director's phase and run type, the arrival's destination name, and the shore leave clock.
    - On a mission: `FlightCode  FROM OriginName` / `GateName  CARGO|PASSENGERS|MIXED` / a status line.
    - Status: ON TIME, EN ROUTE, ARRIVING, ARRIVED, REFUELLING, DEPARTED. During shore leave it reads `SHORE LEAVE m:ss`, then `RECALL  BOARD NOW`, then `ALL ABOARD`.
    - No mission: `WELCOME TO` / the destination / `NO ARRIVALS DUE`.
    - The first read snaps, so a late joiner sees the right board at once. Each later change flips every character through the flap alphabet, one flap per 0.045 s, with an `SFX_FlipClack` rattle.
    - Faces go on `SM_Dome_InfoPylon`'s `Board_N/E/S/W` sockets. Until the pylon is imported, it shows text on a ring of 4 faces.
  - **`ADomeHornSpeaker`.** It plays shore leave's recall horn and the station PA chime (Welcome, All aboard, Freight signed) at the speaker. The sound is at full volume within 12 m and fades to silence 15 m further out, so it is heard in and near the dome only.
    - It takes its baseline from the replicated counters at BeginPlay, so nothing old replays for a late joiner.
    - It is not tagged `ShoreLeaveHornSpeaker`: it plays the horn itself with this falloff. The subtitles stay on the ship PA, as before.
  - **[Claude, 20 Dec 2026] Shore leave attraction points in the dome: no code.** Place the existing `APassengerAttractionPoint`:
    - `Bench`, capacity 1, at each egg chair;
    - `Telescope`, capacity 2, facing the pylon's board and PANE 14.

    The existing weights apply (telescope 35, bench 20). The HUD will call them "bench" and "telescope" until a dome type is worth adding. No timer change.
  - **Review 7 fixes (gameplay-coder, 22 Dec 2026).**
    - The board holds `ARRIVED` for `ArrivedHoldSeconds` (6 s, per board) after the docking latch, from the replicated latch time. Shore leave goes active at the latch, so before this the board went from ARRIVING straight to SHORE LEAVE. The ARRIVING to ARRIVED flip takes about 2 s of the 6.
    - Passengers reach the chair points. The point sits inside the chair collision's NavMesh carve, so the walk ended about 80 cm short and counted as arrived (within 160 cm). Now a walk that ends 50 to 160 cm short finishes in a straight step, if a capsule sweep to the spot is clear. If it is blocked (by the prop or a crowd), they stay where they are, as before. This applies to every attraction point. Server only.
      - Follow-up (22 Dec 2026): a one-seat `Bench` point (capacity 1, the egg chairs) has no random spread: the spot is the point itself. It counts as reached within 15 cm, not 50, so the straight step brings them onto it. Telescopes and the lounge's two-seat benches are unchanged.
    - During the fuel tow, the docking station's prompt reads "The tug has her. Hands off", and Use is refused with a [Ship] line. The TUG HAS CONTROL lamp (and the station's state) now also hold through the turnaround; it used to drop to STAND BY there.
    - One chime in the dome. Shore leave's PA lines skip the ship PA's 2D chime on a machine whose audio listener is within a shown `ADomeHornSpeaker`'s inner radius plus half its falloff (12 + 7.5 m) and not aboard the ship. The dome speaker's own chime plays there instead. Aboard the ship, and for every other PA line, nothing changes. Local, cosmetic.
- **T4. Review.** 2-player test, art review against the brief, the Mechanics entry. [reviewer-qa, art-director]

T1 can run in parallel with the Earth launch's E1 (different levels' areas, different code); T2 after the art-director's
review of the gray box.

## Open questions for Jake (defaults chosen; change any)

1. **Is the dome the whole station or its top deck?** Default: the dome sits on top of the existing Googie saucer, so
   from the approach the station is a saucer with a big glass dome and a spire.
2. **Does the berth sit inside the dome?** Default: no. The ship backs into the collar as built and a glass gangway leads
   into the dome; nothing about docking, unloading or refuelling moves. (Docking inside the dome would mean redoing F7.)
3. **Every space station uses it?** Default: yes, as a reusable kit; ground destinations don't.
