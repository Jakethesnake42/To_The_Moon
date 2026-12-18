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
