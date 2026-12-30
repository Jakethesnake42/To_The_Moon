# Art brief: reward loop R2, the Hangar and Gibby's Wish Book (look and sound)

**From:** art-director, 25 Dec 2026. **Status:** brief; nothing built. Branch `claude/reward-r2`. **R2 items only**;
later stages (paint booth, liveries, YOU tab, locker mirror, commendation fanfare) get their own sections here when
they are specced.
**For:**
- pipeline-artist: meshes, UI textures, FX, sounds;
- gameplay-coder: the panel, the hooks and the motion (section 7);
- editor-operator: placement.

physics-netcode has nothing (no physics props in R2).
**Spec:** `Docs/RewardLoop_Plan.md`: "R2 build spec" (section 12) and sections 2, 3 and 11. Rows: `Data/Catalogue.csv`
(`DECOR_LavaLamp`, `DECOR_Bobblehead`).
**Style:** `Docs/ArtStyle.md`. **No new palette cells.** Fonts and UI rules come from `Docs/UI_Plan.md`.
**Golden assets:**
- the Gate 3 deck (`SM_Field_GateDeck`) and the departure board, the lectern's neighbours;
- the dome's walnut and chrome info pylon, the same furniture family;
- the Hull-O-Vision set, the cockpit decor neighbour;
- the results screen and its stamps, for the panel.

## 0. The calls [Claude, 25 Dec 2026] (Jake is away; any can be overruled)

1. **The tone is a 1960s mail-order catalogue:** cream pages, halftone dots, starburst price flashes, exclamation marks,
   tiny-print asterisks. The promise is the glossy page. The reality is the fine print and "FITTED (MOSTLY)".
2. **Hi-Vis goes only on what you use:** the book's ribbon bookmark (Use the lectern), the lever's grip, and the ORDER and
   RETURN buttons on the panel. The tube, the shutter and the decor carry none.
3. **The pneumatic tube is the show-off piece.** A chrome tube rises from the lectern into the gate canopy, with one
   clear glass section, so the order capsule is seen zipping up. It is the visible proof that your order "went to head
   office".
4. **The bobblehead stays faceless until Gibby's design is final** (ArtStyle open question 2). The figure has a pilot
   cap and the orange and teal uniform, and gives a thumbs-up. The head is an orange ball with the round G badge as its
   face. It is a separate head mesh, so the real Gibby head swaps in later with no other change.
5. **The lava lamp is cockpit decor, never a warning light:**
   - orange blobs (`ShuttleOrange_Glow`, never red) in Cabin Teal liquid;
   - a low glow on `MI_Palette_Sign`;
   - placed on the cockpit's rear wall by the door, out of the pilot's forward view and never beside the instrument row.

   It ships with its own little walnut wall shelf, since the cockpit has no shelf.
6. **Stamps follow the built meanings:**
   - SOLD is an Ink stamp (done, not a signal).
   - CREDIT HOLD is a Hazard Red stamp with a triangle, the same family as TOTAL LOSS (money danger).
   - COMING SOON greys the whole page, with a Signal Blue diamond on the unlock progress (an objective).
7. **The GATE CLOSED shutter is a roll-up slatted shutter** (Hull Cream slats, an orange roller box). The yellow-and-black
   hazard post is right, because the shutter is moving machinery. One slat is a mismatched Panel Slate replacement:
   that is the gag.
8. **The requisition is a typed paper slip** in Courier Prime, with pencil signature lines in Kalam: "Requested by" and
   "Countersigned by". It is paper, so it uses the paper fonts (UI_Plan). It goes up the tube.

## 1. The Wish Book lectern and tube (Must; `Art/FirstPlayable/build_reward_r2.py`; `/Game/Art/FirstPlayable/Meshes`)

Pivot on the floor at the lectern's front centre, +X toward the reader, +Z up.

| Mesh | Build (cm) | Swatch | Tris |
| --- | --- | --- | --- |
| `SM_WishBook_Lectern` | A 60s boomerang-legged lectern: a slanted top at 105 high, 60 W x 45 D, tilted 15 deg toward the reader, on two splayed chrome legs and a walnut modesty panel. A header placard on a chrome stalk above the back edge, 70 x 18: **GIBBY'S WISH BOOK** (Righteous, cap 6, cream on orange) and `Order today, fitted today!*` (Nunito, cap 1.8). Under the top lip: `*Fitting times may vary. Mostly they don't.` (cap 1) | `WalnutVeneer`, `ChromeTrim`, `ShuttleOrange`, `HullCream` | 1,200 |
| `SM_WishBook_Book` | A fat open catalogue, 46 x 32 x 7, lying on the top. A `ShuttleOrange` cover edge shows round the page block; the cream pages carry blank printed blocks (the real page is the panel). There are three side tabs in Cabin Teal, Shuttle Orange and Panel Slate, and a **Hi-Vis ribbon bookmark**, 3 wide, hanging 12 cm over the front edge: the Use cue at 1.5x | `HullCream`, `ShuttleOrange`, tabs, `HiVisYellow` | 600 |
| `SM_WishBook_Tube` | A chrome tube r 6 rising from the lectern's back right corner about 380 cm into the gate canopy (its underside is at 4.75 m), with two 60s elbows (**as built, accepted**). A **clear section** 40 long at about head height uses slot 1, `M_Windshield_Glass`. A flared mouth at the lectern with a slate hinged flap. Three Panel Slate clamp bands. 18 sockets, `CapsulePath_0` (the mouth, 110 high) to `CapsulePath_17` (inside the canopy), mark the path, with +X along the travel (**as built, accepted**) | `ChromeTrim`, glass, `PanelSlate` | 900 |
| `SM_WishBook_Capsule` | A chrome capsule r 5 x 18, domed ends, with an orange band and a cream slip rolled inside, seen through a slot | `ChromeTrim`, `ShuttleOrange`, `HullCream` | 160 |

- **Readability:** the orange placard reads across the deck at 15 m. The bookmark reads at arm's length.
- **Grey test:** the walnut lectern against the Station Panel deck. If it falls within 30 grey of the deck, the chrome
  legs and the orange placard carry it.
- **Placement** (editor-operator): by the departure board, clear of the queue, BAG DROP and the pallets, with the tube
  running into the canopy fascia, not through a post.

## 2. The OPEN THE GATE lever and the GATE CLOSED shutter (Must)

| Mesh | Build (cm) | Swatch | Tris |
| --- | --- | --- | --- |
| `SM_GateLever_Post` | A square post 14 x 14 x 120 in the hazard stripe (45 deg, Hi-Vis and Ink), topped by a cream box 30 x 20 x 24 with a quadrant slot. A placard: **OPEN THE GATE** (Righteous, cap 4, Ink on cream) and `Host only. Hold to pull.` (Nunito, cap 1.6). A round lamp r 3 on the box face: `PanelSlate` off, a `GoGreen_Lamp` circle on `MI_Palette_Lamp` when the gate is open (done). Socket `Pivot` | Hazard stripe, `HullCream`, Ink | 700 |
| `SM_GateLever_Handle` | A railway-style lever: a chrome shaft 55 long with a **Hi-Vis grip** 14 long, r 2.5 (1.5x), and a chrome thumb latch. It swings 70 deg forward about `Pivot` over the 1 s hold | `ChromeTrim`, `HiVisYellow` | 300 |
| `SM_GateShutter` + `SM_GateShutter_Slat` + `SM_GateShutter_SlatPatch` | **As built, accepted:** a frame (an orange roller box 310 x 30 x 30 with the G badge, chrome end caps, two Panel Slate guide channels) for a 300 W x 250 H opening, plus **20 separate slats**, 300 long x 12.5 tall with a soft rounded profile, at sockets `Slat_00` (floor) to `Slat_19`. Slat 7 is `SM_GateShutter_SlatPatch`: a **Panel Slate replacement** with two tape strips. editor-operator fits the entrance width by scaling **Y** on the frame and every slat alike | `HullCream`, `ShuttleOrange`, `PanelSlate` | 900 in all |
| `SM_GateShutter_Sign` | A separate placard on the shutter's centre, 120 x 40: **GATE CLOSED** (Righteous, cap 10, Ink) and `Boarding soon. Thank you for your patience!` (Nunito, cap 2.4) | `HullCream`, Ink | 558 (**over budget, accepted**) |

- **Motion** (gameplay-coder): the shutter rolls up into the box over **1.5 s** when the gate opens: every slat moves up
  by the same offset, and a slat is hidden once its centre passes Z 250 (inside the box). The sign is attached to slat 10
  (socket `Sign`) and rises with it. It comes back down at the next Hangar.
- **Reads from:** the lever's grip at arm's length and the whole post from across the deck (the stripe). The sign
  reads from the hold's rear door, about 12 m away.

## 3. Cabin decor (Must; looked up by `ACompanyDecorSocket`)

### 3a. `SM_Decor_LavaLamp` (the lamp and its shelf, one mesh) and `SM_Decor_LavaBlob`

| Part | Build (cm; pivot = the shelf's back centre, against the wall; +X out, +Z up) | Swatch |
| --- | --- | --- |
| Shelf | A walnut wall shelf, 22 W x 14 D x 2, on two chrome brackets, with a chrome front lip 1 tall | `WalnutVeneer`, `ChromeTrim` |
| Base | A chrome cone foot, r 6 to 3, 10 tall, 12 segments | `ChromeTrim` |
| Globe | The classic tapered bottle, r 4 to 5.5 to 3.5, 22 tall, 12 segments. The liquid is opaque | `CabinTeal` |
| Cap | A chrome cone, r 3.5 to 1.5, 6 tall | `ChromeTrim` |
| Blobs | Three separate `SM_Decor_LavaBlob` lumps (r 1.5 to 2.5, faceted, 40 tris each), drawn just proud of the globe's surface on the front half. 1.2 cm proud is fine: low poly | `ShuttleOrange_Glow` on `MI_Palette_Sign` |

- **Total size:** 38 cm tall including the shelf. **Tris:** 700 plus 3 x 40.
- **Socket** `Blob_0..2` for the blob starting heights.
- **Motion (Should, local):** each blob rises and sinks between Z 14 and Z 34 on its own sine, 6-9 s a cycle, and squashes
  10 % at each end.
- **Why opaque liquid:** translucency is reserved for the glass exception; a teal body with lit blobs reads at a glance.

### 3b. `SM_Decor_Bobblehead_Body` and `SM_Decor_Bobblehead_Head`

| Part | Build (cm; pivot = the base's bottom centre; +X toward the pilot) | Swatch |
| --- | --- | --- |
| Base | A walnut puck, r 4 x 1.5, with a cream plate on the front: **GIBBY** (Righteous, cap 0.8, Ink) | `WalnutVeneer`, `HullCream` |
| Body | A chunky figure 8 tall, 3 heads high to the shoulder. Orange jumpsuit, teal collar and cuffs, a right thumb up, a small chrome spring at the neck (r 0.6, 1.5 tall). Socket `Head` at the spring's top | `ShuttleOrange`, `CabinTeal`, `ChromeTrim` |
| Head | A separate mesh at `Head`: an orange ball r 3.2 (big-head proportions), a **round G badge** as the face (orange ring, cream disc, Ink G, r 2.4), a Cabin Teal pilot cap with a chrome badge and a short Ink peak. No eyes, teeth or ears until Gibby is final | `ShuttleOrange`, `HullCream`, Ink, `CabinTeal` |

- **Total size:** 14 cm tall. **Tris:** body 500, head 300.
- **Motion (Should, local):** the head wobbles on a damped spring driven by the felt ship motion (taxi bumps, launch
  shake, docking): plus or minus 20 deg, settling in 1.5 s. At rest it nods once every 8 s.
- **Placement:** the left end of the pilot's glare shield, below the windshield's lower edge and left of the yoke's
  axis. It must not cover the course ball, the threat bar, the CREW OUT bar or the Hull-O-Vision. Seen at about
  60-70 cm, it is the closest decor to the pilot's eye, so the G badge face must read at that distance.

## 4. The Fit-Out Crew (puff and clatter Must; sign Should)

- **`NS_FitOutPuff`** (Must): when a decor item appears (local, from the `OwnedIds` change), a burst of 8 `SM_FX_Puff_Light`
  and 2 `SM_FX_Puff` (slate), scale 0.2 to 0.5, 60 cm/s outward, life 0.8 s, cap 10. Lit, not emissive. It is
  Earth-side, so the puffs rise 20 cm. It plays only on a live change, never for a late joiner's first read.
- **`SM_FitOut_Sign`** (Should): a little clipboard 12 x 16 on a string loop, hung at the decor's socket `Sign` (add it
  to both decor meshes). The paper is cream: **FITTED BY** (Nunito Black, cap 1.2) / **GIBBY'S FIT-OUT CREW** (Righteous,
  cap 1.4) / `(mostly)` (Kalam pencil, cap 1, tilted). It has a walnut board and a chrome clip. 330 tris (**over budget, accepted**). On first touch
  it drops (a cosmetic fall to the floor, gone after 3 s, local) with a paper flap sound.

## 5. The Wish Book panel UI (Must; gameplay-coder builds `WBP_WishBook` in `/Game/UI/WishBook/`; textures from `Art/UI/WishBook/build_wishbook_ui.py`)

It opens as a full-screen mouse UI, like the results screen, with the world dimmed to 60 % behind it. It shows one
two-page spread: the item on the left, the order form on the right.

| Piece | Look | Texture |
| --- | --- | --- |
| **Page** | A cream paper spread, 1600 x 1000, with a soft gutter shadow in the middle. Halftone Ink dot fades in the page corners at 8 % (the printed look). Page number and `GIBBY'S WISH BOOK · FALL CATALOGUE` in the footer | `T_WB_Spread` |
| **Tabs** | On the right edge: **SHIP**, **LIVERY & CABIN**, **YOU**, Righteous on Cabin Teal, Shuttle Orange and Panel Slate tabs. In R2 only LIVERY & CABIN opens. The other two are drawn faded with a small COMING SOON | `T_WB_Tab` (9-slice) |
| **Item page** | An ad illustration 600 x 600 on a Starlight starburst. The name as a Righteous headline (Ink, with a tiny orange underline swoosh). The pitch in Nunito italic, with one exclamation mark. "What it does" in plain Nunito. The fine print in Nunito cap 60 % with an asterisk | `T_WB_Item_LavaLamp`, `T_WB_Item_Bobblehead` |
| **Price flash** | A 12-point starburst in Shuttle Orange, 160 px, with the price in Righteous cream, turned 8 deg. "FREE!" for 0 | `T_WB_PriceFlash` |
| **ORDER / RETURN** | Hi-Vis key-cap buttons (the UI kit). RETURN is drawn as a coupon with a dashed Ink cut line and the line `Gibby's 100% Satisfaction Guarantee*` / `*Until the gate opens.` | `T_WB_Coupon` |
| **SOLD** | A round Ink rubber stamp, 220 px, turned -12 deg, **SOLD** in Righteous with `THANK YOU!` round the ring. The illustration stays in colour | `T_WB_Stamp_Sold` |
| **COMING SOON** | The whole item page goes grey (StationPanel and Regolith, no hue), with a slanted banner **COMING SOON TO YOUR DEPOT** (Righteous, Ink on cream) and the progress line in full colour: a Signal Blue diamond, then `Complete your first run: 0/1` | `T_WB_Banner_Soon` |
| **CREDIT HOLD** | A Hazard Red rectangular stamp across the whole spread, turned -10 deg, 900 x 220: a triangle and **CREDIT HOLD**, with `The team side is closed until the bank is back above 0.` under it in cap 30 %. ORDER buttons are greyed under it; RETURN stays live. It slams in when the book opens on hold, with the honk | `T_WB_Stamp_CreditHold` |
| **Requisition slip** (pending order) | The right-hand page shows a typed form in Courier Prime: `REQUISITION No. 0042 · ITEM: Lava lamp · AMOUNT: 400`. Below it are pencil lines in Kalam: `Requested by: Zib` (written in) and `Countersigned by: ________`, plus a countdown `0:17` in Nunito. CANCEL is a small Ink text button for the requester or host. Countersigned: the name is pencilled in and the slip slides up off the page (0.3 s, toward the tube) | `T_WB_Slip` |
| **Bank** | Top left of the spread, a teal tag: `COMPANY ACCOUNT  1,240` in Nunito ExtraBold. Red text and a triangle when below 0 | (drawn) |

- **Stamp grunge:** reuse `T_UI_StampGrunge` from the V5 brief for all three stamps.
- **Ad illustrations:** flat 60s spot illustrations from palette swatches only, 3-5 flat shapes per object with one
  Ink outline weight, and a starburst behind. A happy alien hand points at the item in the lava lamp ad. The bobblehead
  ad shows it on a dash with motion lines.
- **Grey test:** every stamp separates from the page by at least 60 grey (the Ink and the red against cream both pass).
  The COMING SOON page must look clearly "off" next to a live page.

## 6. Sounds (procedural in `Tools/Audio/synth_sfx.py`; rows in `Art/Audio/README.md`; `/Game/Audio/SFX/`)

| File | Cue | Recipe | Length | Priority |
| --- | --- | --- | --- | --- |
| `SFX_TubeThunk` | ORDER sent, countersign done, a return (3D Small at the lectern) | A pneumatic whoosh, `bp(noise)` sweeping 400 Hz to 3 kHz over 0.35 s with a rising pitch, then a hollow "thunk" from the canopy: `thump(110 Hz)` and a metallic ring at 900 Hz decaying 0.2 s | 0.7 s | Must |
| `SFX_TillKaChing` | Purchase paid (2D for everyone, like the stamp) | A cash register: two mechanical key clacks, a bell ping at E6 with a 1.5 s tail, and a drawer slide-clunk | 1.4 s | Must |
| `SFX_RejectedHonk` | Order refused (CREDIT HOLD, not enough money), and the CREDIT HOLD stamp slam (2D for the requester) | A bulb-horn honk, two notes falling (A3 to F3), a nasal square wave through a 1.5 kHz band-pass with a quick pitch bend down | 0.6 s | Must |
| `SFX_FitOutClatter` | Decor appears (3D Small at the decor) | A toolbox clatter: 6 random metallic clinks over 0.5 s, a wrench drop (`thump` plus a ring at 2.2 kHz), and a pop from the puff | 0.9 s | Must (the spec's clatter) |
| `SFX_GateLeverClunk` | The lever's hold completes (3D Medium) | A heavy railway lever: a ratchet over the 1 s hold (click at 8 Hz, played by code while held), then a big latch clunk | 0.4 s (+ ratchet loop 0.5 s) | Should |
| `SFX_ShutterRattle` | Shutter rolls up (3D Medium at the shutter) | A roll-up rattle: slat clicks at 25 Hz slowing to 10 Hz over 1.5 s, and a spring whir | 1.6 s | Should |
| `SFX_BookPageFlip` | Tab change or page turn (owner 2D) | A paper flip: a noise burst through a band-pass 1.5 to 5 kHz, 120 ms | 0.15 s | Should |
| Lapse | Order lapsed | Reuse `SFX_RejectedHonk` at -6 dB | | |
| Fit-Out sign falls | | Reuse the paper flap from `SFX_BookPageFlip` | | |

**Mix:** nothing in the Hangar is louder than the PA. The till and honk are UI sounds, 2D, -3 dB. No sound replays for a
late joiner (the fit-out puff and clatter come from a live change only).

## 7. What the code must expose (gameplay-coder)

- **Meshes looked up by name**, with an engine-shape fallback if missing: everything in sections 1-4.
- **Lectern:** the capsule rides the `CapsulePath_0..17` sockets in 0.6 s on ORDER, countersign and return (local, every
  machine, from the replicated pending-order serial); the tube thunk plays at the end.
- **Lever:** the handle's angle follows the hold progress (owner predicted, others from the replicated hold if one
  exists, else a snap); the lamp follows `bInHangar`.
- **Shutter:** up and down from `bInHangar`, 1.5 s. A late joiner gets the end state with no animation.
- **Decor:** the visibility, the puff and the clatter come from `OwnedIds` changes seen live. The blob and wobble motion
  is local (Should).
- **Panel:** the state (live, SOLD, RETURN, COMING SOON, CREDIT HOLD, pending) is read from `FCompanyNetState` and the
  record, as the spec says. The art never decides a state.
- **Cook:** add `/Game/UI/WishBook/` to `DirectoriesToAlwaysCook` if it isn't covered.

## 8. Build order and scope

| # | What | Owner | Priority |
| --- | --- | --- | --- |
| 1 | Lectern, book, tube, capsule; lever post and handle; shutter and sign | pipeline-artist | Must |
| 2 | Lava lamp with shelf and blobs; bobblehead body and head | pipeline-artist | Must |
| 3 | Panel textures (spread, tabs, two ad illustrations, price flash, coupon, three stamps, slip) | pipeline-artist | Must |
| 4 | `SFX_TubeThunk`, `SFX_TillKaChing`, `SFX_RejectedHonk`, `SFX_FitOutClatter`; `NS_FitOutPuff` | pipeline-artist | Must |
| 5 | `WBP_WishBook`, the capsule, lever, shutter and decor hooks | gameplay-coder | Must; blob and wobble motion Should |
| 6 | Fit-Out sign, lever ratchet and clunk, shutter rattle, page flip | pipeline-artist, gameplay-coder | Should |
| 7 | Placement: lectern, lever, shutter (fitted to the entrance), the two decor sockets in `Lvl_CargoRun` and `Lvl_PassengerRun` | editor-operator | Must |

**Tri budget, the whole R2 set:** about 7,700 with the accepted sign overages (was 7,200). The Hangar adds about 5,000 on
the deck (the deck kit itself is 3,000) and about 2,000 in the cockpit.

**Out of scope:** the paint booth, ladder truck and spray arm, the locker mirror, the framed company record (Could in R2:
not briefed), the YOU tab art, the commendation fanfare, and Gibby's real face.

## 9. Shots for review (editor-operator; 2P PIE)

1. The Gate 3 deck from the hold's rear door: the lectern with its tube, the lever, and the shutter down. Also in grey.
2. The lectern at arm's length (bookmark, placard, fine print), and the capsule mid-tube in the glass section.
3. The lever mid-pull and pulled, with the green lamp lit; the shutter half up.
4. The pilot's view with the bobblehead on the dash. The instruments, the CREW OUT bar and the Hull-O-Vision must be
   clear. The lava lamp from the cockpit door and from the copilot seat.
5. The panel in every state: live, pending slip, SOLD with RETURN, COMING SOON, and CREDIT HOLD. Each also in grey.
6. The fit-out puff mid-burst on both machines; the Fit-Out sign hanging (if built).

## Review 1: renders 59 and 60 (art-director, 25 Dec 2026)

Renders: `Art/FirstPlayable/Renders/60_RewardR2.png`, `59_WishBook_UI.png` (+ `_Gray`); import report
`Art/FirstPlayable/import_report_RewardR2.txt`. Accepted departures (frame plus 20 slats, the 3.8 m tube, 18 path
sockets, the two signs over budget) are folded into sections 1, 2, 4, 7 and 8 above.

**Verdict: pass with fixes.** The tone is right: the price flash, the coupon, the typed slip and the SOLD stamp read as a
1960s catalogue. The pointing alien hand is a nice touch. In 3D, the lever, the glass tube section with the capsule
showing, the lava lamp and the shutter all read well. The grey test passes for the hazard post, the lamp's blobs and the
stamps. Six things must change before merge.

### Must fix before merge

| # | What | Exact change | Who |
| --- | --- | --- | --- |
| W1 | **The company name is wrong.** The SOLD stamp ring and the requisition header say "GIBBY SPACELINES" | The airline is **Gopher Spacelines**; Gibby is the mascot. Ring text: `THANK YOU! · GOPHER SPACELINES`. Header: `GOPHER SPACELINES · REQUISITION`. Search every R2 texture and mesh text for "GIBBY SPACELINES" | pipeline-artist |
| W2 | **The bobblehead's face reads as a face.** The G badge disc is clipped into the lumpy head, and the G's bar plus the teal swoosh read as an eye and a moustache (render 60, last panel). That breaks the faceless rule (call 4) and looks broken up close, at the pilot's 60-70 cm | Head ball at **16 x 12 segments** with smooth shading (people are round). The badge is a flat, complete disc r 2.4 sitting **2 mm proud** of the ball, facing the pilot. Ring, cream disc and Ink G only: **drop the teal swoosh** on the bobblehead. Also fix the base plate: **GIBBY** reads garbled. Rebuild it as one line of Ink text on the cream plate, 2 mm proud | pipeline-artist |
| W3 | **The placard text shows through the board from behind** (render 60, panel 3: broken mirrored letters on the back of GIBBY'S WISH BOOK) | Front text only on the front face, 2 mm proud of a closed board. The back is plain `ShuttleOrange` with a small cream G badge. Check the lever placard and the shutter sign for the same fault | pipeline-artist |
| W4 | **On CREDIT HOLD the bank number vanishes.** Red `-2,140` on the teal tag: hue only, the same grey as the teal (59 Gray, bottom left) | In debt the tag turns `HullCream` with a 2 px `HazardRed` border, and the triangle and number are Hazard Red. Red on cream separates by about 120 grey | pipeline-artist (texture), gameplay-coder (the state swap) |
| W5 | **COMING SOON page: the FREE! flash stays orange, and the bobblehead page has wrong copy and an overflowing title.** The orange flash says "available". The title "Dashboard Gibby bobblehead" runs off the page. The fine print is the lava lamp's ("Bulb not included. Blobs may stick.") | Grey the price flash with the rest of the page (StationPanel fill, Ink text). Headlines shrink to fit the page width (minimum 70 %), then wrap to two lines. Fine print is per item from the catalogue data. Bobblehead: `*Nodding not guaranteed in zero g. Head may be replaced by the real Gibby without notice.` | gameplay-coder (layout and data), pipeline-artist (the grey flash state) |
| W6 | **The CREDIT HOLD stamp's triangle is eaten by the grunge,** and the subline loses letters ("un'il"). The triangle is the shape paired with the red (never colour alone) | Grunge voids at most 15 % on the triangle and the subline (a mask that spares them), 30 % elsewhere. Same rule for the TOTAL LOSS stamp (V5). Also remove the `RETURN still open` label from the CREDIT HOLD spread if it is in the panel and not a render caption | pipeline-artist |

### Nice to have

| # | What | Change | Who |
| --- | --- | --- | --- |
| N1 | The requisition slip covers the tab column in the pending state | Move the slip 80 px left, or narrow it to 300 px, so all three tabs show | gameplay-coder |
| N2 | The replacement slat barely reads: in the shot it is a thin dark line, and the tape is not visible | Tape strips 8 wide (were 5) and proud 4 mm, so the gag reads from the hold door. Check in the in-game shot first; the render's grazing light may be the cause | pipeline-artist |
| N3 | The lava lamp's lowest blob sticks out past the globe's silhouette and looks stuck on | Keep every blob inside the globe's outline seen from the front and the sides: 0.8 cm proud at most, and pull `Blob_0` in where the globe narrows | pipeline-artist |
| N4 | The lava lamp is 48 cm overall (the brief said about 38) | Fine if it clears the cockpit's rear wall space; editor-operator checks it doesn't touch the door frame. Otherwise scale it to 0.8 | editor-operator |
| N5 | The order form page is mostly empty in the live state | Add a small `What happens next` box: `1. Order. 2. A crewmate countersigns. 3. Gibby's Fit-Out Crew does the rest.*` with `*Mostly.` | gameplay-coder |
| N6 | The wide deck shot doesn't show the lectern's orange placard (edge-on, about 12 m) | In the level, turn the lectern so the placard faces the hold's rear door (the crew's way out) | editor-operator |

**Re-shoot after the fixes:**
- the bobblehead at 60 cm;
- the placard from behind;
- the CREDIT HOLD spread, and the COMING SOON bobblehead page;
- the SOLD stamp, and the slip with its tabs;
- all of these in grey too.

Then the in-game shots from section 9.


## Review 2: R2 in game (art-director, 25 Dec 2026)

Shots: `Saved/Shots/RewardR2/` (2P PIE), grey copies in `gray/`. Against section 9 and `59_WishBook_UI.png`. Already
with gameplay-coder, so not repeated here: the text overlaps in the book, the CREDIT HOLD stamp covering text, and the
HUD readout overlap.

**Verdict: pass with two fixes.**

Review 1's fixes hold in game:
- the SOLD ring reads GOPHER SPACELINES, as does the slip;
- the CREDIT HOLD tag is cream with a red border and triangle;
- the stamp's triangle is whole;
- the FREE! flash greys on a locked page.

The 3D set also reads in game:
- the lever's lamp lights a true green, not cyan;
- the lava lamp's blobs glow orange on the cockpit wall without reading as a warning light;
- the fit-out puff shows on both machines;
- the lectern, bookmark and placard read at arm's length, and the shutter's GATE CLOSED reads from the hold door.

### Must fix before merge

| # | What | Exact change | Who |
| --- | --- | --- | --- |
| G1 | **The departure board is blank in the Hangar** (`s1_deck_from_door_clean_server`, `s4_board_server`: an empty black face). It is the deck's biggest object and the spec's Hangar signal | Show `GATE 3  CLOSED  /  BOARDING SOON` on the board while `bInHangar`, and check that it fills normally once Boarding starts | gameplay-coder (board text); editor-operator if the placed board isn't bound |
| G2 | **A locked page keeps its illustration in colour** (`s5_book_live_client1`: the bobblehead's orange head under COMING SOON). Only the price flash went grey, so the page still looks "available" | Grey the whole item illustration on a locked page (desaturate the image widget, as the flash), per section 5. The progress line keeps its Signal Blue diamond. The same rule covers the R3 pages (R3-1 N5) | gameplay-coder |

### Nice to have

- **Fonts:** the engine font reads cleanly, so it doesn't block R2. The Wish Book is the most font-led screen in the
  game, though, and its headlines and stamps lose the catalogue feel without Righteous. Ask for UI stage U1's font
  import before the R3 SHIP tab ships, and swap the book first (pipeline-artist import, gameplay-coder style).
- **Bobblehead:** it sits on top of the glare shield, so its head pokes into the windshield's lower edge
  (`s4_pilot_view_server`). It covers no instrument. Move it about 12 cm left, toward the pillar root, so it clears the
  forward view of the taxi line (editor-operator).
- **The deck reads as dusk:** in every deck shot the backdrop behind the railings is a flat dark navy, while the
  pilot's view shows the sunny field. This is not R2 art. editor-operator checks what that surface is (the terminal
  facade in a dark swatch, or an unlit backdrop). Gibby Field is a sunny day (ArtStyle).
- **Passengers in the Hangar:** the four passengers already queue at the gate with their mood faces
  (`s1_deck_from_door_clean_server`). The spec says they arrive at Boarding. This is a gameplay check, flagged for the
  coordinator, not art.

---

# Part R3: the first three ship upgrades (art-director, 25 Dec 2026)

**Status:** brief; nothing built. **Spec:** `Docs/RewardLoop_Plan.md`, "R3 build spec" (section 12). Rows:
`Data/Catalogue.csv` (`UPG_QuickRatchet`, `UPG_LongHose`, `UPG_PaddedSeats`). Reviews of R2 in game go in the R2 part
above (after Review 1), not here.
**Fits what is built:**
- the hold's Hi-Vis D-rings: a torus r 6 on a slate block, on the chrome tie-down rail, baked into `SM_Hold_Segment`, one
  `ATieDownPoint` per ring;
- `SM_Fuel_ShipPort`: a 60 x 60 slate plate, chrome boss r 22, Go Green ring lamp r 17, Ink mouth r 9, Hi-Vis and Ink
  chevrons at r 26;
- `SM_Cabin_Seat`: Cabin Teal plastic with Starlight pinstripes and a cream antimacassar, the belt lamp on top of the
  back, the call-lamp stalk and the label plate on the rear;
- R2's Wish Book panel kit.

Meshes come from `Art/FirstPlayable/build_reward_r3.py` into `/Game/Art/FirstPlayable/Meshes`, and the panel art from
`Art/UI/WishBook/build_wishbook_ui.py`.

## R3.0 The calls [Claude, 25 Dec 2026] (Jake is away; any can be overruled)

1. **Every upgrade adds a chrome-and-orange part with the round G badge.** Chrome says "new kit" and orange says "Gopher
   Spacelines fitted this". A crew learns to spot the pattern: if it's chrome with an orange tag, you bought it. Hi-Vis
   stays only where a hand goes.
2. **The spec's "red LONG-REACH band" becomes Shuttle Orange.** Red is reserved for danger.
3. **The padded seats need a mesh, not only a material swap.** `SM_Cabin_Seat` is already Cabin Teal, so a teal swap
   shows nothing. The **Must** is a flat cushion overlay, `SM_Cabin_Seat_Padded`, about the cost of a swap: plump teal
   pads (satin teal, as built and accepted), orange piping, and a chrome trim on the back's rear edge. The tufted
   version, `SM_Cabin_Seat_Tufted`, replaces it. **Updated after Review R3-1: Tufted ships** (718 tris, under budget);
   `_Padded` stays only as the code's fallback if `_Tufted` is missing.
4. **The read comes from where the crew stand:**
   - the ratchets from standing in the hold aisle, 1-3 m away, looking down;
   - the port collar from the pump, 2-4 m away;
   - the seats **from behind**, because the crew walk the aisle from the rear door toward the nose and see seat backs.
5. **No upgrade part covers a signal or a prompt target:** the Hi-Vis D-ring, the strap band's start, the ring lamp,
   the chevrons, the port mouth, the belt lamp, the belt tongues and buckle, the call lamp, the seat label, or the
   passenger's SitPoint.
6. **"Clamp held" is two green winks, a confirmation, not an alarm.** The ring lamp (steady green while seated) goes
   dark for 0.12 s twice and comes back steady, with a clack. Only red blinks as an alarm (the EVA rule). See the note on
   the surge blink in R3.6.
7. **The Wish Book's tabs become SHIP, CABIN and YOU.** LIVERY & CABIN is renamed CABIN, and liveries come back in R5.
   YOU stays faded with COMING SOON until R4.

## R3.1 Quick-Ratchet heads: `SM_TieDown_QuickRatchet` (Must)

Shown by every `ATieDownPoint` from `IsOwned(UPG_QuickRatchet)`. The pivot is the D-ring position on the floor (the
point's origin, the same as `SM_Zone_TieDown_Popped`), with +X along the rail.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Body | A chrome ratchet block, 10 L x 6 W x 5 H, rounded r 1, on the rail at **X +11 to +23** (beside the ring, never over it; **as built after Review R3-1, accepted:** the block at +11 to +21 under the top plate, the gear housing at +19 to +23). Two side cheeks with a 12-tooth gear wheel r 2.4 showing between them | `ChromeTrim` |
| Lever | A short lever, 9 long, r 0.9, lying back along the rail toward the ring, with a Hi-Vis grip 4 long, 1.5x. It is part of the same use point as the ring, so the Hi-Vis says "strap here" twice, side by side | `ChromeTrim`, `HiVisYellow` |
| Tag | A small orange tab 4 x 2.4 on the body's +Y face: the round G badge r 0.9 and **Q-R** (Righteous, cap 0.9, cream). gameplay-coder yaws the mesh 180 deg on rails where this face would point at the wall (the ratchet then sits at X -11 to -23, still beside the ring). **Review R3-1 adds an orange top plate** (fix R1) | `ShuttleOrange`, `HullCream` |

- **Height:** at most 7 cm, so it stays below the ring's top (14.5 cm). The ring and its slate block are untouched; the
  strap band still leaves from the ring.
- **Tris:** 180 each, about 24 in the two levels' holds, so about 4,300 in all. **Collision:** none (crates slide over
  the rail as today).
- **With `SM_Zone_TieDown_Popped`:** the ratchet at that point hides while popped and shows again with
  `SM_Zone_TieDown_Bolted`, which leaves room on the rail at X +11 to +23. pipeline-artist checks that the bolted
  splice's bolt at X +16 doesn't poke through. If it does, the ratchet sits 2 mm higher at that one point (a socket
  offset), not moved along the rail.
- **Read test:** from standing in the aisle at 2 m, the row of chrome blocks with orange tags reads as "new", and every
  Hi-Vis ring is still fully seen from the approach side. Also in grey: the chrome block against the slate floor.

## R3.2 Long-Reach collar: `SM_Fuel_LongReachCollar` (Must)

Shown by `AFuelPortSocket` from `IsOwned(UPG_LongHose)`. The pivot and axes are as `SM_Fuel_ShipPort` (the hull
surface, +X out).

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Collar | A chrome flange ring round the mouth: inner r **9.6** (just clear of the Ink mouth r 9), outer r **13.5**, standing **3 cm** proud of the boss (to X 12). 20 segments, smooth bevels. The ring lamp's tube (r 17, inner edge r 15) stays fully visible outside it | `ChromeTrim` |
| Band | **As built, accepted:** a Shuttle Orange band, 2.0 wide (r 11.1 to 13.1, Review R3-1 N1; was 1.4), on the flange's **front face**, because the ring lamp's tube hides the outer face. **LONG-REACH** twice round it in cream (Righteous, cap 0.9, at 12 and 6 o'clock), with the round G badge r 1 at 3 and 9 o'clock | `ShuttleOrange`, `HullCream` |
| Spring clamp | Two chrome spring clips at 3 and 9 o'clock: a coil r 0.8 x 3 and a jaw 2.5 long reaching over the mouth's edge by **5 mm, no more**. **As built, accepted:** each coil lies round the flange's inner edge and overlaps the band's inner edge by about 2 mm. The visible "clamp". The jaws must not enter the seat cone (25 cm, 35 deg) | `ChromeTrim` |
| Tag | **As built, accepted:** a tiny orange plate on the boss at 6 o'clock, **below the collar and the ring lamp**, 6 x 2: `CERTIFIED · PLEASE RETURN THE HOSE` (Nunito, cap 0.5). It is a close-up gag | `ShuttleOrange`, `HullCream` |

- **The seat is unchanged:** the nozzle still seats at `DepotSeatPoint`, the mouth's centre, and the collar adds no new
  collision. physics-netcode confirms that the 3 cm flange doesn't touch the seated nozzle's mesh. If it does, the flange
  drops to 2 cm; the seat point never moves.
- **Tris:** **832, accepted** (was 420; the ship has only one). **Collision:** none.
- **Read test:** from the pump, 3 m away, the orange ring round the mouth reads on the slate plate, inside the green
  ring lamp and the Hi-Vis chevrons. In grey, the orange band (mid grey) separates from the slate plate (dark) and the
  chrome (light).

## R3.3 Padded seats: `SM_Cabin_Seat_Padded` (Must) and `SM_Cabin_Seat_Tufted` (Should)

These are overlays at `SM_Cabin_Seat`'s pivot (floor centre, passenger faces +X), added by each `APassengerSeat` from
`IsOwned(UPG_PaddedSeats)` like the belt siblings. Crew seats and jump seats don't change. They show on cargo runs too.

**Must: `SM_Cabin_Seat_Padded` (flat pads)**

| Part | Build (cm, on the seat's own frames) | Swatch |
| --- | --- | --- |
| Pan pad | 44 W x 44 D x **2**, its top domed 0.8, with rounded edges, on the pan (top at z 51.3). 2 cm narrower each side than the pan, so the belt tongues still hang over the pan edges in the open | `CabinTeal`, **matte 0.8 cell** (see below) |
| Back pad | On the back's front face (`BACK` frame): 46 W x 52 H x 2.5, from 8 above the pan up to **6 below the back's top**, so the cream antimacassar stays and the belt lamp is clear. Piping round its edge | `CabinTeal` matte, piping `ShuttleOrange` 0.8 thick |
| Rear trim | A chrome trim strip, 1.2 wide, round the back's rear outline (sides and top), on the rear face. It stops 4 cm short of the label plate and the G badge, and leaves the call-lamp stalk's root clear | `ChromeTrim` |
| Rear piping | A Shuttle Orange piping line 0.8 wide, 2 cm inside the chrome trim, on the rear face. **This is the "we bought that" read from behind**: an orange outline on every seat back | `ShuttleOrange` |
| Shoulder rolls | Two short bolsters r 3 x 16 on the back's top, either side of the belt lamp, with 6 cm of clear gap each side of the lamp dome | `CabinTeal` matte |

- **Satin teal, accepted:** the pads are Cabin Teal satin (cell 3, 0.5), not matte. The piping and chrome carry the
  read. No new palette cell.
- **Pad sizes, accepted:** the pads are smaller than the table above, sized as built to clear the cream antimacassar,
  the belt lamp and the call lamp. The clearances in the table still hold; the sizes are the build's.
- **SitPoint unchanged:** the seated passenger sinks 2 cm into the pan pad. It is hidden under the body; nothing moves.
  The buckled belt's lap strap sits over the pad (BELT_Z 62 against the pad top at 53).
- **Tris:** 360 per seat. **Collision:** none.

**Ships (was Should; Review R3-1): `SM_Cabin_Seat_Tufted`** (code picks `_Tufted` if found, else `_Padded`)

- **Pan and back pads:** diamond tufted. The faces are split into a 4 x 3 (pan) and 4 x 4 (back) diamond grid, and each
  button point is pushed in 0.8 cm, which gives flat facets between buttons (low poly reads well here). Each button is a
  chrome stud r 0.7.
- **Everything else:** the rear trim, piping and rolls stay as `_Padded`.
- **Tris:** 900 per seat budget; **718 as built**. The back's buttons are Starlight dots on a denser grid than 4 x 4: accepted.
- This is the ref 14 tufted look, and the base that `DECOR_Plaid` (R5) re-skins.

**Read test:** from the rear door end of the aisle, at 6-8 m, the row of seat backs shows orange outlines and chrome
edges where there were plain teal backs. From the aisle at 1 m, the seat label and the call lamp read exactly as
before. Shoot one seat with and without the overlay, belt open and belt buckled.

## R3.4 Fit-Out Crew moments (reuses R2's `NS_FitOutPuff` and `SFX_FitOutClatter`)

- **Ratchets:** a ripple of puffs down the hold, one `NS_FitOutPuff` per tie-down, staggered 0.08 s along the rails, at
  half scale. One clatter plays at the middle of the hold. Total cap: 24 puffs.
- **Collar:** one puff and one clatter at the port.
- **Seats:** a ripple seat by seat, 0.1 s apart, with one clatter.
- All are live fits only (the spec's no-replay rule), on every machine. The HUD "Fitted: ..." line is the spec's.
- No Fit-Out clipboard sign on R3 parts: the ratchets are too small and too many, and the seats would get 12 signs.

## R3.5 Wish Book: the SHIP tab and the three pages (gameplay-coder layout; pipeline-artist art; economy-designer enters the copy in `Data/Catalogue.csv`)

**Tabs:** **SHIP** (Shuttle Orange, first), **CABIN** (Cabin Teal: the lamp and the bobblehead), **YOU** (Panel Slate,
faded, COMING SOON until R4). Same `T_WB_Tab` 9-slice.

| Page | Ad illustration (600 x 600 on the Starlight starburst, palette flat shapes, one Ink outline weight) | Pitch | What it does | Fine print |
| --- | --- | --- | --- | --- |
| **Quick-Ratchet Tie-Downs**, 1,200 | `T_WB_Item_QuickRatchet`: a cardboard crate strapped down with a Hi-Vis band. A big chrome ratchet with an orange Q-R tag, cranked by a green alien hand. A stopwatch inset with its hand at half. "ZIP!" in Righteous with speed lines | Strap it and scram! Twice the ratchet, half the wait! | Strapping a crate takes 0.75 s instead of 1.5 s, and unstrapping 0.5 s instead of 1 s. | *Crates may still slide, topple and roll. Ratchet not rated for passengers. |
| **Long-Reach Fuel Hose**, 1,500 | `T_WB_Item_LongHose`: a small pump on the left and the ship's fuel port on the right, the hose swooping across the whole page. A tape measure unrolled under it: **18 m!** A circle inset of the chrome collar with its orange band and the two spring clips | Reach for the stars! Or at least the fuel port. | The depot hands you its 18 m hose instead of the 12 m one. The coupling's spring clamp holds every other surge that nobody is bracing. | *Long-Reach Certified. Please return the hose. The clamp holds every other surge, not the other ones. |
| **Deluxe Padded Seats**, 2,000 | `T_WB_Item_PaddedSeats`: one plump tufted teal seat in three-quarter view, with orange piping and chrome trim. A 60s traveller in a hat sinking in, eyes shut, with "Ahhh" in a cloud. Plus three little cushion springs | Sink into the future! Deluxe comfort for every paying passenger. | Seated passengers lose 20 % less mood from bumps, waits and leaks. Being thrown out of the seat still costs the full amount. | *Cushions do not prevent ejection. Gibby is not liable for naps. |

- The illustrations show the **tufted** seat (the promise). If only `_Padded` ships, that is the joke working as
  intended.
- **Locked pages** (Long-Reach at 0/2 runs, Padded Seats at 0/1 passenger runs) use the R2 COMING SOON treatment,
  including Review 1's W5: the price flash goes grey too.
- **Copy owner:** economy-designer puts the three Pitch / WhatItDoes / FinePrint rows above into the CSV and drops
  "lighter" (the spec's rule). The numbers in "What it does" must match the tuning; if a number changes, the copy
  changes with it.

## R3.6 Sounds (procedural in `Tools/Audio/synth_sfx.py`; rows in `Art/Audio/README.md`; `/Game/Audio/SFX/`)

| File | Cue | Recipe | Length | Priority |
| --- | --- | --- | --- | --- |
| `SFX_QuickRatchetStrap` | A strap completes with the upgrade (3D Small at the point) | "Zip-zip-clack": two fast ratchet runs, each 8 clicks of `click(3.5 kHz)` at 60 per s, 70 ms apart, then a latch `thump(220 Hz)` and a click | 0.45 s | Must |
| `SFX_QuickRatchetRelease` | An unstrap with the upgrade | A pawl release "tchk", then a strap slither (`bp(noise, 1.8 kHz)` falling over 0.2 s) | 0.35 s | Should (else reuse the strap sound) |
| `SFX_ClampHeld` | The clamp holds a surge (3D Small at the port), with the two green winks | A spring-loaded "clack-CLACK": two metal hits 90 ms apart (`thump(400 Hz)` plus a ring at 2.6 kHz, 0.15 s decay), the second louder, and a short relieved hiss tail | 0.5 s | Must |
| `SFX_CushionSit` | A passenger sits in a padded seat (3D Small) | A soft upholstery "pfff": `lp(noise, 900 Hz)` with a 0.25 s swell and fade, and a faint spring creak (a sine 300 to 340 Hz, 80 ms) | 0.35 s | Could |

**Surge blink, an existing inconsistency (not R3 art, for the coordinator):** as built, the port's ring lamp and the
pump's pressure lamp blink **amber** on a surge warning (`Docs/Mechanics.md`, stage 5). ArtStyle allows no amber lamps
and only red blinks as an alarm. When gameplay-coder touches `AFuelPumpStation`'s lamp for the clamp, the surge
warning should become a **Hazard Red** 2 Hz blink on `MI_Palette_Lamp`. The clamp's green winks then read as clearly
different: red blinking means "brace it", two green winks mean "held".

## R3.7 What the code must expose (gameplay-coder; physics-netcode for the collar check)

- **Meshes looked up by name**, with no fallback needed (missing means not shown):
  - `SM_TieDown_QuickRatchet` on `ATieDownPoint`;
  - `SM_Fuel_LongReachCollar` on `AFuelPortSocket`;
  - `SM_Cabin_Seat_Tufted`, else `SM_Cabin_Seat_Padded`, on `APassengerSeat`.

  Each is shown from `IsOwned(...)` on every machine, read live, as `ACompanyDecorSocket` does.
- **The ratchet hides while that point's tie-down is popped** (the repair state the point already knows).
- **The ring lamp's two winks** come from the new replicated `ClampHolds` counter's change seen live, not on the first
  read. `SFX_ClampHeld` plays at the same moment.
- **Fit-Out ripples** (R3.4): one event per upgrade id. Each actor plays its puff with a delay from its index.
- **Prompt text:** "Quick-Ratchet: strap" as the spec says; nothing else changes.

## R3.8 Build order, budget, shots

| # | What | Owner | Priority |
| --- | --- | --- | --- |
| 1 | `SM_TieDown_QuickRatchet`, `SM_Fuel_LongReachCollar`, `SM_Cabin_Seat_Padded` | pipeline-artist | Must |
| 2 | The three ad illustrations; the CABIN tab rename | pipeline-artist (art), gameplay-coder (tabs) | Must |
| 3 | `SFX_QuickRatchetStrap`, `SFX_ClampHeld` | pipeline-artist | Must |
| 4 | Showing parts from ownership, the winks, the ripples, the popped-point hide | gameplay-coder | Must |
| 5 | The collar against the seated depot nozzle | physics-netcode | Must (a check) |
| 6 | `SM_Cabin_Seat_Tufted`, `SFX_QuickRatchetRelease` | pipeline-artist | Should |
| 7 | `SFX_CushionSit` | pipeline-artist | Could |

**Triangle budget:**
- about 4,300 in the hold (24 ratchets);
- 832 on the port (accepted);
- about 8,600 in the cabin with `_Tufted`, which ships (12 seats at 718).

The cabin already draws 12 seats at about 1,400 tris each, so `_Tufted` adds about 45 %: acceptable at 12 seats, and
the first thing to drop if the cabin's frame time complains.

**Shots for review** (editor-operator; 2P PIE, upgrades given with `CompanyGive`; each with and without, also in grey):
1. The hold aisle at standing height, 2 m from a rail: the ratchets beside the Hi-Vis rings, a crate strapped, and one
   popped then bolted point.
2. The fuel port from the pump at 3 m and at 1 m, with the depot nozzle seated, and a frame mid-wink.
3. The cabin from the rear door end: the seat backs. One seat at 1 m from the aisle with belt open and belt buckled, a
   passenger seated, and the call lamp lit.
4. The Wish Book SHIP tab: each page live, and Long-Reach and Padded Seats locked.
5. The fit-out ripple mid-way down the hold and the cabin, on the client.

## Review R3-1: renders 61 and 62 (art-director, 25 Dec 2026)

Renders: `Art/FirstPlayable/Renders/61_RewardR3.png` and `62_WishBook_R3.png` (+ `_Gray`). The accepted departures
are folded into R3.0 to R3.8 above:
- the collar at 832 tris, with its band on the front face and the CERTIFIED plate below the ring lamp;
- smaller pads, in satin teal;
- the ratchet's 180 deg yaw where its tag faces the wall.

**Verdict: pass with fixes.**
- The collar is the best of the three. At the port it reads at once: the orange LONG-REACH ring inside the green lamp,
  the clamps clear of the seated nozzle.
- From behind, the seat backs read as new: orange outline, chrome edge, the label and call lamp untouched.
- The three ads are right on tone: the ZIP!, the 18 m tape, the "Ahhh".

The ratchet does not yet read from where the crew stand, and one ad breaks a character rule.

### Tufted or Padded: ship `SM_Cabin_Seat_Tufted` [Claude, 25 Dec 2026]

- **It reads from the front.** In row 4, panel 3 (base, Padded, Tufted side by side), the flat Padded seat looks like
  the base seat with its pinstripes taken away, a darker teal and nothing more. The tufted pan's diamond facets and the
  back's button dots say "deluxe" from the aisle and from the front.
- **The cost is under budget:** 718 tris against 900, about 8,600 for the cabin.
- **The ad shows a tufted seat,** so the page now tells the truth about the purchase. The catalogue's lies belong in the
  fine print, not in what you get.
- `_Padded` stays in the repo as the code's fallback; nothing else uses it. `DECOR_Plaid` (R5) re-skins `_Tufted`.

### Must fix before merge

| # | What | Exact change | Who |
| --- | --- | --- | --- |
| R1 | **The ratchet doesn't read from standing.** Row 1, panels 1 and 2, with and without at about 2 m: the difference is a speck of chrome. The tag is on a side face, and from eye height the crew see the top | Add a **Shuttle Orange top plate** on the block's top face, 8 x 4, 2 mm proud, with a cream G badge r 1.2. Keep the side tag. That makes a row of orange dots along the rail, beside the yellow rings. Stay under 7 cm high and 220 tris. With the top plate, the 180 deg yaw only matters for the side tag | pipeline-artist |
| R2 | **The passenger in the Padded Seats ad is a green alien.** Passengers are humans only (ArtStyle "Crew characters") | Face and hands in `SunsetHaze` (the passenger placeholder tone), with the hat and the smile kept. The green alien hand in the Quick-Ratchet ad is crew, so it stays | pipeline-artist |
| R3 | **The catalogue rows are not filled in yet:** Pitch, WhatItDoes and FinePrint are empty and `InShop` is 0 in `Data/Catalogue.csv` | Enter the R3.5 copy, set `InShop` 1 for the three, and drop "lighter" from `UPG_LongHose`'s Removes text | economy-designer |
| R4 | **No render shows the seat belt with Tufted** (R3.8, shot 3) | Shoot one tufted seat with the belt open and buckled, with a passenger seated, on both machines. Pass: the Hi-Vis tongues hang clear of the pan pad, the Go Green buckle sits on top of the pad (not buried), and the passenger sinks no more than 2 cm. If the buckle is buried, raise only `SM_Cabin_Seat_BeltBuckled`'s strap in the `_Tufted` case by the pad's height | editor-operator (shot); pipeline-artist (if it fails) |

### Nice to have

| # | What | Change | Who |
| --- | --- | --- | --- |
| N1 | The collar's orange band is thin from the pump at 3 m (row 2, panels 2 and 3) | Widen the band to 2.0 (r 11.0 to 13.0); the clamps and the words stay inside it | pipeline-artist |
| N2 | The port's ring lamp renders cyan-white, which is the known `GoGreen_Glow` clip. The clamp's green winks need it to read green | `SM_Fuel_ShipPort`'s ring: `GoGreen_Lamp` on `MI_Palette_Lamp` (the ArtStyle lamp rule). This is pre-existing, so check it in the in-game shot first. If it reads cyan-white there, it becomes a must | pipeline-artist |
| N3 | The tape measure in the Long-Reach ad is Hi-Vis, used as decoration (UI_Plan rule 9: reserved colours keep their meaning on paper) | Recolour the tape `HullCream` with Ink ticks and a Shuttle Orange case | pipeline-artist |
| N4 | The seat-back piping is near the teal in grey and reads by hue and the chrome edge | Piping 1.2 wide (was 0.8) | pipeline-artist |
| N5 | In the sheet's locked thumbnails only the price flash is grey | Confirm the panel greys the whole illustration on a locked page (R2's COMING SOON rule and W5). It is a panel job, not a texture | gameplay-coder |

**Re-shoot after the fixes:**
- the hold aisle at 2 m, with and without the ratchets (R1);
- the Padded Seats ad (R2);
- the tufted belt shot (R4);
- the in-game shots from R3.8.

## Review R3-2: R3 in game (art-director, 25 Dec 2026)

Shots: `Saved/Shots/RewardR3/` (2P PIE), against R3.8:
- `i1_lamp_sheet`, `i2_collar_sheet`;
- `i2_ratchet_sheet_v2`, `i2_ratchet_2m_v2_zoom`, plus `i2_ratchet_sides_zoom`;
- `i2_cabin_seats`, `i2_seat2A_side_zoom`;
- `i4_ship_p1_server`, `i4_ship_p23`, `i4_fitted_both`;
- `i6_hangar_dist`, `i6_boarding_pages`.

Already being fixed, so not repeated here:
- the departure board's text (cream on its dark cards, in place of Ink);
- the clipped order name (`Quick-Ratchet Tie-D...`);
- the look-down prompt when setting a crate.

**Verdict: pass with one fix, the port's ring lamp.** R3-1's fixes hold in game:
- **R1:** the orange top plate and its G badge sit on every ratchet and read at 1 m (`i2_ratchet_sides_zoom`).
- **R2:** the Padded Seats ad passenger is a human in `SunsetHaze`, hat and smile kept.
- **R3:** the three pages are live, with the copy in.
- **R4:** buckled, the Ink strap and the Go Green buckle sit on top of the tufted pad, not buried
  (`i2_seat2A_side_zoom`, right).
- **N1:** the collar's orange band reads inside the ring from the pump at 3 m.
- **N3:** the tape in the Long-Reach ad is cream with Ink ticks.
- **N4:** the orange piping reads on the seat backs.

The Wish Book SHIP tab is right on tone: ZIP!, the 18 m tape, the "Ahhh", the `*Mostly.` fine print, the orange SHIP
tab and the teal CABIN tab. After a countersign, the toast `Fitted (mostly).` lands the joke.

### The port's ring lamp: a target editor-operator can sample

**Measured** (client window, 1 m, depot light, the ring's brightest pixels):
- **seated:** about (209-222, 243-253, 224-240). R is about 100 too high, so it reads mint, close to white;
- **surge warning, on:** about (255, 186-214, 190-207). G and B are about 80 too high, so it reads pink.

**Why:** the ring doesn't use `MI_Palette_Lamp`. `AFuelPortSocket` swaps in `/Game/Refuel/MI_RefuelLamp_Off`,
`_Green` and `_Red`. Their parent, `M_RefuelLamp`, sends Color x `Glow` (8) straight to emissive with no
`EyeAdaptationInverse`, so the deck's exposure clips them. `_Green`'s Color (linear 0.06, 0.75, 0.28) is also not a
palette swatch.

**The knob:**
- `_Green`'s Color becomes `GoGreen_Lamp`, `#1DB07A` (linear about 0.012, 0.434, 0.195), the lit Go Green rule in
  ArtStyle;
- `_Red` keeps Hazard Red;
- then lower each instance's `Glow` until its state lands in the table below.

Setting a value on an instance that already exists is fine. It is not a new dimmer instance: `M_RefuelLamp` has no
exposure compensation, so each colour needs its own value. A starting guess, to be measured, not trusted: `Glow` 2,
in steps of 0.5.

**How to sample:**
- the client's window at native size;
- standing 1 m from the port at the depot, the i5 framing;
- the mean of a 3 x 3 block at the ring's brightest point, on the side away from the nozzle, with no HUD over it;
- on both machines.

| State | Material | Pass at 1 m in depot light | Hue / saturation (HSV) |
| --- | --- | --- | --- |
| **Seated, steady** (and each lit clamp wink) | `MI_RefuelLamp_Green` | **G 185 to 235**, the highest channel; **R 110 or under**; **B at least 25 under G** and above R; no channel at 255 | Hue 145 to 170 deg (GoGreen_Lamp is 158); saturation 0.55 or more |
| **Surge warning, on** (2 Hz) | `MI_RefuelLamp_Red` | **R 220 to 255**; **G and B 120 or under**, within 40 of each other; R leads both by 100 or more (the ArtStyle Hazard Red lamp rule, as the damage lamps' (255, 118, 107)) | Hue 345 to 10 deg, so it can't be read as the Shuttle Orange band beside it (about 22 deg); saturation 0.55 or more |
| **Surge off phase, wink dark, no nozzle** | `MI_RefuelLamp_Off` | Highest channel 60 or under | – |

**Grey check:** lit green at 150 grey or over, lit red at 110 or over, off at 60 or under. The lamp must flip value as
well as hue.

The same instances drive the pump's pressure lamp, so check it with the same numbers.

### The ratchet heads in the dark hold

**Verdict: visible enough to play; weak as "I bought this" from 2 m. Not a must.**
- **At 1 m** (`i2_ratchet_sides_zoom`) the orange plate, the G badge and the chrome block read at once.
- **At 2 m** (`i2_ratchet_sheet_v2`, top row) each plate is a red-orange speck about 5 x 3 px in the 649 px client
  window. In the zoom you can tell with from without, but not at a glance. The hold light turns the orange toward red.
- **For play it is enough:**
  - the Hi-Vis D-ring is still the use target, and it reads well at 2 m;
  - the prompt says `Quick-Ratchet: strap (hold)`;
  - the strap-itself moment shows the upgrade working.
- **Nothing on the ratchet should glow:** emissive is for signals.

### Must fix before merge

| # | What | Exact change | Who |
| --- | --- | --- | --- |
| R3-M1 | **The port's ring lamp clips:** mint when seated, pink in the surge warning. The clamp's "two green winks" and the red warning both depend on its hue (R3-1 N2, now a must) | `MI_RefuelLamp_Green` Color to `GoGreen_Lamp` linear (0.012, 0.434, 0.195). Then tune `Glow` on `_Green` and `_Red` until each state passes the table above, on both machines. Log the final `Glow` values and the sampled RGB in the PR | pipeline-artist (the Color, in `Tools/Tests/refuel/rp_make_assets.py` and the asset); editor-operator (`Glow` by measurement, shots) |

### Nice to have

| # | What | Change | Who |
| --- | --- | --- | --- |
| R3-N1 | The ratchet plate is a speck from 2 m | Tilt the top plate 20 deg toward the aisle's centre and make it 10 x 5 (was 8 x 4), G badge r 1.5. Stay under 7 cm high and 220 tris. No emissive | pipeline-artist |
| R3-N2 | **The ORDER button reads mustard,** about (187, 146, 41), not Hi-Vis `#FFC93C` (`i4_ship_p1_server`). The same goes for the page arrows. It looks like a darkened button tint | Draw ORDER and the arrows at full Hi-Vis in their normal state (the button's normal tint white over the Hi-Vis texture); pressed may darken. Greyed stays for CREDIT HOLD only | gameplay-coder |
| R3-N3 | **A locked R3 page isn't in these shots,** so R3-1 N5 (grey the whole illustration on a locked page) is unchecked | One shot of Long-Reach or Padded Seats locked | editor-operator |
| R3-N4 | **White blade and ellipse shapes on the floors:** a row of them in the hold aisle (`i2_ratchet_2m_on_v2_server`), and one on the cabin floor near seat 3A (`i2_cabin_seats`). This is pre-existing, not R3 | Find out what they are. If they are porthole reflections, the floor is under the 0.8 band, so set the floor to 0.8 (Ink rubber). If they are stray meshes or decals, remove them | editor-operator (finds it); pipeline-artist (if it's the floor material) |
| R3-N5 | **A flat black panel** close to the camera, top right of `i6_hangar_y650` (in `i6_hangar_dist`) | Find out what it is. A sign's back gets a walnut or slate back like the Dispatch console's, never an unlit black face | editor-operator |
| R3-N6 | **Fonts:** the book still uses the engine font | As in R2 Review 2: import Righteous and Nunito (UI stage U1) and swap the book first | pipeline-artist (import); gameplay-coder (style) |
| R3-N7 | **The open belt's Hi-Vis tongues** don't show in the side zoom (`i2_seat2A_side_zoom`, left) | Confirm they hang clear of the tufted pad from the aisle (R4's other half). If they sink into the pad, lift them by the pad's height | editor-operator (shot); pipeline-artist (if it fails) |

**Re-shoot after the fixes:**
- the lamp at 1 m in each state, with the sampled RGB printed on the sheet (R3-M1);
- the Hangar board with cream text, checking that the text is at least 150 grey over the card face (the board's faces
  measure about 45);
- a locked SHIP page (R3-N3).

## P3 review: the Rock-Buster Pillbox Wish Book page (art-director, 30 Dec 2026)

Checked: `Art/FirstPlayable/Renders/71_WishBook_P3.png` and `_Gray`, `Art/UI/WishBook/T_WB_Item_Pillbox.png`, and
`build_wishbook_p3.py`, against the R3 pages (`62_WishBook_R3.png`) and section 5. Every colour is a palette swatch
(Alien Green `#8CCB5E`, Shuttle Orange, Regolith, Chrome, Deep Space, Cabin Teal). No reserved colour is used.

**Passes:**
- **The rock** reads at page size: Regolith 193 grey on an orange flash of 153, with Ink cracks and four chips.
- **The gunner** reads: a grinning Alien Green head with eyes up at the rock, in the orange uniform. The glass wash
  lifts the uniform only from 153 to 178 grey, so **the glass does not hide him**.
- **The grey copy** separates rock, flash, gunner, band and hull. The page states (ON SALE, COMING SOON grey with the
  banner and a grey price flash, SOLD stamp) match the R3 treatment.
- **The gunsight inset** echoes the slim sight as built.

**Must fix before import** (pipeline-artist, `item_pillbox()` and helpers; about a second to rerun):

| # | Problem | Change |
| --- | --- | --- |
| WB-P1 | **BUST! is cut off at the left edge.** The B's stem touches x 0, and no R3 headline touches the frame (ZIP! sits well inside) | `ink_text(d, (106, 214), 'BUST!', righteous(88 * K), ...)` becomes **(132, 200), `righteous(78 * K)`**. Pass: at least 16 px clear of the left edge and above the left muzzle |
| WB-P2 | **The zap rings vanish.** Starlight rings on the Starlight starburst leave only their Ink edges, which read as stray dashes. Nothing links the guns to the rock | In `zap_rings`: Ink width 9 to **13**, Starlight 5 to **6**, flatness 0.38 to **0.5**, radii (16, 20, 25) to **(22, 28, 34)**. Add a dashed Ink travel line (width 3, 10 on / 8 off) from each muzzle to the rock's flash. Pass: at page size each ring reads as an Ink-edged ring, and the eye goes muzzle to rock |
| WB-P3 | **The barrels read as coil springs.** Three cooling fins (r 20, wider than the r 16 body) plus three emitter rings make a stack of chrome bars along the tube | In `barrel()`: drop the fins (or keep one at t 60, r 18). Space the emitter rings out and step them **(108, 18), (120, 14), (131, 10)**, 5 wide. Pass: an orange body, a plain chrome tube and a flared ring tip, like the in-game barrel and `SM_Pillbox_Bolt` |

**Nice to have:**
- **WB-N1:** the two glint arcs on the glass are Starlight on Starlight, so they are invisible. Give each an Ink edge
  (draw the arc at width 11 in Ink, then 7 in Starlight), the two-tone rule. The dome then reads as glass, not just a
  line.
- **WB-N2:** the Ink-black gunsight disc is the strongest value on the page (27 grey against 245) and pulls the eye from
  the bust. Shrink it from r 62 to **r 54**. The R3 insets are about that size.

**First verdict:** not ready to import until WB-P1 to WB-P3 were fixed and `71_WishBook_P3` (+ `_Gray`) re-rendered.

**Re-check after the fixes (art-director, 30 Dec 2026): signed off, ready to import.**

What was built, and the result:
- **WB-P1:** BUST! now sits at (132, 200), cap 78, about 25 px clear of the left edge.
- **WB-P2, as built:** zap rings Ink 11 / Starlight 7 / flatness 0.6, with the dashed travel lines. pipeline-artist found
  my 13 / 6 / 0.5 closed the ring holes, so these are the accepted values. Each ring now reads as an open Ink-edged
  ring, and the eye runs muzzle to rock.
- **WB-P3, as built:** the barrel tip is one flared chrome bell, not three stepped rings, behind a plain chrome tube and
  an orange body. It reads as a 60s ray gun, not a spring, which was the point. Accepted.
- **WB-N1:** the Ink-edged glint now shows on the glass.
- **WB-N2:** the inset is now r 54.
- **The grey copy** still separates rock, flash, gunner, band and hull. The glass still leaves the gunner clear.

Optional polish (does not block the import; pipeline-artist, `build_wishbook_p3.py`):
- **WB-N3:** the "!" of BUST! overlaps the left trail's middle zap ring. Move the text to **(124, 196), cap 76**. It
  stays at least 16 px clear of the left edge.
- **WB-N4:** in `gunsight_inset`, the star at (0.1, -0.7) touches the top reticle dash, leaving a small Ink notch. Move
  it to **(0.32, -0.72)**.
