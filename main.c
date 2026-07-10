/* main.c — driver: read a .L file, pick an environment backend, run it (§8.4).
 *
 * Usage:
 *   L <file.L> <list|hash|bst|avl> [--bench] [--repeat N]
 *
 *   --bench     : benchmark mode. One warm-up run (its output is shown), then
 *                 stdout is muted and the program is run N more times. Prints
 *                 one CSV line to stderr:
 *                     label,repeat,min,median,max,stddev   (seconds)
 *                 If the program calls __bench_start()/__bench_stop(), only the
 *                 bracketed region is timed (isolating e.g. the lookup loop
 *                 from the build); otherwise the whole run_program is timed.
 *   --repeat N  : number of timed runs (default 1). The bench runner takes the
 *                 median as the representative value and uses min/max/stddev to
 *                 report measurement stability. */
#include "builtins.h"
#include "environment.h"
#include "evaluator.h"
#include "lexer.h"
#include "parser.h"
#include "timer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open '%s'\n", path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)n + 1);
    size_t rd = fread(buf, 1, (size_t)n, f);
    buf[rd] = '\0';
    fclose(f);
    return buf;
}

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x < y) ? -1 : (x > y) ? 1 : 0;
}

/* Redirect stdout to the null device (used to silence timed re-runs). */
static void mute_stdout(void) {
#if defined(_WIN32)
    freopen("NUL", "w", stdout);
#else
    freopen("/dev/null", "w", stdout);
#endif
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s <file.L> <list|hash|bst|avl> [--bench] [--repeat N]\n", argv[0]);
        return 1;
    }
    const char *path = argv[1];
    const char *env_name = argv[2];

    int bench = 0, repeat = 1;
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--bench") == 0) bench = 1;
        else if (strcmp(argv[i], "--repeat") == 0 && i + 1 < argc) repeat = atoi(argv[++i]);
        else { fprintf(stderr, "unknown option '%s'\n", argv[i]); return 1; }
    }

    const EnvOps *ops = env_ops_by_name(env_name);
    if (!ops) {
        fprintf(stderr, "unknown environment '%s' (use list|hash|bst|avl)\n", env_name);
        return 1;
    }

    char *src = read_file(path);

    if (!bench) {
        /* Normal run: lex/parse once, execute once, show output. */
        int count;
        Token *toks = lex(src, &count);
        Program *prog = parse(toks, count);
        run_program(prog, ops);
        return 0;
    }

    /* Benchmark mode: measure the full pipeline per run. Re-lex/re-parse each
     * time so the environment starts empty; timing captures define+lookup
     * work in the environment (the interpreter body is identical across
     * backends, so differences isolate the data structure). §8.
     * One warm-up run precedes the measured runs. */
    double *times = (double *)malloc((size_t)repeat * sizeof(double));

    /* warm-up (also the only run whose output is shown) */
    {
        int count; Token *toks = lex(src, &count);
        Program *prog = parse(toks, count);
        run_program(prog, ops);
    }
    mute_stdout();  /* silence subsequent runs: no I/O in the timed loop */

    for (int r = 0; r < repeat; r++) {
        int count; Token *toks = lex(src, &count);
        Program *prog = parse(toks, count);
        bench_mark_reset();
        double t0 = now_seconds();
        run_program(prog, ops);
        double t1 = now_seconds();
        /* Prefer the marker-bracketed region (isolates the measured phase,
         * e.g. the lookup loop only). Fall back to whole-program time if the
         * program placed no markers. */
        double marked = bench_mark_elapsed();
        times[r] = (marked >= 0.0) ? marked : (t1 - t0);
    }

    qsort(times, (size_t)repeat, sizeof(double), cmp_double);
    double vmin    = times[0];
    double median  = times[repeat / 2];
    double vmax    = times[repeat - 1];

    /* Sample standard deviation (dispersion / stability of the measurement). */
    double mean = 0.0;
    for (int r = 0; r < repeat; r++) mean += times[r];
    mean /= (double)repeat;
    double var = 0.0;
    for (int r = 0; r < repeat; r++) { double d = times[r] - mean; var += d * d; }
    double stddev = (repeat > 1) ? sqrt(var / (double)(repeat - 1)) : 0.0;

    /* CSV-friendly: env,repeat,min,median,max,stddev (seconds) -> stderr so it
     * survives the muted stdout. The bench runner parses this. */
    fprintf(stderr, "%s,%d,%.9f,%.9f,%.9f,%.9f\n",
            ops->label, repeat, vmin, median, vmax, stddev);
    return 0;
}
