# Art brief: stage 9, the ticket offer and Express Disembarkation

**From:** art-director, 19 Dec 2026. **Status:** brief; nothing built.
**For:** pipeline-artist (meshes, textures, sounds). There are look and motion notes for gameplay-coder (lever, gauge,
lamp, offer beats, held book, lines) and placement for editor-operator.
**Spec:** `Docs/PassengerExtras_Plan.md` section 6 (the Content list and Tone); `Docs/MissionFlow_Plan.md` 4a (the
original pitch and the tone rules); `Docs/ShipLayout_Plan.md` sections 1, 8 and 19.2 (where the lever goes).
- Frames: world = (HF Y, -400 - HF X, 35 + HF Z).
- Bulkhead A's cabin face is HF X 1,225, world Y -1,625. Facing it you look aft: **starboard is on your left**.

**Style:** `Docs/ArtStyle.md`.
- Every colour is a palette cell; **no new cells**.
- See ArtStyle "Express Disembarkation and the ticket offer (stage 9)".

**Sketch:** `Docs/Art/Stage9_Lever_Sketch.png` (and `_Gray`) holds:
- A: bulkhead A's starboard half from the cabin, with the new panel, the CYCLE twin, the docking station, the door
  and a crew member for scale;
- B: the lever panel front, guard shut;
- C: the side section: the guard's and the lever's travel, and the head clearance;
- D: the INTERLOCK tile's three states and the gauge;
- E: the ticket book on the purser's board, with its halo, and the book alone;
- F: the thinking bubbles and the cash wad;
- G: a silhouette line-up (book, punch, pass, wad).

It is built by `Docs/Art/stage9_lever_sketch.py`.

**Golden assets:**
- `SM_Airlock_CyclePanel` (the slate panel, the lens kit, the taped card);
- the SEAL WARNING tile (`SM_SealWarn_Tile_*`: the docking annunciator recipe at 1.5x);
- `SM_DockStation_DialNeedle` (reused here at 1.5x);
- `SM_Cabin_PurserHooks` and `SM_Tool_TicketPunch` (the stationery set);
- `SM_Float_Bubble` and `SM_FloatRing_*` (stage 11, reused as built).

## 0. The idea in one line

A polished 60s enamel sign that thanks you for flying, bolted over a real red-guarded lever. The airline's promise
(NEW!, a G badge, three friendly steps) sits right on top of the cut corner (a taped card: INTERLOCK ON ORDER). The
safety marks tell the truth, and the joke is in the words around them.

## 1. Already built (reuse, don't rebuild)

- **The CYCLE twin** on bulkhead A (`SM_Airlock_CyclePanel` at `CyclePanel`, Y +88) with its SEAL WARNING tile.
- **The docking station** on bulkhead A's `Stage9` socket (Y +117 to +187, Z 88 to 202). It took the reserved spot.
- **The lens kit and the annunciator tile recipe** (`dk_tile_set`, marks `circle` and `tri`, `blink=True`).
- **The purser's hook board** with hook B and its `Home_TicketBook` socket; `_OnOrder` (hidden by stage 9).
- **The pass prop** `SM_Pax_BoardingPass_Punched` and the verified tick `T_Pax_Verified`.
- **The stowaway** (RockDust trench, collar, snap-brim, shades) and its `StowawayHatTransform`.
- **Outside:** `SM_Float_Bubble`, `SM_FloatRing_Full/_Half/_Low/_Flat`, the whip and beacon, the tug, the HUD
  marker (section 6 here).
- **Sounds:** `SFX_HoldDoorBang`, `SFX_BlowoutRush`, `SFX_DraftWind`, `SFX_ReelRatchet`, `SFX_ClampClunk`,
  `SFX_AirlockBuzz`, `SFX_PumpThrum`, `SFX_FullDing`, `SFX_PAChime`, `SFX_BubblePop`, `SFX_TugHonk`.

## 2. Where the lever goes (the reserved spot is gone)

The plan put the lever on bulkhead A's cabin face starboard of the inner door, at the reserved spot beside the CYCLE
twin. On 18 Dec Jake gave that spot (Y +110 to +195) to the **docking station**. The starboard half of the face is
now full from the floor to Z 202:

| What | HF Y | HF Z |
| --- | --- | --- |
| Inner door surround | -65 to +65 (it narrows above Z 155: the stadium top) | 0 to 220 |
| Seal lamps, AIRLOCK sign | -30 to +30 | 220 to 247 |
| Repeater | -50 to +50 | 252 to 278 |
| Grab handle | +70 | about 128 to 152 |
| CYCLE twin, its SEAL WARNING tile | +76 to +100 | 115 to 176 |
| Docking station panel | +117 to +187 | 88 to 202 |
| The wall's top edge (the arc) | Z = 150 + sqrt(200² - Y²): 323 at Y 100, 282 at Y 150, 221 at Y 187 | |

**The one clear area is above them: Y +70 to +150, Z 206 to 270.** The lever panel goes there:
- The lever column sits directly over the CYCLE twin. The airlock's controls become one stack: CYCLE, SEAL WARNING,
  and the lever on top.
- The sign sits over the docking station.
- The lever is out of passengers' reach and needs a deliberate reach up, so it reads as "not a light switch".

**Panel pivot** (the back plate's centre on the wall): **HF (1,225, +110, 238) = world (110, -1,625, 273), yaw -90**
(+X out of the face into the cabin, world -Y). pipeline-artist adds the socket **`ExpressLever`** at that pose to
`SM_Ship_BulkheadA` when it is next rebuilt; until then, editor-operator places the actor at the world transform.

**Clearances (editor-operator checks):**
- **Docking station panel top (Z 202):** 4 cm gap. If its header or Gibby badge stands taller, raise the panel up to 6 cm.
- **Repeater (Y +50):** 20 cm clear.
- **AIRLOCK sign (Y +30):** 40 cm clear.
- **The arc:** 12 cm clear at the outboard top corner (Y +150, Z 270).
- **Guard, open:** reaches Z 275 at Y +75 to +97, where the wall rises past Z 320.
- **Lever, fired:** sticks out 45 cm at Z 214. That is 25 cm or more over the head of a crew member using the CYCLE
  twin or the docking station under it.
- **Reach:** standing 1.2 m back (eye 165), you look up about 35 degrees to the handle. The gauge and the lamp are in
  the same view.

**Plan text to update (not mine; for the producer):**
- `ShipLayout_Plan.md` section 1 still says stage 9 "re-picks the lever's place". This is that place.
- `Brief_Stage11_Blowout.md` 2b and `ShipLayout_Brief.md` (bulkhead A table) still name the old "stage 9 spot".

## 3. The lever panel: `SM_Cabin_ExpressPanel` + `_Guard`, `_Lever`

**Panel frame used below:** u = across, **+u to the reader's right (toward the door)**, v = up, both from the panel
centre. The panel is 80 W x 64 H (u -40 to +40, v -32 to +32). **The lever column is on the door side.** Unreal flips Y
on import, so check the imported mesh against sketch B before placing it.

**Pivot:** the back plate's centre on the wall, +X out of the wall, +Z up.

| Part | Build (cm, panel frame) | Swatch |
| --- | --- | --- |
| Back plate | 80 W x 64 H x 3, corner r 4, bevel 0.8; a 1 wide lip; six screw heads r 0.8 at (±36, ±28) and (0, ±28) | `PanelSlate`, lip and screws `ChromeTrim` |
| Sign plate | 42 W x 26 H x 1, corner r 2, at u -37 to +5, v +3 to +29; a 0.8 slate inner rule 1 in from the edge | `HullCream`, rule `PanelSlate` |
| Sign: badge | The G badge placeholder (orange ring, cream disc, Ink G; no gopher face) r 3.5 at (-32, +24) | as the float ring's badge |
| Sign: title | **EXPRESS** (cap 4.5, sign font) centred at (-14, +24); **DISEMBARKATION** (cap 3.0) at (-16, +18.5) | `Ink` |
| Sign: swoosh | Three speed lines under the title, 34 / 26 / 18 long, 1.2 / 0.9 / 0.6 tall, rounded ends, left-aligned at u -33, v +15.3 / +13.8 / +12.6 | `ShuttleOrange` |
| Sign: thanks | **Gopher Spacelines thanks you** / **for flying with us.** (cap 1.6, the friendly sans) at v +10 and +7.7, centred u -16 | `Ink` |
| Sign: steps | **1. LIFT  2. PULL  3. WAVE GOODBYE** (cap 1.2, typewriter) at v +4.8 | `Ink` |
| NEW! burst | An 8-point starburst r 4.5 (inner r 2.8) at (+2, +28), overlapping the sign's top right corner, 0.6 proud; **NEW!** (cap 1.4) | `ShuttleOrange`, letters `HullCream` |
| Gauge | Bezel ring r 9 to 10.5, 1.2 proud; face r 9 at (-26, -15) (section 3c) | `ChromeTrim`; face `HullCream` |
| Gauge label | **REFILL 60 SEC** (cap 1.0) under the bezel at v -27.5 | `HullCream` |
| INTERLOCK header | **INTERLOCK** (cap 1.6) at (-4, -8) | `HullCream` |
| INTERLOCK seat | A recess for the tile (19.5 x 8.25), centre (-4, -14) (section 3d) | `Ink` |
| ON ORDER card | A taped card 16 x 4.5 x 0.2 at (-4, -24.5), tilted 3 degrees: **LAMP WORKS.** / **INTERLOCK ON ORDER.** (cap 1.1, hand-lettered), two tape tabs | `HullCream`, `Ink`, tabs `Regolith` |
| Gate plate | 24 W x 49 H x 1 at u +12 to +36, v -28 to +21: the lever's backing | `Ink` |
| Hazard frame | A 2 wide border round the gate plate (u +10 to +38, v -30 to +23), 45-degree stripes at 2.5 pitch | Hazard stripe (`HiVisYellow` + `Ink`) |
| Pivot boss | A cylinder r 3.5 x 3 along X at (+24, -24), X 4 to 7 (on the gate plate's face, which is at X 4) | `ChromeTrim` |
| Hinge block | A chrome bar 22 x 1.5 x 3 deep (X 4 to 7) along the gate's top edge (u +13 to +35, v +21): the guard's hinge | `ChromeTrim` |

**Why the Ink gate:** lit or not, Hazard Red sits about 30 grey levels from Panel Slate (ArtStyle, damage lamps).
On the Ink plate the red guard is 83 levels clear, and the stripe frame round it is the panel's strongest contrast. The
grey test then puts the eye on the lever first, as it should.

### 3a. The guard: `SM_Cabin_ExpressGuard`

- A box cover 22 W x 24 H x 17 deep (X 4.5 to 21.5: its back edges 0.5 off the gate plate), bevel 0.6, u +13 to +35,
  v -3 to +21. It is open at the back (wall side) and the bottom (where the lever arm enters). Its inside is `Ink`.
- On its front face: a **`HullCream` triangle**, side 12, rounded corners, with an Ink **"!"** (cap 6). This is the
  red-and-triangle pairing ArtStyle asks for. It also carries the grey read: cream 233 on red 110.
- `HazardRed`, roughness 0.5 (enamel). Not emissive.
- **Pivot:** the hinge axis, along the guard's top at v +21, **3 cm proud of the gate plate** (X 7, the hinge block's
  front), +Y along the axis. The 2.5 cm of the guard behind the axis swings clear of the plate at every angle.
- **Travel:** 0 = shut, covering the handle; **95 degrees = open**, flipped up and out. Open, it spans X 6 to 31 and
  Z 258 to 275 (world): 8 cm above the handle's highest point, and its top front edge stays 1.2 cm off the plate. Sign:
  positive lifts the free edge away from the wall; check it against sketch C.
- **300 tris.** Collision: none (the actor's use box covers it).

### 3b. The lever: `SM_Cabin_ExpressLever`

- **Arm:** chrome bar 2.4 x 2.4, bevel 0.5, 28 long, from the pivot up, standing on the boss (X 7 to 9.4).
- **Handle:** a **Hi-Vis D-handle** (a stirrup) on the arm's end: 14 W x 8.5 H outside; grip bar r 1.6 across the top;
  side legs r 1.2.
  - The D shape is not the docking lever's T or the docking stick's ball. The three never read alike.
  - Hi-Vis goes only where the hand goes. The arm is chrome.
- **Pivot:** (u +24, v -24, X +8.2): the arm's centre line on the boss, with the rotation axis along u.
  - 0 = up (stowed): the handle's top is at v +12.5, under the shut guard.
  - **90 = out, horizontal (fired):** the handle's end is 45 cm off the wall, at v -24 (world Z 214).
  - Positive brings the handle toward the reader.
- **400 tris.** Collision: none.

### 3c. The air gauge

- **Face:** `HullCream`, r 9. A 270-degree scale with Ink ticks every 10% (the 50% tick longer).
  - **E** at the empty end; **FULL** at the full end (cap 1.4, Ink).
  - **AIR TANK** (cap 1.2) above the hub.
- **One band only: `GoGreen`, from 92% to 100%,** 1.5 wide just inside the ticks, with an Ink dot beside FULL.
  - This follows the "dial bands are red and green only" rule. An empty tank is not danger, so there is **no red band**.
  - A Hi-Vis caution band would mean "use this", so there is none of that either.
- **Needle:** reuse **`SM_DockStation_DialNeedle` at scale 1.5** (a 7.5 cm Ink blade on a chrome hub), on socket
  `GaugeNeedle`.
  - Same convention as the dock dials: angle = 135 - 270 v, with v the fill from 0 to 1. EMPTY sits where the dock
    dial's 0 sits (the lower left as read), and FULL at its maximum (the lower right).
- **Motion (gameplay-coder):**
  - At a lever cycle the needle swings to E in 0.5 s.
  - It then climbs linearly to FULL over 60 s, read from the replicated refill end time.
  - The lever is ready only when the needle is at FULL.

### 3d. The INTERLOCK lamp: `SM_Express_Interlock_Sealed`, `_Open`, `_Off`

One lamp: the docking annunciator recipe at **1.5x (19.5 x 8.25)**, exactly as the SEAL WARNING tile, with a single-line
legend at cap 2.4 right of the mark. Three sibling
meshes on one pivot (the seat centre, +Z out, +X up; the kit's lens convention).

| Mesh | Lens | Mark (left) | Legend | Material |
| --- | --- | --- | --- | --- |
| `_Sealed` | `GoGreen_Lamp` | Circle | **SEALED** (Ink) | `MI_Palette_Lamp` |
| `_Open` | `HazardRed_Glow` | Triangle with an Ink "!" | **OPEN** (Ink) | `MI_Palette_Lamp` |
| `_Off` | `Ink` | Triangle (Panel Slate outline) | **OPEN** (Panel Slate) | `MI_Palette` |

**Logic (gameplay-coder, from the airlock's replicated inner door state):**
- Inner door sealed: `_Sealed`, steady.
- Inner door open: `_Open`, steady.
- **Open while someone holds the lever:** `_Open` / `_Off` at **1 Hz (0.7 / 0.3 s)**, in step with the urgent
  alarm's accent.
  - The off state is Ink, by the blinking-red rule.
  - Steady states use no off mesh.
- In grey, SEALED and OPEN sit close in value. The circle and triangle and the two words tell them apart, so the
  lamp never relies on colour alone.

250 tris each.

### 3e. The panel's sockets, collision, tris

| Socket | Where (panel frame) | Axes | What |
| --- | --- | --- | --- |
| `GuardHinge` | (+24, +21), X +7 | +Y along the hinge axis | `_Guard` pivot; 0 shut, 95 open |
| `LeverPivot` | (+24, -24), X +8.2 | +Y along the rotation axis | `_Lever` pivot; 0 stowed, 90 fired |
| `GaugeNeedle` | (-26, -15), X +1.6 (on the face) | +Z out, +X up | the dock needle at scale 1.5 |
| `Lamp_Interlock` | (-4, -14), X +0.6 | +Z out, +X up | the INTERLOCK tile |
| `UsePoint` | (+24, +9), X +22 | +X out | the prompt and the use trace; also the alarm's sound point |

- **Collision:** one UCX box round the back plate, plus one box round the gate (u +10 to +38, v -30 to +23, X 0 to
  22): the use target.
- **Tris:** about 1,400 for the panel (sign text 500, gauge 250, stripes 200, the rest 450).

### 3f. Motion (gameplay-coder; every machine, from the replicated lever state)

| Moment | Guard | Lever | Sounds |
| --- | --- | --- | --- |
| Hold starts | 0 to 95 degrees in 0.25 s, ease out | - | `SFX_GuardFlip`; the alarm starts (section 7) |
| Holding (0.25 to 2.0 s) | open | 0 to 60 degrees, linear: the visible count | `SFX_ReelRatchet` loop at 0.4 |
| **Fires (2.0 s)** | open | 60 to 90 degrees in 0.1 s | `SFX_ClampClunk` (0.8); the burst (section 7) |
| Released early | back to 0 in 0.2 s, starting 0.2 s after the lever | back to 0 in 0.3 s | `SFX_GuardFlip` at 0.85 pitch |
| Refused press | lifts 12 degrees and drops (0.25 s), a rattle | stays | `SFX_AirlockBuzz` + the line |
| While the hold is vented | open | stays at 90 | - |
| Hold back at pressure (the cycle-in ends) | closes 0.2 s after the lever | 90 to 0 in 0.6 s | `SFX_GuardFlip` at 0.85 pitch |

- The lever's slow travel is the co-op read: anyone in the cabin sees and hears a pull in progress for 2 s and can
  shout.
- The lever staying down says "the hold is open to space". It matches the refusal line, and nothing has to blink
  for it.

## 4. The walk-up fare ticket book: `SM_Tool_TicketBook` (grabbable, 0.4 kg)

**Purpose:** a 60s conductor's fare book, the punch's partner. It is a fat pad of tear-off tickets on a teal card
back, bound at the top with a chrome bar and a hang ring. A Hi-Vis rubber band goes where the thumb goes. A stubby
pencil is tucked under the band. 1.5x real: **12 W x 20 H x 3.2**.

**Pivot:** the book's centre. +Z up the book (toward the binding), +X out of the front face, +Y across.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Back cover | 12 x 20 x 0.4, corner r 1, bevel 0.2 | `CabinTeal` (0.8) |
| Ticket pad | 11 x 16.5 x 2.2 on the cover, from 0.8 above the bottom. Three stepped leaf bands on each side edge (flat facets, a paper stack) | `HullCream` (0.8), edge lines `Regolith` |
| Top ticket (texture on the pad's face) | The pass's look in small: a teal header band 2.5 tall with **WALK-UP FARE** (cap 1.2, cream); **GOPHER SPACELINES** (cap 0.7); body lines **ONE (1) SEAT** / **CASH ONLY** / **NO REFUNDS IN FLIGHT** (cap 0.7, typewriter). The stub on the right behind a dotted perforation 3 from the edge | `CabinTeal`, `HullCream`, `Ink` |
| Torn stubs | Five rounded paper nubs 1.5 tall peeking out under the binding (tickets already sold) | `HullCream` |
| Binding | A chrome bar 12 x 2 x 3.4 across the top, two rivet heads r 0.5 | `ChromeTrim` (0.2) |
| Hang ring | A ring r 1.8, tube r 0.35, standing up from the bar's centre | `ChromeTrim` |
| Band | A rubber band 1.5 wide round the book, 5 up from the bottom | `HiVisYellow` (0.8) |
| Pencil | A 6-sided stub r 0.6 x 9 under the band, 25 degrees off vertical. Its Ink tip pokes 3 past the inboard edge | `WalnutVeneer`, tip `Ink` |

- **No price on the ticket.** The fare is 500 x the multiplier, so a printed number would lie on half the runs.
  CASH ONLY carries the joke.
- **Sockets:**
  - `Grip`: at the band, front face centre-left, +X out of the face, +Z up the book. The held-tool socket.
  - `Hang`: at the ring's top inside, the point that sits on the hook; +Z up.
- **Collision:** one UCX box 12 x 20 x 3.2. **Tris:** 500.
- **Grey:** the teal back (97) and cream pad (233) split the book in two values, and the Ink pencil tip makes a dark
  notch in the outline. The Hi-Vis band (201) is only about 30 levels off the cream: it is a close-up hand cue, read
  by its colour and where it crosses the teal edges, not a far read.
- **Silhouette (sketch G):** a slab with a ring on top and a pencil notch. It is not the plier-shaped punch, not the
  thin pass, and not the wad.

### 4a. On the purser's board

- The book's `Hang` meets `Home_TicketBook` (hook B, board local Y -10, Z 48). The ring hangs off the hook tip, the
  book's top is at about Z 45 and its bottom at Z 25, with the back cover about 1 cm off the board.
- **`SM_Cabin_PurserHooks_BookHalo`** (40 tris): the hanging book's filled outline, ring and pencil notch included,
  grown 1.2 cm, 1 mm proud, `HullCream`. It is a separate mesh on the board's pivot.
- At stage 9 the code shows `_BookHalo` and the book and hides `_OnOrder`.
- **Check:** the halo's bottom (Z 23.8) clears the TICKET CHECK card's cord (Y -4, Z about 20.8) by 3 cm.

### 4b. Held (gameplay-coder, optional held pose)

- **Idle held:** lower right of the view, front face to the camera, upright, top tipped 20 degrees away, so WALK-UP
  FARE reads. Use the punch's held offsets as the starting point.
- **Offering (the 1 s Use hold on a stowaway):**
  - the book moves 15 cm forward and 5 cm up in 0.2 s, holds for the 1 s, and comes back;
  - the other players see it on the holder's hand socket, as the punch.
- **"They already said no.":** a little shake (roll ±3 degrees twice, 0.3 s). No sound.

## 5. The stowaway's offer beats (procedural; no new animation assets)

Driven by the replicated offer state (None, Thinking, Bought, Refused) on every machine. The **Must** column uses
only what the stage 8 pant uses: actor-level lean and bob, the hat transform, attached props and billboards. The
**Should** column adds procedural bone poses: AnimBP Transform (Modify) Bone nodes or a Control Rig, driven by a pose
variable. That is code, not an animation asset.

| Beat | Must | Should |
| --- | --- | --- |
| **Thinking (3 s)** | 0 to 0.3 s: turns to face the offerer. 0.3 to 2.6 s: **the rummage**, four pats at 0.4, 1.0, 1.6 and 2.2 s; at each pat the mesh dips 1.5 cm (0.1 s down, 0.15 up) and rolls 4 degrees, alternating left and right. 2.6 to 3.0 s: stock still (the suspense). **The thought bubble** `T_Pax_Thinking_1`, `_2`, `_3` at the want-bubble spot, one more dot each second | Hands to the hip pockets (right, then left), then both flat on the chest (the inner pocket), in step with the pats |
| **Bought** | **The money was under the hat:** the hat rises 10 cm straight up off the head and tips back 15 degrees (0.2 s up, 0.4 s held, 0.2 s down). `SM_Stowaway_CashWad` appears on `PassHand` as the hat comes down and is held 1.2 s; `SFX_WalkUpFare`. Then the wad swaps for the built `SM_Pax_BoardingPass_Punched` (1.5 s), **the verified tick shows** (2 s, as a punched passenger), and the stowaway sits as a passenger with its mood face. The coat, hat and shades stay | The right hand goes up to the hat for the lift; the arm is held out with the wad |
| **Refused** | Turns **35 degrees away** from the offerer over 0.3 s and leans back 5 degrees (chin up); the hat drops a further 1 cm. The speech line **"I'll take my chances."** | **Arms folded** (below) |
| **Sulking in the hold (5 s)** | Stands still, turned 35 degrees from whoever let go of it; the mesh sways 1 degree at 0.5 Hz (a huff) | Arms folded |

**Arms folded (Should, one shared procedural pose):** forearms level across the chest at `spine_03` height, right
over left, hands tucked at the opposite elbows, elbows 8 to 10 cm out from the ribs. Start from the upper arms 35
degrees forward and 20 degrees in and the elbows bent about 120 degrees. Tune by eye from the front and the side and
send a screenshot to art-director. **The same pose serves stage 8's "seated, sulking" row**, which still wants it.

### 5a. `T_Pax_Thinking_1`, `_2`, `_3` (128 px icons, Pillow, like `T_Pax_Asleep_Zzz`)

- A `HullCream` round thought bubble with an Ink outline and the two trailing dots, the want-bubble shape.
- One, two or three round Ink dots in a row across its middle.
- **No Signal Blue diamond:** it is not a job for the crew. No colour: thinking is a state, not a mood.
- Shown at the mood face's top right, where the want bubble sits. It never replaces the mood face.

### 5b. `SM_Stowaway_CashWad` (120 tris, no collision)

- A fat roll of notes folded in half, 12 W x 6 H x 2.5 thick at 1.5x, with the fold showing as a rounded U at one end.
- `StationPanel` notes with Ink print bars and an empty oval frame (no face, no number, no currency name).
- A `ShuttleOrange` paper band round the middle.
- Roughness 0.8. Pivot at the band's centre; it attaches to `PassHand`, like the pass.
- Never green: the only greens are reserved.

## 6. "Disembarked early": the look outside (stage 11 kit, nothing new to build)

- Everyone the lever or the interlock puts outside gets **the built kit exactly:**
  - the complimentary bubble and the deflating float ring;
  - the whip and the 1 Hz beacon, the HUD marker;
  - the slow spin and the wave;
  - the tug and its net.
- No Lever-only variant, no new mesh, no new FX. The cause tag changes the results line, never the look.
- **One fit fix, for every hatted floater (gameplay-coder, plus a socket from pipeline-artist; Should):** a hat on
  `HatSocket` pokes through the bubble. The fedora's brim (r 19) touches the glass, and the stowaway's snap-brim,
  pulled low over the shades, goes through it at the front.
  - **While the bubble is on, the hat re-attaches to a new socket `HatTop` on `SM_Float_Bubble`,** at the bubble's
    top centre (Z +20, +X forward, level). It goes back to `HatSocket` when the bubble comes off.
  - The hat then rides on top of the glass. The knot hides inside the crown, and the brim floats 8 cm or more clear
    of the glass.
  - Give the snap-brim a jaunty 8-degree roll there.
  - A hat on a bubble is a period-cartoon read, it says "passenger, not crew" from far off, and it keeps the
    stowaway's identity outside.
- **Check, nothing new:**
  - the coat skirt (waist r 21, Y scaled 0.8) sits inside the float ring's inner r 25;
  - the raised collar (r 14 at the top) sits inside the bubble's collar (r 20). The bubble is glass, so the collar
    shows through it;
  - render the stowaway in the kit (front, side) before the in-level check.
- A refuser may shake a fist instead of waving (MissionFlow 4a allows "annoyed"): a small 2 Hz shake, never a rude
  gesture. That needs bone posing, so it is a Could.

## 7. Sounds and lines (placeholders in `Tools/Audio/synth_sfx.py`; the Audio README table format)

| File | What it is | Goes in | Loop / one-shot | Unreal asset |
| --- | --- | --- | --- | --- |
| `SFX/SFX_ExpressAlarm.wav` (new) | **The cheery two-tone.** The PA chime's two notes turned into an alarm: E5 and C5 alternating every 0.125 s for 1.75 s, then a rising C5 to G5 "ta-daa" glide (0.25 s), so the fire lands on the beat. Volume 0.6 | At the panel's `UsePoint`, ATT_SFX_Medium; plays at the hold's start, **stopped on release** | one-shot (2.0 s) | `/Game/Audio/SFX/SFX_ExpressAlarm` |
| `SFX/SFX_InterlockAlarm.wav` (new) | **The urgent one ("INTERLOCK OPEN").** A buzzy square two-tone, F#5 and C5 (a tritone, sour), 6 tones a second, with a relay chatter: a 40 ms dropout every 0.5 s. Each second's first tone is accented +3 dB (the lamp blinks on it). Volume 0.8 | At `UsePoint`, **ATT_SFX_Large** (the whole cabin must hear it and grab a handle); replaces the cheery one while the inner door is open; stopped on release | one-shot (2.0 s) | `/Game/Audio/SFX/SFX_InterlockAlarm` |
| `SFX/SFX_GuardFlip.wav` (new) | A sprung metal cover snapping up: a tiny hinge squeak, then a bright clack. The same file at 0.85 pitch for the guard dropping. Volume 0.6 | At `GuardHinge`, ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_GuardFlip` |
| `SFX/SFX_ExpressFwoomp.wav` (new) | **The fwoomp, the product's signature.** A breathy rising "fw-" into a deep, round, rubbery "OOMP" and a soft "mp" close, like a giant pneumatic mail tube. **No clang and no rattle:** that is the blowout's broken door; this is a door working as designed. Volume 0.9 | At the rear door, ATT_SFX_Large, at the burst of every lever cycle (sealed and interlock). Inner door sealed: also 2D in the cabin, low-passed (800 Hz) at 0.5; that is the witnesses' cue | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_ExpressFwoomp` |
| `SFX/SFX_ExpressJingle.wav` (new) | **The Express Disembarkation jingle**, the airline's product sting on the vibraphone over a plucked bass: G4 C5 E5 G5 up (0.14 s each), a held C6 with tremolo, then a two-note button, G5 then C6 + E6. Bright and pleased with itself. Not the PA chime (two notes) and not the dock chime (ding-ding-DING). Volume 0.7 | 2D (the PA), 0.6 s after the fwoomp; it carries Gibby's line (below) | one-shot (2.4 s) | `/Game/Audio/SFX/SFX_ExpressJingle` |
| `SFX/SFX_WalkUpFare.wav` (new) | A 60s cash register "ka-CHING": a key clunk, a drawer rumble, a bright bell. Volume 0.7 | At the stowaway, ATT_SFX_Medium, at the buy | one-shot (0.9 s) | `/Game/Audio/SFX/SFX_WalkUpFare` |
| `SFX/SFX_PocketPat.wav` (new, Should) | Four soft cloth pats at 0.4, 1.0, 1.6 and 2.2 s, and a faint coin "tink" on the third. Volume 0.4 | At the stowaway, ATT_SFX_Small, at the start of Thinking | one-shot (2.6 s) | `/Game/Audio/SFX/SFX_PocketPat` |
| `SFX_HoldDoorBang`, `SFX_BlowoutRush`, `SFX_DraftWind` (built) | The door and the air: as the plan's burst. The rush is 2D; the cabin hears it low-passed at 0.3 when the inner door is sealed (the stage 11 rule) and at full when it is open. The draft loops after an interlock cycle | as built | as built | as built |
| `SFX_ReelRatchet`, `SFX_ClampClunk`, `SFX_AirlockBuzz` (built) | The lever's travel, its fire clunk, a refused pull | At `LeverPivot` / `UsePoint` | as built | as built |
| `SFX_PumpThrum`, `SFX_FullDing` (built, Should) | The tank refilling (loop at 0.2 for the 60 s); the ding when it reaches FULL | At `GaugeNeedle` | loop / one-shot | as built |

**Synth recipes** (the helpers already in `synth_sfx.py`):
- **`s_express_alarm`:** `vibe_note(0.14 s, f)` alternating 659.26 / 523.25 Hz every 0.125 s, plus a square an
  octave below at 0.25 through `lp(2400)`. For the last 0.25 s, `osc(sweep(523.25, 783.99))` (triangle) with
  `env_gate`. `sat(1.2)`.
- **`s_interlock_alarm`:** two detuned squares (as `s_airlock_buzz`) switching 739.99 / 523.25 Hz every 1/6 s,
  `lp(3000)`, `sat(1.6)`.
  - The chatter: multiply by a gate that drops to 0 for 40 ms at 0.45, 0.95, 1.45 and 1.95 s.
  - The accent: +3 dB on the tones starting at 0, 1.0 and 2.0 s.
- **`s_guard_flip`:** `_squeak(0.06 s, 900, 1300)` at 0.3, then at 0.06 s a `click(2200)` plus `modes([610, 1450,
  2900], [0.08, 0.05, 0.03], [0.5, 0.3, 0.15])`.
- **`s_express_fwoomp`:**
  - 0 to 0.15 s: `bp(noise)` sweeping 400 to 1,200 Hz under a rising `env_gate` (the "fw-");
  - at 0.12 s: `thump(140 -> 45 Hz, glide 0.08, decay 0.35)`;
  - over it: a sine 220 to 110 Hz through `lp(600)` with `env_gate(0.02, 0.12, 0.15)` (the round "oo");
  - at 0.34 s: a small `thump(90 -> 60)` at -6 dB (the "mp");
  - no `modes` ring and no rattle clicks. `dc_block`.
- **`s_express_jingle`:**
  - `vibe_note` at 392.00, 523.25, 659.26 and 783.99 Hz at 0, 0.14, 0.28 and 0.42 s;
  - 1046.50 Hz at 0.56 s, held to 1.5 s, with the built 6 Hz tremolo;
  - 783.99 Hz at 1.62 s;
  - 1046.50 + 1318.51 Hz together at 1.80 s, decaying to 2.4 s;
  - the bass: `lp(osc(tri), 600)` plucks at 130.81, 98.00 and 130.81 Hz on 0, 0.56 and 1.80 s.
- **`s_walk_up_fare`:**
  - `click(900)` plus `thump(200 -> 120)` at 0;
  - `lp(brown, 300)` for 0.15 s from 0.05 s (the drawer);
  - at 0.12 s, `modes([2093, 4186, 6279], [0.6, 0.35, 0.2], [1.0, 0.35, 0.12])` (the bell).
- **`s_pocket_pat`:** four `lp(burst, 900)` with `env_perc(0.002, 0.05)`; `ping(3100, 0.08, 0.15)` with the third.

**Lines** (Gibby's voice is still open question 14, so each is the PA chime or jingle plus a subtitle):

| When | Sound | Line | Tone check |
| --- | --- | --- | --- |
| A lever cycle fires (sealed or interlock), 0.6 s after the fwoomp | `SFX_ExpressJingle` | **Gibby: "Thank you for flying with us!"** (the spec's line) | Pass: the airline's cheer is the joke. Nobody is mocked |
| 4 s after an interlock burst | `SFX_PAChime` | "Folks, that breeze was a small interlock hiccup. Please hold on to anything bolted down." | Pass: the airline downplays its own fault |
| The hold cycles itself back in (30 s) | `SFX_PAChime` | "The hold is back at full air. Thank you for your patience." | Pass |
| A stowaway buys (Could) | `SFX_PAChime` | "Please welcome aboard our newest walk-up passenger!" | Pass |
| Refused pulls (spec, HUD) | `SFX_AirlockBuzz` | "Docked: please use the door like a normal airline." / "Not during launch." / "The air tank is still refilling." / "The hold is already open to space." | Pass |
| The stowaway (spec) | - | "I'll take my chances." / the book: "They already said no." | Pass |
| The prompt (suggested) | - | "Hold [Use]: Express Disembarkation"; with the inner door open, "Hold [Use]: Express Disembarkation (INTERLOCK OPEN)" | The prompt names the danger. It must never be the only place that does |

## 8. Results lines (the tone check the plan asks for)

The rule (MissionFlow 4a): **the results screen confirms everyone is OK, then gives the gag.** A line can be funny
about the airline, the bill or the passenger's dignity. It never hints at harm.

- **"Picked up by Gopher Recovery Tug #7. Invoiced for the tow."** **Pass.** It says they were collected, and the joke
  is the billing.
- **"Disembarked early. Very early."** **Pass only after a fate line, never alone.** On its own it reads like a dark
  euphemism ("early" for "dead"), which is exactly the joke the tone rules forbid. Use it as the second half of a row:
  - "Disembarked early. Very early. Collected by Gopher Recovery Tug #7, unharmed."
  - "Disembarked early. Very early. Reeled back in by the crew."
- **Suggestions (game-designer may take any):**
  - "Walk-up fare paid in cash. From under the hat." (a buyer);
  - "Declined our fare. Accepted our tug." (a refuser, jettisoned);
  - "Reeled back in. Rated the view five stars." (rescued);
  - "Left through the hold during an interlock hiccup. Collected, unharmed, unimpressed." (interlock);
  - "Now a Gopher Spacelines frequent flyer." (MissionFlow's own; a stowaway jettisoned more than once).
- **Words to keep off any person's line:** died, dead, lost (fine for cargo, never for a person), never seen again,
  last flight, RIP, spaced, flushed, the void, out of air, gasping, choking.
- **Pass in the same spirit:** the floaters wave and spin slowly, the alarms are bright, the fwoomp is rubbery, and the
  camera never cuts to the victim. **Fail, if anyone adds it:** a scream, a choke, limp bodies, sad "lost in space"
  music, or a close-up of a face in the bubble.

## 9. Budgets and checks

- **Tris:**

  | Asset | Tris |
  | --- | --- |
  | `SM_Cabin_ExpressPanel` | 1,400 |
  | `_Guard` | 300 |
  | `_Lever` | 400 |
  | `SM_Express_Interlock_Sealed` / `_Open` / `_Off` | 250 each |
  | `SM_Tool_TicketBook` | 500 |
  | `SM_Cabin_PurserHooks_BookHalo` | 40 |
  | `SM_Stowaway_CashWad` | 120 |

  About 3,500 in all. The needle is reused. Text is the panel's main cost, and it stays (the sign and the card are
  the joke).
- **Textures:** `T_Pax_Thinking_1`, `_2`, `_3` (128 px); the top ticket's face (the pass recipe, small).
- **Roughness:**
  - 0.8: paper, card, rubber, the cash;
  - 0.5: enamel (the panel, the sign, the guard);
  - 0.2: chrome.
- **Renders for review (pipeline-artist):**
  - the panel front with the guard shut; three-quarter with the guard open and the lever at 60 and at 90 degrees;
  - the INTERLOCK tile in all three states;
  - the gauge at E, half and FULL;
  - the book alone (front, side, solid black) and on the board with the punch home;
  - the halo with the book gone;
  - the cash wad;
  - the stowaway in the bubble and ring with its hat on `HatTop`;
  - every render also in `_Gray`.
- **In level (editor-operator):**
  - the panel from 1.2 m in front (eye 165) and from the docking operator's spot. The sign, the lamp word and the
    gauge needle must read;
  - from the cockpit door (7.7 m): the red guard and the cream sign read as shapes (the words need not);
  - the fired lever over a crew member at the CYCLE twin: head clearance;
  - the open guard against the repeater and the arc;
  - the INTERLOCK lens lit at the cabin's exposure: green not white, red clipping to coral passes (ArtStyle);
  - 2-player PIE: the client watches the host pull. The guard flip, the 2 s travel and the fire are visible from 3 m,
    and the urgent alarm is audible at the cockpit door with the inner door open;
  - the thinking bubble over the stowaway from 2 m.

## 10. Calls made here (art-director, 19 Dec 2026; ArtStyle open question 23)

1. **The lever panel goes above the CYCLE twin and the docking station** (Y +70 to +150, Z 206 to 270). The docking
   station took the reserved spot, and this is the only clear wall on that side. The lever column stacks on the
   CYCLE twin.
2. **The red guard sits on an Ink gate in a hazard-striped frame,** because red on Panel Slate fails the grey test.
   It carries a cream triangle with an Ink "!".
3. **The handle is a Hi-Vis D-handle,** so it never reads like the docking lever's T or the docking stick's ball.
4. **The gauge has one Go Green FULL band and no red band.** An empty tank is a wait, not a danger.
5. **INTERLOCK is one 1.5x annunciator tile:** a green circle SEALED and a red triangle OPEN, both steady. It blinks
   at 1 Hz, off to Ink, only while someone holds the lever with the door open.
6. **The lever travels during the hold and stays down while the hold is vented.**
7. **The cut corner is told honestly:** the taped card says LAMP WORKS. INTERLOCK ON ORDER. The safety marks never lie
   (the stage 11 rule).
8. **The offer beats are procedural:**
   - a 1-2-3 dot thought bubble, a rummage bob, the hat lift (the money was under the hat) and a turn-away on refusal;
   - arms folded is one shared Should pose, which also serves stage 8's sulk.
9. **A bought stowaway gets the punched pass and the verified tick,** like any checked passenger, and keeps the coat.
10. **The ticket book is teal-backed and cream-padded, with a Hi-Vis band and a pencil.** No price on the ticket.
11. **Outside, every hat rides on top of the bubble** (a `HatTop` socket); otherwise stage 11's kit is unchanged.
12. **The fwoomp is rubbery, with no clang:** a door working as designed, unlike the blowout's broken one. The jingle
    carries Gibby's line until his voice is decided.
13. **"Disembarked early. Very early." is only ever the second half of a safe-fate line.**

## Review 1: renders 47 (art-director, 19 Dec 2026)

**Verdict: pass, with two fixes (A, B) and one small optional fix (C).** Reviewed `Art/FirstPlayable/Renders/47_Stage9.png`
(18 tiles), `47_Stage9_Thinking.png` and both `_Gray` copies.

### What passes

- **Placement:** the panel sits over the docking station with the lever column on the CYCLE twin, as in sketch A, and
  clears the docking header, the AIRLOCK sign and the arc.
- **The lever:**
  - In grey, the cream "!" triangle on the red guard, against the Ink gate inside the stripe frame, is the panel's
    strongest contrast.
  - Open, the guard sits above the panel with its Ink inside showing.
  - The fired lever sticks straight out, and the Hi-Vis D-handle reads as its own shape.
  - The side view matches sketch C.
- **Gauge:** E is at the lower left and FULL at the lower right. The needle reads at FULL, at half and just after
  firing. There is one teal FULL band with its Ink dot and no red band.
- **INTERLOCK:**
  - SEALED renders mint, not white.
  - OPEN renders coral (255, 129, 137), which passes.
  - The off state is an Ink lens with the slate triangle and its "!".
  - In grey the three are told apart by the circle or triangle and by the word.
- **Card:** LAMP WORKS. / INTERLOCK ON ORDER. reads head-on.
- **Ticket book:** teal back, cream pad, scalloped stubs, chrome bar and ring, Hi-Vis band, pencil. Its silhouette
  differs from the punch, the pass and the wad.
  - **The pencil at 30 degrees from horizontal with its tip inboard is accepted.** It gives the same notch, and the
    sketch was only indicative.
- **Purser board:** the book hangs on hook B with its halo, and the halo with the book gone shows a clear "book goes
  here" outline, pencil notch included.
- **The stowaway:**
  - The hat lift (the bald head under the raised snap-brim) is the gag as briefed.
  - The thinking bubble sits at the want spot.
  - `T_Pax_Thinking_1..3` read at both sizes on cream and on space.
- **Outside:** the snap-brim rides on top of the bubble on `HatTop`, the shades and collar show through the glass, and
  the coat sits inside the float ring. Nothing clips.
- **Accepted as built:**
  - **Only 3 screws:** it reads as the airline saving on screws, and the panel is bolted on all the same.
  - **The gauge and lamp X positions are measured from the back plate's front face.** That is fine: nothing stands
    proud wrongly in the side views.

### Text over budget: keep it all, don't cut

The panel is 2,533 tris against a 1,400 budget, and the book is 905 against 500. **Drop no text line.** The sign, the
three steps, the ON ORDER card and the ticket's lines are the joke, as stage 8's stationery was. There is only one
panel in the ship and one book, so about 1,500 extra tris cost nothing that matters.
- **New budgets:** panel 2,600, book 950.
- **Optional, no need to redo:** if either is rebuilt for another reason, lower the curve resolution on lines at cap
  1.2 or under (REFILL 60 SEC, the steps line, the card, the ticket's body lines). A diamond-shaped O doesn't show at
  that size from the operator's spot.

### Fixes (pipeline-artist)

**A. The red guard renders too pale: it looks pink, not Hazard Red.**
- **What the renders show:**
  - The guard face samples (255, 146-165, 146-159) in tiles 1 and 5.
  - That is paler than the lit OPEN lamp beside it (255, 129, 137), yet the guard is unlit paint and should be the
    darker of the two.
  - In the same render the dado's orange stripe is close to its swatch (255, 135, 66) and Ink is (42, 48, 50), so
    the exposure is not the cause.
- **Likely cause:** the guard is on the `HazardRed_Glow` cell (16), on `MI_Palette_Lamp` or on `MI_Palette_Sign`.
- **Fix:** put the guard body on **`MI_Palette`, cell 7 `HazardRed`, roughness 0.5**. Keep the triangle `HullCream`
  and the "!" `Ink`, both on `MI_Palette`.
- **Target:** in the same lighting the face should come out near (235-255, 60-100, 70-105): clearly red, and darker
  than the lit OPEN lens. Re-render tiles 1 and 5.

**B. The sign's orange renders as yellow, so it reads as Hi-Vis.**
- **What the renders show:**
  - The three speed lines sample (255, 208-221, 112-130).
  - The NEW! burst and the G badge's ring come out the same pale yellow-orange.
  - The Hi-Vis stripes beside them are (255, 255, 124), so the swoosh reads as Hi-Vis Yellow. Yellow means "use
    this" (a reserved colour), and on a sign that is wrong.
- **Fix:** the speed lines, the burst and the badge ring go on **`MI_Palette`, cell 2 `ShuttleOrange`**.
  `MI_Palette_Sign` is for neutral Starlight lit faces only, and this sign is not lit. Keep the sign plate
  `HullCream` on `MI_Palette`.
- **Target:** they should match the dado stripe in the same render, about (255, 135, 66).
- **Grey check after the fix:** the swoosh goes from near-invisible to a mid-grey bar under the title. That is right:
  it stays below the title's Ink in contrast.

**C (optional, small). The cash wad reads as a brick with a zero on it.**
- In the silhouette tile it is a smaller copy of the pass, a sharp-cornered block.
- The tall, narrow oval reads as the figure 0. The brief says "no number".
- **Fix:**
  - round the folded end into a U (r 2.5 at the fold, both corners) so the outline says "folded notes";
  - make the portrait oval wider than tall (3.4 W x 2.6 H, 0.3 rule) so it can't be read as a digit.
- It is seen for 1.2 s in a hand, so this can wait for the next touch.

### Notes for the other agents

- **editor-operator:** in level, check the guard and the swoosh at the cabin's exposure after A and B. Run the brief's
  section 9 in-level list: the 1.2 m view, the cockpit door view, head clearance under the fired lever, and the
  2-player pull.
- **gameplay-coder:** nothing new. The motion table (3f) and the lines (section 7) stand.
