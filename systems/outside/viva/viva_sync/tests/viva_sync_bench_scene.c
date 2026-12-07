#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { MICROS = 1000000 };

static viva_sync_sync scene_sync;
static scene_call scene_log[SCENE_CALLS_CAP];
static uint32_t scene_used;
static uint64_t scene_seq;

bool viva_sync_scene_open(void) {
    memset(&scene_sync, 0, sizeof scene_sync);
    memset(scene_log, 0, sizeof scene_log);
    scene_used = 0;
    scene_seq = 0;
    return viva_sync_bench_reset();
}

viva_sync_sync *viva_sync_scene_state(void) {
    return &scene_sync;
}

void viva_sync_scene_fold(const ev_entry *entry, const void *payload, int64_t now_s) {
    const ev_selector *selector = &viva_sync_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *row = &selector->folds[index];
        ev_head head = {.len = row->least, .kind = row->kind, .seq = ++scene_seq, .time_us = now_s * MICROS};
        if (row->entry == entry) row->fold(&scene_sync, &head, payload);
    }
}

static scene_call *record(const viva_started *started, int64_t now_s) {
    scene_call *call;
    if (scene_used >= SCENE_CALLS_CAP) return NULL;
    call = &scene_log[scene_used++];
    call->at_utc = now_s;
    call->operation = started->operation;
    call->call = started->call;
    memcpy(&call->arg, started->arg, sizeof call->arg);
    return call;
}

static void fill_default(viva_ended *ended) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_DATA, VIVA_DONE_LIST_COMPLETE, 0);
    viva_done_token token = bench_token(BENCH_LIFE_S);
    if (ended->operation == VIVA_OP_TOKEN) {
        memcpy(ended->done, &token, sizeof ended->done);
        return;
    }
    memcpy(ended->done, &done, sizeof ended->done);
}

static void answer_call(const viva_started *started, scene_call *call, int64_t now_s, scene_answer answer) {
    outcall_done done;
    viva_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = started->call;
    ended.operation = started->operation;
    fill_default(&ended);
    if (answer != NULL && call != NULL) answer(call, &ended);
    if (call != NULL) call->outcome = ended.outcome;
    if (ended.call == 0) return;
    memset(&done, 0, sizeof done);
    done.call = started->call;
    done.service = VIVA_SYNC_SERVICE;
    done.operation = started->operation;
    done.outcome = ended.outcome;
    viva_sync_scene_fold(&outcall_done_entry, &done, now_s);
    viva_sync_scene_fold(&viva_ended_entry, &ended, now_s);
}

static void give_up(int64_t now_s) {
    viva_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = scene_sync.call;
    ended.operation = scene_sync.operation;
    ended.note = VIVA_NOTE_GIVEN_UP;
    ended.outcome = OUTCALL_OUTCOME_TIMEOUT;
    viva_sync_scene_fold(&viva_ended_entry, &ended, now_s);
}

void scene_tick(int64_t now_s, uint32_t missed, scene_answer answer) {
    viva_sync_world world = {.money = viva_sync_bench_money(), .venue = viva_sync_bench_venue(), .now_utc = now_s};
    viva_sync_clock clock = {.now_utc = now_s, .step_s = missed + 1u};
    clock_tick tick = {.missed = missed};
    viva_started started;
    bool open = scene_sync.operation != VIVA_SYNC_OPERATION_NONE;
    bool late = open && viva_sync_left_after(&scene_sync, VIVA_SYNC_COUNT_CALL, clock.step_s) == 0;
    bool chosen = !open && viva_sync_pick(&scene_sync, &world, &clock, &started);
    viva_sync_scene_fold(&clock_tick_entry, &tick, now_s);
    if (late) give_up(now_s);
    if (!chosen) return;
    viva_sync_scene_fold(&viva_started_entry, &started, now_s);
    answer_call(&started, record(&started, now_s), now_s, answer);
}

void viva_sync_scene_run(int64_t from_s, int64_t to_s, int64_t step_s, scene_answer answer) {
    for (int64_t now = from_s; now < to_s; now += step_s) scene_tick(now, (uint32_t)(step_s - 1), answer);
}

uint32_t viva_sync_scene_count(void) {
    return scene_used;
}

const scene_call *scene_nth(uint32_t nth) {
    return nth < scene_used ? &scene_log[nth] : NULL;
}

uint32_t viva_sync_scene_between(uint16_t operation, int64_t from_s, int64_t to_s) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < scene_used; index++) {
        const scene_call *call = &scene_log[index];
        bool kind = operation == VIVA_OP_NONE || call->operation == operation;
        if (kind && call->at_utc >= from_s && call->at_utc < to_s) count++;
    }
    return count;
}

uint32_t scene_passes_between(int64_t from_s, int64_t to_s) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < scene_used; index++) {
        const scene_call *call = &scene_log[index];
        if (call->operation != VIVA_OP_SALES || (call->arg.flags & VIVA_ARG_FIRST_WINDOW) == 0) continue;
        if (call->at_utc >= from_s && call->at_utc < to_s) count++;
    }
    return count;
}
