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
