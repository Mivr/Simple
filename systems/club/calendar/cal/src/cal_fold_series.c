#include <string.h>

#include "systems/club/calendar/cal/src/cal_internal.h"

static cal_series_t *series_or_free(cal_slice_t *s, const uint8_t *id) {
    uint32_t at = cal_find_series(s, id), i;
    if (at != CAL_SERIES_NOT_FOUND) return &s->series[at];
    for (i = 0; i < CAL_SERIES_CAP; i++) {
        if (!cal_id_is_zero(s->series[i].id)) continue;
        s->n_series++;
        return &s->series[i];
    }
    return NULL;
}

void cal_fold_series_set(cal_slice_t *s, const ev_t *e) {
    cal_series_t p;
    cal_series_t *x;
    if (!ev_get(e, cal_row(CAL_SERIES_SET), &p, sizeof p)) return;
    x = cal_id_is_zero(p.id) ? NULL : series_or_free(s, p.id);
    if (x == NULL) {
        cal_count_unapplied(s);
        return;
    }
    memcpy(x, &p, sizeof p);
}

void cal_fold_series_removed(cal_slice_t *s, const ev_t *e) {
    cal_series_id_t r;
    uint32_t at;
    if (!ev_get(e, cal_row(CAL_SERIES_REMOVED), &r, sizeof r)) return;
    at = cal_find_series(s, r.id);
    if (at == CAL_SERIES_NOT_FOUND) return;
    memset(&s->series[at], 0, sizeof s->series[at]);
    if (s->n_series > 0) s->n_series--;
}
