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

## Review 2 (in game: the slim sight, taxi to space, a field, outside): `Saved/Shots/S123/` (art-director, 30 Dec 2026)

Shots:
- `pbr_sheet1`, `pbx2_sheet`, `pbx_sheet1`, `pbf_sheet1`, `pbo_sheet` (and its `pbo_*` frames);
- `pbr_placard_zoom_hires`, `pbr_puffzoom2`, `pbr_legs_sheet`, `pbr_sheet4`.

Already with gameplay-coder, so not repeated here: the gunner's straight, low body and the debug lines across the view.

**What now passes:**
- **The slim sight** passes Review 1's test. The band is thin, the column under the aim point is clear, and the two
  struts sit well off centre. From taxi to orbit (`pbf_sheet1`), the field, runway, clouds and horizon all read
  through it.
- **The placard** passes (`pbr_placard_zoom_hires`). Hung on its rods and tilted, `MIND THE GUNNER'S BOOTS` reads from
  the aisle. The small line doesn't need to.

**Verdict: two must-fixes (the repeater, the space view), two later polish items (the puff, the outside look).**

### 1. Where the threat repeater goes (must fix; pipeline-artist, with gameplay-coder for the socket)

**Why it can't stay on the grip box:**
- The bar sits about 28 cm under `GunnerEye` and 45 cm ahead: about **32 deg below the eye line**.
- At 16:9 with a 90 deg horizontal FOV the view is about +-29 deg tall. So looking level only its top edge shows, and
  at -5 deg only part of it.
- Raising it on the grip box doesn't work either. Any bar between the eye line and about -20 deg sits in the strip
  under the reticle that Review 1 cleared: a 30 x 3 cm bar there would cover about 600 x 40 px at 1280, many rocks
  wide.
- Tilting it doesn't help; smaller only makes the legends unreadable.

**The call: put it on the dome band.** The band's top rim is 22 deg below level (the numbers above), at the bottom of
the view. On screen it sits over the nose, where no rock can be seen anyway, and it turns with the bubble, so it is
always in front of the gunner.

- **What:** `SM_Pillbox_BandRepeater`, a strip on the **inside face of the band's top rim, front centre**, about 70 cm
  from the eye.
  - Face tilted 25 deg up toward the eye.
  - **44 x 6 cm**, `PanelSlate`, with a chrome edge.
- **Legends, left to right:**
  - a left arrow;
  - `ROCK` with a Hazard Red triangle;
  - `COLLISION` with a Hazard Red triangle;
  - a right arrow.

  All four at **cap 3.0 cm**, which is about 25 px at 1280 at 70 cm, a glance read. The legends sit at 10 cm pitch.
- **Lamp rules,** as on the flight deck repeater (ArtStyle "Damage lamps" and the stage-11 glare-shield bar):
  - unlit legends in Regolith;
  - lit lenses `HazardRed_Glow` on `MI_Palette_Lamp`;
  - ROCK steady, COLLISION blinking 1 Hz with its off state Ink;
  - each arrow lit in Hazard Red on its side.
- **Socket:** `ThreatRepeater` moves to the strip's centre. The grip box loses its bar and keeps the grips and the heat
  dial.
- **Where it can be seen:**
  - from level to -5 deg, at the bottom of the screen, about 82-92 % of the way down at level;
  - it stays in view up to about +7 deg;
  - above that the gunner relies on the klaxon and the cockpit callout, which is fine for a glance readout.
- **Check against Review 1:** it is below the reticle's clear column, under the struts' feet and over the nose. No
  strut crosses it from `GunnerEye`.
- **Pass:**
  - looking level, all four legends read on the client;
  - a lit ROCK keeps its hue (the lamp pass test, R leading by 100 or more);
  - the strip covers no sky or horizon at level.

### 2. In space: the white nose and the star flecks (must fix; gameplay-coder and editor-operator, then pipeline-artist if needed)

**Measured in the 649 px client window:**
- `pbx_field_1`: 99 % of the sunlit nose under the sight reads 250 or more, pure white.
- Stars: about 52 flecks per 100 x 100 px, mostly 4-5 px in area (2 px across), many above 150 grey.

**Can a 10 px rock be told from a star?** Only when the gunner stops and looks. A rock at that size is about 300 px in
area, faceted grey, so it is bigger than any star. At a glance, in a field of bright flecks, it isn't obvious, and a
rock still farther out (3-6 px) can't be told from a star at all. The white nose is the brightest thing in view, right
under the aim point, and it pulls the eye off the rocks.

**One cause:** auto exposure meters the black sky, so lit surfaces and stars both clip. The same fix as the field
(`PPV_FieldExposure`) and the dome: **fixed exposure while a gunner is seated in space**.
- **gameplay-coder:** while the Rock-Buster is manned and the ship is off the ground, the gunner's camera gets a
  post-process override:
  - Min EV100 = Max EV100 = **G**;
  - Bloom Intensity 0.15 (the dome's).
- **editor-operator** finds G: start at the cockpit's space exposure plus 2 EV, then step by 0.25 until the pass below
  holds.

**Pass** (gunner on the client, sunlit, in a field):
- the sunlit nose reads **225-240 grey**, with no more than 2 % of it at 250 or more;
- rocks' lit faces read 120-200;
- stars at **150 grey or under**.

**If the stars still fail at G** (pipeline-artist, the star sky): cut the visible stars to **15 or fewer per 100 x 100
px** in the 649 px window (about 4 per 100 x 100 at 1280), each 2 px or smaller and 150 grey or under. Keep a few
brighter ones (1 in 10) for the sparkle. The rule: **nothing smaller than 6 px may read brighter than a rock's lit
face.**

### 3. The fit puff (later polish; pipeline-artist for the Niagara values, editor-operator for placement)

`pbr_puffzoom2` shows a few white specks on a cream ceiling: too small, too few, and Starlight on Hull Cream has no
value contrast.

| Value | Setting |
| --- | --- |
| Count | **20 puffs** in one burst, plus **6 small "clatter" chips** |
| Puffs | sprites 15 cm at spawn, growing to **50 cm** |
| Chips | 3 cm, chrome |
| Spawn | a ring r 45 cm round the ceiling hatch |
| Initial speed | 60-120 cm/s, down and outward |
| Drag | 2 |
| Life | 0.9 s, opacity 0.85 fading to 0 over the last 0.5 s |
| Colour | **Regolith `#BFC0C9`**, a dust grey about 40 grey under the Hull Cream ceiling, so it reads as a puff and not as a glow |
| Lighting | not emissive |

The `SFX_FitOutClatter` stays. **Pass:** from the aisle at 3 m, the puff covers about the hatch's own width at its
largest and reads against the ceiling in the grey copy.

### 4. The bubble from outside, and the grey check (later polish)

- **From the tail** (`pbo_tail_server`, crop checked in grey): the Shuttle Orange band and ball mounts sit a clear step
  darker than the Hull Cream roof (about 150 against 230). The chrome barrels and ribs read as a toy on the roof.
  Value before hue passes.
- **From the wing and the ground:** the barrels and emitter rings read against the sky. From the ground the bubble is
  a small bump, which is fine for a roof turret.
- **The glass dome** nearly vanishes (body opacity 0), so from outside the bubble reads as a cage of ribs on an orange
  ring, not the "diner dessert dome" of the look line.
  - **Later:** widen the two glint strips by half and add a third low on the starboard side, so the dome's curve shows
    from every side. pipeline-artist.
- **Not mixed up with the bubble:** the chrome ball near the tail in the same shot is the GibbyVision camera.

### Must fix before merge

1. **The repeater moves to the dome band** (section 1). pipeline-artist (mesh, legends); gameplay-coder (socket, lamp
   states).
2. **Fixed exposure for the gunner in space,** then the star check (section 2). gameplay-coder (the override);
   editor-operator (G and shots); pipeline-artist (stars, only if they still fail).

**Reshoot after the fixes:**
- the gunner level and at -5 deg, in a field, on the client, with ROCK lit;
- the same view in sun with a rock at about 300 m;
- the puff mid-burst from the aisle.

**Producer call, 30 Dec 2026:** the band repeater keeps all six cockpit signals. HIGH and LOW arrows go on the strip too (stacked pair at the right-hand end, inside the right arrow); the P1 spec makes them a Must. Widen the strip to at most 50 cm if they need it.
