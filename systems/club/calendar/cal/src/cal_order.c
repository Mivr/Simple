#include <string.h>

#include "systems/club/calendar/cal/src/cal_internal.h"

static bool comes_before(const cal_entry_t *a, const cal_entry_t *b) {
    if (a->core.start_utc != b->core.start_utc) return a->core.start_utc < b->core.start_utc;
    return memcmp(a->core.id, b->core.id, sizeof a->core.id) < 0;
}

size_t cal_insert_by_start(const cal_entry_t *x, const cal_entry_t **out, size_t n, size_t cap) {
    size_t at;
    if (n == cap && !comes_before(x, out[n - 1u])) return n;
    at = n < cap ? n++ : n - 1u;
    while (at > 0 && comes_before(x, out[at - 1u])) {
        out[at] = out[at - 1u];
        at--;
    }
    out[at] = x;
    return n;
}
