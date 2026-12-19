# Reward Loop Plan: the bank, the catalogue, cosmetics and ship upgrades (milestone 5)

**Status (18 Dec 2026): spec only, nothing built.** Owner: game-designer, numbers by economy-designer. The build spec for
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
| **R2. The Hangar and the Wish Book** | The Hangar hold before Boarding (`bInHangar`, the gate lever, `TTM.SkipHangar`), `DT_Catalogue` from `Data/Catalogue.csv`, requisition, countersign, cancel, returns, vouchers, unlocks from the record, the Fit-Out Crew for decor and the bobblehead | gameplay-coder; editor-operator places the kiosk and lever; pipeline-artist the props | 2 players: order, countersign from the client, item fitted on both screens; a lapsed order spends nothing; return before the gate; refused in debt; solo needs no countersign |
| **R3. First upgrades and the pillbox in the shop (P3)** | Quick-Ratchet, Long-Reach Hose, Padded Seats; the pillbox bought (after P1 and P2), `bHasPillbox` read from the company | gameplay-coder, physics-netcode (hose, straps); economy-designer re-runs the sims with each fitted | Each upgrade does its one thing for host and client; the pillbox appears after purchase only |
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
