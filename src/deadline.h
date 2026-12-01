#ifndef HS_DEADLINE_H
#define HS_DEADLINE_H
#include <stdint.h>
#include <limits.h>
#define HS_UNITS UINT64_C(10000000)
/* All times are elapsed QPC ticks relative to the start epoch. Bounds make
 * intermediate products safe. Target rates are integer Hz, not integer ms. */
static inline int hs_valid(uint64_t f, uint32_t hz) {
    return hz >= 1 && hz <= 1000 && f >= hz && f <= INT64_MAX / HS_UNITS;
}
/* Index of first deadline strictly after elapsed, where deadline(n)=ceil(n*f/hz). */
static inline uint64_t hs_next(uint64_t elapsed, uint64_t f, uint32_t hz) {
    return (elapsed / f) * hz + ((elapsed % f) * hz) / f + 1;
}
/* Returns 0 on overflow. n >= 1. */
static inline int hs_deadline(uint64_t n, uint64_t f, uint32_t hz, uint64_t *out) {
    uint64_t whole = n / hz, rem = n % hz;
    uint64_t frac = (rem * f + hz - 1) / hz;
    if (whole > (UINT64_MAX - frac) / f) return 0;
    *out = whole * f + frac;
    return 1;
}
/* Caller passes positive remaining ticks <= f. Round UP, never zero. */
static inline int64_t hs_due(uint64_t remaining, uint64_t f) {
    uint64_t scaled = remaining * HS_UNITS;
    uint64_t units = scaled / f + (scaled % f != 0);
    return -(int64_t)(units ? units : 1);
}
#endif
