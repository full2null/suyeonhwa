/* builtins.h — interpreter-provided functions (§1.2): println, readln.
 *
 * These are ordinary calls, not language keywords. Both nominally return
 * Int; callers may discard the result. readln must never appear in a
 * benchmark program (§1.2 / §11). */
#ifndef BUILTINS_H
#define BUILTINS_H

#include "value.h"

/* Returns 1 if `name` is a builtin function. */
int builtin_is(const char *name);

/* Invoke the builtin. `args`/`argc` are the already-evaluated arguments.
 * Argument-count errors print to stderr and exit. Always returns an Int. */
Value builtin_call(const char *name, Value *args, int argc);

/* Print a value the way println renders it (also reused by tests). */
void value_print(Value v);

/* --- benchmark timing markers (§8.3, methodology hardening) ------------
 * The generated benchmark programs call the builtins `__bench_start()` and
 * `__bench_stop()` to bracket exactly the region to be timed (e.g. only the
 * lookup loop, excluding the O(N) build). The evaluator runs them as ordinary
 * Int-returning calls; they record CLOCK_MONOTONIC timestamps. main.c reads
 * the bracketed elapsed time so setup/teardown never enters the measurement.
 * These are inert (no timestamps recorded) unless the program calls them. */
void   bench_mark_reset(void);     /* clear both timestamps before a run   */
double bench_mark_elapsed(void);   /* stop-start seconds, or -1 if unset   */

#endif /* BUILTINS_H */
