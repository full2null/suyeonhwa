/* util.h — tiny shared helpers (portable string dup). */
#ifndef UTIL_H
#define UTIL_H

#include <stdlib.h>
#include <string.h>

/* Portable strdup (POSIX strdup / MSVC _strdup are non-standard names).
 * Aborts on OOM to keep call sites clean; memory is never freed (§6). */
static inline char *dup_str(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = (char *)malloc(n);
    if (!p) { abort(); }
    memcpy(p, s, n);
    return p;
}

#endif /* UTIL_H */
