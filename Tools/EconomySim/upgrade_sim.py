#!/usr/bin/env python3
"""
To the Moon - stage R3 ship upgrades check (Docs/RewardLoop_Plan.md "R3 build spec", Docs/Economy.md "R3: the first
three ship upgrades").

Plays the cargo, passenger and mixed sims twice with the same seeds, once as built and once with one upgrade switched
on, and prints what it changes a run: money, seconds, late fees, pop-outs, fare bands; then the payback in runs against
the catalogue price. Each upgrade is played as the R3 spec has it and, where economy-designer proposes a change, as
proposed (the rules hold the proposals):
  U1 no upgrade pays for itself in money in under 10 runs (W5) for a crew that can buy it (clean and sloppy, 1-4
     players; a chaotic crew sits on the debt floor and never shops, reward_sim; its payback is printed);
  U2 every upgrade does something a crew can see in the outcome, not just a shorter hold bar: a visible save (a held
     surge, a passenger a band happier, a crate that stayed put) in at least 15% of a sloppy pair's runs;
  U3 every upgrade is worth something to the crew it is for: a sloppy pair earns it back within 25 runs (30 for the
     seats, which work on passenger and mixed runs only).
Exit code 1 if a rule fails.

The switches (all off = as built), in run_sim and passenger_sim:
  Quick-Ratchet (spec): STRAP_S_PER_CRATE / UNSTRAP_S_PER_CRATE lose half the 1.5 s strap and 1 s unstrap holds.
  Quick-Ratchet (proposed, self-latching): SELF_LATCH, a crate set on a spot latches itself: no strapping at all (the
  walk round the D-rings and the hold both go), nothing left loose by a skipped strap; unstrap 0.5 s.
  Long Hose (spec, kept): LONG_HOSE, the clamp holds every other unbraced surge. The 18 m length is not priced: no sim
  models running out of hose.
  Padded Seats: PADDED_SEATS, seated mood losses x0.8 (spec) or x0.6 (proposed). The damage layer's leak and smoke
  moods are not scaled (the seats' value is a little low here).
No damage layer: the upgrades act in the base runs.
"""
import argparse
import os
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_sim as cargo  # noqa: E402
import passenger_sim as pax  # noqa: E402
import mixed_sim as mix  # noqa: E402
import reward_sim as rew  # noqa: E402

DATA = os.path.join(HERE, "..", "..", "Data")
STRAP_HOLD_S, UNSTRAP_HOLD_S = 1.5, 1.0          # ATieDownPoint as built
KINDS = ("cargo", "passenger", "mixed")
BASE = dict(strap=cargo.STRAP_S_PER_CRATE, unstrap=cargo.UNSTRAP_S_PER_CRATE, fret=mix.FRET_FIX_S)


def reset():
    cargo.STRAP_S_PER_CRATE, cargo.UNSTRAP_S_PER_CRATE, mix.FRET_FIX_S = BASE["strap"], BASE["unstrap"], BASE["fret"]
    cargo.LONG_HOSE, cargo.LONG_HOSE_MAX_HOLDS, cargo.SELF_LATCH = False, None, False
    pax.PADDED_SEATS = False


def strap_cut(strap_cut_s, unstrap_cut_s):
    cargo.STRAP_S_PER_CRATE = BASE["strap"] - strap_cut_s
    cargo.UNSTRAP_S_PER_CRATE = BASE["unstrap"] - unstrap_cut_s
    mix.FRET_FIX_S = BASE["fret"] - strap_cut_s


def ratchet_spec():
    strap_cut(STRAP_HOLD_S * 0.5, UNSTRAP_HOLD_S * 0.5)


def ratchet_latch():
    strap_cut(BASE["strap"], UNSTRAP_HOLD_S * 0.5)
    cargo.SELF_LATCH = True


def hose_spec():
    cargo.LONG_HOSE = True


def seats_spec():
    pax.PADDED_SEATS, pax.PADDED_SEAT_MULT = True, 0.8


def seats_proposed():
    pax.PADDED_SEATS, pax.PADDED_SEAT_MULT = True, 0.6


# name: (catalogue id, price, switch, run kinds it acts on, sets: "spec" = the R3 build spec, "proposed" = the
# economy-designer's R3 set; reward_sim plays one set in its careers)
VARIANTS = {
    "Quick-Ratchet, spec (holds halved)": ("UPG_QuickRatchet", 1200, ratchet_spec, ("cargo", "mixed"), {"spec"}),
    "Quick-Ratchet, proposed (self-latching)": ("UPG_QuickRatchet", 1200, ratchet_latch, ("cargo", "mixed"),
                                                {"proposed"}),
    "Long Hose, spec (every other surge), kept": ("UPG_LongHose", 1500, hose_spec, KINDS, {"spec", "proposed"}),
    "Padded Seats, spec (losses x0.8)": ("UPG_PaddedSeats", 2000, seats_spec, ("passenger", "mixed"), {"spec"}),
    "Padded Seats, proposed (losses x0.6)": ("UPG_PaddedSeats", 2000, seats_proposed, ("passenger", "mixed"),
                                             {"proposed"}),
}


def gains(cfg, which, players, n, seed):
    """{(catalogue id, profile, run kind): mean net a run the upgrade adds} for one set (reward_sim's careers)."""
    out = {}
    for iid, price, sw, kinds, sets in VARIANTS.values():
        if which not in sets:
            continue
        for prof in ("clean", "sloppy", "chaotic"):
            for kind in kinds:
                off, on = paired(cfg, sw, kind, prof, players, n, seed)
                out[(iid, prof, kind)] = statistics.mean(b[0] - x[0] for x, b in zip(off, on))
    return out


def runs_of(cfg, kind, prof, players, n, seed):
    out = []
    if kind == "cargo":
        bills, outs = cargo.run_many(cfg, cargo.PROFILES[prof], players, n, seed, False)
        tm = cargo.timer_mult(cfg, players)
        for b, o in zip(bills, outs):
            board_t = o.board_work / cargo.n_eff(players) + o.board_fixed
            out.append((b.net, dict(pre_late=o.preflight_late, board_margin=board_t - cfg["BoardingSeconds"] * tm,
                                    pops=len(o.spills_l), held=o.clamp_holds,
                                    loose=sum(1 for c in o.crates if c.loose),
                                    straps=sum(1 for c in o.crates if c.outcome != "forfeited"))))
    elif kind == "passenger":
        for b in pax.run_many(cfg, pax.PROFILES[prof], players, n, seed, False):
            out.append((b.net, dict(bands=[pax.band_of(cfg, pax.clamp(m)) for _, m in b.moods], fares=b.pay)))
    else:
        for b in mix.run_many(cfg, cargo.PROFILES[prof], pax.PROFILES[prof], players, n, seed, None):
            out.append((b.net, {}))
    return out


def paired(cfg, sw, kind, prof, players, n, seed):
    reset()
    off = runs_of(cfg, kind, prof, players, n, seed)
    sw()
    on = runs_of(cfg, kind, prof, players, n, seed)
    reset()
    return off, on


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=3000)
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    cfg = mix.load(os.path.join(DATA, "Milestone3_Economy.csv"), os.path.join(DATA, "Milestone4_Passengers.csv"),
                   os.path.join(DATA, "Milestone4F_Damage.csv"), os.path.join(DATA, "Milestone5_Mixed.csv"))
    ck = cargo.Checker()
    N, S = a.runs, a.seed
    mixk = [rew.kind_of(i) for i in range(20)]
    share = {k: mixk.count(k) / len(mixk) for k in KINDS}

    print("=" * 118)
    print(f"To the Moon - R3 ship upgrades | {N} paired runs a row | seed {S} | career mix (reward_sim, 20 runs) "
          + ", ".join(f"{k} {v * 100:.0f}%" for k, v in share.items()))
    print("=" * 118)

    payback, feel = {}, {}
    for name, (iid, price, sw, kinds, _) in VARIANTS.items():
        print(f"\n{name}: {iid} {price}")
        print(f"  {'crew':<14} " + "  ".join(f"{k:>10}" for k in KINDS) + f"  {'career a run':>13} {'payback':>8}")
        for players in (1, 2, 3, 4):
            for prof in ("clean", "sloppy", "chaotic"):
                gains = {}
                for kind in KINDS:
                    if kind not in kinds:
                        gains[kind] = 0.0
                        continue
                    off, on = paired(cfg, sw, kind, prof, players, N, S)
                    gains[kind] = statistics.mean(b[0] - x[0] for x, b in zip(off, on))
                    if players in (1, 2) and kind == ("passenger" if iid == "UPG_PaddedSeats" else "cargo"):
                        feel[(name, players, prof)] = (off, on)
                career = sum(share[k] * gains[k] for k in KINDS)
                payback[(name, players, prof)] = price / career if career > 0 else float("inf")
                print(f"  {players}P {prof:<10} " + "  ".join(f"{gains[k]:>+10.1f}" for k in KINDS)
                      + f"  {career:>+13.1f} {payback[(name, players, prof)]:>7.0f}r")

    print("\nWhat a crew can see (cargo runs for the ratchet and hose, passenger runs for the seats)")
    seen = {}
    for name, (iid, *_rest) in VARIANTS.items():
        for players in (1, 2):
            for prof in ("clean", "sloppy", "chaotic"):
                off, on = feel[(name, players, prof)]
                n = len(off)
                if iid == "UPG_QuickRatchet":
                    latch = "self-latching" in name
                    cut = (BASE["strap"] if latch else STRAP_HOLD_S * 0.5) + UNSTRAP_HOLD_S * 0.5
                    secs = statistics.mean(cut * x[1]["straps"] for x in on)
                    pre = (sum(x[1]["pre_late"] for x in off) / n, sum(x[1]["pre_late"] for x in on) / n)
                    kept = sum(x[1]["loose"] > y[1]["loose"] for x, y in zip(off, on)) / n
                    board = sum(0 < x[1]["board_margin"] <= cut * x[1]["straps"] / cargo.n_eff(players)
                                for x in off) / n
                    seen[(name, players, prof)] = (secs, kept)
                    print(f"  {name[:40]:<40} {players}P {prof:<7}: {secs:4.1f} person-s a run; pre-flight late "
                          f"{pre[0] * 100:4.1f}% -> {pre[1] * 100:4.1f}%; a crate kept from going loose in "
                          f"{kept * 100:3.0f}% of runs; Boarding late fees avoidable if strapped in Boarding "
                          f"{board * 100:.1f}%")
                elif iid == "UPG_LongHose":
                    pops = (statistics.mean(x[1]["pops"] for x in off), statistics.mean(x[1]["pops"] for x in on))
                    some = sum(x[1]["held"] > 0 for x in on) / n
                    money = statistics.mean(b[0] - x[0] for x, b in zip(off, on))
                    seen[(name, players, prof)] = (0.0, some)
                    print(f"  {name[:40]:<40} {players}P {prof:<7}: pop-outs a refuel {pops[0]:.2f} -> {pops[1]:.2f}; "
                          f"the clamp holds one in {some * 100:3.0f}% of refuels; {money:+4.0f} a refuel")
                else:
                    ups = tot = runs_with = 0
                    for x, b in zip(off, on):
                        bo, bn = x[1]["bands"], b[1]["bands"]
                        moved = sum(pax.BANDS.index(q) < pax.BANDS.index(r) for r, q in zip(bo, bn)) \
                            if len(bo) == len(bn) else 0
                        ups, tot, runs_with = ups + moved, tot + len(bo), runs_with + (moved > 0)
                    fares = statistics.mean(b[1]["fares"] - x[1]["fares"] for x, b in zip(off, on))
                    seen[(name, players, prof)] = (0.0, runs_with / n)
                    print(f"  {name[:40]:<40} {players}P {prof:<7}: {ups / n:.2f} passengers a run up a band "
                          f"({ups / max(1, tot) * 100:4.1f}%), in {runs_with / n * 100:3.0f}% of runs; fares {fares:+4.0f}")

    print("\nRules (the proposed set; the spec rows are printed above for comparison)")
    prop = [n for n, v in VARIANTS.items() if "proposed" in v[4]]
    spec = [n for n, v in VARIANTS.items() if "proposed" not in v[4]]
    u1 = {n: min(payback[(n, p, q)] for p in (1, 2, 3, 4) for q in ("clean", "sloppy")) for n in VARIANTS}
    chaotic = {n: min(payback[(n, p, "chaotic")] for p in (1, 2, 3, 4)) for n in VARIANTS}
    ck.check("U1 no upgrade pays for itself in money in under 10 runs for a crew that can buy it (W5)",
             all(u1[n] >= 10 for n in prop), "; ".join(f"{n.split(',')[0]} {u1[n]:.0f} (chaotic {chaotic[n]:.0f})"
                                                       for n in prop))
    u2 = {n: seen[(n, 2, "sloppy")] for n in VARIANTS}
    ck.check("U2 each upgrade shows in the outcome: a visible save in 15%+ of a sloppy pair's runs",
             all(u2[n][1] >= 0.15 for n in prop),
             "; ".join(f"{n.split(',')[0]} {u2[n][0]:.0f} s / {u2[n][1] * 100:.0f}%" for n in prop)
             + " | spec: " + "; ".join(f"{n.split(',')[0]} {u2[n][0]:.0f} s / {u2[n][1] * 100:.0f}%" for n in spec))
    u3 = {n: payback[(n, 2, "sloppy")] for n in VARIANTS}
    ck.check("U3 a sloppy pair earns each upgrade back within 25 runs (the seats 30)",
             all(u3[n] <= (30 if "Seats" in n else 25) for n in prop),
             "; ".join(f"{n.split(',')[0]} {u3[n]:.0f}" for n in prop)
             + " | spec: " + "; ".join(f"{n.split(',')[0]} {u3[n]:.0f}" for n in spec))
    ok = ck.report()
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
