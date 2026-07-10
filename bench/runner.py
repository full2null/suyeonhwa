#!/usr/bin/env python3
"""Benchmark runner (§8.3, §8.4).

For a sweep of N across several orders of magnitude, generates L programs
(via gen.py), runs each of the four backends through the interpreter in
--bench mode (which times only the marker-bracketed region and reports
min/median/max/stddev over repeated runs after a warm-up), and collects the
results into one CSV:

    kind,order,backend,n,min_s,median_s,max_s,stddev_s

with a commented provenance header (host, OS, compiler flags, parameters) so
the run is reproducible from the file alone. median_s feeds the plots; the
spread columns show how stable each measurement was.

Expected slopes (§8.3): list ~1 (linear), hash ~0 (flat), bst/avl ~log; on
sorted input the plain BST climbs to slope ~1 while AVL stays log.

The fast backends (hash, avl) are additionally swept to larger N (--big-ns)
so their shallow slopes are less contaminated by small-N constant factors.

Usage:
    python bench/runner.py <L-executable> [--out bench/results/data.csv]
                           [--repeat 11] [--reps 30] [--build "..."]
"""
import argparse
import datetime
import os
import platform
import subprocess
import sys
import tempfile

import gen  # local module (run from bench/ or with bench on path)

BACKENDS = ["list", "hash", "bst", "avl"]
FAST_BACKENDS = ["hash", "avl"]  # cheap enough to push to larger N

# N sweep across several decades so asymptotic behavior emerges (§8.3).
DEFAULT_NS = [64, 128, 256, 512, 1024, 2048, 4096]
# Extra high-N points run ONLY for the fast backends (list/bst would be O(N^2)).
DEFAULT_BIG_NS = [8192, 16384, 32768]


def run_one(exe, prog_path, backend, repeat):
    """Run the interpreter in bench mode. Returns (min, median, max, stddev)."""
    res = subprocess.run([exe, prog_path, backend, "--bench",
                          "--repeat", str(repeat)],
                         capture_output=True, text=True)
    # main.c prints "label,repeat,min,median,max,stddev" to stderr.
    line = res.stderr.strip().splitlines()[-1]
    p = line.split(",")
    return float(p[2]), float(p[3]), float(p[4]), float(p[5])


def provenance_lines(args):
    """Commented '# key: value' lines describing the run (§5 reproducibility)."""
    return [
        "# L environment benchmark results",
        "# generated: %s" % datetime.datetime.now().isoformat(timespec="seconds"),
        "# host: %s" % platform.node(),
        "# os: %s" % platform.platform(),
        "# cpu: %s" % (platform.processor() or "unknown"),
        "# python: %s" % platform.python_version(),
        "# executable: %s" % args.exe,
        "# build: %s" % args.build,
        "# repeat(timed runs/point): %d" % args.repeat,
        "# reps(lookup loop iters): %d" % args.reps,
        "# seed: %d" % args.seed,
        "# ns: %s" % ",".join(map(str, args.ns)),
        "# big_ns(hash,avl only): %s" % ",".join(map(str, args.big_ns)),
        "# timing: marker-bracketed region only (__bench_start/__bench_stop),"
        " median of `repeat` runs after 1 warm-up, clock=MONOTONIC/QPC",
    ]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("exe", help="path to the L interpreter executable")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(__file__),
                                                  "results", "data.csv"))
    ap.add_argument("--repeat", type=int, default=11,
                    help="timed runs per point (min/median/max/stddev taken)")
    ap.add_argument("--reps", type=int, default=30,
                    help="lookup repetitions inside each generated program")
    ap.add_argument("--seed", type=int, default=42)
    ap.add_argument("--ns", type=int, nargs="+", default=DEFAULT_NS)
    ap.add_argument("--big-ns", type=int, nargs="+", default=DEFAULT_BIG_NS,
                    help="extra high-N points for fast backends (hash, avl)")
    ap.add_argument("--kinds", nargs="+", default=["define", "lookup"])
    ap.add_argument("--orders", nargs="+", default=["random", "sorted"])
    ap.add_argument("--build", default="unknown build (pass --build to record)",
                    help="free-text build description recorded in the CSV header")
    args = ap.parse_args()

    args.exe = os.path.abspath(args.exe)  # robust across cwd / Windows
    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    tmpdir = tempfile.mkdtemp(prefix="Lbench_")
    rows = [("kind", "order", "backend", "n", "min_s", "median_s", "max_s", "stddev_s")]

    # Build the per-N backend plan: every backend on args.ns, plus the fast
    # backends on the larger args.big_ns.
    plan = [(n, BACKENDS) for n in args.ns] + \
           [(n, FAST_BACKENDS) for n in args.big_ns]

    for kind in args.kinds:
        for order in args.orders:
            for n, backends in plan:
                prog_path = os.path.join(tmpdir, f"{kind}_{order}_{n}.L")
                with open(prog_path, "w") as f:
                    f.write(gen.gen(n, kind, order, args.reps, seed=args.seed))
                line = f"{kind:7s} {order:7s} n={n:<6d}"
                for be in backends:
                    lo, med, hi, sd = run_one(args.exe, prog_path, be, args.repeat)
                    rows.append((kind, order, be, str(n),
                                 f"{lo:.9f}", f"{med:.9f}", f"{hi:.9f}", f"{sd:.9f}"))
                    # show median +- stddev as % (measurement stability)
                    cv = (sd / med * 100.0) if med > 0 else 0.0
                    line += f"  {be}={med*1e3:8.3f}ms(±{cv:4.1f}%)"
                print(line)
                sys.stdout.flush()

    with open(args.out, "w") as f:
        for pl in provenance_lines(args):
            f.write(pl + "\n")
        for r in rows:
            f.write(",".join(map(str, r)) + "\n")
    print(f"\nwrote {len(rows)-1} data points to {args.out}")


if __name__ == "__main__":
    main()
