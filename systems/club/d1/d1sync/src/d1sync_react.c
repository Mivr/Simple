#include <string.h>

#include "systems/club/d1/d1sync/src/d1sync_internal.h"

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

static void emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t *slot;
    if (out->ev == NULL || out->n >= out->cap) {
        if (out->n <= out->cap && out->cap < UINT8_MAX) out->n = (uint8_t)(out->cap + 1u);
        return;
    }
    slot = &out->ev[out->n];
    if (!ev_put(slot, row_of(type), payload, bytes)) return;
    slot->h.corr = input->h.corr;
    slot->h.mono_ms = input->h.mono_ms;
    out->n++;
}

static uint32_t next_call_number(uint32_t last_call) {
    uint32_t call = last_call + 1u;
    return call != 0 ? call : 1u;
}

static void emit_started(rx_emit_t *out, const ev_t *input, const d1_step_t *step, const d1_call_t *call) {
    d1_started_t started;
    memset(&started, 0, sizeof started);
    started.call = next_call_number(step->last_call);
    started.op = call->operation;
    started.now_utc = step->now_utc;
    memcpy(started.arg, call->arg, sizeof started.arg);
    emit(out, input, D1_STARTED, &started, sizeof started);
}

static void emit_wanted(rx_emit_t *out, const ev_t *input, const d1_step_t *step, const d1_call_t *call) {
    club_net_wanted_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.call = next_call_number(step->last_call);
    wanted.op = call->operation;
    wanted.adapter = CLUB_ADAPTER_D1;
    wanted.deadline_ms = call->operation == D1_OP_PUSH ? (uint32_t)D1_DEADLINE_WRITE_MS : (uint32_t)D1_DEADLINE_READ_MS;
    memcpy(wanted.arg, call->arg, sizeof wanted.arg);
    emit(out, input, CLUB_NET_WANTED, &wanted, sizeof wanted);
}

static void call_next(const d1_world_t *world, const d1_step_t *step, const ev_t *input, rx_emit_t *out) {
    d1_call_t call;
    if (!d1_next(world, step, &call)) return;
    emit_started(out, input, step, &call);
    emit_wanted(out, input, step, &call);
}

static bool world_of(const void *const *slices, d1_world_t *world) {
    if (slices == NULL) return false;
    world->sync = slices[0];
    world->cal = slices[1];
    world->resv = slices[2];
    world->texts = slices[3];
    return world->sync != NULL && world->cal != NULL && world->resv != NULL && world->texts != NULL;
}

static void counts_if_changed(const d1_world_t *world, const ev_t *input, rx_emit_t *out) {
    resv_counts_t now;
    d1_counts_t counts;
    resv_counts(world->resv, &now);
    if (now.waiting == world->sync->counts.waiting && now.failed == world->sync->counts.failed) return;
    counts.waiting = now.waiting;
    counts.failed = now.failed;
    emit(out, input, D1_COUNTS, &counts, sizeof counts);
}

static void on_tick(const d1_world_t *world, const ev_t *input, rx_emit_t *out) {
    club_tick_t tick;
    d1_step_t step;
    if (!ev_get(input, row_of(CLUB_TICK), &tick, sizeof tick)) return;
    counts_if_changed(world, input, out);
    d1_step_load(&step, world->sync, D1_NO_STREAM);
    step.now_utc = tick.now_utc;
    call_next(world, &step, input, out);
}

static void on_sync_now(const ev_t *input, rx_emit_t *out) {
    club_sync_now_t now;
    d1_wake_t woken;
    if (!ev_get(input, row_of(CLUB_SYNC_NOW), &now, sizeof now) || now.adapter != CLUB_ADAPTER_D1) return;
    memset(&woken, 0, sizeof woken);
    emit(out, input, D1_WAKE, &woken, sizeof woken);
}

void d1sync_tick_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    d1_world_t world;
    if (e == NULL || out == NULL || !world_of(slices, &world)) return;
    if (e->h.type == CLUB_TICK) on_tick(&world, e, out);
    if (e->h.type == CLUB_SYNC_NOW) on_sync_now(e, out);
}

static bool answers_the_call(const d1sync_slice_t *sync, const club_net_done_t *done) {
    const d1sync_run_t *run = &sync->run;
    return done->adapter == CLUB_ADAPTER_D1 && run->call != 0 && done->call == run->call && done->op == run->op;
}

static void follow_up(const d1_world_t *world, const club_net_done_t *done, const ev_t *input, rx_emit_t *out) {
    d1_step_t step;
    d1_step_load(&step, world->sync, d1_stream_of(done->op));
    d1_step_end(&step, done);
    call_next(world, &step, input, out);
}

void d1sync_done_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    d1_world_t world;
    club_net_done_t done;
    if (e == NULL || out == NULL || !world_of(slices, &world)) return;
    if (e->h.type != CLUB_NET_DONE || !ev_get(e, row_of(CLUB_NET_DONE), &done, sizeof done)) return;
    if (!answers_the_call(world.sync, &done)) return;
    if (done.now_utc == 0) done.now_utc = world.sync->run.now_utc;
    emit(out, e, D1_ENDED, &done, sizeof done);
    follow_up(&world, &done, e, out);
}
