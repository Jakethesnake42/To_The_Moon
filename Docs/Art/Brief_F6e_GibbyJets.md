# Art brief: F6e-3, the Gibby Jets (look and sound)

**From:** art-director, 24 Dec 2026. **Status:** brief; nothing built.
**For:** pipeline-artist (meshes, decals, Niagara, sounds). Hook-up notes for gameplay-coder / physics-netcode in
section 6.
**Spec:** `Docs/EVA_Plan.md`, "F6e: Suit thrusters, the Gibby Jets", especially "Content needed". Code:
`EVA/EvaPhysicsTypes.h` (`TTMEvaJetNozzle`), `EVA/EvaJets.cpp` (`TTMEvaJetsMaskFor`, the hold bit),
`EVA/EvaJetTopUpValve.cpp` (placeholder).
**Style:** `Docs/ArtStyle.md`. **No new palette cells** (all 32 are full). Kit conventions as
`build_first_playable.py`.
**Golden assets:**
- `SM_Suit_Backpack`, which this replaces;
- `NS_SuitPuff` (EVA_Brief section 12), whose look the jets extend;
- the CYCLE panel, the valve's neighbour on the hold wall.

## 0. The calls (Jake is away; any can be overruled)

1. **The Gibby Jets replace `SM_Suit_Backpack`, same name, same sockets.** They are not a bolt-on: there is one
   backpack per suit, and the jets are standard kit. Every existing socket keeps its name and place: `TetherPoint`,
   `Beacon`, `Puff`, `Grab`, `Number`. The Hi-Vis rescue handle, the number stencil and the PlayerColour side stripes
   stay.
2. **Eight nozzles, each a named socket.** The code has six firing bits. Each bit fires a pair of nozzles; the strafe
   bits share the canted fore and aft nozzles (table in section 1).
3. **The decal shows the round G badge riding a rocket, not Gibby's face.** ArtStyle: Gibby's face is never shown until
   the design is final.
4. **The "TETHERED USE ONLY" stencil is Ink on a Starlight plate, with a small Hazard Red triangle.** Red letters would
   use red as decoration; the triangle carries the danger.
5. **"Brass" is `ChromeTrim`.** There is no brass cell and the palette is full. The valve's hand wheel is `HiVisYellow`,
   because the hand goes there.
6. **One sound loop per suit, not per nozzle**, plus a short "fwip" on each nozzle pair's start. With 4 players that is
   4 voices, not 24.

## 1. The backpack: `SM_Suit_Backpack` (rebuilt)

**Frame:** as today. Pivot and `BackpackSocket` are unchanged. Local +X is backward (away from the wearer's back),
+Z is up, and L/R are the wearer's left and right. The positions below are cm from the frame's back-face centre.

| Part | Build | Swatch |
| --- | --- | --- |
| Frame | As today: 38 W x 52 H x 8, the side edges in PlayerColour | `PanelSlate`, PlayerColour |
| Bottles | Two **chrome bottles** r 9 x 48 at Y +-10, domed tops, 16 segments. They are little rockets: three tail fins at each bottle's foot (6 x 5 x 0.8, swept) | `ChromeTrim`, fins `ShuttleOrange` |
| Housing | A curved cowl over the lower half between and round the bottles: a 60s scooter fairing, 34 W x 26 H, bulging 6 out past the bottles. A `CabinTeal` lip band 3 tall along its bottom edge | `ShuttleOrange`, `CabinTeal` |
| Decal panel | On the housing's back: a `HullCream` oval 18 x 11 for the decal (section 2) | `HullCream` |
| Rescue handle, beacon seat, number stencil | As today (the handle 1.5x, Hi-Vis) | unchanged |
| Nozzles | 8 chrome bells: cone r 2.5 to 1.6 (mouth flared to r 2.8), 4 long, 8 segments, on short `PanelSlate` stubs r 1.5. The 1.5x rule makes them readable from across the hull | `ChromeTrim`, `PanelSlate` |
| Outriggers | Two short arms (r 1.5, 10 long) from the frame's shoulders out to the forward nozzles, angled down 15 deg | `PanelSlate` |

**Tris:** 1,800 (today 794 against 1,500); the eight nozzles are about 450 of it.

**Nozzle sockets.** Each socket sits on its bell's mouth centre, with **+X = the direction the gas leaves**.

| Socket | Position (X, Y, Z) | Gas direction (+X of the socket) | Fires on bits |
| --- | --- | --- | --- |
| `Jet_Aft_L` | (12, +16, -12): the housing's lower back corner | back, canted 45 deg out to the left | PushForward, PushRight |
| `Jet_Aft_R` | (12, -16, -12) | back, canted 45 deg out to the right | PushForward, PushLeft |
| `Jet_Fwd_L` | (-2, +24, +14): the left outrigger's tip, beside the shoulder | forward, canted 45 deg out to the left (clear of the arm) | PushBack, PushRight |
| `Jet_Fwd_R` | (-2, -24, +14) | forward, canted 45 deg out to the right | PushBack, PushLeft |
| `Jet_Up_L` | (6, +17, +25): the frame's top outer corner | straight up | PushDown |
| `Jet_Up_R` | (6, -17, +25) | straight up | PushDown |
| `Jet_Down_L` | (4, +10, -28): the left bottle's tail (the rocket's exhaust) | straight down | PushUp |
| `Jet_Down_R` | (4, -10, -28) | straight down | PushUp |

- **Check the signs** against today's mesh: if the backpack's +Y is the wearer's right, swap L and R in the
  positions, not in the names.
- The canted pairs give a sideways push when both nozzles on one side fire (their fore and aft parts cancel), and a
  straight push when both nozzles of a pair fire.
- **Grey test:** the chrome bottles and orange cowl read on the white suit from 10 m. The nozzles read as dark rings at
  the corners.

## 2. Decals (mesh decals, 2 mm proud, on the backpack)

- **GIBBY JETS badge**, on the housing oval:
  - a `HullCream` rocket 14 long (ShuttleOrange fins and nose) flying up and right;
  - astride it, the round **G** badge r 3.5 (orange ring, cream disc, Ink G) with a `CabinTeal` scarf streaming back;
  - three short Ink speed lines;
  - under it, **GIBBY JETS** (sign font, cap 2.4, Ink) and **Go Further, Faster, Free-er!** (cap 1.2, Ink). The slogan
    is for close-ups and the locker; it doesn't need to read far.
- **TETHERED USE ONLY** stencil: a `Starlight` plate 14 x 3 under the decal oval, Ink letters at cap 1.4, and a
  `HazardRed` triangle (side 2.4) at the left end. It is the same line as the wrist strip.
- **Tris:** about 700, inside the 1,800 (text costs what it costs; keep it on one mesh).

## 3. The JET TOP-UP valve: `SM_JetValve_Base` + `SM_JetValve_Knob`

**Placement:** the hold's port wall by the CYCLE panel, at (-200, -485, 200), as placed. **Frame (matches the code):**
the pivot is the plate's back centre on the wall, **+Z out of the wall, +X down**, Y across. Everything stays inside
the Use box: 26 x 26 x 16, centred at Z 4, so X and Y +-13 and Z -4 to 12.

| Part (`SM_JetValve_Base`) | Build (cm) | Swatch |
| --- | --- | --- |
| Plate | 24 x 24 x 1.5, corner r 2, bevel 0.3 | `PanelSlate` |
| Hazard border | A 2.5-wide band round the plate edge, 45 deg stripes, 0.5 proud (pressurised gas counts as dangerous machinery) | `HiVisYellow` + `Ink` |
| Plaque | Inside the border at the top: 17 x 3.5, from X -9.5 to -6; **JET TOP-UP** at cap 2.2 (1.5x for arm's length) | `Starlight`, `Ink` |
| Hose bib | A pipe stub r 1.8 from the plate at (X 0, Y -3) out to Z 6, a bulbous body r 2.6 at Z 6, a stem r 0.8 to Z 9; a spout r 1.2 pointing down (+X) 5 long | `ChromeTrim` |
| Dial | Gauge r 4.5 at (X -1, Y +7), 1.5 proud: a chrome bezel, a `HullCream` face, 10 Ink ticks, a `GoGreen` band from 90 to 100 % (dial bands are red or green only), a fixed Ink needle at 100 % | `ChromeTrim`, `HullCream`, `Ink`, `GoGreen` |
| Hose | From the spout down and round: r 1.2, 12 segments along, sagging to X +10.5, then up to a chrome **bayonet coupling** (r 1.8 x 3, two lugs) resting in a chrome clip at (X +10, Y +6, Z 3) | `Ink` (rubber), `ChromeTrim` |

- **`SM_JetValve_Knob`** is a separate mesh: a four-spoke **hand wheel** r 4, rim r 0.7, a hub r 1.2.
  - Pivot on its axis, at the base socket **`Knob`** (X 0, Y -3, Z 9), turning about local +Z.
  - Swatch: `HiVisYellow`, hub `ChromeTrim`.
- **Tris:** base 900, knob 150. **Collision:** none (the Use box is the code's).
- **Optional:** `SM_JetValve_Needle` at socket `Needle` on the dial, if gameplay-coder wants the dial to show the filling
  suit's tank. Not required.

## 4. VFX (Niagara; existing kit meshes `SM_FX_Puff_Light`, `SM_FX_Puff`, `SM_FX_Streak`, `SM_FX_Streak_Ink`)

Every effect uses the two-tone rule from `NS_SuitPuff`: light puffs for space and slate puffs for the cream hull. All
are lit, never emissive; nothing is a signal.

| System | Where, when | Look | Lifetime and cap |
| --- | --- | --- | --- |
| `NS_GibbyJet` | One component per nozzle socket, active while its pair's bit is set | **Onset:** a burst of 3 puffs. **Steady:** 18 per s, 80 % `SM_FX_Puff_Light`, 20 % `SM_FX_Puff`, 240 cm/s along +X in a 10 deg cone, drag 4, scale 0.08 to 0.35 then to 0, spin 90 deg/s. The plume is about 50 cm long: short and white, "fwip" | Life 0.25 s; max 6 per nozzle |
| Sputter (the same system, `User.Thin` = 1) | While the suit is in Sputter | Each on-pulse is a burst of 2 puffs at scale 0.2 and 1 `SM_FX_Puff` (slate) at scale 0.25, with no steady stream. The off-pulse shows nothing. It reads as "coughing" | Life 0.2 s; max 3 per nozzle |
| `NS_GibbyJetCutOut` | One shot at `Jet_Down_L` and `Jet_Down_R` when the jets cut out on unclip | **Cough:** 4 `SM_FX_Puff` (slate) at 150 cm/s, scale 0.3. **Then a wisp:** 6 small `SM_FX_Puff` at scale 0.15, drifting at 30 cm/s with a slow curl (spin 40 deg/s), fading over 1.5 s. A sad little smoke ring | Cap 10 |
| Empty | Click only (sound), no VFX | | |

- **Budget with 4 players:** at most 6 nozzles fire at once on one suit (three axes), so 36 mesh particles a suit and
  about 150 in a full crew. No lights, no translucency.
- The **wearer** sees nothing behind them. The Fwd nozzles' puffs may show at the edge of their view when they brake,
  which is good feedback; keep them.

## 5. Sounds (procedural in `Tools/Audio/synth_sfx.py`; rows in `Art/Audio/README.md`; `/Game/Audio/SFX/`)

All of these are realistic to synthesise here. The only placeholder left is Gibby's PA voice, which stays text (open
question 14).

| File | Cue | Recipe | Length, loop |
| --- | --- | --- | --- |
| `SFX_JetFwipLoop` | Any nozzle firing; one per suit. Volume +3 dB and pitch +5 % per extra firing direction | Soft breathy hiss: `bp(noise, 2,500 Hz, wide)` with a 7 Hz flutter of +-15 % amplitude, low-passed at 6 kHz; seamless loop | 0.5 s, loop |
| `SFX_JetFwipStart_01..03` | On each bit's rising edge (a direction starts) | A short "fwip": noise burst through a band-pass sweeping 1.2 to 3.5 kHz over 60 ms, `env_perc` 2 ms / 90 ms; three takes | 0.12 s |
| `SFX_JetSputter` | Each sputter on-pulse | A "pft": `burst` with a pitch-dropping band-pass (2 kHz to 700 Hz), a tiny `thump(120 Hz)` | 0.15 s |
| `SFX_JetCutOut` | Jets cut out on unclip | A cough (two noise bursts 80 ms apart), then a sad descending whistle: a sine 1,200 to 380 Hz over 0.9 s, 5 Hz vibrato, fading | 1.2 s |
| `SFX_JetEmptyClick` | Jets pressed on an empty tank | Two dry valve clicks (`click(3 kHz)`, 110 ms apart) and a faint hiss tail of 50 ms | 0.3 s |
| `SFX_JetHoldOn` / `SFX_JetHoldOff` | The hold toggles | "Ding-ding": two `ping`s a major third apart, up for on (E6 to G#6) and down for off | 0.45 s each |
| `SFX_JetLowBeep` | Every 2 s while Low (25 %); code times it | One soft round beep, an 880 Hz sine with a 2nd harmonic at -18 dB, 120 ms | 0.15 s |
| `SFX_ValveHissLoop` | While the valve fills | A brighter, steadier hiss than the jets: `hp(noise, 2 kHz)`, a gentle 0.5 Hz swell | 1.0 s, loop |
| `SFX_ValveDialTick` | Every 10 % filled | A small tick, `click(4 kHz)`, quiet | 0.05 s |
| Full | Tank full at the valve or the locker | Reuse `SFX_FullDing` | |

**Mix:**
- The wearer hears their own jets 2D at -6 dB, low-passed at 3 kHz ("through the helmet").
- Other players hear them 3D on ATT_SFX_Small.
- The low beep and the hold ding are 2D for the wearer and quiet 3D for the others.

## 6. What the code must expose (gameplay-coder / physics-netcode)

- **Socket names:** the eight `Jet_*` above. The bit-to-socket table goes in one place in code, from the table in
  section 1:

  | Bit | Sockets |
  | --- | --- |
  | 0, PushForward | Aft_L, Aft_R |
  | 1, PushBack | Fwd_L, Fwd_R |
  | 2, PushRight | Aft_L, Fwd_L |
  | 3, PushLeft | Aft_R, Fwd_R |
  | 4, PushUp | Down_L, Down_R |
  | 5, PushDown | Up_L, Up_R |

  A socket is active if any of its bits is set.
- **The mask is already there:** `GetEvaJetFiringMask()` gives bits 0-5 on every machine, and bit 6 is the hold.
  **Ask: bit 7 = Sputter state for proxies,** so other players see the thin, coughing look. Today proxies only see the
  mask flicker, which depends on update rate.
- **Events (cosmetic, every machine):**
  - **CutOut:** `GetEvaJetState` leaves a live state because of the unclip. Not on an empty tank, which goes through
    Sputter.
  - **HoldChanged** (bit 6 edge).
  - **LowBeep timer:** while Low.
  - **EmptyPress:** owner only; others hear nothing.
- **Valve:**
  - Move `MovingMesh` to `SM_JetValve_Knob` at socket `Knob`; it already turns a quarter about +Z.
  - `BaseMesh` becomes `SM_JetValve_Base`.
  - Drop the TextRender label: the plaque is on the mesh.
  - Hiss loop while held, a tick every 10 %, `SFX_FullDing` at full.

## 7. Renders for review

- The backpack on the suit, from behind, the side and three-quarter, with all 8 nozzle sockets drawn as arrows.
- The same at 10 m against Deep Space and against the cream hull.
- `NS_GibbyJet` firing forward, strafe right, up, and sputter; the cut-out.
- The valve head-on at 0.8 m and on the wall beside the CYCLE panel.
- Every render also in `_Gray`.

## Review 1: renders 55 and 56, in-game shots `Saved/Shots/F6e3/` (art-director, 24 Dec 2026)

**Verdict: pass with five fixes (J1 to J5).** The pack reads at once from the door: the orange cowl and the decal, the
chrome bottles, the orange fins, and the nozzles at the corners. Each player's suit colour still shows. The valve is a
proper 60s hose bib, and the stowed pack in the locker is a nice touch.

**Departures, all accepted:**
- the cowl at 40 x 22;
- the nozzles moved onto real surfaces;
- the Ink outline on the decal rocket (it helps the read);
- the dial at r 4.2, Y +5.3;
- the locker suit carrying a stowed pack.

### Fixes

| # | What | Exact change | Who |
| --- | --- | --- | --- |
| J1 | **The steady puffs read small and grey from behind** | `NS_GibbyJet` steady: spawn **24 per s** (was 18), max **8 per nozzle**, scale **0.12 to 0.55** then to 0 (was 0.08 to 0.35), life **0.30 s**, speed 220 cm/s. Mix **90 % `SM_FX_Puff_Light`, 10 % `SM_FX_Puff`** (was 80/20): the grey came from the slate share. Add **1 `SM_FX_Streak` per nozzle every 0.15 s** (life 0.12 s, 380 cm/s), so the direction reads. Onset burst: 4 puffs at scale 0.4. The cap is still 8 a nozzle, about 48 a suit | pipeline-artist (Niagara builder) |
| J2 | **The sputter cough barely shows** (3 particles, scale 0.15-0.18, 0.2 s) | Per on-pulse: **4 `SM_FX_Puff_Light` at scale 0.35 and 2 `SM_FX_Puff_Ink` at scale 0.30** (the dark puffs say "something's wrong"), speed 160 cm/s, life **0.35 s**, plus 1 streak. Max 6 per nozzle | pipeline-artist |
| J3 | **The cut-out wisp is lost on space** | Cough: **6 `SM_FX_Puff` at scale 0.45**, 150 cm/s, life 0.4 s. Wisp: **8 puffs (70 % `_Light`, 30 % slate), scale 0.25 growing to 0.45**, 25 cm/s, curl 40 deg/s, life **2.0 s**. Cap 14 | pipeline-artist |
| J4 | **The wearer never sees their own braking puffs** | It matters: overshoot is the core comedy, and the brake should be seen as well as heard. Re-aim **`Jet_Fwd_L` and `Jet_Fwd_R` to 30 deg outward** (was 45) and **10 deg down**, so the plume runs forward into the edge of the view. The thrust is code-side, so this is cosmetic. For the owner only, `NS_GibbyJet` on the Fwd sockets uses **life 0.45 s**, which carries the puffs about 1 m ahead. Check in the wearer view with S held: 2-4 puffs at the left and right edges of the frame, never over the centre | pipeline-artist (sockets, owner-life parameter); editor-operator (the wearer-view shot) |
| J5 | **The stencil reads thin; the valve plaque is missing in game** | Stencil: **cap 1.8 bold**, plate 16 x 3.6. Valve: in both in-game shots (`valve_cycle`, `valve_cargo`) the **JET TOP-UP plaque does not show** (the render has it). editor-operator first checks the placed actor's rotation and that the plaque's material slot is set. If the mesh lost it, pipeline-artist re-exports with the plaque 2 mm proud on +Z | editor-operator, then pipeline-artist |

**Re-shoot after the fixes:** `pack_W`, `pack_D`, `cough8`, `cutout`, the wearer with S held, and both valve shots.

## Review 2 (r4 shots, 6b6f681)

**Verdict: PASS.** F6e-3 art is signed off. No blocking fixes.

| # | Check | Result |
| --- | --- | --- |
| J1 | Steady puffs (`pack_W_back`) | Pass. Light puffs read white against space, with direction, and stay off the pack |
| J2 | Sputter cough (`r2_cough8c1`) | Pass. Small, but it reads alongside the sputter sound. The Ink puffs are only seen up close; that is fine |
| J3 | Cut-out (`cutout_side`) | Pass. The slate wisp shows under the pack without hiding the suit |
| J4 | Wearer brake puffs (`wearer_S`) | Pass, done instead as camera-space puffs. Two puffs sit at the left and right thirds, clear of the centre and the HUD. This replaces the socket re-aim; the Fwd sockets stay as built |
| J5 | Stencil (`r2_stencil`) | Pass. The condensed cap 1.8 bold "TETHERED USE ONLY" reads at arm's length, and the red triangle leads. The plate stays at 16 cm |
| J5 | Valve plaque (`valve_after25`) | Pass. JET TOP-UP shows, the hazard frame and the HiVis wheel read, and it sits flush in the curved wall |
| - | Pack fit (`fit_*`, `pack_S/Shift_side`) | Pass. Flush to the back at float and at stand, with no gap or clipping in side view |

Nits, not blocking, for a later pass:
- From the back the "GIBBY JETS" badge is small. Leave it as it is.
- The debug-text overlay is in several shots. It must be off in any marketing capture.
