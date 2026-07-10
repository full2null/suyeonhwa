# Makefile for the L interpreter + 4-way environment benchmark.
#
# Build variants are kept strictly separate (§7.2, §8.3):
#   make L_O0        unoptimized      (-O0 -g)     baseline
#   make L_O2        optimized        (-O2)        <-- BENCHMARK BUILD
#   make L_debug     -O0 + DEBUG_AVL  (invariant checker compiled IN)
#   make avl-stress  AVL stress test with -DDEBUG_AVL, then runs it
#   make test        equivalence harness over all 4 backends (§7.1)
#   make bench       runs the benchmark sweep -> bench/results/data.csv (§8)
#
# CRITICAL (§7.2): the AVL invariant checker is wrapped in #ifdef DEBUG_AVL.
# The benchmark build (L_O2) does NOT define DEBUG_AVL, so the O(N) checker
# is removed at preprocessing time and cannot pollute the O(log N) timings.
# Only the debug targets (L_debug, avl-stress) define it.

CC       ?= gcc
WARN      = -Wall -Wextra
STD       = -std=c11
COMMON    = $(STD) $(WARN)

# Interpreter translation units (environment differs; everything else shared).
SRCS = lexer.c parser.c environment.c \
       env_list.c env_hash.c env_bst.c env_avl.c \
       builtins.c evaluator.c main.c
HDRS = token.h lexer.h ast.h parser.h value.h environment.h \
       builtins.h evaluator.h timer.h util.h

PY ?= python3

.PHONY: all test bench avl-stress clean

all: L_O2

# --- unoptimized baseline -------------------------------------------------
L_O0: $(SRCS) $(HDRS)
	$(CC) $(COMMON) -O0 -g $(SRCS) -o $@

# --- optimized BENCHMARK build (no DEBUG_AVL) -----------------------------
L_O2: $(SRCS) $(HDRS)
	$(CC) $(COMMON) -O2 $(SRCS) -o $@

# --- debug interpreter with AVL invariant checker compiled in ------------
L_debug: $(SRCS) $(HDRS)
	$(CC) $(COMMON) -O0 -g -DDEBUG_AVL $(SRCS) -o $@

# --- AVL invariant stress test (§7.2): checker runs after every insert ---
avl-stress: tests/avl_stress.c env_avl.c $(HDRS)
	$(CC) $(COMMON) -O0 -g -DDEBUG_AVL tests/avl_stress.c env_avl.c -o avl_stress
	./avl_stress

# --- correctness: all four backends must agree (§7.1) --------------------
test: L_O2
	$(PY) tests/run_equiv.py ./L_O2

# --- performance sweep -> CSV (§8) ---------------------------------------
bench: L_O2
	$(PY) bench/runner.py ./L_O2 --out bench/results/data.csv --build "$(CC) -O2 (no DEBUG_AVL), std=c11"

# --- optional: log-log plot + fitted slopes from the CSV -----------------
plot: bench/results/data.csv
	$(PY) bench/plot.py bench/results/data.csv

clean:
	rm -f L_O0 L_O2 L_debug avl_stress *.o
