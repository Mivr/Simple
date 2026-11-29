#include <string.h>

#include "systems/club/base/hub/tests/hubfx.h"

static const ev_type_t k_tally_types[] = {
    {HFX_TALLY_ADD, 1, EV_EPHEMERAL, 0, sizeof(hfx_pair_t), "tally.add"},
    {HFX_TALLY_ADDED, 1, EV_DURABLE, 0, sizeof(hfx_pair_t), "tally.added"},
    {HFX_TALLY_MILESTONE, 1, EV_DURABLE, 0, sizeof(hfx_pair_t), "tally.milestone"},
    {HFX_TALLY_REJECTED, 1, EV_DURABLE, 0, sizeof(hfx_pair_t), "tally.rejected"},
};

static const ev_type_t k_ledger_types[] = {
    {HFX_LEDGER_NOTE, 1, EV_EPHEMERAL, 0, sizeof(hfx_pair_t), "ledger.note"},
    {HFX_LEDGER_NOTED, 1, EV_DURABLE, 0, sizeof(hfx_pair_t), "ledger.noted"},
    {HFX_LEDGER_PING, 1, EV_EPHEMERAL, 0, sizeof(hfx_pair_t), "ledger.ping"},
    {HFX_LEDGER_ECHO, 1, EV_EPHEMERAL, 0, sizeof(hfx_pair_t), "ledger.echo"},
};

static const ev_type_t k_clock_types[] = {
    {HFX_CLOCK_MINUTE, 1, EV_DURABLE, 0, sizeof(hfx_pair_t), "clock.minute"},
};

static const ev_type_t k_greedy_types[] = {
    {HFX_GREEDY_GO, 1, EV_EPHEMERAL, 0, sizeof(hfx_pair_t), "greedy.go"},
    {HFX_GREEDY_DONE, 1, EV_DURABLE, 0, sizeof(hfx_pair_t), "greedy.done"},
};

static const ev_type_t *find_in(const ev_type_t *rows, size_t n, uint16_t type) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (rows[i].id == type) return &rows[i];
    }
    return NULL;
}

static const ev_type_t *row_of(uint16_t type) {
    const ev_type_t *row = find_in(k_tally_types, 4, type);
    if (row == NULL) row = find_in(k_ledger_types, 4, type);
    if (row == NULL) row = find_in(k_clock_types, 1, type);
    if (row == NULL) row = find_in(k_greedy_types, 2, type);
    return row;
}

ev_t hfx_ev(uint16_t type, uint32_t a, uint32_t b) {
    hfx_pair_t pair = {a, b};
    const ev_type_t *row = row_of(type);
    ev_t e;
    memset(&e, 0, sizeof e);
    if (row == NULL || !ev_put(&e, row, &pair, sizeof pair)) {
        e.h.type = type;
        e.h.ver = 1;
        memcpy(e.p.b, &pair, sizeof pair);
    }
    return e;
}

ev_t hfx_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 0};
    ev_t e;
    memset(&e, 0, sizeof e);
    (void)ev_put(&e, &club_root_types[0], &tick, sizeof tick);
    return e;
}

hfx_pair_t hfx_pair(const ev_t *e) {
    hfx_pair_t pair;
    memcpy(&pair, e->p.b, sizeof pair);
    return pair;
}

static void emit_pair(rx_emit_t *out, uint16_t type, uint32_t a, uint32_t b) {
    ev_t e = hfx_ev(type, a, b);
    (void)rx_emit(out, &e);
}

static void tally_fold(void *slice, const ev_t *e) {
    hfx_tally_t *s = slice;
    hfx_pair_t p = hfx_pair(e);
    if (e->h.type == HFX_TALLY_ADDED) {
        s->total = p.b;
        s->n_added++;
    }
    if (e->h.type == HFX_TALLY_MILESTONE) s->hundreds = p.a;
    if (e->h.type == HFX_TALLY_REJECTED) s->n_rejected++;
}

static void tally_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const hfx_tally_t *s = slices[0];
    uint32_t amount = hfx_pair(e).a;
    uint32_t total = s->total + amount;
    if (amount == 0) return;
    if (amount > HFX_TALLY_CAP || total > HFX_TALLY_CAP) {
        emit_pair(out, HFX_TALLY_REJECTED, amount, s->total);
        return;
    }
    emit_pair(out, HFX_TALLY_ADDED, amount, total);
    if (total / 100u > s->total / 100u) emit_pair(out, HFX_TALLY_MILESTONE, total / 100u, 0);
}

static void ledger_fold(void *slice, const ev_t *e) {
    hfx_ledger_t *s = slice;
    hfx_pair_t p = hfx_pair(e);
    s->n_notes++;
    s->last_tag = p.a;
    s->last_total = p.b;
}

static void ledger_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const hfx_tally_t *tally = slices[0];
    const hfx_ledger_t *ledger = slices[1];
    uint32_t tag = hfx_pair(e).a;
    if (tag == ledger->last_tag) return;
    emit_pair(out, HFX_LEDGER_PING, tag, 0);
    emit_pair(out, HFX_LEDGER_NOTED, tag, tally->total);
}

static void ledger_echo(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const hfx_ledger_t *ledger = slices[0];
    emit_pair(out, HFX_LEDGER_ECHO, hfx_pair(e).a, ledger->n_notes);
}

static void clock_fold(void *slice, const ev_t *e) {
    hfx_clock_t *s = slice;
    s->minute = hfx_pair(e).a;
    s->n_minutes++;
}

static void clock_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const hfx_clock_t *s = slices[0];
    club_tick_t tick;
    club_net_wanted_t wanted;
    ev_t signal;
    uint32_t minute;
    memcpy(&tick, e->p.b, sizeof tick);
    minute = (uint32_t)(tick.now_utc / 60);
    if (minute <= s->minute) return;
    emit_pair(out, HFX_CLOCK_MINUTE, minute, 0);
    memset(&wanted, 0, sizeof wanted);
    wanted.call = minute;
    if (ev_put(&signal, &club_root_types[4], &wanted, sizeof wanted)) (void)rx_emit(out, &signal);
}

static void greedy_fold(void *slice, const ev_t *e) {
    hfx_greedy_t *s = slice;
    (void)e;
    s->n_done++;
}

static void greedy_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    uint32_t i, n = hfx_pair(e).a;
    (void)slices;
    for (i = 0; i < n; i++) emit_pair(out, HFX_GREEDY_DONE, i + 1u, 0);
}

static const uint16_t k_tally_in[] = {HFX_TALLY_ADD};
static const uint16_t k_tally_facts[] = {HFX_TALLY_ADDED, HFX_TALLY_MILESTONE, HFX_TALLY_REJECTED};
static const uint8_t k_tally_reads[] = {HFX_SLICE_TALLY};
static const club_fold_t k_tally_folds[] = {
    {HFX_SLICE_TALLY, sizeof(hfx_tally_t), tally_fold, k_tally_facts, 3, "tally"}};
static const club_reactor_t k_tally_reactors[] = {
    {tally_react, k_tally_in, 1, k_tally_reads, 1, k_tally_facts, 3, 2, CLUB_RANK_DOMAIN, "tally.react"}};
const club_module_t hfx_tally_module = {"tally", k_tally_types, 4, k_tally_folds, 1, k_tally_reactors, 1};

static const uint16_t k_ledger_in[] = {HFX_LEDGER_NOTE};
static const uint16_t k_ledger_facts[] = {HFX_LEDGER_NOTED};
static const uint16_t k_ledger_emits[] = {HFX_LEDGER_PING, HFX_LEDGER_NOTED};
static const uint16_t k_echo_emits[] = {HFX_LEDGER_ECHO};
static const uint8_t k_ledger_reads[] = {HFX_SLICE_TALLY, HFX_SLICE_LEDGER};
static const uint8_t k_echo_reads[] = {HFX_SLICE_LEDGER};
static const club_fold_t k_ledger_folds[] = {
    {HFX_SLICE_LEDGER, sizeof(hfx_ledger_t), ledger_fold, k_ledger_facts, 1, "ledger"}};
static const club_reactor_t k_ledger_reactors[] = {
    {ledger_react, k_ledger_in, 1, k_ledger_reads, 2, k_ledger_emits, 2, 2, CLUB_RANK_DOMAIN, "ledger.react"},
    {ledger_echo, k_ledger_facts, 1, k_echo_reads, 1, k_echo_emits, 1, 1, CLUB_RANK_SYNC, "ledger.echo"}};
const club_module_t hfx_ledger_module = {"ledger", k_ledger_types, 4, k_ledger_folds, 1, k_ledger_reactors, 2};

static const uint16_t k_clock_in[] = {CLUB_TICK};
static const uint16_t k_clock_facts[] = {HFX_CLOCK_MINUTE};
static const uint16_t k_clock_emits[] = {HFX_CLOCK_MINUTE, CLUB_NET_WANTED};
static const uint8_t k_clock_reads[] = {HFX_SLICE_CLOCK};
static const club_fold_t k_clock_folds[] = {
    {HFX_SLICE_CLOCK, sizeof(hfx_clock_t), clock_fold, k_clock_facts, 1, "clock"}};
static const club_reactor_t k_clock_reactors[] = {
    {clock_react, k_clock_in, 1, k_clock_reads, 1, k_clock_emits, 2, 2, CLUB_RANK_DOMAIN, "clock.tick"}};
const club_module_t hfx_clock_module = {"clock", k_clock_types, 1, k_clock_folds, 1, k_clock_reactors, 1};

static const uint16_t k_greedy_in[] = {HFX_GREEDY_GO};
static const uint16_t k_greedy_facts[] = {HFX_GREEDY_DONE};
static const club_fold_t k_greedy_folds[] = {
    {HFX_SLICE_GREEDY, sizeof(hfx_greedy_t), greedy_fold, k_greedy_facts, 1, "greedy"}};
static const club_reactor_t k_greedy_reactors[] = {{greedy_react, k_greedy_in, 1, NULL, 0, k_greedy_facts, 1,
                                                    HFX_GREEDY_MAX_EMIT, CLUB_RANK_DOMAIN, "greedy.react"}};
const club_module_t hfx_greedy_module = {"greedy", k_greedy_types, 2, k_greedy_folds, 1, k_greedy_reactors, 1};

static void record(hfx_rec_t *r, const ev_t *e, bool fact) {
    if (r->n >= HFX_REC_CAP) return;
    r->types[r->n] = e->h.type;
    r->fact[r->n] = fact;
    r->pairs[r->n] = hfx_pair(e);
    r->n++;
}

static bool record_facts(void *ctx, const ev_t *facts, size_t n) {
    hfx_rec_t *r = ctx;
    size_t i;
    r->fact_calls++;
    for (i = 0; i < n; i++) record(r, &facts[i], true);
    return !r->refuse;
}

static void record_signal(void *ctx, const ev_t *signal) {
    hfx_rec_t *r = ctx;
    r->signal_calls++;
    r->last_signal = *signal;
    record(r, signal, false);
}

hub_out_t hfx_rec_out(hfx_rec_t *r) {
    return (hub_out_t){r, record_facts, record_signal};
}
