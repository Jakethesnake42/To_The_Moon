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
