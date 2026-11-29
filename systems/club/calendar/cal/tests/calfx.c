#include <string.h>

#include "systems/club/calendar/cal/cal.h"

static const uint16_t g_commands[] = {CAL_PUT_EVENT, CAL_PUT_NAME, CAL_PUT_SLUG, CAL_PUT_BRAND, CAL_DROP_EVENT};
static const uint16_t g_facts[] = {CAL_EVENT_SET,     CAL_EVENT_NAMED,   CAL_EVENT_SLUGGED,
                                   CAL_BRAND_SET,     CAL_EVENT_REMOVED, CAL_REJECTED};
static const uint8_t g_reads[] = {0};
static const rx_fold_desc_t g_folds[] = {{0, g_facts, 6, cal_fold, "cal"}};
static const rx_reactor_desc_t g_reactors[] = {
    {g_commands, 5, g_reads, 1, g_facts, 6, 1, 1, cal_import_react, "cal_import"}};
static const rx_wiring_t g_wiring = {NULL, 0, g_folds, 1, g_reactors, 1, 1};

rx_wiring_t cfx_wiring(void) {
    rx_wiring_t w = g_wiring;
    w.types = cal_types;
    w.n_types = (uint16_t)cal_n_types;
    return w;
}

const ev_type_t *cfx_row(uint16_t id) {
    size_t i;
    for (i = 0; i < cal_n_types; i++) {
        if (cal_types[i].id == id) return &cal_types[i];
    }
    return NULL;
}

void cfx_id(uint8_t *id, unsigned n) {
    memset(id, 0, 16);
    id[0] = 0xC0;
    id[14] = (uint8_t)(n >> 8);
    id[15] = (uint8_t)n;
}

static void copy_text(char *dst, size_t cap, const char *src) {
    size_t n = strlen(src);
    memset(dst, 0, cap);
    memcpy(dst, src, n < cap ? n : cap);
}

cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand) {
    cal_event_core_t c;
    memset(&c, 0, sizeof c);
    cfx_id(c.id, n);
    c.start_utc = start;
    c.end_utc = end;
    c.brand = brand;
    c.status = 1;
    c.kind = 1;
    return c;
}

cal_event_text_t cfx_text(unsigned n, const char *text) {
    cal_event_text_t t;
    cfx_id(t.id, n);
    copy_text(t.text, sizeof t.text, text);
    return t;
}

cal_brand_t cfx_brand(uint8_t brand, const char *name, const char *url) {
    cal_brand_t b;
    memset(&b, 0, sizeof b);
    b.brand = brand;
    copy_text(b.name, sizeof b.name, name);
    copy_text(b.url_base, sizeof b.url_base, url);
    return b;
}

ev_t cfx_ev(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    memset(&e, 0, sizeof e);
    if (!ev_put(&e, cfx_row(type), payload, n)) memset(&e, 0xEE, sizeof e);
    return e;
}

unsigned cfx_react(const cal_slice_t *s, const ev_t *cmd, ev_t *out, uint8_t cap) {
    const void *slices[1];
    rx_emit_t emit;
    slices[0] = s;
    emit.ev = out;
    emit.n = 0;
    emit.cap = cap;
    cal_import_react(slices, cmd, &emit);
    return emit.n;
}

unsigned cfx_import(cal_slice_t *s, const ev_t *cmd, ev_t *out) {
    unsigned n = cfx_react(s, cmd, out, 1), i;
    for (i = 0; i < n && i < 1; i++) cal_fold(s, &out[i]);
    return n;
}

uint8_t cfx_reason(const ev_t *e) {
    cal_rejected_t r;
    if (!ev_get(e, cfx_row(CAL_REJECTED), &r, sizeof r)) return 0xFF;
    return r.reason;
}

void cfx_set_brand(cal_slice_t *s, uint8_t brand) {
    cal_brand_t b = cfx_brand(brand, "Invented Brand", "https://events.example/e/");
    ev_t e = cfx_ev(CAL_BRAND_SET, &b, sizeof b);
    cal_fold(s, &e);
}

void cfx_set_event(cal_slice_t *s, const cal_event_core_t *c) {
    ev_t e = cfx_ev(CAL_EVENT_SET, c, sizeof *c);
    cal_fold(s, &e);
}

const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n) {
    uint8_t id[16];
    unsigned i;
    cfx_id(id, n);
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        if (s->ev[i].used && memcmp(s->ev[i].core.id, id, 16) == 0) return &s->ev[i];
    }
    return NULL;
}
