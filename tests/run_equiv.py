#!/usr/bin/env python3
"""Equivalence harness (§7.1).

Runs every tests/*.L program under all four environment backends
(list/hash/bst/avl) and asserts their stdout is byte-for-byte identical.
Because the interpreter is the same except for the environment, any
disagreement points at a backend bug rather than a "real" performance
difference -- this is the safety net for the benchmark.

Usage:
    python tests/run_equiv.py <path-to-L-executable>
Exit code 0 on full agreement, 1 otherwise.
"""
import glob
import os
import subprocess
import sys

BACKENDS = ["list", "hash", "bst", "avl"]


def main():
    if len(sys.argv) < 2:
        print("usage: run_equiv.py <L-executable>", file=sys.stderr)
        return 2
    exe = os.path.abspath(sys.argv[1])  # robust across cwd / Windows
    here = os.path.dirname(os.path.abspath(__file__))
    programs = sorted(glob.glob(os.path.join(here, "*.L")))
    if not programs:
        print("no .L test programs found", file=sys.stderr)
        return 2

    all_ok = True
    for prog in programs:
        name = os.path.basename(prog)
        outputs = {}
        for be in BACKENDS:
            # empty stdin so any readln is deterministic (tests avoid readln)
            res = subprocess.run([exe, prog, be], input="",
                                 capture_output=True, text=True)
            outputs[be] = (res.returncode, res.stdout)

        ref_rc, ref_out = outputs["list"]
        mismatches = [be for be in BACKENDS
                      if outputs[be] != (ref_rc, ref_out)]
        if mismatches:
            all_ok = False
            print(f"[FAIL] {name}: backends disagree: {mismatches}")
            for be in BACKENDS:
                rc, out = outputs[be]
                print(f"   --- {be} (rc={rc}) ---")
                print("".join("     " + l for l in out.splitlines(keepends=True)))
        else:
            lines = ref_out.count("\n")
            print(f"[ OK ] {name}: all 4 backends agree ({lines} output lines)")

    print("-" * 50)
    print("EQUIVALENCE: PASS" if all_ok else "EQUIVALENCE: FAIL")
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
