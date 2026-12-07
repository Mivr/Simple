#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { MICROS = 1000000 };

static icash_sync_sync scene_sync;
static scene_call scene_log[SCENE_CALLS_CAP];
static uint32_t scene_used;
static uint64_t scene_seq;

bool icash_sync_scene_open(void) {
    memset(&scene_sync, 0, sizeof scene_sync);
    memset(scene_log, 0, sizeof scene_log);
    scene_used = 0;
    scene_seq = 0;
    return bench_reset();
}

icash_sync_sync *icash_sync_scene_state(void) {
    return &scene_sync;
}

void icash_sync_scene_fold(const ev_entry *entry, const void *payload, int64_t now_s) {
    const ev_selector *selector = &icash_sync_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *row = &selector->folds[index];
        ev_head head = {.len = row->least, .kind = row->kind, .seq = ++scene_seq, .time_us = now_s * MICROS};
        if (row->entry == entry) row->fold(&scene_sync, &head, payload);
    }
}

static void record(const icash_started *started, int64_t now_s) {
    scene_call *call;
    if (scene_used >= SCENE_CALLS_CAP) return;
    call = &scene_log[scene_used++];
    call->at_utc = now_s;
    call->operation = started->operation;
    call->call = started->call;
    memcpy(&call->arg, started->arg, sizeof call->arg);
}

static void answer_call(const icash_started *started, int64_t now_s, scene_answer answer) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0);
    icash_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = started->call;
    ended.operation = started->operation;
    memcpy(ended.done, &done, sizeof ended.done);
    if (answer != NULL) answer(&scene_log[scene_used - 1u], &ended);
    if (ended.call != 0) icash_sync_scene_fold(&icash_ended_entry, &ended, now_s);
}

static void give_up(int64_t now_s) {
    icash_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = scene_sync.call;
    ended.operation = scene_sync.operation;
    ended.note = ICASH_NOTE_GIVEN_UP;
    ended.outcome = OUTCALL_OUTCOME_TIMEOUT;
    icash_sync_scene_fold(&icash_ended_entry, &ended, now_s);
}

void icash_sync_scene_tick(int64_t now_s, uint32_t missed, scene_answer answer) {
    icash_sync_world world = {.money = bench_money(), .venue = icash_sync_bench_venue()};
    icash_sync_clock clock = {.now_utc = now_s, .step_s = missed + 1u};
    clock_tick tick = {.missed = missed};
    icash_started started;
    bool open = scene_sync.operation != ICASH_SYNC_OPERATION_NONE;
    bool late = open && icash_sync_left_after(&scene_sync, ICASH_SYNC_COUNT_CALL, clock.step_s) == 0;
    bool chosen = !open && icash_sync_pick(&scene_sync, &world, &clock, &started);
    icash_sync_scene_fold(&clock_tick_entry, &tick, now_s);
    if (late) give_up(now_s);
    if (!chosen) return;
    icash_sync_scene_fold(&icash_started_entry, &started, now_s);
    record(&started, now_s);
    answer_call(&started, now_s, answer);
}

void icash_sync_scene_run(int64_t from_s, int64_t to_s, scene_answer answer) {
    for (int64_t now = from_s; now < to_s; now++) icash_sync_scene_tick(now, 0, answer);
}

uint32_t icash_sync_scene_count(void) {
    return scene_used;
}

const scene_call *icash_sync_scene_nth_from(int64_t from_s, uint32_t nth) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < scene_used; index++) {
        if (scene_log[index].at_utc < from_s) continue;
        if (seen++ == nth) return &scene_log[index];
    }
    return NULL;
}

uint16_t scene_op_from(int64_t from_s, uint32_t nth) {
    const scene_call *call = icash_sync_scene_nth_from(from_s, nth);
    return call == NULL ? (uint16_t)ICASH_SYNC_OPERATION_NONE : call->operation;
}

uint32_t icash_sync_scene_between(uint16_t operation, int64_t from_s, int64_t to_s) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < scene_used; index++) {
        const scene_call *call = &scene_log[index];
        bool kind = operation == ICASH_SYNC_OPERATION_NONE || call->operation == operation;
        if (kind && call->at_utc >= from_s && call->at_utc < to_s) count++;
    }
    return count;
}

uint32_t scene_most_in_window(uint16_t operation, int64_t window_s) {
    uint32_t most = 0;
    for (uint32_t index = 0; index < scene_used; index++) {
        uint32_t count = icash_sync_scene_between(operation, scene_log[index].at_utc, scene_log[index].at_utc + window_s);
        if (count > most) most = count;
    }
    return most;
}
