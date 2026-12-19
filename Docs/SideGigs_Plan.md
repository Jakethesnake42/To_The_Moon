# Side Gigs and Rough-Housing Plan (milestone 5, stages 18-21)

**Status (19 Dec 2026): spec only, nothing built. Rewritten from Jake's new direction; replaces the 17 Dec version
(Gibby's Employee Incentive Program, the Gibby Hotline, catches, prank charges).** Owner: game-designer. Build spec for
stages 18 (rough-housing), 19 (side gig framework and the first smuggler gig), 20 (the other smuggler gigs, the
Saboteur and the Foil) and 21 (the reveal) of `Docs/MissionFlow_Plan.md`. Stage 17 (vitals and death, which these
need) is `Docs/Vitals_Plan.md`. Section 11 of MissionFlow is the short version. Numbers marked PLACEHOLDER are for
economy-designer and playtest. Every design call made while Jake was away is marked **[Claude, 19 Dec 2026]**; change
any.

## Jake's direction (19 Dec 2026)

- **Pranks are not a catch-and-reward system.** Just silly things you can do to troll your friends on the journey:
  throw luggage or objects at another player or an NPC to ragdoll and knock them out for a second; unhook their
  tethers.
- **Smuggling gigs.** Each player can get a secret mission brief from a **dossier in their locker before launch**. The
  package looks **special to its smuggler** (a sticker or a faint aura) and ordinary to everyone else. Smuggled items
  are weapons or dangers: a **bomb**, a **gun**, a **dangerous alien animal**. Each needs **snoozing** (feed the alien,
  delay or defuse the bomb). If the alien gets out it can eventually **open the airlock**; the crew can stop it by
  **cycling it out of the airlock**, which fails the smuggler's gig. If the bomb goes off the gig fails and the ship
  takes **great damage**.
- **Saboteur gig:** more money the fewer survive, best as the **sole survivor or with one other**, NPCs included.
- **Foil gig:** the opposite: more money the more survive.
- **Players can die** (vitals) and **spectate** the living: `Docs/Vitals_Plan.md`.

**Dropped:** "the crew wins or loses together; nothing secret can fail the mission or lose anyone for good", the
Gibby Hotline (reports, catch windows, witnesses, fines, catcher bonus, Trainee hat), prank charges and the mischief
kit, guess-the-gig, the team cost cap, the old stunt gigs (Joyride, Docking Photo, The Package's space chicken, Plushie
Quota and the rest; they can come back later as light gigs if Jake wants, see "Parked").

**Kept from the 17 Dec spec:** gigs handed out at the start of every mission from the very first one; a personal
wallet of Gibby Bucks (GB) that only buys personal cosmetics (`Docs/RewardLoop_Plan.md`); owner-only replication so
nobody's machine knows another player's gig; a reveal after the payout; the host's switch.

## Goal and player fantasy

Everyone is on the same shuttle doing the same job, and *some* of them have a second job. The smuggler is nursing a
ticking crate through a bumpy flight. The saboteur is quietly hoping the spacewalk goes badly. The foil is
over-protective for reasons they can't explain. And everyone, gig or not, can bean a friend with a suitcase. The run
is the shared job; the gigs and the rough-housing are the stories you tell after.

## Stage 18: rough-housing (the new pranks) [Claude, 19 Dec 2026]

No kit, no charges, no catching, no rewards. These are verbs every crew member always has. The host can turn them off.

### Knock-outs from thrown things

- A thrown or flying object that hits a **crew member, passenger or stowaway** at or above a speed knocks them out.
  Uses the built crate-knock path for passengers (`ACargoCrate::EvaluatePassengerKnock`, 300 cm/s) and extends it to
  every grabbable prop (bags, tools, cups, the parcel, a body) and to crew.
- **Knock-out:** a short **ragdoll**: the person goes limp, drops what they hold, flops over, and gets up after a time
  by hit speed: **1 s** at 300-500 cm/s, **2 s** at 500-800, **3 s** above 800 PLACEHOLDER. Light things (a cup, a
  pillow) never knock out, they just bonk (a sound and a flinch). Weight threshold: 2 kg PLACEHOLDER.
- **No stun-lock:** after getting up, 4 s of immunity to new knock-outs (bonks still play).
- **Passengers** knocked out lose mood as the built knock-down (-10) and complain. A stowaway knocked out is "tired"
  (easy to catch), which is a real use.
- **The pilot:** a seated pilot hit hard slumps for the knock-out time: hands off the yoke and throttle (the ship
  coasts; AUTO, if on, keeps flying). They stay in the seat. Belted passengers are bonked, not knocked out.
- **Outside:** a thrown thing that hits a spacewalker pushes them like the asteroid near miss (unbraced rail holders let
  go). Throwing a wrench at a friend on the hull is a legitimate way to get them adrift.
- **Never deadly by itself:** a knock-out never lowers Health. What happens to a limp body next (the open airlock, the
  vented hold) is the physics' business.

### Unhooking a crewmate's tether

- Outside: look at a clipped crewmate within reach and hold Use **1.5 s** (the same time as unclipping yourself):
  "Unhook Zib's tether". Inside: hold Use on their D-ring clip point at the reel for 1.5 s: "Unclip the line on
  reel 2".
- The victim sees UNHOOKING on their wrist strip with who is doing it and can **struggle**: holding Brace stops it.
  So it works on someone busy with both hands (a rivet gun, a patch) or not paying attention.
- They are adrift with cause **Shoved** (new cause tag, like Self: no rescue bonus, the spacewalk report bills as usual).
  The F6c beacon, tow and tug all apply; with vitals, their tank keeps draining.

### The rest of the rough-housing kit (each a Could, built when its system is ready)

| Verb | What it does |
| --- | --- |
| **Whoopee cushion** (from the old list) | A prop in the crew quarters: place it on any seat; the next sitter gets a noise and a camera jolt |
| **Lamp test** (from the old list) | Flip LAMP TEST on the console: every warning lamp flashes for up to 60 s |
| **Lock out** | Hold the inner airlock door wheel shut against a spacewalker trying to come in (they can still CYCLE from outside after 10 s) |
| **Shove** | Push a standing crew member or passenger (a stumble, not a knock-out; reuses the built `ShoveCharacter` path from F5d); a shove into the open rear door is as bad as it sounds |
| **Strap slacker** | Loosen a crate's tie-down one notch |
| **Prank announcement** | Grab the PA handset and say anything (voice), or pick a silly canned line |

### Host switch

On the Crew Notice Board in the crew quarters (the rotary knob from the old spec), three settings: **GIGS OFF**,
**GIGS**, **GIGS + ROUGH-HOUSING**. Default **GIGS + ROUGH-HOUSING** [Claude, 19 Dec 2026] (Jake wants trolling).
With rough-housing off: thrown props still knock passengers down as built, but never knock out crew, and unhooking
others' tethers is refused.

### What rough-housing never does [Claude, 19 Dec 2026]

The old "anti-grief rules" are gone; only two limits stay, so the game itself doesn't break:
- No knock-outs while someone is **loading in** (the first 5 s after spawning or rejoining).
- No rough-housing touches the **mission director, the launch key or the Depart hold**: you can knock out the person
  holding the key, but you can't trigger a launch by throwing a chair at it.

## Stage 19: the side gig framework and the first smuggler gig [Claude, 19 Dec 2026]

### The dossier in the locker

- At `MissionStart` the server rolls each player's gig. Before Boarding opens, each player's crew locker holds a
  manila **dossier** (folder, rubber stamp, a paper clip photo of the package). Only its owner can open it: others see
  a closed folder. Opening it (Use) shows the brief full screen: who's paying, what to carry, how to keep it quiet, where
  to deliver, the pay.
- After that, the brief is on the owner's **wrist card** (raise your wrist, Tab), with the snooze meter (smuggler) or the
  current survivor count (saboteur and foil).
- **Not every player gets one:** 2 players **50%** each, 3-4 players **70%** each PLACEHOLDER, so "they're acting weird"
  is never proof. Solo: always, shown openly as a bonus objective.
- **Mix:** at most **one Saboteur** per mission, and the Saboteur only in a crew of 3+ (in a pair it's just murder).
  At most **one live threat on board** (bomb, alien or gun) per 2 players, so a 4-crew can have two. The Foil only
  in a mission that also has a Saboteur or a smuggled threat (otherwise it's free money); it doesn't know which.
- **No repeats:** a player doesn't get the same gig twice in a row.

### The package looks special only to its smuggler

- The smuggled thing spawns **in the cargo** at Boarding as one of the ordinary pieces: a crate on the dock pallet, a
  bag in the passenger queue (on passenger runs, a passenger "checks it in"), or a pet carrier. Everyone loads it as
  normal cargo. It is on the manifest under a dull name ("Machine parts, 40 kg").
- On the **smuggler's machine only**, it wears a **faint gold aura** and a small Gibby-shaped sticker (an owner-only
  material parameter set from the owner-only gig component). On every other machine it is a plain crate.
- It behaves like a crate for everyone (it can be dented, thrown, strapped, lost overboard), with one difference: the
  snooze job.

### The snooze job

Each smuggled thing has a **threat meter** (0 calm to 100 loose) that rises over time and with rough handling.
The smuggler keeps it down with the thing's own snooze action. At 100, the threat **goes off**: the gig fails and the
threat is now everyone's problem. Only the smuggler sees the meter (wrist card), but every threat gives **tells**
everyone can notice as it climbs (sounds, a shake, a smell), so the crew can work out something is wrong.

### Smuggler gig 1 (stage 19): the Critter

| | |
| --- | --- |
| **Dossier** | "Dr. Vashti's Exotic Pets. A Lunar Gnasher, juvenile, very sleepy. Feed it, keep it in the dark, deliver it to the man in the plaid coat at the depot. Do not let it out. Do NOT let it near the airlock." |
| **Disguise** | A pet carrier with a blanket over it, among the passenger bags, or a crate with holes on cargo runs |
| **Meter** | +1 per 3 s PLACEHOLDER (hungry), +15 per dent (rough handling), +10 when a whoopee cushion or a PA goes off nearby (startled) |
| **Snooze** | **Feed it**: carry a meal tray or a snack from the galley to the carrier and hold Use 2 s: -40. The galley has plenty; walking off with a tray mid-service is the suspicious part |
| **Tells** | Rattling over 50, growling over 70, a tentacle poking out over 90 |
| **Goes off** | The Gnasher breaks out (the carrier pops open). Gig failed |
| **Delivery** | At the depot: hand it to the **plaid-coat contact** standing by the lounge (Cargo Unload, Shore Leave or Turnaround). Hold Use with the carrier held. Done |
| **Pay** | 400 GB PLACEHOLDER into the personal wallet |

**The loose Gnasher (an NPC, server-driven):**
- Dog-sized, fast, low poly, comic. It runs through the ship, knocks over light props, and **bites** anyone who
  corners it (Health -25, a 1 s knock-out) PLACEHOLDER. Passengers panic near it (mood -10).
- **It goes for the airlock.** After 60 s loose PLACEHOLDER it heads for the airlock room, spins the inner door wheel
  open (10 s) and then pulls the CYCLE lever or the rear door button, which opens the outer door: a real
  decompression (the built people pull, the hood and the ring). With vitals, anyone unsuited near the door is in danger.
- **Stopping it:**
  - **Catch it**: tired after a chase like the stowaway (cornered by two crew), then grab and carry it (it squirms:
    -30% walk speed). Put it back in the carrier and latch it: it's snoozed again at 50, and the **gig is back on**
    (the smuggler can still deliver it, if they dare).
  - **Feed it**: a meal tray thrown near it distracts it for 15 s.
  - **Cycle it out**: get it into the airlock with the inner door sealed and CYCLE: it's gone into space. The **gig
    fails** for good. This is the crew's safe answer, as Jake described.
  - **Knock it out**: a hard enough thrown thing (rough-housing) knocks it out for 3 s, same as a person.
- A loose Gnasher at Arrival is caught by depot animal control: a "Depot: animal control callout" fee of 300.

## Stage 20: the bomb, the gun, the Saboteur and the Foil [Claude, 19 Dec 2026]

### Smuggler gig 2: the Bomb

| | |
| --- | --- |
| **Dossier** | "A gift for a friend on the Moon. It ticks. That's normal. Wind the timer back now and then. Never let it reach zero. Deliver to locker 13 at the depot." |
| **Disguise** | A wooden crate stencilled CLOCKWORK PARTS on the cargo pallet |
| **Meter** | The **timer**: a clock face hidden under a hatch on the crate (only the smuggler knows it's there). It starts at 4:00 PLACEHOLDER and runs down. Each dent takes 20 s off it |
| **Snooze** | **Delay:** open the hatch and **wind the key**: hold Use, +30 s per 2 s held, up to 4:00. Anyone *can* do it if they know about the hatch, but the hatch is only highlighted for the smuggler. **Defuse (a one-time choice):** cut the red or the blue wire (Use on each, 50/50 per mission): the right one stops it for good and **fails the gig** (no bomb to deliver), the wrong one takes the timer to 10 s |
| **Tells** | Ticking anyone hears within 3 m; faster ticking under 60 s; a little bell at 10 s |
| **Goes off** | At 0:00, a **blast**: every hull zone within 6 m goes to Holed (the F3 damage model, so decompression, leaks and a big repair bill), everyone within 4 m takes Health -100 (dead) and 4-8 m takes -50 and a 3 s knock-out, props fly. The crew can also simply **throw it out** of the rear door or the airlock: lost overboard (its cargo value billed) and the gig fails |
| **Delivery** | At the depot: put it in **locker 13** of a row of lockers by the gangway. The timer must be above 0 |
| **Pay** | 600 GB PLACEHOLDER |

### Smuggler gig 3: the Gun

| | |
| --- | --- |
| **Dossier** | "One prototype Zap-O-Matic ray pistol, in a violin case. It's a bit trigger-happy. Keep it cool, keep it still. Deliver to the gentleman with the violin at the depot lounge." |
| **Disguise** | A violin case in the passenger bags (on cargo runs, strapped in a crate) |
| **Meter** | Charge: +1 per 2 s, +20 per dent |
| **Snooze** | **Vent the charge**: open the case and flick the vent switch (hold Use 2 s): -50. Opening the case shows the pistol to anyone looking (a visible risk) |
| **Tells** | A rising whine; sparks over 70 |
| **Goes off** | It **fires on its own** at 100 (and every 20 s after, until vented): a ray in a random direction from the case. A ray hits a hull zone (Holed) or a person (Health -60, 3 s knock-out) PLACEHOLDER. The meter drops to 60 after each shot. Gig fails on the first shot |
| **Using it** | Anyone can take the pistol out of an open case and **fire** it (3 shots before it needs 30 s to recharge). Firing it fails the gig. It's the Saboteur's best friend, and the reason the crew might want to throw the case out |
| **Delivery** | Hand the case to the violinist at the depot, closed |
| **Pay** | 500 GB PLACEHOLDER |

### The Saboteur

| | |
| --- | --- |
| **Dossier** | From **Lunar Lines**, Gopher Spacelines' bitter rival: "We'd love to read about another Gopher Spacelines 'incident'. You will be well compensated for every empty seat when that ship docks. Survive it yourself." |
| **Counts** | Everyone aboard the mission at Payout, **crew and NPCs** (passengers and stowaways): alive or dead |
| **Pay** | Must be **alive at Payout**, or nothing. **150 GB per dead crew member, 75 per dead passenger or stowaway**, plus a **jackpot**: **+1,000** if the saboteur is the **sole survivor**, **+500** if exactly **one other** person survives (a crewmate or an NPC) PLACEHOLDER |
| **How** | No special tools. Everything is already in the ship: rough-housing (unhook a tether, throw a wrench at a spacewalker, shove someone toward the open rear door), not reeling in the life ring, "forgetting" to top up someone's air, opening the Gnasher's carrier, cutting the wrong wire, firing the Zap-O-Matic |
| **Tells** | None built in. The saboteur gives themselves away |

Reading of Jake's "the sole survivor or one other player, this could include NPCs" **[Claude, 19 Dec 2026]**: the
count is everyone on the mission, NPCs included, so on a passenger run with eight passengers the jackpot is very hard
(it needs a bomb or the Gnasher) and the per-death pay is the usual reward. Change in open question 2.

### The Foil

| | |
| --- | --- |
| **Dossier** | From **Gibby's Insurance Department**: "Somebody on this flight may be up to no good. You don't know who. You get a bonus for every soul that makes it home." |
| **Counts** | Everyone alive at Payout, crew and NPCs |
| **Pay** | **100 GB per living crew member** (themselves included) **and 25 per living passenger or stowaway**, plus **+300** if **nobody** died. Paid even if the Foil died ("Paid to your next of kin"), at half |
| **Tools** | None special. Every rescue tool already in the game (life ring, tow, air canisters, catching the Gnasher). The Foil is the player who rushes to cycle the alien out |

The Foil is only dealt when a Saboteur or a live threat is on board (it doesn't know which), so a Foil card means
"something's coming".

### Gigs and death

- A dead smuggler's gig fails (nobody delivers it); the threat keeps going.
- A dead saboteur earns nothing.
- A dead Foil is paid at half.

## Stage 21: the reveal [Claude, 19 Dec 2026]

After the statement page of the results screen, **"Lunar Lines and Friends: The Inside Story"** (a 60s tabloid
front page):
1. **The gigs:** one card per player, flipped one at a time (2 s each, the host can skip): the dossier, what
   happened, the pay. ("Zib smuggled a Lunar Gnasher. It ate a pilot. Zib earned: nothing. Kit cycled it out.")
   A player with no gig: "Kit was just here to do the job. Gibby is moved."
2. **Deaths:** who died, how, and who was near ("Kit: unhooked by Zib. Ran out of air at 4:12.") The server records
   the last person to touch each victim (a throw, an unhook, a shove) in the 30 s before death.
3. **Awards** (ribbons on your locker, 25 GB each PLACEHOLDER):
   - **Last One Standing:** alive with the fewest others alive (not given if nobody died).
   - **Guardian Angel:** most revives and rescues.
   - **Butterfingers:** most props dropped, thrown or knocked loose.
   - **Bowling Champion:** most knock-outs with thrown things (crew, passengers and the Gnasher).
   - **Employee of the Flight:** most work points (the old server tally: crates signed, passengers belted, repairs,
     seconds on the pump, seconds piloting off AUTO).
   Awards with no qualifier are skipped.

## Rewards and the wallet

- Gig pay is **personal cash only** (Gibby Bucks into the personal wallet, which only buys personal cosmetics). The
  old cosmetic and upgrade-voucher reward kinds are parked; vouchers in `Docs/RewardLoop_Plan.md` and
  `Data/Milestone5_Rewards.csv` stay for a later use or come out with the reward loop pass [Claude, 19 Dec 2026].
- **Team money is never paid by a gig, but gigs can cost the team plenty through the normal systems** (repair bills,
  the tow, death fees, animal control, lost cargo). There is no cap any more: that's the jeopardy Jake asked for.
- Wallet deltas are sent owner-only when Payout starts and saved by that player's machine (`UTTMProfileSave`), as in
  the old spec. Solo gig pay is halved.
- economy-designer: set smuggler pay against the risk so a smuggled run is worth trying, and check the Saboteur's best
  case never beats doing a clean run *and* the Foil pay by so much that saboteurs are the only fun choice.

## Solo, join and drop

- **Solo:** always a smuggler gig (never Saboteur or Foil), shown openly as a bonus objective; no reveal page.
- **Join late:** no gig for the rest of the mission (the dossiers were handed out before launch).
- **Drop:** the gig is voided; a smuggled threat keeps going (it's on the ship). The plaid-coat contact shrugs.
- **Rejoin in the same mission:** gets back the same gig (keyed by unique net id), dead or alive.

## Server and client split

| Piece | Runs on | Replicated as |
| --- | --- | --- |
| Host switch | Server | GameState, everyone |
| Gig roll, progress, pay | Server | `UCrewGigComponent` on the player state, **owner-only** |
| The aura on the package | Owning client only | The gig component (owner-only) names the actor; the actor replicates as a plain crate |
| Threat meter | Server | Owner-only on the gig component; the tells (ticking, rattling, whine) as a coarse 0-3 level on the actor for everyone |
| Bomb timer, wires, blast | Server | Tell level, the blast as a multicast; hull zones as built |
| The loose Gnasher | Server-driven NPC (like the stowaway) | Standard character replication |
| Zap-O-Matic shots | Server (trace and hits) | Multicast for the beam and sound |
| Knock-outs and ragdolls | Server owns the state and timer; each machine runs the ragdoll pose | A `FKnockOutState` (until time, impulse) on the character; the capsule stays put on the server and is moved to where the body settles at get-up |
| Tether unhook | Server | The F6c outside state with cause Shoved |
| Saboteur and Foil counts | Server | Owner-only (the wrist card shows a survivor count to its owner) |
| Last-toucher record | Server only | Only in the reveal |
| Reveal | Server builds it at Payout | One multicast |

## Debug (not in Shipping)

`SideGigs Off|On|Rough`, `GigAssign <player> <Critter|Bomb|Gun|Saboteur|Foil>`, `GigStatus [server]` (never shows
others' gigs on a client), `Threat <0-100>`, `ThreatGoOff`, `BombTimer <s>`, `GnasherLoose`, `GnasherToAirlock`,
`ZapFire`, `KnockOut <player|pax id> [s]`, `Unhook <player>`, `RevealNow`, `ProfileShow`, `ProfileReset`. Log category
`LogSideGigs`. Never log a gig on a client.

## Tests (3-player PIE, again with 2)

**Stage 18**
- [ ] Throw a suitcase at a crewmate at 600 cm/s: 2 s ragdoll, items dropped, both machines see the same fall. Again
  within 4 s: a bonk only. A cup: a bonk only.
- [ ] Knock out a standing passenger and a seated pilot (ship coasts, AUTO flies on).
- [ ] Unhook a busy spacewalker: adrift with cause Shoved, beacon, tug. Victim holds Brace: refused.
- [ ] Rough-housing OFF: crew can't be knocked out or unhooked; passengers still knock down.

**Stage 19**
- [ ] `GigAssign` the Critter: only its owner can open the dossier; the aura shows only on the owner's machine (check
  the two clients side by side).
- [ ] Feed it through a flight; deliver it to the plaid coat: 400 GB in the profile.
- [ ] Let it go off: it runs, bites, heads for the airlock and opens it; the crew cycles it out: gig failed.
- [ ] Catch it and put it back: gig back on.

**Stage 20**
- [ ] Bomb: wind it through a flight and deliver; let it go off: hull zones Holed, deaths and knock-outs by distance;
  cut each wire.
- [ ] Gun: vent it; let it fire; take it out and fire it.
- [ ] Saboteur in a 3-crew: one crewmate dies: 150 GB; both die: sole survivor jackpot. Saboteur dies: nothing.
- [ ] Foil: paid per survivor, half when dead.

**Stage 21**
- [ ] The reveal shows every gig, every death with the last toucher, and the awards.

## Content needed

art-director brief and tone pass; pipeline-artist builds:
- Crew lockers, the dossier (four looks: shady pet shop, unmarked, violin society, Lunar Lines letterhead, plus Gibby
  Insurance), the wrist card.
- The owner-only gold aura material and the Gibby sticker decal.
- The pet carrier, the Lunar Gnasher (an original creature: dog-sized, round, too many teeth, low poly, three
  animations: run, bite, spin the wheel), the CLOCKWORK PARTS crate with the hidden clock hatch, key and two wires, the
  violin case and the Zap-O-Matic (a 60s toy-like ray gun), depot locker row with locker 13, the plaid-coat contact and
  the violinist (reuse passenger bodies with new outfits).
- The blast VFX (cartoon, a big puff and flying rivets, never gory), the ray beam.
- Sounds: ticking, the bell, rattling, growls, the whine, the zap, bonks, the knock-out thud.
- Text: dossier wording, reveal lines, award names (art-director tone pass: dark, but cheery 1960s corporate).

## Owners

- **gameplay-coder:** the gig component, dossiers, the roll, the snooze meters, the bomb and gun logic, the Gnasher's
  brain (on the stowaway's), the Saboteur and Foil counts, pay, the reveal, debug.
- **physics-netcode:** knock-outs and the replicated ragdoll, thrown-object hits on crew, the unhook, the blast impulse,
  the Gnasher's movement and being carried.
- **economy-designer:** gig pay, the fees (animal control), award pay, the balance check.
- **art-director / pipeline-artist:** the content list.
- **editor-operator:** lockers, the depot contacts and locker row, tests.
- **reviewer-qa:** check no gig data reaches a non-owner, ragdoll sync with lag, `Docs/Mechanics.md`.

## Parked (from the 17 Dec spec; can come back as light gigs)

Joyride, Docking Photo, Fizz Pusher, Secret Shopper, Insurance Photo, Human Cannonball, Souvenir Hunter, Stowaway's
Friend, Mascot Duty, Crate Whisperer. They fit the new framework as "light" dossiers with small pay if Jake wants
variety between the dangerous ones.

## Design calls made (19 Dec 2026, Claude while Jake was away; change any)

1. Rough-housing is always on (host can switch it off): knock-outs of 1-3 s by hit speed, 4 s immunity after, light
   things only bonk, never lowers Health.
2. Unhooking a tether takes a 1.5 s hold and the victim can stop it by bracing.
3. Gig chance 50% in a pair, 70% in 3-4; at most one Saboteur (3+ crew only), at most one live threat per two players,
   the Foil only when there is something to foil.
4. Smuggled things are ordinary cargo with a gold aura only the smuggler sees, and tells that anyone can notice.
5. The Critter (stage 19) goes first because it reuses the stowaway brain and the built airlock and blowout.
6. Bomb: a wind-up timer, a one-shot wire choice that fails the gig either way, a blast that holes hull zones and kills
   within 4 m. Gun: fires on its own when overcharged, and anyone can use it once the case is open.
7. Saboteur counts everyone including NPCs, must survive, per-death pay plus a jackpot for 0 or 1 other survivors.
   Foil is paid per survivor, half if dead.
8. Gig pay is personal Gibby Bucks only; the team pays through the normal bills, with no cap.
9. The reveal stays, with deaths and a last-toucher line; new awards replace the hotline ones.
