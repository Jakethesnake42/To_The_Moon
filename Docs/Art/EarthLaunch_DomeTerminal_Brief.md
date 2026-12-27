# Art brief: Gibby Field (Earth boarding station), the climb to space, and the glass dome terminal

**For:** pipeline-artist (models, materials, the sky and cloud materials), editor-operator (placement, the lighting rig,
the DOCK camera check). **From:** Claude, 18 Dec 2026, while Jake was away (art-director to review and own; change any
call). **Specs:** `Docs/EarthLaunch_Plan.md` (stages E1-E6) and `Docs/DomeTerminal_Plan.md` (stages T1-T4).
**Style:** `Docs/ArtStyle.md`, especially "Earth launch and the dome terminal", the Launch base and Orbit station
palettes, the lamp rules and "Material and shader rules".

**Kit conventions** (as `Docs/Art/ShipLayout_Brief.md` and `Docs/Art/Docking_Brief.md`): one `MI_Palette` slot; glass on
slot 1 (`M_Windshield_Glass`); Blender metres, +Z up; sibling meshes for lamp states; sockets on the meshes. New palette
cells: 28 `Tarmac`, 29 `Fir`, 30 `Canopy` (see ArtStyle).

## Concept renders

These are quick three.js renders made to fix the layout and the mood, not final models. The ship in them is a stand-in.

| Sheet | Shows |
| --- | --- |
| `EarthLaunch_Field_Concept.png` (+ `_Gray`) | Gibby Field from the apron: the ship tail-in at the gate, the boomerang terminal and its starburst pylon, the blue taxi line, trees and hills, the water tower, a sunny sky |
| `EarthLaunch_Ascent_Concept.png` (+ `_Gray`) | The four beats: takeoff roll, rotate and climb over the cloud deck, the cloud punch white-out, above the sky with the curve of Earth and the Sunset Haze band |
| `DomeTerminal_Exterior_Concept.png` (+ `_Gray`) | The ship backed into the collar, the glass barrel-vault gangway, the geodesic dome on the saucer, spire and starburst, the boomerang sign, Earth |
| `DomeTerminal_Interior_Concept.png` (+ `_Gray`) | Under the dome: the walnut and chrome info pylon with flip boards and the atom, the teal ring floor with boomerangs, egg chairs, arches, Earth over the glass, PANE 14 |

**Re-render:** serve the repo's `Docs/Art/` folder next to a `node_modules/three` (three@0.170) and open
`earth_launch_concepts.html?view=field|ascent-roll|ascent-climb|ascent-punch|ascent-space|dome|domein&w=1600&h=900`
in Chromium (headless works with SwiftShader); `earth_launch_concepts_caption.py` adds the title bars and the grey copies.

## Part A: Gibby Field

The look in one line: **a small 1960s Googie airfield on the first sunny day of the school holidays.**

| Asset | Must / Should | Tris (target) | Notes |
| --- | --- | --- | --- |
| `SM_Field_GateDeck` | Must | 3,000 | Raised deck at the hold floor's height, Station Panel top, teal canopy on four chrome posts with an orange fascia, stairs down to the apron. Room for today's gate kit: departure board, queue, BAG DROP, the client's pallets. Sockets for each |
| `SM_Field_Terminal` | Must | 4,000 | Long low box, Hull Cream walls, a dark glass front with chrome mullions, a boomerang roof (two orange slabs meeting low in the middle), a teal fascia. Not enterable |
| `SM_Field_Pylon` | Must | 800 | Tilted chrome pylon, GOPHER SPACELINES sign (teal, Ink letters on a cream panel), Starlight starburst on top (`MI_Palette_Sign`, it's lit) |
| `SM_Field_Tower` | Must | 1,500 | Cream shaft, saucer cab with dark glass and an orange cap, an antenna |
| `SM_Field_FuelTruck` | Must | 1,200 | Orange cab, cream tank, Ink tyres; the hose socket matches today's pump |
| `SM_Tree_Fir`, `SM_Tree_Lollipop` | Must | 60 each | Six-sided cone; icosahedron blob stretched 1.15 tall; Walnut trunks. Instanced, no collision, scale 0.8-1.7, random yaw |
| `SM_Field_Hill_01..04` | Must | 200 each | Huge flat-faceted mounds, Canopy at the base; fog does the rest |
| Tarmac kit (`SM_Field_Runway`, `_Taxiway`, `_Apron`) | Must | low | Tarmac boxes, Starlight centreline dashes, threshold piano keys, the runway number (27) |
| `SM_Field_TaxiLine` (spline mesh) | Must | low | Signal Blue dash with a diamond every fifth dash, a hair above the tarmac |
| `SM_Field_StopBar` + `_Clear` sibling | Must | 400 | A row of 11 lamps: Hazard Red (`MI_Palette_Lamp`), the clear sibling Go Green circles. A flashing triangle sign beside it |
| `SM_Field_EdgePost` + `_Down` sibling | Must | 40 | Hull Cream post with two Ink bands; the knocked-over sibling |
| Dressing | Should, pick three | | Windsock (orange), water tower with an orange band and a G, FOLLOW ME car, baggage tug, approach light row, a split-rail fence |
| `SM_CloudPuff_01..04` | Must (E5) | 300 each | White (Starlight-tinted) lumpy icosahedra squashed to 0.6 tall, flat-shaded. Used high in the field sky and as the cloud deck in the climb |
| Cloud sea on the Origin Earth | Must (E5) | | Flat white facets laid on the Origin Earth's day side (as in the ascent panel 4) |

**Lighting rig, "Launch base (Earth)":** one directional sun about 55 degrees up, colour toward Starlight (`#FFF6D8`),
soft shadows; sky light; sky gradient Earth Sky at the zenith to a pale horizon; exponential height fog in a pale Earth
Sky tint (start about 900 m). Everything in the field is Movable (it moves with the ground pose), so lighting is dynamic.
Save it as a preset.

**Pass test:** the field's grey copy reads as sky light, trees and ground mid, tarmac dark, the ship the brightest big
shape. The blue line reads from the pilot's eye at 15 m/s.

## Part B: the climb (E5)

- **Sky material:** one sky sphere material with three colour parameters (zenith, horizon band, horizon) and a star alpha.
  Keyframes: ground (Earth Sky, pale, pale), R+14 (Earth Sky, Sunset Haze, Earth Sky), R+24 (Deep Space, Nebula Violet,
  Sunset Haze band thin), cruise (Deep Space throughout as today).
- **The white-out:** a post-process material blend (white, up to 0.85) plus a cloud card shell round the ship's exterior.
  It must never cover the inside of the cabin (the crew watch the cargo fly through it).
- **The Origin Earth** (`Docs/MotionIllusion_Plan.md` 4.4): a faceted sphere in a mid blue with Canopy and grass land
  facets, the cloud sea, an Earth Sky rim glow.

## Part C: the dome terminal

The look in one line: **the 1964 World's Fair idea of a space airport, bought second hand by Gibby.**

| Asset | Must / Should | Tris (target) | Notes |
| --- | --- | --- | --- |
| `SM_Dome_Glass` | Must | 2,000 | 2-frequency icosphere hemisphere, r 15 m, squashed to 0.85 high. Slot 1 glass. One pane split out for PANE 14 |
| `SM_Dome_Ribs` | Must | 6,000 | Chrome Trim tubes on every edge, Panel Slate nodes |
| `SM_Dome_Cupola` | Must | 600 | Slate cupola, orange spire (9 m), Starlight starburst (lit) |
| `SM_Dome_Floor` | Must | 1,500 | Hull Cream, Cabin Teal ring (r 6-8.5 m), eight orange boomerangs on it, Station Panel rim |
| `SM_Dome_InfoPylon` | Must | 4,000 | Walnut base (octagon), chrome column, four-faced flip board (Ink cards, Starlight figures, never lit), atom on top (orange nucleus, three chrome orbits), PA horns. Sockets `Board_N/E/S/W` |
| `SM_Dome_EggChair` | Must | 500 | Egg shell on a chrome stem; orange and teal variants. Socket `Sit` |
| `SM_Dome_Arch` + `_Shutter` | Must | 800 | Orange parabolic arch with slate infill and a sign plate; the roll-down shutter (OPENING SOON!) |
| `SM_Dome_SputnikLamp` | Must | 300 | Starlight globe with chrome spikes, on a drop rod from a rib node; warm point light |
| `SM_Dome_Pane14` | Must | 20 | Plywood triangle, painted stars and a too-cheerful Sunset Haze planet, a tape strip, a plaque: PANE 14 ON BACKORDER. THANK YOU FOR YOUR PATIENCE. |
| `SM_Gangway_Vault` | Must | 2,500 | Half-cylinder glass vault over the 8 x 10 m berth deck, chrome hoops every 3 m, slate frames; slot 1 glass |
| `SM_Gangway_Gate1` | Must | 800 | Orange parabolic arch in the far rail, GATE 1 plate |
| `SM_Dock_Backboard` | Must | 50 | Panel Slate disc, 2.4 m, 1 m behind the standoff target on the gantry |
| `SM_Depot_FarModel` update | Must | | The approach model: the saucer with the dome on top, the spire, the gangway on the berth side |
| Depot backdrop | Must | | Starfield copy and an Origin Earth placed so it hangs over one side of the dome (tag `ShipExterior_Depot`) |

**Light:** the station sun (as in flight) plus six to eight sputnik lamps, warm. Earth through the glass is the big
light-value shape. **No plants.** **No Signal Blue** inside the dome (nothing there is a crew objective; the lounge rule).

**Pass tests:** from GATE 1 the pylon is the first thing the eye lands on, Earth the second; the dome's ribs read as a
grid against space in the grey copy; the DOCK camera target reads against the backboard at 35 m and 3 m.

## Review 1: E2 Gibby Field, renders 50_EarthField_Assets and 50_EarthField_Layout (art-director, 20 Dec 2026)

**Verdict: pass with three must-fixes (M1 to M3).** The field is right in one look: a sunny Googie airfield, Signal
Blue line and diamonds, boomerang terminal, saucer tower, starburst pylon, two tree shapes, faceted hills.

The grey pass test:

| Shape | Grey value | Verdict |
| --- | --- | --- |
| Ship | 255 | Pass: the brightest big shape |
| Tarmac | about 123 | Pass: the dark ground |
| Trees | about 117 | Pass: mid |
| Hills | about 142 | Pass: mid |
| Sky | about 207 | Light |
| Grass | about 192 | Light, close to the sky |

The grass is accepted: the hill band and the tree line separate ground from sky at every eye height, and the bright
grass is the "first day of school" mood. The blue line and diamonds read in colour from the pilot's eye. In grey they
are a light dash on the dark tarmac, which is also fine.

### The flags

- **(a) Grass: add a palette cell.** Append **31 `Grass` `#7FB069`**, roughness 0.8, not metallic (owner:
  pipeline-artist; added to ArtStyle). It is already the Launch base ground colour in ArtStyle. A separate ground
  material would be a second material to keep for one flat colour, so the kit's one-material rule wins.
- **(b) Landing gear: needed.** See the "Landing gear" addition below.
- **(c) Cell 27 held as a placeholder: OK.** Cells are appended, never reordered, so 28 to 30 need 27 to exist. It
  stays `SignalBlue_Lamp`, and **no mesh may use it** until the CREW OUT lens fails its lamp test.
- **(d) The "Clear" lamps read cyan: the cell is right; the render is wrong.** `GoGreen_Lamp` is the kit's only lit-go
  cell.
  - The preview clips: the clear lamps sample (84, 255, 255) and the red lamps (255, 147, 177), pink, the same clip as
    the stage 9 guard.
  - In the game, `MI_Palette_Lamp` keeps hue (ArtStyle, "Emissive lamps keep their hue").
  - Owner: editor-operator, after import. Check the stop bar in PIE at the hold-short line. The red lamps must read
    red, not pink. The clear lamps must read green, and must not read as Signal Blue beside the taxi line. If they do,
    report it; don't recolour them.
- **(e) Edge post at 43 tris against a 40 budget: OK.**

### Must-fix (pipeline-artist, before import)

- **M1. Roughness bands.** In `Palette.csv`, `Tarmac`, `Fir` and `Canopy` are 0.9. "Matte" is the 0.8 band, so set all
  three to 0.8 (and `Grass` too).
- **M2. The fuel truck's rear lamp bar is Hi-Vis.** The yellow bar across the top of the tank's rear face says "grab
  here" on a truck nobody grabs there. Make it `ShuttleOrange_Glow` (a marker lamp, steady) or `ChromeTrim`.
  - The Hi-Vis valve handle by the hose coupling stays: that is where the hand goes.
- **M3. Landing gear meshes,** as below.

### Nits (only if cheap)

- **N1.** The taxi line runs on up the runway past the line-up diamond. End it at the diamond; the runway centreline
  takes over from there.
- **N2.** The gate deck's Hi-Vis-and-Ink stripe on the apron-side edge is only right if that is where the ship's door
  ramp lands (moving machinery). If it is not, drop it.
- **N3.** No fog in the preview, so the far hills are as saturated as the near ones. The lighting rig's height fog
  (editor-operator) fixes this; nothing to change in the meshes.

### Addition: landing gear (M3)

**Purpose:** the ship stands on the apron, taxis and rolls (the plan steers the nose wheel and spins the wheels). The
belly sits about 2.0 m above the apron.

**Look:** a 1960s airliner's gear, sturdy and simple:
- chrome oleo legs;
- Ink tyres with chunky tread facets;
- Hull Cream hubs;
- Panel Slate gear doors hanging open beside each leg.

| Mesh | Build | Tris |
| --- | --- | --- |
| `SM_ShipExt_GearNose` | One leg: a `ChromeTrim` oleo (r 0.07, a thicker r 0.10 upper sleeve), an `Ink` scissor link, a fork for twin wheels, two `PanelSlate` doors 0.9 x 0.4. Under the cockpit, 1.5 m aft of the nose cone's base | 350 |
| `SM_ShipExt_GearMain` (used mirrored) | The nose leg's parts, sturdier (oleo r 0.10, sleeve r 0.14), a short axle beam for twin wheels, one door 1.2 x 0.6. At Y +-2.0 (inside the thruster pods at +-3.1, so they never clash), about 1 m aft of the ship's centre of mass (physics-netcode confirms), so it sits nose-light and can't tip onto the tail | 400 |
| `SM_ShipExt_GearWheel` | A 12-sided tyre, 0.70 m diameter on the nose and 0.90 m on the mains (one mesh, scaled), 0.25 wide; an `Ink` tyre and a `HullCream` hub disc with an `Ink` hub nut | 120 |

- **Pivots and sockets:**
  - Each leg's pivot is at its top hinge, so it can fold aft later.
  - Sockets `Axle_L` and `Axle_R` on each leg for the wheels, which spin about local Y.
  - The tyre bottoms sit exactly 2.0 m below the belly (read the belly Z from `SM_ShipExt_Hull`).
- **Collision:** none on the meshes; physics-netcode owns the wheel physics.
- **The joke (Should):** the left main's outer tyre is a mismatched whitewall car tyre: a `HullCream` ring on the
  sidewall, a hair smaller. It is cut-corner maintenance in palette, and visible from the gate deck.
- **Avoid:**
  - Hi-Vis (nothing here is grabbed);
  - hazard stripes on the legs;
  - greebles (pipes, actuators);
  - more than two wheels per leg.
- **Silhouette test:** from the gate deck, the ship reads as standing on three legs, with the nose leg plainly forward.
- **Open question for game-designer, not art:** do the gear retract after takeoff? The hinge pivots allow it, and the
  meshes don't decide it.

## Review 2 (in game): `Saved/Shots/EarthE1/` (art-director, 20 Dec 2026)

**Verdict: the field passes. There is one must-fix, the cockpit exposure.** The editor overview is the concept come true:
the orange boomerang roof, the starburst pylon, the two tree shapes, faceted hills fading pale in the fog, and the
Signal Blue line and diamond on dark tarmac.

### What passes

- **Stop bars (`e2_editor_stopbars`):** the lamps read true red and true green in game, not the preview's pink and cyan.
  The triangle signs read. **Flag (d) is closed.**
- **Landing gear (`e2_editor_gear`):** chrome legs, black tyres, cream hubs, twin wheels. The ship plainly stands on its
  legs. The speckle in that shot is editor lighting, not the art.
- **Gate deck (`e1_E_gate_deck`, `_deck2`):** the ship, the canopy, the tower and the trees all read. The exposure is
  right here, because the meter sees the sunlit field.
- **Grass as a flattened `Hill_04` over an invisible collision cube: accepted for now.** Flat facets are the rule for
  natural ground, and the faint big facet patches read as gentle terrain. The cube is physics, not art (physics-netcode:
  the gear rolls on the cube, not on the mesh).
  - Later (nit, pipeline-artist): find why the lit swatch rendered dark (likely the UVs miss cell 31, or the wrong
    material instance) and make a proper `SM_Field_Ground` on `Grass`.

### Must-fix

**M1. The cockpit view is blown out (editor-operator; gameplay-coder only if a code hook is needed).**

Through the windshield, the tarmac samples **227** grey. Its target is 95 to 130 (as from the deck), so the view is
about 2 EV hot. The cause is as you thought: auto exposure meters the dark cockpit (the space setting, about EV100 -4)
and opens up.

- **The sun is not the fix.** Auto exposure renormalises any sun intensity, so the ratio between the cabin and the field
  stays the same.
- **The fix is a fixed exposure while the ship is on the ground:**
  1. **Measure:** on the gate deck, looking at the ship and the field, run `ShowFlag.VisualizeHDR 1` and read "Average
     Scene EV100". Call it **E**.
  2. **Add an unbound post-process volume, `PPV_FieldExposure`, at Priority 10,** above `FD_CockpitExposure` and the
     cabin volumes. Exposure settings:
     - Metering Mode: Auto Exposure Histogram;
     - **Min EV100 = Max EV100 = E - 0.5** (in UE, a lower EV100 is a brighter picture; the 0.5 lifts the dim
       console a little);
     - Exposure Compensation 0;
     - Speed Up 3, Speed Down 1.
     Leave every other post-process setting off in this volume.
  3. **Blend Weight:**
     - 1 from MissionStart through taxi, takeoff and rotate;
     - ramp it to 0 over the cloud punch, where the white-out hides the change;
     - 0 in space, so the cabin's own exposure is untouched for the flight.
     If nothing drives Blend Weight by flight phase yet, that one hook is gameplay-coder's. Until then, editor-operator
     can test with the weight fixed at 1.
- **Check after (cockpit view, seated and standing):**

  | Surface | Target grey |
  | --- | --- |
  | Tarmac | 95 to 130 |
  | Grass | 150 to 200 |
  | Sky | 190 to 220, never 255 |
  | Hull Cream on the wing | 215 to 240 |
  | Blue line | Reads as blue, not white |

  - The console may read darker than in space; that's fine while every dial face and the HULL STATUS letters still read.
  - The lamps keep their hue at any EV (`MI_Palette_Lamp` exposure compensation), so no retune.
- **If the glass still reads milky** at the right EV, hide `M_Windshield_Glass` for one shot. If the view clears, the
  glass's sheen is too strong on Earth, and that becomes a pipeline-artist ticket.

### Not must-fix

- **The Hull Status Board in the taxi view: OK for now, no layout change.**
  - The shots are from a standing camera at the centre post. The board hangs there by design (ShipLayout_Plan section 2:
    readable from both seats and the door).
  - From that spot it covers the upper glass, the far horizon, but the ground ahead and the blue line show below it.
  - The rule that counts is the seat sightline rule: never hide the middle 60 cm of the pilot's pane.
  - editor-operator: take one shot from the pilot seat, looking level, after M1. If the board's lower edge cuts into the
    middle of the pilot's pane, raise the board 10 cm (or tilt it 10 degrees further down). Otherwise leave it.
- **Nit, gate deck shade:** the Station Panel deck under the canopy reads cold blue (about 101, 137, 157). If it is
  cheap, set the sky light intensity to 0.8 so the shade stays a warm grey. Editor-operator, lighting rig only.
- **Nit:** in shot, the chrome pylon reflects the grass and reads dark green. That's fine for chrome; no change.

**Update (20 Dec 2026): M1 also needed a swatch change.** With the fixed exposure in place, the cockpit view still read
the tarmac at 202-212 grey. pipeline-artist darkened cell 28 `Tarmac` from `#5B6170` to `#2F323B` (503e70f; grey 50,
between Ink and Panel Slate), and ArtStyle is updated to match. editor-operator measures both views against the targets
above: tarmac 95-130 from the cockpit, and from the gate deck still clearly lighter than the Ink tyres and darker than
the grass. If the deck reads too dark, the fallback is `#414550` (grey 69).

**Re-shoot after M1:** `cockpit_taxi`, `hold_short` and `lined_up`, from the pilot seat and standing, plus the
VisualizeHDR shot that gives E.

## Review 3: E5 clouds, white-out, sky and Origin Earth (art-director, 20 Dec 2026)

Renders `52_EarthSky.png` (+ `_Gray`) and `52_EarthSky_Keyframes.png`; commit a72b29b; spec in the README's "Earth launch
E5" and `EarthSky_Keys.csv`.

**Verdict: pass with three must-fixes (M1 to M3).** The puffs, the punch shell and the white-out are right. The sky's
middle beats and the Earth seen from orbit need fixing.

### What passes

- **Cumulus puffs:** lumpy, flat-shaded, Starlight tops on Station Panel bases. They are lit, not emissive, and read as
  fair-weather cumulus from the field and in the deck.
  - Nit: in grey, the field-sky puffs sit close to the pale sky (about 230 against 215). Judge it again in game at the
    field exposure; no change now.
- **Punch shell:** the ship inside a lumpy white card, with every part of the ship inside it. It works as built.
- **The R+13.5 frame:** the ship over a lumpy white cloud sea with Earth Sky edges. This is the "we're above the
  weather" beat.

### The flags

- **(a) Cabin Teal for the ocean: agreed.** A teal 1960s globe is on-period, and Cabin Teal (grey 97) sits well below
  the white clouds and the Grass land. No new cell, and the palette texture is not grown for one sphere.
  - Nit: draw most of the land in `Grass`, some in `Canopy`, and `Fir` only in small mountain patches. `Fir` (grey 90)
    is too close to the ocean in grey.
- **(b) White-out only where the shell is visible (custom stencil): agreed.** This is not really a conflict. The plan's
  own reason says "the ship's own interior never goes white (only the glass and the open-door view)". "On every
  machine" means every player sees it, not that it covers the whole screen.
  - The stencil does exactly that: windows, the windshield and the open rear door go white, the cabin and the crates
    don't, and the wing through a window stays visible inside the cloud.
  - Keep the white multiplied by `EyeAdaptationInverse` (as built), so it is the same white in the cabin and on the
    deck.
- **(c) Sky keys and star fade:**
  - **The key times are agreed**: Ground 0, Climb 10, Swap 12.75, Booster 14, Dusk 19, StarsOn 20, Space 24, Cruise 34.
  - **The star fade from R+20 to R+24 is agreed**: the plan's R+20, and "stars last".
  - **The in-between sky colours are agreed as gradient stops, not palette colours.** These are the pale Earth Sky
    tints, the deeper Climb zenith, the Dusk navy and lilac.
    - They live only in the sky material and `EarthSky_Keys.csv`.
    - They are never used on a mesh, a light or the UI.
    - Each one sits between two palette colours in the brief's sequence: Earth Sky, Sunset Haze, Nebula Violet,
      Deep Space.
  - Two key fixes, M1 and M2, follow.

### Must-fix (pipeline-artist: `build_sky_materials.py`, `EarthSky_Keys.csv`, re-render the keyframe sheet)

- **M1. The Booster key paints a striped flag.**
  - Today the key is horizon Earth Sky, band Sunset Haze at 0.18, zenith Earth Sky. That gives a thin blue stripe on
    the horizon under a thick pink band (keyframe column 4; frame 5 is mostly pink). At R+13.5 to R+14 the plan wants
    "bright blue sky above a sea of cloud".
  - **Change the Booster key to horizon `#FFB4A2` (Sunset Haze), band `#B0D8EA`, zenith `#8ECAE6`, BandHeight 0.18.**
    The sunset then starts as a glow on the horizon and grows into Dusk, which already has Sunset Haze at the horizon.
- **M2. At R+24 the sky is still mostly violet, not space.**
  - The zenith blend runs from BandHeight all the way to 1, so in the Space key Nebula Violet fills most of the sky and
    Deep Space shows only at the very top. It reads as a nebula or a dusk, not "we're in space".
  - **Add a `ZenithHeight` parameter**: sky = lerp(lerp(Horizon, Band, smoothstep(0, BandHeight, e)), Zenith,
    smoothstep(BandHeight, ZenithHeight, e)).
  - Add a `zenith_height` column with these keys:

    | Key | ZenithHeight |
    | --- | --- |
    | Ground | 1.0 (today's look) |
    | Climb, Swap | 0.9 |
    | Booster | 0.8 |
    | Dusk | 0.6 |
    | StarsOn | 0.5 |
    | Space, Cruise | 0.25 |

  - Target at R+24: Deep Space above about 25 degrees of elevation, and a thin violet and pink band on the curve of
    the Earth.
- **M3. From orbit, the cloud sea reads as cracked plates, not clouds.**
  - The rafts are thick, with steep dark sides. In grey they read as broken crust or ice floes, and they hide the
    launch continent (frame 8).
  - Fixes:
    - **Thin the rafts** to at most 0.08 m proud on the r 10 m sphere.
    - **Slope the raft sides** (no vertical walls).
    - **Keep the dense sea only within 30 degrees of the launch point.** That is all the R+13.5 camera sees: 4.5 m
      above an r 35 m Earth, its horizon is 28 degrees out. Elsewhere, use loose bands.
  - Target from orbit: about 55% ocean, 20% land and at most 30% cloud on the visible disc. The green coast of the
    launch continent should show beside its cloud cap.

### Nits

- **N1.** The Earth Sky rim light washes the whole disc (the ocean reads about 170-190 in grey). Try RimStrength 0.5,
  so the rim is a glow on the limb and the clouds pop against the ocean. Tune in game (editor-operator), since the
  cabin exposure changes it.
- **N2.** The stars are not multiplied by `EyeAdaptationInverse`. They are white dots either way, so leave them unless
  they bloom in the cabin.

**Re-render after the fixes:** the keyframe sheet, frames 5, 6 and 8, and their `_Gray` versions.

## Review 4 (in game): E5 sky, white-out and Origin Earth, `Saved/Shots/EarthE3/` (art-director, 20 Dec 2026)

**Verdict: the white-out and the field sky pass. There is one must-fix: space reads cream, not Deep Space.** The washed-out
Earth is most likely the same fault, so it is judged again after M1.

### What passes

- **White-out (`whiteout2`, `whiteout2_cabin`, `whiteout_off`):**
  - the windshield goes a warm cloud white;
  - the cabin, the Hull Status Board and the crew seats stay untouched;
  - it switches off clean.
  This is the plan's "only the glass and the open-door view". Flag (b) holds in game.
- **Cockpit greys (mid-taxi, now):**

  | Surface | Now | Target | Verdict |
  | --- | --- | --- | --- |
  | Tarmac | 131 | 95-130 | On the edge, accepted |
  | Horizon sky | 194 | 190-220 | Pass |
  | Overhead sky | 180 | under 190 | Pass: a deeper blue overhead is right |
  | Grass | 205 | 150-200 | 5 over, accepted as the sunny mood |

  No change. The Review 2 exposure work holds.
- **The Hull Status Board from the pilot seat (`cockpit_gate`, `cockpit_taxi`):** it sits above the pilot's pane, and
  the middle of the glass, the blue line and the tower are clear. Review 2's check is closed; no move.
- **Field sky from the gate:** Earth Sky with white puffs and a pale horizon, on-style. Only the cloud count is wrong
  (below).

### Cloud deck over the gate: agreed

Move the deck to where the ship punches it on the climb (physics-netcode's point). Over the field keep **6-10 high puffs
at the top of the scale range (2.5-3.6)**, spread round the horizon so any gate view shows 3-6 of them. They should be
a few big fair-weather clouds, not overhead popcorn. Owner: editor-operator. No art change.

### Must-fix

**M1. Space reads cream (about 149, 131, 97), not Deep Space, in Cruise and docked.**

The fault is in the level, not in E5's art, but it is a must-fix for E5: the swap is meant to leave the field behind,
and every space rule (the rock rim bands, the Earth disc, the stars) assumes a Deep Space background. It shows in the
E1 T+4 shot and with the field exposure volume off, so it came in with E1. That points at the field's lighting
actors staying on in space.

- **Prime suspect: the field's `ExponentialHeightFog`.**
  - Its sun inscattering is warm Starlight. At the cabin's space exposure (about EV100 -4), it lifts a dark starfield
    to tan.
  - This is the same fault as the old Gotcha, where the fog tinted the starfield blue. The old fog was tagged to hide
    in space; the field's fog is new.
  - `FogCutoffDistance` doesn't help, because the starfield is only 75 m away.
- **Test, in order (editor-operator, in Cruise, from the pilot seat):**
  1. `ShowFlag.Fog 0`. If the background turns dark navy, the fog is the fault.
  2. If not, hide `M_Windshield_Glass` for one shot. If that clears it, the glass sheen is being lifted by the space
     exposure: pipeline-artist multiplies the glass's lit colour by `EyeAdaptationInverse`, as the lamps do.
  3. If neither clears it, read the EV with `ShowFlag.VisualizeHDR 1` and send it to me.
- **Fix for the fog case (editor-operator):** tag the field's `ExponentialHeightFog`, and the field's `SkyLight` and
  field sun if they are field-only, `ShipExterior_Ground`, so the swap at R+12.75 hides them with the rest of the
  field.
  - If the swap only hides static meshes, physics-netcode extends it to fog and light components (set visibility off
    and back on with the layer).
  - Check the depot level too (`space_ppvoff` was docked there).
- **Target:** the background through the windshield at most 40 grey with a navy hue. `M_Starfield`'s
  `SpaceColour x EyeAdaptationInverse` puts it on `#14172E` (about 20, 23, 46) when nothing sits in front of it.

### Origin Earth: judge again after M1

At RimStrength 1.0 and 0.5 the disc reads almost the same (centre 252, 250, 245, clipped). A rim change that does
nothing means something else is washing the disc, most likely the same fog and exposure. Keep **RimStrength 0.5** for
now (Review 3, N1). After M1:

- re-shoot `earth_rim05` and `earth_rim10` from the same seat;
- target: the ocean facets 90-140 grey, the clouds 220-245, the rim a band on the limb only.

If the disc still clips with the fog gone, pipeline-artist tunes `MI_Palette_Planet` against those targets.

### Nits

- **N1.** Give the gate puffs the same fixed exposure the field sky gets, so they don't bloom when the meter swings. No
  action unless they flicker in the move.

**Re-shoot after M1:** `earth_rim05`, `earth_rim10`, a Cruise windshield shot without the Earth, and one docked at the
depot.

## Review 5 (in game, for E6): `Saved/Shots/EarthE5/` and `EarthE4/` at c9c0b9b (art-director, 20 Dec 2026)

**Verdict: pass for E6, with one small must-fix.**

What passes:
- **Space through the glass:** navy, grey 25 in Cruise and 27 docked. Review 4's M1 is closed.
- **The Origin Earth from Cruise:** reads as Earth, with teal ocean, green land and white cloud.
- **The gear down at the gate:** twin nose wheels and mains, sturdy and 60s.
- **The pilot-seat taxi and gate views:** in band.

**Must-fix (pipeline-artist, `M_Windshield_Glass`):**
- **G1. The glint strips are too strong now that the glass is unlit.** The two diagonal strips on the port pane read as
  solid cream planks over space (about 153 grey, `e5_1P_space_glass`). Keep the 60s glint motif, but scale the strips
  to at most 60 grey over space (about 15% strength). The clear glass must stay at space's 25-27.

**Nice-to-have (E6 if time, else later):**
- **Gear up: no wheel wells.** Don't cut wells into the hull. When the retract finishes, hide the legs and wheels and
  close the slate gear doors flush. The owner of the retract code adds the hide; pipeline-artist adds door-closed
  poses if the doors don't already close. The nose wheel sitting sideways (`e4_D_gear_up_r2`) only shows in the
  gear-up pose, so hiding it settles that too. Gear down is correct; don't touch it.
- **High puffs over the field: keep 6-10, not more.**
  - Reading small at 3-4 km is right for fair-weather cloud from the ground.
  - 0-1 on the terminal side is fine (it's the sunny side).
  - The deck down the runway reads as one tight popcorn clump from the gate. If it's cheap, spread it wider across the
    climb line (about +-1.5 km sideways) at scale 3.0-3.6, so it reads as a layer (editor-operator).
- **Tarmac sheen: no longer wanted.**
  - The far runway's lift to about 150 grey at a grazing angle reads as distance haze, and it helps depth.
  - The near tarmac and the taxiway are in band, and the blue line reads.
  - Tarmac stays at 0.8, inside the roughness bands. The overhead sky at 162 from the seat stays too: a deeper blue
    framed by the roof is fine.
- **R+13.5 Earth:** at that range the cloud cap is flat cream cut-outs. That's fine for a two-second view under the
  booster shake; no change.

**Decided by Jake: a bigger Hull-O-Vision monitor with a clear feed (no amber, no scanlines) and a glare-shield trim**
(pipeline-artist). This overrides ArtStyle's "CRT screens are amber" for the Hull-O-Vision feed only; the radar
scope stays amber. ArtStyle needs that one line (art-director, next ArtStyle commit). I'll review it when the renders come.

## Review 6 (dome T2): renders 53_Dome_Assets and 54_Dome_Layout at b7c3655 (art-director, 20 Dec 2026)

**Verdict: pass with one must-fix (D1).** The kit is the concept, built:
- the geodesic dome on chrome ribs, the orange spire and starburst, the teal ring on cream terrazzo with orange
  boomerangs;
- the walnut and chrome pylon with its atom, the egg chairs, the orange parabolic arches, the sputnik lamps;
- PANE 14 grinning from the far wall.

The pass tests:
- **From GATE 1** the eye goes down the arches to the pylon first and Earth second.
- **In grey,** the ribs read as a grid against space from outside, and PANE 14 is the strongest dark shape inside.

### Must-fix (pipeline-artist)

- **D1. The CLOSED stamp on the customs shutter is Hazard Red.** Red is danger only, and a closed desk isn't danger.
  Make the stamp `ShuttleOrange`, still crooked: the airline stamping its own excuse in company orange is the better
  joke.

### Rulings

- **Over budget, all accepted:**
  - **Customs shutter, 889 against 800:** the notice text is the joke, and text over budget stays (as in stage 9).
  - **`SM_Dome_Pane14`, 746 against 20:** the 20 assumed a painted texture, but the kit is palette-only, so the stars,
    planet and plaque have to be geometry. It is one hero gag seen up close. Cap it at 800.
  - **`SM_Dock_Backboard`, 68 against 50.**
- **No Signal Blue in the dome: correct.** It is the lounge rule, and nothing inside is a crew objective. The far
  model's Signal Blue windows follow `Docking_Brief` item 7 (the orbit station palette), so they stay.

### Nice-to-have, and checks for T3 (in game)

- **The glass from inside reads warm tan in these renders.** That is the Blender preview of slot 1. In game the dome
  uses the now-unlit `M_Windshield_Glass`, so check in T3 that space reads navy through the panes (grey 30 or under)
  and Earth reads through them, with no veil. If there is a veil, it's the same fix as E5.
- **The flip board** is dark and small from GATE 1. If cheap, add a cream `GOPHER SPACELINES` header band so the board
  reads at 15 m. Optional.

## Review 7 (dome in game): `Saved/Shots/DomeT2/` (art-director, 22 Dec 2026)

**Verdict: the dome reads, but the whole interior is over-exposed. One must-fix, the dome exposure volume (X1).**

What the shots show:
- The cream floor is near white, the teal ring a pale cyan, the orange arches and chairs peach. Space through the
  panes is grey 31-34.
- Looking up at PANE 14, the sputnik lamps bloom into a veil of about 130 grey.

Hiding the glass or the lights changed nothing, so the kit is not the cause. Auto exposure meters a frame that is
mostly dark space and opens up. That lifts everything lit, and it turns the lamps' bloom into a haze. It is the same
fault as the cockpit on the field (Review 2), and the same cure applies.

### Must-fix X1 (editor-operator): `PPV_DomeExposure`

1. **Add a PostProcessVolume** named `PPV_DomeExposure`.
   - **Bounded**, not unbound: a box round the dome (r 15 m), the GATE 1 arch and the gangway vault to the berth
     deck's door edge.
   - Blend Radius 200 cm, Priority 10 (above the ship's cabin volumes, so a player at the rear door sees the dome
     view).
   - Level: the depot (wherever the dome lives).
2. **Exposure settings:**
   - Metering Mode: Auto Exposure Histogram;
   - **Min EV100 = Max EV100 = E** (see step 3);
   - Exposure Compensation 0;
   - Speed Up 3, Speed Down 1.
3. **Find E.** From GATE 1, looking level at the pylon, run `ShowFlag.VisualizeHDR 1` and read Average Scene EV100.
   Start at **that value + 0.7** (a higher EV100 is darker). Then step by 0.25 until all of these hold, from GATE 1
   and looking up at PANE 14:

   | Surface | Target grey |
   | --- | --- |
   | Sunlit cream floor | 215-235, never clipped |
   | Teal ring | 90-130 |
   | Orange arch | reads orange, not peach |
   | Space through the panes | 30 or under |

4. **Bloom:** in the same volume, Bloom Intensity 0.15 and Lens Flares Intensity 0. The sputnik lamps should read as
   bright globes, not a haze; the veil around PANE 14 must fall under 60 grey.
5. **Re-shoot:** `t2_dome_back_and_earth`, `t2_pane14__customs` and `t2_gangway_door__dome_gate1`, plus the
   VisualizeHDR shot that gives E.

### Nothing else is a must-fix

- PANE 14, the arches, the pylon, the chairs and Earth through the panes all read. Re-judge their colours after X1;
  the peach is exposure, not the swatches.
- The rear-door view into the gangway is already in band. It is a known-good reference for X1.

### Review 7 result: X1 in game, T4 sign-off (art-director, 22 Dec 2026)

**Pass. The dome is signed off for T4.** `PPV_DomeExposure` is at EV100 -0.5 with Bloom 0.15; shots are
`t2r7_*` and `t3_chairs_client`.

| Surface | Measured | Target | Verdict |
| --- | --- | --- | --- |
| Cream floor | 207-220 | 215-235 | Accepted: never clipped, and the terrazzo reads cream, not white |
| Teal ring | 122-128 | 90-130 | In band; Cabin Teal reads as teal again |
| Orange chairs and arches | about (235, 127, 48) | orange, not peach | Pass: true Shuttle Orange |
| Space through the panes | 17-18 | 30 or under | Pass: navy with stars |
| Around PANE 14's lamps | 14 | under 60 | Pass: the veil is gone; the lamps read as globes |

- EV100 -0.75 pushed the teal out of band, so -0.5 is the setting.
- The pylon, the arches, the CLOSED stamp (now orange), the chairs and Earth through the panes all read in their
  palette colours. PANE 14's grin reads from the floor.
- The gangway and the DELIVERIES deck seen from the gate are in band.
- No further art changes for T4.

## Review 8 and brief: the Gate 3 deck's light, signs and board (art-director, 27 Dec 2026)

Shots: `Saved/Shots/S123/` (2P PIE, the Hangar):
- `st_deck_toship_hangar_server`, `st_deck_toterminal_hangar_server`;
- `st_deck_signs_zoom`;
- `st_board_hangar_server`, `st_board_hangar_textzoom`;
- the console states `c1` to `c7`.

**Measured:** the deck floor under the canopy is 45-53 grey; the sunlit apron and field are about 147. The wall
behind the deck (the terminal side) is near black.

**The verdicts:**
- **Must fix before merge:** S1, the sign says GATE 1 on the Gate 3 deck.
- **Later polish:**
  - L1, the deck light (do it before the next playtest; it doesn't block the merge, because the console cards and the
    board are self-lit and read);
  - L2, the board's text halo;
  - L3, the sign's starburst;
  - L4, the locked card's header band;
  - L5, the HUD panel over the fascia.

### L1. Light under the canopy (editor-operator; pipeline-artist for the fixture mesh)

**What's wrong:** Gibby Field is "a sunny day" (Part A). The deck under the teal canopy reads as dusk.
- `PPV_FieldExposure` fixes the exposure on the ground (Review 2), so the shade can't be metered brighter.
- The only fill in the shade is the sky light.
- The terminal's dark glass behind the deck reads as a black wall, which is the "black glass" look the style
  checklist bans.

**Fix 1: canopy downlights, the period practical** (ArtStyle: warm practical lighting, dome lights).
- **Fixture:** `SM_Field_CanopyCan`, pipeline-artist, about 40 tris.
  - A Googie "saucer" can recessed in the canopy soffit: a `ChromeTrim` rim r 22 cm, 4 cm deep.
  - A flat `Starlight_Glow` lens r 18 cm on `MI_Palette_Sign` (a neutral lit face, not a signal colour).
  - 16 segments on the rim.
  - No collision.
- **Light:** one Spot Light per can, Movable (the field moves with the ground pose), pointing straight down.
  - Light colour `#FFF6D8` (Starlight, the sun's colour, so the shade and sun match), no temperature.
  - Inner cone 35 deg, outer 60 deg.
  - Attenuation radius 900 cm. Source radius 18 cm, for soft edges.
  - Cast shadows off, except the two cans nearest the console and the queue.
- **Layout:** a grid of **2 rows x 4 cans** under the canopy's footprint.
  - Rows at 30 % and 70 % of the canopy's width; cans evenly spaced along its length, starting 150 cm in from each
    end.
  - On the Lvl_PassengerRun deck that means one row over the console and lever side (around X -320) and one over the
    queue and bag drop (around X 150). The cans run along Y from about -250 to about 850, roughly every 365 cm, and sit
    on the canopy's underside (read its Z with `get_actor_bounds`).
  - Move a can up to 60 cm off the grid rather than put it over a canopy post.
- **Intensity, set from the sun rather than guessed:**
  - read the field's DirectionalLight intensity, **L** lux;
  - each can gets **I = 0.3 x L x h²** candela, where h is the soffit height over the deck in metres;
  - this puts about 30 % of the sun's illuminance on the floor under each can; for h = 4.8, I is about 6.9 x L.
- **Pass** (server and client, grey of the screenshot, standing height):
  - the floor under the canopy 95-120 (now 45-53), and the floor between cans at least 85;
  - nothing on the deck over 200 except the lit lenses, the board text and the console cards;
  - the sunlit apron unchanged, about 147.
  - The grey copy then reads "shade on a sunny day", a step below the sun, not night.

**Fix 2: the dark glass behind the deck.** editor-operator identifies the mesh and material of the wall behind the deck
first. Then:
- **If it is dark glass** (`DeepSpaceGlass` or the terminal's front): on Earth, a 1960s terminal's glass reflects the
  sky. Swap the slot to `M_Windshield_Glass` (it reflects the sky light), as the dome panes do. `DeepSpaceGlass` stays
  for opaque portholes in space.
- **If it is a solid wall:** give it `HullCream` (the terminal walls in Part A).
- **Either way, the pass:** the wall reads 80-120 grey from the deck, mid, behind the cream and orange furniture, not
  near black.

Owners: pipeline-artist (the material slot); editor-operator (which mesh it is, the shots).

### S1. The deck sign reads GATE 1: wrong, must fix (pipeline-artist)

This deck is Gate 3 everywhere else:
- the canopy fascia and the docs (`Docs/EarthLaunch_Plan.md`, `Docs/MissionFlow_Plan.md`);
- the departure board (`GATE 3 CLOSED`);
- the console's `COMING SOON TO GATE 3` and `NEW AT GATE 3`.

GATE 1 is the dome terminal's gangway arch at the orbital depot (`build_dome.py`). The sign is `SM_Gate_Sign`, built
before the deck had a number (`PassengerBoarding_Brief.md`). Two gate numbers on one deck tell a new player they're in
the wrong place.

**Change:**
- In `Art/FirstPlayable/build_first_playable.py`, `SM_Gate_Sign`'s big text becomes **`GATE 3`**: same cap 0.30,
  `HullCream`, both faces.
- `GOPHER SPACELINES` and the sub-line `NOW DEPARTING EARTH. EVENTUALLY.` stay.
- Rebuild and re-import. No placement change.
- **Pass:** `st_deck_signs_zoom` reads GATE 3 on both faces, the same number as the board beside it.

### L2. The board's text halo (later polish; gameplay-coder for the material instance, editor-operator to measure)

**Measured on the front** (cream text): the cells read 21 far from the text but 47-80 within about 15 px of a letter,
with the text at about 214. It reads, so it doesn't block. But the soft glow makes a printed flip card look like a
neon sign: the bloom is lighting the cells around the letters. The back face's orange text (`st_board_hangar_textzoom`)
shows no halo and passes.

**Change:**
- Give the front text its own instance of `M_SignText_Unlit`, `MI_SignText_BoardFront`, with **Brightness 0.7**.
  Leave the material's default at 1.0 for its other users.
- If `PPV_FieldExposure`'s Bloom Intensity is above 0.15, set it to **0.15**, the dome's value (`PPV_DomeExposure`).
- **Pass** (front, 1 m to 3 m):
  - the text cores read 170-200 grey;
  - a cell 6 px from a letter is no more than 15 grey above a cell far from any letter;
  - the text is still at least 120 grey above its cells.

### L3. The sign's starburst (later polish, pipeline-artist)

The 8-ray `Starlight_Glow` starburst on `SM_Gate_Sign` blooms into a white blob (`st_deck_signs_zoom`), and the rays
are lost. Put the starburst on `MI_Palette_Sign` (a neutral lit face, exposure-compensated) so the blunt rays read.
Pass: the rays separate at 5 m.

### L4. The locked card's header band (later polish, gameplay-coder)

In `c1_fresh_freight_server` the locked header band reads 179-181 against a 171-174 face, a little brighter. That is
the paper-only brightness rule (Dispatch brief, Review 3): the bands keep `BandBrightness` 0.86 while locked paper
drops to 0.6. A locked card should look switched off all over, and its band is Regolith (not a brand or reserved
colour), so there is no swatch to protect.

**Change:** on a **locked** card, the band brightness follows the card's own (0.6). Selected and unselected cards keep
`BandBrightness` 0.86.

**Pass:** the locked header band at or below its face's grey, with Ink text at least 100 under the band.

The console states themselves pass on both machines:
- c1 fresh, with PASSENGERS and COMBO locked and taped;
- c2 after one run, with PASSENGERS open;
- c3, the client's suggestion toast on both machines;
- c4 and c5, the host's PASSENGERS with border, lamp and key;
- c6, COMBO;
- c7, the lagged FREIGHT, which matches on the client.

### L5. The HUD over the fascia (later polish, gameplay-coder)

In every `c*` server shot, the Next step panel sits over the console's fascia and lamp row at standing distance.
Players read the lamps to see the pick. While the player is within 3 m of the console and facing it, move the panel
down or narrow it, or clear the fascia by at least 40 px at 1280 x 720.

**Built, 27 Dec 2026 (L1, S1, L3).** Eight cans and spots are in Lvl_PassengerRun (folder Field/DeckLights, tag ShipExterior_Ground, hidden off the ground). The formula above is 5-50 times too bright for this level's fixed exposure, so each spot was set by measurement (`Tools/Tests/mission/deck_meas.sh`), in candela: A1 0.76, A2 1.17, A3 4.73, A4 4.73, B1 0.61, B2 4.21, B3 5.16, B4 5.13. The deck reads 102-118 grey, 102-114 between cans; the apron is unchanged. Cost: about 1.0 ms GPU while on the ground (2-window PIE); accepted, first cut if needed is the two shadowed lights (A4, B2). **Still open:** the black wall is the terminal's glass front inside SM_Field_Terminal's single slot; it needs its own slot in `build_earthfield.py` `_terminal()`.
