#include <string.h>

#include "systems/club/staff/shifts/tests/sfx.h"

shifts_position_t sfx_position(uint8_t id, const char *name, int32_t pay_cents) {
    shifts_position_t p;
    size_t len = strlen(name);
    memset(&p, 0, sizeof p);
    p.id = id;
    p.pay_cents = pay_cents;
    memcpy(p.name, name, len < sizeof p.name ? len : sizeof p.name);
    return p;
}

shifts_line_t sfx_line(uint8_t position, uint8_t count, int16_t start_offset, int16_t end_offset) {
    shifts_line_t l = {position, count, start_offset, end_offset};
    return l;
}

shifts_put_t sfx_put(unsigned event, uint8_t position, uint8_t slot, uint32_t person) {
    shifts_put_t p;
    memset(&p, 0, sizeof p);
    sfx_event_id(p.event, event);
    p.position = position;
    p.slot = slot;
    p.person = person;
    return p;
}

shifts_put_t sfx_put_times(unsigned event, uint8_t position, uint8_t slot, uint32_t person, int16_t start, int16_t end) {
    shifts_put_t p = sfx_put(event, position, slot, person);
    p.fix = SHIFTS_FIX_TIMES;
    p.start_offset = start;
    p.end_offset = end;
    return p;
}

shifts_put_t sfx_put_pay(unsigned event, uint8_t position, uint8_t slot, uint32_t person, int32_t pay_cents) {
    shifts_put_t p = sfx_put(event, position, slot, person);
    p.fix = SHIFTS_FIX_PAY;
    p.pay_cents = pay_cents;
    return p;
}

shifts_key_t sfx_key(unsigned event, uint8_t position, uint8_t slot) {
    shifts_key_t k;
    memset(&k, 0, sizeof k);
    sfx_event_id(k.event, event);
    k.position = position;
    k.slot = slot;
    return k;
}

shifts_note_t sfx_note(unsigned event, uint8_t position, uint8_t slot, const char *text) {
    shifts_note_t n;
    size_t len = strlen(text);
    memset(&n, 0, sizeof n);
    sfx_event_id(n.event, event);
    n.position = position;
    n.slot = slot;
    memcpy(n.text, text, len < sizeof n.text ? len : sizeof n.text);
    return n;
}

shifts_stage_t sfx_stage(unsigned series, uint8_t first, uint8_t total, const shifts_line_t *lines, uint8_t n) {
    shifts_stage_t st;
    unsigned i;
    memset(&st, 0, sizeof st);
    sfx_series_id(st.series, series);
    st.first = first;
    st.n = n;
    st.total = total;
    for (i = 0; i < n && i < SHIFTS_STAGE_LINES; i++) st.line[i] = lines[i];
    return st;
}

shifts_commit_t sfx_commit(unsigned series, uint8_t total, int64_t since_utc) {
    shifts_commit_t c;
    memset(&c, 0, sizeof c);
    sfx_series_id(c.series, series);
    c.total = total;
    c.since_utc = since_utc;
    return c;
}

bool sfx_positions(sfx_world_t *w) {
    shifts_position_t p[4];
    unsigned i, n = 0;
    p[0] = sfx_position(0, "barman", 7000);
    p[1] = sfx_position(0, "host", 6500);
    p[2] = sfx_position(0, "door", 6000);
    p[3] = sfx_position(0, "dj", SHIFTS_NO_PAY);
    for (i = 0; i < 4; i++) n += sfx_send(w, SHIFTS_PUT_POSITION, &p[i], sizeof p[i]);
    return n == 4 && w->staff.n_rejected == 0;
}

unsigned sfx_defaults(sfx_world_t *w, unsigned series, const shifts_line_t *lines, uint8_t n, int64_t since_utc) {
    shifts_commit_t c = sfx_commit(series, n, since_utc);
    unsigned facts = 0;
    uint8_t first;
    for (first = 0; first < n; first = (uint8_t)(first + SHIFTS_STAGE_LINES)) {
        uint8_t part = (uint8_t)(n - first < SHIFTS_STAGE_LINES ? n - first : SHIFTS_STAGE_LINES);
        shifts_stage_t st = sfx_stage(series, first, n, lines + first, part);
        facts += sfx_send(w, SHIFTS_STAGE_DEFAULTS, &st, sizeof st);
    }
    return facts + sfx_send(w, SHIFTS_COMMIT_DEFAULTS, &c, sizeof c);
}

unsigned sfx_assign(sfx_world_t *w, unsigned event, uint8_t position, uint8_t slot, uint32_t person) {
    shifts_put_t p = sfx_put(event, position, slot, person);
    return sfx_send(w, SHIFTS_ASSIGN, &p, sizeof p);
}

unsigned sfx_add(sfx_world_t *w, unsigned event, uint8_t position, uint32_t person) {
    shifts_put_t p = sfx_put(event, position, 0, person);
    return sfx_send(w, SHIFTS_ADD, &p, sizeof p);
}

unsigned sfx_unassign(sfx_world_t *w, unsigned event, uint8_t position, uint8_t slot) {
    shifts_key_t k = sfx_key(event, position, slot);
    return sfx_send(w, SHIFTS_UNASSIGN, &k, sizeof k);
}

unsigned sfx_remove(sfx_world_t *w, unsigned event, uint8_t position, uint8_t slot) {
    shifts_key_t k = sfx_key(event, position, slot);
    return sfx_send(w, SHIFTS_REMOVE, &k, sizeof k);
}

bool sfx_event(const sfx_world_t *w, unsigned event, shifts_event_t *out) {
    uint8_t id[CLUB_ID_BYTES];
    sfx_event_id(id, event);
    return shifts_event(&w->staff, &w->cal, id, out);
}

size_t sfx_view(const sfx_world_t *w, unsigned event, shifts_shift_t *out, size_t cap) {
    shifts_event_t ev;
    if (!sfx_event(w, event, &ev)) return 0;
    return shifts_view(&w->staff, &ev, out, cap);
}

static shifts_shift_t g_view[SHIFTS_PER_EVENT];

uint32_t sfx_person_on(const sfx_world_t *w, unsigned event, uint8_t position, uint8_t slot) {
    size_t n = sfx_view(w, event, g_view, SHIFTS_PER_EVENT), i;
    for (i = 0; i < n; i++) {
        if (g_view[i].position == position && g_view[i].slot == slot) return g_view[i].person;
    }
    return UINT32_MAX;
}

const shifts_entry_t *sfx_entry(const shifts_slice_t *s, unsigned event) {
    uint8_t id[CLUB_ID_BYTES];
    unsigned i;
    sfx_event_id(id, event);
    for (i = 0; i < SHIFTS_EVENTS_CAP; i++) {
        if (s->event[i].state != SHIFTS_ENTRY_FREE && memcmp(s->event[i].id, id, CLUB_ID_BYTES) == 0)
            return &s->event[i];
    }
    return NULL;
}

void sfx_replay(const sfx_world_t *w, shifts_slice_t *out) {
    unsigned i;
    memset(out, 0, sizeof *out);
    for (i = 0; i < w->n_log; i++) shifts_fold(out, &w->log[i]);
}
