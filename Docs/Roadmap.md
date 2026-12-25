# Roadmap

Milestones and what's next. The main session keeps this current with Jake.

1. Vision and art direction: `Docs/Vision.md`, `Docs/ArtStyle.md` (game-designer, art-director) — draft, Jake reviewing
2. Project setup: UE 5.8 C++ project, unreal-mcp plugin, git — done: UE 5.8 C++ First Person project ToTheMoon, Unreal MCP server (Auto Start on, port 8000) with the editor toolsets, connection verified
3. First playable (cargo run): load and strap down crates, launch, survive two events, dock at the orbital station (Gibby's Orbital Depot), unload under the dock clock, refuel with the hose, get paid — built (stages 1-6, see `Docs/Mechanics.md`)
4. Passenger runs: boarding, moods, one destination attraction with a shore-leave round-up — **built (19 Dec 2026)**: stage 9 (the walk-up ticket and Express Disembarkation) merged as PR 48, the last of the four; playtest checklists in `Docs/PassengerExtras_Plan.md`. History: stage 7
   (boarding) and stage 12 (moods) built (PRs 14 and 16). **Resumed 18 Dec 2026** after milestone 4F, with
   stages 13, 11, 8, 9 (see `Docs/PassengerRuns_Plan.md`). Build specs for those four on the new ship (shore leave,
   the rear door blowout, the ticket check and stowaway, Express Disembarkation through the hold): `Docs/PassengerExtras_Plan.md`
   (18 Dec 2026).
4F. **Fly it, break it, fix it:** a pilotable ship (yoke, throttle, AUTO, manual docking), visible damage zones on
   the inside walls and the outer hull, a Hull Status Board, asteroid hazards, inside repairs and EVA outside
   repairs. Stages F1-F7 in `Docs/ShipFlightDamage_Plan.md` — **built**: F1-F6 PRs 17-37, F7 docking PR 38 and F7a damage changes flying PR 39 merged 18 Dec 2026. Playtest leftovers are listed in the plan (F7a.10a and the F7 checklist). Build spec for
   F6 (airlock and EVA, three PRs): `Docs/EVA_Plan.md` (17 Dec 2026)
   - **Ship layout pass (before F6a ships; Jake, 17 Dec 2026):** one rear door that is both the cargo door and the
     airlock's outer hatch (the hold is the airlock), a symmetrical hull with two engines under the wings at the back,
     bigger see-through windows, a cockpit room with a copilot seat, a pointed nose with a slanted windshield. The F6a
     PR is held until the new layout is in both test levels and retested; F6b and F6c follow on the new ship. Spec and
     work order: `Docs/ShipLayout_Plan.md` (stages L1-L4).
   - **F7 docking (Jake, 18 Dec 2026):** the ship backs into the station from a docking station (a rear camera monitor)
     on the cabin wall by the airlock; the pilot flies the approach. Nobody at the station: AUTO tries for free but can
     bump, go around, or be waved off three times and fail the mission (Jake, 18 Dec 2026: no fee). Spec:
     `Docs/ShipFlightDamage_Plan.md`, "F7 spec: docking from the docking station".
   - **Bigger cabin and cockpit jump seats (Jake, 18 Dec 2026): next for the build thread, right after passenger
     stage 11.** The cabin grows one 2 m bay forward (the ship is about 28 m; the hold and the rear door stay put),
     with six seats at a 150 cm pitch and an 86 cm aisle, a windowless service bay with the repair kit (port) and the
     Gibby Fizz and toilet (starboard), so nothing stands in front of the docking station. Reel 1's dial turns to face
     the cabin, and two fold-down crew jump seats go on the cockpit side of the door. Spec, knock-on table and stages
     C1-C5: `Docs/ShipLayout_Plan.md` section 19.
   - **F7a damage changes flying (spec 18 Dec 2026):** a broken pod pulls the ship and leans the cabin, a holed engine
     bay caps the speed and coughs, junk blinds the pilot's side of the glass (a fifth hull camera, 5 NOSE). Stages
     F7a-1 to F7a-3 in `Docs/ShipFlightDamage_Plan.md`, "F7a spec: damage changes flying".
4E. **Earth launch and the glass dome terminal (Jake, 18 Dec 2026)** — **Done: Earth launch E1-E6 (PR 55, PR 57, 20 Dec
   2026) and the dome terminal T1-T4 (PR 59, 22 Dec 2026, with Jake's playtest fixes: gentler fuel burn off the Cruise
   leg, the depot tug tows a dry ship in for 400).** PR 57 also carried Jake's cockpit fixes (a bigger Hull-O-Vision with a clear
   picture, the glare shield trimmed flush). **Moved up (Jake,
   20 Dec 2026): it starts right after mixed runs stage 14d (oversize luggage) merges, ahead of vitals and death and the
   rest of milestone 5.** The cabin refit it waited on is merged (PR 46).
   Every mission starts at Gibby Field, a simple low-poly Earth airfield on a sunny day with trees in the distance: cargo
   and passengers board at Gate 3, the pilot taxis along a blue line to the runway, waits for clearance, takes off and
   climbs; a cloud white-out hides the switch to space (no loading screen, one persistent level), the sky fades to Deep
   Space and the flight carries on as today. The airfield moves around the still ship (the 15 Dec rule holds). Stages
   E1-E6 in `Docs/EarthLaunch_Plan.md` (E1 ground layer and gray box, E2 field art, E3 taxi, E4 takeoff and climb, E5 the
   sky transition, E6 review). At a space station the ship backs into the berth as built and a glass gangway leads into
   the main terminal, a retro-future geodesic glass dome: stages T1-T4 in `Docs/DomeTerminal_Plan.md` (T1 can run beside
   E1). Art brief and concept renders: `Docs/Art/EarthLaunch_DomeTerminal_Brief.md`, `Docs/Art/*_Concept.png`. Replaces
   MotionIllusion V4 (climb-out); E5 builds V1's Origin Earth layer if it isn't in yet.
4J. **EVA suit thrusters, the Gibby Jets (Jake, 20 Dec 2026)** — spec written (`Docs/EVA_Plan.md`, F6e): omnidirectional
   thrust for floating spacewalkers (Left Shift up, Left Ctrl down, Space toggles a station hold for repair work), a
   40 s tank refilled free at the suit locker or a hold valve. Stages F6e-1 to F6e-3. **Done (24 Dec 2026): F6e-1 PR 60, F6e-2 PR 61, F6e-3 look and sound in its PR; needs a playtest.** Next: milestone 5 resumes with stage 17 (vitals and death); 4N still waits on Jake's review [Claude].
4N. **Freer flying: navigation that matters (Jake, 20 Dec 2026)** — spec written, waiting for Jake's review; **not to
   be started until he approves the plan.** Queued right after 4E (the Earth launch and the dome terminal) [Claude,
   20 Dec 2026; Jake to confirm it goes before milestone 5 resumes, open question 1]. Jake kept the flight model (the
   ship still never moves; he dropped his rotating-sphere idea) and asked for all five freer-flying ideas: a bending
   course on a nav chart with currents that drift you off it and correction burns that cost fuel; hazards you route
   round (off-centre asteroid fields, debris drifts, solar flares you dodge by showing the sun the belly); detours that
   pay off a risk (a shortcut through the Static Patch, salvage brought aboard by a spacewalker, a distress call); fuel
   as the limit (the refuel bill reads the real arrival level, a reserve valve aft, the recovery tug for a dry tank);
   and a free approach to the station that you can overshoot. The copilot becomes the navigator with a chart
   instrument, the Plot-O-Matic. Off by default per contract until N7 passes. Stages N0-N7 in `Docs/FreeFlight_Plan.md`
   (N0 numbers and sims, N1 the chart and bending course, N2 fuel, N3 drift and the chart instrument, N4 hazards, N5
   detours, N6 the free approach, N7 review).
5. Mixed runs and the reward loop (cosmetics, ship upgrades) — **in progress (19 Dec 2026)**. Order [Claude, 19 Dec 2026]: R1 (company save and bank) first, because it is code only and every later reward stage reads it; then mixed runs 14a-14c (14a merged as PR 50; 14b the Turnaround is in its PR); then R2-R5. **Paused after 14d (Jake, 20 Dec 2026): 4E (Earth launch and the dome terminal) goes next, then milestone 5 resumes with stage 17 (vitals and death).** The UI pass stays queued behind milestone 5. Build specs written 17 Dec 2026: mixed runs
   (stage 14) in `Docs/MixedRuns_Plan.md`; side gigs, pranks, the Gibby Hotline and the reveal (stages 17-20) in
   `Docs/SideGigs_Plan.md`. **Redesigned 19 Dec 2026 (Jake):** stage 17 is now vitals, death and spectating
   (`Docs/Vitals_Plan.md`), 18 rough-housing (knock-outs, unhooking tethers), 19 the dossier framework and the
   smuggled Critter, 20 the Bomb, the Gun, the Saboteur and the Foil, 21 the reveal (`Docs/SideGigs_Plan.md`); the
   hotline is dropped. Jake approved the redesign as written (PR 51, 19 Dec 2026); the build follows it, starting with stage 17 (vitals and death). The reward loop (bank, the Hangar and Gibby's Wish Book catalogue, ship upgrades, cosmetics, stages R1-R5) is specced in
   `Docs/RewardLoop_Plan.md` (18 Dec 2026), numbers in `Data/Milestone5_Rewards.csv` and `Data/Catalogue.csv`. Asteroid avoidance (old stage 15) and
   EVA (old stage 16) moved into milestone 4F. **First ship upgrade planned: the roof pillbox asteroid blaster** (Jake,
   17 Dec 2026; a glass dome on the roof, E to snap in, shoot rocks in the field), stages P1-P3 in
   `Docs/Pillbox_Plan.md` (full spec and art, 18 Dec 2026; the short version is `Docs/ShipLayout_Plan.md` section 11).
   Its roof mount is built (capped) in the 4F layout pass. In the shop: 7,500 credits, unlocked after 3 runs through an
   asteroid field (`Docs/RewardLoop_Plan.md` section 6).
   **Order from 25 Dec 2026 [Claude]: R3 (built), then the switch-on stage, then the pillbox P1-P3, then R4 and R5.**
   - **5S. Switch-on (`Docs/SwitchOn_Plan.md`, spec 25 Dec 2026):** an audit found built features a normal Play never
     reaches. S1 turns asteroid fields on in real runs (none on a company's maiden run, a light field for the next
     two field runs, off in `-unattended` tests), clears the field at the Cruise limit, turns popped tie-downs on in
     `Lvl_PassengerRun`, and starts Play and packaged builds in `Lvl_PassengerRun` instead of the empty template
     level. S2 hooks the imported sounds nothing plays. S3 adds the Gibby Dispatch Console in the Hangar (the host
     picks FREIGHT, PASSENGERS or COMBO; FREIGHT first, the others unlock after runs 1 and 2) and makes
     `Lvl_PassengerRun` the one shipped level. S1 and S2 merge without S3.
   - **Pillbox P1-P3:** build spec in `Docs/RewardLoop_Plan.md`, "Pillbox build spec" (25 Dec 2026). It needs S1's
     fields in real runs.
6. **Feel and polish (low priority, Jake 18 Dec 2026)** — not started, slots in whenever an owner is free:
   - **Motion illusion out of the windows:** the ship never moves, so add things that pass close by: space dust streaks,
     Gopher Spacelines lane beacons on the lane walls, roadside billboards, the planet you left shrinking behind, the sun
     sweeping across the cabin when you turn, a Gibby bobblehead and air freshener that react to the felt push. All
     cosmetic, every machine, from the nav state; nothing new replicated. Stages V1-V4 in `Docs/MotionIllusion_Plan.md`
     (V1, dust plus the shrinking Earth, is the smallest test). After the 4F layout pass makes the portholes real glass.
   - **Crew animations:** sitting (pilot hands on the yoke with IK, copilot, any seat, look and jolt lean), spacewalk
     floating (rail climb, brace, float, puffs, flail and tumble, reel) and floating when the cabin loses gravity (needs
     a cabin float movement mode, minimum spec in its section 7). Stages A1-A5 in `Docs/CrewAnimation_Plan.md`; A1 (seats)
     first, A2-A3 after F6, A4 with the gravity flicker event, A5 with the alien crew mesh.

7. **UI pass: the manifest clipboard and a stylized HUD (Jake, 18 Dec 2026)** — planned, not started. Press M to lift
   a Gopher Spacelines clipboard whose typed manifest updates live (pencil ticks, DAMAGED stamps, struck names); every
   other on-screen line keeps its place but gets a 60s airline look under a **quiet-HUD budget** (Jake found the first
   mockup cluttered: normally only a small Next step chip and the use prompt, one shared message slot, strips only
   when they matter) (boarding-pass Next step that folds to a chip, Gibby TV caption,
   teletype notices, Dymo label strips, a walnut pilot placard). Fonts chosen (Righteous, Nunito, Courier Prime,
   Kalam; SIL OFL, `Art/UI/Fonts/`). Spec, mockups and stages U1-U4 in `Docs/UI_Plan.md`. **For the build thread to
   pick up after the current editor work** (passenger runs and the pilotable ship); U1 (fonts) is small and can go
   first whenever the editor is free.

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

## Decisions (Jake, 17 Dec 2026)
- **The pilot gets a hull camera monitor** that shows the spacewalker during an EVA (`Docs/EVA_Plan.md`, "Felt motion").
- **Every player has their own suit colour:** red, yellow, green, blue, purple, white, black or orange, picked per
  player and never shared in one crew (`Docs/EVA_Plan.md`, "The suit").

## Decisions (Jake, 18 Dec 2026, Earth launch)
- **Every mission starts on Earth** at a ground boarding station, and the pilot drives the ship onto a runway and launches.
  This answers Vision open question 2 (ground base, not starting in orbit).
- **No loading screen** between the ground and space: a smooth visual transition, then the flight to the destination.
- **A space station's main terminal is a retro-future glass dome.**
- Design choices made with it (Claude, change any): the airfield moves around the still ship like space does; one
  short taxi route; the pilot flies the climb in a forgiving band with AUTO as the fallback; a white-out (never black)
  hides the scale switch; the dome sits behind the berth as built, joined by a glass gangway, so docking, unloading and
  refuelling don't move; the dome is a reusable kit for every space station.
