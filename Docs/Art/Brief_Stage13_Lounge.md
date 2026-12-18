# Art brief: stage 13, Gibby's Starview Lounge, the shore leave post and the repeater

**For:** pipeline-artist (models), editor-operator (placement, lights, NavMesh, the rail cut), gameplay-coder (sockets,
states, sounds). **From:** art-director, 18 Dec 2026 (Claude, while Jake was away; change any call).
**Spec:** `Docs/PassengerExtras_Plan.md` section 3, "Stage 13", especially "The place" and "Content".
**Style:** `Docs/ArtStyle.md`. That covers the company brand, the orbit station palette, the reserved colours, the lamp
rules, the signage voice and "the cabin is the promise". **Kit conventions:** as `Docs/Art/ShipLayout_Brief.md` and
`Docs/Art/Docking_Brief.md`:
- one `MI_Palette` slot; glass on slot 1 (`M_Windshield_Glass`);
- Blender metres, +Z up;
- sibling meshes for lamp states;
- sockets on the meshes.

**No new palette cells.**
**Golden assets to compare against:**
- `SM_Cabin_Seat` and the cabin finish: walnut dado, orange stripe, teal carpet. The lounge is the promise.
- `SM_Depot_Berth`: the depot's Googie look.
- `SM_HullBoard`: a 60s instrument you read at a glance, for the post.

**Sketch:** `Docs/Art/Stage13_Lounge_Sketch.png` (+ `_Gray`), from `Docs/Art/stage13_lounge_sketch.py`. It is a top-down
view in world cm of the depot as built.

## The look in one line

A 60s roadside observation lounge bolted to a space station:
- a picture window that turns out to be a painted backdrop;
- coin telescopes pointed at the painting;
- vending machines, a photo booth and a cardboard Gibby;
- out on the berth, a parking-meter pillar with flip digits and a big red horn button that counts everyone home.

## The berth as built, and what this brief assumed

I read the depot from the actor dump of 18 Dec 2026, 02:57 (`Saved/TestBridge/outbox.txt`, the `AR_*` and `RP_*` actors
in the Depot folder). I read the F7 berth from `Docs/Art/Docking_Brief.md` section 4 and the blocking-box table in
`Docs/ShipFlightDamage_Plan.md` "Level setup for editor-operator".

**Frame used everywhere:** the ship exterior transform, world (0, -400, 35), yaw -90, in both test levels. World = (HF Y,
-400 - HF X, 35 + HF Z).
- HF +X is toward the nose and HF +Y is starboard.
- So world +X is starboard, world -X is port, and world +Y is aft, away from the ship, over the berth.

| Thing (as built) | World (cm) | HF (cm) |
| --- | --- | --- |
| Rear door | opening X -90 to +90 at Y -390 | X 0 to -10 (aft face) |
| Berth deck `AR_Berth_Deck` (8 x 10 m) | X -400 to +400, Y -400 to +600, top Z 35 | X -10 to -1,000, Y -400 to +400 |
| Rails | port X -410 to -400 and starboard X 400 to 410, full length; far Y 600 to 610; hull stubs at Y -400 to -390, \|X\| 205 to 405; top Z 135 | |
| F7 collar ring walls | X +-94 to +-108, Y -387 to -345 | X -13.5 to -55.5 |
| F7 pylons | (+-300, -210), 40 x 40, up to Z 580 | (-190, +-300) |
| F7 lower and upper arms | collar (+-106, -351) to pylon (+-290, -185), at Z 41-69 and Z 220-250 | |
| DELIVERIES pad | X -200 to +200, Y 200 to 400 | |
| Desk + SIGN button | (320, 300), starboard | |
| Depot clock | X -390 to -350, Y 172 to 428, 3.3 m tall, against the port rail | |
| Pump | (-310, 540): the **port** far corner | |
| Fuel port | at the hull, HF Y +120 (starboard) | |
| Engine pods | X +-310, r 34, aft end at Y -320 | X -80 to 160, Y +-310 |
| Wings | span 9 m (tips at X +-450), trailing edge from HF X 40 | |

**Where the plan's ASCII is wrong:**
1. **The pump is on the port side** (the port far corner), not across from the lounge. So "port side, away from the pump"
   can't both hold. The port side still works:
   - The archway is near the ship (Y -20) and the pump is 5.6 m further aft.
   - The hose runs from the port far corner to the starboard fuel port, so it never crosses the passengers' walk (see the
     sketch).
2. **The DELIVERIES pad is in the middle of the deck** (Y 200-400), not on the far side. Crates go straight aft from the
   door. Passengers peel off to port just past the collar ring. The two streams split at the ring.
3. **The post can't stand where the plan put it** ("2 m port of the door frame, 1.5 m out" = world (-290, -250)).
   - That spot is inside the pocket between the port collar wall, the port arms and the port pylon, 40 cm from the
     pylon.
   - The lower arm there is a 30 cm trip bar.
   - **The post moves to world (-170, -220):** 2.4 m from the door, just outside the arm pocket, beside the walk.
4. The archway's centre is **world (-410, -20)**, 5.6 m from the rear door (the plan's 5-7 m).

**Corrected layout** (top-down; the ship at the top, aft is down, port is left):

```
                              +-----------------  SHIP  -----------------+
                              |  pod                rear door        pod |
   +------ GIBBY'S STARVIEW LOUNGE (12 x 10 m) ------+-[collar]---------------------------------+
   | rock                                    | pylon        pylon          |
   |                   B1                    |      POST (-170,-220)       |
   | W  T1                               ARCHWAY (3 m, centre -410,-20)    |
   | I                                       |                                 |
   | N  T2              B2            V1     | clock  [ DELIVERIES pad ]   desk|
   | D                                V2     |                                 |
   | O  T3                            V3     | pump              berth 8 x 10 m|
   | W         BE GIBBY  [BOOTH]             +---------------------------------+
   +-----------------------------[STAFF ONLY]+
                                 | corridor 6 m, dead end |
```

**Assumed and to be checked by editor-operator before anything is placed:**
- **Same depot layout in both levels** (the dump is `Lvl_PassengerRun`'s Depot folder).
- **`Dock_Platform` (the home dock, tag `ShipExterior_Dock`) has bounds out to world X -510.** The lounge's port wall
  runs X -410 to -430 and its floor goes to X -1410. If any `Dock_Platform` collision is live at the depot, it makes
  invisible walls in the lounge: turn it off at the depot.
- **The pump's bounds reach world X -438** (its hose and holster geometry). Check that the hose's cosmetic cable can't
  poke through the lounge's near wall behind the pump. The wall's deck-side face is at X -410.

## Calls (overrule any)

1. **The view is painted.** The "window card" is literally a card: a Googie picture window, and behind the glass a painted
   backdrop with a 60s poster planet. Visitors see the promise first. Then they see the gags:
   - a tape seam down the middle;
   - one top corner curling off to show plywood and a stencil, BACKDROP 2 OF 2;
   - a brass plaque under the sill: ACTUAL VIEW MAY VARY.

   The coin telescopes point at the painting.
2. **The lounge is the cabin's finish on a Googie shell:**
   - inside: Hull Cream walls, a walnut dado with the orange stripe, a Cabin Teal carpet with orange boomerangs, and
     sputnik lamps;
   - outside: the depot's Station Panel with an orange fascia;
   - the arch: a Shuttle Orange parabola.
3. **The archway's sign is a double-sided blade sign** sticking out over the deck, so it reads from the rear door and from
   the deck's far end. The arch's lintel carries the instruction RETURN AT THE HORN / (WE MEAN IT).
4. **A roll-down shutter closes the archway on runs with no shore leave** (LOUNGE CLOSED / PASSENGER RUNS ONLY). Without
   it, the gap cut in the port rail opens the deck to the lounge on cargo runs.
5. **The post is a 60s parking-meter pillar** with two faces: one looks at the rear door, the other at the archway.
   - The ABOARD digits and the FREE TIME clock are on both faces.
   - The horn button is on its top: a Hazard Red mushroom (alarm) on a Hi-Vis collar (press this).
   - A brass horn bell is on its crown.
6. **Flip digits are Ink cards with Starlight figures**: mechanical and never lit. The only coloured card is RECALL
   (Hazard Red). It drops over the clock when the horn sounds.
7. **One Go Green ALL ABOARD lamp** on each face of the post, lit only after the horn when everyone is aboard. It is
   steady. It is the only lit lamp on the post.
8. **The STAFF ONLY door is propped open.** A PLEASE KEEP CLOSED plate is on the leaf, and it is wedged open. That is how
   people get lost. The third vending machine hides the door from the archway.
9. **The corridor's light flickers irregularly.** That is a room light failing, not a signal. **Only red lamps blink to a
   rhythm**, so the flicker is random and the second fixture is simply dead.
10. **Gibby's face is never shown** (ArtStyle open question 2: no final design). The cardboard Gibby is a face-in-hole
    board, BE GIBBY!: cap, ears, uniform and thumbs-up round an empty face hole. Players and passengers supply the face.
11. **No plants** (the palette's only greens are reserved). The corner dressing is a GENUINE MOON ROCK (REPLICA) display.
12. **Gags in the set (seven, no more):** ACTUAL VIEW MAY VARY (+ the seam and curl), TWO MINUTES OF WONDER, OUT OF ORDER /
    KEEPS YOUR COIN, BE GIBBY!, PLEASE KEEP CLOSED (propped open), PRESS TO END THE FUN, GENUINE MOON ROCK (REPLICA).

## Part list and budgets

| Asset | Priority | Tris | Notes |
| --- | --- | --- | --- |
| `SM_Lounge_Shell_Interior` | Must | 5,000 | floor, carpet inlays, inner wall faces, dado, ceiling, window frame and mullions, archway reveal |
| `SM_Lounge_Shell_Exterior` | Must | 2,500 | outer wall faces, roof, fascia, the arch's outer face; the only part the approach needs (see "For physics-netcode") |
| `SM_Lounge_Archway` | Must | 2,500 | parabolic arch, lintel plate, blade sign, starburst |
| `SM_Lounge_ArchShutter` | Must | 300 | down on runs with no shore leave |
| `SM_Lounge_WindowCard` | Must | 1,500 | the painted backdrop, the seam, the curl, the plaque |
| `SM_Lounge_WindowGlass` | Must | 60 | slot 1 |
| `SM_Lounge_Telescope` | Must | 1,000 | placed x3 |
| `SM_Lounge_Vending_Fizz`, `_Snax`, `_Sundae` | Must | 1,300 each | three bodies, one each |
| `SM_Lounge_PhotoBooth` | Must | 1,800 | with the curtain and the stool |
| `SM_Lounge_PhotoBooth_Flash_Off` / `_On` | Could | 60 each | the flash lens |
| `SM_Lounge_GibbyBoard` | Must | 500 | face-in-hole board |
| `SM_Lounge_Bench` | Must | 900 | placed x2 |
| `SM_Lounge_SputnikLamp` | Must | 700 | placed x3 |
| `SM_Lounge_MoonRock` | Should | 400 | display pedestal |
| `SM_Lounge_Poster_ShoreLeave` | Should | 60 | one poster |
| `SM_Lounge_HornSpeaker` | Must | 300 | placed x2 (lounge wall, arch top) |
| `SM_Lounge_StaffDoor` | Must | 800 | frame, propped leaf, wedge, plates |
| `SM_Lounge_Corridor` | Must | 1,500 | shell, NO EXIT end sign |
| `SM_Lounge_CorridorLamp_On` / `_Off` | Must | 150 each | placed x2 (one flickers, one dead) |
| `SM_Lounge_SupplyCrate` | Must | 200 | placed x6 (3 stacks of 2), static |
| `SM_Lounge_MopBucket` | Should | 500 | static |
| `SM_ShoreLeavePost` | Must | 2,500 | pillar, console, mast, two-faced head, horn bell |
| `SM_ShoreLeavePost_HornCap` | Must | 200 | the mushroom; code pushes it 2 cm |
| `SM_ShoreLeavePost_Lamp_Off` / `_On` | Must | 60 each | placed x2 |
| `SM_Flip_Card_0` ... `_9`, `_Blank`, `_Slash` | Must | 200 each | the flip-digit kit (post and repeater) |
| `SM_Flip_Word_Aboard`, `_SoulsAboard`, `_Recall`, `_Blank` | Must | 300 each | word cards |
| `SM_Flip_FlapTop` | Could | 40 | the falling half-flap for the flip motion |
| `SM_Cabin_AboardRepeater` | Must | 300 | the plate over the inner door |
| `T_Pax_Asleep_Zzz` | Must | - | 128 px icon (Pillow) |

Lounge set total about 27,000 tris; post with cards about 6,000.

## 1. The lounge shell

**Build frame:** HF, pivot = the HF origin, like the berth. Place the shell, the archway, the window card and glass, the
shutter and the corridor at the ship exterior transform (world (0, -400, 35), yaw -90) with no offsets.

| Part | Build (HF cm) | Swatch |
| --- | --- | --- |
| Footprint | Outer X -60 to -1,260 (12 m), Y -410 to -1,410 (10 m). Inner X -80 to -1,240, Y -430 to -1,390. Walls 20 thick | |
| Floor | Top at Z 0 (flush with the deck). It runs from Y -400 so it laps the deck edge under the archway (no step). Carpet inside the skirting border; a 40 cm tile border along every wall and across the archway threshold | carpet `CabinTeal` 0.8; border `StationPanel` |
| Carpet inlays | Twelve flat Shuttle Orange boomerangs (90 x 30, 2 mm proud), scattered, none under a prop | `ShuttleOrange` |
| Inner walls | Cream above a walnut dado 0-90 with an orange stripe 90-105, 2 proud (the cabin's finish, a bit taller) | `HullCream`, `WalnutVeneer`, `ShuttleOrange` |
| Ceiling | Slopes up from Z 300 at the near (archway) wall to Z 380 at the window wall. Three chrome ceiling roses for the lamps | `StationPanel`; roses `ChromeTrim` |
| Window | Far wall (inner face Y -1,390), opening X -180 to -1,140 (9.6 m), sill Z 70, head Z 300. Chrome frame 8 wide, three chrome mullions 8 wide at X -420, -660 and -900, and a 20 cm walnut sill shelf at Z 70 | `ChromeTrim`, `WalnutVeneer` |
| Outer walls | Station Panel; a Shuttle Orange fascia band 30 tall under the roof edge; the roof sloping with the ceiling, outer top Z 330 (near) to 410 (window side) | `StationPanel`, `ShuttleOrange`; roof `PanelSlate` |

**Collision:** UCX boxes:
- the floor slab;
- the near wall in two pieces either side of the archway, plus a lintel box above Z 270;
- the ship-end, aft and window walls (the window as a solid box at the glass);
- the ceiling.

**Grey:** carpet 104, walls 235, dado 98, window sky 27. A passenger in any of the five muted passenger tints reads on at
least one of carpet, wall or window. Check the Panel Slate passenger (82) standing on carpet against the dado: their head
is above the dado, on cream.

## 2. The archway: `SM_Lounge_Archway` (+ shutter)

| Part | Build (HF cm) | Swatch |
| --- | --- | --- |
| Arch | Parabolic opening 300 wide at the floor (X -230 to -530), apex Z 270. The band is 25 wide and 50 deep (it stands 15 proud of both wall faces), bevel 3. Chrome edge strips 2 wide on both outer edges | `ShuttleOrange`, `ChromeTrim` |
| Lintel plate | On the deck side, over the apex, 200 x 40 at Z 282-322: **RETURN AT THE HORN** (Ink, cap 8) / **(WE MEAN IT)** (Ink, cap 3) | `HullCream`, `Ink`, `PanelSlate` lip |
| Blade sign | Double-sided, at X -380, sticking out over the deck from Y -410 to -300 (110 out), Z 300 to 460, 12 thick, on two chrome brackets from the wall. A boomerang outline (orange border 6, chrome edge). On both faces: **GIBBY'S** (cap 12) / **STARVIEW** (cap 24) / **LOUNGE** (cap 16), Ink on cream, with a G badge r 12 (the placeholder badge) | `HullCream`, `Ink`, `ShuttleOrange`, `ChromeTrim` |
| Starburst | On the blade's top at Z 490: eight chrome spikes 25 long round a Starlight glow ball r 6 (the depot spire's motif, steady) | `ChromeTrim`, `Starlight_Glow` |
| Horn speaker | `SM_Lounge_HornSpeaker` on the lintel's top centre, bell toward the deck (socket `HornSpeaker_Out`) | see section 8 |

**The rail cut (editor-operator):** split `AR_Rail_Left` (world X -410 to -400, Y -400 to 600). Keep Y -400 to -190 and
Y 150 to 600. The arch's jambs stand in the gap (world Y -190 to -170 and 130 to 150).
**Clearances:**
- The blade sign is 1.9 m (along the ship's axis) from the port pylon and the top beam.
- The depot clock is 22 cm aft of the aft jamb, inside the rail.

**`SM_Lounge_ArchShutter`:**
- **Build:** a slatted Panel Slate panel cut to the parabola, 4 thick, hung 10 cm inside the arch. Horizontal grooves
  every 10 cm.
- **Card:** a Hull Cream card at eye height: **LOUNGE CLOSED** (Ink, cap 10) / **PASSENGER RUNS ONLY** (Ink, cap 3).
- **Collision:** one box filling the opening.
- **States:** shown on runs with no Shore Leave phase; hidden (no collision) on passenger and mixed runs.

**Grey:** the orange arch (145) on the Station Panel wall (212) and the cream blade sign (235) with Ink letters read from the
rear door. The blade is 43 degrees off its face from the door, so the letters are big.

## 3. The window card: `SM_Lounge_WindowCard` + `SM_Lounge_WindowGlass`

**Glass:** one plane on slot 1 (`M_Windshield_Glass`) 2 cm inside the window wall's inner face. Its glints sell "window".

**Card:** a flat painted backdrop 20 cm behind the glass, filling the opening, all geometry (no texture), all **matte 0.8**:

| Part | Build | Swatch |
| --- | --- | --- |
| Sky | The card's ground | `Ink` (the painted night) |
| Stars | About 60 flat four-point sparkles, 3 to 9 cm, more toward the top | `Starlight` |
| Planet | Centre HF X -800, Z 195, disc r 75, 32 segments. A flat 60s poster crescent shadow on its lower right (a second disc offset 18 cm, clipped to the planet) and three wavy cloud bands | body `EarthSky`, shadow `CabinTeal`, clouds `Starlight` |
| Ring | Ellipse 230 x 46, tilted 12 degrees, band 9 wide, passing behind the planet's top and in front of its bottom; an orange inner stripe 3 wide | `SunsetHaze`, `ShuttleOrange` |
| Moon | Disc r 18 at X -380, Z 250, three flat crater discs | `Regolith`, craters `RockDust` |
| Tape seam | A vertical strip 6 wide, full height, at X -540 (in the second pane, not behind a mullion), 2 mm proud | `Regolith` (tape) |
| Curl | The top aft corner (X -1,100 to -1,140, Z 260 to 300) folds 35 degrees toward the glass. Its back shows plywood with the stencil **BACKDROP 2 OF 2** (Ink, cap 3) | `WalnutVeneer`, `Ink` |
| Plaque | On the sill front, centred under the planet: 40 x 8 brass-look plate **ACTUAL VIEW MAY VARY** (Ink, cap 2.5) | `ChromeTrim`, `Ink` |

**Grey:** planet 191 and ring 195 on sky 27: the brightest, highest-contrast thing in the room, so eyes go to the window
and to the telescopes in front of it.

## 4. Coin telescope: `SM_Lounge_Telescope` (x3)

**Silhouette:** a 60s two-eyed viewer on a post: a friendly face shape (round = friendly) at head height.
**Pivot:** the base's floor centre. +X = the way it looks (toward the window), +Z up.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Base | Round plinth r 28 x 6, four bolt heads | `PanelSlate`, bolts `ChromeTrim` |
| Post | r 6 to Z 115 | `ChromeTrim` |
| Coin box | 18 W x 24 H x 14 D on the viewer side (-X), Z 90 to 114: **ONE COIN** (cap 2.5) / **TWO MINUTES OF WONDER** (cap 1.2); a chrome slot | `HullCream`, `Ink`, `ChromeTrim` |
| Yoke | A chrome U holding the head, pivot Z 140 | `ChromeTrim` |
| Head | 44 W x 26 H x 34 D, round ends, bevel 3, centre Z 150; a visor brim over the front | `ShuttleOrange` |
| Eyepieces | Two tubes r 4.5 x 8 on the -X face at Y +-7, Z 156, with rubber cups | `Ink` |
| Lenses | Two hoods r 10 on the +X face, chrome rims, dark lenses | `ChromeTrim`, `DeepSpaceGlass` |

**Sockets:**
- `Eyepiece` (-X face, Z 156: the head target for the look idle);
- `Attract` (local (-65, 0, 0), +X toward the telescope: the stand point).

**Collision:** a box round the plinth, a thin box up the post, a box round the head.
**Grey:** the orange head (145) against the painted sky (27).

## 5. Vending machines: `SM_Lounge_Vending_Fizz`, `_Snax`, `_Sundae`

**Pivot:** floor centre of the footprint. +X = the front, +Z up. **Size:** 100 W x 80 D x 195 H, back flat to the wall.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Body | Box with the top front edge rounded r 20 and a 3 cm plinth | Fizz `ShuttleOrange`; Snax `CabinTeal`; Sundae `WalnutVeneer`; plinth `PanelSlate` |
| Header | Cream panel 90 x 20 at Z 172 to 192 with the name: **GIBBY FIZZ** / **CRATER SNAX** / **FREEZE-DRIED SUNDAE** (Ink, cap 9; Sundae cap 6) | `HullCream`, `Ink` |
| Window | 60 W x 120 H (Z 45 to 165), glass on slot 1, chrome frame. Five shelves of product blocks behind it: Fizz orange cans with a cream band (6-sided); Snax Sunset Haze and walnut bags (wedges); Sundae Starlight and Earth Sky cups | `ChromeTrim`, product swatches as stated |
| Coin panel | 25 W column right of the window, Z 70 to 165: coin slot, six square buttons 6 x 6 with Ink numbers, a return lever | `ChromeTrim`; buttons `HullCream`, `Ink` |
| Tray | A flap 50 x 18 at Z 12 to 30 | `Ink` |
| Sundae extras | An **OUT OF ORDER** card taped across the window's top corner (Hull Cream, Ink, cap 5) / **KEEPS YOUR COIN** (cap 2), two Regolith tape strips | as stated |

The buttons are for passengers, so **no Hi-Vis** on any machine.
**Sockets:**
- `Button` (Z 120 on the coin panel, for the press idle);
- `Tray`;
- `Attract` (local (+105, 0, 0), +X back toward the machine).

**Collision:** one box. **Grey:** 145, 104 and 98 bodies on the cream wall (235): all three read. Fizz and Snax are told
apart by header text and products, which is fine for dressing.

## 6. Photo booth: `SM_Lounge_PhotoBooth` + BE GIBBY board `SM_Lounge_GibbyBoard`

**Booth** (pivot: floor centre; +X = the opening's direction):

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Box | 110 W x 100 D x 210 H; walls 6 thick; three vertical orange stripes 8 wide on each side | `HullCream`, `ShuttleOrange` |
| Fascia | A curved sign on the top front: **PHOTOS** (Ink, cap 12) / **4 POSES . 1 COIN** (cap 3) | `HullCream`, `Ink` |
| Opening | 70 W x 190 H on +X | |
| Curtain | Three folds hanging from a chrome rail at Z 195 down to **Z 45, so the feet show**, covering two thirds of the opening. The open third is on the window side (world -X) | `CabinTeal`; rail `ChromeTrim` |
| Inside | A round stool r 18, seat Z 50, chrome post; on the back wall a camera window r 10 at Z 150 in a chrome ring, a chrome flash dish r 14 at Z 180 | `CabinTeal` seat, `ChromeTrim`, `Ink` |
| Outside | On the room-side wall: a photo-strip display (4 frames, the G badge and three dummy portraits in flat colours), and a print slot with a strip hanging out | `HullCream`, `Ink`, palette flats |

**Sockets:**
- `Attract` (on the stool: local (-20, 0, 0) at floor level, facing -X, toward the back wall and its camera);
- `Sit` (the stool top);
- `Flash` (the dish centre).

**Collision:** the side walls, the back wall and the roof as boxes; the opening free. **The curtain has no collision**
on any channel, so the crew's Use trace reaches an engrossed passenger behind it.
**Flash (Could):** `SM_Lounge_PhotoBooth_Flash_On` (a `Starlight_Glow` lens) shown for 0.1 s per pose with the pop sound.

**BE GIBBY board** (pivot: the foot's floor centre; +X = the painted face):

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Board | Plywood cut-out 120 W x 190 H x 3 on a rear strut and a walnut foot | edges `WalnutVeneer` |
| Painted front (flat, 2 mm proud parts) | Gibby's body in the pilot uniform: an orange jacket with chrome buttons, teal trousers, a round mitten raised in a thumbs-up. The head is a round outline r 32 with a Panel Slate pilot cap and two round walnut ears. **No face:** a face hole r 14 at Z 160, and the head disc round it is plain walnut. No teeth, no muzzle | `ShuttleOrange`, `CabinTeal`, `ChromeTrim`, `PanelSlate`, `WalnutVeneer` |
| Header | **BE GIBBY!** (Ink, cap 10) on a cream strip above the head | `HullCream`, `Ink` |
| Back | Plain walnut with the stencil **PROP. DO NOT LEAN.** (cap 3) | `WalnutVeneer`, `Ink` |

**Socket:** `Attract` (beside the board on the window side: local (+20, -90, 0), facing +X, the pose spot).
**Collision:** one thin box.
**Placeholder:** until Gibby's final design (open question 2), keep the board a separate mesh so it is swapped in one
place.

## 7. Bench: `SM_Lounge_Bench` (x2)

**Pivot:** floor centre. +X = the way a sitter faces, +Z up. **Size:** 200 L (along Y) x 60 D; seat Z 45; low back to
Z 85.

| Part | Build | Swatch |
| --- | --- | --- |
| Cushions | Three tufted sections (one button dimple each), bevel 3 | `CabinTeal` |
| Back and arms | A walnut back panel; rounded walnut arms at both ends | `WalnutVeneer` |
| Legs | A chrome sled base | `ChromeTrim` |

**Sockets:**
- `Sit_1` (local (5, -45, 45)) and `Sit_2` (local (5, +45, 45)): the seat points, +X facing out;
- `Lie`: the sleeper's root at (0, 0, 50), +X along the bench toward its +Y end (the head end);
- `Attract_1`, `Attract_2` (local (+80, -+45, 0)).

**Collision:** one box to the seat top and a thin back box.
**Grey:** teal (104) on teal carpet is weak, so the walnut back (98) and chrome base give it edges. That is fine: the
sleeper on it is what must read, and sleepers are muted tints on teal.

## 8. Lights, the moon rock, the poster, the horn speakers

- **`SM_Lounge_SputnikLamp` (x3):**
  - a ceiling rose, a chrome drop rod 40;
  - a hub sphere r 10 (12 segments);
  - twelve chrome rods r 1, 35 long, each ending in a bulb r 3 (`Starlight_Glow`, `MI_Palette_Lamp`).
  - Socket `Light` (the hub) for editor-operator's point light.
- **`SM_Lounge_MoonRock`:**
  - a chrome pedestal 100 tall;
  - a `RockDust` / `RockShadow` faceted rock 30 across under a glass dome (slot 1);
  - a plate **GENUINE MOON ROCK** (cap 3) / **(REPLICA)** (cap 1.5).
- **`SM_Lounge_Poster_ShoreLeave`:**
  - 60 x 90 on the ship-end wall: a flat 60s ad with the G badge, a telescope and a planet;
  - **SHORE LEAVE IS A PRIVILEGE** (cap 4) / **(NOT A RIGHT)** (cap 2).
- **`SM_Lounge_HornSpeaker` (x2):**
  - a 60s trumpet horn: a chrome bell r 14 on a slate bracket;
  - socket `HornSpeaker` at the bell mouth.
  - One goes on the lintel (outside), one high on the lounge's ship-end wall (inside).

## 9. STAFF ONLY door and the corridor

**`SM_Lounge_StaffDoor`** (pivot: the opening's floor centre on the lounge face; +X into the lounge):

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Frame | Opening 110 W x 210 H in the aft wall; a 6 cm slate surround | `PanelSlate` |
| Leaf | 105 x 205 x 5, hinged on the window side, **propped open 70 degrees into the corridor**, a black rubber wedge under its free edge | `PanelSlate`, `Ink` |
| Plates | On the leaf at eye height: **STAFF ONLY** (Ink, cap 8) / **PLEASE KEEP CLOSED** (cap 2.5) on cream; a second **STAFF ONLY** plate on the wall beside the frame (still readable with the leaf open) | `HullCream`, `Ink` |

**`SM_Lounge_Corridor`** (HF build frame, placed with the shell):
- **Size:** inner X -1,260 to -1,860 (6 m), Y -435 to -595 (160 wide), ceiling 240. Walls 15 thick.
- **Finish:**
  - walls `PanelSlate` to Z 120, `StationPanel` above;
  - bare `PanelSlate` floor;
  - a slate ceiling.

  No dado and no carpet: this is backstage.
- **End wall:** a cream sign **NO EXIT** (cap 8) / **THIS IS NOT THE WAY BACK** (cap 3).
- **Lamps:** `SM_Lounge_CorridorLamp_On` / `_Off`, a 60s slate box fitting 40 x 15 with a cream diffuser, placed at
  socket `Lamp_1` (HF (-1,520, -515, 238)) and `Lamp_2` (HF (-1,760, -515, 238)).
  - On = a `Starlight_Glow` diffuser; Off = `StationPanel`.
  - `Lamp_2` is always Off (the dead one).
- **Flicker (Lamp_1):** steady on, with random dropouts of 0.05 to 0.3 s at random gaps of 0.5 to 4 s. Swap On/Off and
  toggle its point light together. Never a regular rhythm. The tube buzz crackles on each dropout.
- **`SM_Lounge_SupplyCrate`:**
  - wooden slat crates 80 x 50 x 50, stacked two high in three stacks along the corridor's port wall;
  - stencils (Ink, cap 6): **NAPKINS**, **MORE NAPKINS**, **SOUVENIR SPOONS**.
  - **Not the cargo look:** no label band, no handles, no cargo colours. They are static.
- **`SM_Lounge_MopBucket`:** a `CabinTeal` bucket r 18 with a chrome wringer and a walnut mop leaning on the wall, just
  inside the door. Static.
- **Clear width:** 110 past the crates. A crew member leading a passenger in single file fits; two capsules (68 each) can
  just pass at the crate-free end.

**Collision:** corridor walls, floor, ceiling and end as boxes; each crate stack one box; the bucket one box; the propped
leaf one box.
**Grey:** the slate leaf (82) in the cream aft wall (235) reads from the lounge. The corridor is the darkest space in the
set (slate 82, one light), so "this is not for guests" reads without colour.

## 10. The shore leave post: `SM_ShoreLeavePost`

**Pivot:** floor centre. +X = face A (toward the rear door), +Z up. Face B looks -X (toward the archway).
**Silhouette:**
- a tapered orange pillar with a round console at waist height;
- a chrome mast up to a two-faced stadium head like a 60s parking meter or bus-stop sign;
- a brass horn bell on top.

Round body, so it reads as friendly, not as cargo.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Base | Round plinth r 30 x 8, four chrome bolts | `PanelSlate` |
| Pillar | Tapered round, r 18 at the floor to r 12 at Z 96; a chrome ring at Z 96 | `ShuttleOrange`, `ChromeTrim` |
| Console | Disc r 26 x 8 at Z 96 to 104, its top tilted 12 degrees toward face A | `PanelSlate` |
| Horn collar | A ring r 13, 3 tall, round the cap's seat | `HiVisYellow` (you press this) |
| Horn cap | `SM_ShoreLeavePost_HornCap`: mushroom r 7.5 (15 cm across, 1.5x a big palm button), 6 tall, domed; pivot at its seat, presses 2 cm along -Z | `HazardRed` |
| Horn plate | On the console's face-A edge: **RECALL HORN** (Ink, cap 3) / **PRESS TO END THE FUN** (cap 1.2) | `HullCream`, `Ink` |
| Mast | Chrome tube r 3 from the console's rear to Z 205 | `ChromeTrim` |
| Head | Stadium 130 W x 62 H x 22 D, Z 140 to 202, bevel 3, chrome rim 2; both faces identical | `HullCream`, `ChromeTrim` |
| Row 1 (both faces) | Label **ABOARD** (Ink, cap 5) at the left; five card seats at scale 1.4 (14 x 19.6): `d d / d d`; the ALL ABOARD lamp seat at the right (r 4.5) | `Ink` |
| Row 2 (both faces) | Label **FREE TIME** (Ink, cap 4); three card seats at scale 1.0 `M : S S` (the colon printed on the head between M and the seconds); the RECALL word seat over them | `Ink` |
| Horn bell | A brass-look trumpet horn on the head's crown, bell r 12, pointing toward the archway (face B side, 30 degrees up) | `ChromeTrim` |
| Lamps | `SM_ShoreLeavePost_Lamp_Off` / `_On`: circle lens r 4.5 in a chrome ring; Off `PanelSlate`, On `GoGreen_Lamp` on `MI_Palette_Lamp`; steady | as stated |

**Sockets:**
- face A: `A_Aboard_1` ... `A_Aboard_5`, `A_Clock_1` ... `A_Clock_3`, `A_ClockWord`, `A_Lamp`; face B: the same with `B_`.
  Each is the card's centre-back pose, +X out of the face;
- `HornCap` (the cap's rest pose) and `UsePoint` (the cap's top, for the prompt);
- `HornSpeaker` (the bell mouth).

**Collision:**
- a cylinder (UCX, 12 sides) r 20 to Z 104;
- a box round the console;
- the mast as a thin box;
- the head as a box.

**Placement:** world (-140, -140, 35), yaw -60 (moved in Review 3 so the head clears the door-to-archway sightline; it
was (-170, -220), yaw -45). Face A looks at the rear door; face B is 36 degrees off the archway, still read from 3 m.

**Readability:**
- The ABOARD digits are 14 cm tall: readable from the rear door (2.4 m) and from the archway (3.1 m) at a glance.
- The clock digits are 10 cm.
- The horn cap is the reddest thing on the berth, at waist height, in reach from the walk.

**Grey:**
- orange pillar 145 on the deck;
- cream head 235 with Ink cards 27 and Starlight figures 243 (the strongest contrast on the post);
- red cap 95 on the Hi-Vis collar 202 (the press target reads as dark on light).

## 11. The flip-card kit: `SM_Flip_Card_*`, `SM_Flip_Word_*`

**Unit card:** 10 W x 14 H x 1.2 D, corners r 1. Pivot = the back face centre, +X out (the face), +Z up.
- Ink body.
- A `PanelSlate` hinge slot 0.4 tall across the middle: the split-flap line.
- The figure in `Starlight`, cap 10, a 60s condensed sans (placeholder font).
- Text resolution 2 (about 120 to 200 tris).

Cards: `_0` ... `_9`, `_Blank` (the hinge line only), `_Slash`.

| Word card (34 W x 14 H) | Face | Swatch |
| --- | --- | --- |
| `SM_Flip_Word_Aboard` | **ABOARD** (cap 6) | Ink card, Starlight letters |
| `SM_Flip_Word_SoulsAboard` | **SOULS** / **ABOARD** (two lines, cap 4.5) | Ink card, Starlight letters |
| `SM_Flip_Word_Recall` | **RECALL** (cap 8) | `HazardRed` card, Starlight letters: the only coloured card |
| `SM_Flip_Word_Blank` | the hinge line only | Ink |

**Code (gameplay-coder):** swap the static mesh on a seat to change a figure. Play the flip clack per changed card.
**Could:** a `SM_Flip_FlapTop` half-card (top half, hinge at its bottom edge) rotates down 180 degrees in 0.12 s over each
changed card, and the new mesh swaps in at the half-way point.

**What the post shows:**

| Moment | ABOARD row | Clock row | Lamp |
| --- | --- | --- | --- |
| Shore Leave starts, nobody off yet | aboard / total, tens card `_Blank` under 10 (` 4/ 4`) | the full free time, still (`1:30`) | off |
| Free time running | aboard / total | counts down M:SS | off |
| Horn sounded (auto or early) | aboard / total | `RECALL` word card over the digits | off |
| After the horn, all aboard | ` 4/ 4` | `RECALL` | **on** (Go Green, steady) |
| Run without shore leave | post hidden | | |

## 12. The repeater: `SM_Cabin_AboardRepeater`

**Placement:** bulkhead A's cabin face, centred over the inner door, above the AIRLOCK / WIPE YOUR FEET sign (Z 225-247):
HF (1,225, 0, 265) = world (0, -1,625, 300), yaw -90 (+X out of the cabin face).
**Build:**
- a cream plate 100 W x 26 H x 3, a 1.5 slate rim, four chrome screws;
- seats for one word card and five cards at scale 1.0, in a row: `[word] d d / d d`.

**Sockets:** `Word`, `Card_1` ... `Card_5`.

| Moment | Word | Cards |
| --- | --- | --- |
| Shore leave (stage 13) | `ABOARD` | aboard / total, as the post |
| In flight (stage 8) | `SOULS ABOARD` | the count in `Card_1-2`; `Card_3-5` `_Blank` |
| Otherwise (cargo runs, before stage 8 is in) | `_Blank` | `_Blank` |

**Clearances:** the plate spans Y -50 to +50, so it is clear of the viewing window (Y -79 to -163) and of the door track.
**Readability:** cap 10 figures read from the cabin's far seat (5.3 m: about 23 px at 1080p).

## 13. The asleep sticker: `T_Pax_Asleep_Zzz`

A 128 px icon (Pillow, like the mood faces): three Ink letters **Z z z** rising left to right, on a small Hull Cream round
thought bubble with an Ink outline. Shown at the mood face's top right (where the want bubble sits) while a passenger is
Asleep. It never replaces the mood face. Round = friendly; no colour, because asleep is a state, not a mood.

## Placement (world cm, z = 35 floor unless given)

Props are separate actors placed by editor-operator; the shell, archway, card, glass, shutter and corridor go at the ship
exterior transform. HF given for the record.

| Actor | World (x, y, z) | Yaw | HF (x, y) |
| --- | --- | --- | --- |
| Shell (interior + exterior), Archway, WindowCard, WindowGlass, ArchShutter, Corridor | (0, -400, 35) | -90 | origin |
| Telescope T1 / T2 / T3 | (-1250, -70) / (-1250, 260) / (-1250, 590) | 180 | (-330 / -660 / -990, -1,250) |
| Bench B1 / B2 | (-880, -140) / (-880, 320) | 180 | (-260 / -720, -880) |
| Vending Fizz / Snax / Sundae | (-470, 380) / (-470, 490) / (-470, 600) | 180 | (-780 / -890 / -1,000, -470) |
| Photo booth | (-955, 790) | -90 | (-1,190, -955) |
| BE GIBBY board | (-1120, 800) | -90 | (-1,200, -1,120) |
| Sputnik lamps | (-900, -100, 320) / (-900, 260, 320) / (-900, 600, 320) | 0 | (-300 / -660 / -1,000, -900, 285) |
| Moon rock | (-1330, -260) | 0 | (-140, -1,330) |
| Poster | on the ship-end wall's inner face, (-760, -320, 200) | 90 | (-80, -760) |
| Horn speaker, inside | (-900, -320, 305) | 90 | (-80, -900, 270) |
| Horn speaker, outside | on the lintel, (-405, -20, 360) | 0 | (-380, -405, 325) |
| STAFF ONLY door | (-515, 840) | -90 | (-1,240, -515) |
| Corridor lamps | (-515, 1120, 273) / (-515, 1360, 273) | - | (-1,520 / -1,760, -515, 238) |
| Supply crate stacks | (-570, 1010) / (-570, 1110) / (-570, 1210) | 90 | (-1,410 / -1,510 / -1,610, -570) |
| Mop bucket | (-470, 910) | 0 | (-1,310, -470) |
| Shore leave post | (-140, -140) (was (-170, -220); moved in Review 3) | -60 | (-260, -140) |
| Repeater | (0, -1625, 300) | -90 | (1,225, 0, 265) |

## Attraction points (`APassengerAttractionPoint`)

| Point | Type | World (x, y) | Facing yaw | From socket |
| --- | --- | --- | --- | --- |
| Telescope_1 / _2 / _3 | Telescope | (-1185, -70) / (-1185, 260) / (-1185, 590) | 180 | `Attract` |
| Vending_1 / _2 / _3 | Vending | (-575, 380) / (-575, 490) / (-575, 600) | 0 | `Attract` |
| PhotoBooth_1 | PhotoBooth (in the booth, on the stool) | (-955, 810) | 90 | `Attract`, `Sit` |
| PhotoBooth_2 | PhotoBooth (posing by BE GIBBY) | (-1210, 780) | -90 | `Attract` |
| Bench_1a / _1b | Bench (Asleep lies here) | (-960, -185) / (-960, -95) | 180 | `Attract_1/_2`, `Sit_1/_2`, `Lie` |
| Bench_2a / _2b | Bench | (-960, 275) / (-960, 365) | 180 | as above |
| StaffOnly_1 | StaffOnly (the dead end) | (-515, 1400) | 90 | - |
| StaffOnly_2 (Should) | StaffOnly (under the flicker) | (-490, 1180) | 90 | - |

Read the exact spots from the sockets after import; these are the build values.

## NavMesh and walkways (editor-operator)

- One NavMeshBoundsVolume over the hold, the berth deck, the lounge and the corridor, so the path from the seats reaches
  every attraction point. The static copies need their collision for the NavMesh to build.
- **Clear widths:**
  - the archway 300;
  - between the benches and the telescope points 270;
  - between the vending fronts and the benches 340;
  - the STAFF ONLY door 110;
  - the corridor 110 past the crates.
- **Nav modifiers (from the plan):** no passengers on the DELIVERIES pad or behind the pump. Add one more: **none in the
  F7 arm pockets** (between each collar wall, its arms, its pylon and the hull rail stub). That stops a wanderer standing
  in a spot the crew can't reach.
- **The post** stands just beside the walk. The NavMesh routes round its aft side (see the sketch). Check that the gap
  between the post and the port arm (about 50 cm) is not a NavMesh path; mark it off if needed.

## Readability rules (first person, mid-chaos)

1. **From the archway, one sweep finds everyone.**
   - Nothing taller than 120 cm stands between the archway and the window except the three thin telescopes.
   - The booth, the vending machines and the board stand against walls.
   - The deliberate hiding places are three:
     - the booth: the feet show under the curtain, and the mood sticker floats over it;
     - bench B1, which is hidden from the deck by the near wall;
     - the corridor.
2. **The post is the one thing to watch from the door.** At the post, the digits are the highest-contrast thing (Ink and
   Starlight). The only red is the horn cap and the RECALL card. The only lit thing is the ALL ABOARD lamp.
3. **Reserved colours, used only for their meaning:**
   - Hazard Red: the horn cap (alarm) and the RECALL card;
   - Hi-Vis: only the horn collar, the one thing in this brief a crew member presses;
   - Go Green: the ALL ABOARD lamp (done);
   - **No Signal Blue** in the lounge: nothing here is a crew objective. The STAFF ONLY plates are Ink on cream, not red:
     the corridor is a nuisance, not a danger.
4. **Things passengers use never wear Hi-Vis** (vending buttons, coin slots, the booth).
5. **Signs:** two to four words in ALL CAPS, with the joke in the small second line.
   - Caps: the blade sign 24, the lintel 8, STAFF ONLY 8 (16 px across the lounge at 6 m), the post digits 14 and 10, the
     repeater 10.
   - All Ink on cream except the RECALL card.
6. **Static set.** Nothing in the lounge simulates physics (the crates, bucket and rock included), so a carried or
   tumbling passenger can't knock the set into the walk.

## Grey targets (check on the preview `_Gray` sheet)

| Pair | Values | Must read |
| --- | --- | --- |
| Planet and ring on the painted sky | 191-195 on 27 | strongest in the room |
| Telescope head on the painted sky | 145 on 27 | yes |
| Vending bodies on the cream wall | 145 / 104 / 98 on 235 | yes |
| STAFF ONLY leaf in the aft wall | 82 on 235 | yes |
| Arch on the outer wall | 145 on 212 | yes |
| Blade sign on space | 235 on about 30 | yes |
| Post head and cards | 235 / 27 / 243 | strongest on the post |
| Horn cap on its collar | 95 on 202 | yes |
| Passenger tints (Regolith 192, Sunset Haze 195, Panel Slate 82, Walnut 98, Station Panel 212) on carpet 104, wall 235, window 27 | each reads on at least one | check the Panel Slate and Walnut passengers |

## Sounds (placeholders in `Tools/Audio/synth_sfx.py`)

| Sound | Description | Plays from |
| --- | --- | --- |
| Recall horn | A cheerful two-note brass air horn, low then high a fourth apart, three blasts (0.6 s on, 0.2 s off), a short room tail; about 2.6 s. Slight vibrato, a little distortion, big and dumb. Then the existing PA chime and line | the post's `HornSpeaker` and both `SM_Lounge_HornSpeaker`s at once (audible in the lounge and the corridor) |
| Horn button | A heavy plastic clunk with a spring | `HornCap` |
| Flip clack | A short dry clack, 40 ms, slightly random pitch per card | each changed card |
| Lounge muzak | A quiet synth-organ bossa loop, about 20 s, low in the mix (about -24 dB), seamless | the lounge's ceiling (the middle sputnik lamp) |
| Vending hum | A 60 Hz hum with a compressor click about every 30 s | each machine |
| Vending use | Coin clink, a button press, a can or bag thunk into the tray | `Button`, `Tray` |
| Telescope | A coin clink, then a soft clockwork tick while it is in use | `Eyepiece` |
| Photo booth | Flash pop with a rising whine, then a motor whirr and the print sliding out | `Flash` |
| Corridor tube | A fluorescent buzz with a crackle on each dropout, silent while out | `Lamp_1` |
| Snore | An alien snore loop: a nasal inhale snort and a whistling exhale, about 3.2 s, with slight per-passenger pitch | the sleeper's head |

The knock at a sealed inner door and the PA are built.

## Not in this brief (animation, not art)

Coordinators: the idle poses (look through a telescope, press a vending button, pose in the booth, sit, lie asleep) and
the snore breathing are animation, not mesh work. They go to gameplay-coder or a future animation pass. This brief gives
them their alignment sockets (`Eyepiece`, `Button`, `Sit`, `Sit_1/_2`, `Lie`, `Attract*`).

## For gameplay-coder

- **Run type:**
  - On runs with no Shore Leave phase: show `SM_Lounge_ArchShutter` (with collision) and hide the post.
  - On passenger and mixed runs: hide the shutter and show the post.
  - The lounge itself stays as depot scenery. This replaces the plan's test 9 wording "no lounge" with "the lounge is
    shut".
- **Post state:**
  - the cards per the table in section 11, from the replicated `ShoreLeave` state;
  - the ALL ABOARD lamp lights only when aboard == total **after** the horn;
  - press the cap 2 cm on Use (0.15 s down, back up).
- **Repeater:** the word card per section 12. Stage 8 reuses the sockets.
- **Asleep:** show `T_Pax_Asleep_Zzz` at the mood face's top right and loop the snore.
- **Sounds:** the horn from three speakers at once (post and both lounge horns).

## For editor-operator

1. Check the depot against the "as built" table (both levels) and the `Dock_Platform` collision note.
2. Cut `AR_Rail_Left` (section 2) and place the set per the placement table.
3. Lights:
   - Three warm point lights at the sputnik lamps' `Light` sockets.
   - One at the corridor `Lamp_1` with the flicker (a small BP or a light function).
   - None at `Lamp_2`.
   - Target on screen: the cream walls read 200-225 grey, and the window planet reads brighter than the walls.
4. NavMesh, modifiers and the post-gap check (see "NavMesh and walkways").
5. Screenshots for review, colour and grey:
   - the lounge from the archway;
   - the post from the rear door and from the archway;
   - the STAFF ONLY corner from the lounge centre;
   - the corridor;
   - the repeater from the cabin's far seat.

## For physics-netcode (the depot exterior drawing)

The lounge sits right beside the berth (its ship-end wall is 1 m aft of the port wing's trailing edge and 66 cm outboard
of the port pod). If it only appears with the static depot at Docked, it pops in next to the ship through the windows and
the PORT camera. So treat it like the berth:
- a **moving copy** in the destination layer during the approach (NoCollision): `SM_Lounge_Shell_Exterior`,
  `SM_Lounge_Archway` and the corridor are enough;
- the **static copy with collision** at the ship exterior transform once docked, as the level setup does for
  `SM_Depot_Berth`.

It never enters the ship's back-in path:
- the whole lounge is at world Y >= -340;
- the ship's parts stay at Y <= -320 (pods) and <= -440 (wings).

The DOCK camera sees the lounge's far corner at the left or right edge of its frame (about 13-19 degrees off axis),
beside the target, never behind it.

## Previews to render (pipeline-artist)

`Renders/41_Lounge.png` + `_Gray`, a sheet of:
1. the lounge from the archway (eye height 165);
2. the window card close, with the seam, the curl and the plaque;
3. the three vending machines;
4. the booth with a mannequin on the stool (feet under the curtain) and the BE GIBBY board;
5. the STAFF ONLY corner and the corridor;
6. the archway and blade sign from the rear door;
7. the post: both faces, at each state in the section 11 table;
8. the repeater on bulkhead A in both words;
9. the Zzz sticker over a mood face.

## Review checklist (art-director)

- [ ] The window reads as a real view first, then the seam and the curl give it away.
- [ ] From the archway, all seven attraction spots are visible except the booth interior (feet show) and the STAFF ONLY
      door (hidden by the Sundae machine).
- [ ] The post's digits read from the rear door and the archway, and the horn cap is the reddest thing on the berth.
- [ ] No Hi-Vis except the horn collar; no Signal Blue; red only on the cap and RECALL.
- [ ] Every grey target above passes.
- [ ] The corridor flicker is irregular; `Lamp_2` is dark.
- [ ] BE GIBBY shows no gopher face.

## Review 1: renders 41 (art-director, 18 Dec 2026)

Reviewed `Renders/41_Lounge.png` and `_Gray`. **Verdict: passes with three must-fixes (pipeline-artist) before the set is
placed.** The rest is lighting, judged again in level.

**Passes:**
- The lounge reads as the cabin's promise:
  - the sputnik lamps, carpet boomerangs and sloped ceiling;
  - the window with the planet and ring, the curl at the aft top corner, and the plaque;
  - the vending row with OUT OF ORDER, and the booth.
- The post: all four states read in colour and grey, the RECALL card is the only red card, and ALL ABOARD is lit only at
  12/12. The horn cap is red on yellow.
- The repeater over the AIRLOCK sign, the card kit, the SOULS ABOARD state and the Zzz sticker (on cream and on space).

**Rulings on the deviations:**
1. **Blade sign raised to Z 360-520 on a mast, STAR / VIEW split:** accepted. From the rear door it sits about 26 degrees
   above eye level, still in view when looking at the archway. Don't raise it further.
2. **BE GIBBY board 228 tall:** accepted, **if the face hole's centre stays at Z 160 +-5** (a crew or passenger face
   must fit). Check it.
3. **Full 25 cm jambs:** accepted.
4. **Mop bucket at (-455, 885):** accepted. It leaves about 97 cm clear through the door (capsule 68).
5. **Tri overruns** (vending, BE GIBBY, poster, shutter): accepted while the lounge set stays under 30,000 tris in total.

**Must-fix (pipeline-artist):**
1. **BE GIBBY reads as a bear or a famous cartoon mouse.** Two big round ears on top of a round head make that
   silhouette. That breaks "keep it original", and the ears are the first thing you see.
   - Ears r 6, set low on the sides of the head at the cap band, half behind the cap.
   - Make the **pilot cap** the top of the silhouette: a crown wider than the head and a visor, in `PanelSlate` with a
     chrome badge.
   - Remove the small rectangle under the face hole (it reads as buck teeth; no face parts until Gibby is final).
2. **The tape seam on the window card is missing.** Make it a 6 cm `Regolith` strip, full height, at HF X -540: in the
   pane on the ship side of the planet, clear of the mullions. Without it the "painted view" gag rests on the curl alone.
3. **The post's labels are too small** next to the digits. ABOARD and FREE TIME are cap 5 and cap 4 on a 14 cm figure,
   and they vanish at range on face A in the sheet.
   - Make ABOARD cap 7 and FREE TIME cap 6, Ink, bold.
   - Check that both labels are on **both** faces.

**Check (pipeline-artist, quick):**
- The bench cushions read walnut, not `CabinTeal`. If teal was used and it is the light, fine; if not, set the cushions to
  teal (the walnut back and arms stay).
- The telescope posts read brown. Chrome reflecting the walnut sill is fine; a walnut post is not. Confirm `ChromeTrim`.

**Can wait for in-level lighting (editor-operator, then a level review):**
- **Carpet 151 vs target 104, walls 163-197 vs 200-225, STAFF leaf 118 vs 82.** The preview lights hit the floor hard and
  graze the walls, which squeezes the floor-to-wall gap to about 30 levels.
  - In level, aim for walls 200-225 and carpet under 130, so walls sit at least 70 above carpet.
  - Use warmer, lower-intensity sputnik lights plus a soft wall wash.
  - If the carpet stays above 130 under correct wall exposure, tell me: don't change the swatch.
- **The corridor shows bright white through the STAFF ONLY door.** In level it must be the darkest space in the set: one
  flickering light only, no fill leaking from the lounge.
- **The post stands in front of the archway from the rear door** (both lie about 45 degrees to port). I accept this: the
  counter and the arch read in one glance, and returning passengers pass right beside it. Re-check from the door in
  level: some of the opening must show on both sides of the post's head.

## Review 2: renders 41, after the Review 1 fixes (art-director, 18 Dec 2026)

Reviewed the new `Renders/41_Lounge.png` and `_Gray`, and the close-ups of the board, the post's face A and the archway
from the rear door. **Verdict: pass. Nothing left for pipeline-artist.** The in-level lighting items from Review 1 stand
for the editor round.

1. **BE GIBBY: pass.**
   - The pilot cap (slate crown wider than the head, visor, chrome badge) is now the top of the silhouette. The small
     ears sit low at the sides under the cap.
   - It no longer reads as a bear or a mouse.
   - No face parts; the strut no longer pokes through.
2. **The board at 238 cm: accepted**, on the Review 1 condition: the face hole's centre at Z 160 +-5. editor-operator
   confirms it in level with a crew member behind the board.
3. **Tape seam: pass.** It reads in the pane on the ship side of the planet, clear of the mullions. The painted view now
   gives itself away twice (seam and curl).
4. **Chrome telescope posts and teal bench cushions: pass.** It was the preview light, as pipeline-artist said.
5. **Post labels: pass.** ABOARD cap 7 condensed to 0.71 width is fine: a condensed 60s face is on-period, and at 0.71 the
   letters stay open. **Keep the cap at 7; don't go smaller.** Condense down to 0.65 at most. Both labels are on both
   faces and read in colour and grey.

**Still for the in-level review (editor-operator, unchanged from Review 1):**
- walls 200-225 and carpet under 130;
- the corridor the darkest space;
- some of the archway's opening visible on both sides of the post's head from the rear door (in the archway close-up
  the head covers most of the opening; judge it at real eye height in level).

## Review 3: in-level lighting (art-director, 18 Dec 2026)

Reviewed `Saved/Shots/Stage13/s13_art_a1..a4_both.png`, `s13_shot_archway_post_both.png`,
`s13_shot_post_allaboard_both.png`, `s13_shot_corridor_lost_both.png` and editor-operator's measurements.
**Verdict: no swatch change. Three light changes and one move for editor-operator, then a re-shoot.**

**Passes:**
- The lounge reads warm and 60s. Passengers (tan, white and grey mannequins) read on the carpet and against the walls in
  every shot, and their mood stickers float clear.
- The vending row, the booth, BE GIBBY, the benches and telescopes, the archway with its blade sign and lintel from the
  berth.
- The post's ALL ABOARD state (green lamp with RECALL).
- The repeater ABOARD 4/4 over the AIRLOCK sign, read from the cabin.
- The corridor from the doorway: wall 151 and floor 108 against the lounge wall at 224. The leaf's STAFF ONLY / PLEASE KEEP
  CLOSED plate reads, and the lost passenger shows against the dark end with NO EXIT.

**Carpet 137-163 against walls 207-227 (a gap of about 64): accepted, no swatch change.** The point of the target (people
read against floor and wall) holds in every shot.
- Optional, if editor-operator is in there anyway: sputnik point lights 60 -> 45, washes unchanged. Keep it only if the
  walls stay at 205 or above.

**Light change 1, the window card (must):** the painted sky reads as a pale beige-grey, not near-black. The planet no
longer has the strongest contrast in the room, and the stars fade. The likely causes are the glass reflecting the bright
room and a wall wash landing on the window wall.
- Aim the four washes at the near, ship-end and aft walls only; none on the window wall.
- Then test with `SM_Lounge_WindowGlass` hidden.
- **Target:** card sky mean grey 60 or less, planet 180 or more.
- If hiding the glass is what fixes it, pipeline-artist makes a lounge-only glass instance (low specular and reflection;
  the shared `M_Windshield_Glass` stays as it is for the ship) or moves the glint strokes onto the card and drops the
  glass. Tell me which.

**Light change 2, the corridor from inside (must):** auto exposure lifts the near wall to 230, brighter than the lounge.
Add a **PostProcessVolume** over the corridor:
- box: world X -420 to -610, Y 870 to 1,470, Z 35 to 280;
- Unbound off, Priority 1, Blend Radius 80 (no pop at the door);
- Auto Exposure **Min EV100 = Max EV100 =** the lounge's settled EV100 (read it in the lounge's middle), so the eye does
  not adapt up inside;
- if that EV can't be read, use **Exposure Compensation -1.5** in the volume instead.
- **Targets from inside:** the near wall 160 or less, the far end 120 or less, the lit lamp still visibly on, the NO EXIT
  sign readable. The corridor must stay at least 60 below the lounge wall from wherever you stand.
- Keep the corridor lamp at 8 cd, range 450. Check that the random flicker is visible in motion (record a short clip).

**Move, the post (must):** from just inside the rear door the post's head covers the archway's opening; only its starboard
leg shows. The post stood on the door-to-archway sightline (and on the passengers' walk).
- **Move it to world (-140, -140, 35), yaw -60** (HF (-260, -140)).
- That puts the head about 1.2 m aft of the sightline: the whole archway shows from the door, and the counter is still
  2.9 m from the door and 2.9 m from the archway.
- Clearances: the crate lane on the centre line 1.1 m, the hose 1.15 m, the port arm pocket and pylon well clear.
- Re-check the NavMesh round it.
- The placement table and section 10 are updated. **The plan note in `Docs/PassengerExtras_Plan.md` section 3 still says
  (-170, -220): game-designer or the coordinator should update it.**

**Face hole at 160: not confirmed by these shots** (no one stands behind the board). editor-operator: read the hole's
centre in the editor. It should be world Z 195 (HF Z 160) +-5. Or take one shot with a mannequin behind the board.

**Re-shoot after the changes:**
- the lounge from the archway (the window);
- the corridor from inside, near end and far end;
- the archway from the rear door with the post in its new place;
- the face hole.
