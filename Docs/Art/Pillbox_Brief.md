# Art brief: the roof Rock-Buster turret (milestone 5, stages P1-P2)

**For:** pipeline-artist (built), editor-operator (import and placement), gameplay-coder / physics-netcode (sockets and
states). **From:** art-director, 18 Dec 2026 (Claude, while Jake was away; change any call). **Status:** built headless
(`Art/FirstPlayable/build_pillbox.py`, Blender 5.3 `bpy`) and previewed; **not imported** (the PC editor belongs to the
ship work). Import with `import_to_unreal.py --set Pillbox` (run FlightDeck once before it for `MI_Palette_Lamp` and
`M_Windshield_Glass`).
**Spec:** `Docs/Pillbox_Plan.md`. **Style:** `Docs/ArtStyle.md` (reserved colours, "Glass is the second material
exception", emissive for signals only, 60s shape language). **Kit conventions:** as `Docs/Art/ShipLayout_Brief.md`
(one `MI_Palette` slot, glass on slot 1, Blender metres +Z up, +Y = port; sibling meshes for states; sockets).
**Preview:** `Art/FirstPlayable/Renders/34_Pillbox.png` and `34_Pillbox_Gray.png`.

## The look in one line

A diner dessert dome on a carnival-ride turntable, with two chunky Buck-Rogers ray guns on ball mounts, reached by a
rope ladder. Cheerful Shuttle Orange and chrome on the cream roof; it should read from the rails and from the
portholes as "someone bolted a toy on top".

## Calls (overrule any)

1. **The whole bubble turns** (dome, seat, grips, guns), so the guns show where the gunner aims from anywhere outside.
2. **Shuttle Orange is the livery here**, not a signal: the turntable band and the two ball mounts and barrel bodies
   (the brand colour on the crew's toy). The caution meaning of `ShuttleOrange_Glow` is untouched (nothing here glows
   orange).
3. **Glass is the windshield exception** (`M_Windshield_Glass`, body opacity 0, two glint strips upper port). The four
   chrome ribs sit at 50 / 130 / 230 / 310 deg so straight ahead and both sides stay clear.
4. **Reserved colours keep their meaning:** Hi-Vis Yellow only on the two grips and the pull-cord handle (things you
   use); the heat dial's bands go Go Green / Shuttle Orange / Hazard Red (safe, caution, danger: the ArtStyle warning
   order); the SAFE lamp is a Go Green circle with a check mark; the HOT lamp a Hazard Red triangle with "!" that
   blinks (its off state is Ink, the blinking-lamp rule).
5. **Bolts are Starlight glow rings** (`MI_Palette_Lamp`), the only glowing part besides the gunsight reticle. Never
   orange or red (those mean caution and danger), never blue (objectives).
6. **The rope ladder is walnut rungs on cream rope** (`WalnutVeneer`, `StationPanel`), no collision. The cord's handle
   is the Use target.
7. **The cabin side gets a joke:** a ceiling placard MIND THE GUNNER'S BOOTS and the gunner's orange legs hanging
   above head height. The steam vent sits aft of the ring.
8. **No new palette cells.**

## What was made (pivots and sockets; TF = the turret frame, origin HF (1500, 0, 370) on the crown, +X nose, +Z up)

| Mesh | Tris (budget) | Pivot | Sockets | Collision |
| --- | --- | --- | --- | --- |
| `SM_Pillbox_Collar` | 1,313 (1,400) | TF origin | `Bubble` (+12), `SteamVent` (+X down into the cabin), `LadderTop` (-28) | one 16-sided hull |
| `SM_Pillbox_Bubble` (dome on slot 1) | 4,135 (4,200) | TF (0, 0, 12), the bearing top; yaws about Z | `Barrel_L`, `Barrel_R`, `GunnerEye` (HF Z 430), `SeatPose`, `HeatNeedle`, `Lamp_Safe`, `Lamp_Hot` | one hull of band and dome |
| `SM_Pillbox_Barrel` (used twice) | 1,016 (1,200) | the trunnion centre; pitches about Y | `Muzzle` (x 100) | one box |
| `SM_Pillbox_HeatNeedle` | 32 | the dial centre, +Z out | - | none |
| `SM_Pillbox_Lamp_Safe_Off` / `_On` | 40 | `Lamp_Safe` | - | none |
| `SM_Pillbox_Lamp_Hot_Off` / `_On` | 18 | `Lamp_Hot` | - | none |
| `SM_Pillbox_RopeLadder_Rolled` | 593 (600) | TF (0, 0, -28), HF 342 | `Use` (the Hi-Vis handle, HF 187) | none |
| `SM_Pillbox_RopeLadder_Down` | 1,348 (1,400) | TF (0, 0, -28) | - | none |
| `SM_Pillbox_Bolt` (glow) | 404 (420) | the lead ring's centre, +X = travel | - | none |

The bubble is the hero piece: its budget carries the ROCK-BUSTER lettering, the seat, the grip box and the gunsight.

**Numbers the code needs** (also in `Docs/Pillbox_Plan.md`):
- `GunnerEye` is HF Z 430, 34 cm under the dome top (HF 464). From it the band rim is 22 deg below level, so the -5 deg
  look limit never sees the band; the hull crown falls away beyond it.
- The trunnions are at Y +-86, HF Z 416. At -5 deg the muzzles are at HF Z 407, clear of the crown (370).
- The heat needle angle is `210 - 240 x heat` deg about the dial's +Z (0 lower left, 1 lower right).
- The seat pan is at HF 350 (the bottom of the hatch well), the footrest at HF 290: boots hang at about HF 270-290, above
  head height in the 350 cm cabin.

## Placement (editor-operator, when the upgrade is owned)

- `SM_Pillbox_Collar` at HF (1500, 0, 370), in place of `SM_ShipExt_PillboxCap`; hide the cap and
  `SM_Cabin_CeilingHatch`.
- `SM_Pillbox_Bubble` at the collar's `Bubble` socket; two `SM_Pillbox_Barrel` at `Barrel_L` / `Barrel_R`; needle and
  lamps at their sockets. `APillboxTurret` owns these as components (yaw on the bubble, pitch on the barrels).
- `SM_Pillbox_RopeLadder_Rolled` / `_Down` at the collar's `LadderTop` (swap by state).
- **Hull Status Board:** once owned, the board drawing gets a small circle on the roof (ShipLayout_Brief "the board",
  at (0, +3.8)); not drawn in this pass.

## Effects and sounds (the editor's job, from these meshes)

- Muzzle flash: one `SM_Pillbox_Bolt` scaled 0.5 at `Muzzle` for 0.05 s. Bolt: the mesh flying 600 m/s, fading over the
  last 0.2 s of its 0.75 s. Impact spark: the F3 `SM_FX_Spark`. Shatter: `NS_RockShatter` (reused). Junk pop: foil
  shards (`SM_FX_Shard_Regolith`). Steam: a short white puff from `SteamVent` (Starlight, Could: reuse the F5 extinguisher
  puff).
- Sounds: a two-pitch "zee-OW" zap (one per barrel), chip, a kettle hiss and a dial ding on overheat, the ladder unroll
  "frrrp-thump", a SAFE click.

## Review checklist (art-director, on the preview sheet)

- [ ] Reads as a 60s toy on the cream roof from the front three-quarter (tile 1) and close up (tile 2).
- [ ] The grey copy keeps the band, ball mounts and barrels apart from the hull (value before hue).
- [ ] The cabin view (tile 3) shows the ladder, the placard and the boots without blocking the aisle.
- [ ] The gunner's views (tiles 4 and 5): the sight centred, the dial readable, the nose and fin in view, no rib across
  straight ahead.
- [ ] The lamps (tile 6) read Off / On in grey (the Hot Off is Ink).

## Review 1 (in game, inside views): `Saved/Shots/S123/pbv_*`, `pb_*` (art-director, 30 Dec 2026)

Shots:
- `pbv_sheet1`;
- `pbv_gunner_fwd_client1`, `pbv_gunner_down_client1`, `pbv_gunner_aft_client1`;
- `pb_occupied_host_server`, `pbv_placard_up_server`, `pb_fit_puff_both`.

The outside, takeoff and field shots are still to come, so the toy-on-the-roof read (checklist tiles 1 and 2) and the
grey copy are not judged yet.

**Verdict: fix before merge, with two must-fixes (the gunsight and the HUD line across the gunner's view).**
- The gunner's view itself works: the nose, the field and the aft view of the terminal are clear, and no rib crosses
  straight ahead.
- The Hi-Vis cord handle reads in the cabin.
- The boots hang above the aisle.

### The gunsight covers too much (must fix; pipeline-artist, `build_pillbox.py`, `_pb_bubble`)

**What was built:** the sight sits 40 cm from `GunnerEye`.
- a chrome ring with major r 5 cm and tube r 0.8 cm;
- a central post, cord r 1.0, from Z 0.25 up to the eye line.

At 1280 x 720 with a 90 deg FOV, that projects to:
- a ring band about **26 px thick**, round a ring about 90 px in radius;
- a post about **32 px wide**, running from the ring to the bottom of the screen, straight under the aim point.

A rock at 300 m is about 10 px in radius, 20 px across. It **vanishes completely** behind the band, and anywhere in
the strip under the centre. That strip is where rocks come from when the ship climbs into a field. For a lookout who
scans and a gunner who leads a target, the frame round the aim point is exactly where the eye works.

**Change:**

| Part | Was | Now | On screen at 1280 |
| --- | --- | --- | --- |
| Ring tube radius | 0.8 cm | **0.25 cm** | band about 8 px, under half a rock's width, so a rock is never hidden |
| Ring major radius | 5.0 cm | **6.0 cm** | about 105 px radius: room to lead a target inside the frame |
| Centre post | one cord r 1.0 on the centre line | **removed** | the column under the aim point is clear |
| Struts | none | **two cords r 0.3 cm**, from the grip-box arm at (0.40, +-0.042, 0.25) up to the ring at its 4:30 and 7:30 points (0.40, +-0.042, eye Z - 0.042) | two 10 px lines, each about 70 px off the centre line |
| Reticle | circle r 1.8 cm, dashes 2.4-3.6 cm, line 1.8 mm, dot r 0.25 | **circle r 2.2 cm, dashes 2.9-4.3 cm**, the line and dot unchanged | scaled with the ring; the inner circle frames a 20 px rock with room to spare |
| Material | ChromeTrim, opaque | **unchanged** (chrome reads against both blue sky and Deep Space) | |

- **No translucency.** Thin beats see-through; a half-opacity sight reads as a modern HUD, not a 1960s reflector
  sight.
- **The sight glass (slot 1)** keeps body opacity 0 and gets **no glint strips**, so nothing smears the aim point.
- **Position stays:** the ring is centred on the eye line, so the reticle's centre is the bolts' aim point. Check it
  against a fired bolt when the gun is fitted (P2).

**Pass:**
- a 20 px disc placed anywhere on the screen is never more than half hidden by the sight;
- the strip under the reticle, from its centre to the repeater, is clear;
- the reticle reads against the field and against Deep Space.

### The threat repeater (later polish, after the sight change)

- **Unlit** (`pbv_gunner_down`): `ROCK` reads in Regolith on the slate bar. The rest of the bar is hidden behind the
  current post, and a dark X shape sits over its right half. Find out what that X is (a shadow of the grip box, or a
  mesh).
- **With the two struts:** each strut must fall in a gap between legends, not on one. If a strut covers a legend from
  `GunnerEye` at the -5 deg look, move the bar 3 cm down (the `ThreatRepeater` socket moves with it).
- **Reshoot** with `ROCK` lit and COLLISION blinking. A lit legend must keep its hue (the lamp pass test) from the
  seat.

Owners: pipeline-artist (the bar); editor-operator (shots).

### HUD clutter in the gunner's seat (must fix; gameplay-coder)

The debug `Vitals: Air ... | drains off` line runs full width across the gunner's view, just under the sight
(`pbv_gunner_*`, at about 70 % of the height in the 649 px window), cut off at both edges. It sits in the band where
rocks come in, so it hides them as surely as the post does. The green `FORE (ship interior): Fore, good` debug text
adds a second bright line low right.

**Change:** while a player is manning the Rock-Buster:
- hide the Vitals line and the FORE debug text, or move them into the bottom-left stack under the ROCK-BUSTER panel;
- keep the objective panel at the top and the ROCK-BUSTER / SAFE panel at the bottom left; both pass.

**Pass:** nothing but the sight and the ROCK-BUSTER panel crosses the middle 60 % of the screen.

### Boots in the hatch: pass

In `pb_occupied_host_server` the boots hang at the top rungs, above head height, and the aisle and FASTEN SEAT BELTS
sign stay clear. The brief's "orange legs" are white for now, because the crew wear the placeholder suit. That follows
the crew model, not this asset.

### The placard (later polish; pipeline-artist)

`MIND THE GUNNER'S BOOTS` is not readable in any shot.
- It lies flat on the ceiling forward of the hatch, facing straight down, so it only reads looking straight up.
- In `pbv_placard_up` the eye goes to the teal seat pan and the blown-out ceiling lamp instead.
- The joke needs to land from the aisle.

**Change:**
- Hang the placard from the ceiling on two short chrome rods, its face tilted **40 deg toward aft**, so a player
  walking forward reads it at a normal glance up from 2-3 m.
- Raise the main line's cap to **3.0 cm** (was 2.2) and widen the plate to 40 x 11 cm.
- Keep Hull Cream with Ink text and the small `GOPHER SPACELINES THANKS YOU` line.
- The plate's bottom edge stays above 210 cm, clear of heads.

**Pass:** readable from 2.5 m aft of the hatch at standing height, without looking straight up.

### The fit-out puff (later polish; editor-operator)

Neither frame of `pb_fit_puff_both` catches the puff, only the toast `Fitted: Rock-Buster Pillbox`. Reshoot mid-puff
at the hatch on both machines.

### Must fix before merge

1. **The gunsight:** a thin ring, a bigger frame, no centre post, two side struts (the table above). pipeline-artist.
2. **The HUD line across the gunner's view:** hide or move the Vitals and FORE debug lines while the gun is manned.
   gameplay-coder.

**Reshoot after the fixes:** `pbv_gunner_fwd`, `_down` and `_aft` on the client, plus one frame with the repeater lit.
