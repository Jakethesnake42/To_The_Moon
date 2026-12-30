# Pillbox Plan: the roof Rock-Buster turret (ship upgrade, milestone 5, stages P1-P3)

**Owner:** game-designer (this spec), economy-designer (section 9 numbers), physics-netcode (section 7), gameplay-coder
(sections 3-6, 8), art-director / pipeline-artist (section 10, `Docs/Art/Pillbox_Brief.md`).
**Status:** spec and art written 18 Dec 2026 (Claude, while Jake was away). Not built. Expands
`Docs/ShipLayout_Plan.md` section 11 (the stage-level spec), which stays the short version and now points here.
**Depends on:** the 4F ship layout (the capped roof mount `SM_ShipExt_PillboxCap` at HF (1500, 0, 370) and the ceiling
hatch at HF (1500, 0, 342)), the F4 asteroid field (`UAsteroidFieldComponent`), the pilot seat rules (`APilotSeat`).
P3 also needs the milestone 5 shop, which has no spec yet.

> **Build spec (25 Dec 2026): `Docs/RewardLoop_Plan.md`, "Pillbox build spec", wins where it differs.** Changes: no
> `bHasPillbox` flag (ownership through `IsOwned(UPG_Pillbox)` from P1); P1 measures the rocks from the dome (M1-M7)
> before any gun number is trusted; the gun is armed only in space (the Earth launch put the ground roll inside Launch);
> the gunner's pawn stays in the cabin in a shrunk capsule; a SAVE cue and a threat repeater in the dome; the shot test
> follows the crossers' re-aims; the starter field in real runs comes from the switch-on stage S1 (`Docs/SwitchOn_Plan.md`), before P1.

All numbers are PLACEHOLDERS for playtest unless marked otherwise. Coordinates are HF (hull frame, Unreal cm: +X nose,
+Y starboard, +Z up), as `Docs/ShipLayout_Plan.md`.

## 1. The pitch

**"Leave the rocks to me!"** One crew member climbs a rope ladder into a glass bubble on the roof, swings a twin-barrel
1960s ray gun around and pops asteroids before they reach the ship. The pilot still has to dodge the big ones the gun
cannot break. It is the first "big toy" upgrade in the shop: loud, showy, a little silly, and it gives a third or fourth
player a seat that matters in every asteroid field.

**Satire hook:** Gopher Spacelines sells it as the "Rock-Buster Deluxe Defense Bubble". It is a surplus carnival ride
gun on a bubble from a diner's dessert display, reached by a rope ladder because the real ladder was an extra. Gibby's
sticker on the dome says **"AIM AWAY FROM FACE"**.

## 2. Design calls (Claude, 18 Dec 2026, while Jake was away; change any)

1. **Rope ladder, not a fixed ladder.** A fixed ladder from floor to ceiling would block the 100 cm aisle. A rope
   ladder drops from the hatch when you pull its cord and rolls back up when nobody is on the gun. No collision, so the
   aisle and the trolley still get past. It is also a joke about the company cutting corners.
2. **The gunner's legs dangle into the cabin.** The seat sits at the bottom of the hatch well, so the gunner's boots hang
   down into the cabin above head height (about Z 260). Passengers and crew see who is on the gun. Hold the boots in
   place like a seated pose; no collision below the ceiling.
3. **The whole bubble turns.** The dome, the seat and the two guns yaw together on a ring (like a carnival ride car);
   the barrels pitch on side trunnions outside the glass. From outside, anyone can see where the gunner is aiming.
4. **Heat, not ammo** (as section 11). Holding the trigger forever overheats; short bursts don't. There is no reload.
5. **Bolts are glowing rings** ("zap rings"), not lasers or bullets. Slow enough to see (600 m/s), big enough to forgive
   a near aim. They hit only rocks and junk: nothing on the ship, never the station, never a player.
6. **The gun only fires in flight** (Launch, Cruise, In-flight Events, Arrival before the dock clamps). Otherwise the
   trigger clicks and the SAFE lamp lights: no shooting the depot.
7. **No cash per rock.** The results card shows "Rocks busted: 7" (it counts toward the Cool-Jet Barrels unlock, keeps
   the late-arrival fee the only brake on loitering in a field). A busted rock is not a near miss for the "What a ride!" mood bonus.
8. **The dome is not a damage zone** in the first version. Roof hits still go to Antenna.
9. **One gunner at a time.** The seat is a pilot-seat sibling: one pawn, server decides.
10. **Mild aim help, not lock-on.** Each bolt's hit sphere is the rock's radius plus 1.5 m, so a ring that grazes the
    rock counts. No homing.

## 3. How it plays (controls)

| Where | Input | What happens |
| --- | --- | --- |
| Cabin, under the hatch (X 1,500) | **E** on the Hi-Vis pull cord | The rope ladder drops (0.4 s), the player snaps up into the gunner seat (0.6 s blend, the pilot seat's snap). If someone is already on the gun: "Rock-Buster occupied" and nothing else. |
| In the seat | **Mouse** | Look. The bubble turns to follow the camera at up to **120 deg/s** yaw; the barrels pitch at up to **90 deg/s**. Fast flicks lead the bubble a little: the gunsight shows where the barrels point now. |
| In the seat | **Left mouse (hold)** | Fire. The two barrels take turns, **5 bolts a second** in total. |
| In the seat | **Right mouse (hold)** | Lean into the gunsight: FOV 90 to 55 deg (Should). |
| In the seat | **F** | "Mark it!": tags the rock under the gunsight; its blip flashes on the cockpit radar for 4 s (Could; ties the gunner to the copilot). |
| In the seat | **Space** | Drop out: you land on the cabin floor under the hatch (pushed 60 cm along the aisle if someone stands there); the ladder rolls back up after 2 s. |

**Look limits:** yaw free all the way round; pitch **-5 to +85 deg**. **Safety collar:** within **+-20 deg of straight
aft** the barrels will not go below **+14 deg** (the fin top and the antenna mast). The camera may look there; the
barrels stop and the gunsight shows a slate "COLLAR" tab. No other part of the ship is in the gun's view above -5 deg
(the wings and pods are aft and low).

**Seated rules (the pilot seat's):** held in place, not thrown by kicks or rock hits; the camera still gets the jolts.
The server gets you out if you drop or disconnect. Arms hidden; the gunner's two hands on the grips are part of the seat
pose. Passengers ignore the gunner (Could: "Look, Harold, a man's legs").

## 4. What the gun does to rocks

The F4 field (`Docs/ShipFlightDamage_Plan.md` F4.2) has crossers (8, the ones that hit), drifters (80) and junk
(0-2). The gun can shoot all of them.

| Target | Hits to bust | What happens |
| --- | --- | --- |
| **Small** (r 1.5 m) | 1 | Shatters (`NS_RockShatter`, palette chunks), spent. |
| **Medium** (r 4 m) | 3 | Breaks into **2 small rocks** on new paths: the parent's velocity plus **10 m/s** each, opposite ways, at right angles to the bolt. They are real rocks: they can hit the ship ("you made it worse!"), show on the radar and make near misses. |
| **Large** (r 10 m) | cannot bust | Every **6** hits nudge its path by **3 m/s** away from the bolt (at most **2 nudges** a rock). Should; P2 can ship without it. |
| **Junk** (tray, tape, foil) | 1 | Pops in a puff of foil confetti before it reaches the windshield. |
| Decor rocks (never collide) | - | Bolts pass through them. |

- Non-final hits on a medium or large rock show a spark and a chip sound on every screen (cosmetic).
- **A split rock's pieces** are numbered `FragmentBase (256) + 2 x parent + k` (k 0 or 1) and seeded from the field seed
  and the parent, so every machine makes the same two pieces.
- Bolts: **600 m/s** in the ship's frame (they inherit the ship's velocity), **450 m range** (0.75 s), then fade.
- **Crew outside (EVA):** bolts pass through. Within 1 m of a suited player: a harmless ZAP, a bark ("Hey! Watch it,
  Rock-Buster!"). Could: a small shove that breaks an unbraced grip, as a prank within limits.

## 5. Heat

- Each bolt adds **7 %** heat (14 bolts, about 2.8 s of holding the trigger, overheats).
- After **0.5 s** without firing, heat falls **35 % a second**.
- At 100 %: **overheat**, the gun is locked for **4 s**; steam hisses out of the collar vent **into the cabin** (a short
  white puff under the hatch: everyone knows the gunner overdid it). After the lock, heat restarts at 40 %.
- Shown on the **heat dial** on the grip box (green 0-60, orange 60-85, red 85-100) and as a needle. No HUD bar: the
  dial is in the gunner's view under the gunsight. The gunsight ring dims while locked.

## 6. Co-op roles

- **Gunner:** sees close and fast; busts smalls and mediums; tells the pilot what's left.
- **Copilot / spotter:** sees far on the radar; calls "Big one, twelve o'clock, leave it to the pilot!" With "Mark it!"
  the gunner can point a rock out to the copilot the other way.
- **Pilot:** dodges the large rocks and the split pieces.

| Players | Typical setup in a field |
| --- | --- |
| 1 | AUTO flies (it never dodges), you man the gun. A real solo strategy: the gun clears the crossers AUTO would eat. |
| 2 | Pilot plus gunner. |
| 3 | Pilot, copilot on the radar, gunner. |
| 4 | Pilot, copilot, gunner, one on repairs or outside. |

**Targets (tuning, checked by economy-designer in P3):** AUTO plus a busy gunner takes about **half** of AUTO's damaging
hits (about 1.9 down to about 1.0 a field on the measured field); pilot, copilot and gunner together under **0.5**. A
field must never be free: the large crosser and split pieces are the floor.

## 7. Netcode (physics-netcode owns the shot test, busts, splits and their replication)

**Who runs what:**
- **Server:** who is seated, heat (authoritative), the shot test, busts, splits, nudges, the bust records, the
  "Rocks busted" count.
- **Gunner's client:** camera, aim, predicted heat, local bolt cosmetics and a predicted impact spark. It sends shots.
- **Every machine:** draws other players' bolts from the replicated aim and shot counter, draws busts and fragments from
  the bust records at the render time of the nav state it is drawing (as F4's hits).

**Replicated state:**
- `APillboxTurret` (placed with the ship, replicated, server-owned): `SeatState` (as `APilotSeat`),
  `AimYawPitch` (two `uint16`, sent at **20 Hz** while seated, interpolated on other machines), `ShotCounter` (`uint8`,
  wraps; each step = one bolt from the next barrel), `HeatQ` (`uint8`, 0-255) and `bOverheated`, `bSafe`.
- `UAsteroidFieldComponent::FAsteroidFieldNetState` gains `Busts` (up to **48** records of
  `{RockIndex uint16, ServerTime float, Kind (Shatter, Split, Nudge, Junk) uint8, DirQuantized uint8}`, about 8 bytes)
  and `RocksBusted` (`uint8`). Busted and split parents join the spent list; fragments are generated from the records.
  Late joiners rebuild the field from the wake, the aims, the hits and the busts.
- About 10 bytes x 5 a second for shots (unreliable server RPC), 4 bytes x 20 a second for the aim. Busts go in the
  replicated array (reliable by property replication) plus an unreliable multicast for the instant effect.

**A shot:**
1. The gunner's client fires at its own pace (5 a second, heat predicted) and sends
   `ServerFire(ShotSeq uint16, ShotTime float = the ServerTime of the nav render state it is drawing, AimDir
   FVector_NetQuantizeNormal)`. **Unreliable**: a lost shot is a miss.
2. The server rejects shots faster than 5 a second (+10 % slack), while overheated, unsafe or not seated, and clamps the
   aim to the look limits and the safety collar. It adds heat.
3. **Cheap rewind:** `ShotTime` is clamped to **[now - 0.25 s, now]**. The ship's nav state at that time comes from a new
   **1 s ring buffer of nav states** on `UShipNavComponent` (30 Hz, interpolated). The muzzle (the barrel's `Muzzle`
   socket in ship frame) and the aim go to nav space with that state.
4. The rocks' positions are already a pure function of time (`P0 + V x (t - WakeServerTime)`, plus aims, nudges and
   splits). The bolt and each live rock within 500 m move in straight lines, so the first contact is **one quadratic**
   (moving sphere of radius rock r + 1.5 m against a moving point) over the bolt's 0.75 s.
5. A contact at `ShotTime + t` adds a hit to the rock (server-only `TMap<RockIndex, uint8>`). On the last hit the server
   writes a bust record stamped `ShotTime + t` and multicasts the effect. Every machine shows it when its render clock
   reaches that time (usually at once, as F4's hits).
6. Splits: the two fragments start at the parent's position at the bust time (+-2 m), with the section 4 velocities,
   and join the server's 30 Hz hit test and near misses like any rock.
7. **Prediction:** the gunner's client runs the same test against its own render state and plays the spark at once. The
   shatter waits for the record (one round trip, about 100-200 ms; the spark covers it). A predicted hit that the server
   misses shows a spark and no shatter: fine.

**Fairness:** the rocks are the same on every machine and the rewind is short, so the gunner hits what they see at
200 ms ping. A pilot swerve during those 250 ms changes the ship's position in the buffer, not the rocks, so the shot
is still judged against where the gunner was.

**Bolts:** cosmetic only, drawn in the ship's frame (the ship never moves, F1), no collision. Other machines spawn a
bolt for each `ShotCounter` step along the interpolated aim.

**Tests (2-player PIE, listen server + 1 client, `Net PktLag=100`, then 200):**
- `NavRock small 0 0 6` then the client gunner shoots it at 300 m: shatters on both screens at the same moment; no
  damage; `Busts` has one Shatter.
- `NavRock medium 0 0 6`: three hits, two fragments on matching paths on both screens; one of them can still hit.
- Overheat on the client: both see the steam; the server refuses shots during the lock (log `[Pillbox] refused heat`).
- Late join after a split: the joiner sees the same fragments.
- AUTO soak with a scripted gunner (`PillboxBot on`, server-only debug that aims at the nearest threat with 0.4 s
  reaction and +-0.8 deg error) for the hit counts in section 6.
- Fire outside flight: SAFE, nothing sent.

**Debug (not in Shipping, server-run):** `Pillbox on|off` (the template flag), `PillboxBot on|off`, `PillboxHeat
<0-100>`, `PillboxStatus` (log the busts and heat), log category `LogPillbox`, lines start `[Pillbox]`.

## 8. Gameplay-coder's part

- **`APillboxTurret`** (new, `Source/ToTheMoon/Flight/`): the collar, the turning bubble (dome, seat, grips, guns) as
  components, the rope ladder states, the pull cord's `IUseInteractable`, the seat (an `APilotSeat` sibling like
  `ACopilotSeat`, eye at the dome's `GunnerEye` socket), the look limits and collar, heat, SAFE, the dial and needle,
  the gunsight dim, steam and sounds. Placed with "Snap Linked Actors" on the cap's spot; when the upgrade is off the
  cap and the closed hatch show instead.
- **Flag:** `UMissionTemplate::bHasPillbox` (P1-P2, before the shop), later the company's owned upgrades (P3).
- **Results card line:** "Rocks busted: N" (from `RocksBusted`).
- **Barks and PA:** first bust of a run, "Nice shooting, Rock-Buster!" (PA from the pilot's seat); overheat, "She's
  steaming!"; a split piece that then hits the ship, the gunner gets "You made it worse!" from a crewmate bark (Could).
- **Hull Status Board:** once owned, the board drawing shows a small circle on the roof (art: the board brief's note).

## 9. Shop, price and unlock (owned by `Docs/RewardLoop_Plan.md` section 6 and `Data/Catalogue.csv`)

The reward loop spec (merged the same day) sets these; this plan follows it:
- **Price 7,500**, unlocked after **3 runs through an asteroid field** (`UPG_Pillbox`). A clean pair owns it around run 6.
- **A toy, not an investment, on the starter field:** at the design target (a busy gunner halves the hits,
  `Pillbox.TargetHitShareBusyGunner` 0.5 in `Data/Milestone5_Rewards.csv`) it saves about 15-35 a run. Denser later
  fields are where it saves real money.
- **No cash per rock;** "Rocks busted" goes into the company record and unlocks the **Cool-Jet Barrels** (2,500, at 50
  rocks: overheat lock 4 s to 2.5 s, section 5).
- `bHasPillbox` (P1-P2) becomes "the company owns `UPG_Pillbox`" in P3; the debug flag still forces it on.
- **Check in P2/P3 (economy-designer):** `damage_sim.py` / `reward_sim.py` with the measured `PillboxBot` hit cut,
  against D16-D21 and the W rules.

## 10. Art (art-director brief: `Docs/Art/Pillbox_Brief.md`; built headless in `Art/FirstPlayable/build_pillbox.py`)

Collar ring, the turning bubble (dome glass, ribs, base band with ROCK-BUSTER), the gunner seat with footrest, grip box
with the heat dial, needle and the reflector gunsight, two ray-gun barrels on trunnion pods, the rope ladder (rolled and
down) with the pull cord, the open hatch ring, the zap-ring bolt, the SAFE and overheat lamps. Effects (Niagara, the
editor's job): muzzle flash ring, bolt fade, impact spark, chip, steam puff, foil confetti; `NS_RockShatter` is reused.
Sounds: zap (two pitches for the barrels), chip, the overheat hiss and a dial "ding", the ladder unroll, SAFE click.

## 11. Build stages (each testable on its own)

| Stage | What | Owner | Test |
| --- | --- | --- | --- |
| **P1** | The art imported; `APillboxTurret` with the ladder, snap in and out, free look, turning bubble, collar, legs in the cabin, behind `bHasPillbox`. No shots. | pipeline-artist (built), editor-operator (import, place), gameplay-coder | 2 players: each takes the gun in turn; the other sees the bubble turn and the legs; the aisle stays passable. |
| **P2** | Shots, heat, the server shot test with the rewind, bust records, split, junk; replication; the results line; SAFE. Large nudge is Should. | physics-netcode (shot test, busts, splits, ring buffer), gameplay-coder (fire input, heat, dial, sounds, results) | Section 7 tests at 100 and 200 ms; AUTO soak with `PillboxBot`. |
| **P3** | The shop item, price, unlock, saved ownership. | economy-designer (numbers, sim), gameplay-coder (shop, save) | Buy it, it appears; a new save doesn't have it. |

**Smallest version worth playtesting:** P1 + P2 with small rocks only, AUTO through the starter field, one gunner.

**P1 build calls (gameplay-coder) [Claude, 27 Dec 2026]:**
- The fit is `IsFitted(UPG_Pillbox)` (ownership or `ttm.Upgrade.Force pillbox on`), not `bHasPillbox`; UPG_Pillbox stays InShop 0.
  Fitted, the turret hides the level's cap and ceiling hatch meshes itself (found by mesh name within 4 m; the cap's
  collision goes off) and puffs at the collar and the hatch on a live change.
- One `APillboxGunnerSeat` per turret, spawned by the server at the turret's origin: the pilot seat's rules and refusals
  (copilot-style, no nav), free yaw, pitch -5..85, starts at 10 up. The capsule shrinks to r30 / half height 40 centred
  70 cm below the turret origin (HF 300: in the hatch well, inside the cabin volumes) on every machine.
- Pulling the cord drops the ladder; the seat takes the player 0.4 s later. The ladder rolls up 2 s after the seat empties.
- Dropping out (Space, the cord again, blackout, disconnect, a new mission, the part removed) lands on the cabin floor under
  the hatch, else 60 cm fore or aft along the aisle; a passenger within 60 cm is asked to step aside.
- Aim: the seated machine turns its own bubble at once and sends yaw and pitch as two uint16 at up to 20 Hz; the server
  clamps the pitch and replicates it; everyone else turns the bubble at 120 deg/s and the barrels at 90 deg/s. Within
  20 deg of aft the barrels stop at +14 and the panel reads COLLAR.
- P1 is SAFE everywhere: the SAFE lamp is lit, the trigger (LMB or right trigger) only dry-clicks, the heat needle rests at 0.
- The threat repeater shows the cockpit radar's own lamps on this machine (dark when the scope is dark).

**P1 editor round 2 calls (gameplay-coder) [Claude, 30 Dec 2026]:**
- Seated pose: no sit animation exists, so a native anim instance (`UPillboxSeatedAnimInstance`) replaces the body's anim
  class while seated, on every machine: the reference pose with the thighs 60 deg forward and the shins hanging, the root
  moved so the pelvis sits on the bubble's `SeatPose` socket (HF 352) and turned to the bubble's yaw. Feet bones land at
  HF 286 (soles about 278). Only bones move; the capsule and the mesh component stay. The body's own anim class comes
  back on every way out. Tuning on the seat class: `SeatedThighPitchDeg`, `SeatedShinPitchDeg`, `bSeatedPose`.
- A body let go while crouched (the reviewer's lie-down before the release) gets the engine's crouch mesh offset back
  (`OnStartCrouch`), checked each tick until it stands, never while ragdolled or in another pose.
- The seated gunner's HUD hides the whole debug line stack (Mission, Manifest, Checks, Arriving, Nav, Field, Hull, Repair,
  Lever and the rest). "Arriving" is one of those debug lines, not a player line, so it goes too.
- Space exposure: while manned and the exterior is Space, the gunner's view gets Histogram, Min = Max =
  `SpaceExposureEV100` (turret property: -1.25, measured best in the P1 visual round; the first guess was -2), bias 0,
  bloom 0.15, blended over 0.3 s in and out. `ttm.Pillbox.SpaceEV <ev>` overrides it live (-99 = the property; not in
  Shipping). Local only. [Claude, 30 Dec] It is a camera modifier (`UPillboxExposureModifier`) on the gunner's own camera
  manager, a post-process layer of its own: the camera component's settings and weight are never touched, so a camera
  with overrides of its own no longer blinks them off during the blend.
- [Claude, 30 Dec] The repeater lenses floated about 7 cm off the strip in `-game` runs. The placed turret loads with
  the cockpit ThreatBar on its strip and swaps to the band, and the lenses kept the old socket spots (Docs/Gotchas.md).
  `ApplyMeshes` now refreshes children after every mesh swap and after every attach; the ladder swap does the same for
  the cord's Use zone. `pillbox_headless.sh parts` checks every socket part (0.5 cm, 1 deg) and that the lenses are on the
  strip, through live fit, aims, Force off and on, a spawned turret and owned at load. The late joiner is checked in `late`.
- `ttm.Pillbox.TestRepeaterLamps <bits>` (not in Shipping) forces the repeater lamps for shots: 1 ROCK, 2 COLLISION,
  4 left, 8 right, 16 high, 32 low, 0 = the scope's own.
- Seated gunner HUD: the panel stays in the bottom-left corner within the left 26 % of the width (`GunnerCornerWidthShare`),
  word-wrapping and growing upward; the vitals row goes to the bottom-right corner within the right 26 %, its sections
  packed into rows that stack upward. The middle of the bottom (the band repeater, about 28-72 %) stays clear.
- Repeater: `SM_Pillbox_BandRepeater` with the `SM_Pillbox_*` lenses when imported, else the cockpit bar and lenses.
  `RepeaterLensScale` scales all six. COLLISION blinks on its own 1 Hz (50 %) from the moment it is called; ROCK and
  the arrows are steady.
- Fit puff: one `NS_PillboxFitPuff` at the collar's `LadderTop` socket, scale 1, when it is imported; else the shared
  puff at the collar and the hatch as before. The clatter stays.

**P2 build calls (physics-netcode) [Claude, 30 Dec 2026]:**
- The shot test runs in drawn space: from `GunnerEye` against the compressed rock (`AsteroidField::DrawCompressionScale`)
  rebuilt from the rewound ship pose, so the gunner hits what the screen shows. Aim help stays rock radius + 1.5 m
  (in true metres, scaled with the drawing).
- The rewind clamp started at 0.4 s. The lag tests set it to **0.65 s**. A shot reaches the server the nav
  interpolation delay (0.1 s) plus a round trip plus a send gap after the moment it drew. Measured at 2 % loss:
  340-410 ms at 100 ms each way and 536-593 ms at 200 ms each way. At 0.4 s every 200 ms shot was clamped. At 0.65 s
  none are, and 10 of 10 aimed shots and 5 of 5 swerving shots count at 200 ms. A shot more than 0.3 s past the clamp
  (`StaleSlackSeconds`) is refused as stale.
- About 12.5 % of hitters can't be shot. That is intended: they stay the pilot's.
- The bust records are capped at **96, not 48**. A full field with a busy gunner plus every split's record must fit,
  and the records stay small (about 22 bytes). [Claude, 30 Dec 2026, review fix] At the cap a bust is refused: the
  rock stays whole and solid on every machine (drawn, on radar and hitting alike) and the bolt only chips it, logged
  once per refusal. (Before, the server hid it while clients still drew it.)
- Fragment ids are `256 + 2 x parent + k` (256-751). They can't clash with the field's rocks (0-247) or the NavRock
  debug slots (240-247, whose fragments are 736-751). Fragments are seeded from the field seed and the parent, and the
  spin, variant and paths match on every machine (checked to 4 decimals).
- SAVE = the rock would have hit the hull within 20 s if the ship had flown straight on from the shot pose (0.05 s
  steps of the hull sweep). Counted once on the server in `RocksSaved`.
- **Split saves [Claude, 30 Dec 2026, review fix]:** a split is a SAVE only if neither fragment will hit. Both fragment
  paths are checked at the split, built from the quantized record exactly as every machine builds them. If one or
  both still hit, the split is not a SAVE (`FAsteroidBust::FragmentsDue` 1-2, also on `FAsteroidBustEvent` for a "not
  yet" cue). The one SAVE comes when the last fragment due to hit is busted. A due fragment that reaches the hull
  instead means no SAVE. One threat never gives more than one save, and a fragment never counts a save of its own.
- A rock that already touched the hull (the server's own flag; the replicated hit list keeps only 16) can't be shot
  or counted any more.
- Armed only when the exterior is Space and the nav is in Ascent or Flight, or Docking until the clamp latches.
  Everywhere else the gun is SAFE (the trigger clicks dry and the server refuses).
- Skipped as planned: the large-rock nudge, junk busting, the ZAP shove and "Mark it!". A large rock takes hits and
  chips but never busts.
- Tuning: the `Pillbox.*` rows in `Data/Milestone5_Rewards.csv` mirror the `UPillboxGunComponent` properties of the
  same names; gameplay-coder's loader applies them (below).
- Measured over 10 seeded full fields on AUTO (`pillbox_gun_headless.sh bot`, seeds 1-10): AUTO alone **1.7 hits a
  field** (2,2,1,0,2,3,2,1,1,3); AUTO + PillboxBot **0.8** (1,1,1,0,0,1,2,1,1,0); 1.8 busts and 1.5 saves a field;
  2.1 % of the field's 86 rocks busted; 0 s overheated. On target (about 2.0 and 1.0), and the 0.71 pilot alone still
  beats AUTO + a gunner, so heat, bolt speed and range stay at the spec values.
- [Claude, 30 Dec 2026] Remeasured after the review fixes, with the split-save rule and the values loaded from
  `DT_Milestone5_Rewards`, seeds 1-10. AUTO alone: **1.7** hits a field (2,2,1,0,2,3,2,1,1,3). AUTO + PillboxBot:
  **0.8** (1,1,1,0,0,1,2,1,1,0). With the bot: 2.0 busts and 1.5 saves a field (20 and 15 over the ten), 2.3 % of the
  86 rocks busted, 4 s overheated over the ten (one field). No field split a threat with fragments still due, so the
  rule changed no count there. Still on target: no tuning.
- Shot ages at the server (2P, 2 % loss above 0): 131 ms average at 0, 356 at 100 ms each way, 556 at 200 ms; max 568;
  none clamped at the 0.65 s rewind.
- The pending split SAVE (the last fragment due completes it) is checked deterministically in `pillbox_gun_headless.sh
  solo`, which applies the bolt hits on the server directly: a live gunner rarely has time for both fragments, because
  the split comes 60-160 m out. The same solo run checks the bust cap (a whole, drawn, on-radar rock that still hits),
  a rock that already hit the hull not counting, the skipped spark on a shot too old to count, and a restart mid-lock.
- A machine builds the fragments again whenever its split numbers change, so a late joiner whose first copy came
  before the server's tuning still draws the same paths.
- Review round 2 lows: a gunner who stops being local shows the replicated overheat state again (restart case checked
  in gun solo and 2P), and each bust event carries its own run totals (`RunBusted` / `RunSaved` on the bust), so two
  busts queued for the same frame still play the first-bust bark once. Full regression on the final build passed:
  gun solo, 2P at 0 / 100 / 200 ms, late at 100 ms; fx solo and 2P at 100 ms; field solo and 2P; pillbox P1 2p, aim,
  late (0 and 100 ms), phases, collide, wrap, use, usep.

**P2 build calls, gameplay-coder's part [Claude, 30 Dec 2026]:**
- **Trigger:** hold LMB or the gamepad's right trigger (the raw keys, as P1) and the gun paces the bolts (5 a second).
  On SAFE or locked the trigger gives one dry click per pull (`SFX_PillboxDryClick`, else the P1 click), never silence.
  The panel line reads `ROCK-BUSTER | ARMED | HEAT 35 %`, `OVERHEATED 3 s` (amber) or `SAFE (arms in space flight)`,
  and the key line `[LMB] hold to fire [Mouse] look all round [Space] drop out`. Still inside its bottom corner.
- **Dial and lamps:** the needle turns `NeedleColdDeg` 210 to `NeedleHotDeg` -30 about the dial's Z with the heat this
  machine shows (the gunner's own predicted heat; everyone else the server's), swinging at most 600 deg/s, so a
  pull-back never jumps. SAFE lamp lit while the gun won't fire; HOT lamp lit through the lock. Both are properties
  on `APillboxTurret`, so a flipped dial only needs the two angles changed.
- **Effects and sounds** (`UPillboxGunFeedbackComponent` on the turret, every machine, cosmetic only), with the
  pipeline-artist names and a fallback each. A missing asset is silent:
  - a shot: `SFX_PillboxZap_L` / `_R` (else `SFX_Zap`) at the muzzle, and `NS_PillboxMuzzle` attached to that
    barrel's `Muzzle` socket (else the brief's flash: `SM_Pillbox_Bolt` at half size for 0.05 s);
  - the gunner's predicted spark: `NS_PillboxSpark` (else `NS_Sparks`) at the rock's drawn spot, scaled by distance
    / 60 m, clamped 1-8;
  - an overheat (once per lock): `NS_PillboxSteam` (else `NS_Steam`) attached to the collar's `SteamVent`,
    `SFX_PillboxHiss` there, `SFX_PillboxDing` at the dial, and the cockpit bark "She's steaming!";
  - a bust or split: `SFX_PillboxBust` (the field plays `NS_RockShatter`); a chip: `SFX_PillboxChip`;
  - a SAVE: `SFX_PillboxSave`, "SAVE!" over the gunsight for the gunner (1.6 s, Hi-Vis, fading), and the bark "That
    one had our name on it!" as a PA subtitle on every machine.
  - the run's first bust, when it isn't a save: the bark "Nice shooting, Rock-Buster!" (a save gets its own).
- **Results and record:** the run summary carries `RocksBusted` and `RocksSaved` (the field's run totals when the
  summary is built). The results card shows "Rocks busted: 7 (2 saves)" under the hazard pay when any were busted.
  The company record adds both counters at the bank (from the opening record, so a rebuilt statement never counts
  twice). `RocksSaved` is a new saved record counter and a Catalogue/dispatch unlock key. No money (P3).
- **Tuning loader:** `TTMRewardsTuning` (`Company/RewardsTuning.h`) reads `/Game/Data/DT_Milestone5_Rewards`. The
  table is built from `Data/Milestone5_Rewards.csv` by `Tools/Data/import_rewards.py`, with the row name taken from
  the CSV's `name`. Outside Shipping, with no table yet, it reads the CSV itself; otherwise the code's defaults stand.
  `APillboxTurret` lays the `Pillbox.*` rows over the gun's and field's property defaults on every machine at
  BeginPlay. The server's copy is replicated, so a client whose own copy differs uses the server's and logs a
  warning. `Pillbox.TargetHitShareBusyGunner` is a design number and isn't read.
- **Debug:** `PillboxHeat <0-100>` (server; 100 overheats as a bolt would), `PillboxStatus` (the gun, the run's busts
  and saves, the results and record counts, the tuning and its source, then this machine's own heat, lamps, needle
  and what it played), `Pillbox heat|tuning`, and `ttm.Pillbox.HoldTrigger 1` (tests: holds the local trigger).
- **A refused shot can't lock the gun:** a predicted overheat the server never confirms is let go 1 s after the last
  bolt (`PredictedLockReleaseSeconds`), back to the server's heat.

## 12. Open questions for Jake

1. Rope ladder and dangling legs: funny or too silly for the crew's own ship?
2. Should a gunner's bust ever pay a little (a "pest control" line from Gibby), or stay pride only?
3. The rope ladder drops in this plan; the reward loop says "the ladder unfolds". Same thing, or a fixed folding ladder?

## P1 playtest checklist (reviewer-qa, 27 Dec 2026)

Setup: place the turret (`Tools/Tests/flight/place_pillbox.py`), then `ttm.Upgrade.Force pillbox on` (on every machine that is its own process).

**Solo**
- [ ] `E` on the cord: ladder drops, seated in 0.4 s, look all round, pitch stops at 5 down and 85 up, COLLAR near aft.
- [ ] Leave with `Space`; then again with `E` (the prompt says "Drop out"). Both must work.
- [ ] After leaving, you stand at full height (no walking under things you could not before), and the ladder rolls up after 2 s.
- [ ] Sit in the pilot and copilot seats: look limits are as before, also right after leaving the gun.
- [ ] Ride the whole Earth launch, a blowout, rock hits and a roll in the seat: held, full air.
- [ ] Standing under the hatch: the cockpit ground-control radio is not audible (the gunner seat is not a flight deck seat).
- [ ] Look at the collar, dome and barrels from the cabin: no prompt. The cord prompts and works from each side of the hatch.
- [ ] While seated, `E` still works for nothing but getting down, and the pilot, copilot, jump and docking seats still get you up with `E`.

**2 players**
- [ ] Each takes the gun in turn; the other sees the bubble, barrels and legs; the aisle stays passable with a trolley.
- [ ] Both pull the cord together: one gets it, one reads "Rock-Buster occupied".
- [ ] Watcher stands on the dome from outside while the gunner spins it: not carried round.
- [ ] Join late while someone is on the gun: bubble at their aim, legs in the right place, ladder down.
- [ ] Watch the gunner from the cabin and from outside: seated on the pan, facing with the bubble, no legs through the collar; walking and idle animation back to normal after they leave (Space, blackout, Force off).

**With lag (100 and 200 ms, 2% loss)**
- [ ] Spin and stop sharply: the watcher's bubble is smooth and ends on the gunner's aim.
- [ ] Man and drop out quickly, three times: no rubber-banding, no short capsule left on anyone's screen.

**Try to break it**
- [ ] From outside (magboots or floating), look at the dome and press `E`: no prompt, no seat. Clipped to a tether inside, pull the cord: "Come in and unclip first".
- [ ] Clip to the tether during the 0.4 s climb: refused, the ladder rolls up.
- [ ] Black out on the gun (drain the air), and while the ladder is still dropping: down under the hatch, limp and low on every screen (with lag, check the body is not sunk into the floor on the watcher's screen), and full height on every screen after the revive.
- [ ] Disconnect while seated, and during the 0.4 s climb: seat free, ladder rolls up.
- [ ] `ttm.Upgrade.Force pillbox off` while seated and while climbing; restart the mission seated; load a company without the part.
- [ ] Put a passenger and a crate under the hatch, then drop out: nobody is launched or stuck.
- [ ] Freeze the gunner's game for 40 s (drag the window), then aim: the watcher's bubble follows again at once.
- [ ] Spacewalk past the pillbox with the tether: the line goes round it and never through, no sudden length jumps.
- [ ] With lag, black out on the gun and watch from the other machine: no twitching or stretched ragdoll, then a normal stand-up with normal animation.
- [ ] In space, man and leave the gun: the view's brightness blends in and out, and the cabin view afterwards looks exactly as before (also after a blackout on the gun and after the ship arrives while manned).
- [ ] Field warning while manned: ROCK steady, COLLISION blinks, arrows match the cockpit; all dark with the antenna broken.
- [ ] Fit and remove live (`ttm.Upgrade.Force`): a puff at the hatch either way.
- [ ] Gunner HUD: the ROCK-BUSTER panel stays bottom left and the vitals bottom right (also at a small window), the repeater lamps between them are never covered.

## P2 playtest checklist (reviewer-qa, 30 Dec 2026)

Setup as for P1. `PillboxStatus` prints the gun, counters, record and tuning on the machine you type it on.

**Solo**
- [ ] The dial needle rises with fire and falls while cooling; SAFE lamp on the ground, HOT lamp through the lock; the panel line agrees.
- [ ] A SAVE shows "SAVE!", a sting and the bark once. The results card shows "Rocks busted: N (M saves)" matching `PillboxStatus`; after banking, the record grows by the same numbers once.
- [ ] Two fields in one run: the counts add up. Restart, abort and go to another map: the next run starts from 0 and the record does not grow twice.
- [ ] Load a company saved before this change: it loads, with 0 rocks saved.
- [ ] Hold the trigger while dropping out, blacking out and alt-tabbing: firing stops and does not carry on when you come back.
- [ ] Spacewalk: walk out through the hold door and back, black out outside, be rescued, die and spectate, and go straight from a spacewalk to the gun: the brightness never stays or doubles.
- [ ] Packaged build (no `Data/` folder): `Pillbox tuning` is not available there, so check fire rate and lock time by eye against the CSV.
- [ ] Hold the trigger through an AUTO field: about 5 bolts/s from alternating barrels; a small rock shatters in one hit, a medium splits on the third, a large only chips.
- [ ] Fire until overheat (15 bolts): 4 s lock, one hiss at the start, then it restarts at 40 %.
- [ ] Tap the trigger as fast as you can: every bolt you see counts (no silently refused shots).
- [ ] On the ground, in Docking after the latch and on the Moon: SAFE, dry click, no bolts.
- [ ] Bust a rock that would have hit (SAVE) and one that would have missed (no SAVE); shoot the fragments.

**2 players (host and client each take a turn on the gun)**
- [ ] The one not on the gun, host included, sees the bolts from the barrels and hears the shots.
- [ ] Both see the same shatter, split and fragments, at the same place; the radar drops the rock on both.
- [ ] Join late after several busts and splits: busted rocks are gone, fragments are there, no old shatter effects replay.

**With lag (100 and 200 ms, 2% loss)**
- [ ] Client gunner hits what the screen shows, on a straight course and while the pilot swerves.
- [ ] Client gunner overheats: one hiss, HOT stays lit for the whole lock and goes out once (no flicker at the end).
- [ ] 400 ms each way: note whether shots stop counting altogether (shots older than 0.95 s are refused).

**Try to break it**
- [ ] Bot and a full field, `Pillbox fire` spam, then restart the mission: counts back to 0, no old fragments, the first bust of the new run shows on the client.
- [ ] Disconnect the gunner mid-burst and mid-overheat; another player sits: fires at once, heat as the server has it.
- [ ] Bust while the field is ending (ship passing the last rocks) and while leaving Flight: no rocks or fragments left hanging on either machine.
- [ ] `ttm.Upgrade.Force pillbox off` while firing and while steaming: no flash, steam or sound stays behind. Black out while firing; travel to another map with bolts in the air.
- [ ] As a client, restart the mission during an overheat, then overheat again: note whether the steam, hiss and bark play (known issue).
- [ ] `PillboxHeat 100` then `PillboxHeat 0` with a client gunner: the trigger comes back.
- [ ] Split a rock that is about to hit: SAVE only if both fragments miss; else it comes when the last dangerous fragment is busted.
