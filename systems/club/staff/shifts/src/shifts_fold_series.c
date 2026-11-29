#include <string.h>

#include "systems/club/staff/shifts/src/shifts_internal.h"

bool shifts_staging_matches(const shifts_staging_t *g, const shifts_commit_t *c) {
    uint16_t all = (uint16_t)((1u << c->total) - 1u);
    if (memcmp(g->series, c->series, CLUB_ID_BYTES) != 0 || g->total != c->total) return false;
    return (g->have & all) == all;
}

unsigned shifts_staged_heads(const shifts_staging_t *g, uint8_t total) {
    unsigned heads = 0, i;
    for (i = 0; i < total; i++) heads += g->line[i].count;
    return heads;
}

static void clear_series(shifts_slice_t *s, const uint8_t series[CLUB_ID_BYTES]) {
    uint32_t at = shifts_series_at(s, series);
    if (at == SHIFTS_NOT_FOUND) return;
    memset(&s->series[at], 0, sizeof s->series[at]);
    shifts_count_down(&s->n_series);
}

static uint32_t series_slot(shifts_slice_t *s, const shifts_commit_t *c) {
    uint32_t at = shifts_series_at(s, c->series);
    if (at != SHIFTS_NOT_FOUND) return at;
    at = shifts_free_series(s);
    if (at == SHIFTS_NOT_FOUND) return at;
    memset(&s->series[at], 0, sizeof s->series[at]);
    s->series[at].since_utc = c->since_utc;
    shifts_count_up(&s->n_series);
    return at;
}

static void write_series(shifts_series_t *x, const shifts_staging_t *g, const shifts_commit_t *c, unsigned heads) {
    int64_t since = x->since_utc;
    memset(x, 0, sizeof *x);
    memcpy(x->series, c->series, CLUB_ID_BYTES);
    x->since_utc = since;
    x->n_lines = c->total;
    x->n_heads = (uint8_t)heads;
    memcpy(x->line, g->line, sizeof x->line[0] * c->total);
}

void shifts_fold_defaults(shifts_slice_t *s, const ev_t *e) {
    shifts_commit_t c;
    unsigned heads;
    uint32_t at;
    if (!ev_get(e, shifts_row_of(SHIFTS_DEFAULTS_SET), &c, sizeof c)) return;
    if (c.total == 0) {
        clear_series(s, c.series);
        return;
    }
    heads = c.total <= SHIFTS_LINES_CAP ? shifts_staged_heads(&s->staging, c.total) : 0;
    if (heads == 0 || heads > SHIFTS_DEFAULT_SHIFTS_CAP || !shifts_staging_matches(&s->staging, &c)) {
        shifts_count_unapplied(s);
        return;
    }
    at = series_slot(s, &c);
    if (at == SHIFTS_NOT_FOUND) {
        shifts_count_unapplied(s);
        return;
    }
    write_series(&s->series[at], &s->staging, &c, heads);
}
