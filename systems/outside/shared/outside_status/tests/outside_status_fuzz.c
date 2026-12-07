#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/outside/shared/outside_status/tests/outside_status_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 1, RECORD_BYTES = 8, STORED_MAX = 12, KIND_COUNT = 8, PAYLOAD_BYTES = 64 };

static model_status model;

static void require(bool holds) {
    if (!holds) abort();
}

static int64_t pick_time(uint8_t selector) {
    const int64_t times[] = {BENCH_NOW_S * (int64_t)BENCH_MICROSECONDS, INT64_MIN, INT64_MAX, 0, -1, 3000000, 1999999};
    return times[selector % (sizeof times / sizeof times[0])];
}

static uint32_t pick_call(uint8_t selector) {
    const uint32_t calls[] = {1, 2, 3, 0, UINT32_MAX};
    return calls[selector % (sizeof calls / sizeof calls[0])];
}

static uint32_t pick_skipped(uint8_t selector) {
    const uint32_t counts[] = {0, 1, 100, UINT32_MAX};
    return counts[selector % (sizeof counts / sizeof counts[0])];
}

static const uint16_t kinds[KIND_COUNT] = {EV_KIND_STARTED, ICASH_STARTED, ICASH_ENDED, SYNC_SIGNIN_FETCH_STATUS,
                                           D1_STARTED, D1_ENDED, VIVA_STARTED, VIVA_ENDED};

static uint32_t build_ended(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    outside_status_bench_result end = {.call = pick_call(record[1]), .operation = (uint16_t)(record[2] % 12u),
                                       .note = record[3] % 5u, .outcome = record[4] < 128 ? (uint8_t)(record[4] % 11u) : record[4], .answer = record[5] % 9u,
                                       .http_status = (record[7] & 4u) != 0 ? 403u : 0u,
                                       .skipped = pick_skipped(record[7])};
    outside_status_bench_sample sample;
    if (kind == ICASH_ENDED) outside_status_bench_end_sample(OUTSIDE_STATUS_ICASH, &end, &sample);
    else if (kind == VIVA_ENDED) outside_status_bench_end_sample(OUTSIDE_STATUS_VIVA, &end, &sample);
    else outside_status_bench_end_sample(OUTSIDE_STATUS_D1, &end, &sample);
    memcpy(payload, sample.bytes, sample.length);
    return sample.length;
}

static uint32_t build_fetch(const uint8_t *record, unsigned char *payload) {
    signin_fetch_status status = {.call = pick_call(record[1]), .phase = record[2] % 4u, .outcome = record[4],
                                  .http_status = (uint16_t)record[7]};
    memcpy(payload, &status, sizeof status);
    return sizeof status;
}

static uint32_t build(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    uint32_t call = pick_call(record[1]);
    if (kind == EV_KIND_STARTED) {
        ev_started started = {.starts = record[1]};
        memcpy(payload, &started, sizeof started);
        return sizeof started;
    }
    if (kind == SYNC_SIGNIN_FETCH_STATUS) return build_fetch(record, payload);
    if (kind == ICASH_ENDED || kind == D1_ENDED || kind == VIVA_ENDED) return build_ended(kind, record, payload);
    memcpy(payload, &call, sizeof call);
    return kind == ICASH_STARTED ? sizeof(icash_started) : kind == D1_STARTED ? sizeof(d1_started) : sizeof(viva_started);
}

static void apply_record(const uint8_t *record) {
    unsigned char payload[PAYLOAD_BYTES];
    uint16_t kind = kinds[record[0] % KIND_COUNT];
    int64_t time_us = pick_time(record[6]);
    uint32_t length;
    memset(payload, 0, sizeof payload);
    length = build(kind, record, payload);
    require(outside_status_bench_fold_at(kind, payload, length, time_us) == EVTEST_OK);
    outside_status_model_apply(&model, kind, payload, time_us);
    require(outside_status_model_matches(&model, outside_status_bench_state()));
}

static void check_lines(void) {
    outside_status_line line;
    for (unsigned adapter = 0; adapter < OUTSIDE_STATUS_ADAPTERS; adapter++) {
        const model_adapter *expected = &model.adapters[adapter];
        require(outside_status_line_of(outside_status_bench_state(), adapter, &line));
        require(line.last_ok_utc == expected->last_ok && line.last_failure_utc == expected->last_failure);
        require(line.in_flight == (expected->call != 0 ? 1u : 0u) && line.last_outcome == expected->outcome);
        require(line.skipped_records == (expected->skipped > OUTSIDE_STATUS_SKIPPED_MAX ? OUTSIDE_STATUS_SKIPPED_MAX : expected->skipped));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count;
    if (size < HEADER_BYTES) return 0;
    count = data[0] % (STORED_MAX + 1u);
    if (count > (size - HEADER_BYTES) / RECORD_BYTES) count = (size - HEADER_BYTES) / RECORD_BYTES;
    require(outside_status_bench_reset());
    memset(&model, 0, sizeof model);
    for (size_t index = 0; index < count; index++) apply_record(data + HEADER_BYTES + index * RECORD_BYTES);
    check_lines();
    require(evtest_kit_refold(outside_status_bench_kit()) == EVTEST_OK);
    require(outside_status_model_matches(&model, outside_status_bench_state()));
    return 0;
}
