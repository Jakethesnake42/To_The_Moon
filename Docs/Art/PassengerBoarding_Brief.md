# Art brief: passenger boarding (milestone 4, stage 7)

**For:** pipeline-artist. **From:** art-director, 16 Dec 2026. **Status:** placeholders, ready to build.
**Spec:** `Docs/PassengerRuns_Plan.md` ("Content needed (stage 7)", "Test level"). **Style:** `Docs/ArtStyle.md`.
**Golden assets to compare against:** `SM_Crate_Standard` (bags), `SM_Dock_Clock` (board, signs), `SM_Hold_DoorLeaf`
and `SM_Fuel_Pump` (cabin fittings). `SM_Cabin_Seat` becomes the kit's golden seat, so give it the most care.

## How to build it

- Add a section **"5. PASSENGER BOARDING"** to `Art/FirstPlayable/build_first_playable.py` (the spec's call), using
  the existing `Asset`, `bm_box`, `bm_cyl`, `bm_sphere`, `bm_torus`, `bm_prism`, `ngon` helpers. Same outputs (FBX,
  `.blend`, a `06_PassengerBoarding.png` render), same import (`import_to_unreal.py`, `MI_Palette` on slot 0,
  `/Game/Art/FirstPlayable/Meshes/`).
- **One material slot (0, `MI_Palette`) on every mesh.** No new textures and no new swatches: every colour below is an
  existing cell in `Textures/Palette.csv`. Roughness comes with the swatch (Ink, Starlight, StationPanel, Regolith = matte
  0.8; ChromeTrim = shiny 0.2 metal; the rest satin 0.5). `_Glow` swatches only where marked as a signal.
- Coordinates are Blender, metres, +Z up, same convention as the kit (+X maps to UE +X). Smooth-shaded bevels on
  everything (manufactured). Curves 12-16 segments, 20-24 on big brims.
- **States are sibling meshes, not material swaps.** Each two-state part is a pair of meshes with the same pivot; the
  Blueprint shows one and hides the other. One bool, no dynamic materials.
- **Sockets:** add `Asset.socket(name, loc, rot)` that makes an empty `SOCKET_<name>` parented to the mesh, and add
  `'EMPTY'` to the FBX export `object_types` so UE imports them as static-mesh sockets. If that fights you, skip it and
  put the socket table in the README for editor-operator instead.
- **Baked text** (static signs) is geometry: a helper `bm_text(s, cap_h)` that makes a Blender FONT curve with the
  built-in default font, `align_x='CENTER'`, `resolution_u=2`, no extrude, converts it with
  `bpy.data.meshes.new_from_object` and returns a bmesh in XY. Place it 3 mm proud of its face. ALL CAPS, letter spacing
  1.1. Font size = cap height / 0.72. (Placeholder font until the UI kit fonts are picked; see ArtStyle open questions.)
- **Dynamic text** (seat ids, board rows, owner names) is a `TextRender` that editor-operator puts on the socket named
  below: colour Ink `#1B1B1F` on light faces, horizontal centre, default engine font, world size given per asset.
- Collision is `UCX_` boxes from `Asset.col()`, body only. Handles, tags, belts and hats never go in collision.

## Swatch legend (script key = ArtStyle name)

`HullCream` Hull Cream, `PanelSlate` Panel Slate, `ShuttleOrange` Shuttle Orange, `CabinTeal` Cabin Teal, `Ink`,
`ChromeTrim` Chrome Trim, `WalnutVeneer` Walnut Veneer, `SunsetHaze`, `Starlight`, `StationPanel`, `Regolith`.
Reserved, meaning only: `HiVisYellow` (grab/use), `GoGreen` / `GoGreen_Glow` (buckled), `SignalBlue` (delivery zone).
Not used anywhere here: Hazard Red (nothing at the gate is dangerous).

## Shared part: Gibby badge (placeholder)

Gibby has no final design yet (ArtStyle: check against known gopher mascots first), so **no gopher face** on anything
in this brief. Placeholder badge, helper `badge(asset, r, loc, rot)`: a `ShuttleOrange` ring (r, 16-20 segs, 8 mm
deep), a `HullCream` disc inside (0.8 r), a baked `Ink` "G" (cap 0.9 r), and a small `CabinTeal` swoosh (a thin
crescent from two `ngon` clips) under the G. Reads as "the airline's round logo" and swaps for the real face later.

## 1. Passenger placeholder (template mannequin + hat)

**Body:** `SKM_Manny_Simple` / `SKM_Quinn_Simple` (`/Game/Characters/Mannequins/Meshes`) on `APassengerCharacter`.
Never the crew's first-person arms.

**Tint without hex:** a material `M_Pax_Placeholder` (headless Unreal Python, `/Game/Art/FirstPlayable/Materials/`)
that samples `T_Palette_BaseColor` and `T_Palette_RMA` at a **constant UV** (vector parameter `SwatchUV`, the swatch's
U,V from `Palette.csv`), so the palette-texture rule holds even on the mannequin's own UVs. One MI per tint:
`MI_Pax_Regolith`, `MI_Pax_SunsetHaze`, `MI_Pax_PanelSlate`, `MI_Pax_WalnutVeneer`, `MI_Pax_StationPanel`. Applied to
every slot of the passenger mesh. Not allowed for passengers: Shuttle Orange (crew suits), the alien skin swatches
(crew), Cabin Teal (vanishes into the seats), any reserved colour.

**Hats** (`SM_Pax_Hat_*`): pivot = centre of the inner rim, crown up +Z, front +X. Fit radius 0.10 m; sized 1.3x so the
hat is the passenger's ID from across the cabin. Attach to a `HatSocket` on the mannequin's `head` bone (editor-operator
adds the socket and tunes the offset once by eye). No collision (component `NoCollision`). 200-450 tris each. Round
shapes only (people = round); no points.

| Mesh | Silhouette (must read as a black shape) | Build | Colours |
| --- | --- | --- | --- |
| `SM_Pax_Hat_Fedora` | Medium brim, tall crown pinched at the front | Brim disc r 0.19, 12 mm thick, 20 segs, Y scaled 0.9. Crown: 10-sided cone r 0.105 to 0.09, 0.13 tall, front top verts pushed down 2 cm (the pinch). Band cyl r 0.108 x 0.028 | `WalnutVeneer`, band `Ink` |
| `SM_Pax_Hat_Pillbox` | Small flat drum, no brim, tipped back | Cyl r 0.10 x 0.08, bevel 1 cm, 20 segs, whole hat tilted back 15 deg about the pivot. Two r 0.025 spheres as a bow at front-left | `CabinTeal`, trim band and bow `Starlight` |
| `SM_Pax_Hat_SunHat` | Huge flat disc, low dome | Brim: cone r 0.30 to 0.11, outer edge 3 cm lower (a soft droop), 24 segs. Crown: half sphere r 0.11, Z scaled 0.8. Band 3 cm with two short ribbon tails at the back | `Starlight`, band `SunsetHaze` |
| `SM_Pax_Hat_Bowler` | Round dome, narrow rolled brim | Crown: half ellipsoid r 0.105, 0.12 tall (16 x 8). Brim disc r 0.15 with a torus roll r 0.012 on the edge. Band 2.5 cm | `Regolith`, band `Ink` |

**Default looks** (fixed per roster entry so players remember "the lady in the teal pillbox"; see open question):

| Id | Name | Body MI | Hat |
| --- | --- | --- | --- |
| P-01 | Mrs. Dorothy Ploom | `MI_Pax_Regolith` | Pillbox |
| P-02 | Mr. Chet Vandersnoot | `MI_Pax_SunsetHaze` | Fedora |
| P-03 | Bev Kowalski | `MI_Pax_PanelSlate` | Sun hat |
| P-04 | Dr. Ambrose Fitch | `MI_Pax_WalnutVeneer` | Bowler |
| P-05 | Gladys Okafor | `MI_Pax_WalnutVeneer` | Pillbox |
| P-06 | Hank Pemberton | `MI_Pax_StationPanel` | Bowler |

Every pair of hat silhouette + body value (light / dark) is used once, so no two passengers look the same in
grayscale. (Changed in review, 16 Dec 2026: P-05 was Sun hat and P-06 Fedora, which duplicated P-03 and P-02.)

**Animations (placeholder, never shipped).** Template clips in `/Game/Characters/Mannequins/Anims/Unarmed/` cover most
states today; the Fab mocap packs (AssetSurvey: Interaction, Movement, Tavern) are better but must be added to the
project from Jake's Fab library and kept out of git.

| State | Template clip now | Better, from the packs |
| --- | --- | --- |
| Idle / walk / hurry | `MM_Idle`, `MF_Unarmed_Walk_Fwd`, `MF_Unarmed_Jog_Fwd` (or `BS_Idle_Walk_Run`) | Movement pack walk and idle |
| Sit, rattle seated | none: hold a sitting pose | Tavern sitting idles |
| Stumble | `MM_Land` | Interaction or Movement stumble/trip |
| Knocked down, get up | `MM_Fall_Loop` + `MM_Land`, then hold on the floor 3 s | A fall and get-up pair. The template's `Death` clips are off-tone; don't use them |
| Thrown from seat | `MM_Fall_Loop` until landing, then knocked down | same |
| Held-hand walk | walk with one arm raised (single-frame additive if easy, else plain walk) | Interaction "lead" or reach clip |
| Carried | a single held frame (body folded over the shoulder) | Interaction carry, reversed roles |

## 2. `SM_Cabin_Seat` (+ two belt meshes)

**Purpose:** where passengers end up, and the Use target for buckling. Ref 12 (teal economy rows), molded plastic.
**Pivot:** floor centre, passenger faces **+X**. Overall 0.62 W (Y) x 0.70 D (X) x 1.20 H. Built on a fixed footprint
so cabin upgrades can swap the seat later (ArtStyle "Cabin progression"). Budget 2,500 tris (belts 300 each).

| Part | Build | Swatch |
| --- | --- | --- |
| Feet | Rail 0.50 x 0.06 x 0.04 under each side, along X | `PanelSlate` |
| Legs | Four tubes r 0.025, floor to 0.36 | `ChromeTrim` |
| Seat pan | Box 0.56 (X) x 0.54 (Y) x 0.11, top at 0.47, bevel 4 cm (molded) | `CabinTeal` |
| Cushion | Box 0.50 x 0.48 x 0.04 on the pan, bevel 2 cm, 3 thin `Starlight` pinstripes across it (60s upholstery) | `CabinTeal` |
| Back | Box 0.12 x 0.54 x 0.74, rear-bottom at x -0.28, z 0.46, tilted back 12 deg, bevel 5 cm | `CabinTeal` |
| Headrest cover | Box 0.13 x 0.40 x 0.20 over the top front of the back (the 60s cloth "antimacassar") | `HullCream` |
| Armrests | Box 0.48 x 0.06 x 0.06 each side at z 0.66 on two small posts, chrome end caps | `CabinTeal`, caps `ChromeTrim` |
| Label plate | Rounded plate 0.16 x 0.10 x 0.01 on the rear of the back, top-centre | `HullCream`, 6 mm `Ink` border |
| Gibby badge | Placeholder badge r 0.08 on the rear of the back, under the label | see Shared part |

**Belt, two meshes, same pivot, no collision:**
- `SM_Cabin_Seat_BeltOpen`: two strap halves (0.05 x 0.008, `PanelSlate`) hanging over the pan's left and right edges to
  z 0.25, each ending in a 1.5x buckle tongue (0.07 x 0.05) in `HiVisYellow` (use me). Belt lamp: a dome r 0.035 on top
  of the seat back, `PanelSlate` (off).
- `SM_Cabin_Seat_BeltBuckled`: one strap across the lap at z 0.62 (constant `BELT_Z`, tuned by eye against the seated
  mannequin so it rides on the thighs), with a round buckle plate r 0.045 in `GoGreen` (circle = Go Green's shape). Same
  lamp dome in `GoGreen_Glow`.
- The lamp on top of the back is the main read: a crew member walking the aisle sees every seat's state from either
  end, through the passengers.

**Sockets:** `SOCKET_SitPoint` (pan top centre, x -0.03, z 0.47, facing +X), `SOCKET_Label` (on the label plate,
facing -X). TextRender seat id ("1A") world size 6 cm, Ink.
**Collision:** `UCX` pan block 0.70 x 0.66 x 0.47 (floor to pan top, includes armrest width), `UCX` back box following
the 12 deg tilt. Nothing above the pan inside the sitting space (the seated passenger lives there).

## 3. Bags

**Purpose:** the "cargo" of a passenger run: carried, thrown, stacked in the rack. Square = cargo, but softer bevels
than crates (personal belongings), flatter proportions, and no skids, so a bag never reads as a crate.
**All bags:** pivot bottom centre; one `UCX` box exactly the body (sizes below), so tops and bottoms are flat and they
stack. **Nothing sticks out of the top or bottom faces**: handles on the sides only, the tag lies flush on the top
(3 mm), feet are recessed studs inside the box. Handles `HiVisYellow`, 1.5x real size. Masses are set by
physics-netcode on the Blueprint (6 / 14 / 25 kg), not in the mesh.

**Luggage tag** (all three): a `Starlight` card 0.15 x 0.08 x 0.004 flush on the top face near the handle side, `Ink`
punch hole dot, a `ChromeTrim` cord (cyl r 0.004) running to the handle base. `SOCKET_Tag` on the card, facing +Z.
TextRender two lines, world size 2.5 cm, Ink: `L-01` / `PLOOM` (bag id and owner surname, from the placed actor).

| Mesh | Size X x Y x Z (m) | Look | Budget |
| --- | --- | --- | --- |
| `SM_Bag_CarryOn` | 0.45 x 0.30 x 0.20 | The airline's free flight bag (the promise). Body `ShuttleOrange`, bevel 5 cm (soft). `HullCream` side panel band round the middle with the Gibby badge (r 0.06) on both long faces. One big loop handle on +Y: an arch of 3 boxes, 0.20 wide, 0.07 out | 800 |
| `SM_Bag_Suitcase` | 0.70 x 0.45 x 0.25 | Hard-shell case lying flat. Body `CabinTeal`, bevel 3 cm. `HullCream` seam band 3 cm round the side faces. Bar handle on +Y (grip 0.18 long, r 0.02, on two posts), two `ChromeTrim` latches beside it, `ChromeTrim` corner bumpers on the 4 vertical edges | 1,000 |
| `SM_Bag_Trunk` | 0.90 x 0.55 x 0.50 | Steamer trunk, **flat lid** (a domed lid would not stack). Body `WalnutVeneer`, bevel 2 cm. Two `PanelSlate` bands round it, `ChromeTrim` corner caps (8), one `ChromeTrim` hasp on +Y. Crate-style `HiVisYellow` bar handles on +/-X | 1,200 |

**Readability:** from across the dock the three read by size and colour (orange / teal / dark walnut, distinct in
grayscale); up close the tag names the owner. In first person you mostly see the top face, so the tag is there.

## 4. Gate (home dock, folder "Gate")

All face **-Y** like `SM_Dock_Clock`, pivot floor centre unless stated.

**`SM_Gate_DepartureBoard`** (built from the clock's code, wider and taller; the clock's four digit cards can't hold
rows). 3.2 W x 0.3 D x 3.4 H. Face `Ink` 3.0 x 1.3 centred z 2.5, `ShuttleOrange` frame (as the clock), `HullCream`
header 2.6 x 0.3 at z 3.25 with baked `Ink` "DEPARTURES" (cap 0.16) and a Gibby badge r 0.12 at its left end. Three
rows of flip cards at z 2.9 / 2.5 / 2.1: each row 14 `Starlight` cards 0.18 x 0.28 with 1 cm gaps and an `Ink` split
line (the clock's card). Two `ChromeTrim` legs r 0.05, `PanelSlate` feet. Sockets `SOCKET_Row1..3` at each row's left
end; TextRender left-aligned, world size 0.18 (readable from the far end of the dock), Ink. Row content is the coder's;
suggested: `FLT 101  GIBBY'S ORBITAL DEPOT` / `GATE 1  BOARDING` (`FINAL CALL`, `DEPARTED`) / `DEPARTS 02:45`. One UCX
around the face and header, one per leg. 1,500 tris.

**`SM_Gate_BagDropMat`**: 2.8 x 1.0 x 0.02 slab, bevel 5 mm. `CabinTeal` with a 6 cm `HullCream` border, baked
`HullCream` "BAG DROP" (cap 0.16) along the -Y edge, two `HullCream` boomerangs between the bag spots. Not a reserved
colour: it is where bags wait, not a goal. One UCX the size of the slab. 600 tris.

**`SM_Gate_Sign`** ("GATE 3 - GOPHER SPACELINES"; it read GATE 1 until 27 Dec 2026, see `EarthLaunch_DomeTerminal_Brief.md` Review 8, S1: the boarding deck is Gate 3): Googie sign on two legs. Board 2.4 x 0.12 x 0.8, bevel 6 cm,
`ShuttleOrange`, centred z 2.6. On both faces: a Gibby badge r 0.3 at the left; baked `HullCream` "GATE 3" (cap 0.30)
and "GOPHER SPACELINES" (cap 0.10) under it; a `CabinTeal` swoosh under the text. A boomerang fin on top (`HullCream`,
flat prism, swept back), a small starburst r 0.25 in `Starlight_Glow` on a chrome stalk at the right end (a neon sign,
same precedent as the dock pylon; keep the rays short and blunt so it doesn't read as danger). `ChromeTrim` legs r 0.05
to the board, `PanelSlate` feet. UCX: board, two legs. 1,500 tris.

**`SM_Gate_GibbyPoster`** (a dawdle point): a sandwich-board easel. Card 0.8 x 0.03 x 1.2, bottom at z 0.55, tilted
back 10 deg, on a `WalnutVeneer` A-frame (two legs front, one back). Face, all flat prisms 3 mm proud: `HullCream` card,
`ShuttleOrange` top band with baked `HullCream` "GO-PHER THE STARS!" (cap 0.06), a big Gibby badge r 0.22 centred on a
`Starlight` 8-ray starburst (blunt rays), a `CabinTeal` rocket silhouette (`bm_prism` bullet with three fins) swooshing
up the right edge, baked `Ink` "GOPHER SPACELINES" (cap 0.05) at the bottom. The reality: a 10 cm strip of `Regolith`
tape across one top corner. Back face plain `HullCream`. UCX: card box, one leg-footprint box. 900 tris.

## 5. Cabin (folder "Cabin")

**`SM_Cabin_LuggageRack_Floor`**: 2.0 x 1.5 x 0.015 plate, bevel 4 mm, `HullCream`. A 6 cm `SignalBlue` border inset
5 cm and a `SignalBlue` diamond 0.3 at the centre (a delivery zone, same language as the dock's unload bays; see
"Clashes"). Baked `Ink` "LUGGAGE" (cap 0.16) along the aisle edge (-Y). One flat UCX. 400 tris.

**`SM_Cabin_LuggageRack_Frame`**: same footprint, 2.0 tall. Four `ChromeTrim` posts r 0.03, top rails r 0.025 all
round, a mid rail at 0.9 m on the back and both short sides; the aisle side (-Y) open for loading. A hanging sign
0.8 x 0.03 x 0.25 on the front top rail, both faces: `HullCream`, baked `Ink` "LUGGAGE" (cap 0.08), a suitcase icon
(two rounded rects) and a `SignalBlue` diamond. Pivot floor centre. UCX: the four posts and the three mid rails (bags
stack against them); no UCX on the top rails. editor-operator: keep the wall-side posts at least 0.15 m off the hold
wall (the roof arc starts at 1.4 m and would cut a 2 m frame). 800 tris. The `AHoldVolume` (2 x 1.5 x 2) is separate.

**`SM_Cabin_SeatBeltSign`** (housing) + `SM_Cabin_SeatBeltSign_FaceOn` / `_FaceOff` (same pivot). Housing 1.0 W x
0.10 D x 0.30 H rounded box, bevel 3 cm, `PanelSlate`, a `ChromeTrim` bezel ring around the face. Pivot: centre of
the back (mounting) face; face points -Y. Mount on the bulkhead or ceiling at about 2.5 m.
- Face (0.92 x 0.22 inset, 5 mm proud): a belt icon at the left (two strap halves meeting at a round buckle, 0.2 tall),
  baked "FASTEN SEAT BELTS" (cap 0.07), and a round lamp lens r 0.04 at each end.
- **On:** face and lenses `Starlight_Glow`, icon and text `Ink`. **Off:** face and lenses `PanelSlate`, icon and text
  `StationPanel`. The value flips dark to bright, so the switch reads in grayscale and from the back of the cabin.
  editor-operator may add a small warm PointLight toggled with it.
- Could: a second, identical housing beside it whose face says "OXYGEN" with a `Regolith` tape X and a small
  "OUT OF ORDER" card (`HullCream`, Ink text). Pure reality joke, never lit.
- No collision on the faces; one UCX on the housing. 700 tris total.

## Text and tone (signage voice)

Signs say the job in two to four words; the joke goes in a small second line or on the poster, never in the way of
the instruction. Cheery, confident, slightly too honest. No real airlines, brands, people or slogans.

1. Gate sign sub-line: **"NOW DEPARTING EARTH. EVENTUALLY."**
2. Bag drop: **"YOUR LUGGAGE IS IN SAFE HANDS. OURS."**
3. Seat belt card under the sign: **"CREW-KEY BELTS: FOR YOUR SAFETY AND OUR LIABILITY"**
4. Departure board remark: **"ON TIME (ESTIMATED)"**, and at final call: **"THE STARS WAIT FOR NO ONE"**
5. Poster tagline: **"GO-PHER THE STARS! LEGROOM SOLD SEPARATELY."**

## Gameplay readability checklist (art-director reviews against this)

- Seat belt state readable from either end of the aisle (the top lamp), with passengers seated.
- Each passenger tellable apart by hat silhouette and body value from 6 m, mid-launch shake.
- Bag type readable by size and colour from 10 m; the owner on the tag readable at arm's length (about 1 m).
- Board rows readable from the queue at the far end of the dock; FINAL CALL obvious.
- LUGGAGE rack reads as "put it here" from the cabin door; the BAG DROP mat does not read as a goal.
- Grayscale render of the cabin and the gate: the lamp, handles and hats are the strongest contrasts.

## Deliverables

FBX for: `SM_Pax_Hat_Fedora`, `SM_Pax_Hat_Pillbox`, `SM_Pax_Hat_SunHat`, `SM_Pax_Hat_Bowler`, `SM_Cabin_Seat`,
`SM_Cabin_Seat_BeltOpen`, `SM_Cabin_Seat_BeltBuckled`, `SM_Bag_CarryOn`, `SM_Bag_Suitcase`, `SM_Bag_Trunk`,
`SM_Gate_DepartureBoard`, `SM_Gate_BagDropMat`, `SM_Gate_Sign`, `SM_Gate_GibbyPoster`, `SM_Cabin_LuggageRack_Floor`,
`SM_Cabin_LuggageRack_Frame`, `SM_Cabin_SeatBeltSign`, `SM_Cabin_SeatBeltSign_FaceOn`, `SM_Cabin_SeatBeltSign_FaceOff`.
Unreal: `M_Pax_Placeholder` and the five `MI_Pax_*`. A preview render (a seat row with both belt states, the three bags
stacked, the gate set, the four hats in a row and in grayscale), a README table update, and the import report.
Then art-director reviews the renders before editor-operator places anything.

## Clashes with `Docs/ArtStyle.md` (and how this brief settles them)

1. **"LUGGAGE rack ... a Hi-Vis floor plane"** (spec, Test level): Hi-Vis Yellow means "grab, press or use this". A
   drop zone is an objective, which is Signal Blue with a diamond, the same as the dock's unload bays. This brief uses
   Signal Blue; the spec should be updated.
2. **"Tinted in muted palette colours"**: the palette has no muted swatches. This brief uses existing soft neutrals
   (Regolith, Sunset Haze, Panel Slate, Walnut Veneer, Station Panel) via the palette texture. A real muted passenger
   set is an open question for the final human passengers.
3. **Palette-texture rule vs the mannequin:** its UVs can't point at swatch cells, so `M_Pax_Placeholder` samples the
   palette at a constant UV instead of taking a hex. Rule kept.
4. **"Random tint and hat"** (spec, Decision 2): random pairs can land dark-on-dark and players can't learn faces. This
   brief gives fixed looks per roster entry; open question for game-designer.
5. **Gibby badge and poster:** Gibby's design is not final (ArtStyle requires a check against known gopher mascots), so
   both use a placeholder "G" badge with no gopher face.
6. **Passenger proportions:** ArtStyle says passengers share the crew's stylized ~3-heads-tall proportions; the
   template mannequin is realistic. Accepted for the placeholder only.
7. **Departure board as "a copy of `SM_Dock_Clock`":** the clock's four digit cards can't hold text rows, so the board
   is a new mesh built from the clock's code, same look.

## Review (art-director, 16 Dec 2026)

**Verdict: APPROVED WITH FIXES FOR LATER.** Nothing blocks import or placement. Reviewed
`Art/FirstPlayable/Renders/06_PassengerBoarding.png`, `06_PassengerBoarding_Gray.png`, `07_CabinMockup.png` and the
README passenger section against this brief and `Docs/ArtStyle.md`.

**What works.** Palette-only throughout; reserved colours only for their meaning (Hi-Vis tongues and handles, Go Green
buckle and lamp, Signal Blue rack zone, no Hazard Red). The seat is a proper golden asset: molded teal, chrome legs,
pinstripes, cream antimacassar, label plate and badge all read, and the cabin mockup sells the 60s economy row. The
belt lamp flips dark slate to bright glow and reads in grayscale from behind the rows. The four hats pass the
silhouette test (pinched fedora, tipped drum, huge disc, dome). The three bags read by size and colour and stack flat.
The gate set has the Googie promise (orange board, fin, starburst, poster) and the joke lines sit small under the
instruction, as the tone rules ask. Belt sign: lit/unlit flips value cleanly.

**Deviations, all accepted:**
- Section number 6 instead of 5: fine.
- `MI_Palette_Sign` (EmissiveStrength 1.5) on the lit belt-sign face: accepted and now a rule in ArtStyle
  ("Two emissive strengths").
- Long lines split onto two lines: fine.
- Joke lines baked as text on the gate sign, bag-drop mat and poster: fine (static signs). Departure-board remarks
  stay TextRender.
- Seat-belt card line and the OXYGEN housing not built: fine, they were optional. Kept on the later list below.
- Triangle budgets over on carry-on, board, gate sign, poster, rack frame and belt sign: soft concern on static
  props, accepted for placeholders.

**Fixes for later** (next pass on this kit, after first placement; none block it):

| # | Fix | Why | Owner |
| --- | --- | --- | --- |
| 1 | Belt lamp dome r 0.035 -> r 0.05 (1.5x rule), and raise it 2 cm so it clears the seat-back top bevel | It is the main belt-state read; at the far end of the aisle it is a few pixels. Check it from the **front** of the cabin with seated mannequins: if heads hide it, add a second small lamp on the aisle-side armrest end (same pair of meshes) | pipeline-artist; editor-operator checks in PIE |
| 2 | Gate-sign starburst: fewer, shorter, thicker rays with blunt tips (8 rays, length about 0.6 of now, width x2) | Thin white rays on the dark sky read as an asterisk / spike, i.e. "danger" | pipeline-artist |
| 3 | Passenger looks: P-05 Gladys -> Walnut + Pillbox, P-06 Hank -> Station Panel + Bowler (table above updated) | The old pairs duplicated P-02 and P-03 in grayscale | pipeline-artist (README table, preview sheet); editor-operator when wiring `APassengerCharacter` |
| 4 | Tris: baked text at `resolution_u=1` for any line with cap < 0.08 m; Gibby badges under r 0.1 at 12 segments | Brings carry-on, poster, gate sign and board toward budget with no visible change | pipeline-artist |
| 5 | Show the carry-on's +Y loop handle in the next preview | Not visible in any current render; can't confirm the Hi-Vis read | pipeline-artist |
| 6 | Build the optional OXYGEN housing ("OUT OF ORDER" card, Regolith tape X) and the belt-card line | The cut-corner reality is thin inside the cabin; this is the cheapest joke there | pipeline-artist, when the cabin gets its next art pass |

**After placement, art-director wants:** one in-game screenshot down the aisle from each end (belts mixed, sign on),
one of the gate from the queue end with the board rows filled (including FINAL CALL), and grayscale versions of both.
