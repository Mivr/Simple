#include "systems/club/reservations/resv/tests/rvfx.h"

#include <string.h>

static ev_t *g_log;
static size_t g_log_cap;
static size_t *g_log_n;
static char g_fill[2][RVFX_TEXT_MAX + 1];
static unsigned g_fill_turn;

void rvfx_reset(rvfx_store_t *st) {
    memset(st, 0, sizeof *st);
    g_log = NULL;
    g_log_cap = 0;
    g_log_n = NULL;
}

void rvfx_record(ev_t *log, size_t cap, size_t *n) {
    g_log = log;
    g_log_cap = cap;
    g_log_n = n;
    if (n != NULL) *n = 0;
}

void rvfx_keep_for_log(const ev_t *fact) {
    if (g_log == NULL || g_log_n == NULL || *g_log_n >= g_log_cap) return;
    g_log[(*g_log_n)++] = *fact;
}

const ev_type_t *rvfx_tick_row(void) {
    size_t i;
    for (i = 0; i < club_root_n_types; i++) {
        if (club_root_types[i].id == CLUB_TICK) return &club_root_types[i];
    }
    return NULL;
}

void rvfx_id(uint8_t id[16], unsigned n) {
    static const uint8_t base[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0x4d, 0x2a,
                                     0x9f, 0x15, 0x88, 0x09, 0x4f, 0x3c, 0x00, 0x00};
    memcpy(id, base, 16);
    id[14] = (uint8_t)(n >> 8);
    id[15] = (uint8_t)n;
}

void rvfx_event_id(uint8_t id[16], unsigned n) {
    memset(id, 0, 16);
    id[0] = 0x6f;
    id[6] = 0x4c;
    id[8] = 0x8e;
    id[15] = (uint8_t)n;
}

static ev_t cal_ev(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    size_t i;
    memset(&e, 0, sizeof e);
    for (i = 0; i < cal_n_types; i++) {
        if (cal_types[i].id == type && ev_put(&e, &cal_types[i], payload, n)) return e;
    }
    memset(&e, 0xEE, sizeof e);
    return e;
}

static ev_t g_cal_out[CAL_GAP_REMOVES_MAX];

static unsigned cal_command(cal_slice_t *cal, uint16_t type, const void *payload, size_t n) {
    ev_t cmd = cal_ev(type, payload, n);
    const void *slices[1] = {cal};
    rx_emit_t emit = {g_cal_out, 0, CAL_GAP_REMOVES_MAX};
    unsigned i;
    cal_import_react(slices, &cmd, &emit);
    for (i = 0; i < emit.n && i < CAL_GAP_REMOVES_MAX; i++) cal_fold(cal, &g_cal_out[i]);
    return emit.n;
}

bool rvfx_add_event(rvfx_store_t *st, unsigned n, int64_t start_utc, int64_t end_utc) {
    cal_brand_t b;
    cal_event_core_t c;
    memset(&b, 0, sizeof b);
    b.brand = 1;
    memcpy(b.name, "Invented House", 14);
    if (st->cal.brand[0].brand == 0 && cal_command(&st->cal, CAL_PUT_BRAND, &b, sizeof b) != 1) return false;
    memset(&c, 0, sizeof c);
    rvfx_event_id(c.id, n);
    c.start_utc = start_utc;
    c.end_utc = end_utc;
    c.brand = 1;
    c.status = 1;
    c.kind = 1;
    return cal_command(&st->cal, CAL_PUT_EVENT, &c, sizeof c) == 1 && cal_event(&st->cal, c.id) != NULL;
}

const ev_type_t *rvfx_row(uint16_t type) {
    size_t i;
    for (i = 0; i < resv_n_types; i++) {
        if (resv_types[i].id == type) return &resv_types[i];
    }
    return NULL;
}

ev_t rvfx_ev(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    memset(&e, 0, sizeof e);
    if (!ev_put(&e, rvfx_row(type), payload, n)) memset(&e, 0xEE, sizeof e);
    e.h.corr = 77;
    e.h.mono_ms = 5000;
    return e;
}

core_str_t rvfx_str(const char *text) {
    return (core_str_t){text, strlen(text)};
}

bool rvfx_str_is(core_str_t s, const char *text) {
    return s.len == strlen(text) && (s.len == 0 || memcmp(s.ptr, text, s.len) == 0);
}

const char *rvfx_fill(size_t n, char c) {
    char *buf = g_fill[g_fill_turn++ % 2];
    if (n > RVFX_TEXT_MAX) n = RVFX_TEXT_MAX;
    memset(buf, c, n);
    buf[n] = '\0';
    return buf;
}

static void copy_table(char dst[RESV_TABLE_BYTES], const char *table) {
    size_t n = table == NULL ? 0 : strlen(table);
    memset(dst, 0, RESV_TABLE_BYTES);
    memcpy(dst, table, n < RESV_TABLE_BYTES ? n : RESV_TABLE_BYTES);
}

resv_core_t rvfx_core(unsigned resv, unsigned event, const char *table, uint8_t party, uint16_t arrival) {
    resv_core_t c;
    memset(&c, 0, sizeof c);
    rvfx_id(c.id, resv);
    rvfx_event_id(c.event, event);
    copy_table(c.table, table);
    c.created_utc = RVFX_NOW - 7200;
    c.updated_utc = RVFX_NOW - 3600;
    c.arrival_min = arrival;
    c.party = party;
    c.status = RESV_ACTIVE;
    c.lang[0] = 'e';
    c.lang[1] = 'n';
    return c;
}

static resv_request_t request(unsigned resv, uint8_t kind, uint8_t fields) {
    resv_request_t r;
    memset(&r, 0, sizeof r);
    if (resv != 0) rvfx_id(r.resv, resv);
    r.at_utc = RVFX_NOW;
    r.person = RVFX_PERSON;
    r.kind = kind;
    r.fields = fields;
    return r;
}

resv_request_t rvfx_update(unsigned resv, uint8_t fields, const char *table, uint8_t party, uint16_t arrival) {
    resv_request_t r = request(resv, RESV_UPDATE, fields);
    if ((fields & RESV_F_TABLE) != 0) copy_table(r.table, table);
    if ((fields & RESV_F_PARTY) != 0) r.party = party;
    if ((fields & RESV_F_ARRIVAL) != 0) r.arrival_min = arrival;
    return r;
}

resv_request_t rvfx_cancel(unsigned resv) {
    resv_request_t r = request(resv, RESV_CANCEL, RESV_F_STATUS);
    r.texts = RESV_T_REASON;
    return r;
}

resv_request_t rvfx_reinstate(unsigned resv) {
    return request(resv, RESV_REINSTATE, RESV_F_STATUS);
}

resv_request_t rvfx_book(unsigned event, const char *table, uint8_t party, uint16_t arrival, uint8_t texts) {
    resv_request_t r = request(0, RESV_BOOK, RESV_F_BOOK);
    rvfx_event_id(r.event, event);
    copy_table(r.table, table);
    r.party = party;
    r.arrival_min = arrival;
    r.texts = texts;
    r.lang[0] = 'e';
    r.lang[1] = 'n';
    return r;
}

resv_outcome_t rvfx_outcome(uint32_t change, const char *reason) {
    resv_outcome_t o;
    memset(&o, 0, sizeof o);
    o.change = change;
    if (reason != NULL) memcpy(o.reason, reason, strlen(reason) < sizeof o.reason ? strlen(reason) : sizeof o.reason);
    return o;
}

textparts_part_t rvfx_part(const uint8_t owner[16], uint8_t field, const char *text, size_t part) {
    textparts_part_t p;
    memset(&p, 0, sizeof p);
    if (!textparts_make(rvfx_str(text), part, &p)) memset(&p, 0xEE, sizeof p);
    memcpy(p.owner, owner, 16);
    p.field = field;
    return p;
}

bool rvfx_zero(const void *bytes, size_t n) {
    const uint8_t *b = bytes;
    size_t i;
    for (i = 0; i < n; i++) {
        if (b[i] != 0) return false;
    }
    return true;
}

bool rvfx_add_draft_event(rvfx_store_t *st, unsigned n) {
    cal_event_text_t name;
    memset(&name, 0, sizeof name);
    rvfx_event_id(name.id, n);
    memcpy(name.text, "Invented Draft", 14);
    return cal_command(&st->cal, CAL_PUT_NAME, &name, sizeof name) == 1 && cal_event(&st->cal, name.id) != NULL;
}
