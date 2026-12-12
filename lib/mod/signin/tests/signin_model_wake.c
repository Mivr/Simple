#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/tests/signin_bench.h"
#include "lib/mod/signin/tests/signin_model.h"

enum { MODEL_WINDOW_S = 60, MODEL_KEYS_MAX_AGE_S = 86400 };

static uint32_t window_wait(const signin_limiter *limiter) {
    if (limiter->lines == 0u || limiter->window_left_s == 0u) return 0;
    if (limiter->fresh != 0u) return 1;
    return limiter->window_left_s > MODEL_WINDOW_S ? MODEL_WINDOW_S : limiter->window_left_s;
}

static uint32_t age_wait(const signin_store *keys) {
    if (keys->age_known != 1u || keys->age_s >= MODEL_KEYS_MAX_AGE_S) return 0;
    return MODEL_KEYS_MAX_AGE_S - keys->age_s;
}

static uint32_t model_need(const signin_model *model) {
    uint32_t window = window_wait(&model->state.limiter);
    uint32_t age = age_wait(&model->state.keys);
    if (window == 0u) return age;
    if (age == 0u) return window;
    return window < age ? window : age;
}

typedef struct model_step {
    uint16_t kind;
    uint16_t reserved;
    uint32_t before;
    const signin_bench_record *record;
} model_step;

static bool expected_wake(const signin_model *model, model_step step, clock_wake *wake) {
    uint32_t need = model_need(model);
    uint16_t kind = step.kind;
    uint32_t before = step.before;
    const signin_bench_record *record = step.record;
    clock_tick tick;
    memset(wake, 0, sizeof *wake);
    if (need == 0u) return false;
    if (kind == SIGNIN_BENCH_TICK) {
        memcpy(&tick, record->bytes, sizeof tick);
        *wake = (clock_wake){.after_s = need, .from_s = tick.at_s};
        return true;
    }
    if (kind != SIGNIN_BENCH_RECEIVED && kind != SIGNIN_BENCH_REFUSED) return false;
    if (before != 0u && need >= before) return false;
    *wake = (clock_wake){.after_s = 1, .from_s = 0};
    return true;
}

static void fold_into(signin_model *model, const clock_wake *wake) {
    ev_head head = {.len = sizeof *wake, .kind = SIGNIN_BENCH_WAKE};
    unsigned char bytes[sizeof *wake];
    memcpy(bytes, wake, sizeof bytes);
    signin_model_fold(model, &head, bytes);
}

bool signin_model_woke(signin_model *model, uint16_t kind, const signin_bench_record *record, uint32_t before) {
    const evtest *bench = &signin_bench_kit()->bench;
    clock_wake expected;
    evtest_wake_record posted;
    model_step step = {.kind = kind, .reserved = 0, .before = before, .record = record};
    bool wanted = expected_wake(model, step, &expected);
    if (evtest_wake_count(bench) != (wanted ? 1u : 0u)) return false;
    if (!wanted) return true;
    if (!evtest_wake(bench, 0, &posted)) return false;
    if (posted.after_s != expected.after_s || posted.from_s != expected.from_s) return false;
    fold_into(model, &expected);
    return true;
}

bool signin_model_due(signin_model *model) {
    clock_wake due = {.after_s = 1, .from_s = 0};
    if (signin_bench_fold_wake(1) != EVTEST_OK) return false;
    fold_into(model, &due);
    return true;
}
