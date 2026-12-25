"""Mixed run sim (milestone 5, Docs/MixedRuns_Plan.md, stage 14): 4 passengers and 3 crates on one flight.

A mixed run is the cargo run and the passenger run played by the same crew at once, sharing one ship, one clock and
one bill. This sim plays both existing sims with the same run seed (so the shared checks, the door and the chaos draws
come out the same in both), then merges them under the mixed-run rules:

- Boarding and Pre-flight Checks are ONE phase each: the crates, the bags and the buckling are one pile of work on
  one clock (Mixed.BoardingSeconds, Mixed.PreflightChecksSeconds), billed as one late fee each.
- One checklist: the cargo checks plus SEAT BELTS. Shared consequences (hose, gyro, cart, door, shuttles) are billed
  once; the cabin's own consequence (passenger thrown from seat) is added.
- The turnaround: Cargo Unload and Shore Leave run side by side and the pump is open (see turnaround() for who does
  what with 1-4 players, "split" or "together"). Shore Leave is the passenger sim's stage 13 timeline (unbuckle, the
  walk out, 90 s free time, the horn, the round-up behaviours) with the herders the turnaround plan frees up; it is late
  if the last passenger is aboard after its timer. The pump slot starts with the Refuel phase, after the turnaround.
- One refuel, one fuel bill (the cargo sim's).
- Pay = (delivery pay + fares) x Mixed.ContractPayMultiplier (the "Combo Saver" rate). Best possible net = full delivery pay + full Fine fares
  - one full fill. EXEMPLARY needs nothing lost, left, towed or fetched on either side.
- The damage layer (damage_sim.py, kind "mixed") flies the passenger timeline (Cruise 120 s, the blowout on half the
  runs) through the asteroid field and hurts both the cabin and the hold: the field's moods (near misses, hits, thrown
  passengers, "What a ride!") and the F5 moods (air leak, smoke, bag plugs, foam) are priced in fares at the Combo Saver
  rate, repair time costs service, and the first hold hit pops a tie-down and frees a crate (F5.7). A mixed leg with a
  field pays the hazard pay (Field.HazardPay, flat, not x the Combo Saver rate) and it counts in the best possible net,
  as on the single runs (fixed 17 Dec 2026; before, mixed runs had neither).

Solo mixed contracts carry 2 passengers (Carry-on, Suitcase) and 2 crates (Small, Fragile); "CREW OF 2+ RECOMMENDED".

14c (19 Dec 2026): the passenger with freight. Mr. Vandersnoot (P-02) owns the Fragile crate: its dents cost him mood,
the CheckCrate want sends him to the hold to worry, and the receipt sets his mood (+10 intact, 0 on a bad receipt).
See freight_hook(); --no-fretter plays the run without him (an ordinary Fragile crate).

Run from the repo root:  python Tools/EconomySim/mixed_sim.py [--players 2] [--runs 10000] [--no-damage]
Exit code 1 if a mixed-run rule (M numbers) fails.
"""

import argparse
import os
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_sim as cargo  # noqa: E402
import passenger_sim as pax  # noqa: E402
import damage_sim as dmg  # noqa: E402

PUMP_TAIL_S = cargo.REFUEL_UNPLUG_HANG + cargo.REFUEL_DEPART_WALK
# Turnaround time model: the unload and the refuel are the cargo sim's; the shore leave round-up is the passenger
# sim's stage 13 timeline (passenger_sim.shore_leave, 18 Dec 2026; before it: 60 crew person-seconds after the horn).
# Run length (GUESSES, minutes, clean 2-player crew, for pay per minute only): boarding, checks, launch, flight, dock,
# unload/shore leave, refuel, payout. Cargo Cruise 90 s with a field; passenger and mixed fly 120 s + 30 s events; mixed
# boards for up to 240 s and its turnaround replaces the unload and shore leave.
# F7 docking station (18 Dec 2026): Arrival to the contact grows from about 14 s to about 64 s (clean crew by hand;
# AUTO's 18 s braking approach, 1d3c3f7), +0.8 min on every run type (was cargo 11, passenger 15, mixed 16.5).
# Stage 8 (18 Dec 2026): Ticket Check is 60 s of flight before the Cruise leg on passenger and mixed runs (was 1 s), +1.0
# min on both (was passenger 15.8, mixed 17.3).
RUN_MINUTES = {"cargo": 11.8, "passenger": 16.8, "mixed": 18.3}   # with the old 12 s launch from the pad


def run_minutes(kind):
    """The guessed run length with the Earth launch (EarthLaunch_Plan, 20 Dec 2026): off-block to takeoff on AUTO
    (run_sim.launch_extra_s) on top of the pad-launch guess. A crew's own taxi moves it per strategy (section 4)."""
    return RUN_MINUTES[kind] + cargo.launch_extra_s(cargo.TAXI_AUTO_S) / 60.0

# The contract (Docs/MixedRuns_Plan.md, capacity): 4 passengers and 3 crates in the aft hold; solo 2 and 2.
# --solo-full (MixedRuns_Plan economy item 9, 19 Dec 2026): until the solo contract (Should) is built, a solo player
# gets the full contract at the Combo Saver rate with the x1.25 timers.
SOLO_FULL = False
CRATES = {"crew": ["Small", "Fragile", "Heavy"], "solo": ["Small", "Fragile"]}
PAX_N = {"crew": 4, "solo": 2}
BAGS = {"crew": ["CarryOn", "Suitcase", "Suitcase", "Trunk"], "solo": ["CarryOn", "Suitcase"]}

# Who does what at the turnaround (both clocks start together; the pump is open). Each plan names who unloads, who
# rounds up (and when) and who refuels (and when). "split" is the plan's natural split; "together" does the halves
# one after the other with everyone (MixedRuns_Plan, money target 3).
PLANS = ("split", "together")


STRATEGIES = {
    "thorough (do every job)": ({}, {}),
    "leave the Heavy on the dock": ({"forfeit_types": {"Heavy"}}, {}),
    "leave the oversize item at the bag drop": ({"forfeit_types": {"Tuba", "Clock", "Canoe"}}, {}),
    "leave the last passenger at the gate": ({}, {"leave_pax": 1}),
    "leave the Heavy AND the last passenger (lighten the load)": ({"forfeit_types": {"Heavy"}}, {"leave_pax": 1}),
    "throw every crate and bag": ({"rush": 1.0}, {"throw_bags": 1.0}),
    "skip every pre-flight check": ({"force_skip": set(cargo.CHECKS)}, {"force_skip": set(pax.CHECKS)}),
    "never buckle anyone": ({}, {"forget_buckle": 1.0, "rebuckle": 0.0}),
    "skip the straps (save boarding time)": ({"force_skip": {"straps"}}, {}),
    "depart with one passenger still ashore": ({}, {"fetch_n": 1}),
    "keep everyone belted, horn at once (nobody ashore)": ({}, {"no_shore": True}),
    "depart from the Turnaround without signing (tank full)": ({"depart_unsigned": "full"}, {}),
    "depart unsigned when both halves are done (skip the pump)": ({"depart_unsigned": "now"}, {}),
    "leave the taxi to AUTO (nobody flies it)": ({"taxi_auto": True}, {"taxi_auto": True}),
    "race the taxi (flat out, jump the clearance)": ({"taxi_race": True}, {"taxi_race": True}),
    "slow and thorough (late on every clock)": ({"speed": 2.0}, {"speed": 2.0, "shore_late": 1.0}),
    "slow, and sign the unload early": ({"speed": 2.0, "sign_early_if_late": True}, {"speed": 2.0}),
}
# The Turnaround shortcuts (MixedRuns_Plan economy items 7 and 8): they save turnaround time, so M14 also judges them
# per minute (the run length moves by the turnaround seconds saved against the thorough crew).
TURNAROUND_SHORTCUTS = ("depart with one passenger still ashore", "keep everyone belted, horn at once (nobody ashore)",
                        "depart from the Turnaround without signing (tank full)",
                        "depart unsigned when both halves are done (skip the pump)")
# Earth launch (EarthLaunch_Plan): the taxi choices. Racing is a shortcut (M8, M9, M16); AUTO is not (it skips nothing),
# so it is left out of M8 and M9 and reported against the pilot's taxi per minute instead.
TAXI_STRATS = ("leave the taxi to AUTO (nobody flies it)", "race the taxi (flat out, jump the clearance)")
SIGN_S = 3.0          # GUESS: the walk to SIGN FOR DELIVERY on the berth and the 1 s hold, saved by not signing


def load(m3, m4, m4f, m5):
    cfg = dmg.load_all(m3, m4, m4f)
    for k, v in cargo.load_config(m5).items():
        cfg[k] = v
    for t in OVERSIZE_ITEMS:                       # 14d: the three DA_CrateType_Oversize* share one set of numbers
        cfg["DeliveryPay." + t] = cfg["OversizeBagFee"]
        cfg["ForfeitFee." + t] = cfg["ForfeitFee.Oversize"]
        cfg["DeclaredValue." + t] = cfg["DeclaredValue.Oversize"]
    return cfg


def crate_types(k, seed_i=None):
    """The contract's crates; on a crew contract with 14d, plus the oversize item rolled at MissionStart (one of three,
    the same for every replay of the run). seed_i None = the pay list (all three items pay the same)."""
    types = list(CRATES[k])
    if OVERSIZE and k == "crew":
        if seed_i is None:
            types.append(OVERSIZE_ITEMS[0])
        else:
            i = int(cargo.Dice(seed_i).random("oversize.item") * len(OVERSIZE_ITEMS))
            types.append(OVERSIZE_ITEMS[min(i, len(OVERSIZE_ITEMS) - 1)])
    return types


def contract(players):
    return "solo" if players == 1 and not SOLO_FULL else "crew"


def pay_mult(cfg, players):
    if players == 1 and not SOLO_FULL:
        return cfg["Mixed.SoloContractPayMultiplier"]
    return cfg["Mixed.ContractPayMultiplier"]


def best_possible_net(cfg, players=2):
    k = contract(players)
    pay = sum(cargo.pay_of(cfg, t) for t in crate_types(k)) + PAX_N[k] * cfg["Fare"]
    return pay * pay_mult(cfg, players) - cargo.full_fill_litres(cfg) * cfg["DepotFuelPricePerLitre"]


def turnaround(cfg, players, plan, unload_s, refuel_s_by, speed):
    """Who does what at the turnaround, from the docking clamp (time 0). unload_s(n) = unload length with n hands (the
    cargo sim's, chaos included); refuel_s_by(n) = pump job length with n hands (clipped flow when alone). Stage 13
    (18 Dec 2026): the passengers must be unbuckled before they can walk out, and the round-up is the passenger sim's
    timeline (pax.shore_leave), so this returns (unbucklers, plan_of, tl): plan_of(unbuckle ends) gives the rear door,
    the herders and the door minder to the passenger sim, and fills tl with the unload end (u) and the refuel end (f;
    or after=True and the refuel's length when everyone refuels after the round-up)."""
    walk = lambda m: m / pax.CREW_MS * speed  # noqa: E731
    seat_door = pax.SEAT_TO_INNER_M + pax.INNER_TO_REAR_M
    tl = {}
    unb = [pax.COCKPIT_TO_CABIN_S]
    if players == 1:                         # unbuckle, open the door, unload, refuel, then the horn and the stragglers
        def plan_of(ends):
            door = ends[0] + walk(seat_door) + pax.ACTION_S
            u = door + unload_s(1)
            f = u + refuel_s_by(1)
            tl.update(u=u, f=f, after=False)
            return dict(door=door, herders=[(f, "pump")], minder=False, refuel_end=f)
        return unb, plan_of, tl
    door = pax.DOCKER_DOOR_S * speed         # the docker is aft: the rear door opens at once for the unload
    if plan == "together" or players == 2:
        def plan_of(ends):
            lag = (ends[0] + walk(seat_door)) / players          # the unbuckler joins the unload late
            u = unload_s(players) + lag
            if plan == "together":                           # everyone unloads, everyone rounds up, everyone refuels
                tl.update(u=u, f=None, after=True, refuel=refuel_s_by(players))
                return dict(door=door, herders=[(u, "door")] * players, minder=players >= 3, refuel_end=None)
            f = u + refuel_s_by(1)                           # 2: both unload; one rounds up, the other refuels
            tl.update(u=u, f=f, after=False, lone_pump=True)
            return dict(door=door, herders=[(u, "door"), (f, "pump")], minder=False, refuel_end=f)
        return unb, plan_of, tl

    def plan_of(ends):                       # 3-4: one unbuckles and minds the lounge; two unload
        lounge = (ends[0] + walk(seat_door + 12), "lounge")
        u = unload_s(2)
        if players == 3:                     # the two unloaders refuel together after the unload (full flow)
            f = u + refuel_s_by(2)
            tl.update(u=u, f=f, after=False)
            return dict(door=door, herders=[lounge, (f, "pump"), (f, "pump")], minder=False, refuel_end=f)
        f = refuel_s_by(1)                   # 4: the fourth refuels from the start; the unloaders mind the door after
        tl.update(u=u, f=f, after=False, lone_pump=True)
        return dict(door=door, herders=[lounge, (u, "door"), (u, "door"), (f, "pump")], minder=True, refuel_end=f)
    return unb, plan_of, tl


# --- 14c: the passenger with freight (Docs/MixedRuns_Plan.md, the mixed-run twists 1; economy item 5) ---------------
# Mr. Vandersnoot (P-02, seat 1B, index 1) owns the Fragile crate. The numbers are the Freight.* rows in
# Data/Milestone5_Mixed.csv plus the built Delta.WantServed (+15, Reassure), Delta.OwnBagDented (-8) and
# Delta.OwnBagLost (-25). The crate's state comes from the cargo sim (Crate.loose / shifted / dent_at / outcome). The
# CheckCrate want opens on a dent, on a loose crate's slide, or on the once-a-flight roll (sign off, Cruise); at most
# one at a time; the dent and slide triggers wait out the cooldown. Answered within Freight.IgnoreSeconds and the crate
# strapped and undented: served (+15). Otherwise he walks to it (at once if the crew is there, else after the ignore
# time) and worries until someone gets him back. GUESSES (playtest):
FRETTER = True                                      # --no-fretter: before 14c (an ordinary Fragile crate)
FRET_CRATE = "Fragile"                              # C-03
FRET_PAX = 1                                        # P-02 in the roster order
FRET_WALK_S = (pax.SEAT_TO_INNER_M + 5) / pax.PAX_MS   # seat 1B, the inner door, about 5 m of hold to his crate
FRET_LEAD_S = (pax.SEAT_TO_INNER_M + 5) / pax.LEAD_MS  # led back to a seat
FRET_FIX_S = cargo.STRAP_S_PER_CRATE + 1            # strap it in front of him, then hold Use 1 s ("That's better.")
FRET_NOTICE_S = (10, 40)                            # nobody answered: until someone sees him gone and walks aft (x speed)
FRET_SLIDE_AGAIN_P = 0.5                            # a crate left loose slides 30 cm again after the cooldown
FRET_DAMAGED_DELTA = None                           # None = the spec (a dented crate sets him to BadReceiptMood); a number
                                                    # = the softer option priced for Jake (a mood hit instead)
# 14d (oversize luggage, Should): Bev Kowalski (P-03, index 2) checks one oversize item, rolled at MissionStart. It is a
# crate in every rule (Data/Milestone5_Mixed.csv OversizeBagFee 150 pay line, forfeit 400, declared value 500; carry and
# damage in run_sim.py). Her rules: "fret" = a freight owner like Mr. Vandersnoot (the plan); "bag" = economy item 6's
# fallback (dents -8, lost -25, no CheckCrate want, nothing at the receipt).
OVERSIZE = True                                     # --no-oversize: before 14d
FIELD_ON = True                                     # S1 (switchon_sim, reward_sim): False = a quiet leg, no field, no hazard pay
OVERSIZE_ITEMS = ("Tuba", "Clock", "Canoe")
OVERSIZE_PAX = 2
OVERSIZE_OWNER = "fret"
FRET_SHOULD_WAIT_AT_PAD = False                     # the Should: he waits at the pad, so a bad receipt keeps his lounge gain


def freight_hook(cfg, cp, pp, players, crate_of, tl, who=FRET_PAX, tag="fret", mode="fret"):
    """The fretter for one mixed run. crate_of(final) gives his crate's Crate (the in-flight state, or the outcome the
    receipt reads). who: the owner's roster index; tag: the dice prefix ("fret" for Mr. Vandersnoot, so his draws never
    move); mode "fret" (the 14c rules) or "bag" (economy item 6's fallback: dents -8, lost -25, no want, no receipt).
    Returns (hook for passenger_sim.simulate, the stats dict it fills)."""
    st = dict(trips=0, served=0, worry=0.0, receipt="", in_hold_burst=False, opened=0, band="gone")
    sp = pp["speed"]
    serve = pp["serve"] * (pax.SOLO_SERVE_MULT if players == 1 else 1.0)
    strap_p = 0.5 + 0.5 * pp["serve"]                # a crew that answers mostly straps the loose crate in front of him
    T = cfg["CruiseSeconds.Passenger"]
    E = cfg.get("InFlightEventsSeconds.Passenger", 30)
    burst = T + cfg.get("BlowoutWarningStartSeconds", 10) + cfg.get("BlowoutWarningSeconds", 3)

    def flight(x, rng, D):
        c = crate_of(False)
        if c is None or c.outcome == "forfeited":
            if c is not None:
                x.mood += D("OwnBagLost")              # "My crate! It's still on the dock!" (at lift-off)
            return
        if c.dent_at == "board":
            x.mood += D("OwnBagDented")
        if mode == "bag":
            if c.dent_at == "flight":
                x.mood += D("OwnBagDented")            # the bag rules: each dent, no want
            return
        t_slide = rng.uniform(f"{tag}.slide_t", 0.0, T) if c.shifted else None
        trig = []
        if t_slide is not None:
            trig.append((t_slide, "slide"))
        if not pp.get("sign_on") and rng.random(f"{tag}.roll") < cfg["Freight.CheckRollChance"]:
            lo = max(pax.SIGN_OFF_AFTER_S, cfg.get("Freight.RollMinSeconds", 10))
            trig.append((rng.uniform(f"{tag}.roll_t", lo, max(lo, cfg.get("Freight.RollMaxSeconds", 60))), "roll"))
        trig.sort()
        loose = c.loose and c.outcome != "lost"
        dented = c.dent_at == "board"
        free_at, next_dent_slide, k = 0.0, 0.0, 0
        while trig:
            t, why = trig.pop(0)
            k += 1
            if why == "slide":
                if not loose:
                    continue
                if c.dent_at == "flight" and not dented:
                    dented = True
                    x.mood += D("OwnBagDented")
                t = max(t, next_dent_slide)
            t = max(t, free_at)                       # at most one want at a time
            if t >= T + E or pax.clamp(x.mood) < cfg["BandMin.Upset"] or x.status != "aboard":
                continue                              # past Arrival, Furious (no wants) or gone
            st["opened"] += 1
            answered = rng.random(f"{tag}.answer.{k}") < serve
            d = rng.uniform(f"{tag}.delay.{k}", *pax.SERVE_DELAY_S) * sp
            if answered and d < cfg["Freight.IgnoreSeconds"] and not loose and not dented:
                x.mood += D("WantServed")             # "Oh, good. Thank you."
                st["served"] += 1
                free_at = t + d
                next_dent_slide = free_at + cfg["Freight.CooldownSeconds"]
                continue
            with_him = answered and d < cfg["Freight.IgnoreSeconds"]
            go = t + (d if with_him else cfg["Freight.IgnoreSeconds"])
            arrive = go + FRET_WALK_S
            fix_t = arrive if with_him else arrive + rng.uniform(f"{tag}.notice.{k}", *FRET_NOTICE_S) * sp
            if loose and rng.random(f"{tag}.strap.{k}") < strap_p:
                loose = False                         # strapped in front of him
                back = fix_t + FRET_FIX_S * sp
            elif dented or loose:
                back = fix_t + FRET_LEAD_S * sp       # "It's DENTED!": led back by the hand
            else:
                back = fix_t + 1.0 * sp               # strapped and fine: hold Use 1 s and he walks back
            dur = back - arrive
            worry = max(cfg["Freight.WorryCapPerTrip"],
                        cfg["Freight.WorryDelta"] * int(dur // cfg["Freight.WorryTickSeconds"]))
            x.mood += worry
            st["trips"] += 1
            st["worry"] += worry
            if arrive <= burst <= back:
                x.in_hold_at_burst = True
                st["in_hold_burst"] = True
            free_at = back + FRET_WALK_S
            next_dent_slide = free_at + cfg["Freight.CooldownSeconds"]
            if loose and c.shifted and rng.random(f"{tag}.again.{k}") < FRET_SLIDE_AGAIN_P:
                trig.append((next_dent_slide + rng.uniform(f"{tag}.again_t.{k}", 0, 20), "slide"))
                trig.sort()

    def receipt(x, r, D):
        if x.status != "aboard":
            return
        c = crate_of(True)
        if c is None:
            return
        if mode == "bag":
            if c.outcome == "lost":
                x.mood += D("OwnBagLost")
            elif c.damaged and not c.dent_at:
                x.mood += D("OwnBagDented")            # dented at the unload
            st["receipt"] = "bad" if c.outcome != "delivered" or c.damaged else "intact"
            return
        if c.outcome == "delivered" and not c.damaged:
            x.mood += cfg["Freight.IntactDelta"]       # "Splendid!"
            st["receipt"] = "intact"
            return
        st["receipt"] = "bad"
        if FRET_DAMAGED_DELTA is not None and c.outcome == "delivered":
            x.mood += FRET_DAMAGED_DELTA               # the softer option for a dented crate (not the spec)
            return
        gain = 0.0
        sh = r.shore
        if sh is not None and sh.gains and who < len(sh.gains):
            before = FRET_SHOULD_WAIT_AT_PAD or tl.get("u", 0.0) <= sh.free_start
            gain = sh.gains[who] if before else 0.0
        x.mood = cfg["Freight.BadReceiptMood"] + gain  # "Look at it! LOOK at it!"

    def hook(stage, plist, rng, D, r):
        if stage != "flight":
            c = crate_of(True)
            if c is not None:
                st.update(dmg=c.damaged and c.outcome == "delivered", lost=c.outcome == "lost",
                          forf=c.outcome in ("forfeited", "undelivered"))
        if len(plist) <= who:
            return
        x = plist[who]
        if stage == "flight":
            flight(x, rng, D)
        else:
            receipt(x, r, D)
            st["band"] = pax.band_of(cfg, pax.clamp(x.mood)) if x.status == "aboard" else "gone"
    return hook, st


class MixedBill:
    __slots__ = ("pay", "bonuses", "fees", "net", "ratio", "stamp", "blocked", "late", "dmg", "base_net",
                 "turnaround_s", "fret", "fret2", "board_s", "launch_s")


def stamp_of(cfg, net, best, blocked):
    ratio = net / best
    if net >= 0 and ratio >= cfg["RatingExemplaryRatio"] and not blocked:
        return "EXEMPLARY"
    if net >= 0 and ratio >= cfg["RatingAdequateRatio"]:
        return "ADEQUATE"
    return "SEE ME"


# 14b (19 Dec 2026): the mixed template's own clocks (Data/Milestone5_Mixed.csv), read in place of the single-run rows
# while a mixed run is played: the dock clock (Phases[CargoUnload]), the shore clock (new template fields; shore leave
# owns it inside the Turnaround) and the pump slot (Phases[Refuel]).
MIXED_CLOCKS = {"CargoUnloadSeconds": "Mixed.DockClockSeconds", "CargoUnloadLateFee": "Mixed.DockClockLateFee",
                "ShoreLeaveSeconds": "Mixed.ShoreClockSeconds", "ShoreLeaveLateFee": "Mixed.ShoreClockLateFee",
                "PumpSlotSeconds": "Mixed.PumpSlotSeconds", "PumpSlotLateFee": "Mixed.PumpSlotLateFee"}


def mixed_run(cfg, cp, pp, players, seed_i, damage_p=None, plan="split"):
    saved = {k: cfg[k] for k in MIXED_CLOCKS}
    for k, m in MIXED_CLOCKS.items():
        cfg[k] = cfg.get(m, cfg[k])
    try:
        return _mixed_run(cfg, cp, pp, players, seed_i, damage_p, plan)
    finally:
        cfg.update(saved)


def _mixed_run(cfg, cp, pp, players, seed_i, damage_p=None, plan="split"):
    tm = cargo.timer_mult(cfg, players)
    neff = cargo.n_eff(players)
    k = contract(players)

    # --- the hold: the cargo sim, replayed (same dice) for the hands each job gets at the turnaround -------------------
    hold = {}
    types = crate_types(k, seed_i)

    def hold_run(nu, nr):
        if (nu, nr) not in hold:
            hold[(nu, nr)] = cargo.simulate(cfg, cp, players, cargo.Dice(seed_i), unload_players=nu,
                                            refuel_players=nr, crate_types=types)
        return hold[(nu, nr)]

    used = {}

    def unload_s(n):
        used["u"] = n
        return hold_run(n, players).unload_seconds

    def refuel_s_by(n):
        used["r"] = n
        return hold_run(players, n).refuel_seconds

    speed = pp.get("speed", 1.0)
    unb, plan_of, tl = turnaround(cfg, players, plan, unload_s, refuel_s_by, speed)
    fret = fret2 = None
    hooks = []

    def crate_getter(ctype):
        def crate_of(final):
            o_ = hold_run(used["u"], used["r"]) if final and "u" in used and "r" in used else hold_run(players, players)
            return next((c for c in o_.crates if c.type == ctype), None)
        return crate_of

    if FRETTER and FRET_CRATE in types and PAX_N[k] > FRET_PAX:
        hook, fret = freight_hook(cfg, cp, pp, players, crate_getter(FRET_CRATE), tl)
        hooks.append(hook)
    big = [t for t in types if t in OVERSIZE_ITEMS]
    if FRETTER and big and PAX_N[k] > OVERSIZE_PAX:
        hook, fret2 = freight_hook(cfg, cp, pp, players, crate_getter(big[0]), tl, who=OVERSIZE_PAX, tag="fret2",
                                   mode=OVERSIZE_OWNER)
        fret2["item"] = big[0]
        hooks.append(hook)
    if hooks:
        pp = dict(pp, freight_hook=lambda *a: [h(*a) for h in hooks])

    # --- the cabin (its shore leave timeline asks the turnaround plan for the door, the herders and the hold's jobs) ---
    saved_bags, saved_n = pax.BAGS, cfg["PassengerCount"]
    pax.BAGS = list(BAGS[k])
    cfg["PassengerCount"] = PAX_N[k]
    try:
        pax.BAG_LOOSE.clear()
        r = pax.simulate(cfg, pp, players, cargo.Dice(seed_i), shore_plan=lambda n: (unb, plan_of))
        pb = pax.bill(cfg, r)
    finally:
        pax.BAGS, cfg["PassengerCount"] = saved_bags, saved_n
    if "u" not in tl:                          # nobody aboard reached Shore Leave: the hold still turns round
        plan_of(list(unb))
    o = hold_run(used["u"], used["r"])         # the outcome with the hands that did the jobs
    r_end = r.shore.end if r.shore else 0.0
    t_end = max(tl["u"], r_end)
    f_end = t_end + tl["refuel"] if tl["after"] else tl["f"]
    if tl.get("lone_pump") and f_end > t_end:
        # Stage 13: the round-up often ends before a lone refueller (clipped flow) is done, and the pump slot starts
        # with the Refuel phase. Whoever is free walks to the pump and takes the second hand: full flow for the rest
        # (the last PUMP_TAIL_S of unplugging, hanging up and walking back do not halve).
        join = t_end + (pax.PUMP_TO_DOOR_M + pax.PUMP_EXTRA_M) / pax.CREW_MS * speed
        left = f_end - join - PUMP_TAIL_S
        if left > 0:
            f_end = join + left * cfg["ClippedFlowLitresPerSecond"] / cfg["FullFlowLitresPerSecond"] + PUMP_TAIL_S

    # --- 14b (MixedRuns_Plan, the Turnaround rules 1-3): the dock clock starts at the docking, like the shore clock, so
    # the signature time tl["u"] (the unbuckler's late start included) is what the dock fee and Quick turnaround read;
    # the cargo sim alone times the unload from the first hand in the hold. A signature stops the dock clock. ----------
    slot = cfg["CargoUnloadSeconds"] * tm
    du = cp.get("depart_unsigned")
    pump_skip = False
    if du:
        # Economy item 8: depart from the Turnaround with the receipt unsigned. Crates on the pad count as Delivered,
        # no Quick turnaround; the receipt freezes at the departure; the Refuel phase never starts (no pump slot).
        # "full": wait for the tank and both halves; "now": go when both halves are done and bill the fuel short.
        leave = max(t_end, f_end) if du == "full" else t_end
        if du == "now" and f_end > t_end:
            short = min(cargo.full_fill_litres(cfg),
                        max(0.0, f_end - t_end - PUMP_TAIL_S) * cfg["FullFlowLitresPerSecond"])
            if short > 0:
                o.pumped_l = max(0.0, o.pumped_l - short)
                o.shortfall_l += short
            f_end = t_end
        leave -= SIGN_S
        o.quick_turnaround = False
        if leave > slot and not o.unload_late:  # unsigned when the dock clock ran out: the fee, once
            o.unload_late = True
        t_end, f_end = leave, leave
        pump_skip = True
    elif tl["u"] > slot and not o.unload_late and not cp.get("sign_early_if_late"):
        o.unload_late = True                   # signed after the dock clock ran out, counting from the docking
        late_c = [c for c in o.crates if c.outcome == "delivered"]
        if late_c:
            late_c[-1].late = True             # the last crate down (approximation: one crate late)
    if o.quick_turnaround and tl["u"] > slot - cfg["QuickTurnaroundMinSecondsLeft"]:
        o.quick_turnaround = False
    cb = cargo.bill(cfg, o)

    # --- shared phases on one clock ----------------------------------------------------------------------------------
    board_t = max(r.last_seated, (o.board_work + r.board_work) / neff) + o.board_fixed
    boarding_late = board_t > cfg["Mixed.BoardingSeconds"] * tm
    belts_s = pax.PREFLIGHT_TASK_S["belts"] * cp.get("speed", 1.0)
    pf_t = (o.preflight_work + belts_s) / neff + o.preflight_fixed
    preflight_late = pf_t > cfg["Mixed.PreflightChecksSeconds"] * tm
    # the pump slot starts with the Refuel phase (after the turnaround); fuel pumped during the turnaround is free time
    pump_late = f_end > t_end + cfg["PumpSlotSeconds"] * tm and not pump_skip

    pay = (cb.pay + pb.pay) * pay_mult(cfg, players)
    bonuses = cfg["QuickTurnaroundBonus"] if o.quick_turnaround else 0.0
    bonuses += r.bonuses.get("Rescue", 0) + r.bonuses.get("Bounty", 0)
    if o.all_checks_true and r.checks_true and not preflight_late:
        bonuses += cfg["ByTheBookBonus"]

    fees = dict(cb.fees)
    fees["Late fees"] = (cfg["Mixed.BoardingLateFee"] * boarding_late
                         + cfg["Mixed.PreflightChecksLateFee"] * preflight_late
                         + cfg["CargoUnloadLateFee"] * o.unload_late
                         + cfg["ShoreLeaveLateFee"] * r.shore_late
                         + cfg["PumpSlotLateFee"] * pump_late)
    fees["Checklist consequences"] += r.thrown_fees
    fees["Passengers"] = r.fees.get("Passengers", 0)
    fees["Airlock and recovery"] = r.fees.get("Airlock and recovery", 0)

    b = MixedBill()
    b.pay, b.bonuses, b.fees = pay, bonuses, fees
    b.base_net = pay + bonuses - sum(fees.values())
    b.blocked = r.stamp_blockers > 0 or any(c.outcome != "delivered" for c in o.crates)
    b.late = dict(boarding=boarding_late, preflight=preflight_late, unload=o.unload_late, shore=r.shore_late,
                  pump=pump_late)
    b.turnaround_s = max(t_end, f_end)
    b.board_s = board_t
    b.launch_s = o.launch_s
    b.fret, b.fret2 = fret, fret2
    b.dmg = None
    total_dmg = 0.0
    towed = False
    hazard = 0.0
    if damage_p is not None:
        d = dmg.damage_run(cfg, damage_p, players, cargo.Dice(seed_i), "mixed", o.crates, FIELD_ON, len(pb.moods))
        # the field's and the F5 repairs' moods, priced in fares at the mixed rate (as damage_sim does for passengers)
        d.mood_cost = dmg.mood_money(cfg, pb, d) * pay_mult(cfg, players)
        d.mood_f5 = d.mood_cost - dmg.mood_money(cfg, pb, d, without_f5=True) * pay_mult(cfg, players)
        d.cough_mood = d.mood_cost - dmg.mood_money(cfg, pb, d, without_cough=True) * pay_mult(cfg, players)
        d.cough_cost += d.cough_mood                  # F7a: the engine's coughs (crates + moods), for the report
        d.effects += d.mood_cost
        d.total += d.mood_cost
        b.dmg = d
        total_dmg, towed = d.total, d.towed
        hazard = cfg.get("Field.HazardPay", 0.0) if FIELD_ON else 0.0   # a damage-layer run flies a field leg
    b.pay += hazard
    b.base_net += hazard
    b.net = b.base_net - total_dmg
    if b.dmg is not None and b.dmg.failed:            # F7: waved off at the station: no pay, no fares, no bonuses
        b.net -= b.pay - hazard + b.bonuses           # hazard pay for the field leg is still paid
        towed = True                                   # blocks EXEMPLARY like a tow
    best = best_possible_net(cfg, players) + hazard
    b.ratio = b.net / best
    b.stamp = stamp_of(cfg, b.net, best, b.blocked or towed)
    return b


def run_many(cfg, cp, pp, players, runs, seed, damage_p, plan="split"):
    return [mixed_run(cfg, cp, pp, players, seed * 1_000_003 + i, damage_p, plan) for i in range(runs)]


def summ(bills):
    n = len(bills)
    nets = [b.net for b in bills]
    out = dict(mean=statistics.mean(nets), p10=cargo.pct(nets, 0.1), p50=cargo.pct(nets, 0.5),
               p90=cargo.pct(nets, 0.9), loss=sum(x < 0 for x in nets) / n,
               stamps={s: sum(b.stamp == s for b in bills) / n for s in ("EXEMPLARY", "ADEQUATE", "SEE ME")},
               late={k: sum(b.late[k] for b in bills) / n for k in bills[0].late},
               dmg=statistics.mean(b.dmg.total for b in bills) if bills[0].dmg is not None else 0.0,
               mood=statistics.mean(b.dmg.mood_cost for b in bills) if bills[0].dmg is not None else 0.0,
               mood_f5=statistics.mean(b.dmg.mood_f5 for b in bills) if bills[0].dmg is not None else 0.0)
    cats = {}
    for b in bills:
        for k, v in b.fees.items():
            cats[k] = cats.get(k, 0) + v / n
    out["fees"] = cats
    out["pay"] = statistics.mean(b.pay for b in bills)
    out["bonus"] = statistics.mean(b.bonuses for b in bills)
    out["turn"] = statistics.mean(b.turnaround_s for b in bills)
    out["launch"] = statistics.mean(b.launch_s for b in bills)
    return out


def fmt(name, s, w=58):
    st = s["stamps"]
    return (f"  {name:<{w}} {s['mean']:>6.0f} {s['p10']:>7.0f} {s['p50']:>7.0f} {s['p90']:>7.0f} {s['loss']:>7.1%} "
            f"{st['EXEMPLARY']:>7.1%} {st['ADEQUATE']:>7.1%} {st['SEE ME']:>7.1%}")


HDR = f"{'mean':>6} {'p10':>7} {'p50':>7} {'p90':>7} {'loss':>7} {'EXEMPL':>7} {'ADEQ':>7} {'SEE ME':>7}"


def single_run_means(cfg, prof, players, runs, seed, damage):
    """Mean net of the plain cargo and passenger runs (with the damage layer if on), for pay per minute."""
    out = {}
    for kind in ("cargo", "passenger"):
        if damage:
            s = dmg.summ(dmg.run_layer(cfg, kind, prof, dmg.PROFILES[prof], players, runs, seed))
            out[kind] = s["mean"]
        else:
            bills, _ = dmg.base_runs(cfg, kind, prof, players, runs, seed)
            out[kind] = statistics.mean(b.net for b in bills)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=10000)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--players", type=int, default=2)
    ap.add_argument("--no-damage", action="store_true", help="leave out the ship damage layer")
    ap.add_argument("--m3", default=os.path.join(HERE, "..", "..", "Data", "Milestone3_Economy.csv"))
    ap.add_argument("--m4", default=os.path.join(HERE, "..", "..", "Data", "Milestone4_Passengers.csv"))
    ap.add_argument("--m4f", default=os.path.join(HERE, "..", "..", "Data", "Milestone4F_Damage.csv"))
    ap.add_argument("--csv", default=os.path.join(HERE, "..", "..", "Data", "Milestone5_Mixed.csv"))
    ap.add_argument("--old-layout", action="store_true", help="the 15 m ship's walks (before the 26 m layout)")
    ap.add_argument("--cabin-rack", action="store_true", help="bags to the cabin's luggage rack (17 Dec timing; the "
                    "rack is in the hold since 14a)")
    ap.add_argument("--no-fretter", action="store_true", help="before 14c: the Fragile crate has no owner aboard")
    ap.add_argument("--no-oversize", action="store_true", help="before 14d: no oversize item on the crew contract")
    ap.add_argument("--no-earth-launch", action="store_true", help="the old 12 s launch from the pad (no taxi)")
    ap.add_argument("--oversize-owner", choices=("fret", "bag"), default="fret",
                    help="Kowalski's rules for her oversize item: fret (the plan) or bag (item 6's fallback)")
    ap.add_argument("--solo-full", action="store_true", help="a solo player gets the full contract (3 crates, 4 "
                    "passengers) at the Combo Saver rate, as built until the solo contract (Should) exists")
    a = ap.parse_args()
    pax.set_layout(old=a.old_layout, rack="cabin" if a.cabin_rack else "hold")
    global SOLO_FULL, FRETTER, OVERSIZE, OVERSIZE_OWNER
    SOLO_FULL = a.solo_full
    FRETTER = not a.no_fretter
    OVERSIZE = not a.no_oversize
    cargo.EARTH_LAUNCH = not a.no_earth_launch
    OVERSIZE_OWNER = a.oversize_owner
    cfg = load(a.m3, a.m4, a.m4f, a.csv)
    N, S, P = a.runs, a.seed, a.players
    damage = not a.no_damage
    best = best_possible_net(cfg, P)
    fails = []

    crew_only = set() if SOLO_FULL else {"M1", "M2", "M6", "M8", "M9", "M10", "M14", "M16"}

    def check(code, ok, text):
        if P == 1 and code in crew_only:
            print(f"  [SKIP] {code:<4} crew contract rule (solo plays the 2 + 2 contract)")
            return
        print(f"  [{'PASS' if ok else 'FAIL'}] {code:<4} {text}")
        if not ok:
            fails.append(code)

    hp_txt = f" + hazard pay {cfg.get('Field.HazardPay', 0):.0f} (field leg)" if damage else ""
    print("=" * 118)
    print(f"To the Moon - mixed run sim (milestone 5) | {N} runs | seed {S} | {P} players | damage layer "
          f"{'on' if damage else 'off'}")
    k = contract(P)
    if P == 1 and SOLO_FULL:
        print("Solo on the FULL contract (--solo-full): as built until the solo contract (Should) exists")
    print(f"Contract: {len(crate_types(k))} crates + {PAX_N[k]} passengers x {pay_mult(cfg, P)} | best possible net {best:.0f}{hp_txt} | "
          f"boarding {cfg['Mixed.BoardingSeconds']:.0f} s / {cfg['Mixed.BoardingLateFee']:.0f}, checks "
          f"{cfg['Mixed.PreflightChecksSeconds']:.0f} s / {cfg['Mixed.PreflightChecksLateFee']:.0f}")
    print("=" * 118)

    print(f"\n1. Crew profiles, {P} players\n  {'profile':<58} {HDR}")
    prof = {}
    for name in ("clean", "sloppy", "chaotic"):
        dp = dmg.PROFILES[name] if damage else None
        s = summ(run_many(cfg, cargo.PROFILES[name], pax.PROFILES[name], P, N, S, dp))
        prof[name] = s
        print(fmt(name, s))
        late = ", ".join(f"{k} {v:.0%}" for k, v in s["late"].items())
        fees = ", ".join(f"{k} {v:.0f}" for k, v in s["fees"].items() if v >= 1)
        print(f"    late: {late}\n    mean bill: {fees}, damage {s['dmg']:.0f} (moods in fares {s['mood']:.0f}, of "
              f"them F5 leak/smoke {s['mood_f5']:.0f}) | pay {s['pay']:.0f} (incl. hazard pay) | bonus {s['bonus']:.0f}")

    print(f"\n2. Crew size\n  {'profile / players':<58} {HDR}")
    size = {}
    for name in ("clean", "sloppy", "chaotic"):
        for pl in (1, 2, 4):
            dp = dmg.PROFILES[name] if damage else None
            s = summ(run_many(cfg, cargo.PROFILES[name], pax.PROFILES[name], pl, N // 2, S, dp))
            size[(name, pl)] = s
            print(fmt(f"{name} x{pl}", s))

    mixed_min = run_minutes("mixed")
    if OVERSIZE and contract(P) == "crew":
        # 14d: the 18.3 min guess is the 3-crate contract. The oversize item adds its boarding and turnaround seconds
        # (a clean crew, the same dice with and without it).
        withs = run_many(cfg, cargo.PROFILES["clean"], pax.PROFILES["clean"], P, N // 4, S, None)
        OVERSIZE = False
        withouts = run_many(cfg, cargo.PROFILES["clean"], pax.PROFILES["clean"], P, N // 4, S, None)
        OVERSIZE = True
        extra = (statistics.mean(b.board_s + b.turnaround_s for b in withs)
                 - statistics.mean(b.board_s + b.turnaround_s for b in withouts))
        mixed_min += extra / 60.0
        print(f"\n  14d: the oversize item adds {extra:.0f} s to a clean crew's boarding and turnaround: mixed run "
              f"{run_minutes('mixed'):.1f} -> {mixed_min:.1f} min")
    print(f"\n3. Against the single runs, {P} players (mean net; pay per minute uses guessed run lengths "
          f"{dict({k: round(run_minutes(k), 1) for k in RUN_MINUTES}, mixed=round(mixed_min, 1))}"
          + (f"; the Earth launch adds {cargo.launch_extra_s(cargo.TAXI_AUTO_S) / 60:.2f} min on AUTO" if cargo.EARTH_LAUNCH
             else "") + ")")
    ppm = {}
    for name in ("clean", "sloppy", "chaotic"):
        single = single_run_means(cfg, name, P, N // 2, S, damage)
        m = prof[name]["mean"]
        ppm[name] = dict(cargo=single["cargo"] / run_minutes("cargo"),
                         passenger=single["passenger"] / run_minutes("passenger"),
                         mixed=m / mixed_min, single=single, sum=single["cargo"] + single["passenger"])
        print(f"  {name:<8} cargo {single['cargo']:>6.0f} ({ppm[name]['cargo']:>4.0f}/min) | passenger "
              f"{single['passenger']:>6.0f} ({ppm[name]['passenger']:>4.0f}/min) | mixed {m:>6.0f} "
              f"({ppm[name]['mixed']:>4.0f}/min) | cargo + passenger {ppm[name]['sum']:>6.0f}")

    print(f"\n4. Strategies: a clean {P}-player crew that always takes one shortcut (per minute: the mixed run length "
          f"{RUN_MINUTES['mixed']} min moved by the turnaround seconds saved)\n  {'strategy':<58} {HDR}"
          f" {'beats':>7} {'turn s':>7} {'/min':>6}")
    dp = dmg.PROFILES["clean"] if damage else None
    base_rows = None
    strat = {}
    for name, (cmod, pmod) in STRATEGIES.items():
        if name == "leave the oversize item at the bag drop" and not (OVERSIZE and contract(P) == "crew"):
            continue                                 # no item on this contract: the same run as thorough
        if name in TAXI_STRATS and not cargo.EARTH_LAUNCH:
            continue                                 # the pad launch has no taxi: the same run as thorough
        cp = dict(cargo.PROFILES["clean"], **cmod)
        pp = dict(pax.PROFILES["clean"], **pmod)
        rows = run_many(cfg, cp, pp, P, N // 2, S, dp)
        if base_rows is None:
            base_rows = rows
        beats = sum(b.net > a0.net for a0, b in zip(base_rows, rows)) / len(rows)
        s = summ(rows)
        t0 = strat["thorough (do every job)"][0]["turn"] if strat else s["turn"]
        l0 = strat["thorough (do every job)"][0]["launch"] if strat else s["launch"]
        s["ppm"] = s["mean"] / (mixed_min + (s["turn"] - t0 + s["launch"] - l0) / 60.0)
        strat[name] = (s, beats)
        print(fmt(name, s) + f" {beats:>7.1%} {s['turn']:>7.0f} {s['ppm']:>6.0f}")

    print(f"\n5. The turnaround: split (the plan's natural split) vs together (unload, round up, refuel in turn), "
          f"clean crew\n  {'plan / players':<58} {HDR} {'beats':>7} {'turn s':>7}")
    split = {}
    dp = dmg.PROFILES["clean"] if damage else None
    for pl in (2, 3, 4):
        rows = {pn: run_many(cfg, cargo.PROFILES["clean"], pax.PROFILES["clean"], pl, N // 2, S, dp, pn) for pn in PLANS}
        beats = sum(a0.net > b0.net for a0, b0 in zip(rows["split"], rows["together"])) / len(rows["split"])
        sp, tg = summ(rows["split"]), summ(rows["together"])
        split[pl] = (sp, tg, beats)
        print(fmt(f"split x{pl}", sp) + f" {beats:>7.1%} {sp['turn']:>7.0f}")
        print(fmt(f"together x{pl}", tg) + f" {'':>7} {tg['turn']:>7.0f}")

    fret = {}
    owners = 0
    if FRETTER:
        print(f"\n5b. The passengers with freight, {P} players, per run: 14c Mr. Vandersnoot (the Fragile crate)"
              + (f" and 14d Bev Kowalski (the oversize item, rules: {OVERSIZE_OWNER})" if OVERSIZE and P > 1 else "")
              + f". 'cost' = mean net without them minus with them (same dice)\n  {'profile / owner':<20} {'opened':>7} "
              f"{'served':>7} {'trips':>6} {'worry':>6} {'burst':>6} {'bad rcpt':>8} {'band (H/F/Un/Up/Fu)':>22} "
              f"{'cost':>6}")
        for name in ("clean", "sloppy", "chaotic"):
            dp = dmg.PROFILES[name] if damage else None
            on = run_many(cfg, cargo.PROFILES[name], pax.PROFILES[name], P, N // 2, S, dp)
            FRETTER = False
            off = run_many(cfg, cargo.PROFILES[name], pax.PROFILES[name], P, N // 2, S, dp)
            FRETTER = True
            n = len(on)
            cost = statistics.mean(b.net for b in off) - statistics.mean(b.net for b in on)
            fret[name] = dict(cost=cost, mean_on=statistics.mean(b.net for b in on),
                              mean_off=statistics.mean(b.net for b in off))
            for attr, label in (("fret", "Vandersnoot"), ("fret2", "Kowalski")):
                rows_ = [getattr(b, attr) for b in on if getattr(b, attr) is not None]
                if not rows_:
                    continue
                m = len(rows_)
                owners = max(owners, 1 if attr == "fret" else 2)
                f = lambda key: sum(x[key] for x in rows_) / m  # noqa: E731
                bad = sum(x["receipt"] == "bad" for x in rows_) / m
                bands = "/".join(f"{sum(x['band'] == bn for x in rows_) / m:.0%}"
                                 for bn in ("Happy", "Fine", "Uneasy", "Upset", "Furious"))
                last = attr == "fret2" or not any(b.fret2 for b in on)
                print(f"  {name + ' / ' + label:<20} {f('opened'):>7.2f} {f('served'):>7.2f} {f('trips'):>6.2f} "
                      f"{f('worry'):>6.1f} {f('in_hold_burst'):>6.1%} {bad:>8.1%} {bands:>22} "
                      f"{(f'{cost:>6.0f}' if last else ''):>6}")
        print("  (opened / served / trips: CheckCrate wants a run; worry: mood a run; burst: runs the owner is by the crate "
              "when a blowout would burst; bad rcpt: the crate Damaged, Undelivered, Lost or Forfeited; cost: both owners)")

    if OVERSIZE and P > 1:
        print(f"\n5c. Oversize luggage (14d), {P} players: the item rolled at MissionStart (pay line "
              f"{cfg['OversizeBagFee']:.0f} x {pay_mult(cfg, P)}, forfeit {cfg['ForfeitFee.Oversize']:.0f}, declared value "
              f"{cfg['DeclaredValue.Oversize']:.0f}), and Kowalski's rules: fret (the plan) vs bag (item 6's fallback)"
              f"\n  {'profile':<10} {'item':<6} {'share':>6} {'damaged':>8} {'lost':>6} {'forfeit':>8} {'mean net':>9}")
        for name in ("clean", "sloppy"):
            dp = dmg.PROFILES[name] if damage else None
            rows_ = run_many(cfg, cargo.PROFILES[name], pax.PROFILES[name], P, N // 2, S, dp)
            for it in OVERSIZE_ITEMS:
                sel = [b for b in rows_ if b.fret2 and b.fret2.get("item") == it]
                if not sel:
                    continue
                st_ = [b.fret2 for b in sel]
                print(f"  {name:<10} {it:<6} {len(sel) / len(rows_):>6.0%} "
                      f"{sum(x.get('dmg', False) for x in st_) / len(sel):>8.0%} "
                      f"{sum(x.get('lost', False) for x in st_) / len(sel):>6.0%} "
                      f"{sum(x.get('forf', False) for x in st_) / len(sel):>8.0%} "
                      f"{statistics.mean(b.net for b in sel):>9.0f}")
        keep = OVERSIZE_OWNER
        for mode in ("fret", "bag"):
            OVERSIZE_OWNER = mode
            for name in ("clean", "sloppy"):
                dp = dmg.PROFILES[name] if damage else None
                sm = summ(run_many(cfg, cargo.PROFILES[name], pax.PROFILES[name], P, N // 2, S, dp))
                print(f"  Kowalski {mode:<4} {name:<8} mean {sm['mean']:>6.0f} | loss {sm['loss']:>5.1%} | EXEMPLARY "
                      f"{sm['stamps']['EXEMPLARY']:>5.1%}")
        OVERSIZE_OWNER = keep

    print("\n6. Mixed-run rules")
    c, sl, ch = prof["clean"], prof["sloppy"], prof["chaotic"]
    check("M1", best >= 1.5 * 2500, f"a perfect mixed run pays at least 1.5x a perfect single run ({best:.0f} vs 2500)")
    check("M2", ppm["clean"]["mixed"] > max(ppm["clean"]["cargo"], ppm["clean"]["passenger"]),
          f"clean crews earn the most per minute on mixed runs ({ppm['clean']['mixed']:.0f} vs cargo "
          f"{ppm['clean']['cargo']:.0f}, passenger {ppm['clean']['passenger']:.0f})")
    check("M3", c["stamps"]["EXEMPLARY"] >= 0.55 and c["stamps"]["SEE ME"] < 0.03,
          f"clean: >= 55% EXEMPLARY, < 3% SEE ME ({c['stamps']['EXEMPLARY']:.0%} / {c['stamps']['SEE ME']:.1%})")
    check("M4", sl["mean"] > 0 and sl["loss"] < 0.33,
          f"sloppy: profit on average, loss in under a third of runs ({sl['mean']:.0f}, {sl['loss']:.0%})")
    check("M5", ch["mean"] < sl["mean"] and ch["loss"] > 0.4,
          f"chaotic: worse than sloppy and often a loss ({ch['mean']:.0f}, {ch['loss']:.0%})")
    check("M6", ch["mean"] < ppm["chaotic"]["single"]["cargo"],
          f"a chaotic crew loses more on a mixed run than on a cargo run ({ch['mean']:.0f} vs "
          f"{ppm['chaotic']['single']['cargo']:.0f})")
    if P >= 2:
        check("M7", c["late"]["boarding"] < 0.15 and c["late"]["preflight"] < 0.15,
              f"tight but fair: a clean crew is late on the shared clocks under 15% of the time (boarding "
              f"{c['late']['boarding']:.0%}, checks {c['late']['preflight']:.0%}; chaotic boarding "
              f"{ch['late']['boarding']:.0%})")
    t_mean = strat["thorough (do every job)"][0]["mean"]
    not_short = ("thorough (do every job)", TAXI_STRATS[0])
    worst_beats = max((v[1], k) for k, v in strat.items() if k not in not_short)
    best_other = max((v[0]["mean"], k) for k, v in strat.items() if k not in not_short)
    check("M8", best_other[0] < t_mean, f"no shortcut beats doing every job on average (best: '{best_other[1]}' "
          f"{best_other[0]:.0f} vs {t_mean:.0f})")
    check("M9", worst_beats[0] < 0.25, f"no shortcut beats thorough in a quarter of runs (most: '{worst_beats[1]}' "
          f"{worst_beats[0]:.0%})")
    lighten = strat["leave the Heavy AND the last passenger (lighten the load)"][0]["mean"]
    check("M10", lighten < t_mean - 1000, f"lightening the load to beat the clocks never pays ({lighten:.0f} vs "
          f"{t_mean:.0f})")
    tp = strat["thorough (do every job)"][0]["ppm"]
    ts = [(strat[k][0]["ppm"], strat[k][0]["mean"], k) for k in TURNAROUND_SHORTCUTS]
    bp = max(ts)
    check("M14", all(m < t_mean and q < tp for q, m, _ in ts),
          f"no Turnaround shortcut pays, per run or per minute (best per minute: '{bp[2]}' {bp[0]:.0f}/min, "
          f"{bp[1]:.0f} a run, vs thorough {tp:.0f}/min, {t_mean:.0f})")
    if all(k in strat for k in TAXI_STRATS):
        race, auto = strat[TAXI_STRATS[1]][0], strat[TAXI_STRATS[0]][0]
        check("M16", race["mean"] < t_mean and race["ppm"] < tp,
              f"racing the taxi never pays, per run or per minute ({race['mean']:.0f} a run, {race['ppm']:.0f}/min, "
              f"{race['launch'] - strat['thorough (do every job)'][0]['launch']:+.0f} s, vs thorough {t_mean:.0f}, "
              f"{tp:.0f}/min)")
        print(f"  [INFO] M16  AUTO taxi vs the crew's own (80% a pilot): {auto['mean']:.0f} vs {t_mean:.0f} a run, "
              f"{auto['ppm']:.1f} vs {tp:.1f} a minute ({auto['launch'] - strat['thorough (do every job)'][0]['launch']:+.0f}"
              f" s). See Docs/Economy.md, 'Earth launch'.")
    if fret:
        fare = cfg["Fare"] * pay_mult(cfg, P)
        worst = max((v["cost"], k) for k, v in fret.items())
        check("M15", worst[0] < fare,
              f"the freight owner{'s are' if owners > 1 else ' is'} a mood swing, not a money trap: on average "
              f"{'both together never cost' if owners > 1 else 'he never costs'} a crew more than one fare "
              f"({fare:.0f}; most: {worst[1]} {worst[0]:+.0f}; clean {fret['clean']['cost']:+.0f}, "
              f"sloppy {fret['sloppy']['cost']:+.0f})")
    two, four = size[("clean", 2)], size[("clean", 4)]
    check("M11", abs(four["mean"] - two["mean"]) <= 0.05 * two["mean"],
          f"pay does not scale with crew size: 4 players earn within 5% of 2 ({four['mean']:.0f} vs {two['mean']:.0f})")
    solo = size[("clean", 1)]
    check("M12", 0 < solo["mean"] < two["mean"] / 1.5,
          f"solo is possible, never optimal: a clean solo crew profits but earns well under a pair "
          f"({solo['mean']:.0f} vs {two['mean']:.0f})")
    for pl in (3, 4):
        sp, tg, beats = split[pl]
        if pl == 3 and OVERSIZE:
            # 14d (19 Dec 2026): with a two-person oversize item (Clock, Canoe) the 3-player split's two unloaders are
            # both on it, so all hands on the unload first is the quicker turnaround. That is the item doing its job
            # (it changes the plan); the rule left is the money one: neither plan costs more than 2%.
            check("M13", abs(sp["mean"] - tg["mean"]) <= 0.02 * tg["mean"],
                  f"3 players with the oversize item: neither turnaround plan costs more than 2% (split "
                  f"{sp['mean']:.0f} vs together {tg['mean']:.0f}; turnaround {sp['turn']:.0f} s vs {tg['turn']:.0f} s)")
            continue
        check("M13", sp["turn"] < tg["turn"] and sp["mean"] >= tg["mean"] - 0.02 * tg["mean"],
              f"{pl} players: splitting gives the shortest turnaround at no cost ({sp['turn']:.0f} s vs "
              f"{tg['turn']:.0f} s; net {sp['mean']:.0f} vs {tg['mean']:.0f})")
    sp, tg, beats = split[2]
    print(f"  [INFO] M13  2 players: split {sp['mean']:.0f} vs together {tg['mean']:.0f} (split wins {beats:.0%} of runs; "
          f"turnaround {sp['turn']:.0f} s vs {tg['turn']:.0f} s). Money cannot tell them apart: see Docs/Economy.md.")
    print("\nALL RULES PASS" if not fails else f"\nFAILED: {', '.join(fails)}")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
