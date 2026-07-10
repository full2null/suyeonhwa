#!/usr/bin/env python3
"""Benchmark program generator (§8.2).

Emits an L source file that declares N global variables and then either
just builds them (define-dominated) or repeatedly looks them up
(lookup-dominated). All variable names are FIXED WIDTH (v00000001, ...)
so string-compare / hash costs are uniform and do not add noise (§8.2).

Two insertion orders are supported to expose the plain-BST degeneracy:
  --order sorted  : declare v00000000, v00000001, ... ascending
  --order random  : declare in a shuffled order (seeded, reproducible)

Kinds:
  --kind define : N declarations only (measures build cost).
  --kind lookup : N declarations, then a loop reading every variable REP
                  times (measures lookup cost; declaration cost amortized).

The generated lookup program uses only a while loop and additions, and
performs NO I/O and NO new declarations inside the timed region (§8.1/§11),
so the timed work is dominated by env lookups.

Usage:
  python bench/gen.py --n 1000 --kind lookup --order random --reps 50 > prog.L
"""
import argparse
import random
import sys

WIDTH = 8  # zero-padded index width -> fixed-width identifiers


def var_name(i):
    return "v%0*d" % (WIDTH, i)


def gen(n, kind, order, reps, seed):
    idx = list(range(n))
    if order == "random":
        random.Random(seed).shuffle(idx)
    elif order != "sorted":
        raise ValueError("order must be sorted|random")

    out = []
    out.append("// AUTO-GENERATED benchmark: n=%d kind=%s order=%s reps=%d\n"
               % (n, kind, order, reps))

    # __bench_start()/__bench_stop() bracket exactly the region main.c times,
    # so the OTHER phase never contaminates the measurement:
    #   define kind -> bracket the N declarations (the build).
    #   lookup kind -> bracket ONLY the lookup loop (build is excluded).
    if kind == "define":
        out.append("__bench_start();\n")
        for i in idx:  # N declarations in the chosen insertion order
            out.append("var %s: Int = %d;\n" % (var_name(i), i % 1000))
        out.append("__bench_stop();\n")
        # Cheap observable effect so nothing can be considered dead.
        out.append("println(%d);\n" % n)

    elif kind == "lookup":
        # Build phase (NOT timed): declare the N variables.
        for i in idx:
            out.append("var %s: Int = %d;\n" % (var_name(i), i % 1000))
        out.append("var acc: Int = 0;\n")
        out.append("var r: Int = 0;\n")
        # Timed phase: accumulate every variable, REP times. Each read is one
        # env lookup; no declarations or I/O inside the loop (§8.1).
        out.append("__bench_start();\n")
        out.append("while (r < %d) {\n" % reps)
        for i in range(n):  # ascending name order; lookup order irrelevant
            out.append("    acc = acc + %s;\n" % var_name(i))
        out.append("    r = r + 1;\n")
        out.append("}\n")
        out.append("__bench_stop();\n")
        # Touch acc so the loop cannot be considered dead code.
        out.append("println(acc);\n")

    else:
        raise ValueError("kind must be define|lookup")

    return "".join(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--n", type=int, required=True, help="number of variables")
    ap.add_argument("--kind", choices=["define", "lookup"], default="lookup")
    ap.add_argument("--order", choices=["sorted", "random"], default="random")
    ap.add_argument("--reps", type=int, default=50,
                    help="lookup repetitions (lookup kind only)")
    ap.add_argument("--seed", type=int, default=42)
    ap.add_argument("--out", default="-", help="output file or '-' for stdout")
    args = ap.parse_args()

    text = gen(args.n, args.kind, args.order, args.reps, args.seed)
    if args.out == "-":
        sys.stdout.write(text)
    else:
        with open(args.out, "w") as f:
            f.write(text)


if __name__ == "__main__":
    main()
