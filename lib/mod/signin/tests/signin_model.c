#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/fmt/keyset/keyset.h"
#include "lib/mod/signin/tests/signin_bench.h"
#include "lib/mod/signin/tests/signin_model.h"

void signin_model_reset(signin_model *model) {
    memset(model, 0, sizeof *model);
}

static caller_check check_in(const unsigned char *payload) {
    caller_check check;
    memcpy(&check, payload + offsetof(http_received, check), sizeof check);
    return check;
}

static bool limiter_writes(signin_limiter *limiter, uint32_t *shown) {
    if (limiter->window_left_s == 0u || limiter->lines == 0u) {
        limiter->window_left_s = 60;
        limiter->lines = 0;
        limiter->fresh = 1;
    }
    if (limiter->lines < 10u) {
        limiter->lines = limiter->lines + 1u;
        *shown = limiter->suppressed;
        limiter->suppressed = 0;
        return true;
    }
    limiter->suppressed = limiter->suppressed == UINT32_MAX ? UINT32_MAX : limiter->suppressed + 1u;
    return false;
}

static void limiter_ticks(signin_limiter *limiter, uint32_t missed) {
    uint32_t left = limiter->window_left_s > 60u ? 60u : limiter->window_left_s;
    if (limiter->fresh != 0u) {
        limiter->fresh = 0;
    } else if ((uint64_t)missed + 1u >= left) {
        left = 0;
    } else {
        left = left - missed - 1u;
    }
    limiter->window_left_s = left;
    limiter->wake_s = 0;
}

static uint64_t first_step(const signin_store *keys, const ev_head *head, uint64_t step) {
    int64_t now_s;
    if (keys->age_s != 0u || keys->store.fetched_utc <= 0 || head->time_us < 1000000) return step;
    now_s = head->time_us / 1000000;
    if (now_s - keys->store.fetched_utc < 1) return 1;
    return (uint64_t)(now_s - keys->store.fetched_utc) < step ? (uint64_t)(now_s - keys->store.fetched_utc) : step;
}

static void keys_age(signin_store *keys, const ev_head *head, uint32_t missed) {
    uint64_t age = (uint64_t)keys->age_s + first_step(keys, head, (uint64_t)missed + 1u);
    if (keys->age_known == 1u) keys->age_s = age > UINT32_MAX ? UINT32_MAX : (uint32_t)age;
}

static bool held_issuer(const signin_store *keys, const unsigned char *host, uint32_t bytes) {
    return keys->issuer_bytes >= 1u && keys->issuer_bytes <= 253u && keys->issuer_bytes == bytes &&
           memcmp(keys->issuer, host, bytes) == 0;
}

static void keys_issuer(signin_store *keys, const ev_head *head, const unsigned char *payload) {
    signin_issuer fixed;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.host_bytes < 1u || fixed.host_bytes > 253u || fixed.host_bytes > head->len - sizeof fixed) return;
    if (held_issuer(keys, payload + sizeof fixed, fixed.host_bytes)) return;
    memset(keys, 0, sizeof *keys);
    keys->issuer_bytes = fixed.host_bytes;
    memcpy(keys->issuer, payload + sizeof fixed, fixed.host_bytes);
}

static void keys_fetched(signin_store *keys, const ev_head *head, const unsigned char *payload) {
    signin_keys_fetched fixed;
    uint64_t tail = head->len - sizeof fixed;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.keys_bytes > 4u * 656u || fixed.keys_bytes % 656u != 0u) return;
    if ((uint64_t)fixed.issuer_bytes + fixed.keys_bytes > tail) return;
    if (!held_issuer(keys, payload + sizeof fixed, fixed.issuer_bytes)) return;
    memset(&keys->store, 0, sizeof keys->store);
    keys->store.n_keys = fixed.keys_bytes / 656u;
    memcpy(keys->store.key, payload + sizeof fixed + fixed.issuer_bytes, fixed.keys_bytes);
    keys->store.fetched_utc = head->time_us >= 1000000 ? head->time_us / 1000000 : 0;
    keys->age_s = 0;
    keys->age_known = 1;
}

static uint32_t missed_in(const unsigned char *payload) {
    clock_tick tick;
    memcpy(&tick, payload, sizeof tick);
    return tick.missed;
}

static void fold_request(signin_model *model, const unsigned char *payload) {
    caller_check check = check_in(payload);
    uint32_t shown = 0;
    if (check.present == 1u && check.checked == 1u) (void)limiter_writes(&model->state.limiter, &shown);
}

static void fold_wake(signin_limiter *limiter, const unsigned char *payload) {
    clock_wake wake;
    uint32_t asked;
    memcpy(&wake, payload, sizeof wake);
    asked = wake.after_s > 1u ? wake.after_s : 1u;
    if (limiter->wake_s == 0u || asked < limiter->wake_s) limiter->wake_s = asked;
}

void signin_model_fold(signin_model *model, const ev_head *head, const unsigned char *payload) {
    if (head->kind == SIGNIN_BENCH_WAKE) fold_wake(&model->state.limiter, payload);
    if (head->kind == SIGNIN_BENCH_RECEIVED || head->kind == SIGNIN_BENCH_REFUSED) fold_request(model, payload);
    if (head->kind == SIGNIN_BENCH_ISSUER) keys_issuer(&model->state.keys, head, payload);
    if (head->kind == SIGNIN_BENCH_FETCHED) keys_fetched(&model->state.keys, head, payload);
    if (head->kind == SIGNIN_BENCH_TICK) {
        keys_age(&model->state.keys, head, missed_in(payload));
        limiter_ticks(&model->state.limiter, missed_in(payload));
    }
    if (head->kind == EV_KIND_STARTED) memset(&model->state, 0, sizeof model->state);
}

signin_model_answer signin_model_answer_of(const signin_model *model, const ev_head *head,
                                           const unsigned char *payload) {
    signin_model_answer answer;
    caller_check check;
    signin_limiter limiter = model->state.limiter;
    memset(&answer, 0, sizeof answer);
    if (head->kind != SIGNIN_BENCH_RECEIVED && head->kind != SIGNIN_BENCH_REFUSED) return answer;
    check = check_in(payload);
    if (check.checked == 1u && check.verdict == 5u) answer.wanted = SIGNIN_NO_KEYS;
    if (check.checked == 1u && check.verdict == 7u) answer.wanted = SIGNIN_UNKNOWN_KEY;
    if (check.present == 1u && check.checked == 1u) answer.line = limiter_writes(&limiter, &answer.suppressed);
    return answer;
}

static bool state_agrees(const signin_model *model) {
    const signin_store *keys = signin_bench_keys();
    const signin_limiter *limiter = signin_bench_limiter();
    if (keys == NULL || memcmp(keys, &model->state.keys, sizeof *keys) != 0) return false;
    return limiter != NULL && memcmp(limiter, &model->state.limiter, sizeof *limiter) == 0;
}

static bool answer_agrees(const signin_model_answer *expected) {
    static char text[SIGNIN_BENCH_TEXT];
    static char tail[32];
    uint32_t lines = signin_bench_count(SIGNIN_BENCH_LINE);
    if (signin_bench_wanted() != expected->wanted) return false;
    if (signin_bench_count(SIGNIN_BENCH_WANTED) != (expected->wanted != 0u ? 1u : 0u)) return false;
    if (lines != (expected->line ? 1u : 0u)) return false;
    if (!expected->line) return true;
    if (!signin_bench_line(0, text, sizeof text) || strncmp(text, "clubd: access ", 14) != 0) return false;
    (void)snprintf(tail, sizeof tail, " suppressed=%u", expected->suppressed);
    return strlen(text) >= strlen(tail) && strcmp(text + strlen(text) - strlen(tail), tail) == 0;
}

bool signin_model_step(signin_model *model, uint16_t kind, const signin_bench_record *record, int64_t time_us) {
    ev_head head = {.len = record->length, .kind = kind, .time_us = time_us};
    signin_model_answer expected = signin_model_answer_of(model, &head, record->bytes);
    uint32_t before = model->state.limiter.wake_s;
    evtest_rc stepped = signin_bench_step(kind, record, time_us, true);
    if (stepped == EVTEST_INVALID) return state_agrees(model);
    if (stepped != EVTEST_OK) return false;
    signin_model_fold(model, &head, record->bytes);
    if (!signin_model_woke(model, kind, record, before)) return false;
    return answer_agrees(&expected) && state_agrees(model);
}

bool signin_model_stored(signin_model *model, uint16_t kind, const signin_bench_record *record, int64_t time_us) {
    ev_head head = {.len = record->length, .kind = kind, .time_us = time_us};
    evtest_rc folded = signin_bench_fold(kind, record, time_us, true);
    if (folded == EVTEST_INVALID) return state_agrees(model);
    if (folded != EVTEST_OK) return false;
    signin_model_fold(model, &head, record->bytes);
    if (!signin_model_due(model)) return false;
    return state_agrees(model);
}

bool signin_model_started(signin_model *model, uint64_t starts, int64_t time_us) {
    ev_head head = {.kind = EV_KIND_STARTED, .time_us = time_us};
    if (signin_bench_start(starts, time_us) != EVTEST_OK) return false;
    signin_model_fold(model, &head, NULL);
    return state_agrees(model) && evtest_output_count(&signin_bench_kit()->bench) == 0u;
}
