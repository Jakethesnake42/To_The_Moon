# Roadmap

Milestones and what's next. The main session keeps this current with Jake.

1. Vision and art direction: `Docs/Vision.md`, `Docs/ArtStyle.md` (game-designer, art-director) — draft, Jake reviewing
2. Project setup: UE 5.8 C++ project, unreal-mcp plugin, git — done: UE 5.8 C++ First Person project ToTheMoon, Unreal MCP server (Auto Start on, port 8000) with the editor toolsets, connection verified
3. First playable (cargo run): load and strap down crates, launch, survive two events, dock at the orbital station (Gibby's Orbital Depot), unload under the dock clock, refuel with the hose, get paid — not started
4. Passenger runs: boarding, moods, one destination attraction with a shore-leave round-up — not started
5. Mixed runs and the reward loop (cosmetics, ship upgrades) — not started

Mission phases for milestones 3-5 (boarding, checks, stowaways, services, unload, refuel hose, side gigs) are staged in `Docs/MissionFlow_Plan.md` (Build stages).

## Decisions (Jake, 15 Dec 2026)
- **First playable destination is an orbital station with a dock** ("Gibby's Orbital Depot"), not the low-orbit fly-by.
  It has a cargo dock for the timed unload and a fuel hose for refuelling, so milestone 3 covers every cargo-run phase.
  The low-orbit fly-by stays in the destination ladder as a later tutorial joyride.
- **The ship stays still in the world; the sky moves.** The shuttle interior never moves as a physics body. Launch,
  turbulence, thrust and gravity flicker are faked by moving the skybox and planets and by applying forces, shakes
  and gravity changes to the loose physics objects and players inside. This keeps co-op physics stable (no moving
  platform to replicate). physics-netcode owns the details.
