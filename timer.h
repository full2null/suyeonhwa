/* timer.h — portable monotonic wall-clock in seconds.
 *
 * The spec calls for clock_gettime(CLOCK_MONOTONIC) (§8.3). That is used on
 * POSIX; on Windows/MSVC (where clock_gettime is unavailable) we fall back
 * to QueryPerformanceCounter, which is the equivalent high-resolution
 * monotonic source. Both return seconds as a double. */
#ifndef TIMER_H
#define TIMER_H

#if defined(_WIN32)
#  include <windows.h>
static inline double now_seconds(void) {
    LARGE_INTEGER freq, ctr;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&ctr);
    return (double)ctr.QuadPart / (double)freq.QuadPart;
}
#else
/* Strict -std=c11 hides clock_gettime unless a POSIX level is requested. */
#  ifndef _POSIX_C_SOURCE
#    define _POSIX_C_SOURCE 199309L
#  endif
#  include <time.h>
static inline double now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}
#endif

#endif /* TIMER_H */
