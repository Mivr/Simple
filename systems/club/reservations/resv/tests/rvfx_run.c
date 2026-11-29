#include <string.h>

#include "systems/club/reservations/resv/tests/rvfx.h"

static ev_t g_out[RVFX_FACTS];
static unsigned g_n_out;

unsigned rvfx_react(const rvfx_store_t *st, const ev_t *cmd, ev_t *out, uint8_t cap) {
    const void *slices[3] = {&st->core, &st->texts, &st->cal};
    rx_emit_t emit = {out, 0, cap};
    resv_react(slices, cmd, &emit);
    return emit.n;
}

void rvfx_fold(rvfx_store_t *st, const ev_t *fact) {
    resv_fold(&st->core, fact);
    resv_texts_fold(&st->texts, fact);
    rvfx_keep_for_log(fact);
}

static unsigned fold_out(rvfx_store_t *st, unsigned n) {
    unsigned i;
    g_n_out = n;
    for (i = 0; i < n && i < RVFX_FACTS; i++) rvfx_fold(st, &g_out[i]);
    return n;
}

unsigned rvfx_send(rvfx_store_t *st, uint16_t type, const void *payload, size_t n) {
    ev_t cmd = rvfx_ev(type, payload, n);
    return fold_out(st, rvfx_react(st, &cmd, g_out, RESV_MAX_EMIT));
}

unsigned rvfx_tick(rvfx_store_t *st) {
    club_tick_t tick = {RVFX_NOW, 9000};
    const void *slices[2] = {&st->core, &st->texts};
    rx_emit_t emit = {g_out, 0, RESV_TICK_FAILS};
    ev_t cmd;
    memset(&cmd, 0, sizeof cmd);
    if (!ev_put(&cmd, rvfx_tick_row(), &tick, sizeof tick)) return 1000;
    cmd.h.mono_ms = tick.mono_ms;
    resv_tick_react(slices, &cmd, &emit);
    return fold_out(st, emit.n);
}

const ev_t *rvfx_fact(unsigned i) {
    return i < g_n_out && i < RVFX_FACTS ? &g_out[i] : NULL;
}

uint8_t rvfx_reason(const ev_t *fact) {
    resv_rejected_t r;
    if (fact == NULL || !ev_get(fact, rvfx_row(RESV_REJECTED), &r, sizeof r)) return RVFX_NO_FACT;
    return r.reason;
}

static resv_rejected_t g_rejected;
static resv_outcome_t g_outcome;
static resv_request_t g_requested;
static resv_view_t g_view;

const resv_rejected_t *rvfx_rejected(const ev_t *fact) {
    if (fact == NULL || !ev_get(fact, rvfx_row(RESV_REJECTED), &g_rejected, sizeof g_rejected)) {
        memset(&g_rejected, 0xEE, sizeof g_rejected);
    }
    return &g_rejected;
}

const resv_outcome_t *rvfx_outcome_of(const ev_t *fact) {
    bool ok = fact != NULL && (ev_get(fact, rvfx_row(RESV_APPLIED), &g_outcome, sizeof g_outcome) ||
                               ev_get(fact, rvfx_row(RESV_FAILED), &g_outcome, sizeof g_outcome));
    if (!ok) memset(&g_outcome, 0xEE, sizeof g_outcome);
    return &g_outcome;
}

const resv_request_t *rvfx_requested(const ev_t *fact) {
    if (fact == NULL || !ev_get(fact, rvfx_row(RESV_REQUESTED), &g_requested, sizeof g_requested)) {
        memset(&g_requested, 0xEE, sizeof g_requested);
    }
    return &g_requested;
}

const resv_view_t *rvfx_view(const rvfx_store_t *st, unsigned resv) {
    uint8_t id[16];
    rvfx_id(id, resv);
    if (!resv_view(&st->core, id, &g_view)) memset(&g_view, 0, sizeof g_view);
    return &g_view;
}

const resv_record_t *rvfx_mirror(const rvfx_store_t *st, unsigned resv) {
    uint8_t id[16];
    size_t i;
    rvfx_id(id, resv);
    for (i = 0; i < RESV_CAP; i++) {
        if (st->core.rec[i].flags != 0 && memcmp(st->core.rec[i].core.id, id, 16) == 0) return &st->core.rec[i];
    }
    return NULL;
}

unsigned rvfx_put(rvfx_store_t *st, const resv_core_t *core) {
    return rvfx_send(st, RESV_PUT, core, sizeof *core);
}

unsigned rvfx_send_text(rvfx_store_t *st, uint16_t type, const uint8_t owner[16], uint8_t field, const char *text) {
    size_t n = textparts_count(rvfx_str(text)), i;
    unsigned facts = 0;
    for (i = 0; i < n; i++) {
        textparts_part_t p = rvfx_part(owner, field, text, i);
        facts += rvfx_send(st, type, &p, sizeof p);
    }
    return facts;
}

unsigned rvfx_put_texts(rvfx_store_t *st, const uint8_t id[16], const rvfx_texts_t *texts) {
    unsigned facts = 0;
    uint8_t field;
    for (field = RESV_TEXT_NAME; texts != NULL && field <= RESV_TEXT_REASON; field++) {
        const char *text = texts->text[field - 1u];
        if (text != NULL && text[0] != '\0') facts += rvfx_send_text(st, RESV_PUT_TEXT, id, field, text);
    }
    return facts;
}

static uint8_t texts_bits(const rvfx_texts_t *texts) {
    uint8_t bits = 0, field;
    for (field = RESV_TEXT_NAME; texts != NULL && field <= RESV_TEXT_REASON; field++) {
        const char *text = texts->text[field - 1u];
        if (text != NULL && text[0] != '\0') bits |= (uint8_t)(1u << (field - 1u));
    }
    return bits;
}

unsigned rvfx_put_row(rvfx_store_t *st, const resv_core_t *core, const rvfx_texts_t *texts) {
    resv_core_t c = *core;
    unsigned facts;
    c.texts = texts_bits(texts);
    facts = rvfx_put(st, &c);
    return facts + rvfx_put_texts(st, c.id, texts);
}

uint32_t rvfx_ask(rvfx_store_t *st, const resv_request_t *r) {
    unsigned n = rvfx_send(st, RESV_REQUEST, r, sizeof *r);
    const resv_request_t *made;
    if (n == 0 || n > RESV_MAX_EMIT) return 0;
    made = rvfx_requested(rvfx_fact(n - 1u));
    return made->kind == r->kind ? made->change : 0;
}

uint32_t rvfx_ask_with_texts(rvfx_store_t *st, const resv_request_t *r, const rvfx_texts_t *texts) {
    uint32_t change = rvfx_ask(st, r);
    uint8_t owner[16], field;
    if (change == 0) return 0;
    club_id_from_u32(owner, change);
    for (field = RESV_TEXT_NAME; texts != NULL && field <= RESV_TEXT_REASON; field++) {
        const char *text = texts->text[field - 1u];
        if (text != NULL && text[0] != '\0') (void)rvfx_send_text(st, RESV_REQUEST_TEXT, owner, field, text);
    }
    return change;
}

unsigned rvfx_apply(rvfx_store_t *st, uint32_t change) {
    resv_outcome_t o = rvfx_outcome(change, NULL);
    return rvfx_send(st, RESV_APPLY, &o, sizeof o);
}

unsigned rvfx_fail(rvfx_store_t *st, uint32_t change, const char *reason) {
    resv_outcome_t o = rvfx_outcome(change, reason);
    return rvfx_send(st, RESV_FAIL, &o, sizeof o);
}

uint32_t rvfx_seed_row(rvfx_store_t *st, unsigned resv, unsigned event, const char *table) {
    resv_core_t c = rvfx_core(resv, event, table, 4, 1290);
    rvfx_texts_t texts = {{"Mira Example", "+000 000 0101", "mira@example.com", NULL, NULL}};
    return rvfx_put_row(st, &c, &texts);
}

uint8_t rvfx_status(const rvfx_store_t *st, unsigned resv) {
    return rvfx_view(st, resv)->core.status;
}

uint8_t rvfx_mark(const rvfx_store_t *st, unsigned resv) {
    return rvfx_view(st, resv)->mark;
}

core_str_t rvfx_text(const rvfx_store_t *st, unsigned resv, uint8_t field) {
    uint8_t id[16];
    rvfx_id(id, resv);
    return resv_view_text(&st->core, &st->texts, id, field);
}
