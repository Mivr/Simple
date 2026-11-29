#include "systems/club/staff/shifts/tests/sfx.h"

#include <string.h>

enum { CAL_EMITS = 8, BRAND = 1, EVENT_MARK = 0xE7, SERIES_MARK = 0x5E };

void sfx_reset(sfx_world_t *w) {
    memset(w, 0, sizeof *w);
}

static void numbered_id(uint8_t id[CLUB_ID_BYTES], uint8_t mark, unsigned n) {
    memset(id, 0, CLUB_ID_BYTES);
    id[0] = mark;
    id[14] = (uint8_t)(n >> 8);
    id[15] = (uint8_t)n;
}

void sfx_event_id(uint8_t id[CLUB_ID_BYTES], unsigned n) {
    numbered_id(id, EVENT_MARK, n);
}

void sfx_series_id(uint8_t id[CLUB_ID_BYTES], unsigned n) {
    numbered_id(id, SERIES_MARK, n);
}

static const ev_type_t *row_in(const ev_type_t *rows, size_t n, uint16_t type) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (rows[i].id == type) return &rows[i];
    }
    return NULL;
}

static const ev_type_t *any_row(uint16_t type) {
    const ev_type_t *t = row_in(shifts_types, shifts_n_types, type);
    if (t == NULL) t = row_in(cal_types, cal_n_types, type);
    if (t == NULL) t = row_in(club_root_types, club_root_n_types, type);
    if (t == NULL) t = people_type(type);
    return t;
}

ev_t sfx_ev(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    memset(&e, 0, sizeof e);
    if (!ev_put(&e, any_row(type), payload, n)) memset(&e, 0xEE, sizeof e);
    e.h.corr = 7;
    e.h.mono_ms = 900;
    return e;
}

static ev_t g_cal_out[CAL_EMITS];

static unsigned run_calendar(sfx_world_t *w, uint16_t type, const void *payload, size_t n) {
    ev_t cmd = sfx_ev(type, payload, n);
    const void *slices[1] = {&w->cal};
    rx_emit_t emit = {g_cal_out, 0, CAL_EMITS};
    unsigned i;
    cal_import_react(slices, &cmd, &emit);
    for (i = 0; i < emit.n && i < CAL_EMITS; i++) cal_fold(&w->cal, &g_cal_out[i]);
    return emit.n;
}

static bool brand_ready(sfx_world_t *w) {
    cal_brand_t b;
    memset(&b, 0, sizeof b);
    b.brand = BRAND;
    memcpy(b.name, "Invented House", 14);
    return run_calendar(w, CAL_PUT_BRAND, &b, sizeof b) <= 1;
}

bool sfx_calendar_event(sfx_world_t *w, unsigned event, int64_t start_utc, int64_t end_utc) {
    cal_event_core_t c;
    if (!brand_ready(w)) return false;
    memset(&c, 0, sizeof c);
    sfx_event_id(c.id, event);
    c.start_utc = start_utc;
    c.end_utc = end_utc;
    c.brand = BRAND;
    c.status = 1;
    c.kind = 1;
    return run_calendar(w, CAL_PUT_EVENT, &c, sizeof c) == 1 && w->cal.n_rejected == 0;
}

bool sfx_calendar_series(sfx_world_t *w, unsigned series, const char *name) {
    cal_series_t x;
    size_t len = strlen(name);
    memset(&x, 0, sizeof x);
    sfx_series_id(x.id, series);
    memcpy(x.name, name, len < sizeof x.name ? len : sizeof x.name);
    return run_calendar(w, CAL_PUT_SERIES, &x, sizeof x) == 1 && w->cal.n_rejected == 0;
}

bool sfx_calendar_link(sfx_world_t *w, unsigned event, unsigned series) {
    cal_event_series_t x;
    sfx_event_id(x.id, event);
    if (series == 0) {
        memset(x.series, 0, sizeof x.series);
    } else {
        sfx_series_id(x.series, series);
    }
    return run_calendar(w, CAL_PUT_EVENT_SERIES, &x, sizeof x) == 1 && w->cal.n_rejected == 0;
}

bool sfx_calendar_drop(sfx_world_t *w, unsigned event) {
    cal_event_id_t x;
    sfx_event_id(x.id, event);
    return run_calendar(w, CAL_DROP_EVENT, &x, sizeof x) == 1;
}

bool sfx_calendar_drop_series(sfx_world_t *w, unsigned series) {
    cal_series_id_t x;
    sfx_series_id(x.id, series);
    return run_calendar(w, CAL_DROP_SERIES, &x, sizeof x) == 1;
}

bool sfx_calendar_draft(sfx_world_t *w, unsigned event, const char *name) {
    cal_event_text_t x;
    size_t len = strlen(name);
    memset(&x, 0, sizeof x);
    sfx_event_id(x.id, event);
    memcpy(x.text, name, len < sizeof x.text ? len : sizeof x.text);
    return run_calendar(w, CAL_PUT_NAME, &x, sizeof x) == 1 && w->cal.n_rejected == 0;
}

static unsigned run_people(sfx_world_t *w, const ev_t *cmd, ev_t *out) {
    const void *slices[1] = {&w->people};
    rx_emit_t emit = {out, 0, PEOPLE_MAX_EMIT};
    unsigned i;
    people_react(slices, cmd, &emit);
    for (i = 0; i < emit.n && i < PEOPLE_MAX_EMIT; i++) people_fold(&w->people, &out[i]);
    return emit.n;
}

uint32_t sfx_person(sfx_world_t *w, const char *name, const char *email) {
    ev_t cmd, out[PEOPLE_MAX_EMIT];
    people_text_t added;
    if (!people_make_add(&cmd, core_str_from_cstr(email), core_str_from_cstr(name))) return 0;
    if (run_people(w, &cmd, out) == 0 || out[0].h.type != PEOPLE_ADDED) return 0;
    if (!ev_get(&out[0], people_type(PEOPLE_ADDED), &added, sizeof added)) return 0;
    return added.person;
}

bool sfx_person_removed(sfx_world_t *w, uint32_t person) {
    ev_t cmd, out[PEOPLE_MAX_EMIT];
    if (!people_make_remove(&cmd, person)) return false;
    return run_people(w, &cmd, out) == 1 && out[0].h.type == PEOPLE_REMOVED;
}

static void keep_facts(sfx_world_t *w, const rx_emit_t *emit) {
    unsigned i;
    w->n_facts = emit->n;
    for (i = 0; i < emit->n && i < emit->cap; i++) {
        shifts_fold(&w->staff, &w->facts[i]);
        if (w->n_log < SFX_LOG_CAP) w->log[w->n_log++] = w->facts[i];
    }
}

unsigned sfx_run(sfx_world_t *w, const ev_t *cmd) {
    const void *slices[3] = {&w->staff, &w->cal, &w->people};
    rx_emit_t emit = {w->facts, 0, 2};
    memset(w->facts, 0, sizeof w->facts);
    shifts_react(slices, cmd, &emit);
    keep_facts(w, &emit);
    return emit.n;
}

unsigned sfx_send(sfx_world_t *w, uint16_t type, const void *payload, size_t n) {
    ev_t cmd = sfx_ev(type, payload, n);
    return sfx_run(w, &cmd);
}

unsigned sfx_react_only(const sfx_world_t *w, uint16_t type, const void *payload, size_t n, ev_t *out) {
    ev_t cmd = sfx_ev(type, payload, n);
    const void *slices[3] = {&w->staff, &w->cal, &w->people};
    rx_emit_t emit = {out, 0, 2};
    shifts_react(slices, &cmd, &emit);
    return emit.n;
}

unsigned sfx_tick(sfx_world_t *w, int64_t now_utc) {
    club_tick_t t = {now_utc, 1000};
    ev_t cmd = sfx_ev(CLUB_TICK, &t, sizeof t);
    const void *slices[2] = {&w->staff, &w->cal};
    rx_emit_t emit = {w->facts, 0, SHIFTS_FREEZE_PER_TICK};
    memset(w->facts, 0, sizeof w->facts);
    shifts_freeze_react(slices, &cmd, &emit);
    keep_facts(w, &emit);
    return emit.n;
}

void sfx_fold(shifts_slice_t *s, uint16_t type, const void *payload, size_t n) {
    ev_t e = sfx_ev(type, payload, n);
    shifts_fold(s, &e);
}

bool sfx_rejection(const sfx_world_t *w, shifts_rejected_t *out) {
    if (w->n_facts == 0) return false;
    return ev_get(&w->facts[0], any_row(SHIFTS_REJECTED), out, sizeof *out);
}

uint8_t sfx_reason(const sfx_world_t *w) {
    shifts_rejected_t r;
    return sfx_rejection(w, &r) ? r.reason : 0;
}

uint16_t sfx_fact_type(const sfx_world_t *w, unsigned i) {
    return i < w->n_facts ? w->facts[i].h.type : 0;
}
