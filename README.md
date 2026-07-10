# L — a tree-walking interpreter (C) with a 4-way environment benchmark

A small statically-typed imperative language **L**, implemented as a
tree-walking interpreter in C. The point of the project is not the language
itself but the **variable environment**: the same interpreter is run behind
four interchangeable environment data structures — **linked list, hash map,
plain BST, AVL tree** — and the cost of variable `define`/`lookup` is measured
and compared against theoretical complexity.

Everything except the environment is identical across the four backends, so
any measured difference isolates the data structure.

---

## Quick start

The canonical build uses the `Makefile` (gcc). On the Windows/MSVC dev machine
use `build.bat`, which mirrors the same targets (`clock_gettime` is replaced by
`QueryPerformanceCounter` automatically — see `timer.h`).

```
# gcc / Linux / macOS
make L_O2            # optimized benchmark binary
make test            # equivalence harness across all 4 backends
make avl-stress      # AVL invariant stress test (-DDEBUG_AVL)
make bench           # benchmark sweep -> bench/results/data.csv
make plot            # fit slopes + PNG plots (needs matplotlib)

# Windows / MSVC (cl.exe)
build.bat o2 | o0 | debug | stress | test | bench
```

Run a program directly:

```
./L_O2  program.L  <list|hash|bst|avl>          # normal run
./L_O2  program.L  hash --bench --repeat 7       # timed (median) run
```

Python tooling (generator, runner, plotter) is managed with `uv`:
`uv run python bench/runner.py ...`.

---

## The language L (summary)

Statically-typed (`Int`, `String`, `Bool`), imperative, C-like. See
`language_L_grammar.ebnf` for the full EBNF. Highlights:

- `var x: Int = expr;` — declaration with mandatory initializer.
- `fun f(a: Int): Int { ... return e; }` — top-level functions only, no
  nesting, mandatory return type and return value.
- `if/else`, `while`, assignment, expression statements.
- Full operator precedence ladder `|| && ==/!= rel +/- * / unary call/paren`;
  binary operators left-associative, unary prefix (`!`, `-`) right-associative.
- Integer division truncates toward zero. Strings have no escapes.
- `println` / `readln` are ordinary interpreter-provided calls (not keywords),
  nominally returning `Int`; that is why the language needs no `void`.
- **No static type-checking pass** — types are parsed but not checked (out of
  scope by design). No exceptions: any parse/runtime error prints to stderr and
  exits non-zero.

Example: `language.txt`.

---

## Architecture

Pipeline: **lexer → parser → evaluator**. No type-check pass.

| File | Role |
|------|------|
| `token.h` | token kinds + payload |
| `lexer.c/.h` | source text → token stream |
| `ast.h` | AST nodes (tagged unions) |
| `parser.c/.h` | recursive-descent parser (grammar §1.1) + AST printer |
| `value.h` | runtime values (tagged union) |
| `environment.h` | the abstract environment interface (vtable) + scope chain |
| `environment.c` | generic `define`/`lookup`/`assign` + failure contract |
| `env_list.c` | linked-list backend |
| `env_hash.c` | hash-map backend (djb2 + chaining + rehash) |
| `env_bst.c` | unbalanced BST backend |
| `env_avl.c` | AVL backend (+ invariant checker) |
| `evaluator.c/.h` | recursive AST execution; calls only the env interface |
| `builtins.c/.h` | `println`, `readln` |
| `main.c` | file → pipeline → backend selection → (bench) timing |
| `timer.h` | portable monotonic clock |

Key design decisions (per the spec):

- **The evaluator talks only to the environment interface** (`env_define`,
  `env_lookup`, `env_assign`) and never sees the underlying data structure.
  Backends are function-pointer vtables (`EnvOps`) — this is what makes
  "same interpreter, swap the environment" literally true.
- **Function calls ride the C recursion stack** — no explicit interpreter call
  stack is built. Call frames are C stack frames.
- **Two-level scope only**: one global scope + one local scope per call. No
  nested functions, so the scope chain never exceeds depth 2.

---

## The environment interface & why it drives the analysis

Each backend implements one-scope primitives; the generic wrapper adds the
scope chain and the failure contract:

| op | normal | error (→ print + exit) |
|----|--------|------------------------|
| `define(name,val)` | register a new name | name already in **this** scope |
| `lookup(name)` | return value | name not found in any scope |
| `assign(name,val)` | update existing | name not found in any scope |

All three are dominated by a **find**. Crucially, `define`'s duplicate check
means even the linked list's `define` is **O(N)** (find-then-prepend), not
O(1). For BST/AVL the single insertion descent *is* the duplicate check, so the
contract adds no asymptotic cost.

Backends (all hand-written, no library structures):

- **list** — sequential scan; find/define/lookup all average & worst O(N).
- **hash** — djb2 hash, separate chaining, rehash at load factor 0.75; average
  O(1), worst O(N).
- **bst** — strcmp-ordered, no balancing; average O(log N) but **degrades to a
  linear chain (O(N)) on sorted insertion**.
- **avl** — height-balanced with LL/LR/RL/RR rotations; **O(log N) regardless
  of insertion order**. Only insert + search are implemented (the language has
  no variable deletion, §4.1).

### AVL invariant checker (debug only)

`env_avl.c` contains a checker that, after every insert, verifies (1) every
balance factor ∈ {−1,0,1} and (2) inorder traversal is sorted. It is wrapped in
`#ifdef DEBUG_AVL`:

- **Debug builds** (`-DDEBUG_AVL`, `make L_debug` / `make avl-stress`) run it
  after every insertion, including a tens-of-thousands-key stress test.
- **Benchmark build** (`L_O2`, no macro) compiles it out entirely — the checker
  is O(N) per insert and would turn measured O(log N) inserts into O(N²) and
  wreck the timings. This is why the checker must vanish at preprocessing time.

---

## Verification

- **Equivalence** (`make test` → `tests/run_equiv.py`): runs every
  `tests/*.L` under all four backends and asserts byte-identical output. This
  distinguishes a real performance outlier from a backend bug.
- **AVL stress** (`make avl-stress`): 20 000 sorted + 20 000 random inserts (and
  smaller runs) with the invariant checker on — all invariants held across
  every insertion.

---

## Benchmark methodology (§8)

- Programs are auto-generated (`bench/gen.py`): N globals in one scope, then
  either just built (**define-dominated**) or summed in a loop
  (**lookup-dominated**). Names are fixed-width (`v00000001`, …) so string
  compare/hash cost is uniform. Two insertion orders — **random** and
  **sorted** — expose BST degeneracy.
- No I/O and no new allocation inside the timed region.
- **Region isolation.** The generated program brackets the phase of interest
  with the `__bench_start()` / `__bench_stop()` builtins; `main.c --bench` times
  **only that bracketed region**. So the lookup benchmark measures the lookup
  loop alone — the O(N) build is excluded rather than merely amortized. (If a
  program places no markers, the whole `run_program` is timed; lex/parse are
  always outside the timer.)
- One **warm-up** run precedes the measured runs; clock is
  `clock_gettime(CLOCK_MONOTONIC)` (POSIX) / `QueryPerformanceCounter` (Windows).
- **Dispersion is reported, not just a point estimate.** Each measurement emits
  `min, median, max, stddev` over `--repeat` runs (default 11). The **median**
  is the representative value (robust to the right-skewed tail); min/max/stddev
  (and the CV printed live) show how stable the measurement was.
- **Fast backends swept further.** `list` and plain `bst` are O(N²) on this
  workload, so their N is capped; `hash` and `avl` are additionally run at
  larger N (`--big-ns`, up to 32768) so their shallow slopes are less polluted
  by small-N constants.
- **Reproducibility.** `bench/results/data.csv` begins with a commented
  provenance header (host, OS, CPU, compiler/flags via `--build`, repeat/reps,
  seed, N sets, timing policy). Columns:
  `kind,order,backend,n,min_s,median_s,max_s,stddev_s`.
- `bench/plot.py` fits a line to log10(N) vs log10(time), emits per-series
  slopes, and writes both **log-log** (`plot_*`) and **linear-axis**
  (`plot_linear_*`) PNGs.
- **Not controlled** (honest caveats): CPU governor / turbo / affinity /
  thermal state are not pinned, and no statistical significance test is run —
  acceptable here because backend differences span orders of magnitude, far
  larger than the few-percent measurement noise.

### Results (this machine, `-O2` build)

The timed region does N operations (define kind) or reps·N operations (lookup
kind), so the fitted slope = `1 + (per-operation exponent)`. Fitted per-op
exponents (`slope − 1`), `list`/`bst` up to N=4096, `hash`/`avl` to N=32768:

| kind | order | list | hash | bst | avl |
|------|-------|------|------|-----|-----|
| define | random | 0.96 | 0.10 | 0.21 | 0.18 |
| define | sorted | 0.89 | 0.06 | **0.97** | 0.08 |
| lookup | random | 0.99 | 0.23 | 0.20 | 0.24 |
| lookup | sorted | 0.94 | 0.15 | **1.01** | 0.19 |

Interpretation, matching theory:

- **list** ≈ O(N) per op (linear) — the clearest signal (define/random ≈ 0.96,
  lookup/random ≈ 0.99, right at the ideal 1.0).
- **hash** ≈ O(1) per op — the flattest and fastest everywhere.
- **bst** ≈ O(log N) on random input, but **degenerates to O(N) on sorted
  input** (exponent ≈ 1.0) — at N=4096 lookup/sorted, `bst` is ~3790 ms,
  *slower than the linked list* (~2748 ms).
- **avl** stays sub-linear (≈ O(log N)) in **every** case, including sorted
  input where the plain BST collapses: at N=4096 lookup/sorted it is ~57 ms,
  ~67× faster than the degenerate BST.

Headline (lookup/sorted, N=4096): `hash` 15.6 ms · `avl` 56.6 ms · `list`
2748 ms · `bst` 3790 ms.

Plots (log-log `plot_*` and linear-axis `plot_linear_*`):
`bench/results/plot_{,linear_}{define,lookup}_{random,sorted}.png`. The
`lookup_sorted` pair is the headline — `bst` (whole-region slope ≈ 2.0) climbs
above even `list`, while `avl` tracks close to `hash`.

Caveats (honest reading of the data):
- The "fast" backends do **not** sit exactly at per-op 0 / log; their exponents
  read ~0.1–0.24. This is largely a **memory-hierarchy effect** — as N grows to
  tens of thousands the table/tree outgrows cache, so each access costs more.
  This is expected: measurements reflect real hardware, not just the abstract
  operation count (§8.3). `hash` and `avl` still sit far below the O(N)/O(N²)
  backends and separate correctly at large N (avl's log factor shows above
  hash).
- On **sorted** input, `bst` and `list` share the same O(N²) whole-workload
  class (slopes ≈ 1.9–2.0); they differ only by a constant (~1.4×), because a
  sorted BST *is* a linked list with extra per-node overhead.

---

## Memory & error policy

Heap allocations (nodes, strings, AST) are never freed — the process is
short-lived and the OS reclaims on exit (§6). No GC, no refcounting. All errors
(lex/parse/runtime) print to stderr and exit non-zero; there is no exception
mechanism.
