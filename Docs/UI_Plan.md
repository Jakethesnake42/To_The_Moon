# UI plan: the manifest clipboard and the stylized HUD

Owner: main session (plan), with game-designer rules and art-director look folded in. Status: **planned, not started**
(18 Dec 2026). Build stages U1-U4 at the end. Nothing here needs the open editor until U1's font import and U3's
wiring, so it slots in after the current editor work (passenger runs, the pilotable ship) without blocking it.

Mockups (`Docs/Art/ui_mockups.py`, each with a `_Gray` copy for the value check):

| Mockup | Shows |
| --- | --- |
| ![Clipboard](Art/UI_Clipboard_Mockup.png) `Art/UI_Clipboard_Mockup.png` | The manifest clipboard raised with M, first person, a mixed run during Boarding |
| ![Quiet](Art/UI_Quiet_Play.png) `Art/UI_Quiet_Play.png` | A typical moment under the quiet-HUD rules (section 5.0): the Next step chip and the use prompt, nothing else |
| ![Busiest](Art/UI_Quiet_Busiest.png) `Art/UI_Quiet_Busiest.png` | The most the HUD ever shows at once: a fresh Next step ticket, one message, the prompt with its hold bar, the manifest peek |
| ![Kit](Art/UI_Kit_Sheet.png) `Art/UI_Kit_Sheet.png` | A catalogue of every piece on its own (fonts, key caps, ticket, caption, tapes, strips, placard, marks). Never all on screen together |

**Revised 18 Dec 2026 after Jake's review:** the first prompts mockup put every piece on screen at once and Jake
found it cluttered ("having this many messages on screen would be very annoying to play with"). This revision adds
the **quiet HUD** rules (section 5.0): a hard budget on what can show at once, a Next step that shrinks to a chip, one
shared message slot, strips that only appear when they matter, and routine news moved onto the clipboard.

## 1. The ask

Jake, 18 Dec 2026: "make plans to make a better UI. For example can look cooler and more immersive by having the
manifest be like a changing clipboard you can pull up by pressing M key. some of the other items can still just be
text prompts on screen but I'd like for you to stylize them more."

So two jobs:
1. **The manifest becomes a thing you hold.** Press M and your crew member lifts a Gopher Spacelines clipboard into
   view. The typed form on it lists the cargo, bags and passengers, and it changes as they change: a pencil tick draws
   in when a crate lands in the hold, a red stamp slams down when a crate is dented, a name is struck when a passenger
   is left behind.
2. **Every other on-screen line gets a 1960s airline look**, but stays where it is and stays as quick to read as
   today. The places are already fixed in `Docs/ArtStyle.md` ("HUD placement for the seated pilot"); this pass changes
   how each piece looks and moves, not where it sits.

Why it fits the pillars (`Docs/Vision.md`): the clipboard is a physical, slightly clumsy object (you can't carry a
crate and read at the same time, so you shout across the hold: "Who's got C-03?"), it is the airline's cheery
bureaucracy in your hands, and it pulls the eye off a debug-looking text stack into the world.

## 2. What is on screen today

The HUD is a C++ canvas HUD (`AToTheMoonHUD`): dark rounded panels, the engine's default font, Hi-Vis key caps. The
results screen is a code-built UMG widget (`URunResultsWidget`, already styled as a cream "Run Report").

| Piece | Where (unchanged) | Today | New look (section 5) |
| --- | --- | --- | --- |
| Next step | Top centre | Dark panel, blue diamond | **Boarding-pass ticket** |
| Gibby's PA subtitle | Top stack, under Next step | Dark panel | **TV caption** with Gibby's badge |
| Use prompt + hold bar | Under the crosshair | Dark panel, key cap, green bar | Same, tightened: key cap + **gauge bar** |
| Notice | Under the prompt (top stack while seated); **moves to the top message slot** (5.0) | Dark panel, plain text | **Teletype tape** that types on |
| Seated pilot's panel | Bottom left | Dark panel, lines of keys | **Walnut placard** with key caps |
| Held-tool strip | Bottom centre | Dark panel | **Dymo label tape** |
| Suit wrist strip (EVA) | Bottom centre, above the tool strip | Dark panel, chip | **Dymo label tape**, chip kept |
| Tool marker over a job | Over the job in the world | Hi-Vis text panel | **Dymo tag** on a string with a Hi-Vis diamond |
| Manifest (cargo, bags, passengers) | Debug lines only, top left | Plain debug text | **The M clipboard** (section 4) |
| Pre-flight checklist | Debug line, lamp panel in the ship | Plain debug text | Clipboard page 2 (the lamps stay) |
| Run results | Full screen | "Run Report" | Fonts swapped to the kit (U1); layout unchanged |
| Debug lines | Top left, not in Shipping | Plain text | **Unchanged** (they are for us, not players) |
| Mood faces, want bubbles | Over heads, in the world | Stickers | Unchanged (already in style) |

## 3. Decisions [Claude, 18 Dec 2026; change any]

1. **Fonts (answers ArtStyle open question 1).** All SIL Open Font License 1.1, so they can ship; files and licences
   in `Art/UI/Fonts/`:
   - **Righteous**: headers, signs, stamps, tab labels (the bold display face; Googie-era curves).
   - **Nunito** (ExtraBold for HUD lines, Black for key caps and Dymo letters): every line a player must read fast
     (the rounded sans).
   - **Courier Prime** (Bold): the typed form on the clipboard and the teletype notices. In-world "typed" text only.
   - **Kalam** (Bold): pencil notes in the clipboard margin. Only on paper, never on the HUD.
   Righteous + Nunito are the kit's two faces (ArtStyle "UI kit"); Courier Prime and Kalam are props' lettering, like
   a sign's stencil, and appear only on paper things.
2. **The manifest is an in-world clipboard, not a HUD panel.** A real mesh held in first person, with the form drawn
   into a render target on its paper. You can walk and look while it is up.
3. **M toggles it.** M is free today. An options toggle "Hold M to read" for players who prefer hold-to-show
   (default off).
4. **Everyone has their own clipboard**, always the same contents on every machine (built from the replicated
   manifests). Nothing about the manifest becomes clipboard-owned or droppable. The one new replicated thing is a
   cosmetic "clipboard up" flag so the others see you reading.
5. **Hands rule.** You can't raise it while your hands are full (carrying a crate or bag, carrying or leading a
   passenger, holding a tool or the hose, two-person lift). The notice says "Hands full". Grabbing something while it
   is up puts it away first. This is the co-op hook: the carrier asks the reader.
6. **Not outside the ship.** While on EVA (outside the airlock) M does nothing but a notice ("Gibby's insurance does
   not cover clipboards in vacuum"). Inside the hold-as-airlock, suited, it works.
7. **Stay on the canvas HUD.** The HUD pieces are restyled in `AToTheMoonHUD`'s draw helpers, not rebuilt in UMG. It
   is all code today, it works in every PIE window and on clients, and the restyle is shape and font work. UMG/CommonUI
   stays for menus and the results screen.
8. **Places don't move,** with one exception: notices leave the crosshair area for the top message slot (5.0).
   Everything else keeps its place from `Docs/ArtStyle.md` "HUD placement for the seated pilot";
   nothing new may cover the scope, the course ball, the threat bar or the CREW OUT bar.
9. **Reserved colours keep their meanings on paper too.** A tick is Go Green with a check shape, a forfeit or left
   behind is Hazard Red with a triangle, objectives are Signal Blue diamonds, key caps are Hi-Vis. The brand (Shuttle
   Orange, Hull Cream, Walnut, Teal, Slate) dresses everything else.
10. **Quiet HUD first (Jake, 18 Dec 2026).** Fewer things on screen beats prettier things on screen. Section 5.0 is
    the rule every other piece obeys; the styling in 5.1 only applies to what is allowed to show.

## 4. The manifest clipboard

### 4.1 Raising and lowering

| Input | While down | While up |
| --- | --- | --- |
| **M** | Raise (0.25 s lift from below, a paper rustle) | Lower (0.2 s) |
| **LMB** (Grab) | Grab, as today | Next page (a paper flip, 0.15 s) |
| **RMB** (Throw) | Throw, as today | Previous page |
| **E** (Use) | Use, as today | Lower, then Use goes through on the same press |
| Move, look, jump, crouch | As today | As today (walk speed x0.9: you're reading) |
| Esc | Menu | Lower, then the menu |

- While it is up: no crosshair, no use prompt, no tool marker; the Next step ticket, PA caption and notices still show
  (they sit above the board). A slim hint strip at the bottom centre lists the four keys for the first 3 raises of a
  session, then only while the player hasn't flipped a page yet.
- **The world blurs and dims a little behind it** (a local post-process blend, depth of field at about 60 cm plus 15 %
  darkening; off with the "Reduced motion and blur" option). It says "you're reading" without a menu.
- **Knocked out of your hands:** a hard jolt that would stumble a standing passenger (launch, a turbulence hit, an
  asteroid hit, the docking bump) lowers it with a flap sound. A small physics joke, no penalty.
- **The pilot seat:** M works seated; the board sits lower and to the left, over the pilot placard's place (the placard
  hides while it is up), never over the scope, the course ball or the threat bar. Flying keys still work: the pilot
  reads one-handed. LMB/RMB flip pages as above (they are not flying keys).
- The results screen opening lowers it.

### 4.2 Pages (index tabs on the right edge)

1. **MANIFEST** (Must). What this run carries, by run type:
   - Cargo run: `CARGO` (C-01..C-04).
   - Passenger run: `BAGS` (L-01..) then `PASSENGERS` (P-01..).
   - Mixed run: `CARGO`, `BAGS`, `PASSENGERS` (at most 3 + 4 + 4 rows; fits one page at the mockup's row height).
   Each section header has a live count on the right (`2 / 3 IN HOLD`, `3 / 4 IN RACK`, `2 / 4 BELTED`). The top
   lines give the run (`DEPOT RUN 001 · MIXED · TO GIBBY'S ORBITAL DEPOT`), the phase and the dock clock, and an
   `OPEN` / `CLOSED` stamp (Teal while Boarding is open, an Ink `CLOSED` stamp once the manifest freezes at Launch).
   The footer reads `MANIFEST 4` (ticketed passengers on a passenger or mixed run, crates on a cargo run) and a
   pencil signature: the name of the player who pressed READY, written in when they press it.
2. **CHECKLIST** (Should). The pre-flight checklist (`UPreflightChecklistComponent`): each item, its station, and a
   tick when signed. The red/green lamps in the ship stay; this is the paper copy.
3. **ORDERS** (Could). The contract: destination, pay, bonus rules in plain words, the passenger count, and one line
   of Gibby's "memo of the day" (flavour text from a list).

### 4.3 Rows and marks

A row is `[box] ID  name  where  pencil note  mood`. Everything comes from replicated state that already exists
(`FCargoManifestState`, the passenger manifest, the delivery and checklist state); no new server data.

| Thing | State | Box | "Where" | Extra |
| --- | --- | --- | --- | --- |
| Crate | Not aboard, Boarding open | Empty box | `dock` | Pencil `needs two` on a Heavy crate |
| Crate | Aboard | Green tick | `hold` | |
| Crate | Dented | (as above) | | Red `DAMAGED` stamp on the row |
| Crate | Forfeited / lost | Red triangle, row struck in red | `FORFEIT` / `OVERBOARD` | |
| Crate | Delivered (Cargo Unload) | Green tick | `pad` | Teal `DELIVERED` stamp |
| Bag | In the LUGGAGE rack | Green tick | `rack` | |
| Bag | Aboard, not in the rack | Empty box | `aisle` | Pencil `loose` |
| Bag | Forfeited / lost | As a crate | | |
| Passenger | At gate / walking | Empty box | `gate` | Pencil `slow` if dawdling |
| Passenger | Aboard standing | Empty box | `aisle` | |
| Passenger | Seated, belt open | Empty box | seat + `seat` | Pencil `belt!` |
| Passenger | Belted | Green tick | seat + `belt` | |
| Passenger | In the wrong seat | (as above) | the seat they're in | Pencil `not 3A` (their own seat) |
| Passenger | Left behind | Red triangle, struck | `LEFT BEHIND` | |
| Passenger | Ashore / outside (stages 13, 11) | Empty box | `ashore` / `OUTSIDE` | `OUTSIDE` in red |
| Passenger | Ticket verified (stage 8) | | | A small punched hole after the name |
| Passenger | Any | | | Their mood sticker at the right edge (the existing faces) |

- **Ticks have an Ink edge** so they keep their value on cream paper in grayscale (checked on the `_Gray` mockup).
- **Changes animate, the same on every machine.** A tick draws in over 0.3 s with a pencil scratch, a stamp lands in
  0.15 s with a thump, a strike draws across in 0.3 s. A row that flips back (a crate pulled out of the hold) gets an
  eraser smudge and its empty box again. Animations play only while the clipboard is up; changes that happened while
  it was down appear already drawn.
- **The stowaway clue still works.** The footer counts the ticketed passengers (`MANIFEST 4`); the souls counter over
  the inner door counts everyone aboard (`SOULS ABOARD 5`). A stowaway is never on the clipboard.

### 4.4 "The manifest changed" while it is down

When a row changes state while your clipboard is down (a tick, a stamp, a strike; not a mood change), the clipboard's
corner peeks in at the **bottom-right corner** of the screen for 3 s: a dog-eared paper corner, a pencil tick (or red
triangle for a bad change) and an `[M]` key cap. Changes inside 2 s share one peek. Off in options ("Manifest
reminders"). Hidden while seated as pilot if it would overlap the instrument row (it sits right of the fuel gauge;
the build checks it against the F4 placement rule).

### 4.5 What the others see

A crew member with the clipboard up holds it at chest height in third person, head tilted down. This uses a
replicated `bClipboardUp` on the character (owner sets it locally at once, sends a server RPC, the server replicates
it with `COND_SkipOwner`). Cosmetic only: the server never reads it. Late joiners get it with the character. Until the
alien crew mesh (CrewAnimation A5) exists, the third-person clipboard is a static mesh on the hand socket.

### 4.6 How it is built (for gameplay-coder)

- **`UManifestClipboardComponent`** on the character (new, `Source/ToTheMoon/UI/`). Local raise/lower state, the
  page index, the hands and EVA rules, the input (an `IA_Manifest` action on M, with a runtime fallback mapping like
  the EVA Brace/Reel actions until the asset exists), the replicated `bClipboardUp`, the knock-out on jolts (listens
  to the same felt-motion event that stumbles passengers).
- **The mesh:** `SM_Clipboard` (pipeline-artist; board, chrome clip with the Gibby badge, three index tabs, a paper
  quad with its own UVs), attached to the first-person camera with `FirstPersonPrimitiveType = FirstPerson` and
  `SetOnlyOwnerSee`, like the first-person arms, so it never clips into walls and uses the first-person FOV. A second
  copy for third person with `SetOwnerNoSee`. Raise/lower is a curve on the relative transform (no animation asset).
- **The paper:** a `UCanvasRenderTarget2D` (1024 x 1408) drawn in C++ with the kit fonts, on `M_ClipboardPaper`
  (Unlit, render target x `EyeAdaptationInverse` x 0.9, the CRT screen's precedent in ArtStyle), so it reads the same
  in the bright hold and the dark cabin and does not glow. Redraw only when the page's content changes (a hash of the
  rows) or an animation is running; otherwise it costs nothing.
- **Content builder:** `FManifestPage BuildManifestPage(const UObject* WorldContext)` beside today's
  `BuildManifestLine`, so the console `ManifestStatus` and the clipboard read the same data. The debug lines stay.
- **The hand:** until crew hands exist, the mockup's glove (a static mitten in the player's trim colour, suit colour
  cuff) is part of the first-person clipboard mesh.

## 5. The stylized on-screen text

### 5.0 The quiet HUD (the budget)

**In normal play the screen shows two things: the Next step chip and, when you look at something usable, the use
prompt.** Everything else stays off until it matters, then leaves on its own.

1. **Budget: at most four pieces at once,** and that is the rare worst case: the Next step (ticket or chip), one
   message, the use prompt, and one corner item (the manifest peek or a strip). If a fifth wants in, it waits.
2. **The Next step shrinks.** When the step changes, the full boarding-pass ticket shows for **6 s**, then folds into
   a one-line **chip** at the top centre: a short title and a count (`Load the crates into the hold  2/3`). The full
   wording is always at the top of the clipboard. Each step gets a short title (`NextStepShort`) beside its long text.
   Option: "Next step: Full / Chip / Off" (default Chip).
3. **One message slot, top centre, under the Next step.** Gibby's PA and notices share it; they never stack.
   Priority: danger notice, then the PA, then a normal notice. Each shows 3.5 s (danger 5 s); a newer message of the
   same or higher priority replaces the current one, lower ones queue (at most 2 waiting, older ones are dropped), and
   repeats inside 10 s are merged (`x2`). **Notices move out of the centre of the screen** to this slot, so the
   crosshair area holds only the use prompt. (While seated as pilot the slot already sits there.)
4. **Routine news is not a message.** Anything the clipboard already shows (a crate aboard, a bag racked, a passenger
   belted, a checklist item signed) does **not** send a notice: it ticks on the clipboard and triggers the small
   manifest peek in the corner (section 4.4). Only things that need action now, or cost money, become messages
   (danger, a forfeit, a fee, a timer under 30 s, a wave-off).
5. **PA lines are short and spaced.** At most one PA subtitle every 20 s outside events; flavour lines (jokes, ads)
   are audio only with no subtitle unless the "Subtitles: all PA lines" option is on (default: only lines that tell
   the crew to do something).
6. **Strips appear only when they matter.**
   - Held-tool strip: prints in for 2 s when you pick the tool up, then hides; it comes back only in the tool's last
     25 % (extinguisher time, welder cable, tape).
   - Suit wrist strip: only outside the ship, and only the reading that is getting short (tether over 70 %, puffs 2
     or fewer) or the danger state (ADRIFT). When nothing is short it is hidden.
   - Tool marker over a job: only the nearest job within 1.5 m (today's rule); just the Hi-Vis diamond, with text
     only for counts (`2/5`).
   - Pilot placard: the keys for 12 s after sitting (today's rule), then a single small plate `MANUAL` or `AUTO`
     with `[Space] leave`.
7. **The use prompt is one line:** key cap, verb, object (`[E] Lift: Heavy crate`). The hold gauge appears only while
   the key is held.
8. **Debug lines are off by default** in PIE and dev builds (`MissionHUD` turns them on). Playtest screenshots so far
   have shown the debug stack, which makes the HUD look far busier than a player will see.

### 5.1 The look of each piece

All of it draws through the HUD helpers in `ToTheMoonHUD.cpp` (`HudDrawPanel`, `HudDrawSegments`, the key caps) and
a new `FTTMUIStyle` (fonts and palette colours in one place, also read by `URunResultsWidget` and the clipboard). The
text scale rules (`PromptScaleAt1080`, `MinTextScale`) stay. Every shape below has a drop shadow (Ink, 35 %, soft) so
it reads on the cream cabin and on space.

| Piece | Shape | Type | Colours | Motion |
| --- | --- | --- | --- | --- |
| **Next step ticket** | A boarding-pass stub: Shuttle Orange stub on the left (Signal Blue diamond, "NEXT"), a perforation, two notches, a Hull Cream ticket with an Ink edge | Righteous small header (`NEXT STEP · BOARDING · DOCK CLOCK 2:14`, Teal), Nunito ExtraBold lines in Ink | Orange, Cream, Ink, Teal header, Signal Blue diamond | When the step changes, the text flickers through 2-3 split-flap frames (0.25 s, a soft clack) |
| **PA caption** | A pill-shaped TV caption bar: Ink at 88 %, Gibby's round badge on the left, a tiny speaker grille | Righteous `GIBBY ON THE PA` (Orange), Nunito Bold quote in Starlight | Ink, Orange, Starlight | Slides down 8 px and fades in (0.15 s); the grille dots pulse while the line plays |
| **Use prompt** | The current dark rounded panel, kept (it sits over the busy centre of the screen, where a dark panel reads best), Hi-Vis key cap | Nunito ExtraBold, Starlight | Ink, Hi-Vis cap | Hold bar becomes a **gauge**: a Go Green fill with ten Ink tick marks |
| **Notice** (in the message slot) | A strip of teletype tape: Starlight paper, torn zig-zag ends, a Shuttle Orange top edge | Courier Prime Bold caps, Ink | Danger notices: Hazard Red edge + red triangle | Types on at 14 characters per 0.1 s with a cursor block and a soft clatter; a danger notice shakes once |
| **Pilot placard** | A Walnut Veneer plate, chrome screws, an Ink edge | Righteous `PILOT · MANUAL` / `PILOT · AUTO`, Nunito ExtraBold engraved Starlight lines, key caps inline | Walnut, Chrome, Starlight, Hi-Vis caps | None (it's furniture) |
| **Held-tool strip** | **Dymo label tape**: coloured tape, raised Starlight capital letters with an Ink under-edge, rounded cut ends | Nunito Black caps | Panel Slate tape; Shuttle Orange tape near the end (today's amber) | The tape "prints" in from the left once (0.2 s) when the tool is picked up |
| **Wrist strip (EVA)** | Dymo tape, the player's colour chip at the left end (a Starlight square holding the suit colour) | Nunito Black caps | Teal tape; Hazard Red tape in the last 12 % or adrift (today's rule) | As the tool strip |
| **Tool marker** | A small Dymo tag hanging on an Ink string from a Hi-Vis diamond at the job point | Nunito Black caps | Slate tape | Sways a little with the felt motion |
| **Next step chip** | A small one-line ticket: orange stub with the blue diamond, cream body | Nunito ExtraBold title in Ink, count in Teal | Orange, Cream, Ink | Folds from the full ticket after 6 s (0.2 s) |
| **Clipboard hint strip** | The use-prompt panel style, a row of key caps and words | Nunito ExtraBold | Ink, Hi-Vis | Fades out after the rules in 4.1 |

Rules for the whole set:
- **Readability beats charm.** A piece is only accepted if it reads in a 960 x 540 PIE window and in the grayscale
  check, and it is no slower to read than today's panel (the art-director reviews screenshots of both).
- **Key caps are the only rounded yellow squares on the HUD** (ArtStyle's Uneasy-face rule).
- **Never colour alone.** Danger is red *and* a triangle; done is green *and* a tick.
- **Reduced motion** (one option, shared with the camera's reduced-shake option): split-flap, teletype type-on,
  print-in, caption slide and the danger shake are all skipped; text just appears.
- **Player names** keep their colour chip in front; the text is never in the player colour (ArtStyle).

## 6. Co-op and networking summary

| Piece | Runs on | Replicated |
| --- | --- | --- |
| Every HUD piece in section 5 | Each machine, from replicated state | Nothing new |
| Clipboard contents | Each machine, from the replicated manifests | Nothing new |
| Clipboard up/down, page | Owner locally | `bClipboardUp` only (cosmetic, skip owner); the page is local |
| Knock-out on a jolt | Each machine from the existing felt-motion event | Nothing new |
| Signature name in the footer | Each machine, from who pressed READY | Uses the existing READY press record (add the presser's PlayerState if it isn't stored) |

Test with 2+ players: both raise their clipboards, one loads a crate, both see the same tick draw in; one player
watches the other raise and lower it.

## 7. Build stages

| Stage | What | Owners | Size | Needs |
| --- | --- | --- | --- | --- |
| **U1. UI kit** | Import the four fonts as UFont assets (`/Game/UI/Fonts/`, runtime cache, headless commandlet), `FTTMUIStyle` (fonts + palette colours), switch the HUD and `URunResultsWidget` to the kit fonts. No new shapes yet. | pipeline-artist (import), gameplay-coder (style + switch) | S | Nothing |
| **U2. Quiet, stylized text** | Section 5.0 first (the budget, the chip, the one message slot, notice priorities, strips that hide, debug lines off by default), then 5.1: the ticket, caption, gauge, teletype tape, placard, Dymo strips and tag, the reduced-motion option, a notice tone (Normal / Danger) passed with each notice instead of parsing words | gameplay-coder; art-director review of PIE screenshots | M | U1 |
| **U3. Clipboard core** | Section 4.1, 4.2 page 1, 4.3, 4.5, 4.6: M, the mesh, the paper render target, the manifest page for cargo, passenger and mixed runs, live marks, the hands, EVA and seat rules, third-person view | gameplay-coder; pipeline-artist (`SM_Clipboard`, paper material, sounds); editor-operator (`IA_Manifest`, Blueprint defaults, 2-player PIE test) | L | U1 |
| **U4. Clipboard extras** | Pages 2 and 3, page flips, the corner peek (4.4), the knock-out on jolts, the world blur, the hint strip rules, options (hold to read, reminders) | gameplay-coder, editor-operator | M | U3 |

U2 and U3 can run in parallel after U1 (different files apart from `ToTheMoonHUD.cpp`'s draw-call order; U3 only adds
"hide the crosshair and use prompt while the clipboard is up").

**Test scripts** (editor-operator): `UI_QuietBudget` (a full cargo run with 2 players, a screenshot every 5 s; fail if any frame shows more than four
HUD pieces or more than one message); `UI_KitShots` (one screenshot of every HUD piece at 1920 x 1080 and 960 x 540, plus
grayscale); `UI_ClipboardMixed` (2 players, mixed run: raise on both, load a crate, dent the fragile one, leave one
passenger behind, check both clipboards match at Boarding close, at Launch (CLOSED stamp) and at Cargo Unload).

## 8. Changes to other plans

- **`Docs/PassengerExtras_Plan.md` (stage 8):** the hook-board manifest clipboard prop and its held card are replaced
  by the M clipboard. The purser's hooks keep the ticket punch and the ticket book. The stowaway clue is unchanged
  (section 4.3).
- **`Docs/CargoBoarding_Plan.md`:** the "chalkboard or clipboard by the hold door shows the tally" art task is covered
  by the M clipboard; the dock clock flip digits stay.
- **`Docs/PreflightChecks_Plan.md` / `Docs/MissionFlow_Plan.md`:** the "Could: a 0.5 kg checklist clipboard that can
  be dropped and lost" stays a Could, but if built it is a separate prop; the readable checklist is page 2 of the M
  clipboard.
- **`Docs/ArtStyle.md`:** the fonts are chosen (open question 1 answered) and a short "UI kit" entry points here.

## 9. Open questions for Jake (defaults in bold, already in this plan)

1. Should the clipboard be droppable and losable like the old prop idea (chaos), or always in your pocket? **Always
   in your pocket**: it is the main way to read the manifest, and losing it would hide information, not add fun.
2. Fonts: **Righteous, Nunito, Courier Prime, Kalam** (see the kit sheet). Easy to swap in U1 if another look appeals.
3. Toggle or hold for M? **Toggle**, with a hold option.
4. Next step on screen: **a chip after 6 s**, or off entirely (the clipboard only)? Off is an option either way.
