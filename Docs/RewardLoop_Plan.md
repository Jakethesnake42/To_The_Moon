# Reward Loop Plan: the bank, the catalogue, cosmetics and ship upgrades (milestone 5)

**Status (25 Dec 2026): R1 built (company save and bank); R2 built (the Hangar and the Wish Book), reviewed by reading, needs playtest ("R2 playtest checklist"); R3-R5 spec only.** Owner: game-designer, numbers by economy-designer. The build spec for
the part of milestone 5 that `Docs/Roadmap.md` said "still needs a spec": the company bank, the shop, cosmetics and ship
upgrades, with the roof pillbox asteroid blaster (`Docs/ShipLayout_Plan.md` section 11) as the first big upgrade. Every
design call here was made by Claude while Jake was away and is marked **[Claude, 18 Dec 2026]**; the full list is in
"Design calls" at the end. Change any.

Numbers live in `Data/Milestone5_Rewards.csv` (bank, wallet and shop tunables) and `Data/Catalogue.csv` (every item,
price and unlock), checked by `Tools/EconomySim/reward_sim.py` (rules W1-W9, all pass with 1, 2, 3 and 4 players).

## What this builds on

- **Vision:** "completed missions unlock cosmetics and ship upgrades; money buys repairs, upgrades, new rooms". Each
  upgrade removes one kind of chaos, never all of it. One cabin that visibly gets nicer. Cosmetics are pure fun and a
  money sink.
- **Economy balance pass (PR 21, `Docs/Economy.md` "Other decisions in this pass" 4 and 5):** no game over. The bank can
  go below zero, floored at -2,500, with an "Easy Credit interest" line (10% of the debt, at least 50) on each statement
  while in debt, and the shop is closed while in debt. Pay per minute is the milestone 5 yardstick. "Progression feel":
  the first upgrade after the first or second run.
- **Side gigs (`Docs/SideGigs_Plan.md`):** a personal wallet of Gibby Bucks (GB) that only buys personal cosmetics and
  lives in each player's own profile save; team things (bank, upgrades, upgrade vouchers) live in the host's company
  save; a voucher is 15% off one ship upgrade, at most 3 held; an owned cosmetic reward turns into 100 GB. Catches,
  fines and gig rewards never touch the team bank (Jake's rule).
- **The pillbox (`Docs/ShipLayout_Plan.md` section 11, Jake 17 Dec 2026):** bought from the milestone 5 upgrade shop once
  unlocked; the first "big toy": a few runs of savings, not one; no cash per rock. Its roof mount is built (capped) in the
  4F layout pass. P3 ("the upgrade in the shop, its price and unlock") is this plan's stage R3.
- **Suit colours (Jake, 17 Dec 2026, `Docs/EVA_Plan.md` "The suit"):** every player has their own suit colour from
  eight, **red, yellow, green, blue, purple, white, black, orange**, picked in their profile, never shared in one crew; a
  joining player whose colour is taken gets the next free one in list order; the server assigns and replicates it.
  Helmet band and pips stay as the colour-blind marker; the black suit gets a light trim.
- **Art (`Docs/ArtStyle.md`):** the cabin progresses through modular swaps on fixed sockets (refs 11-15); crew
  customisation (hats, badges, antennae, uniform variants) is a mission reward; Gibby bobbleheads and plush are
  "great physics props and cosmetic rewards".

## Goal and player fantasy

"We're a real airline now!" After every run the money goes somewhere you can see: into Gibby's ledger, then out again
through a 1960s mail-order catalogue, onto your ship and onto your head. The ship you fly in run 10 is visibly yours:
your paint, your lava lamp on the dash, a glass gun dome on the roof, padded seats in the cabin. Your alien is visibly
you: your suit colour, a fez, flame decals on your helmet.

Two pockets, two kinds of fun:
- **The company bank (credits)** belongs to the crew. It buys ship upgrades, ship paint and cabin decor. Spending it is a
  crew decision, so it needs two signatures.
- **Your wallet (Gibby Bucks)** is yours. It buys personal cosmetics. Nobody can stop you buying a propeller beanie.

## The loop at a glance

1. **Run** (as today): board, check, launch, fly, arrive, unload or round up, refuel, depart.
2. **Statement** (the results screen, built): every line, the net, Gibby's stamp.
3. **Ledger** (new, a strip under the statement): opening balance, this run's net, Easy Credit interest if any, closing
   balance; new unlocks and commendations ("NEW IN THE CATALOGUE: Rock-Buster Pillbox!"); each player's Gibby Bucks
   (owner-only: you see your own).
4. **The Inside Story** (side gigs reveal, stage 21 after the 19 Dec 2026 redesign, `Docs/SideGigs_Plan.md`).
5. **CONTINUE** (host, built) now leads to **the Hangar**, not straight to the boarding gate.
6. **The Hangar** (new, untimed): the crew stands on the pad by their ship. The catalogue kiosk, the paint booth and
   each player's locker mirror are here. Buy, fit, admire, argue.
7. **OPEN THE GATE** (host pulls a big lever by the gate): the boarding clock starts and the next run begins exactly as
   today.

Nothing in a run changes because of the reward loop except what you bought.

## 1. The bank

**[Claude, 18 Dec 2026]**
- **A company** is one save on the host's machine (`UTTMCompanySave`, 3 slots, named on creation: "Gopher Spacelines
  Franchise #0042" by default, the host can rename it). It holds the bank, owned upgrades and ship cosmetics, the chosen
  paint, vouchers, the company record (below) and the Easy Credit state. Friends who join play for the host's company; a
  friend who hosts plays for theirs. Personal things (Gibby Bucks, personal cosmetics, suit colour, ribbons) follow the
  player in their own profile save (`UTTMProfileSave`, as SideGigs says).
- **Start: 1,000 credits**, "Gibby's start-up float". Enough for a lava lamp on day one, not an upgrade; one run later a
  crew of any skill can afford the first upgrade (W1, W2).
- **When money moves:** the run's net is added to the bank **when Payout starts** (the same moment side gig rewards are
  saved, SideGigs "When rewards are paid"), and the company save is written at once. A host who quits during the
  results loses nothing. A host who quits mid-run loses the run (it was never paid); the bank is as it was at the last
  Payout.
- **Debt (Economy decision 4, kept as decided):** the bank can go below zero. On each statement that ends in debt,
  a **"Gibby's Easy Credit interest"** line takes 10% of the debt (at least 50). The debt is **floored at -2,500**
  (-2,000 for a solo crew, see "Numbers"); anything below is written off with the line "Gibby forgives. Gibby never
  forgets." While the bank is below zero **the team side of the catalogue is closed** (a red CREDIT HOLD stamp across its
  pages). The personal side never closes: a crew in debt can still buy hats with Gibby Bucks.
- **No upkeep, no wages, no rent.** The only things that take credits are runs (their bills), Easy Credit and the
  catalogue. A clean crew's bank will grow past what the first catalogue can absorb; that is fine for the first playable
  (see "The long tail").
- **Joins and drops:** a joining client gets the company's replicated state (bank, owned items, paint, record). The
  bank is never split or carried away by a leaving player.

## 2. The Hangar (between runs)

**[Claude, 18 Dec 2026]**

> Updated for the build in "R2 build spec" (section 12, 25 Dec 2026): the Hangar is held on the Gate 3 deck at Gibby Field, crates are locked until the gate opens, and the debug `MissionStart` skips it.
- After CONTINUE the next run's level loads (as today) but holds in **the Hangar**: no clock, no passengers or freight
  at the gate yet, the boarding gate's shutter down. Players spawn on the pad. Everything they bought is already on the
  ship.
- **What is there:**
  - **The catalogue kiosk** ("GIBBY'S WISH BOOK", a 60s mail-order catalogue on a lectern with a pneumatic tube behind
    it) by the gate.
  - **The paint booth**: a lever on a ladder truck by the ship's nose. Pick an owned livery; a mechanical spray arm
    sweeps the hull (3 s), done.
  - **Each player's locker mirror** (the crew locker from SideGigs stage 17, or a mirror on a stand until it exists):
    put on and take off owned personal cosmetics, and see your suit colour.
  - **The contract board** (Should; the Vision's "contract board"): until it exists the host's run type carries over
    as today.
  - **The gate lever:** the host pulls OPEN THE GATE (hold 1 s, so it is not pulled by accident). Boarding starts with
    its full clock.
- **Implementation note for gameplay-coder:** the Hangar is **not a new `EMissionPhase`**. Code compares phase ordinals
  (`ToTheMoonHUD.cpp`, `PreflightChecklistComponent.cpp`, `EvaAirlock.cpp`, `PassengerCharacter.cpp`,
  `PassengerManifestComponent.cpp`), so an appended value would read as "after Arrival" and one inserted before Boarding
  would shift saved template data. Keep the phase `None` while in the Hangar with a replicated `bInHangar` on the
  director's phase state, and start Boarding from the gate lever (the same path `StartMission` uses today). See
  `Docs/Gotchas.md`.
- **Solo:** the gate lever is yours. **Debug:** a `TTM.SkipHangar 1` console variable keeps today's straight-to-boarding
  flow for the test scripts.

## 3. Gibby's Wish Book (the catalogue)

**[Claude, 18 Dec 2026]**

> R2 builds the team side with two items (lava lamp, bobblehead), one pending order at a time, returns by the requester or host, and no vouchers; see "R2 build spec" (25 Dec 2026).

**How it looks:** a fat catalogue on the lectern. Use it and the camera settles on the open pages (the rest of the crew
sees you leafing through it, pages flipping). Tabs on the side: **SHIP** (upgrades), **LIVERY & CABIN** (ship
cosmetics), **YOU** (personal cosmetics). Each item is a 60s ad illustration with a price tag, a one-line pitch ("The
Rock-Buster Pillbox! Because space is FULL of rocks!") and what it does in plain words. Locked items are printed in
grey with **COMING SOON TO YOUR DEPOT** and their unlock progress ("Fly 3 runs through an asteroid field: 1/3").
Owned items carry a SOLD stamp. Two or more players can read it at once; each has their own page.

**Ordering from the company (SHIP and LIVERY & CABIN):**
1. Any player fills in a requisition: pick the item, press ORDER. A paper slip shoots up the tube with a thunk and the
   order shows on every player's HUD: "Zib wants the Rock-Buster Pillbox (7,500). Countersign at the Wish Book."
2. **A second player countersigns** (hold Use on the lectern 1 s) within **20 s**. Then the price leaves the bank, the
   item is fitted, and a cheer plays. No countersign in time: the order lapses, nothing is spent. A solo crew needs no
   countersign.
3. **The host can cancel** any pending order (it is their company save).
4. **Returns:** any company purchase can be returned at the Wish Book for the **full price until the gate opens**
   ("Gibby's 100% Satisfaction Guarantee*. *Until the gate opens."). After that it is yours. This keeps a mis-click or a
   rash buy cheap without making the shop a trading game.
5. **Vouchers** (from side gigs): an order for a ship upgrade (not paint or decor) can use one voucher for 15% off. The
   requisition shows "Use a Gibby voucher? (2 held)". A returned item gives the voucher back.
6. The order is refused if the bank would go below zero, or while on CREDIT HOLD.

**Fitting:** a ship upgrade or decor is fitted the moment it is paid, in the Hangar, by "Gibby's Fit-Out Crew": a puff
of smoke, a clatter, a clipboard sign hung on the part ("FITTED BY GIBBY'S FIT-OUT CREW (MOSTLY)") that falls off when
first touched. Upgrades are always on once owned (no loadout to manage); paint is the one thing you choose.

**Ordering for yourself (YOU tab):** pick an item, press BUY. Your own Gibby Bucks, no countersign, no returns
(Gibby Bucks are personal and the stakes are a hat). The item goes onto your locker mirror's rail.

## 4. Unlocks, the company record and commendations

**[Claude, 18 Dec 2026]**

**The company record** (in the company save, shown on a framed certificate by the Wish Book): runs completed, passenger
runs (passenger and mixed), runs through an asteroid field, EXEMPLARY stamps, plates welded, spacewalks, rocks busted.
**Every finished run counts, whatever the stamp.** A SEE ME run still moves the record, so a struggling crew still sees
new things arrive.

**Unlocks** are per item (`UnlockType` and `UnlockCount` in `Data/Catalogue.csv`): `None` (on sale from the start),
`RunsCompleted`, `PassengerRunsCompleted`, `FieldRunsCompleted`, `ExemplaryStamps`, `PlatesWelded`, `SpacewalksCompleted`,
`RocksBusted`, plus `Commendation` and `GigReward` (never sold). An item can also `Require` another (the Cool-Jet Barrels
need the pillbox). Unlocks are permanent for the company.

**Commendations: mission rewards that are free** (the Vision's "completed missions unlock cosmetics"). Awarded on the
ledger strip with a little Gibby fanfare:

| Commendation | When | Reward |
| --- | --- | --- |
| Welcome Aboard | First run completed, any stamp | Dashboard Gibby bobblehead (cabin decor, a physics prop on the cockpit dash: it wobbles with felt motion and can be knocked off) |
| Framed by Gibby | First EXEMPLARY stamp | "Framed by Gibby" badge for **every player in that crew** (personal, added to each profile) |
| Rock Hound | First run with 0 damaging hits in a field | 100 GB to every player in that crew |
| Ten-Run Club | 10 runs completed | 1,000 credits ("A token of Gibby's esteem. Do not spend it all at once.") |
| Full Cabin | First passenger run with every passenger Happy | Shag carpet unlocked and its price halved for this company |

Personal commendation rewards (badges, GB) go to the players who were in the crew on that run, through the same
owner-only path as side gig rewards.

## 5. Ship upgrades

> The effects of the first three are re-stated against the built code in "R3 build spec" (section 12, 25 Dec 2026): the Quick-Ratchet self-latches crates set down by hand before lift-off and halves hand strapping, Padded Seats make mood losses x0.6 while seated (mood has no steady fall), the Long Hose is the depot hose at 18 m plus a clamp that holds every other unbraced surge, "lighter" is dropped.

**Rules every upgrade follows [Claude, 18 Dec 2026]:**
1. **It removes one kind of chaos, never all of it** (Vision). It names the chaos it removes (`Removes` column).
2. **It is fun first, money second.** No upgrade pays for itself in saved fees in under 10 runs (W5), so buying is a
   choice, never the only sensible move, and a crew that never buys is not punished.
3. **It is visible:** something new on the ship, the HUD or the tool.
4. **It is always fitted once owned,** for every player, on every run type where it means something.
5. **The sims must still pass with it fitted.** When an upgrade is built, economy-designer adds it as a switch to the
   matching run sim and re-checks the R / P / D / M rules.

**The first catalogue** (`Data/Catalogue.csv`; prices in credits):

| Item | Price | Unlock | What it does | Chaos it removes | Status |
| --- | --- | --- | --- | --- | --- |
| **Quick-Ratchet Tie-Downs** | 1,200 | on sale | Strapping a crate takes half as long | Slow strapping under the boarding clock | Must |
| **Long-Reach Fuel Hose** | 1,500 | 2 runs | Hose 50% longer and lighter; pop-outs half as likely | The hose fight at the pump | Must |
| **Deluxe Padded Seats** | 2,000 | 1 passenger run | Seated passengers' mood falls 20% slower; the first visible cabin swap (teal tufted seats, ref 14) | Grumpy passengers on a long cruise | Must |
| **Rock-Buster Pillbox** | 7,500 | 3 runs through a field | The roof gun dome (section 6) | Asteroid damage (about half of it) | Must |
| Turbo Welder | 2,500 | 5 plates welded | Weld hold time x0.6 | Holding a plate square while the ship shakes | Should |
| Auto-Belt Seats | 3,500 | 3 passenger runs, needs Padded Seats | The seat belt sign buckles every seated passenger; they still unbuckle for wants | Belting by hand | Should |
| Cool-Jet Barrels | 2,500 | 50 rocks busted, needs the pillbox | Pillbox cooldown 4 s to 2.5 s | The overheated gun | Could |
| Ticket Scanner | 1,000 | 2 passenger runs | One look instead of a punch at the ticket check | Ticket punching (needs stage 8) | Later |
| Mag-Boots | 4,000 | 5 spacewalks | Walk the hull without the rail | Hand-over-hand EVA (needs hull walking) | Later |

The effect sizes (x0.5, 50%, 20%, x0.6) are PLACEHOLDERS for playtest; the prices are set against them by the sim's
money rules, not by what they save.

## 6. The Rock-Buster Pillbox in the shop (stage P3)

> Not part of R3 any more: the pillbox is its own stage, P1 -> P2 -> P3, after R3 ("R3 build spec", 25 Dec 2026).
> **Build spec: "Pillbox build spec" in section 12 (25 Dec 2026), which wins over this section.** Two things below are
> out of date: as built **no run has a field** (the switch-on stage S1 turns it on, `Docs/SwitchOn_Plan.md`), and there are **no vouchers** (no
> source since R2). The template flag `bHasPillbox` is dropped: the pillbox reads `IsOwned(UPG_Pillbox)` from P1.

Everything about how it plays stays in `Docs/ShipLayout_Plan.md` section 11 (P1 dome and seat, P2 shots, heat, split
rocks). This is its place in the reward loop **[Claude, 18 Dec 2026]**:
- **Unlock: 3 runs through an asteroid field**, any stamp. The ledger says "NEW IN THE CATALOGUE: the Rock-Buster
  Pillbox! (Gibby noticed the dents.)" On the starter destination every run has a field, so this is run 3.
- **Price: 7,500.** A clean pair owns it around run 6 (90% by run 6), a clean solo crew around run 7, a sloppy pair
  around run 13. That is about 3 clean cargo runs of savings (2.4 runs of a clean pair's mixed career): the first big
  toy, a few runs, not one (W3, W4).
- **It is a toy, not an investment, on the starter field, and that is on purpose.** The sim says the measured starter
  field costs a clean crew only about 30 (cargo) to 70 (passenger, with moods) a run in damage, against 100 hazard pay.
  At the design target (a busy gunner halves the hits) the pillbox saves about 15-35 a run: 200+ runs to pay back. It is
  bought because shooting rocks out of a glass bubble with your friends yelling is the most fun seat on the ship. Later
  destinations with denser fields (Bramblewick's debris field) are where it starts to save real money.
- **Before it is bought** the roof shows the capped mount with its FUTURE OPTION stencil and the ceiling hatch stays
  shut. **When it is bought** the Fit-Out Crew drops the dome onto the mount in the Hangar (a crane arm, a clunk) and the
  ladder unfolds under the hatch. The template flag `bHasPillbox` from P1 becomes "the company owns `UPG_Pillbox`"
  (debug: the flag still forces it on).
- **No cash per rock** (section 11). Rocks busted go into the company record ("Rocks busted: 7" on the results card),
  which unlocks the Cool-Jet Barrels at 50.
- **Vouchers apply** (15% off: 6,375).

## 7. Cosmetics

### 7a. Identity is free: suit colour, skin, head

**[Claude, 18 Dec 2026]** What makes your alien yours is never sold or locked:
- **Suit colour** (Jake's eight: red, yellow, green, blue, purple, white, black, orange) is picked in your profile and
  kept, never shared in one crew, assigned by the server (EVA_Plan rules). It is **never a catalogue item and never
  recoloured by one.** It shows on the EVA suit body and, from this plan on, also on the **collar and cuffs of the crew
  jumpsuit** (the jumpsuit stays Shuttle Orange; ArtStyle's "each player gets a colour stripe") so friends are told apart
  inside the ship too. You can change it in the Hangar at your locker mirror if the colour is free in this crew.
- **Skin tone** (ArtStyle's five) and **head shape** (round, bean, antenna, big-eyed) are picked at your first start
  and changeable at the mirror, free.

### 7b. Personal cosmetics (Gibby Bucks)

Slots, one item each: **hat**, **antenna accessory**, **helmet decal**, **suit trim**, **badge** (lapel), and a
**locker** item (decorates your locker, seen by the crew). The first set (`Data/Catalogue.csv`, YOU tab):

| Slot | Items (GB) |
| --- | --- |
| Hat | Propeller beanie 250, Bowler 250, Fez with tassel 250 (2 runs), Space cowboy hat 400 (5 runs, Should); Gibby aviator cap (Docking Photo gig, not sold) |
| Antenna | Antenna bobbles 150, Antenna rings 150 (2 runs, Should) |
| Helmet decal | Stars 150, Flames 250 (first EXEMPLARY), Gibby grin 250 (5 runs, Should) |
| Suit trim | Racing stripe 250, Chevrons 250 (first spacewalk), Polka dots 400 (5 runs, Should) |
| Badge | "Framed by Gibby" (commendation), Gibby lapel pin (Secret Shopper gig, Should) |
| Locker | Souvenir shelf (Souvenir Hunter gig, Should) |

**The colour rules (so suit colour stays the way to tell friends apart):**
- **Cosmetics never change the suit body or the player-colour collar and cuffs.** Trims and decals cover at most about
  a fifth of the suit and are drawn in neutral ink: Hull Cream or Chrome Trim on dark suits (black, purple, blue, red,
  green), Ink on light ones (white, yellow, orange). The art is one mask; the material picks the ink by suit colour.
- **Hats are neutral or brand colours** (Ink, Hull Cream, Walnut, Shuttle Orange, Cabin Teal), never one of the eight
  suit colours as their main colour.
- **Inside the bubble helmet your hat stays on,** squashed against the glass (scaled down a little, tilted). It is the
  joke, and it keeps your silhouette on the hull camera.
- **The reserved gameplay colours** (Hazard Red, Hi-Vis Yellow, Go Green, Signal Blue) are close to four of the suit
  colours. That is art-director's call (`Docs/ArtStyle.md`, the EVA brief): the suit swatches should be tuned off the
  reserved hexes so a red suit never reads as a fire. This plan only asks that no cosmetic adds a reserved colour.

**Equip:** at your locker mirror in the Hangar (and at the crew locker during a run's Boarding, Should). Your choices
are in your profile; on joining, your machine sends the server your equipped cosmetic ids, and the server replicates
them on your player state to everyone (like the suit colour). Unknown ids from a newer build are dropped.

### 7c. Ship cosmetics (company credits)

| Item | Price | Unlock | Status |
| --- | --- | --- | --- |
| Gibby Classic livery (Hull Cream, Shuttle Orange stripe) | free, the default | | Must |
| Moonbeam Cream and Teal | 1,500 | on sale | Must |
| Sunset Stripe | 2,000 | 3 runs | Must |
| Checkered Racer | 3,000 | 5 EXEMPLARY stamps | Should |
| Dashboard Gibby bobblehead | free | Welcome Aboard commendation | Must |
| Lava lamp (cockpit shelf) | 400 | on sale | Must |
| Shag carpet (cabin aisle) | 900 | 1 passenger run | Should |
| Plaid seat covers | 1,200 | 3 passenger runs, needs Padded Seats | Should |

Paint is a material swap on the hull (stripe and panel colour masks), never a change to the damage zones' readability:
the Hull Status Board, the damage lamps and the hazard ring at the rear door keep their colours on every livery. Decor
pieces sit on the cabin's fixed sockets (ArtStyle "Cabin progression") and the cockpit shelf; small decor is a physics
prop that wobbles with felt motion (it may fall off; it costs nothing and goes back on its socket at the next Hangar).

## 8. Gibby Bucks: where they come from

**[Claude, 18 Dec 2026]**
- **Gibby's Crew Allowance (new):** at Payout every player gets GB by the stamp: **EXEMPLARY 60, ADEQUATE 40, SEE ME
  20** (never zero). Solo crews get **x1.5** (they have no paying awards and half gig cash). It is personal money, it
  never touches the bank, and it is what makes cosmetics reachable for players who don't do side gigs.
- **Side gigs and awards** as SideGigs specs them (19 Dec 2026 redesign: smuggler pay 400-600, Saboteur and Foil pay
  by deaths and survivors, awards 25; the hotline fines and catcher bonus are gone, and gigs no longer pay cosmetics or
  vouchers, so the voucher rows wait for a new source).
- **Commendations** (Rock Hound 100 GB).
- An owned cosmetic given again turns into 100 GB (SideGigs).
- **Target (W7, W8):** a 250 GB cosmetic every 3-4 missions for a clean or sloppy player (every 2-3 in a crew of 3-4,
  where awards pay more), and no slower than every 6 missions for a chaotic crew that is locked out of the team shop by
  debt. Sim: a clean pair earns about 83 GB a mission each (a hat every 3.0 missions), sloppy 62 (4.0), chaotic 49 (5.1).

## 9. Co-op, authority and saves

| Thing | Who decides | Where it lives | Who sees it |
| --- | --- | --- | --- |
| Bank, record, unlocks, owned upgrades and ship cosmetics, paint, vouchers, Easy Credit | Server (host) | Host's `UTTMCompanySave` | Everyone (replicated on a new `UCompanyComponent` on the game state) |
| A company order: requisition, countersign, cancel, return | Server validates (bank, unlock, CREDIT HOLD, a different player countersigns, within 20 s) | Company save on success | Everyone (HUD line, cheer) |
| Fitting an upgrade or decor, paint | Server spawns or swaps the parts; replicated actors and a replicated paint id | Company save | Everyone |
| Gibby Bucks, personal cosmetics owned, equipped items, suit colour preference, skin, head | The player's own machine | That player's `UTTMProfileSave` | Balance: owner only (server sees the reported balance, SideGigs); equipped looks and the assigned suit colour: everyone, replicated on the player state |
| Allowance, commendation GB and badges | Server computes at Payout, sends owner-only | The player's profile save | Owner |
| A personal purchase | The player's own machine (checks its own balance), then tells the server the new equipped list | Profile save | Everyone sees the hat |

- Personal purchases are client-trusted, as SideGigs decided for the wallet: it is a co-op game among friends and GB
  only buy looks. Team money is never client-trusted.
- **Late joiners** in the Hangar can shop at once; during a run they see the ship as fitted.
- **The host leaves:** as today the session ends; the company save is as of the last Payout or purchase.

## 10. UI needed

- **Ledger strip** on the statement page: opening, net, Easy Credit, closing, unlocks and commendations, your GB line
  (owner-only). Red closing balance and a CREDIT HOLD stamp in debt.
- **Wish Book view:** tabs, item pages, price tags, COMING SOON with progress, SOLD stamps, ORDER / BUY / RETURN, the
  voucher tick box, CREDIT HOLD.
- **HUD lines:** pending order and countersign prompt with a 20 s bar; "Fitted: Rock-Buster Pillbox"; returns.
- **Locker mirror:** slots, owned items, the suit colour row with taken colours greyed and the holder's name.
- **Hangar prompt:** "Hangar: shop, paint, dress up. Host: pull OPEN THE GATE to start boarding." Bank balance in the
  corner.
- **Company menu** (main menu): new, load, rename, delete a company (3 slots).

## 11. Content needed (art-director brief first: `Docs/Art/RewardLoop_Brief.md`)

- Hangar dressing at the pad: the Wish Book lectern and pneumatic tube, the paint ladder truck and spray arm, the
  OPEN THE GATE lever, the framed company record, a locker mirror on a stand.
- Catalogue page art: one 60s ad illustration per item (can start as flat icons on a page template).
- Ship: two liveries plus Checkered (material masks), the bobblehead, lava lamp, shag carpet, plaid covers; the Padded
  Seats swap (refs 11-15); Quick-Ratchet straps, the long hose (variants of existing meshes).
- Personal: 4 hats, 2 antenna pieces, 3 helmet decals, 3 suit trims on one mask, 2 badges, the locker shelf.
- FX and sound: smoke puff and clatter for the Fit-Out Crew, the tube thunk, a cash register ka-ching, the Gibby
  fanfare for commendations, a "rejected" honk for CREDIT HOLD.

## 12. Build stages (one PR each)

| Stage | What | Owners | Test |
| --- | --- | --- | --- |
| **R1. Company save and bank** | `UTTMCompanySave` (3 slots), `UCompanyComponent` (replicated bank, record, owned ids), Payout writes the net, Easy Credit and the floor, the ledger strip, the company menu (or a debug default company) | gameplay-coder | 2 players: run, ledger matches the statement; quit at results and reload, bank kept; force a -4,000 run: Easy Credit line, floor, CREDIT HOLD |
| **R2. The Hangar and the Wish Book** | The Hangar hold on the Gate 3 deck (`bInHangar`, the gate lever, crates locked, debug skips), `DT_Catalogue` with an `InShop` column, the Wish Book with the lava lamp and the bobblehead, requisition, countersign, cancel, returns, CREDIT HOLD refusal, decor sockets. No vouchers (25 Dec 2026). Full spec: "R2 build spec" below | economy-designer (CSV), art-director (brief), gameplay-coder, pipeline-artist (import, placeholders), editor-operator (placement, tests) | See "R2 build spec", test list |
| **R3. The first three upgrades** | Quick-Ratchet, Long-Reach Hose, Padded Seats; `IsOwned`; the book's SHIP tab. **The pillbox moved to its own stage P1 -> P2 -> P3 after R3** (25 Dec 2026). Full spec: "R3 build spec" below | economy-designer (rows, copy, sims), gameplay-coder, physics-netcode (the set-down mark for the self-latch, 18 m hose check), pipeline-artist, editor-operator | See "R3 build spec", test list |
| **P1-P3. The Rock-Buster Pillbox** | P1 the bubble (a lookout seat, M1-M7 measured), P2 the gun (shots, heat, busts, splits, SAVES), P3 the shop (fields in real runs moved to the switch-on stage S1, before P1). Full spec: "Pillbox build spec" below | gameplay-coder, physics-netcode, pipeline-artist, editor-operator; economy-designer and art-director in P3 | See "Pillbox build spec", test list |
| **R4. Personal cosmetics and the allowance** | Allowance at Payout, the YOU tab, the locker mirror, equipped ids replicated, suit colour at the mirror, jumpsuit collar and cuffs, the colour rules in the materials | gameplay-coder; pipeline-artist the items | 3 players: each sees the others' hats and colours; a joiner with a taken colour gets the next free one; GB saved per machine |
| **R5. Ship cosmetics and commendations** | Paint booth and liveries, decor sockets, the five commendations | gameplay-coder; editor-operator; pipeline-artist | Paint seen by a late joiner; Welcome Aboard after run 1 |

**Smallest version worth playtesting:** R1 + R2 with the lava lamp and the bobblehead, then R3's Quick-Ratchet. Money
going in after a run and a lamp appearing on the dash after two people signed for it is the whole loop in miniature.

**Order with the rest of milestone 5:** R1 can start any time (it only reads the built payout). R2 before side gigs'
vouchers mean anything (stage 17 can ship first; vouchers sit in the host's profile until R1, as SideGigs says). The
pillbox in the shop needs P1 and P2 first.

### R1 build notes (gameplay-coder, 19 Dec 2026)

**What is built** (code in `Source/ToTheMoon/Company/`; numbers in `FCompanyTuning`, whose defaults are the Bank rows of
`Data/Milestone5_Rewards.csv`):
- **`UTTMCompanySave`** (server only). Slots `TTM_Company_1` to `_3`, user index 0. It holds the name, the bank, the
  record, `OwnedIds`, `PaintId`, `Vouchers` (empty until R2-R5) and the Easy Credit totals (statements in debt, interest
  paid, written off).
- **`UCompanyComponent`** on the game state, found with `Get`. Its `FCompanyNetState` replicates to everyone, late
  joiners included: slot, company, `bCreditHold`, this run's ledger and a change serial.
  - At BeginPlay the server loads the host's active company. With none on disk, it makes the default one in the first
    free slot and saves it.
- **Banking** (server):
  - The first build of this mission's run summary is "Payout starts". The component snapshots the opening bank and
    applies `ComputeLedger(opening, NetProfit, solo)`. It writes the save at once.
  - A later rebuild in Payout (a late fee) is applied again against the same opening. The bank moves once and the run
    is never paid twice. A rebuild that changes nothing writes nothing.
  - MissionStart clears the ledger and opens the next run.
  - It reads `FRunSummary::NetProfit` as built and never recomputes it.
- **The record:** R1 counts runs completed, passenger runs (passenger and mixed), field runs and EXEMPLARY stamps. Plates
  welded, spacewalks and rocks busted are saved as 0 until R2 counts them.
- **The ledger strip** (`URunResultsWidget`, local UI from the replicated state):
  - On the summary page, under the money line: the company name, then opening, this run, Easy Credit and "Gibby
    forgives", then BANK <closing> (red below zero) and a red CREDIT HOLD stamp.
  - The full statement ends with a COMPANY LEDGER section: every line, the write-off with "Gibby forgives. Gibby never
    forgets." and a CREDIT HOLD note.
  - The strip stays hidden until the ledger arrives, and refreshes on the company's change serial.
- **The company menu:** there is no main menu yet, so it is debug console commands on `AToTheMoonPlayerController`.
  They run on the server through `ServerCompanyCommand` and reply as `[Company]`. They are not in Shipping. Only the
  host may change the company (call 11); `CompanyList` and `CompanyTestFee` are open to everyone.
  - `CompanyList`, `CompanyNew <slot> [name]`, `CompanyLoad <slot>`, `CompanyRename <name>`, `CompanyDelete <slot>`.
  - `CompanyBank <n>`, also `TTM.CompanyBank <n>`.
  - `CompanyTestFee <n>`: a "Test fee (CompanyTestFee)" line on the statement, to force a loss.
- **Not built:** the HUD bank readout (optional; the strip and `CompanyList` show the bank).

**Calls where the spec is silent [Claude, 19 Dec 2026]:**
1. **The active company** is the slot saved most recently. Loading a company writes it, so the next session starts with
   it, and no separate index file is needed.
2. **"Payout starts"** means the first build of the statement in a mission: entering Payout, or Complete when a jump
   skips Payout.
3. **Rebuilds in Payout** apply against the opening snapshot, so the closing always equals opening + the shown net -
   Easy Credit + written off.
4. **Solo floor:** the crew on the statement (`CrewNames`) is one player.
5. **Rounding:** the interest is rounded to the nearest whole credit, then raised to the minimum. A tuned positive floor
   is treated as 0.
6. **CREDIT HOLD** = the bank is below `ShopClosedBelow` (0). It is replicated and set after every change, including
   `CompanyBank`. Nothing reads it until R2.
7. **Switching company mid-run** (`CompanyLoad` or `CompanyNew`):
   - The new company is not touched by a run already banked into the old one.
   - A run not yet banked pays into the company active at Payout.
   - `CompanyBank` likewise stops later rebuilds of the current statement from moving the bank.
8. **Deleting the active company is refused:** load another first.
9. **Names** are trimmed and capped at 48 characters. An empty name gets the default.
10. **Every new company** starts with the default name "Gopher Spacelines Franchise #0042", as the spec says, so two
    slots can share a name.
11. **Only the listen-server host changes the company** (review, 19 Dec 2026): the server checks `IsLocalController()`.
    - Host only: `CompanyNew`, `CompanyLoad`, `CompanyRename`, `CompanyDelete`, `CompanyBank` and `TTM.CompanyBank`.
      A client gets "Only the host can change the company."
    - Open to everyone: `CompanyList`, and `CompanyTestFee`, which is a run fee, not a company edit.
12. **A failed save is shown on three paths** (editor retest, 19 Dec 2026). A HUD notice alone was lost twice: the HUD
    keeps only the newest notice, and notices draw behind the results card.
    - **A replicated `bSaveFailed`** on `FCompanyNetState`, which everyone sees. It is set when a write fails and
      cleared by the next successful write. The bank stays in memory, and every later change tries the save again.
    - **The ledger strip** shows a red NOT SAVED tag under BANK. The full statement's COMPANY LEDGER adds "The company
      save failed: this bank is not on disk." `CompanyList` adds "NOT SAVED".
    - **A command whose save fails** appends " (NOT SAVED: the save failed)" to its own reply, and sends no separate
      notice. A `CompanyNew` whose first write fails keeps the new company active.
    - **A save with no command reply** (start-up, Payout banking) sends the host "[Company] Company save failed: the
      bank (N) is NOT saved (disk?)". It retries every 0.5 s, up to 20 times, until the host's controller exists.
    - **When no company could be loaded or made at start**, the host gets the same retrying notice: runs are not banked
      this session.
13. **A company switch clears the shown ledger.** `CompanyLoad` or `CompanyNew` mid-Payout takes the old run's ledger off
    the results screen. That run stays banked in the old company.

**Server and client:**
- Server: the save, loading, banking, the ledger math, CREDIT HOLD and the debug menu.
- Every machine: the strip and the section on the results screen, from the replicated state.
- A client never reads or writes a company save.

### R1 playtest checklist (reviewer-qa, 19 Dec 2026)

Solo:
- [ ] `CompanyList` on a clean machine: one company in slot 1, bank 1,000. Fly a cargo run: results strip reads opening 1,000, run +net, BANK 1,000+net; quit on the results screen, restart: the same bank.
- [ ] Quit mid-run (before Payout) and restart: the bank is unchanged.
- [ ] `CompanyTestFee 4000` early in a run: strip shows Easy Credit and Forgiven, closing -2,000 (solo floor), CREDIT HOLD stamp. Fly a profitable run from there: interest is still taken while the bank stays negative.
- [ ] `CompanyNew 2 Test Co`, `CompanyLoad 1`, `CompanyDelete 2`, `CompanyDelete 1` (refused: active). `CompanyRename`.
- [ ] Delete the save files by hand with the game closed, start: a new default company; with a hand-corrupted `TTM_Company_1.sav`: a new company in slot 2 and a warning, no crash.

Two players:
- [ ] The client sees the same strip and BANK on the results screen as the host; the ledger adds up on both.
- [ ] The client runs `CompanyBank 5000`: the host's bank changes and saves (non-Shipping only). Confirm a Shipping build ignores it.
- [ ] A late joiner at the results screen sees the ledger and bank.
- [ ] Crew of two with a loss to -4,000: floor -2,500, not -2,000. Drop one player before Payout: floor -2,000.

With lag:
- [ ] Continue at the results while the client's ledger is still arriving: no stale ledger shows in the next run.

Try to break it:
- [ ] Trigger a late fee after Payout starts (late arrival fee, `CompanyTestFee`): the bank moves once to the new closing, and the save has the new value.
- [ ] `MissionJump Payout` twice, `NextRun` twice quickly, `MissionStart` mid-run: each run banks once.
- [ ] `CompanyLoad 2` while on the results screen, then end the run: the new company is not charged for the old run.
- [ ] Kill the process during the results screen: the bank is the closing, not the opening (saved at Payout start).

### R2 build spec: the Hangar and Gibby's Wish Book (25 Dec 2026, ready to build)

Every call here is **[Claude, 25 Dec 2026]** unless marked. It updates sections 2, 3 and 9 to what has been built since
18 Dec (R1, the Earth launch at Gibby Field, the dome terminal, mixed runs, stage 17 V1-V5); where they differ, this
section wins. One PR.

#### What changed since 18 Dec, and what it means for R2

| Built since | What R2 does with it |
| --- | --- |
| **R1** (`Company/`): `UCompanyComponent` on the game state, `FCompanyNetState` replicates the whole `FCompanyData` (bank, record, `OwnedIds`, `PaintId`, `Vouchers`, Easy Credit, pending flight) plus `bCreditHold`, `bSaveFailed`, the run ledger and `ChangeSerial`; host-only company edits (`IsLocalController()`); `WriteSave` with the NOT SAVED path | The Wish Book reads all of it from the replicated state. Purchases write the save through `WriteSave` and show NOT SAVED the same way. `OwnedIds` already exists, saves and replicates: R2 adds **no new saved field**. |
| **Earth launch E1-E6:** home is **Gibby Field**, the ship parked at **Gate 3** (exterior HomeDock), the Gate 3 deck at hold-floor height holds the departure board, passenger queue, BAG DROP and the crate pallets; "Start engines" is off-block, then the taxi | The Hangar is held **on the Gate 3 deck at Gibby Field**, before off-block. Nothing about the taxi changes. |
| **Dome terminal (T1-T4):** the arrival end at the depot, a flip board and horn | Not the Hangar: the dome is where runs end, the Hangar is where they start. R2 doesn't touch it. |
| **Mixed runs, the Turnaround (14b):** shore leave inside Cargo Unload at the depot | Nothing in R2. A mixed run's CONTINUE goes to the Hangar like any other; the run type carries over as today. |
| **Stage 17 V4:** death fees (250, +150 no body, Lone Crew Policy 500), TOTAL LOSS bills everything (in flight usually ends on the floor), the abandoned flight billed on load | A crew after a TOTAL LOSS reaches the Hangar on the debt floor and **on CREDIT HOLD**: the Wish Book is closed for them, the gate still opens. An abandoned flight is applied on load before the first Hangar, so the book shows the real bank. |

#### Where the Hangar is, and how it fits the phase flow

**Place:** Gibby Field, the **Gate 3 deck**, with the ship at the gate (exterior HomeDock, nav Parked, rear cargo door
open as `MissionStart` leaves it). Not the pad or the dome. Players walk out of the hold onto the deck.
- **The Wish Book lectern** (with its pneumatic tube) stands on the deck by the departure board, clear of the passenger
  queue, BAG DROP and the crate pallets. editor-operator picks the spot in `Lvl_CargoRun` and `Lvl_PassengerRun`.
- **The OPEN THE GATE lever** stands at the deck's passenger entrance (where the queue comes in from the terminal), on
  a yellow-and-black post, with a GATE CLOSED shutter or rope across the entrance while the Hangar holds.
- **The fitted decor** is aboard: the lava lamp on the cockpit shelf, the bobblehead on the pilot's dash.

**Flow (server):**

```
Payout  --host CONTINUE (ServerRequestNextRun)-->  StartMission(run type)
   StartMission: phase list, run type, OnMissionStarting + OnMissionStarted (every reset as today:
   exterior HomeDock, crates on pallets, suits back, vitals full, the dead respawn)
   then, NEW: if the Hangar is on, stop here:  phase None + bInHangar = true   <-- THE HANGAR (untimed)
   host pulls OPEN THE GATE  -->  bInHangar = false, EnterPhaseAtIndex(0)  -->  Boarding (full clock) --> as today
```

- The Hangar is **not a new `EMissionPhase`** (phase ordinals are compared all over the code, `Docs/Gotchas.md`). The
  phase stays **None** with a new replicated `bInHangar` on the director's `PhaseState`. `StartMission` is split: all of
  today's work, then either `EnterPhaseAtIndex(0)` (no Hangar) or the hold. `ServerOpenGate` does the
  `EnterPhaseAtIndex(0)` later.
- Because the phase is None, `IsMissionActive()` is false in the Hangar: no timers, no fees, no vitals drains, no
  checklist, "Start engines" refused, the V3 all-dead check off. The solo x1.25 timer is read when the gate opens (the
  crew size then counts), and the join/leave rescale of Boarding works as today.
- **When the Hangar runs:** after every CONTINUE, and at the first auto-start of a session (`bAutoStartMission`), so a
  crew can shop before their first run.
- **When it doesn't:** the debug `MissionStart [type]` command skips it (so every existing test script keeps working);
  `MissionStart <type> hangar` enters it. A console variable `ttm.SkipHangar 1` skips it everywhere (scripts that use
  `NextRun` or auto-start).
- **Crates in the Hangar** sit on their pallets but cannot be grabbed ("Freight is still being counted. Open the gate
  first."), so nobody loads the hold before the Boarding clock starts. Passengers and their bags arrive when Boarding
  starts, as today (the manifest opens on the Boarding phase change).
- **The departure board** (Gate 3) reads `GATE 3  CLOSED  /  BOARDING SOON`; the Next step line reads "Hangar: shop at
  the Wish Book. Host: pull OPEN THE GATE to start boarding." (non-host: "... <host name> opens the gate."). The bank
  shows in the top corner while in the Hangar.

#### R2 scope (one PR): the smallest version worth playtesting

**Must**
1. **The Hangar hold** as above: `bInHangar`, `ServerOpenGate`, the split `StartMission`, crates locked, the debug skips,
   the HUD line and bank readout, the board text.
2. **The gate lever** (`AHangarGateLever`): host holds Use 1 s. Others get "Only the host can open the gate (<name>)."
   Solo: you. Pulling it cancels any pending order and ends the return window.
3. **The catalogue data:** a row struct matching `Data/Catalogue.csv`, imported as `DT_Catalogue` (headless import), with
   a new column **`InShop`** (1 = listed in this build). R2 lists two rows: `DECOR_LavaLamp` (400) and
   `DECOR_Bobblehead` (0). Every other row stays out of the book until its stage flips `InShop`.
4. **The Wish Book** (`AWishBookLectern` + a local Slate/UMG panel, mouse UI like the results screen): Use opens it, Esc
   closes it, the player stands still while reading. One page per listed item: name, price, pitch, and ORDER; owned
   items show SOLD and (in the window) RETURN; locked items are grey with **COMING SOON TO YOUR DEPOT** and the progress
   ("Complete your first run: 0/1"). The bank and a red **CREDIT HOLD** stamp across the page in debt. Two or more
   players can read at once.
5. **Requisition and countersign** (team items):
   - ORDER sends `ServerWishBookOrder(ItemId)`. The server checks: in the Hangar; listed and unlocked; not owned; no
     other order pending (one at a time per company); not CREDIT HOLD; `Bank - Price >= ShopClosedBelow` (0).
   - **Solo** (exactly one connected player): paid and fitted at once.
   - **Two or more:** a pending order (`ItemId`, price, requester, server end time) replicates; every HUD shows "Zib
     wants the Lava lamp (400). Countersign at the Wish Book. 0:17". **Another** player holds Use on the lectern 1 s
     within **20 s** (`Shop.CountersignSeconds`, `FCompanyTuning::CountersignWindowSeconds`). The server re-checks
     everything at the countersign, then takes the price, adds the id to `OwnedIds`, writes the save, and plays the
     tube thunk and the till. The requester can't countersign their own order.
   - **Lapse:** 20 s with no countersign: "Order lapsed. Nothing was spent."
6. **Cancel:** the requester or the host can cancel a pending order (CANCEL on the pending page, or Use on the lectern
   while it is yours). The requester leaving cancels it.
7. **Return:** "Gibby's 100% Satisfaction Guarantee*. *Until the gate opens." Anything bought in this Hangar visit can
   be returned at the book for the full price paid: the requester or the host, no countersign (it only puts money
   back). Returning removes the id, refunds the bank, writes the save. The return list is server-only for this visit
   and is not saved: a host who quits in the Hangar keeps the purchase.
8. **Refusal in debt:** with `bCreditHold` the book's ORDER buttons are greyed and the server refuses ("CREDIT HOLD: the
   team side is closed until the bank is back above 0.") with the "rejected" honk. One rule for every team item,
   the 0-credit bobblehead too. An order that would take the bank below 0 is refused the same way ("Not enough in the
   bank: <bank> of <price>."). Returns are always allowed (they only add money).
9. **Fitting:** `ACompanyDecorSocket` actors placed aboard with an `ItemId` (cockpit shelf: lava lamp; pilot's dash:
   bobblehead). Each machine shows its decor when the replicated `OwnedIds` holds the id, so late joiners and every
   later run see it with no new replication. A small smoke puff and a clatter when it appears (local, from the
   change). Not grabbable in R2.
10. **Unlocks from the record:** `UnlockType` / `UnlockCount` / `Requires` read against the replicated `FCompanyRecord`
    and `OwnedIds`. The bobblehead is `RunsCompleted 1` in R2 (economy-designer row change; R5's Welcome Aboard
    commendation later gives it free).
11. **Debug (not in Shipping):** `WishBookList` (items, state, unlocks), `WishBookOrder <id>`, `WishBookSign`,
    `WishBookCancel`, `WishBookReturn <id>`, `HangarOpen` (as the lever), `CompanyGive <id>` / `CompanyTake <id>`
    (host only, like `CompanyBank`), and a headless `ttm.WishBookTest`.

**Should:** the Fit-Out Crew clipboard sign that falls off when touched; the lava lamp's blobs moving; the
bobblehead's head wobbling with felt motion (cosmetic, local).
**Could:** other players see the reader's pages flip; the framed company record by the lectern.

**Not in R2** (later stages): vouchers (no source exists since the side gig redesign; the field stays 0), ship upgrades
and the pillbox (R3), the YOU tab, Gibby Bucks, the allowance and the locker mirror (R4), the paint booth, liveries,
commendations and the record counters for plates, spacewalks and rocks (R5), the contract board.

#### Server and client authority

| Piece | Server | Owner client | Every client |
| --- | --- | --- | --- |
| Hangar hold, `bInHangar`, gate lever | Decides; `ServerOpenGate` host-only (`IsLocalController()`) | Lever prompt | `bInHangar` on `PhaseState` (replicated) |
| Crates locked | Refuses the grab | Refusal text | Nothing new |
| Catalogue rows | Reads `DT_Catalogue` | Reads the same table (static data) | Same |
| Unlock state | Computes from the record | Computes the same from the replicated record for the page | Same |
| Order, countersign, cancel, return | Validates every step (Hangar, listed, unlocked, owned, one pending, CREDIT HOLD, bank, different signer, window); moves the bank; writes the save | Sends the request; shows the reply | Pending order on `FCompanyNetState` (new, not saved): item, price, requester, end time, serial; the HUD line |
| Return list | Server only (this visit) | RETURN shown from a replicated "bought this visit" id list on `FCompanyNetState` (not saved) | Same |
| Decor shown | Nothing (no actor spawned) | Shows from `OwnedIds` | Same |
| Save | `WriteSave` after every purchase and return; NOT SAVED path as R1 | Nothing | `bSaveFailed` as R1 |

A client never reads or writes a save, never moves money, and never decides an unlock (R1's rule).

**Save fields:** none new. `OwnedIds` (already `SaveGame` and replicated) gets the item ids. `SaveVersion` stays 2. The
pending order and this visit's purchase list are replicated but not saved.

#### Touched built systems and their regression checks

| Built system | What R2 does | Check |
| --- | --- | --- |
| Mission director `StartMission`, auto-start, `NextRun`, CONTINUE | Split; Hangar hold | A full cargo, passenger and mixed run each through CONTINUE, Hangar, gate, Boarding; the debug `MissionStart` still goes straight to Boarding; Boarding's timer is full and solo x1.25 is read at the gate |
| Boarding timer rescale on join and leave | Starts at the gate | A friend joins in the Hangar, then at Boarding |
| Cargo manifest and grab | Crates locked in the Hangar | Crates grabbable at Boarding; carry test headless |
| Passenger manifest and queue | Opens at Boarding (unchanged) | Passengers arrive only after the gate opens |
| Pre-flight checklist, Start engines | Refused in the Hangar (phase None) | Start engines works in Pre-flight |
| R1 banking and the ledger strip | Purchases move the bank between runs | Bank after a run, then a purchase, then the next run's opening matches; quit in the Hangar keeps the purchase |
| Stage 17 V2/V3 MissionStart (dead respawn, vitals reset) | Runs before the Hangar hold | Two dead at Payout, CONTINUE: both alive in the Hangar |
| V4 abandoned flight | Applied on load | Quit after lift-off, reload: Hangar shows the billed bank and CREDIT HOLD if below 0 |
| HUD Next step line, departure board | Hangar text | Boarding text unchanged after the gate |
| Test scripts (`Tools/Tests/...`) | Skip via the debug `MissionStart` or `ttm.SkipHangar 1` | The headless suites (vitals, crewbody, jets, valve, taxi) still pass |

#### Test list (2 players, listen server + 1 client; then solo)

- [ ] CONTINUE: both land in the Hangar on the Gate 3 deck; phase None, no timer; the board reads GATE 3 CLOSED; the
  crates won't lift; Start engines is refused.
- [ ] Client orders the lava lamp: both HUDs show the pending line and timer; the host countersigns: 400 leaves the
  bank on both screens, the lamp appears in the cockpit on both, the save holds it after a restart.
- [ ] The client tries to countersign its own order: refused. The order lapses after 20 s: nothing spent.
- [ ] Host cancels a client's pending order; the client leaves with an order pending: cancelled.
- [ ] Return the lamp before the gate: bank back to the full price, the lamp gone on both. After the gate: no RETURN.
- [ ] Bobblehead: COMING SOON 0/1 on a fresh company; after one run, orderable at 0; countersigned; on the dash.
- [ ] `CompanyBank -500`: CREDIT HOLD stamp, ORDER greyed, a forced order refused with the honk; a return still works.
- [ ] Bank 300, lamp 400: refused "Not enough in the bank".
- [ ] Non-host pulls the lever: refused with the host's name. Host pulls it with an order pending: order cancelled,
  Boarding starts with the full clock, passengers and crates as today.
- [ ] Late joiner in the Hangar sees the bank, the owned decor and a pending order; late joiner in flight sees the decor.
- [ ] Two players order at once: one wins, the other is told an order is already pending.
- [ ] Lag 100 ms / 2 %: countersign near the end of the window resolves once; no double charge.
- [ ] **Solo:** order the lamp: paid and fitted at once, no countersign; return it; the gate lever is yours.
- [ ] After a TOTAL LOSS (`Kill` both in flight): CONTINUE to the Hangar on CREDIT HOLD; the gate opens normally.
- [ ] Regression list above.

#### Build order and owners

1. **economy-designer** (first, small, can run while code starts): the `InShop` column in `Data/Catalogue.csv` (1 for
   `DECOR_LavaLamp` and `DECOR_Bobblehead`), the bobblehead's R2 unlock (`RunsCompleted 1`), and the price check below.
2. **art-director:** a short brief `Docs/Art/RewardLoop_Brief.md` for the lectern and tube, the gate lever and shutter,
   the lava lamp and the bobblehead (none exists yet). Engine-shape placeholders are fine for the code to start.
3. **gameplay-coder:** everything in the Must list (director split, lever, locked crates, catalogue struct and loader,
   the book actor and panel, orders, countersign, cancel, return, decor sockets, HUD, debug, `ttm.WishBookTest`).
4. **pipeline-artist:** the headless `DT_Catalogue` import from the CSV, and the placeholder meshes from the brief.
5. **editor-operator:** place the lectern, lever and two decor sockets in `Lvl_CargoRun` and `Lvl_PassengerRun`; update
   test scripts that rely on auto-start or `NextRun` (`ttm.SkipHangar 1`); build; the 2P and solo tests.
6. **reviewer-qa:** review (no client-trusted money, one charge per countersign, every leave path), `Docs/Mechanics.md`.

physics-netcode has nothing in R2 (the decor is not a physics prop yet).

#### For economy-designer: prices to check against the bank and the V4 fees

- **The lava lamp at 400** against the 1,000 float: is it still the right "day one" buy now that a single death costs
  250-400? A crew that buys it on day one and has a death on run 1 is still above 0 after a clean-ish run; please
  confirm with `reward_sim.py` (W1, W2).
- **The bobblehead at 0 with `RunsCompleted 1`** (until R5's commendation): confirm, and add the `InShop` column (1 for
  the two R2 items, 0 for the rest).
- **CREDIT HOLD after a TOTAL LOSS:** most TOTAL LOSS runs land on the floor (-2,500 / -2,000), so the shop is shut for
  about one clean run. Is that the intended feel for R2's tiny catalogue, or should the floor or the start float move?
  Re-run W6 (climb out of the floor) with the V4 fees in the mix.
- **Returns at the full price** inside the Hangar visit: check there is no way to turn a return into money (a purchase
  and return only move the same amount; vouchers, the only discount, are not in R2).
- **The order refusal line** "would take the bank below 0" uses `ShopClosedBelow` (0): confirm that is the rule, rather
  than letting an order take the bank down to exactly the floor.

### R2 build notes (gameplay-coder, 25 Dec 2026)

Built to the spec above; the Must list is in. Server-authoritative throughout: every order, countersign, cancel and
return is decided in `UCompanyComponent::ServerShopAction` (Company/CompanyShop.cpp); clients only send requests and
read `FCompanyNetState` (PendingOrder, ReturnableIds, TubeSerial, PaidSerial, HostName).

- **The Hangar is not a phase.** It is phase None with `FMissionPhaseState::bInHangar`, so `IsMissionActive()` is false
  there and every existing None handler keeps working. `StartMission(Type, Template, bHoldInHangar)` runs the
  mission-start resets first, then holds; `UMissionDirectorComponent::ServerOpenGate` enters Boarding. The auto-start
  and `NextRun` use the Hangar unless `ttm.SkipHangar 1` or the run is `-unattended` (every headless suite), so the
  existing scripts still reach Boarding [Claude, 25 Dec 2026]. `MissionStart cargo hangar` enters it by hand; in the
  Hangar `MissionNext` opens the gate.
- **The catalogue** (Company/Catalogue.h/.cpp, `FCatalogueRow`, 13 columns incl. Pitch, WhatItDoes, FinePrint): loads
  `/Game/Data/DT_Catalogue`; until it is imported, non-Shipping builds parse `Data/Catalogue.csv` and say so
  (`WishBookList`, `ttm.WishBookTest`), else two built-in rows.
- **Actors** (all placed by hand): `AWishBookLectern` (a tap always opens the book, a pending order or not; with a
  crewmate's order pending a 1 s hold countersigns, with your own a 1 s hold cancels: "Tap: read · Hold: countersign
  Zib's Lava lamp (400)"; letting go within `LecternTapSeconds` 0.4 s is the tap [Claude, 25 Dec 2026, review]; the
  mode and the order's requisition number are locked when the hold starts, and the server refuses the hold if the
  pending order changed meanwhile; the capsule rides the tube's `CapsulePath_N` sockets sorted by number), `AHangarGateLever` (host only, 1 s hold, ratchet, clunk, lamp),
  `AHangarGateShutter` (20 slats roll up in 1.5 s; the blocker clears at 60 %), `ACompanyDecorSocket` (ItemId; shown
  when owned; the puff and clatter on a live fit only).
- **The book** (Company/WishBookWidget.cpp): code-built UMG on the /Game/UI/WishBook textures, drawn stand-ins where a
  texture is missing. Review 1 is in: W4 (the in-debt bank tag), W5 (the grey COMING SOON price flash, the headline
  shrinks to 70 % then wraps, the Pitch / What it does / fine print lines), N1 (the slip at 84 %, clear of the tabs),
  N5 (the "What happens next" box on a team order).
- **The book's buttons** (`ServerWishBookAction`: ORDER, CANCEL, RETURN) work only within the Use reach of a lectern
  (250 cm plus 100 cm of lag slack, checked on the server), and never countersign: the lectern hold is the only way to
  sign. RETURN shows to the buyer and the host only (`FCompanyNetState::ReturnableBuyerKeys`).
- **Tests don't touch the save:** any `-unattended` process, and (not in Shipping) a session with
  `ttm.Company.TestSaves 1`, uses `TTM_Test_Company_<n>` and never `TTM_Company_<n>`; a missing test save starts as a
  new company at 1,000; switching the cvar reloads the company at once [Claude, 25 Dec 2026]. `ttm.WishBookTest` and
  `ttm.VitalsTest` also run in the company test sandbox (`UCompanyComponent::BeginTestSandbox` / `EndTestSandbox`)
  for repeatable starting values, and their scripts fail if `TTM_Company_1.sav` changes.
- **Freight is locked in the Hangar** (`TTMHangar::IsFreightLocked`, checked in the grabber on both sides).
- **HUD:** the Hangar line and the pending line with its countdown; a bank readout top right. The departure board reads
  GATE 3 CLOSED / BOARDING SOON.
- **Debug (any player unless marked):** `WishBookList`, `WishBookOrder <id>`, `WishBookSign`, `WishBookCancel`,
  `WishBookReturn <id>`, `WishBookOpen` (local), `HangarOpen` (host), `CompanyGive/CompanyTake <id>` (host).
- **Test:** `ttm.WishBookTest` (Tools/Tests/wishbook/wishbook_headless.sh); it puts the bank and owned items back.
- **Numbers:** `DebtFloor` -2,250 (economy R2), `CountersignWindowSeconds` 20, `CountersignHoldSeconds` 1,
  `GateLeverHoldSeconds` 1, `bFullRefundUntilGateOpens` true (FCompanyTuning, matching Data/Milestone5_Rewards.csv;
  the two hold times have no row yet).

**R2 editor-round fixes (gameplay-coder, 25 Dec 2026):**
- **Passengers arrive when the gate opens.** A run started into the Hangar spawns no passengers; the roster spawns at
  its queue points when the gate opens (`UPassengerManifestComponent::StartRoster`, from the phase change out of None),
  then boarding opens as before. A run that skips the Hangar spawns them at the start, as before. They do not walk out
  from behind the shutter (the nav mesh there is unchecked) [Claude, 25 Dec 2026]. Bags are luggage cargo and are
  unchanged. The stowaway roll follows the roster, not MissionStart: `UPassengerManifestComponent::OnRosterStarted`
  (server, once per run) queues it for the next tick (`UTicketCheckComponent::HandleRosterStarted`), so a Hangar run
  rolls when the gate opens and a run without the Hangar can't roll twice (R2 review). Nothing else that listens to
  MissionStart reads the roster (the blowout roll and shore leave don't). `DA_Mission_Mixed` has `StowawayCount` 0, so
  mixed runs never roll. Tests: `ttm.Stowaway.ForceRoll 1` (not Shipping) puts the rolled stowaway aboard;
  `ttm.HangarRosterTest` (Tools/Tests/passengers/hangar_roster_headless.sh, Lvl_CargoRun and Lvl_PassengerRun)
  checks Passenger and Mixed runs with and without the Hangar: the roster and the roll once each, at the right time.
- **The lever's ratchet** is one looping audio component on the handle, started with the hold and stopped on release,
  cancel, a hold left stale for 1 s (a disconnect) and EndPlay; it no longer spawns a sound every 0.5 s. The lectern
  plays one-shots only (nothing to fix).
- **The book's layout flows:** the left-page copy (headline, swoosh, pitch, What it does, fine print, progress) and
  the order form (title, order line, fit-out line, ORDER, the note, What happens next) are vertical boxes, each in a
  scale box that only shrinks it if it would overrun the page. A two-line headline pushes everything down and the
  swoosh sits under its last line. The order line uses the short name ("Lava lamp . . . 400"); the name shrinks to
  70 % beside the price, then ends in an ellipsis. The slip's item and requester name do the same inside the slip.
  The CREDIT HOLD stamp moved up and to 840 x 350 (it ends at y 530; the copy starts at 580).
- **COMING SOON greys the whole illustration:** with `/Game/UI/WishBook/M_WB_Desaturate` (a UI material with a
  texture parameter `Texture`) the art is drawn truly grey; else a `T_WB_Item_<X>_Grey` copy; else a drawn wash (a
  warm-grey silhouette under a faint dimmed copy), which only mutes the hue. The blue progress diamond stays blue. The
  same rule covers the R3 pages.
- **The Use key closes the book** (as Esc does); a held key's repeats are ignored.
- **HUD:** the bank readout is now a line in the Next step panel ("Bank 1,000", red with " (CREDIT HOLD)" in debt),
  so it no longer overlaps the panel in narrow windows.
- **The departure board** shows the same text on its back face (the black Ink back the crew see from the hold door):
  `BackHeaderText` / `BackRowsText` mirror the front texts' side, height, size and font (`bTextOnBothFaces`). R2 recheck:
  each face's text sits `TextStandOffCm` 0.5 cm off the outermost mesh surface in front of it, found at BeginPlay by
  tracing the mesh across the text's area (front: the flip cards at 14.5 cm; back: the panel at 12.5 cm; logged as
  `[Board] ... traced`), whatever depth the Blueprint gave; dark ink on the pale front, amber on the dark back
  (`bColourByFace`, `FrontTextColor`, `BackTextColor`).
  R2 recheck 2: the pale front is laid out as a split-flap board on the mesh's three flip-card rows (constants from
  build_first_playable.py: rows centred 2.9 / 2.5 / 2.1 m, cards 0.28 m tall, 2.65 m across): one line per row, centred
  on it, the type 55 % of the card height and shrunk to fit the cards' width. Row 1 is the header ("DEPOT SHUTTLE 001
  BOARDING", or "GATE 3  CLOSED" in the Hangar), rows 2 and 3 a passenger each ("BOARDING SOON" in the Hangar). With
  more than two passengers the front pages two at a time every `BoardPageSeconds` 4 s on server time (every machine
  shows the same page) and the header ends "1/2", "2/2", ... [Claude, 25 Dec 2026]. The dark back is unchanged: the
  header and every passenger in one block. `ttm.HangarRosterTest` logs each front line's z range against its card row
  and fails if one crosses a gap or overhangs the cards. The flip split line runs through the middle of each row (and
  so of each line), as on a real split-flap board.
- **The requisition slip** prints only the number beside the art's own "REQUISITION No." (the drawn stand-in keeps "No.").
- **Client clicks:** `ttm.WishBookClientClicks` on a client in 2-player PIE, standing at a lectern in the Hangar: ORDER
  through Slate, waits up to 25 s for a crewmate's countersign, RETURN, CLOSE and the input back (WISHBOOKCLIENT lines).
- **The key name after a reconnect:** if the live mapping query has no keyboard key for Use, the prompt reads it from
  the default mapping contexts before it falls back to a gamepad key name.
- **Logs:** every shop notice to all is also logged (`[WishBook] Notice to all: ...`); a requester leaving logs
  "Order No. N (...) cleared: the requester X left the session"; anyone else leaving logs that the order stays.
- **Test:** `ttm.WishBookTest` now clicks ORDER, RETURN, CANCEL and CLOSE through `FSlateApplication` pointer events,
  presses Esc and the Use key, and checks the cursor is off and the input mode is Game Only after each close. It turns
  `Slate.SkipWidgetDrawingInHeadlessMode` off for those steps and puts it back; under `-nullrhi` it first turns world
  rendering off (`FViewport::SetGameRenderingEnabled(false)`), else the sized game viewport asserts for a back buffer.

### R2 playtest checklist (reviewer-qa, 25 Dec 2026)

In PIE, Esc may stop play instead of closing the book: rebind Stop or test in Standalone.

Solo:
- [ ] Session start and CONTINUE both open the Hangar; crates won't lift; Start engines is refused; the gate gives a full Boarding clock.
- [ ] Order the lamp: paid at once, on the shelf. Return it: exact price back. Restart: the save matches.
- [ ] Fresh company: bobblehead COMING SOON 0/1; after one run it orders at 0.
- [ ] Open the book, press Esc, click the dimmed background then Esc: movement and mouse look come back every time.

2 players (swap who requests):
- [ ] Order, countersign at the lectern: both banks drop once, both see the decor, hear the till and the capsule.
- [ ] Lapse, cancel by requester, cancel by host, requester leaves: nothing spent, the pending line clears on both.
- [ ] Non-host pulls the lever: refused with the host's name. Host pulls it with an order pending and the client's book open: cancelled, book closed, client can move.
- [ ] Late joiner in the Hangar sees bank, decor and pending line, with no till or puff replayed.

With lag (200 ms):
- [ ] Countersign as the clock reaches 0:00, and cancel against countersign: one outcome, one charge.
- [ ] Double-click ORDER and RETURN: one purchase, one refund.

Try to break it:
- [ ] Both order at once: one wins. Countersign after the bank is changed with `CompanyBank -500`: refused, nothing spent.
- [ ] Quit in the Hangar after buying (kept) and with an order pending (nothing spent).
- [ ] Stand in the gateway as CONTINUE drops the shutter; push crates with your body before the gate.
- [ ] TOTAL LOSS, CONTINUE: CREDIT HOLD stamp, floor -2,250 (solo -2,000), gate opens.
- [ ] Die solo or with a friend dead at Payout, CONTINUE: everyone alive in the Hangar, lives reset.
- [ ] Packaged build: book textures, catalogue copy, meshes and sounds appear.

#### Added after the R2 fixes (reviewer-qa, 25 Dec 2026)

Set `ttm.Company.TestSaves 1` first.

Solo:
- [ ] Passenger run through the Hangar: nobody at the gate until it opens, then the whole roster; boarding, bags, tickets and SOULS ABOARD work.
- [ ] Same run 4-5 times: a stowaway turns up about half the time (broken at 1be9bf1).
- [ ] `ttm.SkipHangar 1` and `MissionStart passenger`: passengers there at once. `MissionStart` again while in the Hangar, then open: one set only.
- [ ] Tap the lectern, close with E, Esc and CLOSE; hold the lever and let go early: the ratchet stops.

2 players:
- [ ] With an order pending, tap reads and hold signs, for both players; letting go between 0.4 and 1 s does nothing.
- [ ] Only the buyer and the host see RETURN; walk away with the book open and press ORDER: refused.
- [ ] Join during a passenger Hangar: empty board, then the roster for both at the gate.

With lag (200 ms):
- [ ] Tap and hold the lectern as a client; cancel and re-order while the other holds: the hold is refused.

Try to break it:
- [ ] Stand on the queue spots as the gate opens: no one is flung or stuck.
- [ ] Switch `ttm.Company.TestSaves` with an order pending and mid-run: the real save's file time does not change.

### R3 build spec: the first three ship upgrades (25 Dec 2026, ready to build)

Every call here is **[Claude, 25 Dec 2026]** unless marked. It builds on R2 as built ("R2 build notes" above) and
updates section 5 to the code as it stands; where they differ, this section wins. One PR.

#### The split: R3 is the three small upgrades; the pillbox is its own stage after P1 and P2

**R3 = Quick-Ratchet Tie-Downs, Long-Reach Fuel Hose, Deluxe Padded Seats** in one PR. **The pillbox moves out of R3**
into its own stage, **P1 -> P2 -> P3** from `Docs/Pillbox_Plan.md`, with P3 (the shop item) as the last small PR of
that stage. This agrees with the coordinator's leaning. Why:
- **Nothing to sell yet.** P1 (the turret, ladder and seat) and P2 (shots, heat, the server shot test with the rewind,
  busts and splits) are not built. A 7,500 item that does nothing can't go in the book.
- **Different owners, different risk.** P2 is physics-netcode's biggest netcode job since the tow. The three small
  upgrades are gameplay-coder work with small physics touches. Tying them together would hold up the shop's first real
  purchases behind the hardest stage.
- **The money loop needs a first upgrade soon.** W1 says a clean crew's first upgrade comes after run 1 or 2. After R2
  the book sells only a lamp and a free bobblehead. R3 puts 1,200-2,000 items on the shelf.
- **One PR for all three is right.** They share one small piece of new code (the "is it owned" helper and the book's
  SHIP tab), and each upgrade is a few lines in one system. Three PRs would each re-test the same shop path.
- **Order after R3:** P1, P2, P3 (physics-netcode and gameplay-coder) can run alongside R4 (personal cosmetics,
  gameplay-coder UI), as they touch different files; R5 after both.

#### What R3 builds on (as built)

- **Ownership is already replicated:** `FCompanyNetState::Company.OwnedIds` (saved, replicated to everyone, late joiners
  included). `ACompanyDecorSocket` already reads it with `OwnedIds.Contains(ItemId)`.
- **Buying and returning** are R2's `ServerShopAction` path: requisition and countersign in the Hangar, full refund
  until the gate opens, CREDIT HOLD refuses. R3 adds no money code.
- **The catalogue rows** are in `Data/Catalogue.csv` / `DT_Catalogue` (13 columns incl. `InShop`, Pitch, WhatItDoes,
  FinePrint). R3 flips `InShop` to 1 for the three upgrades.

#### Shared code (gameplay-coder)

1. **`UCompanyComponent::IsOwned(const UObject* WorldContext, FName ItemId)`**, any side, static: true when the
   replicated `OwnedIds` holds the id. Every upgrade reads ownership through this one call, never the save.
   - Debug override (not in Shipping): `ttm.Upgrade.Force <Id> <on|off|auto>`, a per-world override on top of
     ownership, so tests can switch an upgrade without the shop or the bank (`CompanyGive`/`CompanyTake` also work).
2. **Read it live, at the moment of use**, not cached at MissionStart. The shop only sells in the Hangar, so ownership
   cannot change during a run except by debug. A hold that is running keeps the time it started with (see "When each takes effect").
3. **The Wish Book gets tabs:** SHIP (the upgrades, first) and CABIN (R2's lamp and bobblehead). Locked pages show
   the record progress as R2 does.
4. **A "FITTED" line** on the HUD for 4 s when an upgrade is bought ("Fitted: Quick-Ratchet Tie-Downs"), and the Fit-Out
   Crew puff and clatter at the part (R2's decor effect), on every machine, live fits only (no replay for late joiners).

#### The three upgrades: effect, look, owners

**1. Quick-Ratchet Tie-Downs (`UPG_QuickRatchet`, 1,200, on sale from the start)**

> **Changed after economy-designer's R3 check (Economy.md "R3: the first three ship upgrades").** Halving the holds
> alone saved about 5 s and 2 credits a run, so nobody would feel it. The coordinator took a narrow self-latch:
> **before lift-off, a crate that a player carried and set down on a free tie-down spot ratchets itself tight after
> 0.75 s at rest.** By hand (in flight, or any crate that didn't latch) the holds are halved as first specced.
> [Claude, 25 Dec 2026]: I agree, with the cues and limits below. See "Co-op check" for why.

| | Without (as built) | With |
| --- | --- | --- |
| **Before lift-off: a crate carried and set down on a free tie-down spot** | Hold Use 1.5 s to strap | **Latches itself** after **0.75 s at rest** (`QuickRatchetSelfLatch` 1; the time is `StrapHoldSeconds` x `QuickRatchetHoldMultiplier`) |
| Strap by hand (in flight, or any crate that didn't latch) (`ATieDownPoint::StrapHoldSeconds`) | 1.5 s | **0.75 s** (`QuickRatchetHoldMultiplier` 0.5) |
| Unstrap (`UnstrapHoldSeconds`) | 1 s | **0.5 s** (same multiplier: at the unload, the same chore) |
| Everything else (range 1.6 m / in flight 2.5 m, settle speed, break distance, the CARGO STRAPS checklist item, the secure switch) | as built | unchanged |

**The self-latch rule** (all checked on the server; every line must hold):

| Test | Rule | Why |
| --- | --- | --- |
| When | The ship hasn't lifted off this run (off-block, the same moment the tie-downs switch to their in-flight range) | Placing cargo on the ground is the job it eases. In flight, strapping stays a hands-on fight |
| What | A cargo crate (`ACargoCrate`). **Not bags** (`bIsLuggage`: they go in the rack), not the hold cart, not cups or props | The upgrade is for freight |
| Carried | The crate's last move came from a player's hands: released with **Drop** (not Throw) by its last holder, a co-lift included | "Placing cargo stays a job for people" |
| Set down, not dropped | It lands from the release at under **350 cm/s** closing speed (about a 60 cm fall). It was 200; measured 25 Dec 2026: even held as low as the arms go, a crate leaves the hands about 32 cm up and lands at 226-283 cm/s, while a waist-height drop lands at about 420. Faster is a dropped crate | A crate dropped from chest height bounces, and shouldn't latch |
| Not shoved or bumped since | Any walk shove (the mass-aware push), throw, kick, launch or docking push, or knock by another crate or a passenger clears the "set down" mark. Only a new carry and set-down gives it back | Shoving crates into place is the clumsy way, and it stays manual |
| Free spot | It passes the same candidate test as a manual strap (`FindStrapCandidate`: within the strap range of a tie-down point that holds no crate) | One crate per point, as built |
| On the floor, not stacked | **A crate resting on another crate, a bag or the cart never self-latches** (`ACargoCrate::IsRestingOnCargo()`, checked once when the rest timer completes). It gets the normal hand prompt; strapping it by hand stays as built | **[physics-netcode, 25 Dec 2026: the open stacked-crate question, decided]** A floor D-ring's band would run up over the crate below to the top one, and the strap locks only the top crate: pull the bottom one out and the strapped crate hangs in the air. A stacked crate is also the careless way to load. Physically, only a crate standing on the deck the ring is bolted to latches |
| At rest | Under the settle speed (`MaxStrapSpeedCmS` 20 cm/s) for **0.75 s in a row**. Any move above it restarts the 0.75 s | Never ties down a crate that is still sliding |
| Nobody on it | **No holder for the whole 0.75 s**, and no player pushing it (a shove clears the mark, see above). A grab at any moment cancels the latch | The coordinator's hard rule: never latch while anyone holds or pushes it |

- **Standing next to it is fine.** The carrier doesn't have to step back. Only holding or pushing stops it. A player who
  only stands there doesn't move it, so the rest test passes.
- **Cues** (so players learn the rule by playing):
  - **Must:** on latch, the D-ring's ratchet lever drops and `SFX_QuickRatchetStrap` ("zip-zip-clack") plays at the
    point; the strap band stretches as for a hand strap.
  - **Should:** while a held crate is within range of a free point, that point's Hi-Vis lever glows faintly, meaning
    "set it down here and it'll tie itself". It is drawn on each machine from the replicated holder state and ownership,
    with no new replication.
  - **Should:** a crate that rests in range but can't latch (shoved, dropped or thrown) shows the normal "Hold Use:
    Quick-Ratchet: strap" prompt. It is the same prompt as today, so no new HUD line is needed.
- **After a latch:** the crate is strapped exactly as a hand strap (`StrapCrate(Crate, TEXT("SelfLatch"))`). The CARGO
  STRAPS item reads it, it unstraps by hand at 0.5 s, and the in-flight break distance applies. Re-placing it means
  unstrapping (0.5 s), carrying it and setting it down again.
- **Code:**
  - **physics-netcode** (cargo and grab are theirs): a server-only "set down by hand" mark on `ACargoCrate`. It is set
    on a Drop by the last holder, kept only if the first landing is under 350 cm/s, and cleared by a shove, throw,
    impulse, knock or reset. It is exposed as `bool ACargoCrate::WasSetDownByHand() const`, and nothing new replicates.
  - **gameplay-coder:** the latch in `ATieDownPoint` (server, from `Tick` while owned and before lift-off: the rest
    timer per candidate, then `StrapCrate`); `GetUseHoldSeconds()` × 0.5 when owned; the Should cues.
  - The secure switch and strap physics are untouched.
- **The hand-strap hold time is fixed when the hold starts** on the server and the client, so a debug change mid-hold
  doesn't cut a hold short. Both read the same replicated `OwnedIds`, so the client's bar matches the server.
- **Look:** a chrome ratchet head with a yellow lever on every tie-down D-ring (`SM_TieDown_QuickRatchet`, art brief
  R3.1, shown from ownership); the "zip-zip-clack" strap sound. The hand prompt reads "Quick-Ratchet: strap".
- **Chaos it removes:** "we forgot to strap one" at lift-off, for a crew that places its cargo with care. **Chaos it
  keeps:**
  - shoved and thrown crates, which still need a hand strap;
  - the in-flight crate chase: a crate that breaks loose in flight is strapped by hand;
  - Boarding itself: carrying, co-lifts, the fragile crate.

**Co-op check on the self-latch [Claude, 25 Dec 2026].** I see no blocker, and it is a good upgrade to buy, because it
rewards the careful way of loading. Things I watched for, and what the rules above do about them:
1. **It removes the "strapper" job before lift-off.** In 2-4 players one player often strapped while others carried.
   Now carrying is strapping. That is fine for an upgrade the crew chose to buy:
   - the freed hands go to the refuel, passengers and the checklist;
   - loading becomes a craft ("set it down, don't drop it") with a satisfying "clack" reward;
   - Boarding still needs two people for co-lifts, the cart and fragile crates.
2. **Hurry still costs.** A crate shoved or thrown into place in a rush doesn't latch. Someone still has to hold Use on
   it (0.75 s), so a rushing crew keeps the strap job.
3. **Griefing:** a friend can't latch a crate somewhere silly: it only latches on a free tie-down spot, the same rule
   as a manual strap. Unstrapping is 0.5 s.
4. **Solo** gains the most (one pair of hands). It is the right upgrade to make solo cargo runs less of a grind.
5. **Better, if playtests say it's too automatic** (not built now): the latch could need the carrier to "tap" the
   lever with Use within 2 s of the set-down. I'd keep the coordinator's version for the first playtest, as the
   simplest one that people can feel.

**2. Long-Reach Fuel Hose (`UPG_LongHose`, 1,500, unlock: 2 runs completed)**

The hose is the **depot's** (the pump station's 12 m hose, `UHoseTetherComponent::MaxLengthCm` 1200), not the ship's,
so the upgrade is fitted on the ship's side: a **Gibby Long-Reach coupling** on the ship's fuel port. The depot crew see
it and hand over the long hose. (Flavour: "Long-Reach Certified. Please return the hose.")

| | Without (as built) | With |
| --- | --- | --- |
| Depot hose length | 12 m | **18 m** (`LongHoseLengthCm` 1800) |
| An unbraced surge (nobody holding the port or the nozzle) | the nozzle pops out (about 1.5 m) and sprays 2 s: spill line litres x 0.4 + 60 | **The coupling's spring clamp holds every other one:** the first unbraced surge of each refuel is held ("CLAMP HELD" on the port lamp, a clack), the next pops, and so on. Half the pop-outs, and players can learn it. |
| Seating the nozzle (25 cm, 35 degrees, 0.15 s), surges (first after 6 s of flow, then 10-16 s), bracing, flow, drove-off-with-hose fee, hose-left-out fee | as built | unchanged |

- **"Lighter" is dropped** from the catalogue text: the hose model has no weight that players feel (the pull is a
  length limit), so promising it would be a lie. economy-designer updates the `Removes`/`WhatItDoes` copy.
- **A deterministic clamp, not a 50 % roll:** a random save feels like nothing happened; "the clamp saves every other
  surge" is a rule the crew can play with ("that one'll pop, grab it!").
- **Code:** at refuel open, the server sets `SetMaxLengthCm(1800)` on the depot hose when owned (`MaxLengthCm`
  replicates); `URefuelComponent`'s surge resolution keeps a per-refuel `UnbracedSurgeCount` and holds odd ones (1st,
  3rd...) when owned. Owners: gameplay-coder (the rule, the lamp, the copy); **physics-netcode** checks the hose pull at
  18 m (`HoseTetherComponent` pull-back, slip and snap-back thresholds, the cosmetic cable's segment count, and that
  18 m can't reach anywhere silly from the pump, such as through the ship's rear door into the hold).
- **Look:** a chrome collar with an orange "LONG-REACH" band and two spring clips on the ship's fuel port
  (`SM_Fuel_LongReachCollar`, art brief R3.2, shown from ownership).
- **The port's ring lamp becomes its own mesh, `SM_Fuel_ShipPort_RingLamp`** (pipeline-artist), so the code can switch
  it. As built, the green ring never switched off. Its states, for everyone (with or without the upgrade; art brief
  R3.6 and principle 6):

  | State | Lamp |
  | --- | --- |
  | No nozzle seated | Dark |
  | Nozzle seated | Steady Go Green |
  | Surge warning | **Hazard Red, 2 Hz blink** (was amber; ArtStyle allows only red blinks as an alarm). The pump's pressure lamp does the same |
  | The clamp held a surge (upgrade only) | **Two green winks:** dark for 0.12 s twice, then steady again, with `SFX_ClampHeld` ("clack-CLACK"). Driven by a change in the replicated `ClampHolds`, seen live (no replay for late joiners) |

  Red blinking means "brace it"; two green winks mean "held". Owner: gameplay-coder for the states, on
  `AFuelPortSocket` and `AFuelPumpStation`.
- **Chaos it removes:** the hose fight at the pump (running out of hose, pop-outs while nobody braces). Surges still
  come; half of them still pop.
- **Gibby Field's fuel truck** ("Hose still plugged", ripped at off-block) is not changed.

**3. Deluxe Padded Seats (`UPG_PaddedSeats`, 2,000, unlock: 1 passenger run completed)**

The catalogue said "mood falls 20 % slower while seated", but as built **mood has no steady fall**: it moves by events
(stage 12). So the effect becomes: **while a passenger is in a seat, every mood loss is x0.6**
(`PaddedSeatMoodLossMultiplier` 0.6, "mood losses 40 % smaller while seated"). It was x0.8 in the first draft;
economy-designer's check found that took 49 runs to pay back for a sloppy pair. At x0.6 it is 24 runs, and the
cushions visibly work: a passenger moves up a band in 72 % of a sloppy pair's passenger runs [Claude, 25 Dec 2026].

| Mood loss (as built) | Counts with padded seats? |
| --- | --- |
| Rough ride at lift-off -10, rough rotation -10 | Yes, if seated at that moment (-6) |
| Unbelted under the lit sign -3 per 30 s (seated) | Yes (-1.8) |
| A want ignored -10, the call-button neighbour -2 per 20 s | Yes, if seated (-6, -1.2) |
| The leak's -1 per 10 s, the blowout witness -5 | Yes, if seated (-0.6, -3) |
| Own bag lost -25 or dented -8 | Yes, if seated when it happens (-15, -4.8) |
| **Thrown from the seat -20** | **No** (the cushion doesn't help when you leave it) |
| Knocked down, stumble, carried, seat taken, led out of the wrong seat | No (they are not seated) |
| Gains (smooth flight +2, want served +15, calmed +10, drinks) | Unchanged (the seats make losses smaller, not gains bigger) |

- **"Seated"** is the server's seated test the moods already use (in an `APassengerSeat`, belted or not). Stowaways and
  crew are unaffected.
- **Code:** one multiply where the server applies a negative mood delta to a passenger
  (`APassengerCharacter`'s mood change path), with the "thrown from the seat" delta tagged to skip it. Server only; the
  mood replicates as today. Owner: gameplay-coder.
- **Look:** the first visible cabin swap: teal tufted cushions and a chrome trim on every passenger seat (ArtStyle refs
  11-15), shown from ownership by each `APassengerSeat`. **The tufted seat ships:** `SM_Cabin_Seat_Tufted` (art
  brief R3.3, Review R3-1). The code uses `SM_Cabin_Seat_Padded` only as a fallback if the tufted mesh is missing.
  Crew seats and jump seats don't change.
- **Chaos it removes:** grumpy passengers on a long cruise. They still want drinks, still march on the cockpit when
  Furious, still get thrown out of their seats.
- Shows on cargo runs too (the seats are in both levels), with no effect there.

#### When each takes effect

| Moment | What happens |
| --- | --- |
| **Bought in the Hangar** (countersigned, or solo) | `OwnedIds` changes and replicates; the part appears at once with the Fit-Out Crew puff, on every machine. The effect is live from that moment (freight is locked and the seats are empty in the Hangar, so nothing uses it until the gate opens). |
| **Returned before the gate** | The id leaves `OwnedIds`; the part disappears (no puff); the effect is gone. |
| **The gate opens** | The return window ends (R2); the upgrade stays for good. |
| **A late joiner** (Hangar or mid-run) | Gets `OwnedIds` with the company state on joining: sees the parts and uses the same times. Until that first update arrives (well under a second) their own hold bar may show the old strap time; the server's time is the one that counts. |
| **A host loads another company** (`CompanyLoad`, Hangar only in practice) | The other company's upgrades show and apply; R1's switch rules stand. |
| **Debug mid-run** (`CompanyGive`/`CompanyTake`, `ttm.Upgrade.Force`) | Applies from the next use; a running hold keeps its start time; the hose length changes at the next refuel open. Turning the ratchet on before lift-off lets crates set down **from then on** latch; crates already lying set down in range latch too once they pass the 0.75 s rest (their mark is kept on the server whether or not the upgrade is owned). |
| **Self-latch at off-block** | The latch stops at off-block (lift-off). A crate partway through its 0.75 s doesn't latch; CARGO STRAPS was already read at the snapshot. |

#### Unlock conditions and the InShop rows

| Row | `InShop` after R3 | Unlock as in the CSV | Record counter as built |
| --- | --- | --- | --- |
| `UPG_QuickRatchet` | **1** | None | — |
| `UPG_LongHose` | **1** | `RunsCompleted` 2 | Kept (R1: every banked run). **A TOTAL LOSS counts** (economy-designer, R3 check: two TOTAL LOSS bills cost far more than the hose, and that crew needs it most) |
| `UPG_PaddedSeats` | **1** | `PassengerRunsCompleted` 1 | Kept (R1: passenger and mixed runs) |
| `UPG_Pillbox` | 0 (until P3) | `FieldRunsCompleted` 3 | Kept, but **only counts runs with hazard pay**: since V4 a TOTAL LOSS pays no hazard pay, so a fatal run through a field doesn't count. Acceptable (the crew didn't get through). |
| `UPG_TurboWelder` | 0 | `PlatesWelded` 5 | **Not kept** (R1 saves 0). Needs a counter before it can go in the shop |
| `UPG_PillboxCoolJet` | 0 | `RocksBusted` 50 | **Not kept** (P2 adds it) |
| `UPG_MagBoots` | 0 | `SpacewalksCompleted` 5 | **Not kept** (and the spacewalk reward gate needs its farm cap first, Mechanics stage 11) |
| `UPG_AutoBelts`, `UPG_TicketScanner` | 0 | passenger runs | Kept; Should and Later, not in R3 |

No new record counter is needed for R3. The three that R1 doesn't keep (plates, rocks, spacewalks) are listed for the
stages that sell their items.

#### Server and client

| Piece | Server | Clients |
| --- | --- | --- |
| Ownership | Moves `OwnedIds` (R2 shop path) | Read the replicated `OwnedIds` through `IsOwned` |
| Strap and unstrap time | Decides completion with the time fixed at hold start | Draw the bar from the same rule |
| Self-latch | The "set down by hand" mark on `ACargoCrate`, the 0.75 s rest timer and the latch, before lift-off only | See `StrappedCrate` replicate (band, lever, sound); the Should "set it here" glow is drawn locally from holder state and ownership |
| Hose length | Sets `MaxLengthCm` at refuel open | Replicated length; the cosmetic cable follows |
| Surge clamp | Counts unbraced surges, holds every other one | See the two green winks and hear the clack from a change in the replicated `ClampHolds` counter (like `PopOuts`) |
| Port ring lamp (`SM_Fuel_ShipPort_RingLamp`) | Nothing new (seated and surge-warning states already replicate) | Draw dark / steady green / red 2 Hz / two green winks from the refuel state |
| Seat mood multiplier | Applies it | Mood replicates as today |
| Parts shown (ratchet heads, port collar, seat cushions) | Nothing spawned | Each actor shows its part from ownership (like `ACompanyDecorSocket`) |

No new saved fields; `SaveVersion` stays as it is.

#### What could break, and the regression checks

| System | Risk | Check |
| --- | --- | --- |
| **Tie-downs, CARGO STRAPS** | The client bar and server completion disagree on the time; unstrap at the unload gets too quick for a strap thief | Strap and unstrap with and without the upgrade at 0, 100 and 200 ms; the CARGO STRAPS item still reads every crate; the in-flight strap range |
| **Self-latch** | It latches a crate that is still held, pushed, sliding, shoved, thrown or dropped; latches a bag; latches after off-block; two crates race for one point; a crate stacked on another latches to a neighbouring point with a stretched band; the client's crate copy is a few cm off when the strap locks it | Every "never" line in the latch table, one by one, in 2-player PIE (physics-netcode's rest-test check); two crates set down by one point at once: one latches, the other gets the hand prompt; a stacked crate in range: report what happens, and physics-netcode decides whether the latch skips crates resting on another crate; the client sees the latched crate settle onto the server's spot (the existing rest snap) |
| **Fuel port lamp** | The split ring lamp shows on the wrong state, stays lit, or still blinks amber | Seat, unseat, surge, clamp hold, with and without the upgrade, on host and client |
| **Use system** (`GetUseHoldSecondsFor`) | A hold time that changes mid-hold | `CompanyTake` during a strap hold: the hold finishes at its start time |
| **Refuel and the depot hose** | 18 m changes the pull and snap-back feel, the cable mesh count, reach into odd places; the clamp counter not reset per refuel; double counting a braced surge | A full refuel with and without; brace every surge (no clamp counts); brace none (pop, hold, pop...); depart with the nozzle seated (400 fee); `HoseTether status` length; the refuel headless test |
| **Passenger moods** | The multiplier applied on a client, applied to gains, or to the thrown-from-seat; mood bands and fares shift | `PaxMood` tests; rough ride with the gyro off seated and standing; a want ignored seated; the payout bands; the 14c freight passenger's reassure |
| **Stage 11 blowout** | Witness mood and seat throws | A passenger blowout: thrown passengers -20 (not reduced), seated witnesses -3 |
| **Wish Book** | More pages and the new tabs; unlock progress text | R2's playtest list still passes; the three pages, SOLD, RETURN, COMING SOON 1/2 and 0/1 |
| **Company and save** | Returns remove an upgrade that is mid-use (Hangar only) | Buy, return, buy again in one Hangar visit: one charge each way, part shows and goes |
| **Headless suites** | Tests that assume the old times, or that teleport crates next to tie-downs (a teleport is not a set-down, so it never self-latches) | `wishbook_headless.sh`, the carry test, the refuel and passenger headless tests run with `ttm.Upgrade.Force` off and on; a new scripted carry-and-set-down latch test |

#### Test list

**Solo**
- [ ] Fresh company: Quick-Ratchet orderable; Long Hose COMING SOON 0/2; Padded Seats COMING SOON 0/1.
- [ ] Buy the Quick-Ratchet: ratchet heads on every D-ring with the puff. At Boarding, carry a crate to a free point
  and set it down gently: after 0.75 s at rest, "zip-zip-clack", the lever drops, the crate is strapped. Unstrap 0.5 s.
- [ ] The self-latch says no to each of these: a crate shoved into place by walking; one thrown in; one dropped from
  chest height; one left in the aisle out of range; a bag set down by a point; a crate still held (stand holding it
  over the point for 5 s). Each one shows the hand prompt and straps at 0.75 s by hand.
- [ ] After off-block, a crate set down on a free point does not latch; the hand strap is 0.75 s.
- [ ] Return the ratchet before the gate: heads gone, 1.5 s by hand again, no latch, bank back.
- [ ] After two runs, buy the Long Hose: the port collar; at the depot the hose reaches 18 m; let every surge go
  unbraced: held, popped, held, popped; the statement's spill lines match the pop-outs.
- [ ] Watch the port lamp without the upgrade: dark, green when seated, red 2 Hz on a surge warning (no amber).
- [ ] After a passenger run, buy the Padded Seats: the tufted teal seats; `PaxStatus` after a rough ride (gyro off):
  seated -6, standing -10; throw one from the seat: -20.

**2 players (listen server + 1 client; the client does the hands-on part)**
- [ ] The client requisitions the Quick-Ratchet, the host countersigns: both see the heads; in flight the client
  straps by hand at 0.75 s.
- [ ] Co-lift a heavy crate onto a point, both let go: it latches 0.75 s after the last one lets go, never while one
  still holds it.
- [ ] The client sets a crate down and the host walks into it within the 0.75 s: no latch (shoved), hand prompt shown.
- [ ] The host stands right beside a crate the client set down, not touching: it latches.
- [ ] The client holds the nozzle at the 18 m end while the host pumps: no rubber band beyond the 12 m version.
- [ ] A late joiner mid-flight on a passenger run sees the cushions and their strap time is the upgraded one.
- [ ] `CompanyTake UPG_QuickRatchet` while the client holds a strap: the hold ends at 0.75 s, the next one is 1.5 s.

**3-4 players**
- [ ] Two players strap at once on neighbouring points with the upgrade: both finish, one crate each.
- [ ] Four players set four crates down on four points within a second: four latches, four clacks, CARGO STRAPS green.
- [ ] Two players brace different surges: the clamp counter only counts unbraced ones.

**With lag (100 ms / 2 %, then 200 ms / 2 %)**
- [ ] Strap and unstrap with the upgrade: the bar and the strap land together within the ping; no strap from a bar
  that the server thinks is short.
- [ ] The client sets a crate down at 200 ms: the latch lands once, on the server's spot; the client's copy settles to
  it with no visible jump over 15 cm; a client re-grab inside the 0.75 s always wins over the latch.
- [ ] Refuel at 18 m: the cable and the nozzle pull behave; the clamp lamp shows on the client with the server's held
  surge.
- [ ] The regression list above.

#### Build order and owners

1. **economy-designer** (first, small): flip `InShop` for the three rows; fix the copy (the Padded Seats wording, the
   Long Hose "lighter", the Quick-Ratchet's self-latch); add the tuning rows (`QuickRatchetSelfLatch` 1,
   `QuickRatchetHoldMultiplier` 0.5, `LongHoseLengthCm` 1800, `LongHoseClampEvery` 2,
   `PaddedSeatMoodLossMultiplier` 0.6, per Economy.md "What has to change (R3)"); answer the questions below.
2. **art-director:** brief additions in `Docs/Art/RewardLoop_Brief.md` (done: R3.1-R3.7): the ratchet head, the port
   collar, the tufted seat, the ring lamp states.
3. **gameplay-coder:** `IsOwned` and the debug override; the hand-strap times and the self-latch in `ATieDownPoint`;
   the clamp and the port and pump lamp states; the seat multiplier; the book's tabs; the FITTED line; the shown parts;
   tests.
4. **physics-netcode** (in parallel, first for the latch): the "set down by hand" mark on `ACargoCrate`
   (`WasSetDownByHand`), the 2-player PIE check that the latch never fires on a held, pushed or sliding crate, the
   stacked-crate call; the 18 m hose check.
5. **pipeline-artist:** the ratchet head, port collar, `SM_Fuel_ShipPort_RingLamp` split and the tufted seat; import.
6. **editor-operator:** sockets or placement for the parts if they are level actors; build; the tests above.
7. **reviewer-qa:** review and the `Docs/Mechanics.md` entries.
8. **Then the pillbox stage:** P1, P2 (physics-netcode, gameplay-coder), then P3 (the `UPG_Pillbox` row in the shop,
   `bHasPillbox` read through `IsOwned`, economy-designer's re-check with `PillboxBot`).

#### For economy-designer

Questions 1-5 were answered in Economy.md "R3: the first three ship upgrades" (25 Dec 2026): prices stay 1,200 / 1,500 /
2,000; the ratchet became the self-latch; the seats went to x0.6; the Long Hose stays; a TOTAL LOSS counts towards its
2 runs. Question 6 stands for P3. New:

7. **Re-run the ratchet with the narrow rule?** The sim's `SELF_LATCH` latches any crate that comes to rest in range
   with nobody holding it. The rule built here is narrower: it only latches crates that were carried and set down, not
   shoved, thrown or dropped, and only before lift-off. A sloppy crew shoves and throws more, so the 11-13 run payback
   and the "19 % of runs a forgotten crate saved" may be too high. Should the sim split crate placements into
   carried / shoved / thrown and re-check W5 (no upgrade pays back in under 10 runs) and U1-U3? My guess is the payback
   gets longer but stays within a 20-run career; say if it doesn't.
8. **Pillbox (for P3, not R3):** keep 7,500 and 3 field runs until P2's `PillboxBot` numbers exist; note that a TOTAL
   LOSS run doesn't count as a field run.

#### R3 build notes (gameplay-coder, 25 Dec 2026)

As built on `claude/reward-r3`. Where this differs from the spec above, these notes say what was built.

- **Ownership:** `UCompanyComponent::IsOwned(ctx, Id)` reads the replicated `OwnedIds`, so a late joiner sees it.
  Outside Shipping, `ttm.Upgrade.Force <Id|ratchet|hose|seats> <on|off|auto>` overrides it in every game world of the
  process (PIE host and clients alike). It isn't saved or replicated. `ttm.Upgrade.Status` lists what is owned, what is
  forced, which parts are shown, the tuning and this run's strap counts. The tuning is `FUpgradeTuning` on the company
  component. Its defaults are the `Upgrade.*` rows of `Data/Milestone5_Rewards.csv` (that file has no DataTable).
- **Shown parts:** `UUpgradeFitSubsystem` runs on every machine, locally. It polls `IsOwned` for the three ids and tells
  the tie-downs, the port and the seats. A live change to owned gives the Fit-Out puff and clatter, plus the HUD line
  "Fitted: <name>" for 4 s. The first read (a level start or a late join) shows the parts with no puff.
- **Quick-Ratchet:**
  - The hold time is fixed when the hold starts, on the server and on the client.
  - The self-latch runs on the server, every 0.05 s. Its gates: owned, not in flight, a free point not popped and
    not in use, the candidate a hand strap would take (never a bag), `WasSetDownByHand() && IsRestingUntouched(20)`,
    then the strap hold time at rest (0.75 s owned), then the nearer of two points, then `!IsRestingOnCargo()`.
  - A crate found on cargo is not traced again until it has been disturbed.
  - Strap and release play `SFX_QuickRatchetStrap` / `_Release` and a lever dip, through an unreliable multicast
    (live only).
  - The ratchet head sits on the point's pivot, yawed 180 when its tag (+Y) would face the wall. It is hidden while
    the point is popped.
  - No lever glow: the mesh has one palette slot. The "lever drop" is the whole head dipping 18 deg for 0.25 s,
    because the mesh is one piece.
  - The strap count (self-latched / by hand before lift-off / by hand in flight) resets at MissionStart and is logged
    once at lift-off.
- **Long-Reach hose:**
  - At each refuel open the depot hose goes to 1,800 cm when owned, and back to its built length when not, through
    `UHoseTetherComponent::SetHoseLengthAtRest`. A refused shorten waits for the next open.
  - The clamp holds the 1st, 3rd, 5th... unbraced surge of a refuel (`FRefuelState::UnbracedSurges` / `ClampHolds`,
    ownership read at the surge). The other unbraced surges pop out as before.
  - The port ring lamp: dark, steady green when seated, red blinking at 2 Hz on the warning (`WarningBlinkHz` default
    now 2; `LampAmberMaterial` = `MI_RefuelLamp_Red` on the Blueprint). On a clamp hold it goes dark twice for
    0.12 s, with `SFX_ClampHeld` at the port.
  - The collar `SM_Fuel_LongReachCollar` sits on the port's BaseMesh at zero offset.
- **Padded Seats:**
  - `APassengerCharacter::AddMood` multiplies a loss by 0.6 while the passenger is in a seat, is not a stowaway, and
    the upgrade is owned. The log line says "padded seat".
  - Never cushioned (`AddMoodUncushioned`): thrown from the seat, led or carried out of a wrong seat, picked up and
    carried, knocked down, a stumble, debug sets and the tug fetches.
  - The cushions: `SM_Cabin_Seat_Tufted` (else `_Padded`) on SeatMesh at zero offset. The fit ripples seat by seat
    0.1 s apart, sorted by X, Y and name, with one clatter at the middle seat.
- **Wish Book:**
  - The tabs are SHIP (Shuttle Orange, first) and CABIN (Cabin Teal), plus YOU, faded and marked COMING SOON. Kind
    `ShipUpgrade` lists under SHIP; everything else under CABIN.
  - Page turns stay inside the tab. The book opens on the pending order's page, else the page open last time, else
    SHIP's first page.
  - Page numbers count through the whole book. The ad texture is `T_WB_Item_` + the id after its first underscore.
- **Tests:** `ttm.UpgradeTest [seats] [quit]` (`Tools/Tests/reward/upgrade_headless.sh` runs both maps).
  `ttm.WishBookTest` now expects the 5 InShop rows and clicks the two tabs.

### R3 playtest checklist (reviewer-qa, 25 Dec 2026)

On top of "Test list" in the R3 build spec. Set `ttm.Company.TestSaves 1`. Passed in the editor round (25 Dec): client self-latch at 0 ms and 100 ms + 2% loss; countersigned buy, late joiner, 18 m hose and clamp with two players.

Solo:
- [ ] Buy and return each upgrade in one visit: bank exact, part gone, old hold times, 12 m hose, no cushion effect.
- [ ] Lower a crate by a point as gently as you can, five times: it latches each time. Then bump it, step into it, throw it, drop it from the waist, stack it: none latch.
- [ ] Set a crate down and watch from beside it: one clack, one strap. Unstrap: it does not re-latch.
- [ ] Refuel, never brace: held, popped, held, popped; the next refuel starts with a hold again.
- [ ] Lamp without the hose upgrade: dark, green, red blink. Nothing amber, nothing left lit after departure.
- [ ] Latch hint: hold a crate high and low over a free point, over another crate, over a full rail; the words match what happens when you let go.
- [ ] Order form: open every item; long names take two lines, the price stays whole, nothing clipped.
- [ ] Departure board in the editor: cream front and amber back readable at 2.4 m and 6 m, numbers as P03, pages turn.

2 players:
- [ ] Client carries and sets down: latches on the host and shows for both. Co-lift: only after the last lets go.
- [ ] Carry a crate while blacked out by debug near a point: note whether latching there looks right.
- [ ] Two crates by one point, one crate between two points: one strap each, never two bands on one crate.
- [ ] Seats bought, rough lift-off: seated passengers lose 6, standing 10; a thrown one loses 20.
- [ ] Late joiner in the Hangar and in flight: all three parts, no puff; ratchet heads turned the same way as the host's.
- [ ] Client holds a crate: the latch hint appears and agrees with the latch; co-lift (it latches only after both let go).

With lag (200 ms):
- [ ] Client sets down and re-grabs inside 0.75 s: the grab wins. Client hose at full 18 m: no rubber band.

Try to break it:
- [ ] Set a crate down in the last second before off-block; strap by hand as the latch timer runs.
- [ ] Pop a rail with a crate latched on it, weld it, watch for a re-latch.
- [ ] `CompanyTake UPG_LongHose` mid-refuel and `CompanyTake UPG_QuickRatchet` mid-hold.
- [ ] Fill every point, then leave 10 crates loose in reach: no hitch.
- [ ] Try to make the hint lie: a forfeited crate, the canoe held sideways, throw it up and catch it, a nearer crate already resting by the point.

### Pillbox build spec: the Rock-Buster, stages P1-P3 (25 Dec 2026, ready to build)

Every call here is **[Claude, 25 Dec 2026]** unless marked. It turns `Docs/Pillbox_Plan.md` (18 Dec, the full design)
and `Docs/ShipLayout_Plan.md` section 11 into three build stages against the code as it stands after R3. Where this
section and those two differ, this section wins; where it doesn't say, `Pillbox_Plan.md` stands (controls, heat,
netcode, art).

#### Jake's calls this keeps as written

- **[Jake, 17 Dec 2026]** "Later, a ship upgrade: a small glass dome on the roof (a pillbox). A player presses E, snaps
  into it and shoots asteroids to help the flight." (ShipLayout "What Jake asked for", item 7.)
- **[Jake, 17 Dec 2026]** "Pillbox: bought from the shop once it is unlocked." (ShipLayout section 16, answer 7.)
- The mount and ceiling hatch at HF 1,500 are built (capped) and don't move (ShipLayout 16, 19).

Everything else (rope ladder, the whole bubble turning, heat not ammo, mediums split, no cash per rock) is Claude's
18 Dec design, kept unless changed below.

#### What R3 taught us, applied here

1. **A number for a physical action is measured in the built game before the design relies on it.** The P2 numbers
   (aim help, bolt speed, range, heat) depend on how big, fast and long the rocks are on a gunner's screen, which no
   one has measured. **P1 measures them** (M1-M7 below) and P2 is tuned from those numbers. `PillboxBot` (a perfect
   aimer) is a test tool, not a stand-in for a human: the hit share economy-designer uses comes from human runs.
2. **An upgrade has to be felt in most runs.** Three things make the pillbox felt:
   - **A field has to be in most runs.** As built, **no run has a field**: `FAsteroidFieldSpec::bEnabled` is false by
     default, `DA_Mission_Passenger` and `DA_Mission_Mixed` don't turn it on, and cargo runs have no template asset.
     Fields only happen with `NavField on`. Section 6's "every run has a field" and the sims' "a field on every run"
     are therefore not true in the game. **The switch-on stage S1 turns the starter field on in real runs**, before P1
     (`Docs/SwitchOn_Plan.md`; moved out of P3 on 25 Dec 2026).
   - **The save has to show.** A bust of a rock that would have hit the ship is a **SAVE**: a cue on every screen, a
     bark, and a results line "Rocks busted: 7 (2 saves)". Without it, a crew can't tell a useful bust from shooting
     at scenery (80 of the 88 rocks are drifters that never hit AUTO).
   - **The seat is fun outside a field.** The bubble is the best view on the ship: the takeoff roll at Gibby Field,
     the white-out, the station on arrival. It's always open to sit in, with the gun on SAFE.

#### Conflicts with the ship as built (and what this spec does about each)

| Built thing | The conflict | Call |
| --- | --- | --- |
| **No field in any real run** | The pillbox would be felt in zero runs, and its unlock (3 field runs) can never be met: `FieldRunsCompleted` only counts runs with hazard pay | **Fixed before P1** by the switch-on stage S1 (`Docs/SwitchOn_Plan.md`). Jake's question on it moved there |
| **Earth launch (E1-E5)** | The plan arms the gun "in Launch", but Launch now includes the taxi and the takeoff roll at Gibby Field | **Armed only in space:** after the E5 white-out (the exterior is Space) and in a flight phase, until the docking clamp. SAFE on the ground, in the Hangar and docked |
| **Where the gunner's body is** | A pawn up in the dome would be outside the cabin's interior and air volumes. It would be shuttled to CrewQuarters with the 100 fee at off-block, drain Air (vitals V1), show on CREW OUTSIDE and the Hull-O-Vision AUTO pick, and meet the pawn wall | **The pawn stays in the cabin.** While seated, its capsule shrinks to fit the hatch well (about HF Z 260 to 340), inside the cabin volumes. Only the camera (at `GunnerEye`, HF Z 430) and the seated pose go up. This also gives the dangling boots for free. P1 checks it with `AirShow`, `EvaStatus` and an off-block |
| **The 86 cm aisle** (section 19, not the plan's 100 cm) | A held capsule under the hatch would block passengers walking to rows 2 and 3 | The shrunk capsule sits above head height and blocks no NavMesh walker. The rope ladder has no collision. On drop-out the gunner lands under the hatch, 60 cm along the aisle if someone stands there; a standing passenger there is nudged (stage 12 rule) |
| **EVA: the crown line and the jets** | The crown rail passes the mount; spacewalkers fly round the hull with the Gibby Jets; the barrels have box collision and turn with the bubble | The dome's collision is round, so turning it moves nothing. **The barrels have no collision with pawns** (query only). Bolts pass through crew with a ZAP and a bark, as planned. physics-netcode checks the tether wrap round the collar and dome |
| **Hull cameras** | The 2 TAIL camera looks forward along the crown at the cap | No conflict: the copilot sees the bubble turn on channel 2 (a bonus). Nothing to build |
| **Damage zones and the hit shape** | The dome sticks up 94 cm and isn't in the compound hit shape, so a rock skimming the crown can visibly pass through it | Kept as the plan says (not a zone; top hits are Antenna). Could: a dome sphere in the hit shape, routed to Antenna |
| **Seat look limits** (`APilotSeat::SeatedLookYawLimitDeg`, clamped to 179) | The gunner needs free yaw | A new free-yaw option on the seat (the gunner seat only); the bubble follows the camera |
| **Rocks drawn depth-compressed** (Gotcha: rocks are pulled inside the 50 m starfield sphere and shrunk) | Bolts flying 450 m at true distance would leave the sphere; an eye 5 m from the ship's pivot may see a rock in a slightly different direction from its nav direction | Bolts are drawn with the same compression. The direction error is measured in P1 (M2), and physics-netcode decides whether aim help covers it |
| **Crossers turn once mid-flight** (Gotcha: `ApplyReaim`) | The plan's shot test assumes straight paths ("one quadratic") | The shot test reads `FAsteroidRock::GetPositionAt` and solves each straight piece of the path |
| **Fuel port, rear door, airlock** | None: the port is on the flank by the docking ring; the rear door and the mast are aft, inside the collar's no-fire arc | Nothing to change |

#### Co-op: a real job that doesn't make AUTO or the pilot pointless

**The gunner's job** is to find the threats among about 88 rocks, bust the small and medium ones before they arrive,
and say what's left. What keeps the pilot and AUTO needed:
- **The gun can't bust a large rock** (Should: 6 hits nudge it a little). The large crosser is usually the Heavy hit, so
  it is the pilot's to dodge.
- **Mediums split** into two smalls on new paths, which the pilot may have to dodge ("you made it worse!").
- **The gun can't see below −5 degrees or the aft arc** (the collar): rocks coming at the belly late, or from behind,
  are the pilot's.
- **Targets** (tuned in P2, checked in P3): AUTO plus a human gunner takes about half of AUTO's hits (about 2.0 down to
  about 1.0 a field). **A decent pilot alone (0.71) must still beat AUTO plus a gunner.** If playtests show AUTO plus a
  gunner beating a decent pilot, the gun is too strong: cut the aim help first. Pilot plus gunner should come in under
  0.5. Pilot, copilot and gunner still above 0, so a field is never free.

**Who does what, by crew size:**

| Crew | With the pillbox | Without it (unchanged) |
| --- | --- | --- |
| 1 | AUTO flies, you take the gun when the PA calls the field. A real solo plan, but nobody watches the cabin for fires and leaks | AUTO, or fly yourself. The field is tuned for this |
| 2 | Pilot plus gunner, or AUTO plus gunner plus one on repairs | Pilot plus a spotter or repairer |
| 3 | Pilot, copilot on the radar calling threats, gunner | Pilot, copilot, repairer |
| 4 | Pilot, copilot, gunner, one on repairs or outside | Two out, or one on the reel |

**The klaxon is the cue:** when the field wakes, the PA calls it and someone runs to the ladder (the cockpit to HF
1,500 is about 6 m, a few seconds). "Who's on the gun?" is the co-op moment.

**Threats in the dome (Must, P1):** a small repeater of the cockpit's threat bar on the grip box: the ROCK and
COLLISION lamps and the LEFT / RIGHT / HIGH / LOW arrows. It is drawn locally from the same radar API as the cockpit
bar, so it adds no replication, and it goes dark with a broken antenna, as the bar does. It shows direction only; the
copilot's radar shows which blip and how far, so a copilot calling targets still helps.

**Join late and drop:** a late joiner sees the bubble at its replicated aim, the gunner's pose and the ladder state.
A gunner who drops, disconnects or blacks out is put down under the hatch (the pilot seat's rule; a blacked-out gunner
lands limp). The ladder rolls up 2 s later.

#### Ownership: no template flag

The 18 Dec plan used a mission template flag `bHasPillbox` for P1 and P2. **Dropped:** the pillbox reads ownership like
every R3 upgrade, `UCompanyComponent::IsOwned(UPG_Pillbox)`, from P1 on.
- During P1 and P2 the `UPG_Pillbox` row stays `InShop` 0, so nobody can buy it. Tests switch it on with
  `ttm.Upgrade.Force pillbox on` (a new alias). P3 only flips `InShop` and adds the shop and unlock parts.
- `UUpgradeFitSubsystem` watches `UPG_Pillbox` as a fourth id. When owned it shows the collar, bubble, barrels and
  ladder, and hides the cap (`SM_ShipExt_PillboxCap`) and the closed hatch (`SM_Cabin_CeilingHatch`). A live fit gives
  the Fit-Out puff at the collar and at the hatch, and "Fitted: Rock-Buster Pillbox" on the HUD.
- One path, no throwaway flag, and the P1 fit is already the P3 fit.

#### P1: the bubble (a lookout seat, no gun)

**What the player sees and does:**
- When owned: the orange-and-chrome bubble on the roof, and under it in the cabin a rolled rope ladder with a Hi-Vis
  pull cord and the placard MIND THE GUNNER'S BOOTS.
- **E on the cord** ("Man the Rock-Buster"): the ladder drops (0.4 s) and you snap up into the seat (0.6 s, the pilot
  seat's blend).
  - Refused, with the pilot seat's wording: someone already on it ("Rock-Buster occupied"), hands full, leading or
    carrying a passenger, blacked out.
- **In the seat:**
  - **Mouse looks all the way round**, −5 to +85 degrees. The bubble turns after the camera at up to 120 deg/s; the
    barrels pitch at up to 90 deg/s.
  - **The collar:** within ±20 degrees of straight aft the barrels stop at +14 degrees, and a slate COLLAR tab shows.
  - Your boots hang into the cabin.
  - The threat repeater lights up on the grip box. The SAFE lamp is lit, and the trigger gives a dry click.
- **Space drops you out** under the hatch; the ladder rolls up after 2 s.
- The camera gets the jolts, but the body is held: kicks, rock hits and the stage 11 draft don't move you (the pilot
  seat's rule).
- **Others see** the bubble turn to the gunner's aim and the boots in the cabin.

**What P1 is good for on its own:** a 360-degree lookout who calls rocks to the pilot ("big one, high left!"), and the
best seat for the takeoff and the arrival. It's mergeable and playable behind `ttm.Upgrade.Force pillbox on`.

**Code (P1):**
- **gameplay-coder:**
  - `Flight/PillboxTurret.h/.cpp` (new): `APillboxTurret`, placed once in each ship level on the cap's spot, with the
    collar, bubble, barrels, needle, lamps and both ladder meshes as components shown from `IsFitted(UPG_Pillbox)`.
  - The pull cord's `IUseInteractable`.
  - `APillboxGunnerSeat`, an `APilotSeat` sibling like `ACopilotSeat`: eye at `GunnerEye`, the free-yaw option,
    pitch −5 to +85, no nav controls.
  - The shrunk capsule in the hatch well, the drop-out point, the threat repeater, the SAFE lamp, the sounds (ladder
    "frrrp-thump", SAFE click).
  - `Company/UpgradeFit` (the fourth id, the `pillbox` alias).
- **physics-netcode:** the replicated aim (`AimYawPitch`, two `uint16` at 20 Hz while seated, interpolated on other
  machines); the capsule's interior, air and outside checks; the barrels' no-pawn collision; the tether wrap.
- **pipeline-artist:** import `--set Pillbox`. The FBX are built (`Art/FirstPlayable/FBX/SM_Pillbox_*`); only the
  bubble and the cap are in `/Game` so far.
- **editor-operator:** place `APillboxTurret` in each ship level (Snap Linked Actors on the cap), run M1-M7, and write
  the numbers into this section.

**The measurements (P1, editor-operator with a debug readout `PillboxMeasure on`, 5 seeded fields at 2 players, AUTO):**

| # | What is measured | What depends on it |
| --- | --- | --- |
| M1 | For each crosser: seconds from wake to contact, and seconds it is within 450 / 300 / 150 m | Bolt range and speed; heat (how many bursts a crosser allows) |
| M2 | The angle between the drawn rock seen from `GunnerEye` and its true nav direction, at 450 / 150 / 50 m | Aim help (the plan's +1.5 m on the rock radius) |
| M3 | Each crosser's size on screen (pixels at 1080p) at 450 / 300 / 150 m, small and medium | Whether a human can see a small rock at the range the bolt reaches |
| M4 | Each crosser's top angular speed as seen from the dome | The bubble's 120 deg/s; whether tracking is fair |
| M5 | The share of crossers that enter the blind zone (below −5 degrees or the aft collar) before contact | How much of AUTO's damage the gun can reach at all; the economy target |
| M6 | Seconds from the PA's field call to a seated gunner, starting from the pilot seat, and from the hold | Whether "run to the gun" works before the first crosser |
| M7 | A human lookout's calls: in 5 fields, how many crossers the lookout spotted before the cockpit ROCK lamp lit | Whether the repeater and the 360 view give the gunner enough to find threats |

**Stop rule:** if M3 shows a small rock is under about 3 px at 300 m, or M4 shows crossers outrun the bubble, P2 keeps
its structure but its numbers change before code (bigger aim help, a gunsight lead ring, or shooting starts closer).
P1 still merges as a lookout seat.

**P1 results, headless (physics-netcode, 27 Dec 2026).** Method: `SEEDS="1 2 3 4 5" bash Tools/Tests/flight/pillbox_headless.sh measure`
(Lvl_CargoRun, `NavField on seed <n>`, `NavAuto on` after the launch, the host alone on the gun, `PillboxMeasure on`), then
`python Tools/Tests/flight/pillbox_measure_summary.py Saved/PillboxTest/pm/pillbox_measure_seed*.log`. 5 full fields, 30
crossers, 8 of them on course to hit under AUTO. The spec asked for 2 players; the numbers are geometry of the field and
the ship, so one seated host gives the same values (the 2P aim replication is tested apart, `aim` part).
- **M1 (time):** hitters wake 14.1 s before contact (median; p10 12.1, max 21.7). While closing, a crosser is inside
  450 m for 3.8 s (hitters 3.6 s), inside 300 m for 2.6 s (hitters 2.4 s), inside 150 m for 1.35 s (hitters 1.14 s).
  Time in range counts only while the distance falls.
- **M2 (direction):** the drawn rock seen from `GunnerEye` is 2.8 deg off its true direction at 450 m, 2.25 deg at
  150 m, 0.9 deg at 50 m. The frame check (the drawn and true directions seen from the compression centre, the ship's
  pivot) is 0.00 deg at every range, and a parallax prediction (the eye's offset across the ray x (1 / drawn − 1 / true
  distance)) matches the error to 0.05 deg. So the error is all eye parallax: rocks are drawn at about 45 m
  (37 m at 50 m true) about the pivot, and the eye sits off the pivot. It is not depth compression of the direction.
  The aim help (rock radius + 1.5 m) is 0.2 deg at 450 m, far under 2.8 deg. **Call for P2:** run the shot test in
  drawn space: the bolt from `GunnerEye` along the gunner's aim against the drawn (compressed) rock, which the server
  rebuilds from the same compression and the rewound ship transform. What the gunner sees is what counts, and the aim
  help stays as specced. (The other choice, compressing about the eye, moves every machine's drawn field and the pilot's
  view with it.)
- **M4 (turn rate):** the top rate seen from the dome, over windows of at least 0.1 s: 150-450 m median 4 deg/s
  (max 9); 50-150 m median 36 (p90 80, max 100); under 50 m (the pass itself) median 336 (max 798). None of the 30
  crossers goes over the bubble's 120 deg/s anywhere inside 50-450 m. The earlier 900 deg/s figure was the close pass,
  where the rock is already at or past the ship.
- **M5 (blind):** 17 of 30 crossers (57 %) dip below the barrels' floor (−5 deg, or the aft collar) at some point
  inside 450 m; 8 of 30 (27 %) are unshootable (under 0.5 s above the floor). For the hitters: 3 of 8 (38 %) blind at
  some point, 1 of 8 (12.5 %) unshootable; a hitter is shootable for 3.6 s median (p10 3.1).
- **M3 (provisional, headless camera FOV):** the rock's radius on a 1080-row screen: small 7.0 / 10.6 / 21 px at
  450 / 300 / 150 m, medium 18.7 / 28 / 56 px; drawn and true sizes agree within 0.1 px. editor-operator re-reads it
  at the game's real FOV in PIE (`PillboxMeasure on`, the `px=` key of `MROCK` lines). Note these are radii: a small rock
  at 300 m is about 21 px across.
- **Still needed from the editor or a human:** M3 at the real FOV and resolution, and a look at whether a small rock
  against the starfield is visible at 300 m; M6 (PA field call to a seated gunner, from the pilot seat and from the
  hold) needs a person or the PIE bridge walking the route; M7 (a human lookout's spots before the ROCK lamp) needs a
  human in 5 fields.
- **Stop rule: not triggered** on these numbers. M4: no crosser outruns the 120 deg/s bubble inside 50 m-450 m. M3: a
  small rock at 300 m is about 10.6 px in radius here, far over 3 px; confirm at the real FOV.

**P1 results, PIE (editor-operator, 30 Dec 2026).** 2-player listen-server PIE on Lvl_PassengerRun, head d7aa0c2,
`ttm.Upgrade.Force pillbox on`, three Cruise fields (`NavField on`, `NavFieldGod on`), gunner seated facing the nose.
- **M3 at the real FOV:** the live camera FOV is 90 deg on both machines, the gunner's view included (`MROCK` px= is
  normalised to 1080 rows at that FOV). Medians over three field passes: small 7.0 / 10.6 / 21.3 px radius at
  450 / 300 / 150 m (n = 17-18), medium 18.8 / 28.2 / 56.6 px (n = 13), large 46.9 / 70.6 / 142 px (n = 4).
  This matches the headless numbers within 0.2 px. Small rocks show against the starfield in the gunner shots
  (`Saved/Shots/S123/pbx2_*`). Whether one is noticeable at 300 m while scanning is still a human call, with M7.
  `MFIELD` on two full fields: blind_share 0.75 (6 of 8 crossers dip into the blind zone), unshootable 2 and 0,
  over120 0.
- **M6, PA field call to a seated gunner** (`Tools/Tests/flight/pb_m6.sh`: a real Space out of the seat, a walk on
  the PIE bridge, the cord by a real Use trace):
  - From the pilot seat: 9.3 s. That includes about 4 s of script lag before the walk began. Without it, the leave,
    walk and cord take about 5 s.
  - From the hold: 5.7 s. The route goes round the crates and between the seats. About 0.8 s of it is script
    reaction.
  - The first crosser event came 9.0 to 11.4 s after the PA, in three fields. A crew member in the hold or the
    pilot seat reaches the gun before the first crosser, with 3 to 5 s to spare at human reaction times.
- **M7:** not run (needs a human).
- **Stop rule: still not triggered.**

#### P2: the gun

**What the player sees and does:**
- **Left mouse (hold) fires:** the two barrels take turns, zap rings fly out, and a heat needle climbs on the grip
  box.
- Overheat locks the gun for a few seconds, with a kettle hiss and steam puffing into the cabin under the hatch.
- **What a bolt does:**
  - small rocks and galley junk shatter (or pop in foil confetti) on one hit;
  - mediums chip, then split into two smalls on new paths;
  - large rocks chip and don't break (Should: they get nudged).
- **A SAVE:** when a bust removes a rock that was going to hit the ship:
  - a bright "SAVE!" flash on the gunsight;
  - a bark from the cockpit ("That one had our name on it!") on every machine;
  - a tally on the results card: "Rocks busted: 7 (2 saves)".
- **SAFE** everywhere except in space flight: the trigger clicks and the SAFE lamp lights.

**Rules and numbers:**
- **Structure:** as `Pillbox_Plan.md` sections 4, 5 and 7.
- **Starting values:** 5 bolts a second, 600 m/s, 450 m, aim help of rock radius + 1.5 m, medium 3 hits, heat 7 % a
  bolt, cooling 35 %/s after 0.5 s, a 4 s lock, restart at 40 %.
- **Every one of these is a starting value, to be set from M1-M4 before the PR is called done.** physics-netcode and
  economy-designer write the measured values into `Data/Milestone5_Rewards.csv` (`Pillbox.*` rows), not into code
  defaults alone.
- **A SAVE** is decided on the server at the bust: the rock's closest approach on the ship's current straight course
  would have touched the hit shape. It is one bit in the bust record. Fragments from a split are new rocks; busting
  one can also be a save.
- **The record:** `FCompanyRecord::RocksBusted` is kept from P2 (saved as 0 since R1). It counts every bust, drifters
  included. A new `RocksSaved` is kept alongside it (economy question 4).
- **No cash per rock** (as planned).

**Server and client (P2):**

| Piece | Server | Gunner's client | Other machines |
| --- | --- | --- | --- |
| Seat, armed or SAFE | Decides | Shows | Show |
| Heat | Authoritative (`HeatQ`, `bOverheated`) | Predicts its own needle | Needle from `HeatQ` |
| A shot | Checks rate, heat, SAFE, the seat and look limits; the rewind test | Fires at its own pace, sends `ServerFire(seq, render ServerTime, aim)` unreliable; plays a predicted spark | Draws a bolt per `ShotCounter` step along the replicated aim |
| Busts, splits, nudges, saves | Writes the bust records (`Busts`, up to 48) and `RocksBusted` on `FAsteroidFieldNetState` | Shatter on the record (one round trip; the spark covers it) | Same, at their render time |
| Rewind | A new 1 s ring buffer of nav states on `UShipNavComponent` (30 Hz). The clamp is set from the lag tests, not fixed at 0.25 s (physics-netcode question 2) | – | – |
| Late joiner | – | – | Rebuilds the field from the wake, re-aims, hits and busts; no replayed sounds |

**Code (P2):**
- **physics-netcode:**
  - `Hazards/AsteroidFieldComponent` and `AsteroidFieldTypes` (the shot test on `GetPositionAt` with re-aims, bust
    records, fragments seeded from the parent, the save bit, `RocksBusted`);
  - `Flight/ShipNavComponent` (the ring buffer);
  - bolts drawn with the rocks' depth compression;
  - `PillboxBot on|off` (server debug, an aimer at the nearest threat, 0.4 s reaction, ±0.8 degree error).
- **gameplay-coder:**
  - the fire input, heat prediction, the dial and needle, the HOT lamp, the steam, the SAFE rule (space-only), sounds;
  - the SAVE cue and bark; the results line (`Payout/RunResultsWidget`); the record counters in
    `Company/CompanyTypes.h`;
  - the debug commands `PillboxHeat`, `PillboxStatus`.
- **pipeline-artist / editor-operator:** the effects (`Pillbox_Brief.md` "Effects and sounds"), the bolt, the
  "zee-OW" zap.

**Could ship without (drop these first if P2 runs long):** the large-rock nudge (Should), "Mark it!" (Could), junk
busting (Should; junk still lands on the glass as today), the ZAP shove on crew outside (Could).

#### P3: in the shop

**What the player sees:**
- After 3 field runs the ledger says "NEW IN THE CATALOGUE: the Rock-Buster Pillbox! (Gibby noticed the dents.)".
  The book's SHIP tab has its page (7,500).
- Bought in the Hangar: the Fit-Out puff at the collar and the hatch. The cap is gone, the bubble is on the roof and
  the cord hangs in the cabin.
- From then on, every field has a gunner seat.

**Fields in real runs moved out of P3** (25 Dec 2026): the switch-on stage S1 (`Docs/SwitchOn_Plan.md`), which comes
before P1, turns the starter field on in every run type, with no field on a company's maiden run and a light field
until 2 field runs are banked. P3 relies on it: the unlock (3 field runs) is run 4 at the earliest.

**Shop rows** (economy-designer):
- `UPG_Pillbox`: `InShop` 1, 7,500, `FieldRunsCompleted` 3.
  - A TOTAL LOSS doesn't count as a field run (no hazard pay), as R3 noted.
  - New copy: "A gunner busts small and medium rocks before they hit. Large ones are still the pilot's problem."
- `UPG_PillboxCoolJet` (2,500, at 50 rocks busted) **stays `InShop` 0: Could, a later stage.** It can be dropped from
  P3 without loss.
- Section 6's "Vouchers apply" is out of date (there is no voucher source since R2). Ignore it.

**Code and content (P3):**
- gameplay-coder: the `InShop` flip and the ledger line on unlock.
- art-director: brief additions in `Docs/Art/RewardLoop_Brief.md`: the Wish Book page `T_WB_Item_Pillbox`, and the
  Hull Status Board's roof circle (Could).
- pipeline-artist: the page art.
- editor-operator: the regression runs.

#### When it takes effect

| Moment | What happens |
| --- | --- |
| **Bought in the Hangar** | The parts appear with the puff on every machine; the seat is usable at once (SAFE: it's the Hangar) |
| **Returned before the gate** | A seated gunner is put down first, then the parts hide and the cap comes back |
| **The gate opens** | It's kept for good (R2) |
| **A late joiner** | Sees the parts (no puff), the bubble at its aim, a seated gunner's pose and the ladder state |
| **Debug off mid-run** (`ttm.Upgrade.Force pillbox off`) | The gunner is put down, the ladder rolls up, the parts hide. Bolts in the air finish as cosmetics; their hits still count if the server already tested them |
| **Mission restart, company load** | The gunner is put down; the parts follow the new ownership |
| **Off-block, the takeoff, the white-out** | Seated is allowed throughout; the gun arms after the white-out |
| **Docking clamp** | SAFE; seated is still allowed; get down to unload |

#### What could break, and the regression checks

| System | Risk | Check |
| --- | --- | --- |
| **Off-block, air, outside checks** | The gunner is counted as outside: the 100 shuttle fee, Air draining, CREW OUTSIDE, Hull-O-Vision AUTO | Seated through off-block (no fee, no shuttle); `AirShow` in the seat (Cabin); `EvaStatus` (not outside); Hull-O-Vision stays on DOOR |
| **Passengers and the aisle** | The shrunk capsule or the drop-out blocks NavMesh walkers; a passenger stuck under the boots | Boarding with a gunner seated: every passenger reaches rows 2 and 3; drop out onto a standing passenger: they are nudged |
| **Pilot seat code** | The free-yaw option leaks to the pilot or copilot seat | The pilot ±120 and copilot ±110 limits still hold |
| **Stage 11 blowout, felt motion, rock hits** | The gunner is pulled, kicked or thrown | Pop the rear door in flight with a gunner seated: they stay |
| **Vitals** | A blacked-out gunner stays in the dome, or falls through the floor | `VitalsAir 0` while seated: limp under the hatch, revivable |
| **EVA** | The barrels shove a spacewalker; the tether snags on the dome | Jet round the bubble while it turns; clip on, walk the crown line past it |
| **Asteroid field** | Busts desync between machines; fragment ids clash with `NavRock` debug ids; a late joiner sees busted rocks | The P2 tests below; `NavFieldStatus` on host and client match |
| **Payout and record** | Saves or busts counted twice on a replay or a restart | The results line matches `PillboxStatus`; the record goes up once a run |
| **Performance** | 5 bolts a second plus 88 rocks plus the scope | `stat unit` in a field with the gun firing at 4 players |

#### Test list

**Solo**
- [ ] P1: force it on: bubble, cord, placard, puff. Man it, look all round; the collar stops the barrels aft; drop out.
- [ ] P1: sit in it from Boarding through the takeoff and the white-out: no fee, Air full, not outside.
- [ ] P2: `NavRock small 0 0 6`: one bolt shatters it; SAVE and the bark; results "Rocks busted: 1 (1 save)".
- [ ] P2: `NavRock medium 0 0 6`: three hits, two fragments; let one hit the ship.
- [ ] P2: hold the trigger: overheat at about 2.8 s, steam in the cabin, a 4 s lock.
- [ ] P2: fire on the ground, in the Hangar, docked: SAFE click, nothing sent.
- [ ] P2: AUTO plus you on the gun through 5 fields: write down hits and saves.

**2 players (listen server + 1 client; the client is the gunner)**
- [ ] P1: the host sees the bubble follow the client's aim smoothly and the boots in the cabin.
- [ ] P1: the client takes the gun, the host tries: "occupied". The client drops out; the host takes it.
- [ ] P2: the client busts a small rock at 300 m: it shatters on both screens at the same moment, no damage.
- [ ] P2: a medium split: the fragments are on the same paths on both screens.
- [ ] P2: the client drops while seated: the seat frees, the ladder rolls up on the host.
- [ ] P2: a late joiner after a split sees the same fragments and no busted rocks.

**3-4 players**
- [ ] Pilot, copilot, gunner, repairer through 3 fields: hits under 0.5 a field on average; a large rock still comes
      through now and then.
- [ ] A spacewalker jets in front of the guns while the gunner fires: ZAP, "Hey!", no harm.

**With lag (100 ms / 2 %, then 200 ms / 2 %)**
- [ ] The client gunner hits what they aim at on screen at 200 ms (10 shots at a still `NavRock`: at least 9 count).
- [ ] The host pilot swerves during the client's shot: the shot is judged where the client saw it.
- [ ] Overheat on the client: the needle doesn't jump back more than 5 %; the server refuses shots in the lock.

#### Build order and owners

0. **Before P1: the switch-on stage S1** (`Docs/SwitchOn_Plan.md`): fields in real runs, the run levels. P1's
   measurements M1-M7 use the full field (`NavField template` or a company past its light fields).
1. **P1** (one PR):
   - pipeline-artist imports `--set Pillbox`;
   - gameplay-coder writes the turret, seat, cord, repeater and fit;
   - physics-netcode does the aim replication, the capsule checks, the barrels' collision and the tether wrap;
   - editor-operator places the turret and runs M1-M7;
   - reviewer-qa reviews it.
   - **The M1-M7 numbers go into this section before P2 starts.**
2. **P2** (one PR):
   - physics-netcode writes the shot test, ring buffer, busts, splits, saves, `PillboxBot` and bolt drawing;
   - gameplay-coder does the fire input, heat, dial, SAFE, SAVE cue, results line and record;
   - pipeline-artist and editor-operator do the effects and sounds;
   - editor-operator runs the 2P lag tests and 10 human fields (for economy-designer);
   - reviewer-qa reviews it.
3. **P3** (one PR):
   - economy-designer re-runs the sims with the human hit share, and writes the rows and copy;
   - art-director writes the page brief;
   - pipeline-artist makes the page art;
   - gameplay-coder does the shop flip, ledger line and template slot;
   - editor-operator runs the regressions;
   - reviewer-qa reviews it and updates `Docs/Mechanics.md`.

P1-P3 touch the field and nav (physics-netcode) and a new turret actor (gameplay-coder), so they can run alongside R4
(personal cosmetics, UI). R5 after both.

**What could be dropped:** none of the three stages can be dropped and still sell the pillbox, but each can stop
short:
- **P1** alone merges as a lookout seat (behind the debug force).
- **P2** can drop the nudge, "Mark it!", junk and the ZAP shove.
- **P3** can drop the Cool-Jet Barrels and the Hull Status Board circle.
- If M3 or M4 says rocks can't be hit by hand, P2 is reworked before code, not dropped.

#### Playtest checklist (Jake's crew, after P3)

- [ ] Fresh company: the pillbox page says COMING SOON 0/3; the roof shows the FUTURE OPTION cap.
- [ ] Three runs later: the ledger line, the page orderable. Buy it with two signatures: the dome lands with the puff.
- [ ] The field's PA call: does someone run for the gun without being told? How long does it take?
- [ ] Count over 5 fields: hits with a gunner against without; saves a field. **Felt:** at least one SAVE in most
      fields. **Pilot still matters:** a decent pilot alone beats AUTO plus the gunner.
- [ ] Does the gunner know which rocks matter (the repeater, the copilot's calls), or shoot at scenery?
- [ ] Is overheating a fun limit or a chore? Does the steam into the cabin get a laugh?
- [ ] Ride the takeoff in the bubble. Is it the best seat in the house?
- [ ] Solo: AUTO plus the gun through a field while a fire starts below. Fair, or too much?

#### For economy-designer

1. **Fields on in every run** moved to the switch-on stage (`Docs/SwitchOn_Plan.md` section 7). For P3, only: the
   pillbox's numbers on the full field, not the light one.
2. **The hit share from humans, not the bot.** Use editor-operator's 10 human fields from P2, not `PillboxBot`, for
   `Pillbox.TargetHitShareBusyGunner`. Keep the rule that **a decent pilot alone beats AUTO plus a gunner**, and that
   a field is never free.
3. **7,500 for a toy that pays back in 200+ runs.** After R3 a clean crew buys the ratchet, hose and seats in runs
   1-3. Is "owned around run 6" still true? Is 7,500 the right first "big toy" when it is bought for fun, not money?
   (Lesson 2 says that's fine if it's felt.)
4. **Cool-Jet unlock:** 50 rocks busted counts drifters too, which a gunner can shoot for fun. That may be 2-3 fields.
   Should it count saves instead (`RocksSaved`), or a higher number of busts? It is a Could, so this only sets the
   counter's meaning.
5. **Hazard pay and the late fee** stay as built. Does a 3-4 crew with pilot and gunner make the field net too
   positive (hazard pay 100 against under 0.5 hits)?

#### For physics-netcode

1. **The direction error (M2):** if the drawn rock seen from the dome differs from its nav direction by more than the
   aim help, either move the gunner's compression to the eye, or widen the help. Your call after M2.
2. **The rewind window:** the plan clamps `ShotTime` to 0.25 s back. Clients draw about 100 ms behind, so a 200 ms
   client's shot can be 0.3 s old. Set the clamp from the lag test (0.4 s?), and say what it lets a cheater do.
3. **Fragment ids:** `FragmentBase (256) + 2 x parent + k` against the `NavRock` debug range and the 16-hit and
   48-bust limits. Do they clash, and does a late joiner rebuild a busy field in one frame?
4. **Re-aims:** confirm the shot test on `GetPositionAt` with the piecewise path, and the save test against the
   compound hit shape on the current course.
5. **The capsule in the hatch well:** does it stay inside `AShipInteriorVolume`, the air spaces and the hold or outside
   tests, and away from the movement trust rules near physics bodies?
6. **EVA:** barrels with no pawn collision; the tether wrap round the collar and dome; a spacewalker standing on the
   dome while it turns.

#### Open questions for Jake (only these two)

The "every run has a field" question moved to `Docs/SwitchOn_Plan.md` (question 1).

1. **The pillbox is a toy, not a saver:** 7,500 that pays back in 200+ runs on the starter field, bought because it's
   fun. Is that what you want from the first big upgrade, or should it earn its keep (for example, Gibby's "pest
   control" pay per save, which Pillbox_Plan question 2 already asks)?
2. **The rope ladder and the dangling boots** (Pillbox_Plan question 1): keep the joke, or a plain fold-down ladder?
   Nothing in the build depends on the answer until the art pass.

## 13. Numbers and the sim

`Tools/EconomySim/reward_sim.py` draws each run's net from the existing sims (ship damage on, the measured starter field
on every run), plays 4,000 careers of 20 runs (two cargo runs, then cargo and passenger, then mixed runs mixed in from
run 6: a GUESS at what crews pick), buys down a fixed wish list, and checks the W rules. 2 players:

| Crew | Mean net (cargo / passenger / mixed) | First upgrade | Pillbox (median / 90%) | Whole Must list (16,100) | Ever in debt | Hat every |
| --- | --- | --- | --- | --- | --- | --- |
| Clean | 2,460 / 2,632 / 4,210 | run 1 | run 6 / 6 | run 6 | 0% | 3.0 missions |
| Sloppy | 1,137 / 581 / 1,739 | run 1 | run 13 / 18 | run 13 | 52% (1.1 runs) | 4.0 |
| Chaotic | -768 / -2,264 / -1,765 | never | never | never | 100% | 5.1 |

Solo: clean owns the pillbox around run 7, sloppy not within 20; 3-4 players match the pair (pay does not scale with
crew size).

**Rules (all pass with 1, 2, 3 and 4 players):** W1 a clean crew's first upgrade after run 1 or 2; W2 a sloppy crew's
by run 3; W3 the pillbox costs 2-4 clean runs' net; W4 a clean crew owns it around runs 5-9; W5 no upgrade pays for
itself in under 10 runs; W6 one clean cargo run climbs out of the debt floor in at least half of runs (that is why solo's
floor is -2,000: a clean solo cargo run nets about 2,230); W7 a chaotic crew still earns a 250 GB cosmetic every 6
missions or sooner; W8 a 250 GB cosmetic every 3-4 missions (2-3 in crews of 3-4); W9 a clean crew owns the whole Must
wish list around runs 6-14.

**What the sim says that the design has to live with:**
- **A chaotic crew never shops the team side.** It sits at the debt floor and Gibby writes off about 1,800 a run. That is
  the safety net working (no game over, no hole you can't climb out of), and its players still get hats, commendations
  and unlocks. A crew that gets better climbs out with one clean run about half the time. If playtests show real crews
  stuck at the floor, the fix is a gentler starter contract, not a bigger float.
- **A clean crew outruns the first catalogue.** By run 20 a clean pair banks about 47,000 with nothing left to buy. Fine
  for the first playable (that is about 3-4 hours of play). See the long tail.

### The long tail (direction, not built)

The catalogue must grow faster than a clean crew's bank, or money stops meaning anything. **[Claude, 18 Dec 2026]**
- **Destination licences are the big sink** for the Growing fleet stage (Economy "Progression feel"): the Moon run is
  bought, not unlocked (a "Lunar Landing Rights" certificate, around 15,000-20,000, priced when the Moon is specced),
  with a record unlock first ("10 runs completed"). Farther destinations pay more and cost more fuel.
- **Each new destination adds its own upgrades** (heat shielding for Cinderlow, a better ticket scanner for busy routes)
  and its own liveries.
- **Room upgrades** (the Vision's lounge, bar under an arch, better toilet) are the late, expensive cabin items.
- **No interest on savings, no stock market.** Gibby is a cheapskate, not a bank.

## 14. Playtest checklist (2+ players)

- [ ] New company: bank 1,000 on the ledger; the Hangar shows the Wish Book, lever and mirror; boarding has not started.
- [ ] Client orders the lava lamp, host countersigns: 400 leaves the bank on both screens, the lamp appears on the dash.
- [ ] Host orders, nobody countersigns: after 20 s the order lapses, the bank is unchanged.
- [ ] Return the lamp before the gate: 400 back; after the gate the RETURN button is gone.
- [ ] Pull OPEN THE GATE: the boarding clock starts at its full time; the run plays as before.
- [ ] Finish a run: the ledger's closing balance is the opening plus the statement's net; reload the company after
      quitting on the results screen: the same balance.
- [ ] Force a big loss into debt: the Easy Credit line, the floor write-off line, CREDIT HOLD on the team tabs, the YOU
      tab still sells.
- [ ] Fly 3 field runs: the pillbox appears in the catalogue on run 3's ledger; buy it: the dome drops onto the mount,
      the ladder appears; the client can man it.
- [ ] Two players pick the same suit colour: the second gets the next free one; both see each other's colours on the
      jumpsuit collars and on EVA suits.
- [ ] Buy a fez with Gibby Bucks, put it on at the mirror: the other player sees it; inside the bubble helmet it stays
      on, squashed; the black and white suits show trims in a contrasting ink.
- [ ] A player who joins mid-Hangar sees the paint, the decor and everybody's hats.
- [ ] Solo: orders need no countersign; the allowance is x1.5.

## 15. Owners

- **game-designer:** this plan; the commendation list; the Hangar's flow; the destination licence direction.
- **economy-designer:** `Data/Milestone5_Rewards.csv`, `Data/Catalogue.csv`, `reward_sim.py`; re-running the run sims
  with each upgrade fitted (R3); the long-tail prices with each destination.
- **gameplay-coder:** company save and component, ledger, Hangar hold and gate lever, Wish Book, orders, unlocks,
  commendations, allowance, profile cosmetics, replication of equipped items.
- **physics-netcode:** upgrade effects on physics (straps, hose), the pillbox's P2 (already theirs), decor props that
  wobble.
- **art-director:** `Docs/Art/RewardLoop_Brief.md`, the colour rules for trims and hats against the eight suit colours,
  tuning the suit swatches off the reserved gameplay colours, the catalogue's look and voice.
- **pipeline-artist:** the content list. **editor-operator:** placing the Hangar props, the paint booth, the 2- and
  3-player tests. **reviewer-qa:** no team purchase can be made by a client alone; GB never reach the bank;
  `Docs/Mechanics.md` when built.

## Design calls (18 Dec 2026, Claude while Jake was away; change any)

1. **Two pockets:** the company bank (credits) buys ship upgrades, paint and decor; personal Gibby Bucks buy personal
   cosmetics. Nothing converts between them.
2. **The company lives in the host's save** (3 slots); personal things in each player's profile.
3. **Start with 1,000 credits.** Run nets go in when Payout starts.
4. **Debt as Economy decided:** Easy Credit 10% (min 50), floor -2,500 (**-2,000 solo**, new), CREDIT HOLD closes only the
   team side.
5. **A new untimed Hangar between runs** (not a new mission phase), with the Wish Book, paint booth, locker mirror and
   the host's OPEN THE GATE lever.
6. **Company orders need a second player's countersign within 20 s** (solo: none); the host can cancel; full returns
   until the gate opens.
7. **Upgrades are fitted at once by Gibby's Fit-Out Crew and always on;** paint is the one choice.
8. **Unlocks come from the company record and count every run, whatever the stamp;** five free commendations.
9. **First catalogue:** Quick-Ratchet 1,200, Long-Reach Hose 1,500, Padded Seats 2,000, **Rock-Buster Pillbox 7,500
   (unlocks after 3 field runs)**; Should: Turbo Welder 2,500, Auto-Belts 3,500; Could: Cool-Jet Barrels 2,500.
10. **No upgrade pays for itself in under 10 runs;** the pillbox is a toy on the starter field (saves about 15-35 a run).
11. **Identity is free:** suit colour (Jake's eight), skin tone and head shape are never sold. Suit colour also shows on
    the jumpsuit's collar and cuffs.
12. **Cosmetics never recolour the suit or its collar and cuffs;** trims and decals use a neutral ink picked by suit
    colour; hats avoid the eight suit colours; your hat stays on, squashed, inside the bubble helmet.
13. **Gibby's Crew Allowance:** 60 / 40 / 20 GB per player by stamp, x1.5 solo, so a hat comes every 3-4 missions.
14. **Personal cosmetics:** 150 / 250 / 400 GB bands; no returns.
15. **The long tail:** destination licences are the big credit sink of the next milestone; no interest on savings.

## Design calls (25 Dec 2026, Claude while Jake was away; change any)

1. The Hangar is held on the Gate 3 deck at Gibby Field (not the pad or the dome), with the phase None and a replicated
   `bInHangar`; `StartMission` does every reset, then holds; the gate lever starts Boarding.
2. The Hangar also opens at a session's first auto-start; the debug `MissionStart` and `ttm.SkipHangar 1` skip it.
3. Crates can't be grabbed in the Hangar, so nobody loads before the Boarding clock.
4. R2 lists only the lava lamp and the bobblehead (a new `InShop` column); the bobblehead is free after one run until
   R5's commendation gives it.
5. One pending order per company at a time; the requester or the host can cancel; the requester leaving cancels it.
6. Returns by the requester or the host, no countersign, full price, only in this Hangar visit; the return list is not
   saved.
7. CREDIT HOLD refuses every team item, the 0-credit one too; an order may not take the bank below 0; returns always work.
8. Pulling the gate cancels a pending order and ends the return window.
9. No vouchers in R2 (no source exists since the side gig redesign).
10. Decor is shown on each machine from the replicated `OwnedIds`; no new saved fields, `SaveVersion` stays 2.
11. R3 is the three small upgrades in one PR; the pillbox is its own stage (P1, P2, then P3 with the shop item).
12. Every upgrade reads ownership live through one `IsOwned` helper on the replicated `OwnedIds`; a running hold keeps
    the time it started with.
13. Quick-Ratchet halves strap and unstrap; the Long Hose is an 18 m depot hose plus a clamp that holds every other
    unbraced surge ("lighter" dropped); Padded Seats make every mood loss x0.8 while seated, except being thrown out.
    **Changed by 14 and 15.**
14. After economy-designer's check, the Quick-Ratchet also self-latches before lift-off: a cargo crate carried and set
    down gently (under 350 cm/s) on a free tie-down spot straps itself after 0.75 s at rest, with nobody holding it.
    Shoved, thrown, dropped, bumped crates and bags don't latch. In flight, strapping is by hand at 0.75 s. Agreed with
    the coordinator; a "tap the lever" version is kept in reserve if playtests find it too automatic.
15. Padded Seats are x0.6 on seated mood losses (was x0.8); the tufted seat ships; the port's ring lamp is its own mesh
    with dark / green / red 2 Hz / two green winks; a TOTAL LOSS counts towards the Long Hose's 2 runs.
16. The pillbox is three stages after R3: P1 the bubble as a lookout seat (with M1-M7 measured in the built game before
    any gun number is trusted), P2 the gun, P3 the shop. (The starter field in real runs moved to the switch-on stage,
    `Docs/SwitchOn_Plan.md`, before P1.)
17. The pillbox reads `IsOwned(UPG_Pillbox)` from P1 (forced by `ttm.Upgrade.Force pillbox on`); no `bHasPillbox`
    template flag.
18. The gunner's pawn stays in the cabin, its capsule shrunk into the hatch well; only the camera and pose go up, so
    off-block, air, CREW OUTSIDE and the pawn wall are unchanged.
19. The gun is armed only in space flight (after the E5 white-out, until the docking clamp); the seat is open any time.
20. A bust of a rock that would have hit is a SAVE (cue, bark, results line); a threat-bar repeater sits in the dome;
    the barrels never collide with pawns. A decent pilot alone must still beat AUTO plus a gunner.
