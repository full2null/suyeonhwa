#!/usr/bin/env python3
"""Analyze / plot benchmark CSV (§8.3).

Reads the runner's CSV (kind,order,backend,n,median_s) and, for each
(kind, order, backend) series, fits a straight line to log10(n) vs
log10(time). On a log-log plot the SLOPE is the empirical growth exponent:

    slope ~ 1.0  -> linear      (expected: list; bst/list on sorted)
    slope ~ 0.0  -> constant    (expected: hash)
    slope ~ 0.0-0.3, curved -> logarithmic (expected: bst/avl on random, avl always)

Always prints a slope table. If matplotlib is installed it also writes one
log-log PNG per (kind, order) into the CSV's directory.

Usage: python bench/plot.py bench/results/data.csv
"""
import csv
import math
import os
import sys
from collections import defaultdict


def load(path):
    series = defaultdict(list)  # (kind,order,backend) -> [(n, t), ...]
    with open(path) as f:
        # Skip the commented provenance header (lines starting with '#').
        data_lines = [ln for ln in f if not ln.lstrip().startswith("#")]
    for row in csv.DictReader(data_lines):
        key = (row["kind"], row["order"], row["backend"])
        series[key].append((int(row["n"]), float(row["median_s"])))
    for k in series:
        series[k].sort()
    return series


def fit_slope(points):
    """Least-squares slope of log10(t) vs log10(n). Ignores nonpositive t."""
    xs, ys = [], []
    for n, t in points:
        if n > 0 and t > 0:
            xs.append(math.log10(n))
            ys.append(math.log10(t))
    if len(xs) < 2:
        return float("nan")
    m = len(xs)
    sx, sy = sum(xs), sum(ys)
    sxx = sum(x * x for x in xs)
    sxy = sum(x * y for x, y in zip(xs, ys))
    denom = m * sxx - sx * sx
    if denom == 0:
        return float("nan")
    return (m * sxy - sx * sy) / denom


def print_table(series):
    # The measured time is the WHOLE program: N define operations (define kind)
    # or ~reps*N lookups plus the N-define build (lookup kind). So the fitted
    # whole-program slope = 1 + (per-operation exponent). We report both, and
    # the per-op exponent is what matches the data-structure theory (§8.3):
    #   per-op ~1 linear (list; bst/sorted), ~0 constant (hash),
    #   ~0..0.3 logarithmic (bst/random, avl always).
    print("\nFitted log-log slopes  (time vs N):")
    print("  %-8s %-8s %-6s %8s %8s   per-op expectation"
          % ("kind", "order", "env", "slope", "per-op"))
    print("  " + "-" * 66)
    expect = {
        "list": "O(N)   linear",
        "hash": "O(1)   constant",
        "bst":  "O(log N) random  /  O(N) sorted (degenerate!)",
        "avl":  "O(log N) always",
    }
    for kind in sorted(set(k[0] for k in series)):
        for order in sorted(set(k[1] for k in series if k[0] == kind)):
            for be in ["list", "hash", "bst", "avl"]:
                key = (kind, order, be)
                if key in series:
                    s = fit_slope(series[key])
                    print("  %-8s %-8s %-6s %8.3f %8.3f   %s"
                          % (kind, order, be, s, s - 1.0, expect.get(be, "")))
            print()


def maybe_plot(series, out_dir):
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except Exception:
        print("(matplotlib not available -> skipping PNG plots; slopes above)")
        return

    combos = sorted(set((k[0], k[1]) for k in series))
    colors = {"list": "tab:red", "hash": "tab:green",
              "bst": "tab:blue", "avl": "tab:orange"}
    # Distinct marker + line style per series so overlapping curves stay
    # readable. In RANDOM order bst and avl are both O(log N) and nearly
    # coincide; without this the later-drawn avl hides the bst line entirely.
    styles = {
        "list": dict(marker="o", ls="-",  ms=6),
        "hash": dict(marker="s", ls="-",  ms=6),
        "bst":  dict(marker="^", ls="-",  ms=7, mfc="none", mew=1.6),  # hollow, on top
        "avl":  dict(marker="D", ls="--", ms=5),                        # dashed so bst shows through
    }
    zorder = {"list": 2, "hash": 3, "avl": 4, "bst": 6}  # draw bst last -> on top

    # Two views of the same data:
    #  - "log"    : log-log axes -> straight lines whose SLOPE is the growth
    #               exponent (good for reading complexity class).
    #  - "linear" : plain axes -> the O(N^2) curves visibly explode upward
    #               while O(N)/O(N log N) stay near the floor (good for SEEING
    #               how much worse the bad ones are in absolute terms).
    for scale in ("log", "linear"):
        for kind, order in combos:
            plt.figure(figsize=(7, 5))
            for be in ["list", "hash", "bst", "avl"]:
                key = (kind, order, be)
                if key not in series:
                    continue
                pts = series[key]
                ns = [p[0] for p in pts]
                ts = [p[1] * 1e3 for p in pts]  # ms
                slope = fit_slope(pts)
                lbl = (f"{be} (slope={slope:.2f})" if scale == "log" else be)
                st = styles[be]
                plt.plot(ns, ts, color=colors[be], label=lbl, lw=1.8, alpha=0.9,
                         zorder=zorder[be], **st)
            if scale == "log":
                plt.xscale("log"); plt.yscale("log")
                fname = f"plot_{kind}_{order}.png"
            else:
                fname = f"plot_linear_{kind}_{order}.png"
            plt.xlabel("N (variables)"); plt.ylabel("median time (ms)")
            plt.title(f"{kind}-dominated, {order} insertion order"
                      + ("" if scale == "log" else " (linear axes)"))
            plt.legend(); plt.grid(True, which="both", ls=":", alpha=0.5)
            out = os.path.join(out_dir, fname)
            plt.savefig(out, dpi=120, bbox_inches="tight")
            plt.close()
            print(f"wrote {out}")


def main():
    if len(sys.argv) < 2:
        print("usage: plot.py <data.csv>", file=sys.stderr)
        return 2
    path = sys.argv[1]
    series = load(path)
    print_table(series)
    maybe_plot(series, os.path.dirname(os.path.abspath(path)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
