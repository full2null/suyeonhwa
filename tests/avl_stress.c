/* tests/avl_stress.c — AVL invariant stress test (§7.2).
 *
 * Compile with -DDEBUG_AVL so env_avl's invariant checker runs after EVERY
 * insert. This driver hammers the tree with tens of thousands of keys in
 * both random and sorted order; if any balance/ordering invariant ever
 * breaks, the checker aborts. A clean run over all cases prints "OK".
 *
 * Build (see Makefile target `avl-stress`):
 *   cc -DDEBUG_AVL -g tests/avl_stress.c env_avl.c -o avl_stress */
#include "../environment.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Simple deterministic LCG so runs are reproducible across platforms. */
static unsigned long rng_state = 123456789UL;
static unsigned long lcg(void) {
    rng_state = rng_state * 1103515245UL + 12345UL;
    return (rng_state >> 16) & 0x7fffffffUL;
}

static void insert_n(const char *label, int n, int sorted) {
    void *env = ENV_AVL_OPS.create();
    char key[32];

    for (int i = 0; i < n; i++) {
        /* Fixed-width keys so ordering is purely lexicographic. */
        int k = sorted ? i : (int)(lcg() % (unsigned long)(n * 4));
        snprintf(key, sizeof key, "v%08d", k);
        /* define may report duplicate (0) for random collisions — fine; the
         * invariant checker still runs inside avl_define either way. */
        ENV_AVL_OPS.define(env, key, val_int(i));
    }

    /* Spot-check lookups succeed for a few sorted keys we know were inserted. */
    if (sorted) {
        Value out;
        snprintf(key, sizeof key, "v%08d", n / 2);
        if (!ENV_AVL_OPS.lookup(env, key, &out)) {
            fprintf(stderr, "FAIL: lookup of %s missed\n", key);
            exit(1);
        }
    }
    printf("  %-22s n=%-7d OK\n", label, n);
}

int main(void) {
    printf("AVL invariant stress test (DEBUG_AVL must be defined):\n");
#ifndef DEBUG_AVL
    fprintf(stderr, "WARNING: built WITHOUT -DDEBUG_AVL; invariants NOT checked!\n");
    return 2;
#endif
    /* Sizes are "tens of thousands" (§7.2). Each insert triggers an O(N)
     * invariant sweep, so total work is O(N^2) — deliberately kept modest so
     * the debug run finishes quickly while still exercising many rotations. */
    insert_n("sorted-ascending", 20000, 1);
    insert_n("random-order",     20000, 0);
    insert_n("random-small",      2000, 0);
    insert_n("sorted-small",      2000, 1);
    printf("All AVL invariants held across every insertion.\n");
    return 0;
}
