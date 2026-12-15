#!/usr/bin/env python3
"""Real game (TU3Trace recording) against a CE replay of the same pad, pop by pop.

  pop_compare.py --tu3 TU3.trace.tsv --ce CE-pad-...trace.tsv --cut T0 [--advance 60] [--from T] [--to T1] [--tol 0.02]

The CE run replays the TU3 recording's .script.txt cut at TU3 tick T0 (script tick = TU3 tick - T0) with
`--script-input CUT --advance-ticks ADVANCE --pad-record BASE`, so CE trace row r is TU3 tick r - ADVANCE + T0 - LAG:
CE's pad-record row r holds the state after tick r - 1 (--ce-lag 1, every column), TU3's row t the state after tick t.

Prints:
- the first tick where they part: the deck more than --tol metres apart, the speed more than --speed-tol m/s apart,
  or the physical state sequence different (a state change more than one tick apart);
- every pop (on-board ground or boneless into an air state): take-off tick, air ticks, board rise (highest deck Y in
  the air minus the take-off deck Y), take-off speed and vertical speed, TU3 against CE;
- the marks in the recording (`# tick N: marker ...` in the .script.txt), each with the pop before it.

States: 100-105 on board, 200 PhysicsAir, 201 KnownAir, 300 wipeout, 500-503 off board, 600-602 plants / boneless,
702 teleport.
"""
import argparse
import csv
import math
import re
import sys
from pathlib import Path

GROUND = {"100", "101", "102", "103", "104", "105"}
AIR = {"200", "201", "202"}
POP_FROM = GROUND | {"602", "600", "601"}


def load(path):
    rows = {}
    with open(path, newline="") as f:
        for r in csv.DictReader(f, delimiter="\t"):
            try:
                rows[int(r["tick"])] = r
            except (KeyError, ValueError):
                continue
    return rows


def num(r, k):
    try:
        return float(r[k])
    except (KeyError, TypeError, ValueError):
        return None


def deck(r):
    v = (num(r, "x"), num(r, "y"), num(r, "z"))
    return None if None in v else v


def transitions(series):
    """[(tick, state)] where the state changes."""
    out, prev = [], None
    for t, s in series:
        if s != prev:
            out.append((t, s))
            prev = s
    return out


def pops(series_state, series_deck, series_speed, series_vy):
    """Take-offs into an air state from an on-board ground state or a boneless / plant."""
    result = []
    ticks = sorted(series_state)
    for i in range(1, len(ticks)):
        t, p = ticks[i], ticks[i - 1]
        if series_state[t] in AIR and series_state[p] in POP_FROM:
            end = t
            while end + 1 in series_state and series_state[end + 1] in AIR:
                end += 1
            land = end + 1
            ys = [series_deck[k][1] for k in range(t, land) if k in series_deck]
            base = series_deck.get(p, series_deck.get(t))
            result.append({
                "takeoff": t, "from": series_state[p], "air": land - t, "landing_state": series_state.get(land, "-"),
                "rise": (max(ys) - base[1]) if ys and base else None,
                "speed": series_speed.get(t), "vy": series_vy.get(t),
            })
    return result


def fmt(v, spec="%.2f"):
    return "-" if v is None else spec % v


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--tu3", required=True, help="the real game's .trace.tsv")
    ap.add_argument("--ce", required=True, help="the CE replay's pad-record .trace.tsv")
    ap.add_argument("--cut", type=int, required=True, help="TU3 tick of CE script tick 0")
    ap.add_argument("--advance", type=int, default=60, help="CE --advance-ticks")
    ap.add_argument("--ce-lag", type=int, default=1, help="CE trace rows behind TU3's (1: CE row r = the state after tick r - 1)")
    ap.add_argument("--from", dest="start", type=int, default=None,
                    help="first TU3 tick to compare (default: the tick after the first marker return / teleport 702 after the cut, else the cut)")
    ap.add_argument("--to", type=int, default=None, help="last TU3 tick to compare")
    ap.add_argument("--tol", type=float, default=0.02, help="deck distance that counts as parted (m)")
    ap.add_argument("--speed-tol", type=float, default=0.25, help="speed difference that counts as parted (m/s)")
    a = ap.parse_args()

    tu = load(a.tu3)
    ce_rows = load(a.ce)
    ce = {r - a.advance + a.cut - a.ce_lag: row for r, row in ce_rows.items()}
    last = min(max(ce), a.to if a.to is not None else 10**9, max(tu))
    start = a.start
    if start is None:  # a cut usually starts in the previous attempt's bail, which CE does not replay: compare from the return
        start = next((t + 1 for t in range(a.cut, last + 1) if t in tu and tu[t]["phys"] == "702"), a.cut)
    ticks = [t for t in range(start, last + 1) if t in tu and t in ce]
    if not ticks:
        sys.exit("no common ticks: check --cut / --advance")

    def series(rows, key):
        out = {}
        for t in ticks:
            v = num(rows[t], key)
            if v is not None:
                out[t] = v
        return out

    st_tu = {t: tu[t]["phys"] for t in ticks}
    st_ce = {t: ce[t]["phys"] for t in ticks}
    dk_tu = {t: deck(tu[t]) for t in ticks if deck(tu[t])}
    dk_ce = {t: deck(ce[t]) for t in ticks if deck(ce[t])}

    # First parting: deck / speed, and the state sequence (one tick of slack for CE's state column).
    first = None
    for t in ticks:
        if t in dk_tu and t in dk_ce:
            d = math.dist(dk_tu[t], dk_ce[t])
            if d > a.tol:
                first = first or (t, "deck", "%.3f m apart (TU3 %s / CE %s)" % (d, ",".join("%.3f" % v for v in dk_tu[t]), ",".join("%.3f" % v for v in dk_ce[t])))
        su, sc = num(tu[t], "speed"), num(ce[t], "speed")
        if su is not None and sc is not None and abs(su - sc) > a.speed_tol:
            first = first or (t, "speed", "TU3 %.3f m/s, CE %.3f m/s" % (su, sc))
        if first:
            break
    tr_tu, tr_ce = transitions(sorted(st_tu.items())), transitions(sorted(st_ce.items()))
    state_part = None
    for (tt, s1), (tc, s2) in zip(tr_tu, tr_ce):
        if s1 != s2 or abs(tt - tc) > 1:
            state_part = (min(tt, tc), "state", "TU3 %s at %d, CE %s at %d" % (s1, tt, s2, tc))
            break
    if state_part is None and len(tr_tu) != len(tr_ce):
        n = min(len(tr_tu), len(tr_ce))
        state_part = ((tr_tu + tr_ce)[n][0] if n < len(tr_tu) + len(tr_ce) else ticks[-1], "state",
                      "TU3 has %d state changes, CE %d" % (len(tr_tu), len(tr_ce)))
    print("TU3 %s ticks %d..%d against CE %s (cut %d, advance %d)" % (Path(a.tu3).name, ticks[0], ticks[-1], Path(a.ce).name, a.cut, a.advance))
    print("first parting (deck > %.3f m or speed > %.2f m/s): %s" % (a.tol, a.speed_tol, "%d %s: %s" % first if first else "none"))
    print("first state difference (more than one tick apart): %s" % ("%d %s: %s" % state_part if state_part else "none"))
    print("states TU3: " + " ".join("%d:%s" % x for x in tr_tu))
    print("states CE:  " + " ".join("%d:%s" % x for x in tr_ce))

    p_tu = pops(st_tu, dk_tu, series(tu, "speed"), series(tu, "vy"))
    p_ce = pops(st_ce, dk_ce, series(ce, "speed"), series(ce, "vy"))
    print()
    print("pop  TU3 takeoff from air  rise  speed   vy   | CE takeoff from air  rise  speed   vy   | d air  d rise")
    used = set()
    for i, p in enumerate(p_tu, 1):
        match = None
        for j, q in enumerate(p_ce):
            if j not in used and abs(q["takeoff"] - p["takeoff"]) <= 10 and (match is None or abs(q["takeoff"] - p["takeoff"]) < abs(p_ce[match]["takeoff"] - p["takeoff"])):
                match = j
        if match is not None:
            used.add(match)
            q = p_ce[match]
            print("%3d  %7d %4s %4d %5s %6s %6s | %7d %4s %4d %5s %6s %6s | %+5d %6s" % (
                i, p["takeoff"], p["from"], p["air"], fmt(p["rise"]), fmt(p["speed"]), fmt(p["vy"]),
                q["takeoff"], q["from"], q["air"], fmt(q["rise"]), fmt(q["speed"]), fmt(q["vy"]), q["air"] - p["air"],
                fmt(q["rise"] - p["rise"] if q["rise"] is not None and p["rise"] is not None else None, "%+.2f")))
        else:
            print("%3d  %7d %4s %4d %5s %6s %6s | (no CE pop within 10 ticks)" % (i, p["takeoff"], p["from"], p["air"], fmt(p["rise"]), fmt(p["speed"]), fmt(p["vy"])))
    for j, q in enumerate(p_ce):
        if j not in used:
            print("  -  (no TU3 pop)                          | %7d %4s %4d %5s %6s %6s" % (q["takeoff"], q["from"], q["air"], fmt(q["rise"]), fmt(q["speed"]), fmt(q["vy"])))

    script = Path(a.tu3.replace(".trace.tsv", ".script.txt"))
    if script.exists():
        marks = [(int(m.group(1)), m.group(2).strip()) for m in re.finditer(r"^# tick (\d+): marker ?(.*)$", script.read_text(errors="replace"), re.M)]
        if marks:
            print()
            for t, what in marks:
                before = [p for p in p_tu if p["takeoff"] <= t]
                last_pop = before[-1]["takeoff"] if before else None
                inside = ticks[0] <= t <= ticks[-1] + 600
                print("mark at %d %s: the last TU3 pop before it took off at %s%s" % (t, what or "", last_pop, "" if inside else " (outside the compared ticks)"))


if __name__ == "__main__":
    main()
