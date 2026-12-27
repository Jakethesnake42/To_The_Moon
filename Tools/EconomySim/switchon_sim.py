#!/usr/bin/env python3
"""
To the Moon - Switch-On check (Docs/SwitchOn_Plan.md S1 and S3, Docs/Economy.md "Switch-on: fields on real runs and
the run picker").

S1 turns asteroid fields on in real runs, with none on a company's maiden run and a light field (4 crossers, 3 solo,
no large rock) until 2 field runs are banked. S3 adds the dispatch console: the host picks FREIGHT, PASSENGERS or
COMBO. This sim answers the plan's section 7 questions with the existing run sims and their damage layer:
  1. the cards: what each run promises (contract pay, fuel, hazard pay) against what crews bank;
  2. no dominant run type: net a minute for each crew size (1-4) and skill, on the full and the light field;
  3. the light field: hits, Heavy hits, the bill, against no field and the full field, and its hazard pay;
  5. solo losses with a field on every run, against a mix (two runs in three) and the light field;
(question 4, the unlock pacing, is reward_sim.py's career, default --career switchon). Rules S1-S5 below; exit code 1
if one fails.

Field modes (set_field): "none" (no rocks, no hazard pay, cargo Cruise 45 s, the template default without a field),
"light" (crew 3 small + 1 medium, solo 2 small + 1 medium: the solo split is a GUESS, the plan only says 3), "full"
(Data/Milestone4F_Damage.csv: 8 crossers, 6 solo, one large). Cargo Cruise is 90 s on any leg with a field.

Run lengths for "a minute" are mixed_sim.run_minutes (GUESSES with a field leg, the Earth launch on AUTO); a cargo leg
with no field is 45 s shorter. Solo timers are x1.25, which stretches every run type alike, so the winner in a row does
not change. No vitals layer in sections 1-3 (it bills all run types alike); section 5 shows solo losses with and
without it.

Run from the repo root:  python Tools/EconomySim/switchon_sim.py [--runs 1500] [--quick]
"""
import argparse
import os
import statistics
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_sim as cargo  # noqa: E402
import passenger_sim as pax  # noqa: E402
import damage_sim as dmg  # noqa: E402
import mixed_sim as mix  # noqa: E402

DATA = os.path.join(HERE, "..", "..", "Data")
KINDS = ("cargo", "passenger", "mixed")
CARD = {"cargo": "FREIGHT", "passenger": "PASSENGERS", "mixed": "COMBO"}
PROFS = ("clean", "sloppy", "chaotic")
FULL_SIZES = {"crew": ["S"] * 4 + ["M"] * 3 + ["L"], "solo": ["S"] * 3 + ["M"] * 2 + ["L"]}
LIGHT_SIZES = {"crew": ["S"] * 3 + ["M"], "solo": ["S"] * 2 + ["M"]}
NO_FIELD_CARGO_CRUISE_S = 45
# The proposed light-field hazard pay (Economy.md "Switch-on"; the row Field.HazardPayLight goes in on the S1 branch).
# It must be above 0: FieldRunsCompleted counts runs with hazard pay, so a light field that paid none would never end.
LIGHT_HAZARD_PAY = 40
QUIET_SHARE = 1 / 3            # section 5's mix: a field on two runs in three


def load():
    cfg = mix.load(os.path.join(DATA, "Milestone3_Economy.csv"), os.path.join(DATA, "Milestone4_Passengers.csv"),
                   os.path.join(DATA, "Milestone4F_Damage.csv"), os.path.join(DATA, "Milestone5_Mixed.csv"))
    for f in ("Milestone5_Rewards.csv", "Milestone5_Vitals.csv"):
        cfg.update(cargo.load_config(os.path.join(DATA, f)))
    dmg.CRUISE_S["passenger"] = int(max(cfg["CruiseSeconds.Passenger"], cfg["Field.CruiseSecondsWithField"]))
    cfg["_HazardPayFull"] = cfg.get("Field.HazardPay", 0.0)
    cfg.setdefault("Field.HazardPayLight", LIGHT_HAZARD_PAY)
    return cfg


def set_field(cfg, mode):
    """Point the damage layer at one field mode; returns the field chance for damage_sim.run_layer."""
    if mode == "light":
        sizes = LIGHT_SIZES
        hp = cfg["Field.HazardPayLight"]
    else:
        sizes = dict(crew=FULL_SIZES["crew"][:int(cfg["Field.CrosserCount"])],
                     solo=FULL_SIZES["solo"][:int(cfg["Field.CrosserCountSolo"])])
        hp = cfg["_HazardPayFull"] if mode == "full" else 0.0
    dmg.CROSSER_SIZES["crew"], dmg.CROSSER_SIZES["solo"] = list(sizes["crew"]), list(sizes["solo"])
    dmg.CRUISE_S["cargo"] = NO_FIELD_CARGO_CRUISE_S if mode == "none" else int(cfg["Field.CruiseSecondsWithField"])
    mix.FIELD_ON = mode != "none"
    cfg["Field.HazardPay"] = hp
    return 0.0 if mode == "none" else 1.0


def reset_field(cfg):
    set_field(cfg, "full")


# --solo-combo (27 Dec 2026): "built" = what the game does today (MixedRuns_Plan "Not built: the solo contract"): a
# solo COMBO gets the crew contract (3 crates + oversize, 4 passengers) at the crew's Combo Saver rate, with the x1.25
# timers. "planned" = the solo contract (2 crates + 2 passengers at Mixed.SoloContractPayMultiplier).
SOLO_COMBO = "built"
SOLO_MIXED_EXTRA_MIN = 0.0     # set in main: the full contract's extra boarding + turnaround time for one player
PAX_PAY_MULT = 1.0             # --pax-mult: a ContractPayMultiplier on the passenger template (fares x this)


def runs(cfg, kind, prof, players, n, seed, mode, dmg_p=None):
    """Rows with .net and .dmg (None-safe) for one run kind, profile, crew size and field mode."""
    fc = set_field(cfg, mode)
    fare0 = cfg["Fare"]
    if kind == "passenger" and PAX_PAY_MULT != 1.0:
        cfg["Fare"] = fare0 * PAX_PAY_MULT
        dmg.BASE_CACHE.clear()
    dp = dmg_p or dmg.PROFILES[prof]
    if kind == "mixed":
        rows = mix.run_many(cfg, cargo.PROFILES[prof], pax.PROFILES[prof], players, n, seed, dp)
    else:
        rows = dmg.run_layer(cfg, kind, prof, dp, players, n, seed, fc)
    if cfg["Fare"] != fare0:
        cfg["Fare"] = fare0
        dmg.BASE_CACHE.clear()
    reset_field(cfg)
    return rows


def minutes(kind, mode, players=2):
    m = mix.run_minutes(kind)
    if kind == "mixed" and players == 1:
        m += SOLO_MIXED_EXTRA_MIN
    if kind == "cargo" and mode == "none":
        m -= (90 - NO_FIELD_CARGO_CRUISE_S) / 60.0
    return m


def card_numbers(cfg, kind, players, mode):
    """(contract pay, the full fill's fuel, hazard pay): what the card can know before the run."""
    fuel = cargo.full_fill_litres(cfg) * cfg["DepotFuelPricePerLitre"]
    if kind == "cargo":
        pay = sum(cargo.pay_of(cfg, t) for t in cargo.CRATES)
    elif kind == "passenger":
        pay = int(cfg["PassengerCount"]) * pax.fare(cfg) * cfg["FareMultiplier.Fine"]
    else:
        k = mix.contract(players)
        pay = (sum(cargo.pay_of(cfg, t) for t in mix.crate_types(k)) + mix.PAX_N[k] * cfg["Fare"]) * mix.pay_mult(cfg, players)
    hp = {"none": 0.0, "light": cfg["Field.HazardPayLight"], "full": cfg["_HazardPayFull"]}[mode]
    return pay, fuel, hp


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=1500, help="runs per row (run kind x profile x crew size x field)")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--quick", action="store_true", help="250 runs a row (a few minutes; noisier)")
    ap.add_argument("--light-hazard", type=float, default=None, help="try another light-field hazard pay")
    ap.add_argument("--solo-combo", choices=("built", "planned"), default="built",
                    help="solo COMBO's contract: built = the crew contract (as the game is), planned = 2 crates + 2 pax")
    ap.add_argument("--pax-mult", type=float, default=1.0, help="try a pay multiplier on passenger runs (fares)")
    a = ap.parse_args()
    global PAX_PAY_MULT, SOLO_COMBO, SOLO_MIXED_EXTRA_MIN
    SOLO_COMBO = a.solo_combo
    PAX_PAY_MULT = a.pax_mult
    if a.quick:
        a.runs = 250
    cfg = load()
    # the solo run length: a full contract's extra boarding and turnaround time over the solo contract's, for one player
    tsum = {}
    for full in (False, True):
        mix.SOLO_FULL = full
        bs = mix.run_many(cfg, cargo.PROFILES["sloppy"], pax.PROFILES["sloppy"], 1, 200, a.seed, None)
        tsum[full] = statistics.mean(b.turnaround_s + b.board_s for b in bs)
    mix.SOLO_FULL = SOLO_COMBO == "built"
    SOLO_MIXED_EXTRA_MIN = (tsum[True] - tsum[False]) / 60.0 if mix.SOLO_FULL else 0.0
    print(f"Solo COMBO contract: {SOLO_COMBO} ({'crew contract, crew rate' if mix.SOLO_FULL else 'solo contract'}); "
          f"the full contract adds {(tsum[True] - tsum[False]) / 60.0:.1f} min of boarding and turnaround for one player"
          f"{' (counted)' if mix.SOLO_FULL else ' (not counted)'}")
    if a.light_hazard is not None:
        cfg["Field.HazardPayLight"] = a.light_hazard
    N, S = a.runs, a.seed
    ck = cargo.Checker()
    t0 = time.time()
    total_rows = 3 * 3 * 4 * 2 + 3 * 3 * 3 * 1 + 2 * 3 * 3   # sections 2, 3 (none), 3 (AUTO)
    done = [0]

    def progress(text):
        done[0] += 1
        print(f"[switchon_sim {time.time() - t0:5.0f} s, {done[0]}/{total_rows}] {text}", file=sys.stderr, flush=True)

    cache = {}

    def get(kind, prof, players, mode, auto=False):
        key = (kind, prof, players, mode, auto)
        if key not in cache:
            dp = dict(dmg.PROFILES[prof], fly_field=0.0) if auto else None
            progress(f"{kind} {prof} {players}P {mode}{' AUTO' if auto else ''}")
            cache[key] = runs(cfg, kind, prof, players, N, S, mode, dp)
        return cache[key]

    print("=" * 118)
    print(f"To the Moon - Switch-On check (S1 fields, S3 run picker) | {N} runs a row | seed {S} | light field: crew "
          f"{'+'.join(LIGHT_SIZES['crew'])}, solo {'+'.join(LIGHT_SIZES['solo'])}, hazard pay "
          f"{cfg['Field.HazardPayLight']:.0f} | full field hazard pay {cfg['_HazardPayFull']:.0f}")
    print("Run minutes (GUESSES, mixed_sim): " + ", ".join(f"{k} {minutes(k, 'full'):.1f}" for k in KINDS)
          + f"; cargo with no field {minutes('cargo', 'none'):.1f}")
    print("=" * 118)

    # --- 2 first (it fills the cache that 1 and 5 read) -------------------------------------------------------------
    per_min, mean_net, loss = {}, {}, {}
    for mode in ("full", "light"):
        for players in (1, 2, 3, 4):
            for prof in PROFS:
                for kind in KINDS:
                    rows = get(kind, prof, players, mode)
                    nets = [r.net for r in rows]
                    mean_net[(kind, prof, players, mode)] = statistics.mean(nets)
                    per_min[(kind, prof, players, mode)] = statistics.mean(nets) / minutes(kind, mode, players)
                    loss[(kind, prof, players, mode)] = sum(x < 0 for x in nets) / len(nets)

    print("\n1. The cards: what each run promises, against what crews bank (full field; mean net, and as a share of the")
    print("   contract pay + hazard pay)")
    print(f"  {'card':<11} {'crew':>4} {'contract pay':>13} {'fuel (full fill)':>17} {'hazard':>7} {'best net':>9}   "
          + "  ".join(f"{p:>16}" for p in PROFS))
    share_clean = {}
    for kind in KINDS:
        for players in (1, 2, 4):
            pay, fuel, hp = card_numbers(cfg, kind, players, "full")
            cells = []
            for prof in PROFS:
                m = mean_net[(kind, prof, players, "full")]
                cells.append(f"{m:>7.0f} ({m / (pay + hp) * 100:4.0f}%)")
                if prof == "clean":
                    share_clean[(kind, players)] = m / (pay + hp)
            print(f"  {CARD[kind]:<11} {players:>3}P {pay:>13.0f} {fuel:>17.0f} {hp:>7.0f} {pay + hp - fuel:>9.0f}   "
                  + "  ".join(f"{c:>16}" for c in cells))

    print("\n2. Net a minute by crew size and skill (the best key in each row is marked *)")
    winners = {}
    for mode in ("full", "light"):
        print(f"  {mode} field")
        print(f"  {'crew':<14} " + "  ".join(f"{CARD[k]:>16}" for k in KINDS) + "   best")
        for players in (1, 2, 3, 4):
            for prof in PROFS:
                vals = {k: per_min[(k, prof, players, mode)] for k in KINDS}
                best = max(vals, key=vals.get)
                winners[(players, prof, mode)] = best
                print(f"  {players}P {prof:<10} " + "  ".join(
                    f"{vals[k]:>12.0f}/min{'*' if k == best else ' '}" for k in KINDS) + f"   {CARD[best]}")
    print("  per run (mean net, full field), for the same rows:")
    for players in (1, 2, 3, 4):
        for prof in PROFS:
            vals = {k: mean_net[(k, prof, players, 'full')] for k in KINDS}
            best = max(vals, key=vals.get)
            print(f"  {players}P {prof:<10} " + "  ".join(f"{vals[k]:>12.0f}    {'*' if k == best else ' '}"
                                                          for k in KINDS) + f"   {CARD[best]}")

    print("\n3. The light field against no field and the full field (2 players and solo; mean a run)")
    print(f"  {'run / crew':<22} {'field':<6} {'hits':>5} {'Heavy':>6} {'damage bill':>12} {'repair':>7} "
          f"{'moods':>6} {'late':>5} {'net':>7} {'loss':>6} {'field cost':>11} {'hazard':>7}")
    field_cost = {}
    for kind in KINDS:
        for players in (1, 2):
            for prof in PROFS:
                base = get(kind, prof, players, "none")
                base_dmg = statistics.mean(r.dmg.total for r in base)
                for mode in ("none", "light", "full"):
                    rows = get(kind, prof, players, mode)
                    d = [r.dmg for r in rows]
                    bill = statistics.mean(x.total for x in d)
                    cost = bill - base_dmg
                    field_cost[(kind, prof, players, mode)] = cost
                    hp = card_numbers(cfg, kind, players, mode)[2]
                    print(f"  {kind + ' ' + str(players) + 'P ' + prof:<22} {mode:<6} "
                          f"{statistics.mean(x.field_hits for x in d):>5.2f} {statistics.mean(x.heavy for x in d):>6.2f} "
                          f"{bill:>12.0f} {statistics.mean(x.repair for x in d):>7.0f} "
                          f"{statistics.mean(x.mood_cost for x in d):>6.0f} "
                          f"{statistics.mean(x.late_arrival for x in d):>5.0f} "
                          f"{statistics.mean(r.net for r in rows):>7.0f} "
                          f"{sum(r.net < 0 for r in rows) / len(rows) * 100:>5.0f}% {cost:>11.0f} {hp:>7.0f}")
    print("  AUTO through the field (clean crew, nobody flies it): the field's cost against the hazard pay")
    auto_cost = {}
    for kind in KINDS:
        for players in (1, 2):
            base = get(kind, "clean", players, "none")
            base_dmg = statistics.mean(r.dmg.total for r in base)
            row = []
            for mode in ("light", "full"):
                rows = get(kind, "clean", players, mode, auto=True)
                auto_cost[(kind, players, mode)] = statistics.mean(r.dmg.total for r in rows) - base_dmg
                row.append(f"{mode} {auto_cost[(kind, players, mode)]:>4.0f} "
                           f"(Heavy {statistics.mean(r.dmg.heavy for r in rows):.2f})")
            print(f"  {kind + ' ' + str(players) + 'P':<14} " + " | ".join(row))

    print(f"\n5. Solo: the share of runs that lose money (no vitals / with the V4 vitals layer), every run on the full "
          f"field, against a mix with a field on {1 - QUIET_SHARE:.0%} of runs, the light field and none")
    import reward_sim as rew   # noqa: E402  (the vitals layer)
    solo = {}
    print(f"  {'run':<10} {'crew':<8} " + "  ".join(f"{m:>16}" for m in ("full", "mix 2 in 3", "light", "none")))
    for kind in KINDS:
        for prof in PROFS:
            cells = []
            for mode in ("full", "none", "light", "mix"):
                if mode == "mix":
                    f, q = solo[(kind, prof, "full")], solo[(kind, prof, "none")]
                    v = tuple((1 - QUIET_SHARE) * x + QUIET_SHARE * y for x, y in zip(f, q))
                else:
                    rows = get(kind, prof, 1, mode)
                    pool = {(prof, kind): [(r.net, "ADEQUATE") for r in rows]}
                    vit = rew.add_vitals(cfg, pool, 1, S)[(prof, kind)]
                    v = (sum(r.net < 0 for r in rows) / len(rows), sum(n < 0 for n, _ in vit) / len(vit))
                solo[(kind, prof, mode)] = v
            cells = [f"{solo[(kind, prof, m)][0] * 100:6.0f}% / {solo[(kind, prof, m)][1] * 100:3.0f}%"
                     for m in ("full", "mix", "light", "none")]
            print(f"  {CARD[kind]:<10} {prof:<8} " + "  ".join(f"{c:>16}" for c in cells))
    reset_field(cfg)

    print("\nRules")
    solo_full_win = all(winners[(1, p, "full")] == "cargo" for p in ("clean", "sloppy"))
    four_combo = all(winners[(4, p, "full")] == "mixed" for p in ("clean", "sloppy"))
    any_types = {winners[k] for k in winners}
    ck.check("S1 no run type is the best a minute for every crew size and skill (full field)",
             len({winners[k] for k in winners if k[2] == "full"}) >= 2,
             "best keys: " + ", ".join(sorted(CARD[k] for k in any_types)))
    ck.check("S2 solo leans FREIGHT, a crew of 4 leans COMBO (clean and sloppy, full field)",
             solo_full_win and four_combo,
             f"solo {CARD[winners[(1, 'clean', 'full')]]}/{CARD[winners[(1, 'sloppy', 'full')]]}, 4P "
             f"{CARD[winners[(4, 'clean', 'full')]]}/{CARD[winners[(4, 'sloppy', 'full')]]}")
    hpL, hpF = cfg["Field.HazardPayLight"], cfg["_HazardPayFull"]

    def costs(mode):
        flown = statistics.mean(field_cost[(k, "clean", p, mode)] for k in KINDS for p in (1, 2))
        auto = statistics.mean(auto_cost[(k, p, mode)] for k in KINDS for p in (1, 2))
        return flown, auto
    fl, au = costs("light")
    ff, af = costs("full")
    ck.check("S3 hazard pay sits between what the field costs a clean crew that flies it and a crew on AUTO (so flying "
             "it pays, AUTO through it doesn't), and is above 0 (FieldRunsCompleted counts hazard pay)",
             0 < hpL and fl <= hpL <= au and ff <= hpF <= af,
             f"light: flown {fl:.0f} <= {hpL:.0f} <= AUTO {au:.0f}; full (as built): flown {ff:.0f} <= {hpF:.0f} <= "
             f"AUTO {af:.0f} (mean of cargo, passenger, mixed; solo and pair)")
    light_heavy_solo = statistics.mean(
        r.dmg.heavy for k in KINDS for r in get(k, "clean", 1, "light"))
    ck.check("S4 the light field has no near-certain Heavy hit: a clean solo meets under 0.5 Heavy hits a run",
             light_heavy_solo < 0.5, f"{light_heavy_solo:.2f} Heavy a run")
    worst = max(solo[(k, p, "full")][1] for k in KINDS for p in ("clean", "sloppy"))
    ck.check("S5 a solo that can shop (clean, sloppy) loses money on at most 45% of full-field runs, vitals included "
             "(item 28 said up to 40% without them)", worst <= 0.45, f"worst {worst * 100:.0f}%")
    ok = ck.report()
    print(f"[switchon_sim done in {time.time() - t0:.0f} s]", file=sys.stderr, flush=True)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
