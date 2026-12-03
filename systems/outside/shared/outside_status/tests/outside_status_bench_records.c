#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

static void pack(outside_status_bench_sample *sample, uint16_t kind, const void *record, uint32_t size) {
    memset(sample, 0, sizeof *sample);
    sample->kind = kind;
    sample->length = size;
    memcpy(sample->bytes, record, size);
}

void outside_status_bench_start_sample(unsigned adapter, uint32_t call, outside_status_bench_sample *sample) {
    icash_started icash = {.call = call, .operation = ICASH_OP_ITEMS};
    d1_started website = {.call = call, .operation = D1_OP_EVENTS};
    viva_started viva = {.call = call, .operation = VIVA_OP_SALES};
    signin_fetch_status fetch = {.call = call, .phase = SIGNIN_STARTED, .reason = SIGNIN_SCHEDULE};
    memset(sample, 0, sizeof *sample);
    if (adapter == OUTSIDE_STATUS_ICASH) pack(sample, ICASH_STARTED, &icash, sizeof icash);
    if (adapter == OUTSIDE_STATUS_D1) pack(sample, D1_STARTED, &website, sizeof website);
    if (adapter == OUTSIDE_STATUS_VIVA) pack(sample, VIVA_STARTED, &viva, sizeof viva);
    if (adapter == OUTSIDE_STATUS_ACCESS) pack(sample, SYNC_SIGNIN_FETCH_STATUS, &fetch, sizeof fetch);
}

static void icash_end(const outside_status_bench_result *end, outside_status_bench_sample *sample) {
    icash_ended ended = {.call = end->call, .operation = end->operation, .note = end->note, .outcome = end->outcome,
                         .http_status = end->http_status};
    icash_done done = {.answer = end->answer, .skipped = end->skipped};
    memcpy(ended.done, &done, sizeof done);
    pack(sample, ICASH_ENDED, &ended, sizeof ended);
}

static void viva_end(const outside_status_bench_result *end, outside_status_bench_sample *sample) {
    viva_ended ended = {.call = end->call, .operation = end->operation, .note = end->note, .outcome = end->outcome,
                        .http_status = end->http_status};
    viva_done done = {.answer = end->answer, .skipped = end->skipped};
    memcpy(ended.done, &done, sizeof done);
    pack(sample, VIVA_ENDED, &ended, sizeof ended);
}

static void d1_end(const outside_status_bench_result *end, outside_status_bench_sample *sample) {
    d1_ended ended = {.call = end->call, .operation = end->operation, .outcome = end->outcome,
                      .http_status = end->http_status};
    d1_done_page done = {.verdict = end->answer, .skipped = (uint16_t)end->skipped};
    memcpy(ended.done, &done, sizeof done);
    pack(sample, D1_ENDED, &ended, sizeof ended);
}

static void fetch_end(const outside_status_bench_result *end, outside_status_bench_sample *sample) {
    signin_fetch_status status = {.call = end->call, .phase = SIGNIN_ENDED, .reason = SIGNIN_SCHEDULE,
                                  .outcome = end->outcome, .http_status = end->http_status};
    pack(sample, SYNC_SIGNIN_FETCH_STATUS, &status, sizeof status);
}

void outside_status_bench_end_sample(unsigned adapter, const outside_status_bench_result *end,
                                     outside_status_bench_sample *sample) {
    memset(sample, 0, sizeof *sample);
    if (adapter == OUTSIDE_STATUS_ICASH) icash_end(end, sample);
    if (adapter == OUTSIDE_STATUS_VIVA) viva_end(end, sample);
    if (adapter == OUTSIDE_STATUS_D1) d1_end(end, sample);
    if (adapter == OUTSIDE_STATUS_ACCESS) fetch_end(end, sample);
}

static bool fold_sample(const outside_status_bench_sample *sample, int64_t time_us) {
    if (sample->length == 0) return false;
    return outside_status_bench_fold_at(sample->kind, sample->bytes, sample->length, time_us) == EVTEST_OK;
}

bool outside_status_bench_start(unsigned adapter, uint32_t call, int64_t seconds) {
    outside_status_bench_sample sample;
    outside_status_bench_start_sample(adapter, call, &sample);
    return fold_sample(&sample, outside_status_bench_us(seconds));
}

bool outside_status_bench_end(unsigned adapter, const outside_status_bench_result *end) {
    outside_status_bench_sample sample;
    outside_status_bench_end_sample(adapter, end, &sample);
    return fold_sample(&sample, end->time_us);
}

bool outside_status_bench_restart(int64_t seconds) {
    ev_started started = {.starts = 2};
    return outside_status_bench_fold_at(EV_KIND_STARTED, &started, sizeof started, outside_status_bench_us(seconds)) == EVTEST_OK;
}

outside_status_bench_result outside_status_bench_done(uint32_t call, uint8_t outcome, int64_t seconds) {
    outside_status_bench_result end = {.call = call, .operation = 1, .outcome = outcome,
                                    .time_us = outside_status_bench_us(seconds)};
    return end;
}
