# Art brief: passenger moods (milestone 4, stage 12)

**For:** pipeline-artist. **From:** art-director, 16 Dec 2026. **Status:** placeholders, ready to build.
**Spec:** `Docs/PassengerRuns_Plan.md` "Stage 12: moods" (Content line). **Style:** `Docs/ArtStyle.md` ("Passenger mood
colors", "Want bubbles and the call lamp"). **Kit conventions:** `Docs/Art/PassengerBoarding_Brief.md` "How to build it"
(one slot `MI_Palette`, swatch roughness, Blender metres +Z up, sibling meshes for states, `Asset.socket`, `bm_text`,
`badge`, UCX via `Asset.col()`). Everything there applies here; only differences are written below.
**Golden assets to compare against:** `SM_Cabin_Seat` (call lamp sits on it), `SM_Ctrl_Toggle_Base` / `_Arm` (belt
switch), `SM_Cabin_SeatBeltSign` (lit / unlit read), `SM_Bag_CarryOn` (Gibby branding, the promise).

## Assets

| # | Asset | Kind | Budget |
| --- | --- | --- | --- |
| 1 | `T_Mood_Happy`, `T_Mood_Fine`, `T_Mood_Uneasy`, `T_Mood_Upset`, `T_Mood_Furious` | PNG RGBA 256 | - |
| 2 | `T_Want_Drink`, `T_Want_Calm`, `T_Want_Stretch` | PNG RGBA 256 | - |
| 3 | `SM_Galley_FizzDispenser` | static, floor-standing counter unit | 2,000 tris |
| 4 | `SM_Galley_Cup` | physics prop (0.3 kg) | 200 tris |
| 5 | `SM_Cabin_Seat_CallLampOff`, `SM_Cabin_Seat_CallLampOn` | sibling pair, same pivot as the seat | 150 each |
| 6 | `SM_Ctrl_SeatBeltPlate` + `SM_Ctrl_IndicatorLens_Off` / `_On` (switch itself = existing `SM_Ctrl_Toggle_Base` + `_Arm`) | cockpit control | 400 + 40 each |

Meshes go in a new section **"7. PASSENGER MOODS"** (`SECTION = 'PassengerMoods'`) of
`Art/FirstPlayable/build_first_playable.py`, output and import as section 6. Icons come from a separate script (below).

## 1-2. Icons (mood faces and want bubbles)

**How to make them headlessly:** a new script `Art/FirstPlayable/build_mood_icons.py`, plain system Python with Pillow
(13.0 is installed; no Blender needed). Draw each icon at 1024 x 1024 with `ImageDraw`, then `resize((256, 256),
LANCZOS)` for clean anti-aliased edges. Colours: read the hex from `Textures/Palette.csv` by swatch name, never type a
hex. Output `Art/FirstPlayable/Textures/Icons/T_*.png` (RGBA, transparent background, straight alpha), plus a preview
sheet `Renders/08_PassengerMoods_Icons.png` and `_Gray.png` (all eight at 256 and at 32 px, on a Hull Cream strip and on
a Deep Space strip).

**Import** (add to `import_to_unreal.py`, `/Game/Art/FirstPlayable/Textures/Icons/`): sRGB on, compression
`UserInterface2D (RGBA)`, mips on (`SimpleAverage`) so the icon doesn't shimmer when drawn in world space far away,
`NeverStream`, filter default. No text on any icon (no localisation, no tiny letters).

**Sticker style, all eight** (sizes in px at 1024; divide by 4 for the final 256):
- Shape fills a 920 circle (or bubble) centred, so 52 px of clear alpha all round.
- **Outer rim** 32 px `Starlight`, then an **Ink outline** 64 px (the same as the feature stroke: one icon stroke
  width, 16 px at 256), then the fill. The pale rim keeps the icon readable on
  dark space and the dark cabin; the Ink ring keeps it readable on the cream hull.
- **Features** (eyes, mouths, symbols) `Ink`, stroke 64 px with round caps and joins. Eyes are filled ovals 90 x 130.
- Flat colour only: no gradients, no shading, no drop shadows, no glow. Round shapes (people = round); the only spiky
  shape in the set is Furious's bolt.

**Readability target:** at 10 m the icon is about 30-35 px on a 1080p screen (world size 0.35 m). Every face must be
told apart **in grayscale at 32 px** by its features alone, because Happy and Upset have almost the same value
(0.64 vs 0.57 luminance) and Fine and Uneasy are close (0.92 vs 0.79). That is why each face gets one big extra symbol.

| Icon | Fill | Face | Extra symbol (the grayscale read) |
| --- | --- | --- | --- |
| `T_Mood_Happy` | `GoGreen` | Big upturned U smile (arc 200 wide x 110 deep), eyes open | Two cheek dots (r 40, `Starlight`) |
| `T_Mood_Fine` | `HullCream` | Straight flat mouth 220 wide, eyes open | none: the plainest face is the "fine" read |
| `T_Mood_Uneasy` | `HiVisYellow` | Wavy mouth (two bumps, 240 wide), eyes looking sideways (pupils shifted) | A big sweat drop (teardrop 140 x 220, `Starlight` fill, Ink outline) at the upper right, overlapping the rim |
| `T_Mood_Upset` | `ShuttleOrange` | Down-turned arc frown, eyes half-closed (flat top lids) | A storm cloud (3 overlapping circles, 380 wide, `PanelSlate` fill, Ink outline) over the top left, overlapping the rim |
| `T_Mood_Furious` | `HazardRed` | Tight frown, angry V brows over the eyes | A blunt lightning bolt (5-point zigzag, 200 x 360, `HiVisYellow` fill, Ink outline) over the top right, overlapping the rim |

**Want bubbles** (a passenger's request, a job for the crew):
- **Shape:** a round 60s thought bubble: a 760 circle with four soft bumps around its edge (a cloud, not a speech
  balloon with a point), plus two trailing dots (r 70 and r 40) down to the lower left. Same Starlight rim and Ink
  outline. Fill `HullCream`.
- **Job marker:** a `SignalBlue` diamond (160 across, Ink outline) at the top right of the bubble. Signal Blue + diamond
  is the "objective" pairing; it is what tells a want from a mood face at a glance, and matches the call lamp.
- **Symbol:** `Ink`, 64 px stroke, centred, about 420 tall.

| Icon | Symbol |
| --- | --- |
| `T_Want_Drink` | The paper cup (the prop's shape: a tapered cup with a rolled rim), `ShuttleOrange` fizz showing at the top, three small round bubbles above it |
| `T_Want_Calm` | A round heart with two short "tremble" strokes on each side |
| `T_Want_Stretch` | A round-headed stick figure with both arms up in a Y and little motion arcs at the hands |

Placement is editor-operator's and gameplay-coder's: face icon 0.35 m wide, centred 0.45 m above the head top (above the
hat); the want bubble 0.40 m, beside the face on the reader's right (not on top of it), so both show at once. Always
face the camera.

## 3. `SM_Galley_FizzDispenser` (Gibby Fizz)

**Purpose:** the Use target that hands you a cup. The airline's promise in one appliance: a gleaming Googie soda
fountain on a walnut cabinet, with the cut corners taped onto it.
**Form:** floor-standing counter unit, back against the galley wall. Not wall-mounted: the hold roof curves in from
1.4 m, so nothing hangs high, and a floor unit is a single placement. Pivot floor centre, **front faces -Y**, back at
+Y. Overall 0.70 W (X) x 0.50 D (Y) x **1.35 H** (stays under the 1.4 m roof arc; editor-operator keeps 0.05 m off the
wall).

| Part | Build | Swatch |
| --- | --- | --- |
| Plinth | Box 0.66 x 0.46 x 0.08, bevel 1 cm | `PanelSlate` |
| Cabinet | Box 0.70 x 0.50 x 0.82 on the plinth, bevel 2 cm. Two door panels on the front (0.32 x 0.70, 1 cm proud, 1 cm gap), small chrome knob (r 0.02) each | `WalnutVeneer`, knobs `ChromeTrim` |
| Counter top | Box 0.74 x 0.54 x 0.04, top at 0.94, bevel 1.5 cm, `ChromeTrim` edge strip 2 cm round the front | `HullCream` |
| Fountain body | Box 0.44 x 0.30 x 0.36 on the counter, bevel 6 cm (soft, rounded), centred X, back flush with the cabinet back | `HullCream` |
| Dome cap | Half cylinder r 0.15 along X, 0.44 long, 16 segs, on top of the body (top at 1.35) | `ShuttleOrange` |
| Header plate | 0.40 x 0.09 plate on the body front, top at 1.28, 5 mm proud. Baked `HullCream` "GIBBY FIZZ" (cap 0.05). Gibby badge r 0.06 on the dome front end at the left | `ShuttleOrange` |
| Porthole | `ChromeTrim` ring r 0.08 (12 mm thick, 16 segs) on the front at z 1.13, `ShuttleOrange` disc inside with 5 `Starlight` bubble dots (r 0.008-0.015). The fizz you are promised; not glass, no transparency | as stated |
| Recess and nozzle | `PanelSlate` recess plate 0.22 x 0.20 on the lower front (z 0.96-1.16). `ChromeTrim` nozzle cyl r 0.015 x 0.05 pointing down at z 1.10 | as stated |
| **Push paddle** (the Use cue) | Rounded plate 0.12 W x 0.03 D x 0.14 H (1.5x), hanging under the recess top behind the nozzle line, tilted 10 deg | `HiVisYellow` |
| Drip tray | Box 0.24 x 0.14 x 0.02 on the counter under the nozzle, 4 `Ink` slots across it | `ChromeTrim` |
| Cup stack | `ChromeTrim` tube r 0.055 x 0.32, standing on the counter at the body's right (+X) side, open at the bottom 0.06 above the counter. The bottom cup shows: the cup's rim and Hi-Vis band, 4 cm below the tube | `ChromeTrim`, cup swatches |

**The cut-corner reality** (all small, below the promise, never on the paddle):
- A `HullCream` card 0.16 x 0.10 taped (two `Regolith` tape strips) to the left door, baked `Ink` two lines (cap 0.016):
  **"FREE REFRESHMENT*"** / **"*ONE PER PASSENGER PER LIFETIME"**.
- A coin slot (`Ink` 0.04 x 0.008 on a chrome plate r 0.03) on the body's left side, with a `Regolith` tape X over it.

**Sockets:** `SOCKET_CupSpawn` on the drip tray centre (cup bottom, +Z up) for a visual if the coder wants one;
`SOCKET_Use` on the paddle front. The whole actor is the Use target; the paddle is only the visual cue.
**Collision:** `UCX` cabinet + counter box (0.74 x 0.54 x 0.98), `UCX` fountain body box, `UCX` tube box. Paddle,
nozzle, tray and porthole: none.

## 4. `SM_Galley_Cup` (paper cup)

**Purpose:** carried, served, dropped, thrown, lost overboard. Must read as "a drink" in the hand (bottom of the frame)
and on the floor among bags.
**Pivot:** bottom centre, +Z up (same as the bags). Mass 0.3 kg is set by physics-netcode on the Blueprint.
**Size:** 0.08 tall, r 0.030 at the bottom to r 0.040 at the rim (the spec's ~8 cm; the colours do the reading, not
size). 12 segments.

| Part | Build | Swatch |
| --- | --- | --- |
| Body | Tapered cylinder (`bm_cyl` with `r2`), open top, 3 mm wall | `Starlight` |
| Rolled rim | Torus r 0.040, tube r 0.003, 12 x 4 | `Starlight` |
| Grab band | 0.02 band round the middle, 1 mm proud | `HiVisYellow` (grabbable, like bag handles) |
| Fizz | Flat disc 1 cm below the rim, 3 `Starlight` bubble bumps (r 0.004) on it | `ShuttleOrange` |

No straw, no badge (too small to read). The fizz stays put when the cup tumbles; that is the cartoon gag, keep it.
**Collision:** one `UCX` convex hull: 8-sided frustum matching the body (r 0.030 to 0.040, 0.08 tall) so it rolls when
knocked over. No box.

## 5. Call-button lamp (`SM_Cabin_Seat_CallLampOff` / `_On`)

**Purpose:** a restless passenger's call: "come to this seat". Seen from either end of the aisle, over seated
passengers and their hats.
**Where:** on the seat, not the ceiling (the cabin has no overhead strip yet, and this keeps one Blueprint per seat). A
60s reading-lamp stalk rising from the **rear edge of the seat-back top**, centred Y, 4 cm behind the belt lamp so the
two lamps never merge. **Pivot = `SM_Cabin_Seat`'s pivot** (floor centre, passenger faces +X); editor-operator adds both
meshes to the seat Blueprint at zero offset. Take the back-top position from the seat's code (back tilted 12 deg), don't
guess.

| Part | Build | Swatch |
| --- | --- | --- |
| Stalk | `ChromeTrim` cyl r 0.012, from the back top up to lens centre z **1.50** (above a seated head and hat; check against the seated mannequin with the tallest hat and raise if it hides) | `ChromeTrim` |
| Collar | Cyl r 0.03 x 0.03 under the lens | `PanelSlate` |
| Lens | A diamond (an octahedron squashed to 0.12 tall x 0.12 wide x 0.08 deep, 1.5x), flat facets, readable as a diamond from every side | Off: `PanelSlate`. On: `SignalBlue_Glow` |

Both meshes are identical except the lens swatch. Value flips dark to bright, so it reads in grayscale. No collision.
The ding sound is not part of this brief.

## 6. Cockpit SEAT BELT SIGN switch

**Use the existing switch:** `SM_Ctrl_Toggle_Base` + `SM_Ctrl_Toggle_Arm` unchanged (Hi-Vis bat, flips +/-25 deg on
local Y). Add a label plate under it and a repeater lamp, because the pilot can't see the cabin sign from the seat.

**`SM_Ctrl_SeatBeltPlate`:** same frame as the toggle (pivot = plate back centre, local +Z out of the panel, the arm
throws along local X; **+X = up the slope = ON**, aircraft convention). Plate 0.24 (X) x 0.16 (Y) x 0.006, bevel 3 mm,
`HullCream`, 4 mm `Ink` border. The toggle base sits at the plate centre on top of it (base z starts at 0.006).
Text is baked `Ink`, read with +X as "up" (reader faces +X, reader's right = -Y):
- **"SEAT BELTS"** cap 0.018 across the top (x +0.095), a small belt icon (two strap halves into a round buckle, 0.02
  tall) at its left.
- **"ON"** cap 0.016 at x +0.058, **"OFF"** cap 0.016 at x -0.058.
- An `Ink` ring r 0.018 at (x +0.058, y +0.055) as the bezel for the repeater lens.
Budget 400 (text at `resolution_u=1`, caps are under 0.08). No collision (the console's UCX covers it).

**`SM_Ctrl_IndicatorLens_Off` / `_On`:** a dome r 0.014 (12 x 4) sitting in that bezel, pivot = its base centre. Off
`PanelSlate`, on `Starlight_Glow` (the same as the cabin sign's lit face, so "the lamp is lit" means the same thing in
both places). Generic names on purpose: future cockpit switches reuse them.

**Placement (editor-operator):** on the console, at least 0.15 m from the gyro toggle and the other slope toggles, so
the pilot never flips the wrong one mid-shake. The plate's label is the only thing that tells them apart.

## Readability checklist (art-director reviews against this)

- All five faces and three wants tellable apart **in grayscale at 32 px**, on cream and on deep space.
- Face icon and want bubble never read as the same thing (bubble shape + blue diamond vs round face).
- From the galley door the dispenser reads as "the drinks machine" and the Hi-Vis paddle as the thing to press.
- A cup on the floor among bags reads as a cup (white body, yellow band, orange top) from 3 m.
- A lit call lamp readable from either end of the aisle with all seats full, in grayscale.
- Belt switch label readable from the pilot seat (about 0.6 m); ON/OFF obvious by arm position and the repeater.

## Deliverables

PNG: the eight `T_Mood_*` / `T_Want_*`. FBX: `SM_Galley_FizzDispenser`, `SM_Galley_Cup`, `SM_Cabin_Seat_CallLampOff`,
`SM_Cabin_Seat_CallLampOn`, `SM_Ctrl_SeatBeltPlate`, `SM_Ctrl_IndicatorLens_Off`, `SM_Ctrl_IndicatorLens_On`. Renders:
`Renders/08_PassengerMoods_Icons.png` + `_Gray`, `Renders/09_PassengerMoods.png` + `_Gray` (the dispenser front and
3/4, three cups standing and one on its side, a seat with each lamp state and a seated mannequin, the switch plate with
the arm in both positions and both lens states). README table update and the import report. Then art-director reviews
the renders before editor-operator places anything.

## Clashes with `Docs/ArtStyle.md` (and how this brief settles them)

1. **Mood colours reuse reserved colours** (Go Green, Hi-Vis Yellow, Hazard Red; rule 3 says reserved colours mean one
   thing). ArtStyle's own mood table sets them, so this brief uses them, inside the round face sticker only, never on a
   mesh. Hi-Vis Yellow for Uneasy is the weak one: over a head it could read "use this passenger". Open question for
   Jake in ArtStyle.
2. **Grayscale:** Happy and Upset share a value, Fine and Uneasy nearly do. Settled by one big extra symbol per face
   (cheeks, sweat drop, cloud, bolt), so colour is never the only read (ArtStyle rule 5).
3. **Want bubbles and the call lamp had no colour in ArtStyle.** Added to ArtStyle: Hull Cream bubble with a Signal Blue
   diamond, Signal Blue diamond lamp (Signal Blue = objective, used for its meaning).
4. **"Palette texture, not hex"** is a material rule; the icons are UI textures that bake exact palette hex read from
   `Palette.csv`. Rule kept in spirit.
5. **"Green swirl for space-sick"** has no non-reserved green in the palette. Not needed for stage 12 (no sickness yet);
   stays an open question.
6. **Call lamp "over each seat":** built on the seat-back stalk, not the ceiling, because there is no overhead panel yet.

## Review (art-director, 16 Dec 2026)

**Verdict: APPROVED, WITH TWO SMALL MUST-FIXES BEFORE PLACING.** Both are cheap jobs for pipeline-artist. Every mesh
except `SM_Cabin_Seat_CallLampOn` can be imported and placed now. Reviewed `Renders/08_PassengerMoods_Icons.png`
(+ `_Gray`), `Renders/09_PassengerMoods.png` (+ `_Gray`), the eight PNGs in `Textures/Icons/` (RGBA 256, palette hex
only apart from anti-aliased edges) and the README "Passenger moods" section. I also ran an extra check: every icon at
35 px in grey on both strips, which is the 10 m size.

**What works.**
- **Faces.** All five pass the main test: told apart in grey at 32-35 px on cream and on deep space, by the symbol
  alone (cheek dots, plain, sweat drop, cloud, bolt). The Starlight rim and Ink ring hold on both backgrounds. Flat
  fills, one stroke width, round shapes; the only spike is the bolt.
- **Want bubbles.** They never read as faces (cloud outline, trailing dots, blue diamond). Drink and Calm read at
  35 px.
- **Fizz dispenser.** The promise is all there: orange dome, GIBBY FIZZ header, badge, fizz porthole, walnut cabinet,
  chrome trim. The reality sits below it, small (taped FREE REFRESHMENT* card, taped-over coin slot). In grey, the
  Hi-Vis paddle is the lightest thing in the darkest recess, so it reads as "press here". From the door it reads as
  "the drinks machine".
- **Cups.** On the floor beside the carry-on they read as cups (white body, yellow band, orange top), standing or on
  their side.
- **Call lamp.** The diamond stands clear above the tallest hat and the widest brim, and off/on flips value dark to
  bright.
- **Belt switch plate.** SEAT BELTS, ON and OFF are big and clear, and the repeater lens flips from slate to bright.

**Deviations, all accepted:** the dispenser's vertical layout rework; the bigger cut-corner card (its second line is
a close-up gag, so fine); the smaller belt plate text (still readable); the cup and lens budget trims; the call lamp on
an elbow arm behind the belt lamp (it keeps the two lamps apart, which is the point); solid Ink trailing dots; the bump
placement; and thinner Uneasy eye rings (they read as worried "goggle" eyes at 35 px).

**Must-fix before placing:**

| # | Fix | Why | Owner |
| --- | --- | --- | --- |
| 1 | Lit call lens: put `SM_Cabin_Seat_CallLampOn` on `MI_Palette_Sign` (1.5x) instead of `MI_Palette` (6x), in `import_to_unreal.py`. Editor-operator then takes one PIE screenshot of a seat with the belt lamp and the call lamp both lit, in colour and in grey | In `09_PassengerMoods.png` the lit Signal Blue lens and the lit Go Green belt lamp both clip to the same pale cyan (sampled RGB 156,255,255 vs 134,255,255). Two meanings on one seat in one colour fails rule 5 for anyone not checking the shape. At 1.5x the blue keeps its hue, and its mid value still stands out against cream walls and the slate "off" lens. Now an ArtStyle rule ("Hue rule" under "Two emissive strengths") | pipeline-artist; editor-operator checks in PIE |
| 2 | `T_Want_Stretch`: shrink the stick figure to about 340 tall (at 1024) and centre it in the bubble's inner area. Keep at least one stroke width (64 px) clear of the Ink outline at the hands and the feet. Thicken the head to r 70. Same clearance for the `T_Want_Calm` tremble strokes | The hands touch the top outline and the legs touch the bottom one. At 35 px the figure merges into the outline and reads as a blob, not "wants to stretch". You can tell it apart from the others, but you can't tell what it means | pipeline-artist (`build_mood_icons.py`, rerun, new `08_` sheet) |

**Fixes for later** (next pass; none block placement):

| # | Fix | Why | Owner |
| --- | --- | --- | --- |
| 3 | Want bubble outline: break the mirror symmetry of the two top bumps (for example a bigger bump top-left, a smaller one top-centre) | At 32 px the two even top bumps read as ears, so the bubble looks like an animal head (too close to Gibby) | pipeline-artist |
| 4 | Belt plate: move ON / OFF beside the arm's throw line (reader's right, y about -0.06), not on it | When the arm is thrown ON it covers "ON" and the start of "SEAT BELTS" from above. The arm and the repeater still carry the state, so this is low priority | pipeline-artist |
| 5 | Lit call lamp against Hull Cream walls and ceiling, seen down the aisle from both ends, with real seated mannequins and all hats. If a brim hides the lens, raise `CALL_Z` | The grey preview shows only a pale wall behind the lamps. The real cabin test needs the real geometry | editor-operator (screenshots); pipeline-artist if it needs raising |

**After placement, art-director wants:** one aisle screenshot from each end, with mixed belts and two call lamps
lit, plus a floating face and a want bubble at 10 m. One galley shot from the door, with cups on the floor. One
pilot-seat shot of the belt plate in both states. Each of them in colour and in grey.

## Review 2: in-game screenshots (art-director, 16 Dec 2026)

**Verdict: PASS WITH FIXES.** Nothing has to be rebuilt. Two items fail and need a re-shoot after the fix: the call
lamp hue, and the repeater lens, which never shows lit. The icon size can't be judged until the 2x scale bug is fixed.
Reviewed `Saved/Screenshots/Stage12/` (`call_lamps_lit` + `_grey`, `galley_dispenser_cup`, `switch_plate_off` / `_on`,
`passenger_face_want`) and `Saved/Shots/Passengers/s12_payout_clean_server.png`. Pixel colours were sampled with
Pillow. Known before review: the icons draw at 70 cm, not the intended 35 cm (code bug, being fixed). `M_PaxIcon` is
unlit, with EyeAdaptationInverse.

| Item | Verdict | What I see |
| --- | --- | --- |
| Call lamp, value and shape | **Pass** | In grey, the lit diamonds on 2A and 2B are the brightest things on the seats. The off diamonds on 1A and 1B read as dark slate diamonds against the cream wall. The lamp stands clear above the tallest hat and the wide sun hat. The diamond and the belt dome never merge |
| Call lamp, hue (fix 1 / the hue rule) | **Fail** | The lit lens still clips to white: centre RGB 248,255,255, with only a faint blue halo (212,245,255). The Go Green belt dome below it is also a white core with a cyan halo. `import_to_unreal.py` does list `SM_Cabin_Seat_CallLampOn` in `SIGN_FACES`, so either the placed component isn't on `MI_Palette_Sign`, or the cabin's auto exposure is pushing 1.5x into clipping. Shape and height still tell the two lamps apart, so this doesn't block play |
| Over-head mood faces | **Pass (style), size pending** | Sticker style holds in game: Starlight rim, Ink ring, flat fill, clear symbols (the Upset cloud, the Fine plain face). Measured fills are Upset 237,139,47 (palette 255,122,47) and Fine 208,205,196 (palette 244,234,213). The tonemapper still shifts them a little after EyeAdaptationInverse, but the hue and value order hold. Accepted |
| Want bubble | **Pass (style), placement pending** | Cloud outline, trailing dots and Signal Blue diamond read as "a job", never as a face. It sits on the reader's right with its dots toward the face, as briefed. At 2x the bubbles of neighbouring passengers overlap each other and the faces, so check the spacing again after the scale fix |
| Icon size and screen space | **Fail (known bug, plus one more)** | At 70 cm the near passenger's Fine face fills a quarter of the frame (`passenger_face_want`). In `call_lamps_lit` the icons hide the ceiling and the sign. Even at the correct 35 cm, a passenger 1 m away gives an icon of about 300 px at 1080p, which is too big for the one you are serving. Fix below |
| Galley Fizz dispenser | **Pass** | Reads as "the drinks machine": orange dome, Gibby badge, orange porthole with bubbles, chrome cup tube with the Hi-Vis band of the bottom cup showing. The Hi-Vis paddle is the brightest warm thing in the dark recess, so it reads as "press here". The cut corners sit low and small (taped coin slot, taped card on the door). The prompt says "Pour a Gibby Fizz" |
| Paper cup on the floor | **Not shown** | No poured cup appears in `galley_dispenser_cup` (only the bottom cup inside the tube). Still owed |
| Belt switch plate, label and arm | **Pass** | SEAT BELTS, ON, OFF and the belt icon read at the pilot's distance. OFF = knob down toward the viewer, ON = arm up the slope. The two states are clearly different. The gyro toggle is well clear |
| Belt switch repeater lens | **Fail (not shown lit)** | The lens is dark slate in both shots. In-world that is correct: the repeater follows the cabin sign (`IsSeatBeltSignLit`), and both shots are in Refuel (docked) with the HUD at `[sign off]`. But it means the lit state is unproven, and a pilot who flips ON while docked gets no light at all |
| Payout screen, mood rows | **Pass** | Palette exact: header Shuttle Orange 255,122,47, card Hull Cream, Ink rows, Cabin Teal headings and profit. Upset is in Shuttle Orange and Furious in Hazard Red. Uneasy and Fine are in Ink, because yellow and cream on the cream card are unreadable, which is the right call. Every band also carries its word, so colour is never the only read |
| Payout CONTINUE button | **Fix (minor, not stage 12)** | It renders 187,87,32, which is no palette swatch: `SetBackgroundColor(ResultsOrange())` tints UMG's default grey button brush |

**Fixes:**

| # | Fix | Owner |
| --- | --- | --- |
| 6 | **Call lamp hue.** In PIE, check the `SM_Cabin_Seat_CallLampOn` component's material on the seat (Blueprint or C++ default) is `MI_Palette_Sign`, not a `MI_Palette` override. If it already is, check the post-process exposure in `Lvl_PassengerRun`: auto exposure in the dim cabin is lifting 1.5x into clipping. Set a fixed exposure (min = max brightness) on the cabin's post-process volume; ArtStyle already asks for one rig per destination. Then re-shoot `call_lamps_lit` in colour and grey. Pass = the lit diamond's centre is clearly blue (R well under G and B; about 90,200,255 or darker) while the belt dome stays teal-white | editor-operator (check and exposure); pipeline-artist only if the material assignment in `import_to_unreal.py` is wrong |
| 7 | **Icon scale bug** (70 to 35 cm). Already in hand | code (gameplay-coder) |
| 8 | **Cap the icon's screen size.** Keep the 0.35 m world size (it gives about 30-35 px at 10 m), but never let a face draw taller than **90 px at 1080p** (about 8% of screen height): scale the icon down when it is closer than about 3.5 m. Scale the want bubble with the same factor. Don't fade it out up close; the passenger you are serving is the one whose want you need to see | code (gameplay-coder) |
| 9 | **Repeater lens.** Re-shoot `switch_plate_on` in cruise with the sign lit, so the lens shows `Starlight_Glow`. If the sign can't light while docked, add the docked case to the design (game-designer) so the switch's "on but dark" state is meant | editor-operator (shot); game-designer if docked behaviour needs a call |
| 10 | **CONTINUE button** on the payout card: give the button a style with solid brushes (normal Shuttle Orange `FF7A2F`, hover the same at a slightly lighter tint, pressed and disabled Panel Slate `4A5266`) instead of tinting the default brush | code (gameplay-coder) |

**Still owed (re-shoot after fixes 6-8):** one aisle shot from the front end of the cabin (we only have the rear end),
with two call lamps lit and the icons at the right size. One face and want bubble at 10 m. A poured cup on the floor
among the bags. `switch_plate_on` with the repeater lit. Each in colour and grey.

**Earlier fixes 2-5:** not visible enough in these shots to judge. Fix 4 (the arm covering the label when ON) is
confirmed in game: the knob covers "SEA" of SEAT BELTS. The rest of the label still reads, so it stays low priority.

**Open question 6 (space-sick colour):** not decided. No sickness is in these shots, so there is nothing new to judge
it by. It stays open for when space-sickness is built.
