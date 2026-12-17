# Side Gigs, Pranks and the Gibby Hotline Plan (milestone 5, stages 17-20)

**Status (17 Dec 2026): spec only, nothing built.** Owner: game-designer. Build spec for stages 17 (side gigs), 18
(pranks), 19 (the Gibby Hotline) and 20 (reveal and awards) of `Docs/MissionFlow_Plan.md`. Section 11 of that plan
("Side gigs and pranks") holds Jake's decisions and stays the summary; this doc is the detail the coders build from.
Money numbers belong to economy-designer; values here marked PLACEHOLDER are starting points for their pass. Every new
design call is marked **[Claude, 17 Dec 2026]**, made while Jake was away; change any.

Jake's decisions this builds on (15 Dec 2026, MissionFlow section 11): side gigs from the start of each mission and
from the first mission; three reward kinds (cosmetic, personal cash into a personal wallet, ship upgrade); a personal
wallet of Gibby Bucks that only buys personal cosmetics; catching a crewmate mid-mission with a quick report that never
takes anyone out of play; the crew wins or loses together.

## Goal and player fantasy

"Gibby pays you a little extra to do something a little stupid, and your crewmates are paid to snitch." Every
mission, each player may get one secret task on a slip in their locker. It is never sabotage that can sink the run: it
is a stunt, a favour for a shady client or a dare, with a small cost to the team at most. The others can catch you in
the act with the Gibby Hotline. After the payout everything is revealed, with awards. Trust resets every mission.

What it adds: a private reason to do something odd in the middle of the job, a reason to watch your friends, and a
results-screen story ("So THAT'S why you kept flying at full throttle").

## Build stages (one PR each, in order)

| Stage | What | Scope |
| --- | --- | --- |
| **17. Side gigs** | The crew locker and gig slip, the wrist card, assignment rules, the gig data table, 3 starter gigs (one per reward kind), progress, the team cost line and its cap, rewards into the personal profile, the host's GIGS switch | Must (milestone 5) |
| **18. Pranks** | The mischief kit, 2 starter pranks, charges, server validation of the anti-grief rules, one-action fixes | Should |
| **19. The Gibby Hotline** | Wrist-card button and wall phone, catchable windows with witnesses, in-the-act catches, then evidence catches, the PA line, fines and catcher bonus, false reports and cooldown, the Trainee hat | Must if 17 ships (without catches, gigs are just objectives) |
| **20. Reveal and awards** | The reveal page after the statement, five awards, then guess-the-gig (Could) | Must (the reveal), Should (awards), Could (guessing) |

Smallest version worth playtesting (MissionFlow): stages 17-20 with 3 gigs, 2 pranks, in-the-act catches, the reveal.
Evidence catches and guess-the-gig come after.

**Prerequisite [Claude, 17 Dec 2026]:** stage 17 needs a custom `AToTheMoonPlayerState` (none exists yet) and a local
player profile save (below). Both are small and gameplay-coder adds them in stage 17.

## The host switch: the Crew Notice Board

There is no lobby screen yet, so the setting lives in the world **[Claude, 17 Dec 2026]**: a cork **Crew Notice Board**
in the crew quarters with a three-position rotary knob: **OFF / GIGS / GIGS + PRANKS**. Default **GIGS** (Jake: on by
default, pranks are the host's choice). Only the host can turn it (Use; a client gets "Only the captain can change
this. (The captain is whoever is hosting.)"). It is read at each MissionStart.

- Turning it to OFF mid-mission voids every gig in progress with no cost and empties the prank kits (anti-grief rule 7).
  Turning it on mid-mission does nothing until the next mission.
- When an online lobby exists, the same setting moves there; the board stays as the in-world mirror.
- Console: `SideGigs Off|On|Pranks`.

## Getting a gig

- **When:** at MissionStart, before Boarding opens, the server rolls a gig for each player (rules below). Each player's
  **crew locker** (one per player slot, in the crew quarters, name stencilled on) has a paper **gig slip** taped inside
  the door when they have one, or a "No incentives this flight. Gibby believes in you." slip when they don't. Opening
  the locker is a Use; the slip is readable only on the owner's screen (other players see a blank slip from behind).
- **The wrist card:** after reading, the gig shows on the owner's **wrist card** (hold Tab to raise your wrist: a 60s
  punch card with the gig name, the reward, and progress like `FIZZ SERVED 2/3`). Only the owner's machine draws its
  contents; others see a crew member glancing at their watch. **[Claude, 17 Dec 2026]**
- **Not reading the slip** doesn't matter: the gig is active from MissionStart; the slip is the reveal moment.

**Assignment rules [Claude, 17 Dec 2026]:**
1. One gig per player per mission, never more (rule 4 of MissionFlow).
2. **Chance to get one:** solo 100% (shown openly, see Solo), 2 players **60%** each, 3-4 players **85%** each
   (PLACEHOLDER). So in a pair "they're acting weird" is never proof.
3. **Eligible gigs** match the run type and what is built (each gig row lists the run types and the systems it needs),
   and the crew size (some need 2+ crew).
4. **No repeats:** a player doesn't get the same gig twice in a row; two players don't get the same gig in one
   mission.
5. **Mix:** in one mission at most one gig with a team cost line per two players (so a 4-crew has at most two costly
   gigs).

## The gig data table

Gigs are rows in a data table (`Data/SideGigs.csv`, imported as `DT_SideGigs`) so new gigs need no new code when they
reuse an existing **condition type**. Columns:

| Column | Meaning |
| --- | --- |
| `Id`, `Name`, `SlipText` | `GIG_Joyride`, "Joyride", the slip's wording |
| `Source` | `GibbyHQ`, `ShadyClient`, `Dare` (sets the slip's look: Gibby letterhead, a greasy note under the door, a scrawl) |
| `RewardKind`, `RewardValue` | `Cosmetic` + cosmetic id, `Cash` + Gibby Bucks, `UpgradeVoucher` + count |
| `ConditionType` | One of the condition types below |
| `ConditionParams` | e.g. `Seconds=10;Throttle=0.95` |
| `CatchableActions` | Which actions open a catch window (see the Hotline) |
| `EvidenceClass` | Optional prop class that points to the owner |
| `TeamCostLine`, `TeamCostCategory` | Optional fixed statement line added when the gig **completes** ("Fuel: unexplained burn", 100) |
| `RunTypes`, `MinCrew`, `RequiresSystems` | Eligibility |
| `Tone` | `Helpful`, `Neutral`, `Costly` (for the mix rule and the reveal wording) |

**Condition types for the first gigs:** `PilotThrottleHeld` (seated pilot, AUTO off, throttle at or above a value for N
cumulative seconds in Flight), `SeatedAtEvent` (seated in a given seat when an event fires, e.g. the docking clamps),
`DeliverProp` (a given prop dropped in a given drop zone during the arrival phases, never opened), `ServeWant` (answer
N passenger wants of a kind), `PassengerArrivesBand` (a named passenger arrives at or above a mood band), `PhotoZones`
(photograph N distinct damaged zones), `GoAdrift` (be adrift outside once), `BringAboardProp` (a destination prop is
aboard at departure).

## The gigs

**Stage 17 builds the first three** (one per reward kind, all on systems that exist today) **[Claude, 17 Dec 2026]**:

| Gig | Source | Slip says | Done when | Catchable actions | Evidence | Team cost (on completion) | Reward | Runs |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **Joyride** | Dare | "Bet you can't hold her at full throttle for ten whole seconds." | Seated pilot, AUTO off, throttle ≥ 95% for 10 s total in Flight | Each second it is happening | none | "Fuel: unexplained burn" 100 PLACEHOLDER | Cash 150 GB | All |
| **Docking Photo** | Gibby HQ | "Gibby's newsletter needs a photo of YOU at the controls when we dock. Smile!" | Seated in the pilot seat when the docking clamps lock | Sitting down in the pilot seat in the last 60 s of Cruise or in In-flight Events (the hotline is off during Arrival, so the catch has to come before) | none | none (unless you fight the pilot for it) | Cosmetic: the Gibby aviator cap | All |
| **The Package** | Shady client | "Deliver this to the Lost & Found chute at the depot. Don't open it. Don't let anyone open it. It squawks. Ignore that." | The parcel goes into the depot's LOST & FOUND chute during Cargo Unload, Shore Leave or Turnaround, unopened | Picking the parcel up or dropping it in the chute | the parcel | none fixed (its squawks cost moods: -2 to passengers within 4 m every 20 s) | Upgrade voucher x1 | All (needs the depot berth) |

**The Package in detail:** a 2 kg parcel (string, stamps, holes) appears in the owner's locker. It squawks every 20 s
PLACEHOLDER (heard within 8 m). It is a normal grabbable prop: hide it in the hold, a luggage rack, the airlock room.
Anyone can **open** it (hold Use 2 s): a small, very angry space chicken bursts out and runs round the cabin for 30 s
(passengers -5 mood as it passes) before it can be grabbed and stuffed back. Opening it fails the gig but is not a
catch (the owner isn't fined; nobody is rewarded unless they use the hotline on it). **[Claude, 17 Dec 2026]**

**Later gigs** (each switches on when the system it needs is built; rows in the same table):

| Gig | Source | Done when | Needs | Cost | Reward |
| --- | --- | --- | --- | --- | --- |
| **Fizz Pusher** | Gibby HQ | You answer 3 Drink wants with Gibby Fizz | Stage 12 (built) | none (helpful) | Cash 100 GB |
| **Secret Shopper** | Gibby HQ | Named passenger arrives Happy | Stage 12 (built) | none (helpful) | Cosmetic: Gibby lapel pin |
| **Insurance Photo** | Shady client | Photograph 2 different damaged zones (Dented or worse) with the Gibby camera before they are repaired | F3 (built), a camera prop | none fixed (you're not repairing) | Cash 150 GB |
| **Human Cannonball** | Dare | Be adrift outside for 15 s in one go (unclip on an EVA) | F6c (`Docs/EVA_Plan.md`) | the existing spacewalk report (150), which any unclip outside always bills; the one gig whose cost is an existing line, not a Crew Incentives line | Cash 200 GB |
| **Souvenir Hunter** | Shady client | A lounge prop (a coin telescope's lens cap, the photo booth's Gibby cut-out) is aboard at departure | Stage 13 | "Depot: missing property" 100 | Cosmetic: souvenir shelf for your locker |
| **Stowaway's Friend** | The stowaway | The stowaway stays hidden until arrival | Stage 8 | the lost fare or bounty is the cost | Upgrade voucher x1 |
| **Mascot Duty** | Gibby HQ | Wear the Gibby mascot head for the whole round-up | Stage 13, mascot head prop | you can't see well | Cosmetic: mini Gibby head |
| **Crate Whisperer** | Shady client | The passenger-with-freight's crate arrives intact and you were the one to sign it | Mixed runs 14c | none (helpful) | Upgrade voucher x1 |

Gig wording, PA lines and names go to art-director for a tone pass before they ship.

## Team cost and its cap

- A gig's team cost is **a fixed statement line added when it completes**, not a guess at what its chaos cost. The
  physical chaos (a squawk, a whoopee cushion, a crew member at full throttle) is just chaos, like physics, and costs
  whatever it costs through the normal systems. **[Claude, 17 Dec 2026]**
- On the statement (before the reveal) these lines show **without a name** under a new category **Crew Incentives**:
  "Fuel: unexplained burn 100". The reveal says who.
- **The cap:** the sum of all gig team-cost lines in one mission is capped at **10% PLACEHOLDER of the contract's best
  possible net** (250 on a 2,500 run). Anything above it is waived with one line, "Covered by Gibby's Employee
  Incentive Fund". So gigs can never turn a good run bad.
- **A voided gig's cost line is removed** (a catch before Payout, a drop, the board turned OFF): the team only pays for
  gigs that pay out.
- Catches, fines and rewards never touch the team bank (Jake's rule: only personal wallets move).

## Rewards and where they go

**Persistence [Claude, 17 Dec 2026]:**
- **Personal things live on each player's own machine:** a local profile save (`UTTMProfileSave`: Gibby Bucks, owned
  cosmetic ids, award ribbons). The server sends each player their own changes at the reveal (owner-only), and that
  player's machine saves them. This matches "personal": it follows the player to any host. It can be cheated; this is a
  co-op game among friends, and the wallet only buys cosmetics.
- **Team things live with the host's company save** (when the reward loop adds one): ship upgrades, the bank, and
  **upgrade vouchers**. Until the company save exists, vouchers are shown on the results and kept in the host's profile
  save under `CompanyVouchers`.
- **Reward kinds:**
  - **Cash:** Gibby Bucks into the personal wallet. Starter values 100-200 GB per gig (PLACEHOLDER; economy-designer
    sets these against cosmetic prices so a gig-earner buys a cosmetic every 3-4 missions).
  - **Cosmetic:** the item is added to the player's profile directly.
  - **Upgrade voucher:** 15% off one ship upgrade (PLACEHOLDER), at most 3 held by the company. It helps the whole
    crew, so a caught voucher gig is a small loss for everyone (that is the point of catching helpful gigs: a funny
    moment).
- **When rewards are paid:** for gigs that completed and were not caught; a catch any time before Payout voids the
  gig, even one already completed. Each player's deltas are sent owner-only **when Payout starts** and saved at once,
  so a drop or a host quit during the reveal loses nothing; the reveal is display only.
- **A cosmetic you already own** turns into 100 GB PLACEHOLDER.
- **The wallet the server can see:** each player's machine reports its Gibby Bucks to the server on joining (and after
  each save). Fines are capped at that balance, and the **catcher bonus is the fine actually collected** (up to 50), so
  catching a friend on purpose moves Bucks between friends and creates none. Only gig rewards and awards create
  Bucks.
- **Solo gig rewards are halved** PLACEHOLDER (always given, never caught, no cost), so solo play can't farm Bucks.
- The cosmetics shop (spending Gibby Bucks) comes with the reward loop; stage 17 only earns and saves.

## Pranks (stage 18)

Available only with the board on GIGS + PRANKS. Each player's locker has a **mischief kit** (a little tin box) with
**2 charges** (1 in a 2-player crew; 0 solo) PLACEHOLDER. Taking a prank prop from the kit uses a charge; the prop works
once.

**Stage 18 builds two [Claude, 17 Dec 2026]** (both work on any run, on systems that exist):

| Prank | Set it | What happens | Fix (one action, or it times out) |
| --- | --- | --- | --- |
| **Whoopee cushion** | Place it on any seat (crew jump seat, passenger seat, the pilot seat) | The next person to sit: a loud noise, the camera jolts, whatever they hold is bumped out of their hand. Passengers giggle (+2 mood for those within 3 m) and the sitter's mood -5 | Take it off the seat (Grab), or it is spent after one sit |
| **Lamp test** | Flip the LAMP TEST toggle on the flight console (a new toggle, added in this stage) | Every warning lamp on the console flashes and buzzes for up to 60 s (the real ones are hard to read through it) | Flip it back (Use), or it ends after 60 s |

**Later pranks** (from MissionFlow's table, each when its system exists): butter on the floor (a slippery patch, mop
or walk round), label swap (swap two crates' destination labels; read and swap back), strap slacker (one tie-down
one notch loose: the crate wobbles, never falls), tool hide (a repair tool into an overhead bin), prank announcement (a
fake PA), **locked out** (EVA: hold the inner airlock door shut on a spacewalker for up to 10 s; it unlocks itself).

**Server validation (the anti-grief rules, enforced on every prank, MissionFlow rules 1-7):**
- Refused during Launch, Arrival (docking), and while any **emergency** is active: a zone on fire, a blowout, anyone
  adrift outside. Refused targets: the launch key, the throttle and yoke, AUTO, the Express Disembarkation lever,
  airlock outer doors and the CYCLE button, fuel valves and the pump, passengers' belts, anything during docking.
- **Placed pranks are inert** during Launch, Arrival and emergencies: a whoopee cushion on a seat doesn't fire, and a
  running Lamp test ends at once when one starts. The pilot seat's cushion only fires in Cruise and In-flight Events.
- Refusal is silent to others: the prankster's wrist card says "Not now. Gibby is watching." and the charge is kept.
- A person-targeted prank never hits the same player twice in a row (the server remembers the last victim per prank
  kind; if they would be the victim, the cushion simply doesn't fire for them and stays for the next sitter).
- Every prank is undone in one action or times out.
- Setting a prank opens a **catch window** for the prankster (see the Hotline).

## The Gibby Hotline (stage 19)

Every crew member can **report a crewmate to Gibby**, two ways **[Claude, 17 Dec 2026]**:
- **Wrist card:** raise your wrist (Tab) and hold Use on the red HOTLINE button 1 s (held, so nobody reports by
  accident).
- **Wall phone:** a red 60s wall phone in the cabin and one on the flight deck: hold Use 1 s. Same report, but the
  ring is loud enough for everyone to hear ("somebody's snitching").

### What counts as a catch

**In the act.** When a player does a **catchable action** (their gig's `CatchableActions`, or setting a prank), the
server records it with a time and the **witnesses**: every other crew member who, at that moment, is within **8 m
PLACEHOLDER** and has line of sight from their eyes to the actor's body (one trace each, server side). The record stays
open for **6 s PLACEHOLDER** (time to raise your wrist and dial). A report by one of those witnesses inside the window
against that player is a **correct catch**. Doing it in the dark of a cargo hold behind a crate is how you get away with
it. **[Claude, 17 Dec 2026]**

Why witnesses at the time of the action, not line of sight at the time of the report: the report takes a second, the
culprit is walking away by then, and the server's own record means lag can't decide a catch.

**With evidence (after in-the-act works).** Holding an evidence prop (The Package's parcel, a souvenir, a whoopee
cushion already placed) or looking at one within 2 m and reporting names its owner. Correct if that owner's gig (or
prank) is live and uncaught. No witness needed: the evidence is the proof.

### How a report plays

1. **Who:** if you are looking at a crewmate (within 15° of your view and 8 m), the report is about them. Otherwise a
   small **pick-from-the-crew card** opens listing the other crew members by name and colour; pick one (or cancel). With
   evidence in hand or in view, no card: the evidence names the owner.
2. **"Ring ring... Gibby here!"** on the reporter's machine (and the wall phone's ring for everyone near it), a 1.5 s
   beat. The server checks.
3. **Correct catch:**
   - PA for everyone: "Attention passengers: crew member Zib has been selected for additional training!" (with a sting).
   - The caught player's gig is **voided** (no reward) and they pay a **personal fine of 50 GB** PLACEHOLDER from their
     wallet (never below 0). A caught prank: the prank is undone at once, the prankster's remaining charges stay.
   - The catcher earns **the fine collected** (up to 50 GB PLACEHOLDER; see "The wallet the server can see").
   - The caught player wears the **Trainee hat** (a paper cap with a big L) for 90 s PLACEHOLDER: cosmetic, a little bit
     of view blocked at most. No jail, no time-out, they keep working.
   - **What stays secret:** the PA says who, not what. The gig itself is shown to everyone only at the reveal.
4. **False report:**
   - Gibby sighs over the PA: "Thank you for your vigilance, crew member Kit."
   - The reporter pays **25 GB** PLACEHOLDER (capped at their reported balance).
   - The reporter's hotline goes quiet: **60 s** cooldown (**90 s** in a 2-player crew) PLACEHOLDER. The wrist button
     and the phones show OUT OF ORDER for them.

### Limits that keep it co-op

- Reports never cost team money and never stop the mission.
- The hotline is **off** during Launch, Arrival (docking) and any emergency (a fire, a blowout, anyone adrift): the
  phone plays hold music. Catch windows that open during those times are not recorded.
- A player can be caught **once per mission** for their gig (it's voided after) and once per prank.
- Helpful gigs can be caught too; it's a funny moment, not a fight.
- Reporting yourself is not possible. Reporting a passenger: "Gibby is not responsible for passengers."

### 2 vs 3-4 players

- **2 players:** there is only one suspect, so the hotline skips the pick card; catches are about timing and evidence.
  Gigs come only 60% of the time, so a report can be false. The longer cooldown (90 s) stops a staring contest.
- **3-4 players:** the pick card matters, and you can be wrong about who. Eagle Eye becomes a real award.
- **Solo:** no hotline (the phone plays a Gibby "tip of the day" instead).

## The reveal and awards (stage 20)

After the statement page of the results screen (stage 6), a second page, **"Gibby's Employee Incentive Report"**,
for every player at once:

1. **The gigs**, one card per player, flipped one at a time (2 s each, the host can skip): the gig, done or not, caught
   or not, its team cost line, and the reward. The wording is a line per outcome ("Zib secretly smuggled a squawking
   parcel to the depot. Cost to the team: four grumpy passengers. Zib earned: an upgrade voucher.").
   A player with no gig: "Kit had no incentive this flight and did it anyway. Gibby is moved."
2. **The pranks:** a list of every prank set, by whom, and on whom ("Kit's whoopee cushion got the pilot. Twice? No.
   Once.").
3. **Catches:** correct catches and false reports, with the fines and bonuses.
4. **Awards** (each a ribbon on your locker; Employee of the Flight, Best Hustle and Eagle Eye also pay 25 GB
   PLACEHOLDER; Most Suspicious and Butterfingers are ribbons only, so nobody is paid for being reported or for
   dropping things) **[Claude, 17 Dec 2026]**:
   - **Employee of the Flight:** the most **work points** (server tally per player: crates signed for, passengers
     belted and seated, repairs finished, seconds on the pump, seconds piloting off AUTO; weights PLACEHOLDER). Never
     goes to a caught player.
   - **Best Hustle:** completed a gig and was not caught (ties: the bigger reward).
   - **Eagle Eye:** most correct catches (at least 1).
   - **Most Suspicious:** most reports against you, correct or not (at least 2).
   - **Butterfingers:** most props dropped, thrown or knocked loose while you were the last to hold them (crates
     damaged count double).
   Awards with no qualifier are skipped. In a 2-player crew only Employee of the Flight and Butterfingers are given.
5. **Guess the gig (Could):** before the gig cards flip, each player whose crewmates have uncaught gigs picks one
   crewmate and one of three gig names (the real one and two decoys from the eligible pool). A right guess earns 25 GB
   PLACEHOLDER. It doesn't void the gig. Skipped in 2-player crews (too easy).

## Solo, join and drop

- **Solo:** the gig is shown openly as a **bonus objective** (on the wrist card and a small HUD line), always given,
  rewards as normal, no team cost line, no pranks, no hotline, no reveal page (the bonus shows on the statement).
- **Join late** (the one exception to "gigs are rolled at MissionStart"): the newcomer gets a gig at the next phase
  start if any eligible gig is left that can still be done. They take a free locker; any slip left in it by a dropped
  player is removed first.
- **Drop:** the gig is voided with no cost; their pranks stay where they were set (and can still be undone).
- **Rejoin in the same mission:** the server keeps each player's assignment for the mission keyed by their unique net
  id, so a rejoining player gets back the same (voided) gig, never a fresh roll. "No repeats" across missions reads
  `LastGigId` from the player's profile save.

## Server and client split

| Piece | Runs on | Replicated as |
| --- | --- | --- |
| Board setting | Server (host) | GameState, everyone |
| Gig assignment, progress, completion | Server | `UCrewGigComponent` on `AToTheMoonPlayerState`, **owner-only** (`COND_OwnerOnly`): nobody else's machine ever receives another player's gig until the reveal |
| Prank kits, charges, prank validation | Server | Charges owner-only; placed prank props replicate as ordinary props (they look like props) |
| Catch windows and witnesses | Server only | Never replicated |
| Evidence prop owner ids | Server only | Never replicated (the parcel replicates as a plain prop) |
| Reports | Owner -> server (reliable RPC: target id or evidence actor) | Result as a PA multicast with the caught or reporting player's name only; the Trainee hat as a replicated flag |
| Wallet changes | Server decides, sent owner-only at the reveal | The owner's machine saves its own profile |
| Reveal | Server builds it at Payout | One multicast with every card |
| Work-point tally | Server | Only in the reveal |

Clients never learn another player's gig, prank charges or catch windows. The reveal is the first time any of it
leaves the server.

## Debug (not in Shipping)

- `SideGigs Off|On|Pranks` (the board), `GigAssign <player> <GigId>`, `GigProgress <player> <value>`, `GigComplete
  <player>`, `GigStatus [server]` (server only: lists every gig, never on clients), `PrankCharges <player> <n>`,
  `CatchWindow <player>` (open a window with every crew member as witness), `Hotline <reporter> <target>`,
  `HotlineCooldown 0`, `RevealNow`, `ProfileShow`, `ProfileReset`.
- HUD debug line on the owner only: `Gig: Joyride 6.2/10 s | catch window open (2 witnesses) | pranks 1 | hotline ready`.
- Log category `LogSideGigs` (`[Gigs]`). Never log a gig on a client.

## Tests (3-player PIE: listen server + 2 clients; again with 2)

**Stage 17**
- [ ] Board on GIGS. `GigAssign` the three starter gigs, one each. Each player opens their locker: their own slip is
  readable, the others' are blank from behind. The wrist card shows only on the owner.
- [ ] `GigStatus` on a client shows nothing about the other players.
- [ ] Joyride: the client pilots at full throttle 10 s off AUTO: progress on their wrist only; completion adds
  "Fuel: unexplained burn" under Crew Incentives at Payout, no name.
- [ ] Docking Photo: sit in the pilot seat as the clamps lock. The Package: hide it, deliver it to the chute; again,
  another player opens it (the space chicken): gig failed, no fine.
- [ ] Rewards land in each player's profile (`ProfileShow`) and survive a restart.
- [ ] Cap: force three costly completions on a run so the sum passes 10%: the waiver line appears.
- [ ] Host turns the board OFF mid-mission: gigs voided, no cost lines. A client tries to turn it: refused.

**Stage 18**
- [ ] GIGS + PRANKS: whoopee cushion on a passenger seat; a passenger sits: noise, giggles. On the pilot seat: the pilot
  jolts, nothing in the flight state changes.
- [ ] Lamp test flipped: every lamp flashes 60 s or until flipped back.
- [ ] Try each prank during Launch, during docking and with a fire burning: refused, charge kept.

**Stage 19**
- [ ] A client sets the cushion in view of the host (within 8 m): the host reports within 6 s: correct catch, PA, fine
  and bonus in the reveal, the Trainee hat on both screens, the gig itself still secret.
- [ ] The same behind a crate (no line of sight): report = false report, fine, cooldown, OUT OF ORDER on the phone.
- [ ] Evidence: pick up The Package and report: its owner is caught.
- [ ] 2-player crew: no pick card, 90 s cooldown.
- [ ] Hotline during a fire: hold music, no report.
- [ ] Lag 200 ms: the catch window and witness check still decide correctly (the window is server time).

**Stage 20**
- [ ] The reveal page shows every gig, prank and catch; awards follow the rules; a caught player can't win Employee of
  the Flight.

## Content needed

art-director brief and tone pass; pipeline-artist builds:
- Crew lockers (one per player slot, names stencilled), gig slips (three looks: Gibby letterhead, greasy note, scrawl),
  the wrist card (punch-card style, raised-wrist pose), the Crew Notice Board with the rotary knob.
- The squawking parcel and the space chicken (small, angry, low poly), the LOST & FOUND chute at the depot berth.
- The mischief kit tin, whoopee cushion, a new LAMP TEST toggle on the flight console (the console has none yet), the
  Gibby aviator cap (Docking Photo reward).
- The red hotline wall phone (cabin and flight deck), the Trainee hat, award ribbons.
- Results: the Incentive Report page layout (60s corporate memo), the five award badges.
- Sounds: phone ring, "Ring ring, Gibby here!", the training PA sting, Gibby's sigh, hold music, squawk, whoopee
  cushion, lamp buzzer.
- Text: slip wording per gig, reveal lines per outcome, PA lines (art-director tone pass).

## Owners

- **gameplay-coder:** `AToTheMoonPlayerState`, `UCrewGigComponent` (owner-only), the data table and condition types,
  assignment, progress hooks into the nav, damage, passenger and delivery systems, team cost lines and the cap, the
  profile save, the board, prank kits and validation, the hotline (windows, witnesses, reports, fines, cooldown, hat),
  the reveal and awards, the work-point tally, debug.
- **physics-netcode:** the space chicken's run, the whoopee cushion bump-out-of-hand (reuses the existing drop).
- **economy-designer:** reward sizes, fines, bonus, the 10% cap, voucher value, cosmetic prices (with the reward loop),
  the "Fuel: unexplained burn" and "missing property" lines, a sim check that gigs never out-earn doing the job well.
- **art-director:** tone of every slip and PA line; the briefs.
- **pipeline-artist:** the content list.
- **editor-operator:** lockers, board, phones, the chute in the levels; the 3-player tests.
- **reviewer-qa:** check no gig data reaches a non-owner (packet log or a client `GigStatus`), update `Docs/Mechanics.md`.

## Design calls made (17 Dec 2026, Claude while Jake was away; change any)

1. The host setting is a knob on a Crew Notice Board in the crew quarters (no lobby yet). Default GIGS.
2. Gig chance: 60% each in a pair, 85% in 3-4, always (and open) solo.
3. Gigs are data rows with reusable condition types; three starters: Joyride (cash), Docking Photo (cosmetic), The
   Package (upgrade voucher).
4. A gig's team cost is a fixed, anonymous "Crew Incentives" line on completion, capped at 10% of the best net; the
   rest is waived by Gibby's Incentive Fund.
5. Personal wallet and cosmetics save on each player's machine; vouchers and upgrades belong to the host's company save.
6. Upgrade reward = a voucher for 15% off one ship upgrade (max 3 held).
7. Starter pranks: whoopee cushion and lamp test. Pranks are refused during launch, docking and emergencies, and never
   touch flight, airlock, fuel or belt controls.
8. In-the-act catches use the server's witness list at the moment of the action (8 m, line of sight), open for 6 s.
9. Reporting is a 1 s hold on the wrist card or a red wall phone; the phone rings for everyone nearby.
10. Fines and bonuses in Gibby Bucks: caught -50, the catcher gets what was collected, false report -25, cooldown 60 s
    (90 s in pairs), Trainee hat 90 s. Rewards are saved when Payout starts; solo rewards are halved.
11. Five awards with fixed rules; Employee of the Flight is counted from server work points and never goes to a caught
    player.
