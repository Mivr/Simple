#include "systems/club/feedback/requests/tests/reqfx.h"

#include <string.h>

static ev_t g_facts[RX_MAX_EMIT];
static unsigned g_n_facts;
static ev_t *g_log;
static size_t g_log_cap;
static size_t *g_log_n;
static char g_fill[2][RFX_TEXT_MAX + 1];
static unsigned g_fill_turn;

ev_t rfx_ev(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    memset(&e, 0, sizeof e);
    if (!ev_put(&e, requests_row(type), payload, n)) memset(&e, 0xEE, sizeof e);
    return e;
}

requests_open_t rfx_open(uint32_t author, uint8_t kind, uint16_t title_len, uint16_t body_len) {
    requests_open_t o;
    memset(&o, 0, sizeof o);
    o.at = RFX_NOW;
    o.author = author;
    o.kind = kind;
    o.title_len = title_len;
    o.body_len = body_len;
    return o;
}

requests_edit_t rfx_edit(uint32_t request, uint32_t by, uint8_t edits, uint16_t title_len, uint16_t body_len) {
    requests_edit_t d;
    memset(&d, 0, sizeof d);
    d.at = RFX_NOW + 60;
    d.request = request;
    d.by = by;
    d.edits = edits;
    d.title_len = title_len;
    d.body_len = body_len;
    return d;
}

requests_status_t rfx_status(uint32_t request, uint32_t by, uint8_t status, uint32_t duplicate_of) {
    requests_status_t x;
    memset(&x, 0, sizeof x);
    x.at = RFX_NOW + 120;
    x.request = request;
    x.by = by;
    x.status = status;
    x.duplicate_of = duplicate_of;
    return x;
}

requests_comment_t rfx_comment(uint32_t request, uint32_t author, uint16_t len) {
    requests_comment_t c;
    memset(&c, 0, sizeof c);
    c.at = RFX_NOW + 180;
    c.request = request;
    c.author = author;
    c.len = len;
    return c;
}

core_str_t rfx_str(const char *text) {
    return (core_str_t){text, strlen(text)};
}

bool rfx_str_is(core_str_t s, const char *text) {
    return s.len == strlen(text) && (s.len == 0 || memcmp(s.ptr, text, s.len) == 0);
}

textparts_part_t rfx_part(uint8_t field, uint32_t owner, const char *text, size_t part) {
    textparts_part_t p;
    memset(&p, 0, sizeof p);
    if (!textparts_make(rfx_str(text), part, &p)) memset(&p, 0xEE, sizeof p);
    club_id_from_u32(p.owner, owner);
    p.field = field;
    return p;
}

const char *rfx_fill(size_t n, char c) {
    size_t len = n < RFX_TEXT_MAX ? n : RFX_TEXT_MAX;
    char *buf = g_fill[g_fill_turn];
    g_fill_turn ^= 1u;
    memset(buf, c, len);
    buf[len] = '\0';
    return buf;
}

void rfx_reset(rfx_store_t *st) {
    memset(st, 0, sizeof *st);
}

void rfx_record(ev_t *log, size_t cap, size_t *n) {
    g_log = log;
    g_log_cap = cap;
    g_log_n = n;
    if (n != NULL) *n = 0;
}

unsigned rfx_react(const rfx_store_t *st, const ev_t *cmd, ev_t *out, uint8_t cap) {
    const void *slices[4];
    rx_emit_t emit;
    slices[0] = &st->list;
    slices[1] = &st->bodies;
    slices[2] = &st->comments;
    slices[3] = &st->history;
    emit.ev = out;
    emit.n = 0;
    emit.cap = cap;
    requests_react(slices, cmd, &emit);
    return emit.n;
}

void rfx_fold(rfx_store_t *st, const ev_t *fact) {
    requests_fold_list(&st->list, fact);
    requests_fold_bodies(&st->bodies, fact);
    requests_fold_comments(&st->comments, fact);
    requests_fold_history(&st->history, fact);
}

static void keep_in_log(const ev_t *fact) {
    if (g_log == NULL || g_log_n == NULL || *g_log_n >= g_log_cap) return;
    g_log[(*g_log_n)++] = *fact;
}

const ev_t *rfx_run(rfx_store_t *st, const ev_t *cmd) {
    unsigned i;
    memset(g_facts, 0, sizeof g_facts);
    g_n_facts = rfx_react(st, cmd, g_facts, RX_MAX_EMIT);
    for (i = 0; i < g_n_facts && i < RX_MAX_EMIT; i++) {
        rfx_fold(st, &g_facts[i]);
        keep_in_log(&g_facts[i]);
    }
    return g_facts;
}

unsigned rfx_last_count(void) {
    return g_n_facts;
}

requests_rejected_t rfx_rejected(const ev_t *fact) {
    requests_rejected_t r;
    memset(&r, 0xEE, sizeof r);
    if (!ev_get(fact, requests_row(REQUESTS_REJECTED), &r, sizeof r)) memset(&r, 0xEE, sizeof r);
    return r;
}

uint8_t rfx_reason(const ev_t *fact) {
    if (fact->h.type != REQUESTS_REJECTED) return RFX_NOT_REJECTED;
    return rfx_rejected(fact).reason;
}

uint8_t rfx_send(rfx_store_t *st, uint16_t type, const void *payload, size_t n) {
    ev_t cmd = rfx_ev(type, payload, n);
    const ev_t *facts = rfx_run(st, &cmd);
    if (g_n_facts != 1) return RFX_NO_FACT;
    return rfx_reason(&facts[0]);
}

uint8_t rfx_send_text(rfx_store_t *st, uint8_t field, uint32_t owner, const char *text) {
    size_t n = textparts_count(rfx_str(text)), i;
    for (i = 0; i < n; i++) {
        textparts_part_t p = rfx_part(field, owner, text, i);
        uint8_t reason = rfx_send(st, REQUESTS_PUT_TEXT, &p, sizeof p);
        if (reason != RFX_NOT_REJECTED) return reason;
    }
    return RFX_NOT_REJECTED;
}

uint32_t rfx_create(rfx_store_t *st, uint32_t author, uint8_t kind, const char *title, const char *body) {
    requests_open_t o = rfx_open(author, kind, (uint16_t)strlen(title), (uint16_t)strlen(body));
    uint32_t id = st->list.n_requests + 1u;
    if (rfx_send(st, REQUESTS_OPEN, &o, sizeof o) != RFX_NOT_REJECTED) return 0;
    if (rfx_send_text(st, REQUESTS_FIELD_TITLE, id, title) != RFX_NOT_REJECTED) return 0;
    if (rfx_send_text(st, REQUESTS_FIELD_BODY, id, body) != RFX_NOT_REJECTED) return 0;
    return id;
}

uint32_t rfx_add_comment(rfx_store_t *st, uint32_t request, uint32_t author, const char *text) {
    requests_comment_t c = rfx_comment(request, author, (uint16_t)strlen(text));
    uint32_t id = st->comments.n_comments + 1u;
    if (rfx_send(st, REQUESTS_COMMENT, &c, sizeof c) != RFX_NOT_REJECTED) return 0;
    if (rfx_send_text(st, REQUESTS_FIELD_COMMENT, id, text) != RFX_NOT_REJECTED) return 0;
    return id;
}

uint8_t rfx_set(rfx_store_t *st, uint32_t request, uint32_t by, uint8_t status, uint32_t duplicate_of) {
    requests_status_t x = rfx_status(request, by, status, duplicate_of);
    return rfx_send(st, REQUESTS_SET_STATUS, &x, sizeof x);
}

uint8_t rfx_change(rfx_store_t *st, uint32_t request, uint32_t by, const char *title, const char *body) {
    uint8_t edits = (uint8_t)((title != NULL ? REQUESTS_EDITS_TITLE : 0) | (body != NULL ? REQUESTS_EDITS_BODY : 0));
    requests_edit_t d = rfx_edit(request, by, edits, (uint16_t)(title != NULL ? strlen(title) : 0),
                                 (uint16_t)(body != NULL ? strlen(body) : 0));
    uint8_t reason = rfx_send(st, REQUESTS_EDIT, &d, sizeof d);
    if (reason != RFX_NOT_REJECTED) return reason;
    if (title != NULL) reason = rfx_send_text(st, REQUESTS_FIELD_TITLE, request, title);
    if (reason == RFX_NOT_REJECTED && body != NULL) reason = rfx_send_text(st, REQUESTS_FIELD_BODY, request, body);
    return reason;
}
