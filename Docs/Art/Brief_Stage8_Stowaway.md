# Art brief: stage 8, the ticket check and one stowaway

**From:** art-director, 18 Dec 2026. **Status:** brief; nothing built.
**For:** pipeline-artist (meshes, textures, sounds). There are look notes for gameplay-coder (HUD card, tick, motion,
poses) and placement for editor-operator.
**Spec:** `Docs/PassengerExtras_Plan.md` section 5; `Docs/ShipLayout_Plan.md` 19.2 (the purser's hooks); `Docs/UI_Plan.md`
(the M clipboard supersedes the held clipboard: **no clipboard prop and no clipboard hook**).
- Frames: world = (HF Y, -400 - HF X, 35 + HF Z).
- Bulkhead B's cabin face is HF X 2,000, world Y -2,400.

**Style:** `Docs/ArtStyle.md`.
- Every colour is a palette cell; **no new cells**.
- RockDust gets a second role (the stowaway's coat); see ArtStyle "Ticket check and the stowaway".

**Sketch:** `Docs/Art/Stage8_Stowaway_Sketch.png` (and `_Gray`) holds:
- the pass card before and after the punch;
- the tick on three backgrounds;
- the hook board front view;
- a silhouette line-up.

It is built by `Docs/Art/stage8_stowaway_sketch.py`. `Docs/Art/Stage8_PassCard_Ref.png` is the card at 1x with example
text.

**Golden assets:**
- `SM_Bag_Suitcase` (the fake case copies its look);
- `SM_Pax_Hat_Fedora` (hat recipe);
- the mood icons (`build_mood_icons.py`, sticker recipe);
- `SM_RepairLocker` (shadow board and halos);
- `SM_Cabin_GalleyFascia` (drop rods);
- `SM_Cabin_AboardRepeater` and the flip kit.

## 0. The idea in one line

The airline's polished paperwork (a proper 60s boarding pass and a chrome conductor's punch) against a ship with one
more head than tickets. The gags live on cards and props:
- TICKET CHECK / (HEADS MAY VARY) on the board;
- a MINE tag on a suitcase that has legs;
- a newspaper with eyeholes in the toilet.

## 1. Already built (reuse, don't rebuild)

- **The toilet cubicle**: `SM_Cabin_WC_Shell`, `_DoorLeaf`, `_DoorLeaf_Fore`, `_Slider_Vacant` / `_Occupied`, `_Loo`.
  Its sockets are `DoorHinge`, `Slider`, `UsePoint`, `StowawaySpot` and `ExitPoint`. Section 6 gives only the motion.
- **The repeater** `SM_Cabin_AboardRepeater` (sockets `Word`, `Card_1-5`), the flip cards, and
  `SM_Flip_Word_SoulsAboard` (already imported). Section 7 is code only.
- **The passenger body** (template mannequin + `M_Pax_Placeholder` tint MIs + hats on `HatSocket`), the mood-face
  billboards, the luggage rack and the bags.
- **Sounds** `SFX_FlipClack` (repeater) and `SFX_SeatClunk` (buckling the caught stowaway).

## 2. The purser's hook board: `SM_Cabin_PurserHooks` (+ `_OnOrder`, stage 9's `_BookHalo`)

**Placement clash, settled here.** Plan 19.2 puts the board on bulkhead B's cabin face at world X +65 to +105. But
that strip is where the **open cockpit door leaf parks**: it slides starboard into Y +50 to +165, 1 to 6 cm off the face
(`Docs/Art/ShipLayout_Brief.md` section 5, "keep clear"). So the board **hangs 10 cm off the wall on two drop rods**,
like the galley fascia, and the leaf slides behind it. The airline saved on wall space.

**Pivot:** the board's back face, bottom centre. +X out (aft, into the cabin), +Y to the door side (port), +Z up.

| Part | Build (cm, local) | Swatch |
| --- | --- | --- |
| Board | 40 W x 60 H x 2, corner r 3, bevel 0.5; a 1 wide rim; four screw heads r 0.8 at the corners | `PanelSlate`, rim and screws `ChromeTrim` |
| Header | **PURSER** across the top, centred at Z 54, cap 4 (sign font; Righteous at the sign pass) | `HullCream` letters |
| Hook A (punch) | At (Y +10, Z 48): a round base plate r 1.5, a rod r 0.6 out 5, an upturned tip 1.5 (1.5x real) | `ChromeTrim` |
| Hook B (ticket book, stage 9) | At (Y -10, Z 48), same hook | `ChromeTrim` |
| Hook C (card) | At (Y 0, Z 22), same hook | `ChromeTrim` |
| Punch halo | The filled silhouette of the punch hanging from hook A (its `Hang` socket on `Home_Punch`), grown 1.2 cm, 1 mm proud: the shadow-board rule | `HullCream` |
| TICKET CHECK card | Hangs from hook C on a cord triangle (cyl r 0.3): a card 20 W x 15 H x 0.3, bottom at Z 4. **TICKET CHECK** (cap 2.2) / **1. PUNCH EVERY TICKET** / **2. SMILE** / **3. COUNT THE HEADS** (cap 1.6, typewriter) / **(HEADS MAY VARY)** (cap 1.4, hand-lettered) | `Starlight` card, `Ink` letters, `ChromeTrim` cord |
| Drop rods | Two rods r 1 from the board's top edge at Y ±15, X 1, up 41 cm to two L-brackets on bulkhead B above the door track (the wall at Z 226 world). The brackets reach out 11 | `ChromeTrim` |

**`SM_Cabin_PurserHooks_OnOrder`** (separate, 80 tris), so stage 9 can hide it:
- a `Starlight` card 12 W x 8 H x 0.3 hanging from hook B on a cord triangle;
- **TICKET BOOK** (cap 1.6, typewriter) / **ON ORDER** (cap 2.0);
- Ink letters.

The board has **no halo for the book yet**: an empty halo means "something is missing" (the shadow-board rule), and
nothing is.

**`SM_Cabin_PurserHooks_BookHalo`** (stage 9, 40 tris): the book's halo under hook B. Build it with stage 9.

**Sockets:**
- `Home_Punch`: hook A's hang point, +X out, +Z up. The punch's `Hang` socket meets it.
- `Home_TicketBook`: hook B, for stage 9.
- `Card`: hook C.

**Collision:** one box, the board (40 x 60 x 2). None on the hooks, cards or rods.

**Tris:** about 700 (board 200, rim and screws 100, header 150, halo 60, hooks 120, card and cord 70).

**Grey:**
- The cream halo and the cream PURSER on slate (82 against 233) read from the aisle.
- The chrome punch (205) with its orange cup sits on the cream halo, so in grey it reads by the halo's outline.
- With the punch gone, the empty cream punch shape says where it goes.

**Placement (editor-operator):**
- Pivot at world **(85, -2,390, 125)**, yaw **90** (+X aft into the cabin, world +Y; local +Y = world -X, the door
  side). The board's back is then 10 cm aft of the bulkhead face (world Y -2,400).
- It spans world X 65 to 105 and Z 125 to 185. The hooks are at Z 173 and 147.
- The bracket tops are at Z about 226: clear of the FLIGHT DECK sign (X -32 to +32) and the track header (Z 200-212).
- **Check:**
  - the open leaf slides behind the board with at least 3 cm to spare (the leaf sits 1 to 6 cm off the face);
  - the rods clear the header channel;
  - the board's right edge clears the cubicle's inboard wall (world X about 108-110).
- **Also check, not new:** the open leaf (world X 53 to 157) against the cubicle shell's forward end (HF X 1,995). It may
  overlap by 1 cm; if it does, editor-operator moves the cubicle 2 cm aft.

## 3. The ticket punch: `SM_Tool_TicketPunch` (grabbable, 0.3 kg)

**Purpose:** a 60s railway conductor's punch, the airline's one piece of proper kit. It looks like pliers: two handles
on a pivot, a C-shaped jaw with a ticket slot (the throat), a die on the upper jaw, and a round chad cup under the lower
jaw. 1.5x real: **22 cm long**.

**Pivot:** the pivot boss centre.
- +X runs along the handles toward their free ends (the jaw is at -X).
- +Z is the side the throat opens to.
- Thickness is along Y.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Pivot boss | A cylinder r 1.6 x 3.0 along Y; an Ink screw slot on each face | `ChromeTrim` |
| Handles | Two bars 1.6 x 2.0, bevel 0.4, from the boss to X +15, opening into a V: 5 apart at the ends (the spring holds them open) | `ChromeTrim` |
| Grip sleeves | Over the outer 10 of each handle: rounded sleeves 2.4 x 2.8 (where the hand goes) | `HiVisYellow` |
| Leaf spring | A thin strip 0.3 thick between the handles, 3 from the boss | `ChromeTrim` |
| Hang loop | A torus r 1.6 (tube 0.35) on the end of the upper handle | `ChromeTrim` |
| Jaws | Upper and lower jaw bars 6 long x 1.8 x 2.4 from the boss to X -7, a **1.2 throat** between them (the ticket slot, visible in silhouette). A die pin r 0.6 drops from the upper jaw's tip | `ChromeTrim` |
| Chad cup | A barrel r 2.2 x 2.6 under the lower jaw's tip, rounded bottom: "who has the punch" from across the cabin | `ShuttleOrange` |

**Sockets:**
- `Grip`: between the handles, 9 from the boss, +X along the handles. It is the hand.
- `Hang`: the loop centre.
- `Die`: the throat at the die pin. The punch FX and sound play here.

**Collision:** two boxes: the handles (15 x 2.6 x 6) and the jaw with the cup (7 x 2.6 x 8).

**Tris:** 900.

**Grey and silhouette:**
- It reads as pliers with a ball at the jaw (sketch D). Nothing else in the ship has an open V with a cup.
- Chrome (205) with the orange cup (145) and the yellow grips (202) hangs on a cream halo on slate.

**In first person** (gameplay-coder / editor-operator):
- Held in the right hand, jaw forward and throat up, so the orange cup and a yellow grip show at the bottom right.
- The held-tool Dymo strip prints **TICKET PUNCH** (`Docs/UI_Plan.md` 5.0).
- **Should:** a second mesh `SM_Tool_TicketPunch_Lever` (the upper handle with its jaw, 250 tris, pivot on the boss)
  that rotates 12 degrees closed for 0.08 s at each punch. Otherwise the whole punch jolts 1 cm forward and back.

## 4. The boarding pass

### 4a. The close-up card on the puncher's HUD (gameplay-coder draws; pipeline-artist makes the textures)

**Where:**
- **480 x 200 px at 1080p**, centred horizontally, its bottom edge at **0.94 of the screen height** (top about 0.755).
- It sits below the use prompt and clear of the crosshair.
- It is tilted 2 degrees, stub end up, like a card held out to you.
- It scales with the prompt text scale (`PromptScaleAt1080`), never below 0.75, so the name stays 14 px or more.

**HUD budget** (UI_Plan 5.0):
- It takes the corner-item slot for its 2 s (the manifest peek waits).
- It is not drawn while the M clipboard is up.
- It never covers the use prompt.

**Layout** (px at 1080p; the card's top left is 0,0; built at 2x):

| Part | Where | Look |
| --- | --- | --- |
| Card | 480 x 200, corner r 10 | `HullCream`, 2 px `Ink` edge, drop shadow Ink 35 % soft (offset 4, 6; blur 6) like every HUD shape |
| Header band | y 0 to 40, full width | `CabinTeal`. G badge r 13 at (25, 21) (`ShuttleOrange` disc, `Starlight` edge and G). **GOPHER SPACELINES** Righteous 20, Starlight, from x 46. **BOARDING PASS** Righteous 11, right-aligned to x 340. **ADMIT ONE** Righteous 14, centred on the stub (x 415) |
| Perforation | x 350, y 48 to 190 | Ink dots r 1.5 every 8 px at 40 %; two half-round notches r 9 cut out at top and bottom (transparent) |
| Photo box | x 16-96, y 52-132 | `Starlight`, 2 px Ink border; the passenger's doodle inside (72 x 72); under it **(likeness)** Kalam 12, Ink 60 % |
| PASSENGER | label at (110, 52), value at (110, 66) | Label Courier Prime Bold 12 `CabinTeal`. **Value drawn live:** the passenger's name in caps, Courier Prime Bold 19 Ink, shrunk to fit 230 px (floor 14, then cut with an ellipsis) |
| TO | label at (110, 98), value at (110, 112) | **Value drawn live:** the run's destination, Courier Prime Bold 16 Ink, shrunk to fit 230 px |
| Fine print | from (16, 168) | **NON-REFUNDABLE . NON-TRANSFERABLE . NON-NEGOTIABLE**, Courier Prime Bold 10, Ink 60 % (decoration) |
| Stub: seat | **SEAT** label centred at (415, 50); **value drawn live**, centred at (415, 88) | Label Courier 12 Teal; the seat (`2A`) Righteous 46 Ink |
| Stub: target | a dashed ring r 13 at (415, 146); **PUNCH HERE** Courier 10, Ink 60 %, centred at (415, 166) | Ink 50 %, 12 dashes |

**No Orange stub and no blue diamond.** Those belong to the Next step ticket: the pass is teal-headed with its stub on
the right, so the two never read alike.

**Textures (pipeline-artist; Pillow, like the icons; UserInterface2D, sRGB, no mips; the fonts in `Art/UI/Fonts/`):**
- `T_UI_BoardingPass`: 960 x 400 RGBA. Everything above except the live values, including the shadow; the photo box
  is empty.
- `T_UI_BoardingPass_Punched`: the same, with the dashed ring replaced by **a hole r 11 cut clean through the card and
  its shadow** (alpha 0) and a 2 px Ink 45 % rim round it.
- `T_UI_PassChad`: 48 x 48, a cream disc r 9 at 1x with a 1 px Ink 60 % edge.
- `T_Pass_Doodle_Pillbox` / `_Fedora` / `_SunHat` / `_Bowler`: 160 x 160 RGBA. A pencil doodle in Ink (5 px lines at
  160, round caps): a round head, dot eyes and a small smile, wearing that hat. The hat alone is filled with its own
  swatch (the sketch's pillbox). Chosen by the passenger's hat.

**Motion (2.0 s from the server's confirm):**

| Time | What happens |
| --- | --- |
| 0 to 0.15 s | Slides up 24 px and fades in (ease-out) |
| 0.35 s | The punch: swap to `_Punched`, the card dips 3 px and back (0.08 s), the chad falls 60 px turning and fades over 0.4 s, `SFX_TicketPunch` |
| 1.75 to 2.0 s | Slides down 24 px and fades out |

- Reduced motion: no slide and no chad; the swap still happens at 0.35 s.
- "Already punched" draws no card (the prompt line says it).
- The M clipboard's punched hole after a name (UI_Plan 4.3) uses this hole: a clean hole with a thin Ink rim.

### 4b. The pass prop: `SM_Pax_BoardingPass`, `SM_Pax_BoardingPass_Punched`

A small copy of the card that the passenger holds out during the check: 1.3x real, **20 x 9 x 0.4 cm**, printed the same
on both faces.

**Pivot:** `Grip` at the body end. +X runs along the card to the stub; the faces are ±Y.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Card | 20 x 9 x 0.4, corners r 0.6 | `HullCream` |
| Header band | The top 2.2 of the card on both faces, 0.05 proud | `CabinTeal` |
| Faux type | Three bars 0.4 tall (9, 7 and 8 long) on the body | `Ink` |
| Stub | The last 6 at +X, behind a row of 8 Ink dots 0.3; a seat block 1.6 x 2.2 | `Ink` |
| Target | An Ink ring r 1.3, 0.2 wide, at the stub's centre | `Ink` |
| **`_Punched`** | The ring becomes a **hole r 1.2** through the card (8 sides) with an Ink ring r 1.5 round it on both faces. At 1.2 m the hole is about 19 px: you see the scene through it | as stated |

**Sockets:** `Grip` (the passenger's fingers), `Hole` (the target centre; the punch's `Die` lines up here).

**Collision:** one box, the card. It is only for the Should flutter: physics on, 5 g, heavy damping (physics-netcode),
and it can go overboard with no fee.

**Tris:** 60 / 120.

**Holding it** (editor-operator and gameplay-coder):
- A socket `PassHand` on the mannequin's `hand_r`.
- The pose: upper arm forward about 70 degrees, forearm 20 degrees up, card face to the puncher. A held additive frame
  until a Fab reach clip is added.
- It shows from the hold's start until the card closes. At 0.35 s it swaps to `_Punched`.

### 4c. The verified tick: `T_Pax_Verified`

- **Recipe:** the mood-icon recipe (1024, then 256; Starlight rim 32, Ink outline 64, flat fill). **No circle**: a fat
  **check mark** sticker filled `GoGreen` (stroke 150 at 1024, round caps and joint). Done is "green and a tick" (UI_Plan
  call 9), and a circle would be a face.
- **Where** (gameplay-coder): its own `UMaterialBillboardComponent`, 0.16 m (the face is 0.35). Offset from the mood
  face: **-ReaderRight x 0.22 m, -Up x 0.10 m**, so it sits on the face's lower left, edge to edge. The want bubble
  keeps the reader's right.
- It scales with the face (the 90 px cap makes the tick about 41 px).
- It shows on every machine whenever the mood face shows and the passenger is verified. The stowaway never gets one.
- **Grey check** (sketch B): it reads by shape on slate, on cream and on space, and beside a Go Green Happy face.

## 5. The stowaway

**A passenger-mesh variant plus props, not a new body.** It uses the same template mannequin (`SKM_Manny_Simple`), the
same animation set and the same tint material. The trench, collar, hat and shades carry the identity, so when the
passengers get their real low-poly alien bodies, the stowaway gets the same body and keeps its props.

| Piece | Build | Swatch | Tris |
| --- | --- | --- | --- |
| Body tint | `MI_Pax_RockDust`: `M_Pax_Placeholder` with RockDust's `SwatchUV`, on every slot. **Only the stowaway wears RockDust** | `RockDust` | - |
| `SM_Stowaway_CoatSkirt` | Attached at `CoatSocket` on `pelvis`. A 12-sided tube from the waist (r 21, Y scaled 0.8) to the hem (r 25), 52 below: just under the knee, near straight (a trench, not a dress). A front vent 8 wide in the lower half and a back vent. A 5 cm belt at the top with a square buckle 6 x 5 at the front and two tie ends hanging 15 | `RockDust`, belt `RockShadow`, buckle `ChromeTrim` | 400 |
| `SM_Stowaway_Collar` | Attached at `CollarSocket` on `neck_01`. The collar turned up past the ears: an open ring of 10 segments (a 70-degree gap at the front), r 10 at the base to r 14 at the top, 14 tall, 1.5 thick, rounded tips (no points) | `RockDust` outside, `RockShadow` inside | 220 |
| `SM_Pax_Hat_SnapBrim` | On `HatSocket`, tilted **12 degrees forward** (pulled low). The fedora recipe with an Ink crown (10 sides, r 10.5 to 9, 12 tall, front pinch), a `PanelSlate` band 2.8, and a brim r 19 snapped down 3 cm at the front and up 1 cm at the back. Round shapes only (the hat rule) | `Ink`, band `PanelSlate` | 350 |
| `SM_Stowaway_Shades` | On `ShadesSocket` (head, 1 cm in front of the eyes). Chunky 60s wayfarers at 1.5x: an Ink frame front 16 W x 5.5 H x 1.2, two trapezoid lenses 6.5 x 4.5, a Starlight glint sliver 0.6 wide across each lens, arms 12 back into the head | `Ink`, lenses `DeepSpaceGlass` (0.2), glint `Starlight` | 200 |

**No collision** on any piece (the capsule is the body).

**Grey and silhouette** (sketch D):
- The low brim and the raised collar merge into one block with no neck and no face, and a black band where the eyes
  were.
- The straight coat runs to the knee with a vent.
- No passenger has that outline, and nobody else wears RockDust.
- Its value (104) sits near Walnut and the teal seats, so seated it reads by the hat and the shades.

**Poses** (gameplay-coder / editor-operator, AnimBP; template clips now, Fab packs later as for the passengers):

| State | Pose | Placeholder |
| --- | --- | --- |
| Hidden: cubicle | Standing in the cubicle at `StowawaySpot`, unseen behind the door | `MM_Idle` |
| Burst out (0.3 s) | Startled: arms up, knees bent, hat tipped back 10 degrees. **Should:** drops the newspaper (below) | A held additive frame |
| Hidden: rack | The body hidden; `SM_Stowaway_Case` shown at the capsule (section 6) | - |
| Bolting | Jog, upper body leaned forward 10 degrees, head down. **Could:** one hand on the hat | `MF_Unarmed_Jog_Fwd` at the bolt speed |
| Tired (8 s, catchable) | Hands on knees, bent 40 degrees at the hips, head up toward the nearest crew member, shoulders bobbing 2.5 Hz with the pant sound. This pose is the "grab it now" read, with the use prompt | A held frame plus a code bob |
| Seated, sulking | The passenger sit pose, arms folded, chin down, head turned 20 degrees to the window; hat and shades stay on. A mood face like a passenger; never a tick | The sit pose plus additive arms |
| Under the console (Should) | Knees up, arms round them, under the console lip; only the hat, the shades and the coat's top show from the pilot seat | A held frame |

**`SM_Stowaway_Newspaper`** (Should, 150 tris, no collision):
- A broadsheet held open, 40 W x 30 H, with a centre fold at 20 degrees; `StationPanel`.
- Masthead **THE DAILY CRATER** (Ink, cap 3.5), faux-type bars, and a headline block
  **STOWAWAYS: A GROWING PROBLEM** (cap 2.0).
- **Two eyeholes** r 2 (8 sides) in the upper middle, 7 apart.
- Seen for the 0.3 s burst, then left lying flat on the loo lid (gameplay-coder spawns it at `StowawaySpot` raised to
  the lid). It is gone at MissionStart.

## 6. The suitcase with legs and the cubicle door

**`SM_Stowaway_Case`** (the rack hiding spot, 1,100 tris). It copies `SM_Bag_Suitcase` so it blends in with the bags,
but **stands on end on two legs**.

**Pivot:** floor centre (between the shoes). +X is the front (toward the rack's open aisle side), +Z up.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Case | 55 W (Y) x 32 D (X) x 80 H, bottom at Z 22, bevel 3; a 3 cm seam band round the four sides at mid-depth; corner bumpers on the 4 vertical edges | `CabinTeal`, band `HullCream`, bumpers `ChromeTrim` |
| Handle | On top: a bar grip 18 long r 2 on two posts (1.5x), two latches beside it. It is a bag: the Grab target | `HiVisYellow`, latches `ChromeTrim` |
| Legs | Two cylinders r 4.5 from Z 4 to Z 24 at Y ±8, each with a 10-degree knee kink | `RockDust` (the coat: the clue matches the culprit) |
| Shoes | Rounded boxes 14 L x 8 W x 6 H, toes +X | `Ink` |
| **MINE tag** | The bags' tag card (15 x 8 x 0.4) hanging down the front face from the handle on a cord loop 10 long (cyl r 0.4), tilted 10 degrees. **MINE**, hand-lettered, cap 4.5 (1.5x). **No bag id and no surname**: every real tag is typed `L-01 / PLOOM`; this one is scrawled | `Starlight` card, `Ink`, `ChromeTrim` cord |

- **No collision on the mesh.** In this state the stowaway's capsule is sized to the case (radius 34, half-height 52;
  gameplay-coder), so it stands in the rack, blocks the CYCLE and takes the Grab.
- **Placement:** on the rack floor at a back corner, front to the open side, so the legs and the tag face the aisle. The
  checked bags go round it.

**`SM_Stowaway_Case_Open`** (900 tris): what it sheds.
- The case lying open like a clam, both halves flat: 110 x 80 footprint, 16 high.
- The lining is `PanelSlate`. A card is taped inside the lid: **HOME SWEET HOME** (Ink on Starlight, hand-lettered, cap
  3).
- Two flat collision boxes, no NavMesh effect, not grabbable. It stays in the rack until MissionStart.

**The reveal on Grab** (gameplay-coder; about 1 s):

| Time | What happens |
| --- | --- |
| 0 to 0.3 s | The case hops twice (4 cm), latch clack |
| 0.3 s | The character shows at full height in the Burst pose; the case mesh hides; `SM_Stowaway_Case_Open` spawns on the spot and tips back 90 degrees about its back bottom edge over 0.3 s (clatter at 0.6 s) |
| 0.6 s | It bolts |

The grab simply ends (the case is not a held prop).

**The cubicle door** (built meshes, gameplay-coder's motion):
- **Rattle (1.0 s, on Use):** both leaves shake ±2 degrees about their hinges at 11 Hz with 0.5 cm in-out jitter; the
  OCCUPIED slider jiggles ±0.3 cm.
- **Burst (0.2 s):** the bifold snaps fully open, overshoots 8 degrees and bounces back over 0.3 s. The stowaway comes
  out at `ExitPoint` in the Burst pose.
- As it leaves, **the slider flips to VACANT**.

## 7. SOULS ABOARD on the repeater (gameplay-coder; no new art)

**What the plate can show today:**
- The built repeater (`AShoreLeavePost`, repeater mode) sets the `Word` seat to `ABOARD` or `_Blank` and the five card
  seats to the counter.
- It **hides on runs with no Shore Leave phase**.
- `SM_Flip_Word_SoulsAboard` (two lines, SOULS / ABOARD, cap 4.5) is built and imported but no code uses it.

**To add:**
- **Show the repeater on every passenger and mixed run.** It stays hidden on cargo runs.
- **In flight** (Launch until the docking clamp at Arrival): `Word` = `SM_Flip_Word_SoulsAboard`. `Card_1` is the tens
  (`_Blank` under 10), `Card_2` the units, and `Card_3-5` are `_Blank`. So it reads `SOULS ABOARD  5`.
  - The count is every passenger and stowaway inside the ship, not crew.
  - A floater outside, or anyone thrown out by stage 9's lever, drops it. It must drop: it is the counter's honesty.
- Boarding and Shore Leave stay as built (blank, then ABOARD n/n). Each changed card plays `SFX_FlipClack` (built).

**Readability:**
- The figure (cap 10) reads from the far seat (about 23 px at 5.3 m).
- SOULS ABOARD (cap 4.5) reads to about 3.5 m, which is the inner door's own aisle.
- The clue works as a pair: the M clipboard's `MANIFEST 4` against the plate's `5`.

## 8. Sounds (placeholders in `Tools/Audio/synth_sfx.py`; the Audio README table format)

| File | What it is | Goes in | Loop / one-shot | Unreal asset |
| --- | --- | --- | --- | --- |
| `SFX/SFX_TicketPunch.wav` (new) | A crisp chrome "chk-tik": a sharp 2 kHz click, a tiny paper snip, a spring "tink" tail. Volume 0.6 | At the punch's `Die` on the punch (puncher local; others hear it at ATT_SFX_Small) | one-shot (0.25 s) | `/Game/Audio/SFX/SFX_TicketPunch` |
| `SFX/SFX_WCDoorRattle.wav` (new) | Two thin plastic leaves rattled hard in their track at about 11 Hz, a hinge squeak at 0.4 s and a last thump. Volume 0.7 | At the cubicle's `UsePoint`, ATT_SFX_Medium | one-shot (1.0 s) | `/Game/Audio/SFX/SFX_WCDoorRattle` |
| `SFX/SFX_WCDoorBurst.wav` (new) | The bifold banging open (a hollow plastic clatter), then a comic toilet-flush gurgle tail (the airline's loo). Volume 0.8 | At `UsePoint`, ATT_SFX_Medium | one-shot (1.2 s) | `/Game/Audio/SFX/SFX_WCDoorBurst` |
| `SFX/SFX_CaseStandUp.wav` (new) | Two latch clacks, a scuffle of shoes on the rack floor, then the empty case clattering onto its back (a hollow thunk at 0.6 s). Volume 0.7 | At the case, ATT_SFX_Medium | one-shot (1.0 s) | `/Game/Audio/SFX/SFX_CaseStandUp` |
| `SFX/SFX_StowawayPant.wav` (new) | Breathy cartoon panting, 2.5 per second: in/out pairs of filtered noise, the out breath a little lower. No voice. Volume 0.5 | On the stowaway, ATT_SFX_Small | loop (2.0 s, seamless) while Tired | `/Game/Audio/SFX/SFX_StowawayPant` |
| `SFX/SFX_StowawayScamper.wav` (new, Should) | Quick tiptoe pitter-patter on a metal floor, cartoon fast. Volume 0.4 | On the stowaway, ATT_SFX_Medium | loop while Bolting | `/Game/Audio/SFX/SFX_StowawayScamper` |
| `SFX/SFX_FlipClack.wav` (built) | The repeater cards | as built | one-shot | `/Game/Audio/SFX/SFX_FlipClack` |
| `SFX/SFX_SeatClunk.wav` (built) | Buckling the caught stowaway | as built | one-shot | `/Game/Audio/SFX/SFX_SeatClunk` |

## 9. Budgets and checks

- **Tris:**

  | Asset | Tris |
  | --- | --- |
  | Hook board | 700 |
  | On-order card | 80 |
  | Punch | 900 (+250 lever, Should) |
  | Passes | 60 / 120 |
  | Coat skirt | 400 |
  | Collar | 220 |
  | Hat | 350 |
  | Shades | 200 |
  | Case | 1,100 |
  | Open case | 900 |
  | Newspaper | 150 |

  About 5,200 in all.
- **Renders for review (pipeline-artist):**
  - the hook board with the punch home and with the punch gone;
  - the punch alone, three views, plus solid black;
  - the pass prop, plain and punched, at 1.2 m;
  - the stowaway (mannequin + props) front, side and back, plus solid black beside P-02;
  - the case in a rack with two real bags, plus solid black;
  - the open case;
  - the newspaper;
  - the HUD textures on a cream and a dark strip;
  - every render also in `_Gray`.
- **In level (editor-operator):**
  - the board from the cockpit door queue (2 m) with the door open and shut (the leaf behind it);
  - the punch held in first person;
  - the pass card over the cabin at 1080p and in a 960 x 540 window;
  - the tick over seated passengers from the aisle;
  - the stowaway bolting down the aisle and tired in the hold;
  - the case in the rack from the hold door (are the legs and the MINE tag visible?);
  - the repeater reading SOULS ABOARD 5 from the far seat.

## 10. Calls made here (art-director, 18 Dec 2026; ArtStyle open question 22)

1. The hook board hangs on drop rods 10 cm off bulkhead B so the open cockpit door slides behind it (the plan's strip
   is the leaf's parking spot).
2. No clipboard hook; the ticket-book hook carries an ON ORDER card until stage 9 (no empty halo).
3. The TICKET CHECK card's line **3. COUNT THE HEADS** is a light hint toward the souls counter. game-designer may cut
   that line if it gives the clue away; the card stays.
4. The punch is chrome with an orange chad cup and Hi-Vis grips only.
5. The pass is teal-headed with its stub on the right, never orange-stubbed like the Next step ticket.
6. The verified tick is a Go Green check-shaped sticker on its own billboard at the face's lower left.
7. The stowaway is a passenger variant: RockDust trench (a new role for the cell, stowaway only), raised collar, Ink
   snap-brim pulled low, Ink wayfarers.
8. The fake case is a teal suitcase on end with RockDust legs and a hand-scrawled MINE tag; it sheds an open case with
   HOME SWEET HOME inside.
9. The burst leaves a newspaper with eyeholes on the loo, and the slider flips to VACANT.

**Calls [Claude, 19 Dec 2026]:**
- The TICKET CHECK card keeps "3. COUNT THE HEADS (HEADS MAY VARY)". It's a light nudge toward the souls counter, which suits a co-op party game, and finding the stowaway is still the crew's work.
- The hook board hangs on drop rods so the open cockpit door slides behind it, as above.

## Review 1: renders 45 and 46 (art-director, 18 Dec 2026)

Sheets: `Art/FirstPlayable/Renders/46_Stage8.png` and `45_Stage8_HUD.png` (with `_Gray`).

**Verdict: pass with fixes. Every fix is on the stowaway's coat (A to C). Hat and case placement (D, E) are notes for
editor-operator.**

### What passes
- **Hook board:**
  - The PURSER header, both cards and the hooks are all readable.
  - The punch hangs from hook A on its loop over the cream halo; with it gone, the empty cream shape says "punch here".
  - The drop rods are there.
  - In grey the board (82), the halo (about 230) and the cards read apart.
- **Ticket punch:**
  - It reads as pliers with the orange cup and the throat; the solid-black view is a tool nothing else in the ship
    looks like.
  - Hi-Vis is on the grips only.
  - ChromeTrim renders a little steel-blue under this sky, like the rack rails: consistent, no change.
- **Pass props:** the teal header, the dotted stub and the target ring; the punched hole is a clean 8-sided hole with
  its Ink ring.
- **Shades:** big, black, with the two glint slashes. This is the face read at any distance.
- **Suitcase with legs:** the teal case on end on two RockDust legs with Ink shoes. In solid black it is "a suitcase with
  legs" at once; the MINE tag hangs from the handle down the front.
- **Open case:** the HOME SWEET HOME card is in the lid. The little cream pillow wasn't briefed, but it's in the
  palette and funny: keep it.
- **Newspaper:** THE DAILY CRATER, the two eyeholes and the headline all read; the dropped copy lies flat.
- **HUD textures (45):**
  - the cards match the layout;
  - the hole is cut through the card and its shadow, with the rim;
  - the chad, the four doodles (each hat in its own swatch) and the tick at 256 / 90 / 41 px all read;
  - everything reads on cream and on slate, and in grey.

### Text over budget: keep it, don't cut
The extra triangles are the letters. On this set the letters *are* the content: the hint card, ON ORDER, the
newspaper gag, and the pass faces that make the hole read. These are static wall and hand props: 1,243 tris for a
board, 200 for a card and 523 for a newspaper cost nothing next to one passenger. Don't decimate the text either:
broken letters at cap 1.4-1.6 would stop reading at arm's length.

The new budgets are what was built:

| Asset | Tris |
| --- | --- |
| Hook board | 1,250 |
| `_OnOrder` | 200 |
| Passes | 100 / 140 |
| Newspaper | 525 |

The rule for later briefs: **budget sign text apart from the mesh** (about 25 tris per letter at the sign font's
resolution).

### Fixes (pipeline-artist)

**A. The coat reads as a kilt on a bare, muscled body.**
- From the front and the back, the RockDust mannequin torso shows every muscle above the belt; with only a skirt below,
  it reads as a man in a kilt or an apron, not a trench coat.
- Add **`SM_Stowaway_CoatTop`** (about 500 tris, no collision, on `CoatTopSocket` on `spine_03`):
  - a shell over chest and back from 3 cm under the belt up to the shoulders, standing 2 cm off the mannequin
    everywhere, so no muscle shows. 16-segment loft, smooth shading;
  - notched lapels: two flat plates 1 thick, 12 long, from the collar's base to the second button row;
  - double-breasted: 2 x 3 buttons r 1.2 (`RockShadow`);
  - an epaulette 12 x 5 x 1 on each shoulder with a button;
  - a storm flap on the wearer's right chest: a plate 1 proud.
- Swatches: `RockDust`, buttons and the lapel undersides `RockShadow`.
- **Could:** `SM_Stowaway_Cuff`, a RockShadow strap at each wrist (`lowerarm_l` / `_r`), 60 tris each.

**B. The skirt splits into shorts from behind and an apron from the front.**
- The front vent runs from the buckle to the hem, and the back vent splits the skirt into two legs.
- Make the vents: front **only the lower 25 cm**; back **only the lower 20 cm, 6 wide**.
- Lengthen the skirt by 8 cm so the hem sits just under the knee (60 below the waist).

**C. The collar is a box.**
- It rises as flat, hard-edged panels to eye level, like a neck brace.
- Make it **11 tall**, flare the top to **r 15** so it opens like a turned-up collar, and give it smooth shading with a
  0.5 bevel on the edges (fabric is manufactured: smooth bevels, not facets).
- It should still hide the neck and the jaw.

### Notes for the other agents
- **D. The snap-brim is not pulled low** (editor-operator / gameplay-coder: the stowaway's hat transform).
  - In the render it sits high on the crown like P-02's, with a gap above the shades.
  - On the stowaway only: hat **3-4 cm lower** on `HatSocket` and pitched **12 degrees forward**, so the brim's front
    touches the top of the shades.
- **E. The case faced sideways in the rack render** (editor-operator, and the next preview).
  - Its legs and MINE tag pointed at the trunk, not at the open LUGGAGE side.
  - Place it with +X toward the rack's open (aisle) side, per section 6, so the legs and the tag are what the crew sees.
- **The pass in P-02's hand points down** because of the A-pose. That is the pose, not the mesh; the held-out pose in
  section 4b fixes it.

### Re-render after the fixes
The stowaway front, side, back and solid black beside P-02, with the hat lowered (or a note that D is left to the
editor), and the case in the rack facing the aisle. Everything else is accepted as built.

## Review 2: the stowaway and the rack, after fixes A-C and E (art-director, 18 Dec 2026)

Sheet: `Art/FirstPlayable/Renders/46_Stage8.png` (+ `_Gray`), the stowaway tiles and the rack shot.

**Verdict: pass. One small fix on the hat, plus one optional fix.**

### What passes
- **A. Coat top:** pass.
  - From the front it now reads as a trench: double-breasted buttons, lapels, the belt and buckle.
  - From behind, the smooth shell covers the whole back: no muscle shows above the belt.
  - The 27 cm lapels follow the brief's wording and read well at a distance.
- **B. Skirt:** pass. At 60 cm the hem sits just under the knee, and the short vents keep it one coat from the front,
  the side and the back (no more kilt or shorts).
- **C. Collar:** pass. It is flared and opens like a turned-up collar. The chin showing in the front gap is the briefed
  70-degree opening; leave it.
- **Hat transform:** pass. The brim sits on the shades, as the "pulled low" read needs.
- **Silhouette (grey, solid):** pass. The hat-collar block, the coat to the knee and the double row of buttons are
  apart from P-02 at a glance.
- **E. Rack:** pass. The case faces the LUGGAGE side, and the RockDust legs, Ink shoes and the MINE tag are what you see
  first. It sits among the real bags without looking like one of them.

### Fix (pipeline-artist)
- **F. The hat reads as a top hat.** The taller crown sticks up from the brim as a straight stovepipe, most clearly from
  the front and the back.
  - Keep the extra height *below* the brim, inside the head, if the low fit needs it.
  - **Above the brim, show at most 12-13 cm of crown**, tapering r 10.5 to 9 as briefed.
  - Add a lengthwise **top crease** 1.5 cm deep and keep the front pinch, so the top reads as a fedora.
  - The brim stays as built.
- **Optional:** round the lapel points with r 1 corners. In the close-up they are sharp shards, and spikes mean danger
  in the shape language; at play distance they read fine.

No re-render is needed for the optional item; F needs one front and back tile of the stowaway.
