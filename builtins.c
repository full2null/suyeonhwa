/* builtins.c — println / readln + benchmark timing markers (§1.2, §8.3). */
#include "builtins.h"
#include "util.h"
#include "timer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Timestamps captured by __bench_start / __bench_stop (negative = unset). */
static double s_bench_start = -1.0;
static double s_bench_stop  = -1.0;

void bench_mark_reset(void) { s_bench_start = -1.0; s_bench_stop = -1.0; }

double bench_mark_elapsed(void) {
    if (s_bench_start < 0.0 || s_bench_stop < 0.0) return -1.0;
    return s_bench_stop - s_bench_start;
}

void value_print(Value v) {
    switch (v.type) {
        case VAL_INT:    printf("%ld", v.as.i); break;
        case VAL_STRING: printf("%s", v.as.s); break;
        case VAL_BOOL:   printf("%s", v.as.b ? "true" : "false"); break;
    }
}

int builtin_is(const char *name) {
    return strcmp(name, "println") == 0 || strcmp(name, "readln") == 0
        || strcmp(name, "__bench_start") == 0
        || strcmp(name, "__bench_stop") == 0;
}

Value builtin_call(const char *name, Value *args, int argc) {
    /* Timing markers: record a monotonic timestamp, take no argument, and
     * return a discardable Int. now_seconds() is read as late/early as
     * possible so the bracketed region is exactly the code between them. */
    if (strcmp(name, "__bench_start") == 0) { (void)args; (void)argc; s_bench_start = now_seconds(); return val_int(0); }
    if (strcmp(name, "__bench_stop")  == 0) { (void)args; (void)argc; s_bench_stop  = now_seconds(); return val_int(0); }
    if (strcmp(name, "println") == 0) {
        if (argc != 1) {
            fprintf(stderr, "Runtime error: println expects 1 argument, got %d\n", argc);
            exit(1);
        }
        value_print(args[0]);
        printf("\n");
        return val_int(0);   /* nominal Int return; discardable */
    }
    if (strcmp(name, "readln") == 0) {
        if (argc != 0) {
            fprintf(stderr, "Runtime error: readln expects 0 arguments, got %d\n", argc);
            exit(1);
        }
        /* Read one line from stdin (no newline). Returns "" on EOF. */
        size_t cap = 128, len = 0;
        char *buf = (char *)malloc(cap);
        int c;
        while ((c = getchar()) != EOF && c != '\n') {
            if (len + 1 >= cap) { cap *= 2; buf = (char *)realloc(buf, cap); }
            buf[len++] = (char)c;
        }
        buf[len] = '\0';
        return val_str(buf);
    }
    fprintf(stderr, "Runtime error: unknown builtin '%s'\n", name);
    exit(1);
}
