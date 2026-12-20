# Art brief: mixed runs 14d, oversize luggage

**From:** art-director, 19 Dec 2026. **Status:** brief; nothing built.
**For:** pipeline-artist (meshes, collision, tag, sounds). There are notes for physics-netcode (mass and centre of
mass) and gameplay-coder (the damaged swap, the dent sounds).
**Spec:** `Docs/MixedRuns_Plan.md`, "### 2. Oversized luggage (Should)" and the 14d rows under "Content needed". Bev
Kowalski (P-03) owns the item. It is rolled from three at MissionStart, and it is a crate in every rule.
**Style:** `Docs/ArtStyle.md`. **No new palette cells.** Kit conventions as `build_first_playable.py`: one slot
`MI_Palette`, swatch roughness, metres, `Asset.socket`, `bm_text`, UCX via `Asset.col()`.
**Golden assets:**
- `SM_Crate_Fragile` (bevels, the Hi-Vis 1.5x handles);
- `SM_Bag_CarryOn` and its luggage tag;
- `SM_Decal_FreightLabel` (14c).

## 0. The calls (Jake is away; any can be overruled)

1. **Each item is a different shape, value and colour** from crates and bags, so it reads across the hold at a glance:
   - the tuba is a black pear;
   - the clock is a tall walnut tower with a cream face;
   - the canoe is a long silver hull with a teal stripe.
2. **Personal items stay off the brand colours.** Orange and teal appear only on the airline's OVERSIZE tag (and one
   teal stripe on the canoe). Reserved colours appear only for their meaning: Hi-Vis on the grips.
3. **Damage is a sibling mesh, `_Damaged`, not a material.** The kit is one palette material, and damage is a spiky,
   flat-shaded shape (ArtStyle). It has the same pivot, sockets and collision as the intact mesh.
4. **The tag is a hang tag, one mesh for all three**, on each item's `Tag` socket. It is printed on both sides.
5. **The owner line is cap 1.8 on two lines** (14c's 1.0 cm cap blurred at 0.8 m).
6. **Sounds are comic and personal to each item.** No crash or breakage: the tuba sighs, the clock bongs, the canoe
   goes thunk.

## 1. The items

The tuba's 1.2 x 0.7 x 0.6 is read as length x height x width: the bell end stands 0.70 tall, so it sits on its belly
and rolls sideways.

All three: pivot at the bottom centre of the bounding box, +X along the length, +Z up. Hi-Vis grips at 1.5x real size,
roughness by swatch. Paths: `/Game/Art/FirstPlayable/Meshes/`.

### 1a. `SM_Oversize_Tuba` (+ `_Damaged`): 1.2 x 0.6 x 0.7 m (X x Y x Z)

| Part | Build | Swatch |
| --- | --- | --- |
| Case | A pear lying on its side: an elliptical section (0.70 tall x 0.60 wide) at the bell end, X -0.60 to -0.05, rounding off at the end. It tapers in a straight line to a 0.26 x 0.22 section at the mouthpiece end (X +0.60), with a rounded cap. 16 segments round, smooth bevels (a manufactured leatherette case) | `Ink` (0.8, matte leatherette) |
| Seam piping | A 2 cm band round the case's mid-height seam, end to end | `HullCream` |
| Latches | Three chunky clasps on the seam, 6 x 4 cm | `ChromeTrim` (0.2) |
| Handle | On top at the balance point (X -0.15): an arch 0.22 wide, 0.07 up, grip r 0.024 | `HiVisYellow` |
| Feet | **None.** It must roll | - |

- **Sockets:** `Grip` (the handle centre), `Tag` (the handle's left foot, +Z up).
- **Collision:** one convex UCX hull, the case's shape at 10 sides round with no flat faces, so it rolls lazily
  sideways and rocks end to end.
- **Mass:** 25 kg; centre of mass 0.15 m toward the bell (physics-netcode).
- **Tris:** 1,200; `_Damaged` 1,400.
- **`_Damaged`:**
  - a flat-shaded crumple 30 cm across in the belly (7 to 8 big facets, pushed in up to 4 cm);
  - the bell-end latch sprung open, the lid gapping 3 cm there;
  - a `ChromeTrim` bell rim peeking out of the gap.
- **Grey:** the black pear (27) against the cream walls and the slate dado is the strongest silhouette in the hold.

### 1b. `SM_Oversize_Clock` (+ `_Damaged`): 0.5 x 0.4 x 2.0 m

| Part | Build | Swatch |
| --- | --- | --- |
| Plinth | 0.44 W x 0.36 D x 0.22, a 2 cm chamfer round the top | `WalnutVeneer` (0.5, varnished) |
| Trunk | 0.36 W x 0.30 D, Z 0.22 to 1.45. A round-topped pendulum window 0.18 W x 0.60 H, centred at Z 0.85, with an `Ink` back and a `ChromeTrim` frame. Inside: a chrome rod and disc, r 0.08, hanging at Z 0.65 | `WalnutVeneer`; `Ink`; `ChromeTrim` |
| Hood | **0.50 W x 0.40 D**, Z 1.45 to 1.95, with a round-arch top. It is wider than the trunk, so the clock looks top-heavy | `WalnutVeneer` |
| Face | A disc r 0.17 at Z 1.68: 12 Ink tick bars (the 12, 3, 6 and 9 longer) and two Ink hands at 10:10. A chrome bezel 1.5 wide. **No numerals** (they cost tris and can't be read at a distance) | `HullCream`; `Ink`; `ChromeTrim` |
| Finial | A rounded knob r 0.04 on the arch top, Z 1.95 to 2.0 | `ChromeTrim` |
| Side grips | A strap loop on each side at Z 1.05: a webbing loop 0.16 long standing 0.05 off a 0.18 x 0.06 strap plate. They read as handles the airline bolted on | `HiVisYellow`, plate `PanelSlate` |

- **Sockets:** `Grip_L`, `Grip_R` (the loop centres, +Y out of each side), `Tag` (the right grip's top, +Z up).
- **Collision:** two UCX boxes, the plinth and trunk (0.44 x 0.36 x 1.45) and the hood (0.50 x 0.40 x 0.55). The
  narrow base topples.
- **Mass:** 70 kg; centre of mass at Z 1.25, above the middle, so it topples in the launch shove unless strapped
  (physics-netcode tunes it).
- **Tris:** 1,600; `_Damaged` 1,800.
- **`_Damaged`:**
  - an Ink zigzag crack across the face (6 straight segments);
  - the hands dropped to 6:30;
  - the pendulum door hanging open 30 degrees;
  - the disc swung to one side and stuck;
  - one flat-shaded crumple on a hood corner.
- **Grey:** the cream face (233) on the walnut tower (about 90) is the far read: "a clock" from the cabin door.

### 1c. `SM_Oversize_Canoe` (+ `_Damaged`): 3.0 x 0.8 x 0.4 m

| Part | Build | Swatch |
| --- | --- | --- |
| Hull | A 60s aluminium canoe: a rounded-V section 0.8 wide, 0.32 deep at the middle. The sheer rises to 0.40 at both pointed ends. 12 segments round the section, 14 along the length. A riveted keel line and two rib lines of Ink rivet dots each side (painted dots, not geometry) | `Regolith` (0.8, matte painted aluminium; not Chrome, which would glare over 3 m), rivets `Ink` |
| Stripe | A 6 cm band along both sides, 5 cm under the gunwale, tapering off into each end | `CabinTeal` |
| Gunwales, thwarts | Wooden rails along both edges, 4 x 3 cm; three thwarts across (at X -0.9, 0, +0.9) and two seats | `WalnutVeneer` (0.5) |
| End grips | A carry toggle at each tip: a T-bar 0.18 wide on a cord through the stem | `HiVisYellow` |

- **Sockets:** `Grip_Bow` (X +1.45), `Grip_Stern` (X -1.45), the toggle centres, +Z up; `Tag` (on the bow toggle).
- **Collision:** three convex UCX hulls (bow third, middle third, stern third), each matching the rounded V, so it
  rocks when set down and never lies perfectly flat.
- **Mass:** 35 kg, the centre of mass at the middle.
- **Tris:** 1,400; `_Damaged` 1,600.
- **`_Damaged`:**
  - a flat-shaded crumple 40 cm long in one side at mid-length, taking a bite out of the stripe;
  - the bow tip kinked 10 degrees sideways.
- **Grey:** the pale hull (about 190) with a dark stripe and two Hi-Vis ends: a long lozenge that no crate shares.

## 2. The OVERSIZE hang tag: `SM_Decal_OversizeTag`

**The look:** the airline's 60s check-in label, made oversize itself. A **32 W x 18 H x 0.3 cm** card hangs on a
6 cm cord loop from the item's `Tag` socket. The left end has rounded chamfered corners and a chrome eyelet, r 1.2. It is
printed the same on both faces. The cord and card hang straight down from the socket (no cord physics).

| Band (top to bottom) | Build | Swatch |
| --- | --- | --- |
| Header, 4.5 tall | The G badge (r 1.6: an orange ring, a cream disc and an Ink G) and **GOPHER SPACELINES** (sign font, cap 1.2, about 17.4 wide) | `CabinTeal`, letters `Starlight` |
| Middle, 7 tall | **OVERSIZE** (sign font, **cap 3.8**, about 25.3 wide, centred) | `ShuttleOrange` band, letters `Ink` |
| Body, 6.5 tall | **PROPERTY OF** / **MRS. KOWALSKI** (sign font, **cap 1.8**, two lines, about 17.4 and 19.5 wide, left-aligned 4 cm in from the eyelet end) | `Starlight` card, letters `Ink` |
| Border | A 0.4 printed rule all round | `Ink` |

- **Reading:**
  - OVERSIZE reads at 2 m (about 18 px of cap at 1080p, 90 degree FOV) and is the colour read beyond that: a
    teal-over-orange label.
  - The owner line reads at 0.8 m (about 22 px; 14c's 1.0 cap gave 12 px and blurred). At 2 m it is only a texture,
    which is fine.
  - Ink on orange (27 on 153) holds in grey. Starlight letters on teal (245 on 97) hold too.
- **Pivot and socket:** the cord loop's top is the pivot (+Z up). It attaches to `Tag` on each item at the identity
  transform. No collision.
- **Tris:** 1,500 (both faces; most of it text, which stays).
- **Owner name:** fixed to KOWALSKI, the only oversize owner. A second owner would need a second tag mesh, as
  14c does.

## 3. Dent sounds (placeholders in `Tools/Audio/synth_sfx.py`; `/Game/Audio/SFX/`)

Each item's crate type data asset sets its own `DamageSound` (`UCargoCrateType`), played at the item, ATT_SFX_Medium.

| File | What it is | Recipe | Length, volume |
| --- | --- | --- | --- |
| `SFX/SFX_OversizeTubaParp.wav` | A sad, deflating "parp" | A breathy noise attack (`bp` at 600 Hz, 40 ms), then a sawtooth at 98 Hz sagging to 78 Hz over 0.55 s, `lp(900)`, a 5 Hz wobble of ±3 Hz, `sat(1.3)`, the last 0.15 s fading out with a flutter | 0.7 s, 0.8 |
| `SFX/SFX_OversizeClockBong.wav` | One deep "BONG" and a tiny spring twang | A wooden knock (`click(600)` plus `thump(180 -> 120)`), then `modes([130.8, 361, 705, 1170], [2.2, 1.4, 0.8, 0.4], [1.0, 0.45, 0.25, 0.1])`, then a `_squeak`-style spring "boing" (300 to 420 Hz, 0.15 s) at 0.25 s at -12 dB | 2.0 s, 0.8 |
| `SFX/SFX_OversizeCanoeThunk.wav` | A hollow aluminium "thunk" with a short ring | `thump(160 -> 90, decay 0.25)`, `modes([210, 470, 890, 1400], [0.45, 0.3, 0.18, 0.1], [0.8, 0.4, 0.2, 0.1], bend=-0.01)`, a `bp(noise, 1200)` tick at 0 | 0.6 s, 0.8 |

## 4. Renders for review

- Each item intact and damaged: front, side and three-quarter views, plus a solid-black silhouette next to
  `SM_Crate_Standard` and `SM_Bag_CarryOn`;
- the tag head-on at 0.8 m and 2 m, and hanging on each item;
- all three on the hold floor from the inner door (about 10 m);
- every render also in `_Gray`.

## Review 1: renders 49_Stage14d_Items and 49_Stage14d_Tag (art-director, 19 Dec 2026)

**Verdict: pass with two fixes (A and B).** Both matter at gameplay distance; nothing else needs polish.

The checklist:

- **Palette:** pass. Ink tuba, walnut clock, Regolith canoe with a teal stripe. Hi-Vis yellow appears only on the
  handle, the strap loops and the toggles. The chrome reads bluish from the sky reflection, which is fine.
- **Grayscale:** pass. Tuba 27 against the floor, the cream clock face on the walnut tower, the pale hull with its dark
  stripe. On the tag, Ink on orange and Starlight on teal both hold.
- **Silhouettes:** pass. The three black silhouettes (a pear, a tower with a round head, a long lozenge) share nothing
  with the crate or the carry-on bag. In the hold shot from about 10 m, all three name themselves at a glance.
- **Low poly:** pass. Bevels on the cases, facets on the damage. The budgets are under, which is fine.
- **Tag:** pass head-on. OVERSIZE reads at 2 m and the owner line reads at 0.8 m.

The departures:

- **Accepted:**
  - the tuba `Tag` moved under the middle clasp;
  - the clock and canoe `Tag` sockets turned (but see fix B for the canoe);
  - the damaged canoe's bow toggle 5 cm off `Grip_Bow` (the hand still lands on it).
- **The tuba damage is too subtle (you were right).** From the front and the side, the `_Damaged` tuba looks the same as
  the intact one. A dented item must read as dented from across the hold. That becomes fix A.

**Fixes (pipeline-artist):**

- **A. Tuba `_Damaged` must read at 4 m.**
  - Make the belly crumple about 40 cm across, pushed in about 7 cm, with 6 to 8 big flat facets on the camera side
    and the far side, so it shows from any yaw.
  - Spring the lid at the bell end to a 6 cm gap, with the `ChromeTrim` bell rim showing in it.
  - Tilt the handle 15 degrees off true.
  - It stays under 1,400 tris.
- **B. The canoe tag hangs crooked.** In the close-up, the card is rolled about 60 degrees, so OVERSIZE runs
  diagonally. Roll the canoe `Tag` socket so the card hangs plumb, with the text horizontal when the canoe lies flat,
  and still clear of the hull. Do the same on `_Damaged`.

**Optional (only if cheap):** the canoe's side crumple barely shows from the side. Make it deeper, up to 6 cm, so that
it breaks the teal stripe clearly. The kinked bow already sells the damage from the ends.

**Re-shoot after the fixes:** tuba `_Damaged` side and three-quarter views, the canoe tag close-up, and both `_Gray`.

