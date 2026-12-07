#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { MICROS = 1000000, ROW_GAP_S = 60, DAY_S = 86400 };

static d1_sync_sync scene_sync;
static scene_site scene_place;
static scene_call scene_log[SCENE_CALLS_CAP];
static uint32_t scene_used;
static uint64_t scene_seq;

bool d1_sync_scene_open(void) {
    memset(&scene_sync, 0, sizeof scene_sync);
    memset(&scene_place, 0, sizeof scene_place);
    memset(scene_log, 0, sizeof scene_log);
    scene_used = 0;
    scene_seq = 0;
    scene_place.rows = SCENE_ROWS;
    scene_place.calendar = 1;
    for (uint32_t tag = 1; tag <= SCENE_ROWS_MAX; tag++) {
        scene_place.row_ms[tag] = ((int64_t)BENCH_NOW - DAY_S + (int64_t)tag * ROW_GAP_S) * 1000;
    }
    return d1_sync_bench_reset();
}

d1_sync_sync *scene_state(void) {
    return &scene_sync;
}

scene_site *scene_world(void) {
    return &scene_place;
}

int64_t scene_row_ms(uint8_t tag) {
    return tag <= SCENE_ROWS_MAX ? scene_place.row_ms[tag] : 0;
}

void scene_fold(const ev_entry *entry, const void *payload, int64_t now_s) {
    const ev_selector *selector = &d1_sync_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *row = &selector->folds[index];
        ev_head head = {.len = row->least, .kind = row->kind, .seq = ++scene_seq, .time_us = now_s * MICROS};
        if (row->entry == entry) row->fold(&scene_sync, &head, payload);
    }
}

static void record(const d1_started *started, int64_t now_s) {
    scene_call *call;
    if (scene_used >= SCENE_CALLS_CAP) return;
    call = &scene_log[scene_used++];
    call->at_utc = now_s;
    call->operation = started->operation;
    call->call = started->call;
    memcpy(call->arg, started->arg, sizeof call->arg);
}

static void answer_call(int64_t now_s, scene_answer answer) {
    const scene_call *call = &scene_log[scene_used - 1u];
    d1_ended ended;
    scene_site_answer(call, &ended);
    if (answer != NULL) answer(call, &ended);
    if (ended.call == 0) return;
    d1_sync_scene_settle(call, &ended);
    scene_fold(&d1_ended_entry, &ended, now_s);
}

static void give_up(int64_t now_s) {
    d1_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = scene_sync.call;
    ended.operation = scene_sync.operation;
    ended.outcome = OUTCALL_OUTCOME_TIMEOUT;
    scene_fold(&d1_ended_entry, &ended, now_s);
}

void d1_sync_scene_tick(int64_t now_s, uint32_t missed, scene_answer answer) {
    d1_sync_clock clock = {.now_utc = now_s, .step_s = missed + 1u};
    clock_tick tick = {.missed = missed};
    d1_started started;
    bool open = scene_sync.operation != D1_SYNC_OPERATION_NONE;
    bool late = open && d1_sync_left_after(&scene_sync, D1_SYNC_COUNT_CALL, clock.step_s) == 0;
    bool chosen = !open && d1_sync_pick(&scene_sync, bench_venue(), &clock, &started);
    scene_fold(&clock_tick_entry, &tick, now_s);
    if (late) give_up(now_s);
    if (!chosen || scene_used >= SCENE_CALLS_CAP) return;
    scene_fold(&d1_started_entry, &started, now_s);
    record(&started, now_s);
    answer_call(now_s, answer);
}

void scene_run(int64_t from_s, int64_t to_s, scene_answer answer) {
    for (int64_t now = from_s; now < to_s; now++) d1_sync_scene_tick(now, 0, answer);
}

uint32_t scene_count(void) {
    return scene_used;
}

const scene_call *scene_nth_from(int64_t from_s, uint32_t nth) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < scene_used; index++) {
        if (scene_log[index].at_utc < from_s) continue;
        if (seen++ == nth) return &scene_log[index];
    }
    return NULL;
}

uint16_t d1_sync_scene_op_from(int64_t from_s, uint32_t nth) {
    const scene_call *call = scene_nth_from(from_s, nth);
    return call == NULL ? (uint16_t)D1_SYNC_OPERATION_NONE : call->operation;
}

uint32_t scene_between(uint16_t operation, int64_t from_s, int64_t to_s) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < scene_used; index++) {
        const scene_call *call = &scene_log[index];
        bool kind = operation == D1_SYNC_OPERATION_NONE || call->operation == operation;
        if (kind && call->at_utc >= from_s && call->at_utc < to_s) count++;
    }
    return count;
}

uint32_t d1_sync_scene_most_in_window(uint16_t operation, int64_t window_s) {
    uint32_t most = 0;
    for (uint32_t index = 0; index < scene_used; index++) {
        uint32_t count = scene_between(operation, scene_log[index].at_utc, scene_log[index].at_utc + window_s);
        if (count > most) most = count;
    }
    return most;
}
