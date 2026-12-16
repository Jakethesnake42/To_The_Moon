# Roadmap

Milestones and what's next. The main session keeps this current with Jake.

1. Vision and art direction: `Docs/Vision.md`, `Docs/ArtStyle.md` (game-designer, art-director) — draft, Jake reviewing
2. Project setup: UE 5.8 C++ project, unreal-mcp plugin, git — done: UE 5.8 C++ First Person project ToTheMoon, Unreal MCP server (Auto Start on, port 8000) with the editor toolsets, connection verified
3. First playable (cargo run): load and strap down crates, launch, survive two events, dock at the orbital station (Gibby's Orbital Depot), unload under the dock clock, refuel with the hose, get paid — built (stages 1-6, see `Docs/Mechanics.md`)
4. Passenger runs: boarding, moods, one destination attraction with a shore-leave round-up — in progress: stage 7
   (boarding) built, stage 12 (moods) being built. **Paused after the moods PR** for milestone 4F, then resumes with
   stages 13, 11, 8, 9 (see `Docs/PassengerRuns_Plan.md`).
4F. **Fly it, break it, fix it:** a pilotable ship (yoke, throttle, AUTO, manual docking), visible damage zones on
   the inside walls and the outer hull, a Hull Status Board, asteroid hazards, inside repairs and EVA outside
   repairs. Stages F1-F7 in `Docs/ShipFlightDamage_Plan.md` — next after the moods PR (Jake, 16 Dec 2026)
5. Mixed runs and the reward loop (cosmetics, ship upgrades) — not started. Asteroid avoidance (old stage 15) and
   EVA (old stage 16) moved into milestone 4F.

Mission phases for milestones 3-5 (boarding, checks, stowaways, services, unload, refuel hose, side gigs) are staged in `Docs/MissionFlow_Plan.md` (Build stages).

## Decisions (Jake, 15 Dec 2026)
- **First playable destination is an orbital station with a dock** ("Gibby's Orbital Depot"), not the low-orbit fly-by.
  It has a cargo dock for the timed unload and a fuel hose for refuelling, so milestone 3 covers every cargo-run phase.
  The low-orbit fly-by stays in the destination ladder as a later tutorial joyride.
- **The ship stays still in the world; the sky moves.** The shuttle interior never moves as a physics body. Launch,
  turbulence, thrust and gravity flicker are faked by moving the skybox and planets and by applying forces, shakes
  and gravity changes to the loose physics objects and players inside. This keeps co-op physics stable (no moving
  platform to replicate). physics-netcode owns the details.

## Decisions (Jake, 16 Dec 2026, after the reference video)
- **The ship is pilotable.** The pilot flies a server-owned "nav state"; the exterior (sky, planets, station,
  hazards) moves around the still ship from it, and the felt motion goes through `ShipMotionBridge`. The 15 Dec
  rule (the interior never moves as a physics body) still holds. AUTO flies today's automatic cruise and docking,
  so the first cargo run keeps working.
- **The ship takes visible damage, repaired inside and outside (EVA).** EVA moves from Could to Must.
- **Build order:** milestone 4F (flying and damage) comes right after the passenger moods PR, before the rest of
  milestone 4.
- Design choices made with it (change any): damage never fails a mission (the tug tows you in for a fee); the ship
  starts each mission repaired; banking tilts cabin gravity a little, full rolls are scripted events only; no
  ship-to-ship combat. Details in `Docs/ShipFlightDamage_Plan.md`.
