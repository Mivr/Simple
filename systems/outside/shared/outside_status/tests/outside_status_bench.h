#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STATUS_TESTS_OUTSIDE_STATUS_BENCH_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STATUS_TESTS_OUTSIDE_STATUS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/outside/shared/outside_status/outside_status.h"

enum { BENCH_NOW_S = 1830000000, BENCH_MICROSECONDS = 1000000, BENCH_SAMPLE_BYTES = 64 };

typedef struct outside_status_bench_result {
    uint32_t call;
    uint16_t operation;
    uint8_t note;
    uint8_t outcome;
    uint8_t answer;
    uint16_t http_status;
    uint32_t skipped;
    int64_t time_us;
} outside_status_bench_result;

typedef struct outside_status_bench_sample {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[BENCH_SAMPLE_BYTES];
} outside_status_bench_sample;

bool outside_status_bench_open(void);
bool outside_status_bench_reset(void);
evtest_kit *outside_status_bench_kit(void);
const outside_status_status *outside_status_bench_state(void);
const outside_status_adapter *outside_status_bench_adapter(unsigned adapter);
evtest_rc outside_status_bench_fold_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us);
evtest_rc outside_status_bench_fold_checked(uint16_t kind, const void *bytes, uint32_t length);
evtest_rc outside_status_bench_preset(const outside_status_status *image);

int64_t outside_status_bench_us(int64_t seconds);
void outside_status_bench_start_sample(unsigned adapter, uint32_t call, outside_status_bench_sample *sample);
void outside_status_bench_end_sample(unsigned adapter, const outside_status_bench_result *end,
                                     outside_status_bench_sample *sample);
bool outside_status_bench_start(unsigned adapter, uint32_t call, int64_t seconds);
bool outside_status_bench_end(unsigned adapter, const outside_status_bench_result *end);
bool outside_status_bench_restart(int64_t seconds);
outside_status_bench_result outside_status_bench_done(uint32_t call, uint8_t outcome, int64_t seconds);

#endif
