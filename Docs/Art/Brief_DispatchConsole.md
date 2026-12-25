# Art brief: S3, the Gibby Dispatch Console (look and sound)

**From:** art-director, 25 Dec 2026. **Status:** brief; nothing built.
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
5. **The chosen run is marked twice:** its key is down, and a **Signal Blue diamond lamp** lights above its card (the
   objective). The other two cards dim to 70 %.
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
| **Spot** | About **(-440, 880, 35), yaw -90** (the lever's yaw: the front faces the deck side, toward the ship). That puts the console about 2.3 m beyond the lever, on the side away from the gate, so the host stands with the lever on their left and the console in front |
| **Footprint** | 150 W (130 cabinet plus a 20 cm bell shelf on the far end from the lever) x 60 D. With yaw -90 that is X -515 to -365, Y 850 to 910 |
| **Height** | 170 overall: the key bed's front edge at 92, the card tops at 148, the fascia to 170. The lectern is 168 and the lever post 147, so it stands in line with both |
| **Clear zones** | (a) The entrance corridor X -155 to 155 from Y 1000 down to the queue: untouched. (b) The puller's place in front of the lever (to about Y 780): untouched, at least 100 cm from the console's side. (c) 100 cm of free deck in front of the console for the host, and 60 cm to walk behind them. (d) The queue (X -150 plus or minus 60, Y -40 to 400) and the cargo route (X 0 to 300, Y -408 to 300): 4 m and more away. (e) The deck rail: at least 20 cm clear. editor-operator checks it with `get_actor_bounds` and moves the spot along Y (not toward the corridor) if a rail post or the canopy post is in the way |
| **View test** | From the hold door (0, -408) the orange fascia reads at about 13 m. From the host's place (about 1 m in front) every card line reads. From 3 m, where the other crew wait, the key words, the card headers and the field band read |

## 2. Meshes (pipeline-artist; `Art/FirstPlayable/build_dispatch.py`; `/Game/Art/FirstPlayable/Meshes`)

The pivot is on the floor at the cabinet's front centre, +X toward the player (the front), +Z up.

| Mesh | Build (cm) | Swatch | Tris |
| --- | --- | --- | --- |
| `SM_Dispatch_Console` | **Cabinet:** 130 W x 60 D x 92 H, rounded vertical corners r 8, on four short chrome tapered feet (6 tall). A chrome trim strip round the top edge. **Key bed:** sloping 15 deg toward the player, from 92 at the front to 100 at the back, with three key wells. **Hood:** a cream riser from 100 to 148, tilted back 20 deg, with three card windows 36 x 40 at a pitch of 38, framed in chrome (1 wide), and a lamp boss above each window. **Fascia:** an orange band on top, 130 x 22, carrying **GIBBY DISPATCH** (Righteous, cap 8, cream on orange) on the front and again on the back (printed correctly on each face, not one text seen through). Under the fascia, on the front: `Pick a run. The host has the final say.` (Nunito, cap 1.6, Ink on cream). **Bell shelf:** a walnut shelf 20 W x 30 D at 92 high on the far end, on a chrome bracket. **Back and sides:** plain walnut, with no text | `WalnutVeneer`, `ChromeTrim`, `HullCream`, `ShuttleOrange`, Ink | 2,400 |
| `SM_Dispatch_Key` | A piano key, 32 W x 30 D x 8 H, rounded r 1.5. The body is the key's colour (material slot picked per key, or three mesh variants `_Freight`, `_Passengers`, `_Combo`). The **Hi-Vis cap** is the front 10 cm, wrapping the top and the front face, 1.5x the size a real key would need | Body per call 4, cap `HiVisYellow` | 260 each |
| `SM_Dispatch_KeyLabel_Freight`, `_Passengers`, `_Combo` | Mesh decals 1 mm proud on the cap. **Front face:** the word (FREIGHT / PASSENGERS / COMBO; Nunito Black, **cap 3.0**, Ink, max 26 wide). **Top face:** an icon, 5 cm: a crate cube; a seat; a crate and a seat | Ink | 150 each |
| `SM_Dispatch_CardFace` | A flat card 36 x 40, one quad pair, UV 0-1 over the face, in the window 0.5 cm behind the chrome frame. It carries the card material (section 3). It flips about its horizontal centre axis | `M_DispatchCard` | 4 |
| `SM_Dispatch_CardBack` | The card's back face (seen mid-flip only): Starlight with a printed round G badge | `Starlight` | 4 |
| `SM_Dispatch_Lamp_Off` / `_On` | A diamond lens 5 x 5, on the boss above each card. Off: `PanelSlate`. On: `SignalBlue_Glow` on `MI_Palette_Lamp` | as stated | 60 each |
| `SM_Dispatch_LockTape` | A strip of tape 40 x 6, laid across the key cap at 8 deg, with its ends folded under the cap's edges. Shuttle Orange tape with cream round G badges every 8 cm, and **NOT YET!** (Righteous, cap 2.2, Ink) on a cream label in the middle | `ShuttleOrange`, `HullCream`, Ink | 80 |
| `SM_Dispatch_Bell` + `SM_Dispatch_BellPlunger` | A chrome hotel-desk bell, dome r 6 x 5 high on a walnut base r 7.5 x 1.5. The plunger is a separate mesh (r 0.8 stem, r 1.6 knob) that dips 0.8 cm when it rings. A small tent card beside it, 8 x 5: `CREW SUGGESTIONS · RING ONCE` (Nunito, cap 0.9, Ink on cream) | `ChromeTrim`, `WalnutVeneer`, `HullCream` | 320 |

**Sockets on `SM_Dispatch_Console`** (+X out of the surface unless noted):

| Socket | Where |
| --- | --- |
| `Key_0`, `Key_1`, `Key_2` | Each key's hinge at the back of its well, in the bed's slope. 0 = FREIGHT on the player's left, 1 = PASSENGERS, 2 = COMBO. A key turns about its socket's Y axis |
| `Card_0`, `Card_1`, `Card_2` | Each card window's centre. The card flips about the socket's Y axis |
| `Lamp_0`, `Lamp_1`, `Lamp_2` | Each lamp boss's face, above its card |
| `Tape_0`, `Tape_1`, `Tape_2` | On each key cap (the tape rides the key, so it's on the key mesh as socket `Tape`) |
| `Bell` | The bell base's centre on the shelf |
| `Use_0`, `Use_1`, `Use_2` | Each key cap's centre, for the use trace and the prompt anchor |

**Collision:** one UCX box for the cabinet, and a box per key well (the keys themselves need none; `Use_*` is the
trace target). The hood and fascia are covered by the cabinet box extended up to 148.

**Total:** about 4,300 tris (cabinet 2,400, keys and labels 1,230, cards 24, lamps 360, tape 240 when all are taped,
bell 320).

## 3. The cards: material and layout (gameplay-coder draws them; pipeline-artist makes the base texture)

**Material `M_DispatchCard`** (pipeline-artist, from the `M_RadarScope` pattern):
- unlit; emissive = the card's render target x `EyeAdaptationInverse` x `Brightness` (1.0 for the selected card, 0.7
  for the others, 0.6 for a locked one);
- no translucency;
- **pass test in game:** the face's empty area reads 215-245 grey, and body text under 60, from the host's place on
  both machines. If the face clips to pure white or the text greys out, tune `Brightness`, never the text colour.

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
| Header band | 0 to 7.0 | The run type: FREIGHT / PASSENGERS / COMBO | **4.2 cm** (reads at 3 m) | The band is the key's colour. The text is whichever of cream or Ink differs from the band by 100 grey or more: **cream on slate, cream on teal, Ink on orange** |
| 1 | 7.5 to 12.0 | Contract name (`ContractDisplayName`), max 22 characters | **2.2 cm**, bold | Ink on Starlight |
| Rule | 12.2 | A printed Ink rule, 0.15 cm | | |
| 2 | 12.5 to 16.5 | What's aboard (`AboardText`), max 30 characters, with a 2.4 cm icon at the left (the key's icon) | **1.8 cm** | Ink on Starlight |
| 3 | 16.5 to 21.0 | Pay: `Pays up to 2,500` | **2.4 cm**, bold (the money is the second-biggest line) | Ink on Starlight |
| 4 to 5 | 21.0 to 29.0 | Crew advice (`CrewAdvice`), up to two lines of 30 characters, with a 2.4 cm "crew" icon (1-4 little round heads, from the advice's best crew size) | **1.8 cm** | Ink on Starlight |
| Field band | 30.0 to 36.0 (full width, inside a 0.3 cm Ink frame) | **Field:** a `HazardRed` band, a cream outlined triangle and `ASTEROID AREA · HAZARD PAY` (or `LIGHT ASTEROID AREA`). **No field:** a `StationPanel` band, a `GoGreen` circle with a check and `CLEAR SKIES` | **1.8 cm**, bold | Cream on Hazard Red (about 140 grey apart); Ink on Station Panel |
| Footer | 37.5 to 39.5 | Printed footer (base texture) | 0.8 cm | Ink on Starlight |

**Text lengths are data rules** (gameplay-coder checks them in the template loader with a warning, economy-designer
writes to them): name 22, aboard 30, advice 2 x 30, pay 20 characters.

**Locked card:**
- The face is drawn in `StationPanel`, and the header band in `Regolith` with the run type in Ink.
- Rows 1-3 show the contract as usual, so the crew see what's coming.
- Rows 4-5 are replaced by a slanted cream banner, **COMING SOON TO GATE 3** (cap 2.0, Ink), with the unlock line
  under it: a Signal Blue diamond, then `Fly 1 run first: 0/1` or `Fly 1 passenger run first: 0/1`.
- The field band is hidden.
- This is the Wish Book COMING SOON look on a card.

**Flip:** when a card's contents change, the card turns once about its horizontal axis in 0.35 s. Its back
(`SM_Dispatch_CardBack`) shows mid-turn, the new texture is in place at 90 deg, and it plays one `SFX_FlipClack`. No
flip for a late joiner's first read: they get the end state.

## 4. States, motion and the board

| State | Key | Card | Lamp | Tape |
| --- | --- | --- | --- | --- |
| **Selected** | Down: 4 cm travel, turned 8 deg about `Key_n` | Brightness 1.0 | On (Signal Blue) | – |
| **Unlocked, not selected** | Up | Brightness 0.7 | Off | – |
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
