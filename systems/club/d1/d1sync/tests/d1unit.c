#include <string.h>

#include "systems/club/d1/d1sync/tests/d1fx.h"

static const ev_type_t *row_in(const ev_type_t *table, size_t total, uint16_t type) {
    size_t index;
    for (index = 0; index < total; index++) {
        if (table[index].id == type) return &table[index];
    }
    return NULL;
}

static const ev_type_t *row_of(uint16_t type) {
    const ev_type_t *own = row_in(d1sync_types, d1sync_n_types, type);
    return own != NULL ? own : row_in(club_root_types, club_root_n_types, type);
}

ev_t dfx_ev_signal(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, row_of(type), payload, bytes)) event.h.type = 0;
    return event;
}

ev_t dfx_ev_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 0};
    return dfx_ev_signal(CLUB_TICK, &tick, sizeof tick);
}

ev_t dfx_ev_sync_now(uint8_t adapter) {
    club_sync_now_t now;
    memset(&now, 0, sizeof now);
    now.adapter = adapter;
    return dfx_ev_signal(CLUB_SYNC_NOW, &now, sizeof now);
}

ev_t dfx_ev_done(uint32_t call, uint16_t operation, uint8_t outcome, uint16_t http_status, const void *arg48) {
    club_net_done_t done;
    memset(&done, 0, sizeof done);
    done.call = call;
    done.op = operation;
    done.adapter = CLUB_ADAPTER_D1;
    done.outcome = outcome;
    done.http_status = http_status;
    if (arg48 != NULL) memcpy(done.arg, arg48, sizeof done.arg);
    return dfx_ev_signal(CLUB_NET_DONE, &done, sizeof done);
}

void dfx_set_done_time(ev_t *done, int64_t now_utc, uint16_t retry_after_s) {
    club_net_done_t payload;
    memcpy(&payload, done->p.b, sizeof payload);
    payload.now_utc = now_utc;
    payload.retry_after_s = retry_after_s;
    memcpy(done->p.b, &payload, sizeof payload);
}

uint8_t dfx_react(const ev_t *input) {
    const void *slices[4] = {&dfx_state, dfx_cal(), dfx_resv(), dfx_texts()};
    rx_emit_t out = {dfx_out.ev, 0, DFX_EMIT_CAP};
    memset(&dfx_out, 0, sizeof dfx_out);
    if (input->h.type == CLUB_NET_DONE) {
        d1sync_done_react(slices, input, &out);
    } else {
        d1sync_tick_react(slices, input, &out);
    }
    dfx_out.total = out.n;
    return out.n;
}

void dfx_fold_out(void) {
    uint8_t index;
    for (index = 0; index < dfx_out.total && index < DFX_EMIT_CAP; index++) d1sync_fold(&dfx_state, &dfx_out.ev[index]);
}

uint8_t dfx_step(const ev_t *input) {
    uint8_t total = dfx_react(input);
    dfx_fold_out();
    return total;
}

const ev_t *dfx_find_out(uint16_t type) {
    uint8_t index;
    for (index = 0; index < dfx_out.total && index < DFX_EMIT_CAP; index++) {
        if (dfx_out.ev[index].h.type == type) return &dfx_out.ev[index];
    }
    return NULL;
}

bool dfx_out_types(const uint16_t *types, size_t total) {
    size_t index;
    if (dfx_out.total != total) return false;
    for (index = 0; index < total; index++) {
        if (dfx_out.ev[index].h.type != types[index]) return false;
    }
    return true;
}

void dfx_start(uint16_t operation, const void *arg56, int64_t now_utc) {
    d1_started_t started;
    ev_t event;
    memset(&started, 0, sizeof started);
    started.call = dfx_state.run.last_call + 1u;
    started.op = operation;
    started.now_utc = now_utc;
    if (arg56 != NULL) memcpy(started.arg, arg56, sizeof started.arg);
    event = dfx_ev_signal(D1_STARTED, &started, sizeof started);
    d1sync_fold(&dfx_state, &event);
}

uint8_t dfx_finish(uint8_t outcome, uint16_t http_status, const void *arg48, int64_t now_utc) {
    ev_t done = dfx_ev_done(dfx_state.run.call, dfx_state.run.op, outcome, http_status, arg48);
    dfx_set_done_time(&done, now_utc, 0);
    return dfx_step(&done);
}

d1_arg_page_t dfx_page_arg(uint16_t page, uint8_t flags) {
    d1_arg_page_t arg;
    memset(&arg, 0, sizeof arg);
    arg.page = page;
    arg.flags = flags;
    return arg;
}

d1_arg_changed_t dfx_changed_arg(int64_t from_ms, uint16_t page) {
    d1_arg_changed_t arg;
    memset(&arg, 0, sizeof arg);
    arg.from_ms = from_ms;
    arg.page = page;
    return arg;
}

d1_done_page_t dfx_page_done(uint8_t verdict, uint16_t rows, uint8_t tag) {
    d1_done_page_t done;
    memset(&done, 0, sizeof done);
    done.verdict = verdict;
    done.rows = rows;
    done.flags = D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY;
    dfx_id(tag, done.last_row);
    dfx_id(tag, done.last_issued);
    return done;
}

d1_done_changed_t dfx_changed_done(uint16_t rows, int64_t last_ms, uint8_t tag) {
    d1_done_changed_t done;
    memset(&done, 0, sizeof done);
    done.verdict = D1_DONE_ROWS;
    done.rows = rows;
    done.last_ms = last_ms;
    dfx_id(tag, done.last_id);
    return done;
}

d1_done_change_t dfx_change_done(uint8_t verdict, uint32_t change) {
    d1_done_change_t done;
    memset(&done, 0, sizeof done);
    done.verdict = verdict;
    done.change = change;
    return done;
}

d1_arg_change_t dfx_change_arg(uint32_t change, uint8_t rounds) {
    d1_arg_change_t arg;
    memset(&arg, 0, sizeof arg);
    arg.change = change;
    arg.rounds = rounds;
    arg.kind = RESV_UPDATE;
    arg.fields = RESV_F_PARTY;
    arg.party = 3;
    dfx_id(1, arg.resv);
    return arg;
}
