# Art brief: asteroid field and radar (milestone 4F, stage F4)

**For:** pipeline-artist (meshes, textures, materials, placeholder sounds). Also read by physics-netcode (rock names,
radii, pivots), gameplay-coder (the scope picture, lamps, klaxon) and editor-operator (Niagara, placement, tests).
**From:** art-director, 16 Dec 2026. **Status:** built; in-game Review 1 (17 Dec 2026, end of this brief): six must-fixes.
**Spec:** `Docs/ShipFlightDamage_Plan.md` "F4 spec: asteroid field and radar", above all F4.2 (field), F4.3 (hits), F4.4
(near misses), F4.6 (scope), F4.7 (junk) and F4.12 (art and sound).
**Style:** `Docs/ArtStyle.md`: "Low-poly rules", "Damage and repair", "Material and shader rules" (`MI_Palette_Lamp`,
`GoGreen_Lamp`, the lamp test), "Damage lamps", and the new "Asteroids and the radar scope" rows written with this brief.
**Kit conventions:** `Art/FirstPlayable/README.md` and `Docs/Art/FlightDeck_Brief.md` (one slot `MI_Palette`, roughness
comes with the swatch, Blender metres +Z up, sibling meshes for states, `Asset.socket`, `bm_text`, UCX via `Asset.col()`,
sockets reset to scale 1 on import). Only differences are written below.
**Golden assets to compare against:** `SM_FlightDeck_DialFace_Speed` and `SM_FlightDeck_CourseBallHousing` (bezel finish
and size on the hood row), `SM_HullBoard` and its lenses (the bulb look, the Ink face, lit vs off), `SM_FlightDeck_AutoCap_On`
(a legend on a lit lens), `SM_FX_Spark` and `SM_FX_Puff` (mesh particles), `SM_Zone_Junk_*` (reused here).
**Layout sketch:** `Docs/Art/AsteroidField_Sketch.png` (+ `_Gray`), made by `Docs/Art/asteroid_field_sketch.py`: the scope
picture intact and broken, the threat bar off and lit, the new swatches, a rock on three backgrounds. Not a game asset.

## What F4 needs, at a glance

| Thing | Assets | Owner after this brief |
| --- | --- | --- |
| Hazard rocks | `SM_Asteroid_Small_01/_02/_03`, `_Medium_01/_02/_03`, `_Large_01/_02/_03`; `MI_Palette_Rock` (rim) | pipeline-artist; drawn by physics-netcode |
| Decor rocks | The three large meshes, scaled 0.8-4, on plain `MI_Palette` (no rim) | physics-netcode |
| Rock effects | `SM_FX_RockChunk`, `SM_FX_RockChunk_Dark`; `NS_RockShatter`; Should `NS_FieldDust` | pipeline-artist (meshes), editor-operator (Niagara) |
| Junk in flight | The F3 meshes `SM_Zone_Junk_Tray/_Tape/_Foil`, reused | physics-netcode (drawing), pipeline-artist (one check) |
| Radar scope | `SM_FlightDeck_RadarScope`, `M_RadarScope`, five `T_RadarScope_*` masks | pipeline-artist; picture drawn by gameplay-coder |
| Warning lamps | `SM_FlightDeck_ThreatBar`, `SM_FlightDeck_RockLamp_Off/_On`, `SM_FlightDeck_CollisionLamp_Off/_On`, `SM_FlightDeck_ThreatArrow_Off/_On` (arrows Should) | pipeline-artist; driven by gameplay-coder |
| Range knob (Should) | `SM_FlightDeck_RadarKnobPlate`, `SM_FlightDeck_RadarKnob` | pipeline-artist |
| Klaxon horn (Could) | `SM_FlightDeck_Klaxon` | pipeline-artist; placed by editor-operator |
| Changed kit meshes | `SM_FlightDeck_Console` (two new sockets), `SM_FlightDeck_ThrottleLever` (shorter shafts) | pipeline-artist |
| Palette | Cells 24 `RockDust`, 25 `RockShadow`, 26 `ScopeAmber_Glow` | pipeline-artist |
| Sounds | 10 placeholder SFX in `Tools/Audio/synth_sfx.py`, one PA line | pipeline-artist; slots by gameplay-coder / physics-netcode |

## Calls made in this brief (Jake away; each is recorded in `Docs/ArtStyle.md` and can be overruled)

1. **The scope is Gibby amber, not phosphor green.** Green on this deck already means "safe" (AUTO on, the hull board's
   OK lamps, the green bands on the dials). The scope is the one instrument that is all about danger, so a green scope
   would make green mean two things on one console. A phosphor green would also be a new green next to the reserved Go
   Green, and green lamps already go cyan under the cabin exposure (the `GoGreen_Lamp` fix). Amber is unreserved, warm
   like the walnut and orange console, and on brand. New cell **`ScopeAmber_Glow` `#FFA530`**, used only inside screen
   materials. Every CRT in the ship is amber from now on (the old `M_CRT_Screen` default is Go Green: see "Clashes").
2. **The warning lamps go on the glare shield, not the hood.** The pilot flies the field by looking out of the window, so
   ROCK and COLLISION sit where the eye already is: a small 60s annunciator bar on the glare shield, right of centre, like
   an airliner's master caution. The hood row has no room left (the lip hides the top of the radar slot and the throttle
   covers its bottom). The direction arrows sit on the same bar.
3. **Direction lamps point inward**, the way the rock is coming from, never the way to steer (the plan: "where the nearest
   threat comes from, not which way to steer"). An outward arrow would tell the pilot to steer into the rock.
4. **ROCK is `ShuttleOrange_Glow`**, the existing "caution" lamp colour (dented, patched). Its written role widens from
   "damaged but holding" to "caution: something is wrong, not yet danger". Green, orange, red stays the one warning order
   everywhere. COLLISION is `HazardRed_Glow`, a triangle, blinking at the "act now" 1 Hz in step with the klaxon.
5. **Hazard rocks carry a pale rim; scenery rocks do not.** A rock that can hit you has a Starlight rim (a new static
   switch on `M_Toon_Master`, instance `MI_Palette_Rock`), so it reads on black space; its mid-value body reads on a pale
   planet. Decor rocks are the same meshes on plain `MI_Palette`: no rim, so they sit back as scenery. The rim is the
   hazard's signal, which is why it may glow.
6. **Rock meshes sit on their hit sphere:** every vertex between 0.85 and 1.10 of the hit radius. A rock that visibly
   grazes the hull and does no damage reads as a lucky glancing pass; a hit with a visible gap reads as unfair. So the
   mesh may poke out a little, never fall short much.
7. **The throttle lever gets shorter (24 to 16 cm shafts)** so its grip clears the scope's lower half from `PilotEye`
   (carried from `FlightDeck_Brief.md` Review 1, ruling 6). Moving the throttle socket is not possible: the quadrant
   already fills the whole slope.

## 1. Hazard rocks: `SM_Asteroid_*`

**Purpose:** the field's danger. Seen through the windshield at 40-200 m/s, tumbling, against black space, against a
planet and against the depot. In first person, mid-chaos, the pilot must know in a glance: rock or scenery, how big, and
whether it is coming at the ship. The scope does "where"; the rock itself does "what and how big".
**Shape:** natural surface, so **flat-shaded facets, no bevels, no smoothing** (ArtStyle low-poly rules). Danger, so
**angular, with points**: every rock has 2-4 corners clearly sharper than 90 degrees that break its outline. Not round
potatoes and not needles: points are short 3-5 facet pyramids, so they never shimmer as single pixels. No symmetry, no
front: they spin about random axes, so they must read from every side.
**Must not read as:** a crate or ship part (no right angles, no parallel faces, no chrome, no straight long edges), junk
(junk is flat, thin and manufactured), or a planet (no near-sphere: always a few big flat breaks in the outline).

### Names, sizes and pivots (for physics-netcode)

Final asset path `/Game/Art/FirstPlayable/Meshes/<Name>` (the kit's `TTMFlightDeckAssets::KitMeshPath`). The names match
the soft paths already in `AAsteroidFieldActor` (`SM_Asteroid_<Small|Medium|Large>_0<1-3>`). Authored at true size, so
**scale 1 = the hit radius**: the actor must scale these meshes by `hit radius / authored r` (= 1.0), **not** by their
bounds (a bounds fit would shrink each rock by up to 10 % and leave a visible gap on a hit; bounds scaling is only for
the engine-sphere fallback). **Pivot = the centre of the hit sphere** (the rock's centre). No collision (no UCX:
the field never uses mesh collision), no sockets, no LODs.

| Asset | Hit radius r | Vertex radius band | Tris (budget) | Shape idea |
| --- | --- | --- | --- | --- |
| `SM_Asteroid_Small_01` | **150 cm** | 128-165 cm | 28 (20-40) | "Tri-horn": a chunky tetrahedral lump with three short points |
| `SM_Asteroid_Small_02` | 150 cm | 128-165 cm | 32 (20-40) | "Chip": one big flat fracture face (`StationPanel`), two points on the far side |
| `SM_Asteroid_Small_03` | 150 cm | 128-165 cm | 36 (20-40) | "Nugget": blocky, one deep V notch across it |
| `SM_Asteroid_Medium_01` | **400 cm** | 340-440 cm | 56 (40-80) | "Lump": two shallow `RockShadow` crater bowls, two points |
| `SM_Asteroid_Medium_02` | 400 cm | 340-440 cm | 64 (40-80) | "Wedge": a long flat fracture face (`StationPanel`), a blunt back, one point |
| `SM_Asteroid_Medium_03` | 400 cm | 340-440 cm | 72 (40-80) | "Horned": three horns spread round it, a crater between two |
| `SM_Asteroid_Large_01` | **1000 cm** | 850-1100 cm | 112 (80-150) | "Crater": one big crater bowl taking a quarter of a side, ringed by a raised lip of facets |
| `SM_Asteroid_Large_02` | 1000 cm | 850-1100 cm | 128 (80-150) | "Split": a deep cleft right across it (`RockShadow` inside), a fracture face at one end |
| `SM_Asteroid_Large_03` | 1000 cm | 850-1100 cm | 144 (80-150) | "Spire": one big horn to 1.10 r, two small ones, three small craters |

**The radius rule (all nine):** no vertex closer than **0.85 r** to the pivot or farther than **1.10 r**; at least 3
vertices (the points) at 1.00-1.10 r; mean vertex radius 0.92-1.02 r. Concave details (craters, clefts, the notch) may cut
in to 0.85 r, never deeper. The build script prints min / mean / max per mesh (the pass test). Bounds sphere = at most
1.10 r, so physics-netcode can cull on 1.1 x radius.

**Variants:** three per size, picked from the field's seeded random stream (the same rock is the same variant on every
screen, so "the big horned one, left!" means one rock to everybody).

### Colour and finish

| Facets | Swatch | Share |
| --- | --- | --- |
| Body | **`RockDust` `#71675B`** (cell 24, matte 0.8; was `#9C8E7E`, then `#7B7063`; see Review 1): a warm mid grey on screen | 65-75 % |
| Craters, clefts, notches, a few pock facets on the body | **`RockShadow` `#3B332C`** (cell 25, matte 0.8; was `#54493F`, then `#413830`): dark warm grey | 20-30 % |
| Fresh fracture face (the `_02` variants only, one face) | `StationPanel` (existing, matte 0.8): light warm grey | 5-10 % |

- Why mid value: on Deep Space (dark) the lit body and the rim read; on a pale planet (Earth Sky, the Moon's Regolith)
  the body is clearly darker than the planet; on Mars dust (mid-dark) the lit body is lighter. The dark crater facets
  make the tumble visible (they come and go as the rock turns) and separate a rock from a smooth grey ship part.
- **Material:** import sets slot 0 to **`MI_Palette_Rock`**: `M_Toon_Master` with the new static switch **`RimLight`** on.
  The switch adds `RimColour x RimStrength x Fresnel(exponent 3, base reflect 0) x EyeAdaptationInverse` to emissive
  (the inverse is applied inside the switch, so the rim holds at any exposure, like the lamps). `RimColour` = Starlight
  (linear), `RimStrength` starts at **0.6**, one value tuned in PIE. On flat facets the Fresnel is constant per facet, so
  the rim comes out as a band of whole lit facets round the outline: on style, no soft glow. Default off on every other
  instance, so nothing already built changes.
- Roughness: all three swatches matte 0.8. No metal. No emissive cells on the rock (the rim is the only glow).
- **Not** used: anything reserved, any destination colour (a field near Mars still has these rocks; a tinted set per
  destination can come when fields appear on other legs).

### Decor rocks (physics-netcode draws them; no new meshes)

The three large meshes, uniform scale **0.8 to 4.0** (r 8-40 m), on **`MI_Palette`** as an ISM override material: no rim.
They are scenery: matte, edge-less, never on the radar, never hit. The rim is the whole difference a player learns
("glowing edge = it can hit me"), so no hazard rock may ever be drawn without it, and no decor rock with it.

### How big they look (first person, 90 deg horizontal FOV, 1920 x 1080)

| Rock | 60 m | 150 m | 300 m | 900 m |
| --- | --- | --- | --- | --- |
| Small (3 m across) | 48 px | 19 px | 10 px | 3 px |
| Medium (8 m) | 128 px | 51 px | 26 px | 9 px |
| Large (20 m) | 320 px | 128 px | 64 px | 21 px |

So at 80 m/s a small rock is a speck until about 2 s out and a large one is a clear shape 10 s out: the scope and the
lamps do the early warning, the window does the last two seconds. That is the plan's "watching the window still matters".
If physics-netcode pulls far rocks inside the 50 m starfield sphere (`Docs/Gotchas.md`, exterior scenery), it must shrink
them to keep this apparent size; the rim and facets then read the same.

## 2. Rock effects (Niagara mesh particles, the F3 approach)

**Particle meshes** (pivot at the centre, flat-shaded, `MI_Palette`):

| Mesh | Build | Swatch | Tris |
| --- | --- | --- | --- |
| `SM_FX_RockChunk` | An irregular tetrahedron with one corner clipped (a fist-sized shard), 30 cm across | `RockDust` | 8-12 |
| `SM_FX_RockChunk_Dark` | The same shape, mirrored | `RockShadow` | 8-12 |

**`NS_RockShatter`** (a small rock breaks on the hull; a medium or large one chips as it bounces). Spawned by
physics-netcode in the exterior frame (on the field actor, so it moves with the exterior root) at the contact point, one
shot. User param `User.Chunks` (int): **12** for a shatter, **4** for a bounce chip.
- `Chunks`: half `SM_FX_RockChunk`, half `_Dark`, scale 0.5-2.0 (15-60 cm), velocity = 30 % of the rock's velocity
  relative to the ship plus 3-12 m/s in a 70 degree cone away from the hull, spin 90-360 deg/s, life 1.5-2.5 s, scale to 0
  over the last 0.4 s. No gravity (space).
- `Dust`: 4 x `SM_FX_Puff_Light` (StationPanel), speed 2 m/s, scale 0.5 to 2.5 to 0, life 1.0 s.
- `Flash`: 1 x `SM_FX_Spark` (Ink-backed), scale 20 (60 cm), life 0.08 s, camera-facing.
- Cap 17. Bounds +-15 m. Inside the cabin the F3 `NS_HitBurst` already plays at the zone's hole point; this one is the
  outside half, seen through the windshield or a porthole.

**`NS_FieldDust`** (Should; speed reads in the field). Attached to the ship (not the exterior root), active only while the
field's state is Active. Streaks of grit flow past the windshield: `SM_FX_Streak` (Starlight, reads on space) 80 % and
`SM_FX_RockChunk` at scale 0.05 (1.5 cm specks) 20 %. Spawn in a box 30 m wide x 16 m tall, 40-60 m ahead of the nose,
never within 4 m of the ship's axis (they pass the hull, never through the cabin). Velocity -X at `User.SpeedMs` (set by
code from the nav render state), velocity-aligned, mesh scale X = 1 + SpeedMs / 60 (longer streaks when faster). Rate 30
per s at 120 m/s, scaled with speed; cap 30; kill 10 m behind the windshield plane. Reads as "we are moving through
stuff"; it must stay thin: no more than about 8 streaks visible in the windshield at once.

## 3. Junk in flight (reuse the F3 meshes)

The airline's own galley trash, the same three meshes that land on the windshield: `SM_Zone_Junk_Tray`, `_Tape`, `_Foil`.
Reusing them means the thing you dodged (or didn't) is exactly the thing that ends up on the glass.
- **Names:** `AAsteroidFieldActor` currently looks for `SM_SpaceJunk_<Tray|Tape|Foil>`. **No such meshes will be made:**
  physics-netcode points `JunkMeshes` at `SM_Zone_Junk_Tray`, `SM_Zone_Junk_Tape`, `SM_Zone_Junk_Foil` (already imported
  with the F3 set).
- **Pivot:** the F3 meshes are pivoted on the windshield (deck axes, at the bulkhead `Glass` socket), not on their own
  centre. physics-netcode folds **minus the mesh's bounds origin** (`GetBounds().Origin`) into each instance transform
  (position x spin x offset), so each piece tumbles about its centre. Scale 1, no "flattened shape" scaling (that is for
  the cube fallback). No new FBX.
- **Material:** override slot 0 with **`MI_Palette_Rock`**: the rim makes a 40 cm tray show as a glinting speck at 30-60 m
  (everything that flies at you has the rim). On the windshield (F3 overlay) it stays on `MI_Palette`.
- **Tumble** 90-180 deg/s about a random axis, scale 1 (true size, so it matches the overlay that replaces it on contact).
  On contact the flight mesh hides and `SetNoseJunk` shows the overlay; `SFX_JunkSplat` plays.
- **Check (pipeline-artist, one pass):** the tray was built "open side to the cabin". Spinning, every side shows: if any of
  the three meshes has missing back faces or see-through gaps, close them (at most +40 tris each, same pivot, same look
  from the cabin), re-export, re-import with the DamageZones set. Report if nothing needed changing.
- On the scope a junk piece is a hollow ring (section 4.4), so a spotter can call "trash, nose!" apart from a rock.

## 4. The radar scope

### 4.1 Slot, and what it replaces

- **Slot:** console socket **`Slot_Radar`** (hood face, y -44, z 89, panel frame: +Z out toward the pilot, +X up the
  face, +Y = the pilot's left), the r 14 recess, 1.5 cm deep. 27 degrees right of the pilot's straight ahead, readable by
  anyone standing behind the seat (F4.6).
- **Replaces** `SM_FlightDeck_BlankPlate` (the "INSTRUMENT / ON ORDER" plate scaled 1.1). The instrument has arrived.
  gameplay-coder swaps the console's `RadarSlotPlate` mesh to `SM_FlightDeck_RadarScope` when it exists, the same way
  `HullSlotPlate` swaps to the hull dial.
- **The throttle fix that comes with it:** from `PilotEye` the cruise-throttle grip covers the radar slot's lower right
  (`Renders/11_FlightDeck_PilotEye.png`), right where the ship glyph and the near range go. `SM_FlightDeck_ThrottleLever`'s
  two shafts go from **24 to 16 cm** (pivot, grip, caps and sockets otherwise unchanged; the grip stays 1.5x and Hi-Vis).
  By my sightline estimate the grip then stays below the screen at idle and cruise and below the ship glyph at full. The
  PilotEye render decides: if the grip still touches the glyph at full throttle, go to 14 cm.

### 4.2 `SM_FlightDeck_RadarScope` (bezel and screen, one mesh, two slots)

**Style:** a 60s round radar scope, the same family as the course ball and the dials: a chrome ring bezel round a domed
CRT face. Round (friendly instrument); the danger is in the picture and the lamps, not the housing. No hood, no grille,
no greebles.
**Pivot:** the recess floor centre (as the blank plate), +Z out, +X up the face (= "ahead" on the scope).

| Part | Build (cm, panel frame) | Swatch / slot |
| --- | --- | --- |
| Plug | Disc r 13.8 from z 0 to 1.5 (fills the recess) | `PanelSlate`, slot 0 |
| Bezel | Ring outer r 15, inner r 12.5, z 1.5 to 4.0, front edge rounded (bevel 0.6), **24 segments** | `ChromeTrim`, slot 0 |
| Screen well | Inner wall of the bezel r 12.5 from z 1.5 to 3.2 | `Ink`, slot 0 |
| Screw heads | Four r 0.6 domes on the bezel at 45, 135, 225, 315 degrees | `ChromeTrim`, slot 0 |
| **Screen** | Dome r 12.4: rim at z 2.0, apex at z 3.2 (1.2 cm rise), 24 radial x 4 rings, smooth-shaded (it is glass). Planar UVs across the disc: Blender **u = 0.5 - Y / 24.8, v = 0.5 + X / 24.8** (pilot's right = +u, up the face = +v), so in Unreal texture space V = 0 is "ahead" and the canvas's top row is the top of the screen | **slot 1, `M_RadarScope`** |
| **Reality card** | `HullCream` card 11 x 4, corner r 0.5, on the bezel at 1-2 o'clock, overhanging outward onto the hood face, turned -12 degrees, one `Regolith` tape tab; baked Ink (cap 1.2): **"ROCKS MAY BE CLOSER"** / **"THAN THEY APPEAR"**. It sits on the ring and outside it only: never over the screen | as stated |

Tris (budget): **800** (was 600; Review 1 accepted the built 779). No collision (the console UCX covers it). The card is true: the picture is up to 1.5 s old.

### 4.3 Screen approach: a render target drawn by code, coloured by the material

The plan's build stands (F4.6): `URadarScopeComponent` draws a **256 x 256 canvas render target at 30 Hz on every
machine**, and `M_RadarScope` turns it into the screen. The split of work keeps every colour in the material (so the
palette lives in one place) and every moving mark in code:

| Layer | Who | How |
| --- | --- | --- |
| Blips, junk rings, height ticks, lane walls | gameplay-coder, in the RT | **R channel = phosphor intensity 0-1.** Code redraws everything each frame with each mark's current faded intensity (no feedback RT) |
| Threat brackets | gameplay-coder, in the RT | **G channel = "hot" marks** (drawn Starlight-white by the material) |
| Range rings, edge ticks, own-ship dart | the material | `T_RadarScope_Graticule` (fixed in UV: the rings mean 300 / 600 m on FAR and 100 / 200 m on NEAR) |
| Sweep line and afterglow | the material | From `SweepAngle`, which code sets every frame from the same clock that paints the blips |
| Static, dome glint, edge darkening, power | the material | `Static`, `Power` parameters and `T_RadarScope_Noise` |

**Picture frame (both machines and the code):** the own-ship dart at RT pixel **(128, 177)** (30.8 % up from the bottom:
400 m behind / 1,300 m total). **FAR** (default): 900 m ahead, 400 behind, about 600 each side: **5.08 m per RT pixel**.
**NEAR** (the knob, Should): everything a third: 300 ahead, 133 behind, 200 each side, 1.69 m per pixel. The sweep
rotates about the dart, clockwise seen from above, 1.5 s a turn; 0 = straight ahead.

**`M_RadarScope`** (new material, the third screen exception after `M_CRT_Screen` and `M_Windshield_Glass`): Surface,
**Unlit**, opaque. Parameters:

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `ScopeRT` | Texture | black | The canvas render target (set on a MID by code) |
| `Graticule`, `Noise` | Texture | the two `T_RadarScope_*` | Fixed overlays |
| `SweepAngle` | Scalar | 0 | Turns 0-1, clockwise from ahead |
| `SweepCentre` | Vector (UV) | (0.5, 0.6923) | The dart's UV (V down) |
| `Static` | Scalar | 0 | 0 intact, 0.25 dented, 1.0 broken |
| `Power` | Scalar | 1 | 0 = a dead screen (Ink glass and the glint only) |
| `PhosphorColour` | Vector | `ScopeAmber_Glow` (linear) | The amber |
| `HotColour` | Vector | `Starlight` | Hot marks and the blip core |
| `FaceColour` | Vector | `Ink` | The screen's dark |
| `Brightness` | Scalar | 1.0 | Tuned once in PIE (0.6-2.0), like `MI_Palette_Lamp` |

Graph (in words):
1. `I = RT.R + Graticule.R x 0.35 + sweep line (0.9 within 1.5 degrees behind the angle) + afterglow (0.25 fading to 0
   over 35 degrees behind) + Static x snow`, where `snow = Noise x step(1 - 0.6 x Static, Noise)` (only the brightest
   blocks light: about 15 % at Dented, 60 % at Broken; Review 1), then `I x (1 - 0.35 x rr^2)` (CRT edge darkening, rr = distance from the
   disc centre / 0.5), saturate, times `Power`.
2. Snow: `Noise` sampled at UV x 4, offset each 1/15 s by a jump (frac(floor(Time x 15) x (0.37, 0.71))), Nearest filter:
   chunky blocks, never fine grain. Above Static 0.5, add a slow roll bar: a horizontal band 5 % tall at intensity 0.18,
   drifting down the screen every 2 s.
3. Colour: `lerp(FaceColour, PhosphorColour, I / 0.85)` below 0.85, then toward `HotColour` (30 % at I = 1; was 60 %, Review 1): a bright
   blip has a warm amber core, a faded one sinks into the dark. Where `RT.G` or `Graticule.G` > 0.5 the colour is `HotColour`.
4. Glint: a fixed thin crescent at the upper left (UV arc, 200-245 degrees, about 3 % wide), `HotColour` at 0.12, added:
   "this is a glass dome". Never in the middle of the picture.
5. **Emissive = colour x Brightness x EyeAdaptationInverse** (the lamp rule: the scope keeps its amber at any exposure,
   including when the pilot looks at a bright planet). Base colour black.

**Textures** (Pillow, `Art/FirstPlayable/build_radar_textures.py`, colours from `Palette.csv` where relevant; sRGB off,
no mips, compression UserInterface2D / Masks; Nearest only on `Noise`):

| Texture | Size | Content |
| --- | --- | --- |
| `T_RadarScope_Graticule` | 512 | R: two rings round the dart's UV, radii 0.2308 and 0.4615 UV (300 and 600 m on FAR; 1 UV = 1,300 m), 2 px; 12 edge ticks every 30 degrees just inside the disc edge, 10 px long, 3 px. G: the own-ship dart, nose up, the hull dial's solid dart (fuselage and delta wings, one polygon), 24 px tall, centred on the dart's UV |
| `T_RadarScope_Noise` | 64 | L: random greyscale blocks, tiling |
| `T_RadarScope_Blip` | 32 | A filled disc, 1 px anti-aliased edge (code tints and scales it) |
| `T_RadarScope_Ring` | 32 | A ring, stroke 4 px (junk) |
| `T_RadarScope_Bracket` | 64 | Four L-shaped corners of a square, stroke 6 px (threat) |

### 4.4 The marks (what gameplay-coder draws in the RT)

Sizes in RT pixels (256 across, about 1:1 with the screen at `PilotEye`). Read by size and shape first, intensity second.

| Mark | Look | Channel / intensity |
| --- | --- | --- |
| Small rock | Filled disc **6 px** | R: 1.0 when the sweep paints it, fading linearly to 0.15 by the next pass (1.5 s) |
| Medium rock | Filled disc **9 px** | same |
| Large rock | Filled disc **14 px** | same |
| Above or below the ship by more than 15 m | A tick 2 px wide, 5 px long, from the disc's top edge upward (above) or bottom edge downward (below) | same as its blip |
| Junk | Hollow ring **10 px**, 4 px stroke (`T_RadarScope_Ring`) | same fade |
| Threat, 8 s or less | `T_RadarScope_Bracket` 20 px round the painted blip, **blinking 2 Hz** (0.25 s on, 0.25 s off) | **G** (hot) |
| Threat, 3 s or less | The same bracket, steady, and the blip itself in G too | G |
| Lane walls | Two dashed lines at the walls' offsets from the ship, 2 px wide, dashes 6 px with 4 px gaps, sliding sideways as the ship moves off centre | R 0.5, steady (navigation data, not a return: no fade) |
| Own ship | In the graticule; code draws nothing | - |

Brackets sit where the blip was painted (the old position), like the blip: the whole picture is the same age. A dodge
that clears the threat removes the bracket at once (with the lamps). The 2 Hz bracket blink is a mark on a screen, not a
lamp, and stays under the 3 Hz limit.

**Debug test pattern (gameplay-coder):** a `NavScopeTest` toggle that draws an arrow at the top centre and a dot in the
top-left corner of the RT. In PIE the arrow must point up the screen (ahead) and the dot must be on the pilot's upper
left. This catches the Y flip and the UV V flip once.

### 4.5 Antenna states (static for a broken antenna)

| Antenna zone state | Code (F4.6) | `Static` | Sound |
| --- | --- | --- | --- |
| Intact / Fixed | full picture | 0 | `SFX_ScopePing` once a turn |
| Dented | range 450 m, 20 % of blips skipped per sweep, warnings work | **0.25**: sparse snow | ping + `SFX_ScopeStatic` at 0.25 volume |
| Broken | no real blips; 6-10 ghost blips per sweep at random places and sizes (R 0.6, normal fade); no brackets; threat bar dark; klaxon silent | **1.0**: full chunky snow and the roll bar | `SFX_ScopeStatic` at full volume, no ping |

The sweep keeps turning when broken (the motor works, the dish doesn't): the screen is busy and useless, which reads
better than a dead screen. `Power 0` (dark glass) is only for an unpowered ship.

### 4.6 Range knob (Should): `SM_FlightDeck_RadarKnobPlate`, `SM_FlightDeck_RadarKnob`

**Mount:** new console socket **`RadarKnob`**: hood face, **y -22, z 91**, panel frame (the gap between the course ball's
bezel and the scope's, clear of the throttle; the yoke's right horn only crosses its edge at full roll).
- **Plate:** `HullCream` 11 W x 11 H, corner r 1.5, 0.4 thick. Baked Ink: **RANGE** (cap 1.4) along the top; **FAR** (cap
  1.6) upper left at -35 degrees from the knob, **NEAR** upper right at +35 degrees; a short Ink tick at each. Knob centre
  1.5 below the plate centre. Socket `Knob` there, +Z out.
- **Knob:** a 60s "chicken-head" pointer knob at 1.5x: `ChromeTrim` skirt r 2.6 x 0.8, and a **`HiVisYellow`** pointer body
  6 long x 2.2 wide x 2.6 tall, tapered to a blunt point at the +X end, with an `Ink` line 0.4 wide along its top to the
  point. Pivot = skirt base centre. **Rotation about local Z: FAR = +35 degrees (pointing to the pilot's upper left), NEAR =
  -35 degrees.** A click sound on turn (`SFX_ButtonPress` is fine).
- Use target: the knob (anyone, F4.6). Tris 300 + 200. No collision.

## 5. Warning lamps: the threat bar on the glare shield

**Purpose:** ROCK (a threat within 8 s) and COLLISION (3 s, with the klaxon), plus where the nearest threat comes from.
Read by the pilot while looking out of the window, and by the crew from behind the seat, in colour and in grey.

### `SM_FlightDeck_ThreatBar` (housing)

**Mount:** new console socket **`ThreatBar`** at deck **(-8, -27, 106)**, deck axes: on the glare shield top, its front
edge right behind the Hull Cream lip, centred 27 cm right of the centre line.
**Pivot:** the centre of the housing's front bottom edge. **Profile (XZ, extruded 36 cm along Y):** bottom from (0, 0) to
(6, 0); the face leaning back **40 degrees**, from (0, 0) up to (5.4, 6.4); a flat top back to (6, 6.4); back face down.
- Housing `PanelSlate`, bevel 0.5. A 0.7 cm `ChromeTrim` bezel round the face.
- **Face** `Ink`, 34 W x 7 H (inside the bezel), like the hull board: the darkest value, so a lit lens is the brightest
  thing. Lens seats are flush; the lenses sit 0.3 proud.
- Sightline (checked in the render): from `PilotEye` the bar's top is about 6 degrees below level; it hides at most the
  bottom 3 degrees of the windshield, right of centre, and nothing of the docking reticle ring.

**Face layout** (u = cm to the pilot's right of the face centre, v = up the face; sockets on the face, +Z out of it,
+X = "up" for the lamps and = the pointing direction for the arrows):

| Socket | (u, v) | Lens | Its +X points |
| --- | --- | --- | --- |
| `Arrow_Left` (Should) | (-14.5, 0) | arrow | to the pilot's right (inward) |
| `Lamp_Rock` | (-7.5, 0) | ROCK annunciator | up the face |
| `Lamp_Collision` | (+1.5, 0) | COLLISION triangle | up the face |
| `Arrow_High` (Should) | (+9.5, +1.9) | arrow | down the face (inward) |
| `Arrow_Low` (Should) | (+9.5, -1.9) | arrow | up the face (inward) |
| `Arrow_Right` (Should) | (+14.5, 0) | arrow | to the pilot's left (inward) |

Tris 500 (housing). One UCX box round the housing (a thrown cup stops against it).

### The lenses (sibling pairs, same pivot at the seat centre, show one)

| Mesh | Shape | Off (`_Off`) | On (`_On`, `MI_Palette_Lamp`) | Tris |
| --- | --- | --- | --- | --- |
| `SM_FlightDeck_RockLamp_*` | Rounded rectangle 8 W x 4.5 H, corner r 0.8, 1.2 thick, bevel 0.3, with a bold **ROCK** legend (cap 2.0) 2 mm proud | lens `PanelSlate`, legend `HullCream` | lens **`ShuttleOrange_Glow`**, legend `Ink` | 120 each |
| `SM_FlightDeck_CollisionLamp_*` | Rounded triangle side 6, corners r 0.4, 1.2 thick, pointing up, with a **"!"** (cap 2.6) 2 mm proud | lens **`Ink`** (it blinks: a dead bulb), "!" `PanelSlate` | lens **`HazardRed_Glow`**, "!" `Ink` | 100 each |
| `SM_FlightDeck_ThreatArrow_*` (Should) | A notched arrowhead 3.0 W x 2.6 L pointing +X (the sketch's shape), 1.0 thick, bevel 0.3. One pair, used on all four sockets | `PanelSlate` | **`ShuttleOrange_Glow`** | 40 each |

Legends are separate non-glow faces (the FlightDeck lamp rule). Every lamp pairs its hue with a shape and a value flip:
ROCK = a word on an orange box, COLLISION = a red triangle with "!", arrows = position on the bar.

### How they behave (gameplay-coder)

| Lamp | When | Look |
| --- | --- | --- |
| ROCK | any threat at 8 s or less (F4.6) | steady on |
| COLLISION | any threat at 3 s or less | **1 Hz: 0.7 s on, 0.3 s off**, the on-phase starting on the klaxon's "OOO" (both loop at 1.0 s) |
| Arrows (Should) | while ROCK is on | the side of the nearest threat's approach in the ship's frame: LEFT or RIGHT by its sideways direction, HIGH or LOW by its vertical direction when that is more than 30 degrees off level; at most one of LEFT / RIGHT and one of HIGH / LOW lit. Steady |
| All | antenna Broken, or the ship unpowered | off |

Only red blinks (ArtStyle "Blinking"). A dodge that clears the path turns everything off at once: the silence is the
pilot's "it worked".

### Klaxon horn (Could): `SM_FlightDeck_Klaxon`

A 60s "ah-oo-gah" horn: a `ChromeTrim` flared bell (mouth r 7, 20 long) on a `PanelSlate` motor can (r 4 x 8), on a slate
L-bracket. Pivot at the bracket's wall face, +X out of the wall. Placed by editor-operator on the nose bulkhead's cabin
face at about deck (+50, -150, 175), bell toward the cabin and turned 20 degrees inward: right of the windshield frame,
seen from the cabin door. The klaxon sound plays from it (from the `ThreatBar` socket if it is not built). Tris 500. No
collision.

## 6. Sounds (placeholders in `Tools/Audio/synth_sfx.py`)

Synthesized like the rest of the kit (no samples): cheery and cartoony, never horror. Names go in the `SOUNDS` table as
`SFX_<Name>.wav`; attenuation with the existing `ATT_SFX_Small / _Medium / _Large`. "Who" is the code that plays it.

| Sound | Length | What it is | Where, attenuation | Who |
| --- | --- | --- | --- | --- |
| `RockKlaxon` | 1.0 s loop | The cheery two-tone **"ah-OOO-gah"**: two slightly detuned saws through a reed-like band-pass (about 600 Hz); "ah" glides 220 to 330 Hz over 0.25 s, "OOO" holds 0.35 s, "gah" drops to 260 Hz with a growl for 0.25 s, 0.15 s gap. Comic, a major sixth, not a siren | Klaxon horn (or `ThreatBar`), Large: the whole cabin hears it | gameplay-coder, loops while COLLISION is on, stops at once (0.1 s release) |
| `RockHitLight` | 0.9 s | **"CLANG"**: a hull plate struck from outside: thump 90 to 60 Hz, struck-metal modes (about 310, 523, 811, 1,240 Hz, 0.3-0.6 s decays), then 5 small rattles over 0.3 s | The zone's hole point, Large | gameplay-coder (`MulticastRockHit`) |
| `RockHitHeavy` | 2.0 s | **"KA-RUNCH" plus a bell**: a 55 Hz boom, three overlapping crumple bursts (saturated noise, 800-2,500 Hz band) over 0.35 s, then at 0.45 s one bright ship's-bell "ding" (E6 partials, 1.2 s ring) and a debris rattle | Hole point, Large | gameplay-coder |
| `RockGlance` | 0.7 s | Glancing blow: a grinding scrape (noise through a resonant band sliding 1,800 to 700 Hz) and gravel ticks; no boom | Hole point, Large | gameplay-coder (the invulnerable "glancing blow") |
| `RockShatter` | 0.6 s | Gravel burst and a stony crack, layered on `RockHitLight` when a small rock breaks | Hole point, Large | gameplay-coder |
| `RockWhoosh` | 0.9 s | Near miss: band-passed noise swelling 300 to 1,500 Hz and falling to 400 Hz (a doppler dip at the pass), a 40 Hz rumble under it. Gain by size: small 0.6, medium 0.8, large 1.0 | A one-shot 6 m outside the hull on the rock's side at cabin-middle height, so it pans; Large | gameplay-coder (`MulticastNearMiss`) |
| `JunkSplat` | 0.5 s | A soft wet "splat" (low-passed noise slap, 150 Hz thump) and two hollow plastic tray clicks | Windshield centre, Medium | gameplay-coder |
| `ScopePing` | 0.35 s | A soft sonar "pip": 1,100 Hz sine, 2 ms attack, 0.3 s decay, quiet | The scope, Small (the spotter's spot has its own sound) | gameplay-coder, once a turn as the sweep passes ahead; Should: a second higher pip (1,600 Hz) when the sweep paints a threat |
| `ScopeStatic` | 2.0 s loop | Crackling static: noise band-passed 1-5 kHz with about 15 random pops a second | The scope, Small; volume = `Static` | gameplay-coder |
| `RockCaution` (Should) | 0.6 s | A soft two-note "bing-bong" (vibraphone, a fourth apart), quieter than `PAChime` | `ThreatBar`, Medium | gameplay-coder, when ROCK first lights; not again within 4 s |
| PA line | - | `PAChime` (exists) then Gibby's line as a subtitle until there is a voice: **"Folks, Gibby here! We're now passing through a scenic asteroid area. Keep those seat belts snug, elbows in, and enjoy the view!"** | PA, 2D | gameplay-coder (the field-entry PA line, F4c) |

Mix: the klaxon and Heavy hit are the loudest; the ping and static are the quietest and local to the scope. Nothing
loops except the klaxon and the static.

## 7. Swatches, materials and the palette

**New palette cells** (append to `SW` in this order; never reorder; `Palette.csv` and both palette PNGs):

| Cell | Name | Hex | U, V | Roughness | Metal | Emissive | Role |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 24 | `RockDust` | `#71675B` (was `#9C8E7E`, then `#7B7063`) | 0.0625, 0.875 | 0.8 | 0 | 0 | Asteroid body |
| 25 | `RockShadow` | `#3B332C` (was `#54493F`, then `#413830`) | 0.1875, 0.875 | 0.8 | 0 | 0 | Asteroid craters and clefts |
| 26 | `ScopeAmber_Glow` | `#FFA530` | 0.3125, 0.875 | 0.5 | 0 | 1 | Radar scope phosphor; screen materials only, never a mesh lamp |

Cell 26 is in the palette so the swatch sheet and `Palette.csv` stay the one source; `M_RadarScope` reads its hex as a
vector default (the CRT pattern).

**Other swatches used:** `StationPanel` (fracture faces, dust puffs), `PanelSlate`, `Ink`, `ChromeTrim`, `HullCream`,
`Regolith` (tape), `Starlight` (streaks, rim colour). Reserved, meaning only: `HazardRed_Glow` (COLLISION: danger),
`HiVisYellow` (the range knob: use this). `ShuttleOrange_Glow`: ROCK and the arrows (caution). Not used: Go Green, Signal
Blue (nothing here is safe or an objective).

**Materials:** `MI_Palette_Rock` (the `RimLight` switch on `M_Toon_Master`, section 1); `M_RadarScope` (section 4.3); lit
lenses on `MI_Palette_Lamp`. Nothing else new.

## 8. Pass tests

### 8.1 Silhouettes at distance (pipeline-artist renders, art-director reviews; then once in PIE)

- **Radius rule:** the script prints min / mean / max vertex radius over r for all nine rocks: min at least 0.85, max at
  most 1.10, mean 0.92-1.02, at least 3 vertices at 1.00 or more.
- **Solid silhouettes:** each rock as a solid Ink shape on Hull Cream from six directions (+-X, +-Y, +-Z): every view is
  irregular with at least two corners sharper than 90 degrees; no view reads as a circle, a box or a crate; the three
  variants of a size are told apart from any one view.
- **Distance sheet** (Blender, then PIE through the windshield from `PilotEye`, 90 degree horizontal FOV, 1920 x 1080):
  small at 60 and 120 m, medium at 150 and 300 m, large at 300 and 900 m; each on Deep Space, on a pale card (Earth Sky)
  and on a Mars-dust card. **Pass in grey:** along at least 75 % of its outline the rock differs from the background by
  40 grey levels or more (rim on the dark card, body on the pale one); at 20 px or larger it shows at least two facet
  tones.
- **Hazard vs scenery** (PIE, field core, grey): the hazard rocks show the rim and the decor rocks do not; a tester who has
  read one line of rules ("rimmed rocks can hit you") picks out the hazards in five screenshots.
- **Spin:** a 2 s capture of a medium rock tumbling at 20 deg/s: dark crater facets visibly come and go.
- **Junk:** tray, tape and foil spinning at 20 m read as tray, tape loops and foil in grey; no see-through faces.
- **Exposure (editor-operator):** through the windshield at the deck's exposure, a `RockDust` facet facing the exterior
  sun reads 150-215 grey, never clipped white. If it clips, lower the exterior sun or keep the deck's exposure range
  narrow (`FlightDeck_Brief.md` notes); report before touching the rock material.

### 8.2 Readability on the scope (PIE)

From `PilotEye` (level and -8 degrees) and from a crew member standing behind the seat (eye at deck (-160, -40, 160)):
- Small, medium and large blips are told apart; the junk ring reads hollow; the dart, both rings and the lane dashes
  read; up and down ticks show on a medium blip.
- Threat brackets are found within a second (blinking and steady).
- **The throttle grip at idle, cruise and full covers no part of the screen above the dart's line and never the dart.**
- Grey: a freshly painted blip is at least 120 levels above the screen face; a blip at the end of its turn still at least
  30 above.
- Hue: a fresh, non-hot blip's core reads amber: R at least 200, G 140-185, B at most 110 (not white, not orange); hot
  marks read at least 30 grey above it (Review 1). Hot marks
  may be white. Same while the pilot looks at a bright planet.
- Dented: snow visible, real blips still findable. Broken: real blips can't be found among the ghosts; brackets and the
  bar are dark.
- The `NavScopeTest` pattern: arrow up the screen, dot at the pilot's upper left.

### 8.3 The lamp test (editor-operator, PIE, `MI_Palette_Lamp`, at the deck's exposure and again looking at a bright planet)

- ROCK and lit arrows: centre pixel R highest, G 90-180, B under 100 (the F3 `_Dent` numbers, same cell).
- COLLISION: R highest, G and B under 110.
- No lit lens with two channels at 250 or more.
- **Grey:** lit minus off at least 60 levels on the lens pixels, for COLLISION (against its Ink off frame), ROCK and the
  arrows (against Panel Slate).
- COLLISION's blink is 0.7 / 0.3 s and in step with the klaxon; nothing on the deck blinks faster than 3 Hz.
- From the cabin door (about 6 m): the COLLISION blink is seen over the pilot's shoulder.
- Shots in colour and grey, the readings in the report.

## 9. Build plan for pipeline-artist

1. **Palette:** append cells 24-26 (section 7) to `SW` in `build_first_playable.py`. Append only.
2. **New section "10. ASTEROID FIELD"** (`SECTION = 'AsteroidField'`, `--only AsteroidField`) after section 9:
   - Rocks: a seeded builder (seed per mesh name, so a rebuild is byte-stable): start from a convex hull of 8-24 points on
     a sphere of radius r with radial jitter inside the 0.85-1.10 band, pull 2-4 vertices out to 1.00-1.10 r as points,
     then cut the craters / cleft / notch by pushing facet groups in (never below 0.85 r). Flat shading (no smooth
     groups), facet swatches per section 1, print the radius check. No UCX, no sockets.
   - `SM_FX_RockChunk`, `_Dark`.
   - `SM_FlightDeck_RadarScope` (two material slots: 0 `MI_Palette`, 1 `M_RadarScope`, like `SM_Ctrl_CRT`).
   - `SM_FlightDeck_ThreatBar` with its six sockets; the three lens pairs.
   - Should: `SM_FlightDeck_RadarKnobPlate` (socket `Knob`), `SM_FlightDeck_RadarKnob`. Could: `SM_FlightDeck_Klaxon`.
3. **Section 8 changes (flight deck):** add console sockets **`ThreatBar`** (-0.08, -0.27, 1.06, deck axes) and
   **`RadarKnob`** (hood face y -0.22, z 0.91, panel frame) to `SM_FlightDeck_Console` (no geometry change), and shorten
   `SM_FlightDeck_ThrottleLever`'s shafts to 0.16 m. Export only these two FlightDeck FBX (restore the section's other FBX
   and renders to their previous bytes, as in the F3 round 3 fix). gameplay-coder adds matching fallback transforms in
   `FlightDeckConsole.cpp`.
4. **Textures:** `Art/FirstPlayable/build_radar_textures.py` (Pillow) writes the five `T_RadarScope_*` PNGs to
   `Textures/Radar/`.
5. **Import set `--set AsteroidField`** in `import_to_unreal.py`:
   - meshes: the nine rocks, two chunks, the scope, the bar, three lens pairs, the knob pair, the klaxon, plus
     `SM_FlightDeck_Console` and `SM_FlightDeck_ThrottleLever` (re-import);
   - the palette textures (cells 24-26: add the set to the `PALETTE` condition);
   - the `RimLight` switch on `M_Toon_Master` (add it if missing, without touching the rest of the graph, like
     `ExposureCompensate`); `MI_Palette_Rock`; `M_RadarScope`;
   - slot 0 of every `SM_Asteroid_*` to `MI_Palette_Rock`; slot 1 of the scope to `M_RadarScope`; `LAMPS` +=
     `SM_FlightDeck_RockLamp_On`, `SM_FlightDeck_CollisionLamp_On`, `SM_FlightDeck_ThreatArrow_On`;
   - the five textures with the settings in section 4.3; socket scale and roll fixed as usual;
   - report `import_report_AsteroidField.txt`.
6. **Sounds:** the ten new entries in section 6 in `synth_sfx.py`'s `SOUNDS` table (slot column: the "Who" cell), run it,
   the Audio README regenerates.
7. **Renders** (all preview stand-ins never exported):
   - `Renders/15_AsteroidField.png` + `_Gray`: the nine rocks 3/4 lit at a common scale and each at its own; the six-view
     silhouette sheet; the distance sheet on the three cards (with a rim stand-in: a Starlight Fresnel emission in the
     preview material); the chunk meshes; one frozen `NS_RockShatter` built from chunks; the three junk meshes at three
     tumble angles each.
   - `Renders/16_RadarScope.png` + `_Gray`: the scope face-on with a preview picture (use `AsteroidField_Sketch.png`'s
     intact and broken discs as the screen image), the scope 3/4; the threat bar all off, ROCK only, ROCK + COLLISION + LEFT
     + LOW; the knob at FAR and NEAR; the klaxon; the console 3/4 with everything placed.
   - `Renders/17_RadarScope_PilotEye.png` + `_Gray`: `PilotEye`, 90 degree horizontal FOV, 16:9, level and -8 degrees, with
     the throttle at idle, cruise and full; the threat bar lit against a starfield card in the windshield; one shot from the
     standing crew eye behind the seat.
8. **README** section "Asteroid field and radar" (assets, pivots, radii, sockets, sibling pairs, materials, the RT
   contract in section 4.3, departures), then art-director reviews the renders before editor-operator places anything.

**Budgets:** rocks as listed (the whole field drawn: 88 hazards about 5,000 tris, 150 decor about 19,000, all ISM, no
shadows). Scope 600, bar 500, lenses 120 / 100 / 40, knob 300 + 200, klaxon 500, chunks 12. The deck stays under its
18,000.

## 10. Notes for the other agents (not pipeline-artist's work)

- **physics-netcode:** the rock names are the ones `AAsteroidFieldActor` already uses (`SM_Asteroid_<Size>_01..03`); pick
  the variant from the field's seeded stream. **Scale 1 = hit radius** (150 / 400 / 1,000 cm): scale by hit radius over
  authored radius, not by the mesh bounds (section 1). Pivot = centre, bounds at most 1.1 r. One ISM per mesh (nine hazard, three decor); hazard ISMs keep the mesh's
  `MI_Palette_Rock`, decor ISMs override to `MI_Palette` and scale 0.8-4.0. Junk in flight: `JunkMeshes` = the F3 `SM_Zone_Junk_*`
  (not `SM_SpaceJunk_*`), offset by minus their bounds origin, scale 1, override `MI_Palette_Rock`, tumble 90-180 deg/s. `NS_RockShatter` at the contact point in the
  exterior frame (`User.Chunks` 12 shatter, 4 bounce). Shrink far rocks to keep their apparent size if they are pulled
  inside the starfield sphere. Until the meshes exist, the grey placeholder spheres are fine.
- **gameplay-coder:** the scope contract in sections 4.3-4.5 (RT 256, R = intensity, G = hot, the dart at (128, 177),
  5.08 m per pixel on FAR, `SweepAngle` in turns, `Static` 0 / 0.25 / 1.0, the `NavScopeTest` pattern); a MID of
  `M_RadarScope` on slot 1 of `SM_FlightDeck_RadarScope` in `RadarSlotPlate`; the bar and its lenses as console components
  at `ThreatBar` and its six sockets; lamp timing and the klaxon in section 5; the knob at `RadarKnob` (FAR +35, NEAR -35
  degrees about local Z); the sound slots in section 6; fallback transforms for the two new console sockets.
- **editor-operator:** `NS_RockShatter` and `NS_FieldDust` from section 2 (the F3 conventions: CPU, fixed bounds, no
  lights, mesh renderer, Scalability Low halves the rates); the klaxon on the nose wall; the exposure check in 8.1; the
  scope checks in 8.2; the lamp test in 8.3; tune `RimStrength` and the scope's `Brightness` once each. Screenshots for
  art-director: the field core from `PilotEye` (colour and grey), a rock passing close, the scope intact / dented / broken,
  the threat bar off, ROCK, COLLISION on and off frames.

## The joke

The promise: a gleaming chrome radar scope, a proper 60s annunciator bar, a cheerful Gibby announcing "a scenic asteroid
area". The reality, small and never on a lamp, the screen or a control: **"ROCKS MAY BE CLOSER THAN THEY APPEAR"** taped
to the scope (true: the picture is 1.5 s old), the klaxon that sounds like a cartoon car horn, a Heavy hit that ends in a
cheery bell, and the airline's own meal tray coming at the windshield. The scope card replaces the "ON ORDER" plates
(both instruments have now arrived), so the flight deck stays at six gags.

## What to avoid

- Modern sci-fi on the scope: no hologram, no vector-glow UI, no grid of glowing lines, no numbers or text on the
  picture, no black glass housing.
- Smooth, round or symmetrical rocks; realistic rock textures, noise, craters as decals; dust or glow sprites.
- A rim on decor rocks, or a hazard rock without one.
- Green anywhere in the scope or the threat bar; Hi-Vis on anything but the knob; red on anything but COLLISION.
- Outward-pointing direction arrows; a blinking orange lamp; any blink above 3 Hz.
- Legends that glow; lamps that only change hue.
- Anything on the glare shield taller than the bar, or in the middle of the windshield.

## Clashes with `Docs/ArtStyle.md` and the plan (and how this brief settles them)

1. **Plan F4.6 / F4.12: "lamps on the hood by the scope", "four small arrow lamps round the scope".** Moved to the glare
   shield bar (call 2): the pilot is looking out, the hood row is full, the lip hides the slot's top and the throttle its
   bottom. Same lamps, same logic.
2. **"Emissive is for signals only."** The rock rim glows; it is the hazard's signal (decor has none). Written into
   ArtStyle with the new `RimLight` switch.
3. **`ShuttleOrange_Glow`: "never on a lamp that means anything else".** Its role widens to "caution" (damage held, and the
   ROCK and direction lamps). Same warning order.
4. **"Only red lamps blink."** Kept. The scope's 2 Hz threat brackets are marks on a screen, not lamps.
5. **The existing CRT glows Go Green** (`M_CRT_Screen` default `ScreenGlow`, from the first kit). Every CRT is amber now:
   pipeline-artist changes that default to `ScopeAmber_Glow` in the next kit pass (low priority; nothing on the flight deck
   uses `SM_Ctrl_CRT`).
6. **FlightDeck brief: "the windshield takes the whole upper view".** The threat bar hides at most the bottom 3 degrees of
   the windshield, right of centre, clear of the reticle. Accepted for the warning's sake.
7. **FlightDeck brief, throttle shafts 24 cm.** Now 16 cm (call 7).
8. **Gag cap (six on the deck).** Holds: the scope card replaces the retired ON ORDER plates.

## Open questions

Recorded in `Docs/ArtStyle.md` "Open questions for Jake" 13 and 14: the F4 calls above (amber scope, the glare-shield bar,
the rock rim) for Jake to overrule if he wants, and Gibby's PA voice (a subtitle and the chime until decided). None blocks
the build.

## Review 1: in-game shots (art-director, 17 Dec 2026)

Shots: `Saved/Shots/F4/` (F2_collision, F2_pa_subtitle, C1_scopetest, C1_bar_a/b/c, C2_dented, C2_broken, C3_junk, L1_core,
r0_*). Settled before this review: the radius rule beats "two corners under 90 degrees"; the shatter FX is a code bug
(not reviewed). Values above in this brief are already updated to these rulings.

### What passes

- **Threat bar:** colour and grey (ROCK 170/75, COLLISION 135/22-50, arrow 185/54 on/off), shapes, legends, arrow
  direction, dark when the antenna is Broken. Seen well from behind the seat.
- **Scope:** `NavScopeTest` (arrow up, dot upper left), graticule, dart, lane dashes, sweep, glint, threat brackets found
  at once, the Broken picture (busy and useless), `Brightness` 1.0 (fresh blips about 195 grey on a 16-25 face; the
  184,123,33 reading is a part-faded blip). The card and the knob read. **779 tris accepted** (budget now 800).
- **HUD panels:** the Next step panel (Signal Blue diamond, Hi-Vis key caps exactly `#FFC93C`, Ink panel), the use
  prompt, the Shuttle Orange warning prompt, the PA subtitle's look and voice. Their **places** need fix 4.
- **Junk on the glass** (C3) reads as the tray.

### Fixes

**Must-fix (in this order; re-shoot F2_collision, L1_core, C1_bar_b, C2_dented, C2_broken, F2_pa_subtitle after):**

1. **Windshield veil (editor-operator).** Space reads warm brown (about 55, 43, 22, grey 45) on every pane since F1;
   the window frame beside it reads 5, 5, 4. Check: in PIE hide the `SM_FlightDeck_WindshieldGlass` component and sample
   five empty-space pixels in the centre pane. If blue is then the highest channel, set `M_Windshield_Glass` scalar
   **`OpacityBase` 0.06 -> 0.0** (`OpacityGlint` stays 0.30) and save. If space stays brown with the glass hidden, change
   nothing and report the readings. Pass: empty space through the centre pane has blue highest, grey 10-35.
   pipeline-artist: the default for `OpacityBase` in `import_to_unreal.py` (`g_o0`) 0.06 -> 0.0, so a re-import keeps it.
2. **Rock cells (pipeline-artist, then editor-operator imports).** `build_first_playable.py` `SW` and `Palette.csv`:
   cell 24 `RockDust` **`9C8E7E` -> `7B7063`**, cell 25 `RockShadow` **`54493F` -> `413830`** (the old colours at 0.6 x
   their linear value). Roughness, metal and emissive unchanged. Rebuild `T_Palette_BaseColor.png` (only cells 24-25 may
   differ: diff it), no mesh rebuild. editor-operator re-imports the palette textures (`--set AsteroidField`).
   Pass (after fix 1, field core, client at `PilotEye`, grey): sunlit `RockDust` facets 150-215 with none above 230;
   shade-side facets 60-120; any rock 20 px or larger shows two facet tones. If sunlit is still above 215 use
   `71675B` / `3B332C` (0.5 x); if below 150 use `85786B` / `463D34` (0.7 x). Never outside that range: report instead.
3. **Rim (editor-operator, after 1-2).** `MI_Palette_Rock` `RimStrength` stays **0.6** for the measurement. Pass: on a
   hazard rock 20 px or larger, the outline facets on its shade side read at least 60 grey above the space behind and 40
   above the rock's own shade facets, and no rim facet reaches 245. Band too weak: **0.9**. Clipping: **0.45**. One value.
   Then five grey shots of the field core: the large decor rocks show no band, the hazards do (brief 8.1).
4. **Seated pilot HUD (gameplay-coder, `ToTheMoonHUD.cpp`; ArtStyle "HUD placement for the seated pilot").** From the
   seat the pilot panel covers the scope's lower left and the dart, the PA subtitle stacks on it over the course ball and
   scope, the "Leave the pilot seat" prompt covers the ROCK lamp and the left arrow, and a notice (C2 "Antenna Broken")
   lands on the threat bar exactly when it matters.
   - a. `DrawPilotPanel`: left edge at **0.015 x ClipX** (CentreX = 0.015 x ClipX + panel width / 2), bottom **0.97 x
     ClipY** (as now), panel at most **0.36 x ClipX** wide: wrap each line at its `"  |  "` separators to fit (for example
     "PILOT | AUTO ON | throttle 50%" / "120 m/s | fuel 57% | hull 100%"); shrink the scale only if one segment still
     doesn't fit (the existing floor stays). **Lines left-aligned** (a left-align option on `HudDrawPanel`). The panel's
     right edge then stays left of the course ball (which starts at about 0.39 x ClipX at 4:3 and 0.42 at 16:9).
   - b. `DrawPASubtitle`, for everyone: the **top stack**, TopY = the Next step panel's bottom + **0.012 x ClipY**
     (0.02 x ClipY when there is no Next step panel), centred, wrap width **0.6 x ClipX** (was 0.75).
   - c. `DrawNotice`, only while the local player is the seated pilot: TopY = the bottom of the top stack (Next step,
     then the subtitle if shown) + 0.012 x ClipY, wrap 0.6 x ClipX. Off the seat it stays under the crosshair.
   - d. `DrawUsePrompt`: while the local player is seated in a pilot seat and the focus actor is that seat (the "Leave
     the pilot seat" fallback), draw nothing. Real targets (AUTO button, range knob) still prompt at 0.55 x ClipY.
   - e. The debug lines start under the whole top stack.
   Pass (editor-operator, default seated view, client at 649 x 540 and one 1920 x 1080 shot): no panel pixel on the
   scope bezel, the course ball or the threat bar, with the PA line and a damage notice showing.
5. **Scope snow (editor-operator, `M_RadarScope` Custom node).** Dented (`Static` 0.25) fills the whole face with amber
   mottle: blips and the bracket can't be found (brief: "snow visible, real blips still findable"). In `float I = ...`
   replace `Static * Snow` with **`Static * Snow * step(1.0 - 0.6 * Static, Snow)`** (about 15 % of blocks light at
   Dented, 60 % at Broken). pipeline-artist copies the line into the README's HLSL. Pass: Dented, at least 75 % of the
   empty face within 15 grey of the intact face, and blips, brackets and lane dashes found in one shot; Broken looks as now.
6. **Scope blip core (editor-operator, same node).** `(I - 0.85) / 0.15 * 0.6` -> **`* 0.3`**. Fresh blips read pale
   cream (227, 193, 132) now, too near the white threat marks. Pass: a fresh non-hot blip core R at least 200, G 140-185,
   B at most 110; hot marks at least 30 grey above it. If G is still above 185, use 0.2.

**Later:**

7. **Bracket gap (gameplay-coder, `URadarScopeComponent`).** Bracket box = blip diameter + 12 RT px (small 18, medium 21,
   large 26), stroke unchanged: at 20 px round a 14 px large blip the steady white bracket merges with the white blip.
8. **Overlapping marks (gameplay-coder).** Draw RT marks with max blending (or lane dashes first, blips overwriting R), so
   a blip on a lane dash doesn't sum up into the hot core.
9. **Pilot panel (gameplay-coder).** Show the key lines (W/S, Shift/Ctrl, E) for 12 s after sitting down and 6 s after
   each AUTO toggle, otherwise only the status lines and "[Space] leave the seat". Status line in Hull Cream
   (`HudCream`), not Go Green: Go Green means safe/done and the line also carries hull damage; the lit AUTO cap says
   "AUTO on".
10. **Prompt copy (gameplay-coder, check with game-designer).** The READY button prompt "Ready to launch (hold)" starts
    pre-flight per the Next step line: "Ready for pre-flight (hold)". "Launch with 5 unsigned (3 s)" is a skip warning:
    Shuttle Orange through `GetUseWarningFor`, like the 0/4-crates warning.
11. **Junk in flight (editor-operator).** No shot shows a tray, tape or foil flying: one shot at 20-60 m from `PilotEye`,
    colour and grey (8.1 "Junk").
12. **Stars vs small rocks (check after 1-3).** A small rock at 120 m (about 8 px at 1080p) must differ from a star in grey;
    if it doesn't, art-director rules on the starfield then. Nothing to change now.
