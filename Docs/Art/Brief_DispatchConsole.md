# Art brief: S3, the Gibby Dispatch Console (look and sound)

**From:** art-director, 25 Dec 2026. **Status:** built; Review 1 (renders 63 and 64) passed with fixes, see the end.
The accepted departures from the build are folded into sections 1 to 3 below.
**For:**
- pipeline-artist: meshes, card base texture, sounds;
- gameplay-coder: the card render targets, key states and hooks (`Mission/DispatchConsole`);
- editor-operator: placement and shots.

**Spec:** `Docs/SwitchOn_Plan.md` section 6, especially 6.2 (what the player sees) and 6.3 (unlocks). The plan names
this brief `Docs/Art/SwitchOn_Brief.md`; this file is that brief.
**Style:** `Docs/ArtStyle.md`. **No new palette cells.**
**Golden assets:**
- the Wish Book lectern (walnut, chrome, orange placard): same furniture family, same deck;
- the OPEN THE GATE lever, the console's neighbour;
- the Wish Book COMING SOON page, for the locked look;
- the departure board's R2 fixes (`Docs/Gotchas.md`): Ink text on the cream cards, one line per card row.

## 0. The calls [Claude, 25 Dec 2026] (Jake is away; any can be overruled)

1. **A 1960s radio-console cabinet:** walnut, with chrome trim, a slanted key bed of three big piano keys, and a cream
   hood holding three back-lit flip cards. An orange **GIBBY DISPATCH** fascia on top. It is the lectern's sibling:
   the Hangar's furniture reads as one set.
2. **Card text is drawn into each card's own texture** (a canvas render target, like the radar scope), **not** with
   floating TextRender lines. That is R2's departure board lesson. Floating text needed a stand-off, both faces, and
   row-by-row nudging over three passes. Text drawn into the face can't float, overhang, show from behind or miss its
   row. It also lets the engine font swap to Nunito in one place when UI stage U1 lands.
3. **The cards are lit faces:** an unlit material with exposure compensation, like `M_RadarScope`, so they read the
   same at any deck exposure. The face is Starlight, the text Ink, and nothing on the face is orange or cream text on
   cream (the board's gotcha).
4. **Keys, one colour each, never colour alone:**
   - **FREIGHT** has a `PanelSlate` body (cargo is square and structural);
   - **PASSENGERS** has a `CabinTeal` body (the seats);
   - **COMBO** has a `ShuttleOrange` body (the company's biggest job).

   Each key has a **Hi-Vis cap** (where the finger goes) carrying its word and an icon in Ink. The plan listed orange
   and teal; slate is the third colour.
5. **The chosen run is marked three times:** its key is down, a **Signal Blue diamond lamp** lights above its card
   (the objective), and its card gets a **Signal Blue border** (Review 2: the brightness gap alone did not read in
   game). The other cards are dimmer, to the grey targets in section 3.
6. **A locked key gets a strip of Gibby tape** that reads **NOT YET!** (the same on every key). The card explains the
   unlock with its progress, so the tape never carries text that could go stale.
7. **The bell is a chrome hotel-desk bell** on a side shelf. It is not a use target (clients ring it by pressing a
   key), so it carries no Hi-Vis. Its card reads `CREW SUGGESTIONS · RING ONCE`.
8. **The field line is the card's only red:** a Hazard Red band with a triangle for an asteroid area (danger), and a
   Go Green circle with CLEAR SKIES when there is none (safe).

## 1. Placement and size (editor-operator places; sized against `Tools/Tests/reward/r2_place.py`)

World notes from `r2_place.py`:
- the Gate 3 deck top is at z 35, running from Y -398 (ship) to about 1000 (terminal);
- the terminal entrance gap is X -155 to 155, with the shutter at (0, 975);
- the lever is at (-210, 870), yaw -90, with the puller on the deck side;
- the lectern is at (520, 80);
- the passenger spawns and queue run at X -150, Y 0 to 360; the bags and bag drop are round (150, 200); the crates come
  down the middle to the hold door at (0, -408).

| | Value |
| --- | --- |
| **Spot** | **(-316, 880, 35), yaw -90** as built (the lever's yaw: the front faces the deck side, toward the ship). The brief's first spot, (-440, 880), stood inside the lounge staff corridor; at -316 the cabinet clears the corridor by 18.5 cm, the lever post by 18.6 cm and the rail by 59.6 cm (`Docs/SwitchOn_Plan.md` call 18). The lever is on the host's left, about 1.1 m away, and the console is in front |
| **Footprint** | 150 W (130 cabinet plus a 20 cm bell shelf on the far end from the lever) x 60 D. As built, the cabinet's box is X -401.5 to -250.6 |
| **Height** | 170 overall: the key bed's front edge at 92, the hood to 148, the fascia to 170. The card tops sit at about 139 (accepted, Review 1): the lamp bosses and the fine print fit between the cards and the fascia. The lectern is 168 and the lever post 147, so it stands in line with both |
| **Clear zones** | (a) The entrance corridor X -155 to 155 from Y 1000 down to the queue: untouched. (b) The puller's place in front of the lever (to about Y 780): untouched, at least 100 cm from the console's side. (c) 100 cm of free deck in front of the console for the host, and 60 cm to walk behind them. (d) The queue (X -150 plus or minus 60, Y -40 to 400) and the cargo route (X 0 to 300, Y -408 to 300): 4 m and more away. (e) The deck rail: at least 20 cm clear. editor-operator checks it with `get_actor_bounds` and moves the spot along Y (not toward the corridor) if a rail post or the canopy post is in the way |
| **View test** | From the hold door (0, -408) the orange fascia reads at about 13 m. From the host's place (about 1 m in front) every card line reads. From 3 m, where the other crew wait, the key words, the card headers and the field band read |

## 2. Meshes (pipeline-artist; `Art/FirstPlayable/build_dispatch.py`; `/Game/Art/FirstPlayable/Meshes`)

The pivot is on the floor at the cabinet's front centre, +X toward the player (the front), +Z up.

| Mesh | Build (cm) | Swatch | Tris |
| --- | --- | --- | --- |
| `SM_Dispatch_Console` | **Cabinet:** 130 W x 60 D x 92 H, rounded vertical corners r 8, on four short chrome tapered feet (6 tall). A chrome trim strip round the top edge. **Key bed:** sloping 15 deg toward the player, from 92 at the front to 100 at the back, with three key wells. **Hood:** a cream riser from 100 to 148, tilted back 20 deg, with three card windows 36 x 40 at a pitch of 38, framed in chrome (1 wide), and a lamp boss above each window. **Fascia:** an orange band on top, 130 x 22, carrying **GIBBY DISPATCH** (Righteous, cap 8, cream on orange) on the front and again on the back (printed correctly on each face, not one text seen through). Under the fascia, on the front: `Pick a run. The host has the final say.` (Nunito, cap 1.6, Ink on cream). **Bell shelf:** a walnut shelf 20 W x 30 D at 92 high on the far end, on a chrome bracket. **Back and sides:** plain walnut, with no text | `WalnutVeneer`, `ChromeTrim`, `HullCream`, `ShuttleOrange`, Ink | 1,259 as built (accepted; budget was 2,400) |
| `SM_Dispatch_Key` | A piano key, 32 W x 30 D x 8 H, rounded r 1.5. The body is the key's colour (material slot picked per key, or three mesh variants `_Freight`, `_Passengers`, `_Combo`). The **Hi-Vis cap** is the front 10 cm, wrapping the top and the front face, 1.5x the size a real key would need | Body per call 4, cap `HiVisYellow` | 260 each |
| `SM_Dispatch_KeyLabel_Freight`, `_Passengers`, `_Combo` | Mesh decals 1 mm proud on the cap. **Front face:** the word (FREIGHT / PASSENGERS / COMBO; Nunito Black, **cap 3.0**, Ink, max 26 wide). **Top face:** an icon, 5 cm: a crate cube; a seat; a crate and a seat | Ink | 150 each |
| `SM_Dispatch_CardFace` | A flat card 36 x 40, one quad pair, UV 0-1 over the face, in the window 0.5 cm behind the chrome frame. It carries the card material (section 3). It flips about its horizontal centre axis | `M_DispatchCard` | 4 |
| `SM_Dispatch_CardBack` | The card's back face (seen mid-flip only): Starlight with a printed round G badge | `Starlight` | 4 |
| `SM_Dispatch_Lamp_Off` / `_On` | A diamond lens 5 x 5, on the boss above each card. Off: `PanelSlate`. On: `SignalBlue_Glow` on `MI_Palette_Lamp` | as stated | 60 each |
| `SM_Dispatch_LockTape` | A strip of tape 40 x 6, laid across the key cap at 8 deg, with its ends folded under the cap's edges. Shuttle Orange tape with cream round G badges every 8 cm, and **NOT YET!** (Righteous, cap 2.2, Ink) on a cream label in the middle | `ShuttleOrange`, `HullCream`, Ink | 80 |
| `SM_Dispatch_Bell` + `SM_Dispatch_BellPlunger` | A chrome hotel-desk bell, dome r 6 x 5 high on a walnut base r 7.5 x 1.5. The plunger is a separate mesh (r 0.8 stem, r 1.6 knob) that dips 0.8 cm when it rings. A tent card beside it, 12 x 5 (accepted; was 8 x 5): `CREW SUGGESTIONS` / `RING ONCE` on two lines (Ink on cream) | `ChromeTrim`, `WalnutVeneer`, `HullCream` | 320 |

**Sockets on `SM_Dispatch_Console`** (+X out of the surface unless noted):

| Socket | Where |
| --- | --- |
| `Key_0`, `Key_1`, `Key_2` | Each key's hinge at the back of its well, in the bed's slope. 0 = FREIGHT on the player's left, 1 = PASSENGERS, 2 = COMBO. A key turns about its socket's Y axis |
| `Card_0`, `Card_1`, `Card_2` | Each card window's centre. The card flips about the socket's Y axis |
| `Lamp_0`, `Lamp_1`, `Lamp_2` | Each lamp boss's face, above its card |
| `Tape_0`, `Tape_1`, `Tape_2` | On each key cap (the tape rides the key, so it's on the key mesh as socket `Tape`) |
| `Bell` | The bell base's centre on the shelf |
| `Use_0`, `Use_1`, `Use_2` | Each key cap's centre, for the use trace and the prompt anchor |

**Collision (as built, accepted):** two convex hulls, one for the body and key bed (the wells filled to the bed
surface, so a trace stops just under each key cap) and one for the hood, plus the fascia and shelf boxes the build
script adds. The keys need none; `Use_*` is the trace target.

**Total:** about 3,400 tris (cabinet 1,259, keys and labels 1,230, cards 24, lamps 360, tape 240 when all are taped,
bell about 320).

## 3. The cards: material and layout (gameplay-coder draws them; pipeline-artist makes the base texture)

**Material `M_DispatchCard`** (pipeline-artist, from the `M_RadarScope` pattern):
- unlit; emissive = the card's render target x `EyeAdaptationInverse` x a brightness, set by measurement to the grey
  targets below. **The state's `Brightness` lifts only the paper** (Review 3): the code writes the render target's
  alpha 1 on the paper (face, row rules, footer, the COMING SOON banner) and 0 on the header band, the field band and
  the Signal Blue border, and the material uses `lerp(BandBrightness, Brightness, RT.a)`. `BandBrightness` is one
  value for every state (0.86, the unselected card's), so a band keeps its swatch whether its card is chosen or not.
  Built values: `Brightness` 2.1 selected, 0.86 unselected, 0.6 locked (`Docs/SwitchOn_Plan.md` call 20; faces
  229-234 / 202-209 / 169-174, text cores 8-58). The first guesses of 1.0 / 0.7 / 0.6 landed at 209 / 195 / 163
  (Review 2);
- the selected card's render target also draws a **Signal Blue border** 0.6 cm wide just inside the card edge (over
  the face, under nothing; the rows keep their boxes). Unselected and locked cards have none;
- no translucency;
- **pass test in game** (grey of the face's empty area, from the host's place on both machines; Review 1):
  - selected: **225 to 245**;
  - unlocked, not selected: **195 to 215** (renders: 209);
  - locked: **160 to 180** (renders: 168);
  - each step at least 25 grey below the one above, so the three states separate in grey;
  - body text under 60 on all three, and at least 110 grey under its own face.

  If the face clips to pure white or the text greys out, tune `Brightness`, never the text colour.

**Render target:** `UCanvasRenderTarget2D`, **720 x 800 px** per card (20 px per cm), one per card, redrawn only when its
contents change (a selection, a lock or an unlock, MissionStart). The **base texture** `T_Dispatch_CardBase` (720 x
800, pipeline-artist, `Art/UI/Dispatch/build_dispatch_cards.py`) is drawn first. It has:
- the Starlight face;
- the printed row rules;
- the empty header band;
- the field band's frame;
- a footer line `GIBBY DISPATCH · SUBJECT TO CHANGE WITHOUT NOTICE` (cap 0.8 cm, a close-up gag).

The code then draws the text **inside the row boxes below**. Every line is left-aligned at x 1.6 cm and vertically
centred in its box. If a line is too long it shrinks to fit, down to 80 % of its size, then ends with "...". **Nothing
ever leaves its box.**

| Row | Box (cm from the card top) | Content | Text size (cap height) | Colour on surface |
| --- | --- | --- | --- | --- |
| Header band | 0 to 7.0 | The run type: FREIGHT / PASSENGERS / COMBO | **3.9 cm** as built, in `Font_Dispatch_Header` (offline Roboto Bold) at its native size so it stays crisp (brief: 4.2; call 19). Reads at 3 m | The band is the key's colour. The text is whichever of cream or Ink differs from the band by 100 grey or more: **cream on slate, cream on teal, Ink on orange** |
| 1 | 7.5 to 12.0 | Contract name (`ContractDisplayName`), max 22 characters (the passenger run is **Depot Shuttle 001**, Review 1) | **2.2 cm**, bold | Ink on Starlight |
| Rule | 12.2 | A printed Ink rule, 0.15 cm | | |
| 2 | 12.5 to 16.5 | What's aboard (`AboardText`), max 30 characters, with a 2.4 cm icon at the left (the key's icon) | **1.8 cm** | Ink on Starlight |
| 3 | 16.5 to 21.0 | Pay: `Pays up to 2,500` | **2.4 cm**, bold (the money is the second-biggest line) | Ink on Starlight |
| 4 to 5 | 21.0 to 29.0 | Crew advice (`CrewAdvice`), up to two lines of 30 characters, with a 2.4 cm "crew" icon (1-4 little round heads, from the advice's best crew size) | **1.8 cm** | Ink on Starlight |
| Field band | 30.0 to 36.0 (full width, inside a 0.3 cm Ink frame) | **Field:** a `HazardRed` band, a cream outlined triangle and `ASTEROID AREA` over `HAZARD PAY` on two lines (accepted, Review 1; both lines bold, inside the band), or `LIGHT ASTEROID AREA` on one line. **No field:** a `StationPanel` band, a `GoGreen` circle with a check and `CLEAR SKIES` | **1.8 cm**, bold | Cream on Hazard Red (about 140 grey apart); Ink on Station Panel |
| Footer | 37.5 to 39.5 | Printed footer (base texture) | 0.8 cm | Ink on Starlight |

**Text lengths are data rules** (gameplay-coder checks them in the template loader with a warning, economy-designer
writes to them): name 22, aboard 30, advice 2 x 30, pay 20 characters.

**Locked card:**
- The face is drawn in `StationPanel`, and the header band in `Regolith` with the run type in Ink.
- Rows 1-3 show the contract as usual, so the crew see what's coming.
- Rows 4-5 are replaced by a slanted cream banner, **COMING SOON TO GATE 3** (cap 1.8 in Regular as built, Ink; at 2.0, or in Bold, it does not fit its box at 80 %: call 19), with the unlock line
  under it: a Signal Blue diamond, then `Fly 1 run first: 0/1` or `Fly 1 passenger run first: 0/1`.
- The field band is hidden.
- This is the Wish Book COMING SOON look on a card.

**Flip:** when a card's contents change, the card turns once about its horizontal axis in 0.35 s. Its back
(`SM_Dispatch_CardBack`) shows mid-turn, the new texture is in place at 90 deg, and it plays one `SFX_FlipClack`. No
flip for a late joiner's first read: they get the end state.

## 4. States, motion and the board

| State | Key | Card | Lamp | Tape |
| --- | --- | --- | --- | --- |
| **Selected** | Down: about 6 cm at the cap front, turned 12 deg about `Key_n` (Review 2; was 8 deg; needs the wells 13 deep) | Brightest, with the Signal Blue border | On (Signal Blue) | – |
| **Unlocked, not selected** | Up | Dimmer, no border | Off | – |
| **Locked** | Up, can't move | Locked layout, brightness 0.6 | Off | Shown |
| **Gate open** (console locked until the next Hangar) | All stay as they are | As they are | As it is | – |

- **Host press:** the key goes down in 0.08 s with `SFX_DispatchKeyClunk`, and the other keys pop up in 0.12 s with a
  spring. The departure board then clacks over (its own flip, `SFX_FlipClack` per card).
- **Client press:** the key dips 0.5 cm and springs back (a "nope" nudge; it never goes down). The bell's plunger dips
  and `SFX_DispatchBell` plays (on every machine, rate-limited by the server: once per player per 5 s).
- **Locked press:** no movement. `SFX_DispatchBuzz` plays and the prompt line says what unlocks it.
- **Gate open:** a press does nothing, with a quiet `SFX_DispatchBuzz` at -6 dB.
- **The departure board** shows `GATE 3 · DEPOT COMBO 001 · BOARDING SOON`. Its R2 rules stand: one line per card row,
  Ink on the cream cards, and **contract names of 22 characters or fewer**, so every template fits the board's row
  without shrinking.

## 5. Sounds (procedural in `Tools/Audio/synth_sfx.py`; rows in `Art/Audio/README.md`; `/Game/Audio/SFX/`)

| File | Cue | Recipe | Length | Priority |
| --- | --- | --- | --- | --- |
| `SFX_DispatchKeyClunk` | The host's key goes down (3D Small at the console) | A heavy piano-key clunk: `thump(140 Hz)` plus a wooden knock at 600 Hz (fast decay), then 80 ms later two spring "thwips" (a sine sweep 900 to 1,400 Hz, 40 ms) for the keys popping up | 0.35 s | Must |
| `SFX_DispatchBell` | A client's suggestion (3D Medium at the bell, so the whole deck hears) | A hotel desk bell: a struck metal "ding" at A6 with partials at 2.76x and 5.4x, a 1.6 s ring and a soft plunger click before it | 1.7 s | Must |
| `SFX_DispatchBuzz` | A press on a locked key, or after the gate opens (3D Small) | A short dry "bzzt": a 110 Hz square, low-passed at 1.2 kHz, 0.25 s, with an envelope click at each end. Different from the money honk | 0.3 s | Must |
| Card flip | A card turns | Reuse `SFX_FlipClack` (the shore leave post's split-flap clack; the code varies the pitch per card) | | |
| Board | The departure board changes | Reuse `SFX_FlipClack`, one per row, 40 ms apart | | |

**Mix:** Hangar-quiet. The bell is the loudest of these and still under the PA. No sound replays for a late joiner.

## 6. What the code must expose (gameplay-coder)

- **Meshes and sockets by name** as in section 2, with engine-shape fallbacks while they are missing. The key state
  drives the key's rotation, the lamp swap and the tape visibility from the replicated key states and
  `SelectedTemplate`.
- **One card render target per card,** redrawn on change, from the template fields (`ContractDisplayName`,
  `AboardText`, `CrewAdvice`, the pay, the field plan, the unlock and progress), with the row boxes and the
  shrink-then-ellipsis rule in section 3.
- **Prompts:**
  - host: `[E] FREIGHT: pick this run`;
  - client: `[E] Suggest FREIGHT to the host`;
  - locked: `[E] PASSENGERS: fly 1 run first`;
  - gate open: `[E] The gate is open: next Hangar`.

  These anchor at `Use_n`, never over the card.
- **Cook:** `/Game/UI/Dispatch/` (the base texture, if it lives there) in `DirectoriesToAlwaysCook`, or keep it under
  `/Game/Art/FirstPlayable/` with the meshes.

## 7. Build order and owners

| # | What | Owner | Priority |
| --- | --- | --- | --- |
| 1 | `SM_Dispatch_Console`, keys and labels, card face and back, lamps, tape, bell | pipeline-artist | Must |
| 2 | `T_Dispatch_CardBase`, `M_DispatchCard` | pipeline-artist | Must |
| 3 | `SFX_DispatchKeyClunk`, `SFX_DispatchBell`, `SFX_DispatchBuzz` | pipeline-artist | Must |
| 4 | Card render targets and layout, key states, flips, prompts | gameplay-coder | Must |
| 5 | Placement in `Lvl_PassengerRun` with the clear-zone check | editor-operator | Must |

## 8. Shots for review (editor-operator; 2P PIE, plus `_Gray` copies)

1. From the hold door: the deck with the console, lever and shutter in one frame (the fascia must read).
2. The host's view at 1 m: all three cards, with FREIGHT selected, PASSENGERS unlocked and COMBO locked. Then COMBO
   selected on a company that has it, showing a field band and a CLEAR SKIES band.
3. From 3 m on the client: the key words, headers and field bands readable. Then the client's press with the bell.
4. Mid-flip on a card, and a locked press.
5. The longest template name and advice we have, on the card and on the board: no line leaves its row.
6. A grey copy of shot 2: Ink text under 60, the face 215-245, the field band's cream text clear of the red.

## Review 1: renders 63 and 64 (art-director, 25 Dec 2026)

Renders in `Art/FirstPlayable/Renders/`: `64_Dispatch_Host1m.png`, `64_Dispatch_Crew3m.png`, `64_DispatchConsole.png`
and `63_DispatchCards.png`, with `_Gray` copies of the last two. The accepted departures are folded into sections 1 to
3 above:
- the cabinet at 1,259 tris;
- two convex collision hulls;
- the card tops at about 139;
- the bigger tent card (12 x 5, two lines).

**Verdict: pass with one fix.** The console reads as the lectern's sibling, and the cards do the job the departure
board took three passes to do:
- **Host at 1 m:** every row reads, and nothing leaves its box.
- **Crew at 3 m:** the headers, key words, NOT YET! tape and field bands read; the body lines are small but not needed
  from there.
- **Hold door:** the fascia reads at distance (sheet row 1, panel 3).

**Style checklist:**
1. **Palette:** every colour is a swatch.
   - Hazard Red appears only on the asteroid band with its triangle, and Go Green only on the CLEAR SKIES circle.
   - Signal Blue appears only on the selected lamp and the unlock diamond.
   - The Hi-Vis caps are the only use targets, and the bell has no Hi-Vis.
2. **Grey:** passes.
   - The header text keeps 100 or more grey from its band: cream on slate (82) and teal, Ink on orange (153) and on the
     locked Regolith band (152).
   - The two field bands separate in grey (the light Station Panel band, the dark red one), each with its shape.
   - The selected lamp is the brightest diamond.
3. **Shapes:** a square cabinet, round bell and keys, and the triangle only on danger.
4. **Silhouette:** the cabinet, the bell and the keys read; not grabbable.
5. **Low poly:** smooth bevels on the cabinet corners and keys.
6. **Retro-future:** a radio console, piano keys, a hotel bell, Gibby tape. No modern screen look: the cards read as
   printed card behind glass.
7. **First person:** passes.
   - The key caps are 1.5x size.
   - The key words are at cap 3.0 and readable at 3 m (`64_Dispatch_Crew3m`).
   - The tent card now reads at 1 m.
8. **Roughness and emissive:** the cards are unlit on purpose (lit faces, section 0 call 3). Only the selected lamp
   glows.

**The joke is visible:** the footer `SUBJECT TO CHANGE WITHOUT NOTICE`, `PICK A RUN. THE HOST HAS THE FINAL SAY.`,
`Bring snacks too!` and NOT YET! tape on a key that costs nothing to unlock.

### The three calls [Claude, 25 Dec 2026] (Jake is away; any can be overruled)

1. **The hazard line goes on two lines: accepted.** `ASTEROID AREA` over `HAZARD PAY` fits the band with room at both
   sides, keeps the 1.8 cm bold size and stays clear of the triangle (`63_DispatchCards`, Combo_Selected and
   Longest_Realistic). `LIGHT ASTEROID AREA` stays on one line. The rule for the code: a field line that does not fit
   one line at full size breaks at the agreed point. It never shrinks below 80 %, and never runs to a third line.
2. **The passenger contract is `Depot Shuttle 001` (17 characters).** It replaces `Gibby Scenic Shuttle 001` (24, which
   shrank and then truncated to `Gibby Scenic Shuttle 1` on the locked card). It is the passenger run's name everywhere
   else already:
   - `Docs/Economy.md` and the passenger plans (`ContractName` in `Docs/PassengerRuns_Plan.md`);
   - the departure board in game (`DEPOT SHUTTLE 001 · BOARDING`, `Saved/Shots/RewardR3/i6_boarding_pages.png`).

   One name for one run, on the card and on the board, is better than a second "scenic" name. If game-designer later
   wants a sightseeing run of its own, it is a new template with its own name of 22 characters or fewer.
3. **The grey targets** for the card faces are now in section 3:
   - selected 225-245;
   - unselected 195-215;
   - locked 160-180;
   - steps of at least 25 between them;
   - text under 60.

   As rendered (245, 209 and 168), all three pass. The point of the steps: the chosen run is the brightest card even in
   the grey copy, and a locked card looks switched off, not just shaded.

### Must fix before merge

| # | What | Exact change | Who |
| --- | --- | --- | --- |
| D1 | **The passenger card's name is 24 characters,** over the 22-character data rule, so the locked card truncates it | Use `Depot Shuttle 001` for the passenger template's `ContractDisplayName` wherever the S3 cards take it from. Update the sample cards in `Art/UI/Dispatch/build_dispatch_cards.py` (`Passengers_Unselected`, `Passengers_Locked`) and the example list in `Docs/SwitchOn_Plan.md` section 6.2. Re-render `63_DispatchCards` | gameplay-coder (template data); pipeline-artist (sample sheet); game-designer (plan text) |

### Nice to have

| # | What | Change | Who |
| --- | --- | --- | --- |
| DN1 | **Mid-flip, the card window reads as a black hole** (`64_DispatchConsole`, row 3, panel 1: about (54, 57, 58) where the card has swung out). For 0.35 s a third of the hood goes black | Give each window's recess a back wall in `HullCream`, the hood's own colour, so a turning card shows an empty cream window | pipeline-artist |
| DN2 | **No frame shows `SM_Dispatch_CardBack`** (Starlight with the G badge) | One more mid-flip frame, past 90 deg, so the back is seen. If it renders dark, it is the card face's back side showing instead of the back mesh | editor-operator (shot); gameplay-coder if the back mesh isn't attached |
| DN3 | **The departure board** must show the same name as the card | Once D1 lands, select the passenger run and check that the Hangar board reads `GATE 3 · DEPOT SHUTTLE 001 · BOARDING SOON`, the card's name. One check shot | editor-operator |

**Re-shoot after the fixes:** `63_DispatchCards` with D1, and one mid-flip frame for DN1 and DN2.

## Review 2: the console in game (art-director, 27 Dec 2026)

Shots: `Saved/Shots/S3/` (offscreen renders from the game, 12 PNGs). Sections 0, 3 and 4 above are corrected for the
two calls below.

**Verdict: fix before merge.** The console reads as a Gibby object, the palette is right, the locked card and key
read as locked, and the board and mid-flip work. One thing fails: from the host's place, the chosen card is not clearly
the chosen card.

**Measured (grey of the card face's empty area):**

| State | Target | In game |
| --- | --- | --- |
| Selected | 225-245 | 207-209 |
| Unselected | 195-215 | 194-195 |
| Locked | 160-180 | 158-168 |

The step from selected to unselected is 13-15 grey, under the 25 the targets need. The lit lamp is the only clear
cue, and it is 5 cm across.

**Calls [Claude, 27 Dec 2026] (Jake is away; any can be overruled):**
1. **The selected card also gets a Signal Blue border,** 0.6 cm, drawn into its render target (section 3). Signal Blue
   already means "the objective" and it already marks this run with the lamp, so the border is the same signal, card
   sized. No new colour.
2. **The selected key travels further:** 12 deg (about 6 cm at the cap front), up from 8 deg. In the shots the
   selected cap sits only about 12 px lower than its neighbours at 1 m. The key's bottom sits 5 cm into a 10 cm well,
   so at 12 deg its front corner would hit the floor of the well (about 11 cm). The wells go to 13 cm deep. Until then,
   the code caps the turn at 9 deg.

## Review 3: re-review after Review 2 (art-director, 27 Dec 2026; commit a5a672c)

Shots: the 12 new `Saved/Shots/S3/` renders. The built departures are folded in above:
- the spot (-316, 880), call 18;
- the header cap 3.9 cm in `Font_Dispatch_Header`;
- the COMING SOON banner at cap 1.8 in Regular, call 19;
- the brightness values, call 20.

All three are accepted.

**Verdict: one small must-fix, then merge.**

**The picked run is obvious at a glance now.** It is marked four ways:
- the Signal Blue border;
- a face at 229-234 against 202-209;
- the lit lamp;
- the key down.

From 3 m (`dispatch_*_console`) the chosen card is the bright, framed one, whichever run it is. The headers are
crisp, the name and pay rows are bold, and the body text cores are Ink. The locked card still reads as locked: a
Regolith band with Ink, the COMING SOON banner, a 166-174 face and the NOT YET! tape. The mid-flip G badge is now a
solid orange disc. The board is unchanged and reads.

**Lifting the whole card is not acceptable.** It pushes two reserved or brand colours off their meaning. Measured on
the chosen card:
- **COMBO's header** reads (252, 167, 57), hue 34 deg. Shuttle Orange is 22 deg and Hi-Vis Yellow 43 deg, so the
  company orange is now nearer Hi-Vis than orange. Hi-Vis means grab or use, and the Hi-Vis key caps sit just below.
- **The Hazard Red band** reads (248, 84, 88), coral, against (201, 38, 52) on the cards beside it. Same meaning, but
  danger should not look different on the card you picked.
- **FREIGHT's slate header** lifts from 63 to 109 grey. It still reads with cream text, but it no longer matches its
  key.

### Must fix before merge

| # | What | Exact change | Who |
| --- | --- | --- | --- |
| S3-M1 | The selected card's brightness washes its bands | Brightness lifts only the paper (section 3). The render target's alpha is 1 on paper and 0 on the header band, the field band and the border; `M_DispatchCard` emissive = RT.rgb x `EyeAdaptationInverse` x `lerp(BandBrightness, Brightness, RT.a)`, with `BandBrightness` 0.86 for every state. Keep `Brightness` 2.1 / 0.86 / 0.6. **Pass:** on the chosen card, each band is within 15 grey and 5 deg of hue of the same band on an unselected card. COMBO's header should be about hue 20-26; the red band about (200, 40, 50); the paper still 225-245 | gameplay-coder (alpha mask in the card draw); pipeline-artist (the `M_DispatchCard` lerp) |

No other blockers. Still open from Review 2, but not blocking:
- the dark deck light (editor-operator);
- the board's text halo (editor-operator or gameplay-coder).
