#ifndef SYSTEMS_MONEY_MONEY_FORECAST_TESTS_FORECAST_BENCH_H
#define SYSTEMS_MONEY_MONEY_FORECAST_TESTS_FORECAST_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/forecast/forecast.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_SLOT = 1,
    BENCH_NIGHT = 20800,
    BENCH_MADE = 1790000000,
    BENCH_EXPECTED = 123450
};

typedef struct bench_answer {
    uint8_t outcome;
    uint8_t reason;
    int32_t night;
    const forecast_record *replaced;
} bench_answer;

bool forecast_bench_open(void);
evtest_kit *forecast_bench_kit(void);
const forecast_nights *bench_nights(void);
void forecast_bench_refusing(bool refusing);

forecast_record bench_record(int32_t night, int64_t expected_cents, int64_t made_utc);
forecast_record bench_every_part(int32_t night, int64_t made_utc);
call_request forecast_bench_call(void);
money_forecast_put bench_put_of(const forecast_record *record);

evtest_rc forecast_bench_put(const money_forecast_put *put, int64_t time_us, bool step);
evtest_rc bench_put_at(const forecast_record *record, bool step);
bool bench_store(const forecast_record *record);
bool bench_store_at(const forecast_record *record, int64_t time_us);
bool bench_clear(int32_t night);
bool forecast_bench_reject(void);
bool forecast_bench_fill(uint32_t count, int32_t first_night);
bool forecast_bench_preset(const forecast_nights *nights);

uint32_t forecast_bench_count(void);
uint16_t forecast_bench_kind(uint32_t index);
bool bench_is_set(uint32_t index, const forecast_record *record);
bool forecast_bench_is_rejected(uint32_t index, int32_t night, uint8_t reason);
bool forecast_bench_is_answered(uint32_t index, const bench_answer *answer);
bool bench_only_answer(const bench_answer *answer);
bool forecast_bench_refused_with(int32_t night, uint8_t reason);
uint8_t bench_reason_of(uint32_t index);

#endif
