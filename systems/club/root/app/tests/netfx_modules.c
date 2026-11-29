#include <string.h>

#include "systems/club/root/app/tests/netfx.h"

static const ev_type_t k_record_types[] = {
    {FXN_PUT, 1, EV_EPHEMERAL, 0, sizeof(fxn_record_t), "fxn.put"},
    {FXN_STORED, 1, EV_DURABLE, 0, sizeof(fxn_record_t), "fxn.stored"},
    {FXN_REJECTED, 1, EV_DURABLE, 0, sizeof(fxn_record_t), "fxn.rejected"},
};

static const ev_type_t k_probe_types[] = {
    {FXN_ASK, 1, EV_EPHEMERAL, 0, sizeof(club_net_wanted_t), "fxn.ask"},
    {FXN_NOTE, 1, EV_EPHEMERAL, 0, sizeof(club_net_wanted_t), "fxn.note"},
    {FXN_NOTED, 1, EV_DURABLE, 0, sizeof(club_net_wanted_t), "fxn.noted"},
    {FXN_TICKED, 1, EV_EPHEMERAL, 0, sizeof(club_tick_t), "fxn.ticked"},
    {FXN_ENDED, 1, EV_EPHEMERAL, 0, sizeof(club_net_done_t), "fxn.ended"},
};

static const ev_type_t *row_of(uint16_t type) {
    for (size_t i = 0; i < sizeof k_record_types / sizeof k_record_types[0]; i++) {
        if (k_record_types[i].id == type) {
            return &k_record_types[i];
        }
    }
    for (size_t i = 0; i < sizeof k_probe_types / sizeof k_probe_types[0]; i++) {
        if (k_probe_types[i].id == type) {
            return &k_probe_types[i];
        }
    }
    for (size_t i = 0; i < club_root_n_types; i++) {
        if (club_root_types[i].id == type) {
            return &club_root_types[i];
        }
    }
    return NULL;
}

static ev_t make(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    memset(&e, 0, sizeof e);
    if (!ev_put(&e, row_of(type), payload, n)) {
        memset(&e, 0, sizeof e);
    }
    return e;
}

static void emit(rx_emit_t *out, uint16_t type, const void *payload, size_t n) {
    ev_t e = make(type, payload, n);
    (void)rx_emit(out, &e);
}

static fxn_record_t record_of(const ev_t *e) {
    fxn_record_t r;
    memcpy(&r, e->p.b, sizeof r);
    return r;
}

static void records_fold(void *slice, const ev_t *e) {
    fxn_records_slice_t *s = slice;
    fxn_record_t r = record_of(e);
    if (e->h.type == FXN_STORED && r.id < FXN_RECORDS_CAP) {
        s->values[r.id] = r.value;
        s->n_stored++;
    }
    if (e->h.type == FXN_REJECTED) {
        s->n_rejected++;
    }
}

static void records_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const fxn_records_slice_t *s = slices[0];
    fxn_record_t r = record_of(e);
    if (r.id >= FXN_RECORDS_CAP) {
        emit(out, FXN_REJECTED, &r, sizeof r);
    } else if (s->values[r.id] != r.value) {
        emit(out, FXN_STORED, &r, sizeof r);
    }
}

static size_t done_slot(uint8_t adapter) {
    return adapter == FXN_PULL_ID ? 0u : adapter == FXN_PUSH_ID ? 1u : 2u;
}

static void probe_fold(void *slice, const ev_t *e) {
    fxn_probe_slice_t *s = slice;
    if (e->h.type == FXN_TICKED) {
        club_tick_t t;
        memcpy(&t, e->p.b, sizeof t);
        s->tick_mono[s->ticks % FXN_TICK_RING] = t.mono_ms;
        s->ticks++;
        s->last_now_utc = t.now_utc;
    }
    if (e->h.type == FXN_ENDED) {
        club_net_done_t d;
        memcpy(&d, e->p.b, sizeof d);
        s->last_done[done_slot(d.adapter)] = d;
        s->n_done[done_slot(d.adapter)]++;
    }
}

static uint32_t arg_u32(const uint8_t *arg) {
    uint32_t v;
    memcpy(&v, arg, sizeof v);
    return v;
}

static void next_page(rx_emit_t *out, const club_net_done_t *d) {
    club_net_wanted_t w;
    uint32_t page = arg_u32(d->arg + 4);
    memset(&w, 0, sizeof w);
    w.call = d->call + 1u;
    w.op = d->op;
    w.adapter = d->adapter;
    memcpy(w.arg, &page, sizeof page);
    emit(out, CLUB_NET_WANTED, &w, sizeof w);
}

static void probe_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    if (e->h.type == CLUB_TICK) {
        emit(out, FXN_TICKED, e->p.b, sizeof(club_tick_t));
    } else if (e->h.type == FXN_ASK) {
        emit(out, CLUB_NET_WANTED, e->p.b, sizeof(club_net_wanted_t));
    } else if (e->h.type == FXN_NOTE) {
        emit(out, FXN_NOTED, e->p.b, sizeof(club_net_wanted_t));
    } else if (e->h.type == CLUB_NET_DONE) {
        club_net_done_t d;
        memcpy(&d, e->p.b, sizeof d);
        emit(out, FXN_ENDED, &d, sizeof d);
        if (d.outcome == CLUB_NET_OK && d.arg[0] == 1) {
            next_page(out, &d);
        }
    }
}

static void noted_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    emit(out, CLUB_NET_WANTED, e->p.b, sizeof(club_net_wanted_t));
}

static const uint16_t k_records_in[] = {FXN_PUT};
static const uint16_t k_records_facts[] = {FXN_STORED, FXN_REJECTED};
static const uint8_t k_records_reads[] = {FXN_SLICE_RECORDS};
static const club_fold_t k_records_folds[] = {
    {FXN_SLICE_RECORDS, sizeof(fxn_records_slice_t), records_fold, k_records_facts, 2, "fxn.records"}};
static const club_reactor_t k_records_reactors[] = {
    {records_react, k_records_in, 1, k_records_reads, 1, k_records_facts, 2, 1, CLUB_RANK_DOMAIN, "fxn.records"}};

static const uint16_t k_probe_folded[] = {FXN_TICKED, FXN_ENDED, FXN_NOTED};
static const uint16_t k_probe_in[] = {CLUB_TICK, FXN_ASK, FXN_NOTE, CLUB_NET_DONE};
static const uint16_t k_probe_emits[] = {CLUB_NET_WANTED, FXN_NOTED, FXN_TICKED, FXN_ENDED};
static const uint16_t k_noted_in[] = {FXN_NOTED};
static const uint16_t k_noted_emits[] = {CLUB_NET_WANTED};
static const uint8_t k_probe_reads[] = {FXN_SLICE_PROBE};
static const club_fold_t k_probe_folds[] = {
    {FXN_SLICE_PROBE, sizeof(fxn_probe_slice_t), probe_fold, k_probe_folded, 3, "fxn.probe"}};
static const club_reactor_t k_probe_reactors[] = {
    {probe_react, k_probe_in, 4, k_probe_reads, 1, k_probe_emits, 4, 2, CLUB_RANK_DOMAIN, "fxn.probe"},
    {noted_react, k_noted_in, 1, k_probe_reads, 1, k_noted_emits, 1, 1, CLUB_RANK_SYNC, "fxn.noted"}};

club_module_t fxn_records_module;
club_module_t fxn_probe_module;

void fxn_reset_modules(void) {
    fxn_records_module = (club_module_t){"fxn_records", k_record_types, 3, k_records_folds, 1, k_records_reactors, 1};
    fxn_probe_module = (club_module_t){"fxn_probe", k_probe_types, 5, k_probe_folds, 1, k_probe_reactors, 2};
}

static ev_t wanted_event(uint16_t type, uint8_t adapter, uint16_t op, uint32_t call, uint32_t deadline_ms,
                         uint32_t page) {
    club_net_wanted_t w;
    memset(&w, 0, sizeof w);
    w.call = call;
    w.op = op;
    w.adapter = adapter;
    w.deadline_ms = deadline_ms;
    memcpy(w.arg, &page, sizeof page);
    return make(type, &w, sizeof w);
}

ev_t fxn_ask(uint8_t adapter, uint16_t op, uint32_t call, uint32_t deadline_ms, uint32_t page) {
    return wanted_event(FXN_ASK, adapter, op, call, deadline_ms, page);
}

ev_t fxn_note(uint8_t adapter, uint16_t op, uint32_t call) {
    return wanted_event(FXN_NOTE, adapter, op, call, 0, 0);
}

ev_t fxn_put(uint32_t id, uint32_t value) {
    fxn_record_t r = {id, value};
    return make(FXN_PUT, &r, sizeof r);
}

ev_t fxn_make(uint16_t type, const void *payload, size_t n) {
    return make(type, payload, n);
}

bool fxn_run(app_t *a, const ev_t *command) {
    app_import_t counts;
    return app_import(a, command, sizeof *command, &counts) == APP_OK;
}

const fxn_probe_slice_t *fxn_probe(const app_t *a) {
    return app_slice(a, FXN_SLICE_PROBE, NULL);
}

const fxn_records_slice_t *fxn_records(const app_t *a) {
    return app_slice(a, FXN_SLICE_RECORDS, NULL);
}

const club_net_done_t *fxn_last_done(const app_t *a, uint8_t adapter) {
    const fxn_probe_slice_t *s = fxn_probe(a);
    return s == NULL ? NULL : &s->last_done[done_slot(adapter)];
}

uint32_t fxn_done_count(const app_t *a, uint8_t adapter) {
    const fxn_probe_slice_t *s = fxn_probe(a);
    return s == NULL ? 0u : s->n_done[done_slot(adapter)];
}
