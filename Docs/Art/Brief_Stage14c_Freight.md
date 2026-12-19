# Art brief: mixed runs 14c, the passenger with freight

**From:** art-director, 19 Dec 2026. **Status:** brief; nothing built.
**For:** pipeline-artist. There are attach notes for gameplay-coder and editor-operator.
**Spec:** `Docs/MixedRuns_Plan.md`, "### 1. The passenger with freight". Mr. Vandersnoot (P-02, seat 1B) owns the
Fragile crate C-03.
**Style:** `Docs/ArtStyle.md` ("Cargo labels", "Want bubbles and the call lamp"). **No new palette cells.**
**Golden assets:**
- `SM_Crate_Fragile` (`build_first_playable.py`, `crate()`): a 0.7 m HullCream cube with a Sunset Haze band and a
  wine-glass icon;
- the bag luggage tag (`PassengerBoarding_Brief.md`: a Starlight card with Ink text);
- `T_Want_Drink`, `T_Want_Calm`, `T_Want_Stretch` (`build_mood_icons.py`).

## 1. The freight label: `SM_Decal_FreightLabel`

**What C-03 already carries** (crate local, pivot at the bottom centre, metres):
- the Sunset Haze band, Z 0.392 to 0.532, wrapping 12 mm proud;
- the wine glass on both ±Y faces, centred at Z 0.231 (about 0.24 across);
- Hi-Vis handles on ±X at Z 0.25.

**The free area is the strip above the band on the ±Y faces (Z 0.532 to 0.66).** The label goes there, on both faces,
so it reads from either side of the hold. It never covers the band or the icon: the cargo type keeps its read from
across the hold.

**The look:** the airline's freight label, the big sibling of the bag tag. A formal printed label with a handwritten
plea added under it: the owner's voice, in caps, with the joke in the last word.

| Part | Build (cm, label frame: u across, v up, origin at the label centre) | Swatch |
| --- | --- | --- |
| Card | 42 W x 11 H x 0.2, corner r 0.8, 2 mm proud of the crate face, rolled 2 degrees (stuck on by hand) | `Starlight` (0.8) |
| Border | A printed rule 0.5 wide, 0.4 in from the edge. Starlight alone sits about 12 grey levels from the cream crate; the rule gives the card its edge | `Ink` |
| Top rule | A brand stripe 0.6 tall along the top inside the border | `ShuttleOrange` |
| Arrow | The 60s "this way up" mark at u -16.5: a chunky up-arrow (head 6 W x 3.5 H, shaft 2.4 W x 4.5 H) standing on a base bar 6 W x 0.8. 8.8 tall, v -4.4 to +4.4. It points to crate +Z | `Ink` |
| Line 1 | **PROPERTY OF MR. VANDERSNOOT.** (typewriter, cap 1.0), left-aligned at u -11.5, v +2.6 | `Ink` |
| Line 2 | **THIS SIDE UP.** (sign font, cap 2.2), left-aligned at u -11.5, v -0.6 | `Ink` |
| Line 3 | **PLEASE.** (hand-lettered, cap 1.8), right-aligned at u +19, v -3.6, tilted 5 degrees up to the right, underlined twice (Ink strokes 0.3) | `Ink` |

- **Placement:** one mesh holding both labels, with **its pivot = the crate's pivot**, so it attaches to C-03 at the
  identity transform.
  - The labels are centred at u 0, Z 0.595, on the +Y face at Y +0.352 and the -Y face at Y -0.352 (each 2 mm off
    the body), reading the right way up from outside.
  - The arrow points to crate +Z on both. Check the -Y copy is not mirrored: the same rotation as the icon's
    `(90, 0, 180)`.
- **Who attaches it:** gameplay-coder, at spawn, on the crate named by the roster's `FreightId` (C-03), as a
  StaticMeshComponent with no collision that does not affect navigation.
  - If Mr. Vandersnoot is left at the gate, the label stays: it is still his crate, just flying without him.
  - editor-operator only checks it in level.
- **Text as mesh** (`bm_text`, the kit's text). **Budget: 1,200 tris** for both labels, most of it the three lines.
  Keep all three lines: they are the joke.
- **Readability:**
  - **at arm's length** (0.8 m, strapping or carrying), line 1 reads;
  - **from 2 m** (the hold aisle, the reel minder at the bulkhead window), THIS SIDE UP and the arrow read;
  - **from across the hold**, the Sunset Haze band and the wine glass still say Fragile first.
- **Grey:** an Ink-ruled pale card above a mid band. The arrow is the darkest mark on the face after the wine glass.

## 2. The want icon: `T_Want_CheckCrate`

**How the wants are made:**
- **Script:** `Art/FirstPlayable/build_mood_icons.py`, Pillow, drawn at 1024 and saved at 256 RGBA (straight alpha).
- **Output:** `Art/FirstPlayable/Textures/Icons/`.
- **Import:** `import_to_unreal.py`, the list on line 380.
- **Bubble:** every want shares `bubble()` (the HullCream thought bubble with its bumps and trailing dots, Starlight
  rim, Ink outline), and `build_icon()` adds the Signal Blue `job_marker()` diamond to every `want_` icon.
- **Symbol:** each want adds only a symbol function. `PassengerCharacter` looks up one texture per want (`T_Want_*`).

**Add:**
- `sym_checkcrate(d)`;
- `want_checkcrate = want(sym_checkcrate)`;
- `('T_Want_CheckCrate', want_checkcrate)` in `ICONS`;
- `'T_Want_CheckCrate'` in the import list;
- the 08 preview sheet, rebuilt by the same script.

**The symbol** (1024 space, relative to the bubble body centre, with `A()` coordinates like Calm and Stretch):
- **The crate:** a square, centre line from (-105, -105) to (105, 105), Ink, `STROKE` (64) with round joins. That is
  the Fragile crate's front. Its corners then clear the bubble's outline by about 73, above the 64 bar.
- **Its band:** a Sunset Haze fill across the square's inside from y -20 to +20, drawn before the outline. This is
  Fragile's colour, so the bubble names the crate type in the cargo bands' own language, as Drink's orange fizz names
  the drink.
- **The arrow:** an Ink up-arrow inside the square at stroke 40 (Calm's tremble weight). The shaft goes from (0, 50)
  to (0, -35), and the chevron from (-38, 2) to (0, -36) to (38, 2). This leaves about 15 clear of the square's
  inner edge at the top and the bottom. It is the label's THIS SIDE UP mark, so the
  icon and the crate match.
- **No question mark and no text.**
- **Checks:**
  - The script's `clearance()` must report at least one stroke width (64), the bar Calm and Stretch meet. If it
    doesn't, shrink the square to ±95.
  - In the preview, the arrow must read at 64 px. At 32 px the square with its band must still read as "a crate".
- **Must not read as another want:** Drink is a tapered cup with bubbles, Stretch is a figure with raised arms, Calm
  is a heart. A square box is new.

**How it shows:** as every want (0.40 m, beside the mood face on the reader's right, facing the camera, the diamond
top right). gameplay-coder maps `EPassengerWant::CheckCrate` to `T_Want_CheckCrate`. Nothing new in the HUD.

**ArtStyle:** no change to the rules. The want-bubble row's list (Drink, Calm, Stretch) gains CheckCrate when I next
edit `ArtStyle.md`.

## 3. Renders for review (pipeline-artist)

- C-03 with the labels: +Y face head-on at 0.8 m and at 2 m, three-quarter view, and a solid-black silhouette (the
  label must not change the outline);
- the 08 icon sheet with `T_Want_CheckCrate` beside the other wants at 256, 64 and 32 px;
- every render also in `_Gray`.
