# Art brief: stage 17 V5, vitals and death (look and sound)

**From:** art-director, 25 Dec 2026. **Status:** brief; nothing built. Branch `claude/vitals-v5`.
**For:**
- pipeline-artist: meshes, HUD textures, Niagara, sounds;
- gameplay-coder: HUD drawing and the cue hooks (section 7);
- physics-netcode: the limp and carry poses (section 5).

**Spec:** `Docs/Vitals_Plan.md`: "V5: look and sound", and the "as built" notes for V2, V3 and V4. Mechanics:
`Docs/Mechanics.md`, "Crew vitals (stage 17 V1 to V4)".
**Style:** `Docs/ArtStyle.md`. There are **no new palette cells**; all 32 are full. Fonts and HUD rules come from
`Docs/UI_Plan.md` (Righteous and Nunito, the quiet-HUD budget).
**Golden assets:**
- `SM_Float_Bubble` (stage 11), for the crew hood;
- the Gibby Jets backpack, decals and valve (`Brief_F6e_GibbyJets.md`), for the canister and rack;
- the helmet view v3 frame (`HelmetView_v3_Frame.png`), for the screen edges;
- the LIFE RING station, the rack's neighbour.

## 0. The calls [Claude, 25 Dec 2026] (Jake is away; any can be overruled)

1. **The tone is airline customer care, never medical or gory.** There is no blood, no choking and no skulls. A blackout
   is a TV going off the air, and death is a halo plus a polite form letter. The joke is Gopher Spacelines treating a
   death as a paperwork matter.
2. **One screen edge per vital, each told apart by shape and colour:**
   - **Warmth** is frost crystals creeping in from the corners;
   - **Air** is a grey tunnel closing in;
   - **Health** is a red pulse at the edges.

   Only Health uses red on screen, because hurt is danger. The AIR row text still blinks red when low, as built.
3. **A blackout is a CRT switching off.** The picture collapses to a line and then a dot. Then comes a dim "PLEASE STAND
   BY" test card, 90 % dark (the V2 call), with the clock on it. Waking is the switch back on.
4. **Others can tell blacked out from dead at a glance:**
   - **Blacked out** (can be saved) shows cartoon stars circling the head.
   - **Dead** shows a halo.

   Both are seen on every machine.
5. **The halo is the one emissive item here.** It is a signal: it means "recover this body, it halves the fee". It uses
   `Starlight_Glow` on `MI_Palette_Sign`, a neutral lit face, never a reserved colour. The stars are lit, not emissive.
6. **The crew economy hood is a cheap clear bag, not a helmet.** It is a lumpy faceted bag with a drawstring and a
   twist-tie. Shapes stay distinct: the passenger bubble is a round ball with a knot, and the crew helmet is an egg with
   ear discs. The bag never pulls in against the face (rule 1).
7. **The canister is a 60s soda siphon,** chrome with a cream label. The placeholder's red cap goes: red means danger,
   and the use end is a Hi-Vis grip.
8. **The rack is safety kit, so it looks trustworthy** (the stage 11 rule). The gag is an empty third bay with a taped
   card, "BAY 3: BUDGET CUT", which is not a working part.
9. **Gibby's PA stays a chime plus a subtitle** (open question 14). The death and crew-lost moments get short musical
   stings: a three-note muted trombone and an airline jingle that goes flat.
10. **The heckle marker is a Signal Blue diamond with an Ink "!"**: information, in the paired shape. The spec's "Gibby-blue" is
    Signal Blue.
11. **Body lines stay text.** The toe tag is a Could, and there is no face change (there is no face rig yet).

## 1. Screen edges (owner only; gameplay-coder draws them, pipeline-artist makes the textures)

The edges are canvas overlays drawn under the HUD text and over the helmet frame. Textures are 1024 x 576 with alpha,
made by a Python and Pillow script, `Art/UI/HUD/build_vitals_hud.py`, and imported to `/Game/UI/HUD/`. Each texture is
one full-screen sheet; the code scales its alpha and inset by `t = (30 - value) / 30`, clamped 0-1, so the effect starts
at 30 and is full at 0.

| Texture | Vital | Look | At t = 1 | Motion |
| --- | --- | --- | --- | --- |
| `T_HUD_Edge_Frost` | Warmth < 30 | Separate Starlight six-point flakes, 8-40 px, on an `EarthSky` film at 35 % alpha. The edge is jagged and the cleared middle is round, never star-shaped (the EVA frost rule). Thickest in the corners | Reaches 28 % in from the corners and 12 % in from the mid-edges | It grows by `t`, with no pulse. The hood or helmet glint stays on top |
| `T_HUD_Edge_Tunnel` | Air < 30 | A soft radial vignette, `PanelSlate` to `Ink`, opaque at the rim. The inner radius sets the tunnel | The clear oval shrinks to 45 % of the screen height | A slow breathing pulse, plus or minus 3 % radius at 0.5 Hz (with the breath sound) |
| `T_HUD_Edge_Pulse` | Health < 30, and any Health hit | A `HazardRed` band 6 % deep along all four edges, feathered inward, with three small Hazard Red triangles at the top and bottom edge centres (never colour alone) | 60 % alpha | It pulses with the heartbeat (section 6); on a hit, one flash at 80 % that fades in 0.4 s |

- **Two at once.** Frost and tunnel stack, with the tunnel under the frost. The red pulse always draws last.
- **Reduced motion.** The "Reduced motion and blur" option turns the tunnel and red pulses steady, at the mean alpha.
- **Never over the pilot instruments:** in the pilot seat, cap every edge at half of `t`. The scope, the course ball,
  the threat bar and the CREW OUT bar must stay readable.
- **Grey test:** at full Air tunnel the centre third still reads, so a player in a dark hold can still find the door.

## 2. Blackout, waking and woozy (owner screen; gameplay-coder)

| Moment | Look | Time |
| --- | --- | --- |
| **Going under** | A CRT switch-off. The picture squeezes to a horizontal Starlight line (full width, 4 px), the line shrinks to a centre dot, and the dot fades | 0.5 s (0.2 s squeeze, 0.2 s line, 0.1 s dot) |
| **Blacked out** | The world at **10 %** under an `Ink` sheet at 90 % (as built). On it is the test card `T_HUD_StandBy` (512 x 288, centred, 40 % alpha): a round G badge in a circle of `PanelSlate` and `HullCream` bars, with **PLEASE STAND BY** (Righteous) under it. Under the card is `BLACKED OUT 0:12` (Nunito ExtraBold, Starlight), and under that the small line `A crewmate is on the way. Probably.` (Nunito, 60 % alpha) | Until waking or death |
| **Clock stopped** (being rescued) | The clock turns `GoGreen` with a small check, and the small line reads `Rescue in progress. Hold still.` | While stopped |
| **Waking** | A CRT switch-on: a dot, then a line, then the picture expands, over-bright for 0.15 s (+15 % exposure, then back) | 0.4 s, then the 2 s stand-up |
| **Woozy** (3 s) | A soft `Ink` vignette at 25 %; the HUD row adds `WOOZY` (Nunito, dim white). Camera roll of plus or minus 2 deg at 0.5 Hz, off under reduced shake. No double vision and no blur | 3 s, then out over 0.5 s |

`T_HUD_StandBy` is built by the same script. It shows the G badge and never Gibby's face.

## 3. The HUD and cards (gameplay-coder restyles; pipeline-artist makes the textures)

These all keep their places from `UI_Plan.md` and the built V1-V4 layout. Fonts are Righteous for stamps, headers and
cards, and Nunito ExtraBold for lines.

| Piece | Restyle |
| --- | --- |
| **Vitals row** (`AIR 2:41 \| hold vented`, `COLD 55`, `HURT 80`) | Keep the built text and the red 2 Hz blink. **Add** a small `HazardRed` triangle in front of a section when it blinks or is solid red (never colour alone). Glyphs from `Art/UI/Icons/`, 16 px, drawn in the text colour: `T_Icon_Vital_Air` (a bubble), `T_Icon_Vital_Cold` (a six-point flake) and `T_Icon_Vital_Hurt` (a sticking plaster, **never a red cross**, which is a protected emblem). Glyphs are Should; the triangle is Must |
| **Deceased banner** | A small condolence card, top centre: a `HullCream` panel with a 2 px Ink border and the round G badge on the left. The line is `You are deceased. Gibby is sorry for your loss.` (Nunito, Ink), with **With Our Sympathies** above it (Righteous, small, Ink). Texture `T_HUD_CondolenceCard` (9-slice) |
| **Watching line** | The built text. The `WATCHING:` label is in Righteous; the key caps stay Hi-Vis as everywhere else |
| **Heckle marker** (`AHecklePingMarker`, every machine) | A `SignalBlue` diamond, 40 px at any distance, with an Ink "!". It pops in at 130 % and settles to 100 % in 0.15 s, bobs 4 px at 2 Hz for 3 s, and fades out in the last 0.3 s. The label `Kit says: look!` sits under it (Nunito, white on a dark pill). Texture `T_HUD_HeckleDiamond`. Its sound is in section 6 |
| **CREW LOST card** (3 s) | The world dims to 70 % behind an Ink sheet. A memo card in the centre: a `HullCream` body, a `ShuttleOrange` top band with the G badge and **INTEROFFICE MEMO** (Righteous, cream), then a `HazardRed` triangle and **CREW LOST** (Righteous, Ink, big). Under them is the built where-line (Nunito, Ink). Footer: `Please do not reply to this memo.` (small). Texture `T_HUD_MemoCard` (9-slice) |
| **TOTAL LOSS stamp** (results) | A rubber stamp turned -8 deg: a `HazardRed` double border and **TOTAL LOSS** in Righteous with a small triangle on its left. Ink voids come from one shared grunge mask, `T_UI_StampGrunge` (also allowed for later stamps). It slams with the built `SFX_StampSlam`. TOWED or BERTH REFUSED stack above it in their built colours |
| **CREW row** (results) | `Crew: X of N reported for duty` as built. Per death line, a small glyph in front: a Starlight **halo ring** (dead). `body recovered` gets a `GoGreen` check; `not recovered` gets a `HazardRed` triangle. Glyph `T_Icon_Halo` |

## 4. Meshes (pipeline-artist; `Art/FirstPlayable/build_vitals.py`; `/Game/Art/FirstPlayable/Meshes`)

### 4a. `SM_Body_Halo` (Must)

| Part | Build (cm; pivot at the ring's centre, +Z up) | Swatch |
| --- | --- | --- |
| Ring | A flat torus, r 14 by tube r 1.6, 20 x 6 segments, its top face bevelled | `Starlight_Glow` on `MI_Palette_Sign` |

- **Attach** 26 cm above the `head` bone, in world space, so it doesn't follow a flopping head.
- **Motion:** it tilts 12 deg and bobs plus or minus 2 cm at 0.5 Hz (material or component offset; no physics).
- **Visibility:** every machine, from the replicated `EVitalState` Dead, until MissionStart. The dead owner sees it in
  the deceased cam and when watching `YOUR REMAINS`. It hides when the body is carried, on the carrier's machine only
  (the carrier view rule).
- **Tris:** 240. **Collision:** none.
- **Grey test:** on Deep Space and on Hull Cream (a lit Starlight face reads above cream, 245 against 235 in grey).
  If it doesn't separate on cream, add a 0.6 cm `Ink` underside rim.

### 4b. `SM_FX_DizzyStar` (Should) and `NS_DizzyStars`

- **Star:** a four-point Starlight star, 7 cm, 2 cm thick, faceted, on `MI_Palette` and unlit by emissive. 40 tris.
- **Effect:** 3 stars orbit at r 18 cm, 22 cm above the head, at 1 rev/s, each bobbing 2 cm. It runs while Blacked out
  and through woozy, on every machine, and stops on death (the halo replaces it).
- **Cap:** 3 mesh particles per body.

### 4c. `SM_Float_Hood_Crew` (Must): the crew economy hood

| Part | Build (cm; pivot as `SM_Float_Bubble`, at `HelmetSocket`) | Swatch |
| --- | --- | --- |
| Bag | A lumpy tall bag, 40 W x 34 D x 46 H, deliberately coarse: 10 x 6 segments, with three pinched creases at the sides. It sits over the head and narrows at the neck | Slot 1, `M_Windshield_Glass` (glint strips by vertex alpha) |
| Band | A printed band round its widest part, 4 tall: **ECONOMY · ONE SIZE** (Nunito Black, cap 1.6, Ink) on `HullCream` | `HullCream`, Ink |
| Drawstring | A cinch at the neck, r 11 x 1.2, with two dangling cord ends 8 long | `Ink` |
| Twist-tie | At the crown, a tuft of bag twisted shut by a `ShuttleOrange` tie 6 long, bent over | glass, `ShuttleOrange` |

- **Silhouette test** (outside, at 10 m), three shapes that must not be confused:
  - crew suit helmet: an egg with ear discs;
  - passenger bubble: a ball with a knot;
  - crew hood: a tall bag with a tuft.
- **Use:** shown instead of `SM_Float_Bubble` for crew with `TTMShipAir::HasEconomyHood` (a blowout ejection);
  passengers keep the bubble. The float ring is unchanged. It is owner-no-see, like the bubble.
- **Tris:** 700. **Collision:** none. One mesh only; it never deflates or pulls in (call 1).

### 4d. `SM_AirCanister` and `SM_AirCanister_EmptyTag` (Must)

The frame is +X along the bottle toward the nozzle, with the pivot at the centre of mass.

| Part | Build (cm) | Swatch |
| --- | --- | --- |
| Body | A soda siphon: a cylinder r 6 x 38, a domed base, and its shoulder rounded into the head. 16 segments | `ChromeTrim` |
| Label | A band 14 tall round the body: **SPARE AIR** (Righteous, cap 3, Ink), the round G badge, and `Fresh from Earth! Shake well.` (Nunito, cap 1) | `HullCream`, Ink |
| Head | A siphon head 10 long with a lever trigger on top: the grip sleeve | head `PanelSlate`, lever `HiVisYellow` (the use end, at 1.5x) |
| Nozzle | A short chrome spout, angled 20 deg down | `ChromeTrim` |
| Foot ring | A rubber foot band, 2 tall | `CabinTeal` |

- **Sockets:** `Grip` (the hand, on the head), `Nozzle` (+X out, for the hiss puff) and `Tag` (the hanging tag's
  hinge, under the head).
- **Empty:** `SM_AirCanister_EmptyTag`, a `Starlight` paper luggage tag 7 x 4 on a string, reading **EMPTY** in Ink. It
  hangs at `Tag` and swings, so the silhouette changes as well as the text. Code shows it from the replicated Empty
  state. The body never changes colour.
- **Tris:** 900 plus 60 for the tag. **Collision:** a capsule r 6.5 x 50 (physics-friendly, as the tools are).
- **Grey test:** chrome on the slate rack, the yellow lever reading at 3 m.

### 4e. `SM_SpareAirRack` (Must)

| Part | Build (cm; pivot = the back plate's back centre, +X out of the wall, +Z up) | Swatch |
| --- | --- | --- |
| Back plate | 70 W x 72 H x 3, its corners rounded r 6 | `PanelSlate` |
| Bays | **Three** bay outlines painted on the plate, in the shadow-board halo: `HullCream` canister shapes. Two have chrome spring clips (a pair of C-loops r 7 at Z +-12) | `HullCream`, `ChromeTrim` |
| Placard | A header plate 60 x 12: **SPARE AIR** (Righteous, cap 6, Ink), `Two per flight. Breathe responsibly.` (Nunito, cap 1.6) | `HullCream`, Ink |
| Bay 3 | No clips. A taped card 14 x 9: **BAY 3: BUDGET CUT** (Ink on Starlight, two strips of tape) | `Starlight`, tape `HullCream` |

- **Sockets:** `Bay_0`, `Bay_1` (+X out, the canister's `Grip` up). These are the code's two bays; bay 3 is decoration.
- **Tris:** 1,000. **Collision:** a box on the plate only.
- **Placement** stays editor-operator's: the V2.7 spot beside the LIFE RING station.

### 4f. `SM_Body_ToeTag` (Could)

A `Starlight` luggage tag 8 x 5 on the right boot: **CREW · RETURN TO DEPOT** and the G badge. It shows with the halo.
60 tris. Drop it if time is short.

## 5. Poses (physics-netcode; the physics asset and the carry attach. editor-operator wires any ABP change)

| Pose | Call |
| --- | --- |
| **Limp, inside** | Asleep, never broken. Tighten the Manny physics asset: knees and elbows bend one way only (0 to 120 deg), the neck plus or minus 30 deg, the spine plus or minus 20 deg a joint. Angular damping is high enough that the body settles in under 1 s and lies like a laundry sack, with no twitching. It still slides with ship jolts, as built |
| **Limp, outside** | Zero-g float: the arms drift up about 30 deg from the sides and the knees bend a little (a pose blended at 0.7 under the ragdoll, or the physics asset's drive targets). Any spin is capped at 20 deg/s. A slow drift, never a tumble |
| **Carried** | A fireman's carry over the carrier's shoulder: pelvis on the shoulder, head behind the carrier. The pelvis is kinematic on the attach; the arms and lower legs simulate with high damping, so they dangle and swing with the walk. That flop is the comedy. Hidden on the carrier's own machine, as built |
| **Tossed** | The built toss. Limbs stay inside the inside-limits above |

Test: the limp body at rest in the hold, outside drifting, and carried, from a second player's view, each also in grey.
No limb should pass through the torso, and the body should not jitter at rest on a client.

## 6. Sounds (procedural in `Tools/Audio/synth_sfx.py`; rows in `Art/Audio/README.md`; `/Game/Audio/SFX/`)

| File | Cue | Recipe | Length, loop |
| --- | --- | --- | --- |
| `SFX_BreathLoop` | Owner, suited on the tank in bad air (dim row), or Air under 30 | Helmet breath: in, `bp(noise, 900 Hz)` swelling over 1.2 s; out, `bp(noise, 600 Hz)` over 1.8 s; a 0.6 s gap. Under 30 the code plays it at pitch and rate x1.4 | 3.6 s, loop |
| `SFX_ColdChatter` | Owner, Warmth under 30 | Teeth chatter: `click(2.5 kHz)` at 14 Hz in bursts of 0.4 s, 0.3 s apart; volume rises with `t` | 1.4 s, loop |
| `SFX_HeartbeatLubDub` | One beat; **code times it** | `thump(55 Hz)` 60 ms, then 140 ms later a softer `thump(48 Hz)`, through a 400 Hz low-pass | 0.4 s, one-shot |
| `SFX_BlackoutDown` | Going under (owner) | A TV switch-off: a high whine dropping 6 kHz to 200 Hz in 0.4 s, a soft "bwomp" `thump(70 Hz)` and a click | 0.6 s |
| `SFX_WakeUp` | Waking (owner 2D, others 3D Small) | A TV switch-on (rising whine 200 Hz to 4 kHz, 0.25 s), then a cartoon gasp: a noise burst through a band-pass 500 to 1,800 Hz | 0.8 s |
| `SFX_CanisterHissLoop` | While the 2 s canister hold runs (3D Small) | A soda-siphon hiss: `hp(noise, 3 kHz)` with a fizz of random clicks at 40 per s | 1.0 s, loop |
| `SFX_CanisterPop` | Canister used (3D Small); then `SFX_WakeUp` plays for the woken | A siphon "pssht" and a cork "pok": `burst` then `thump(300 Hz)` 8 ms | 0.4 s |
| `SFX_DeathSting` | A death (owner 2D; others within 10 m 3D Medium) | A muted trombone, three descending notes (G4, F#4, F4), then a long wobbling E4 at 5 Hz vibrato. Built from a saw through a 1.2 kHz low-pass with a "wah" filter sweep | 2.2 s |
| `SFX_HaloChime` | The halo appears (3D Small) | A tiny harp glissando up an octave: 8 plucked sines, 40 ms apart | 0.6 s |
| `SFX_HeckleBoop` | A heckle ping (3D at the marker, Small) | A soft "boop": a sine 660 to 520 Hz, `env_perc` 5 ms / 180 ms, with a 2nd harmonic at -12 dB | 0.25 s |
| `SFX_CrewLostSting` | The CREW LOST card (2D, everyone) | A four-note airline jingle on vibraphone (C5, E5, G5, C6) whose last note sags a semitone flat and fades, under a soft organ chord | 2.8 s |
| PA | Death: "Gopher Spacelines regrets to announce a sudden vacancy in the crew." | Reuse `SFX_PAChime` and the subtitle (open question 14). Plays **after** `SFX_DeathSting` ends, ship-wide | |
| Empty canister press | | Reuse `SFX_JetEmptyClick` | |

**Heartbeat timing (code):**
- Owner 2D: at 80 bpm when any vital is under 30, rising to 110 bpm at 10. While blacked out it falls from 70 to 40 bpm
  as the clock runs out, and it stops at death (the sting follows).
- Others hear it 3D on a new attenuation, `ATT_SFX_Heartbeat`: full at 0, silent at **300 cm**, so only someone near
  hears it. It plays from the replicated `EVitalState` (Low or Blacked out), at a fixed 90 bpm for Low and 50 bpm for
  Blacked out, because other machines don't have the values.

**Mix:**
- Owner sounds are 2D at -6 dB with a 3 kHz low-pass while suited ("through the helmet"), as for the jets.
- While blacked out, **`SMX_Blackout`** low-passes every other sound to 800 Hz at -8 dB for the owner. The muffle was
  never built in V2 and is Should here.
- No one-shot replays for a late joiner. Stings, the chime and the halo chime fire only on a state change seen live,
  not on the first replicated read (the known PA replay bug in `Mechanics.md`).

## 7. What the code must expose (gameplay-coder; physics-netcode for section 5)

- **Owner, per frame:** the Air, Warmth and Health values (already owner-replicated) feed `t` for the edges; a Health
  hit event drives the red flash.
- **Every machine:** `EVitalState` (Fine, Low, Blacked out, Dead), the wake phase and the clock-stopped flag, all
  already in `FCrewVitalsPublicNet`, drive the stars, the halo, the remote heartbeat and the woozy look.
- **Cosmetic events** (local, keyed to state edges, with no replay on the first read):
  - BlackoutBegin: CRT off, `SFX_BlackoutDown`, `SMX_Blackout` on;
  - WakeBegin: CRT on, `SFX_WakeUp`;
  - Died: `SFX_DeathSting`, halo, then the PA;
  - CanisterUseBegin, CanisterUseEnd: hiss, pop and a `NS_SuitPuff` burst at `Nozzle`;
  - HecklePing (exists): marker and boop;
  - CrewLostBegin (exists): card and sting.
- **Meshes looked up by name**, with an engine-shape fallback if missing: `SM_Body_Halo`, `SM_FX_DizzyStar`,
  `SM_Float_Hood_Crew`, `SM_AirCanister`, `SM_AirCanister_EmptyTag`, `SM_SpareAirRack` (sockets `Bay_0`, `Bay_1`).
- **Cook:** `/Game/UI/HUD/` must be added to `DirectoriesToAlwaysCook` if it isn't covered. `/Game/Audio` and
  `/Game/Art/FirstPlayable` already are.
- **Debug:** `VitalsSet` already drives every edge. Add `VitalsFX <frost|tunnel|pulse|standby|woozy> <0-1>` (not in
  Shipping) so editor-operator can shoot each state without draining.

## 8. Build order and scope

| # | What | Owner | Priority |
| --- | --- | --- | --- |
| 1 | Three edge textures, the stand-by card, the condolence and memo cards, the heckle diamond, the stamp grunge | pipeline-artist | Must |
| 2 | Halo, hood, canister with tag, rack | pipeline-artist | Must |
| 3 | The sounds in section 6, plus `ATT_SFX_Heartbeat` and `SMX_Blackout` | pipeline-artist | Must; `SMX_Blackout` Should |
| 4 | HUD: edges, CRT off and on, the stand-by screen, woozy, cards, stamp, row triangle, events | gameplay-coder | Must; row glyphs Should |
| 5 | Limp, float and carry poses | physics-netcode | Must for limp and carry; float Should |
| 6 | Dizzy stars | pipeline-artist, gameplay-coder | Should |
| 7 | Toe tag | pipeline-artist | Could |

**Out of scope:** a face rig or eye changes, a recorded Gibby voice, a death animation (bodies go straight to the
ragdoll), new palette cells, and blood or injury decals of any kind.

## 9. Shots for review (editor-operator; 2P PIE, listen server and a client)

1. Each edge at values 25 and 5: frost, tunnel, pulse, and frost with tunnel together. Also seated in the pilot seat
   (the instruments must stay readable). Every shot also in grey.
2. The blackout: mid-collapse (the line), the stand-by card, the green rescue clock, and the waking over-bright frame.
3. A blacked-out body with stars, and a dead body with the halo, from the other player's machine, inside on cream and
   outside on space.
4. The crew hood beside a passenger bubble and a suited crew member, outside at 10 m (the silhouette test).
5. The canister full and empty in hand at arm's length; the rack on the hold wall at 3 m with the LIFE RING in frame.
6. The heckle marker at 5 m and 20 m; the condolence banner; the CREW LOST card; the results with TOTAL LOSS and the
   CREW row.
7. Carried and limp poses from the second player.
8. A sound check: the heartbeat heard by the near player only (`au.Debug.ListWaves` on both machines at 2 m and 5 m),
   and no sting replays for a late joiner.
