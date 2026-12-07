#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/forecast/tests/forecast_bench.h"
#include "systems/money/money/forecast/tests/forecast_direct.h"
#include "systems/money/money/forecast/tests/forecast_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, OPS_MAX = 3, MICROS = 1000000 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} reader;

static forecast_nights expected;
static forecast_nights preset;
static model_output predicted;
static direct_sink sink;

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(reader *input) {
    return input->place < input->size ? input->data[input->place++] : 0u;
}

static uint64_t next_u64(reader *input) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < 8u; index++) value |= (uint64_t)next_byte(input) << (8u * index);
    return value;
}

static int32_t boundary_night(uint64_t raw) {
    static const int32_t nights[] = {MONEY_NIGHT_MIN - 1, MONEY_NIGHT_MIN, MONEY_NIGHT_MAX, MONEY_NIGHT_MAX + 1};
    return nights[raw % (sizeof nights / sizeof nights[0])];
}

static int32_t pick_night(reader *input) {
    uint8_t variant = next_byte(input) % 8u;
    uint64_t raw = next_u64(input);
    if (variant == 0) return BENCH_NIGHT + (int32_t)(raw % 6u);
    if (variant == 1) return INT32_MIN;
    if (variant == 2) return INT32_MAX;
    if (variant == 3) return 0;
    if (variant == 4) return boundary_night(raw);
    if (variant == 5) return (int32_t)raw;
    if (variant == 6) return BENCH_NIGHT + (int32_t)(raw % 1100u);
    return expected.n_nights > 0u ? expected.record[raw % (expected.n_nights < FORECAST_CAP ? expected.n_nights : FORECAST_CAP)].night
                                  : BENCH_NIGHT;
}

static int64_t pick_cents(reader *input) {
    static const int64_t fixed[] = {0, 1, 5000, 120000, MONEY_FORECAST_MAX_CENTS, MONEY_FORECAST_MAX_CENTS + 1, -1,
                                    INT64_MAX, INT64_MIN, INT64_MAX / 2};
    uint8_t variant = next_byte(input);
    return fixed[variant % (sizeof fixed / sizeof fixed[0])];
}

static int64_t pick_time(reader *input) {
    uint8_t variant = next_byte(input) % 8u;
    int64_t offset = (int64_t)(next_byte(input) % 3u) - 1;
    if (variant == 0) return INT64_MIN;
    if (variant == 1) return 0;
    if (variant == 2) return -(int64_t)MICROS;
    if (variant == 3) return (INT64_MAX / MICROS) * MICROS;
    if (variant == 4) return (int64_t)(BENCH_MADE + offset) * MICROS;
    return (int64_t)(BENCH_MADE + 50 + offset) * MICROS;
}

static forecast_record pick_record(reader *input) {
    forecast_record record = bench_record(pick_night(input), pick_cents(input), 0);
    record.has = next_byte(input);
    record.source = next_byte(input);
    record.low_cents = pick_cents(input);
    record.high_cents = pick_cents(input);
    record.bar_cents = pick_cents(input);
    record.door_cents = pick_cents(input);
    return record;
}

static void stored_record(reader *input) {
    uint8_t kind = next_byte(input) % 4u;
    forecast_record record = pick_record(input);
    int64_t time_us = pick_time(input);
    if (kind <= 1u) {
        require(bench_store_at(&record, time_us));
        model_fold_set(&expected, &record, time_us);
    } else if (kind == 2u) {
        require(bench_clear(record.night));
        model_fold_cleared(&expected, record.night);
    } else {
        require(forecast_bench_reject());
        model_fold_rejected(&expected);
    }
}

static void compare_outputs(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    require(forecast_bench_count() == predicted.count);
    for (uint32_t index = 0; index < predicted.count; index++) {
        require(evtest_output(&forecast_bench_kit()->bench, index, &head, &payload));
        require(head.kind == predicted.record[index].kind && head.len == predicted.record[index].length);
        require(memcmp(payload, predicted.record[index].bytes, head.len) == 0);
    }
}

static void compare_state(void) {
    require(memcmp(bench_nights(), &expected, sizeof expected) == 0);
}

static money_forecast_put pick_put(reader *input) {
    forecast_record record = pick_record(input);
    uint8_t variant = next_byte(input) % 8u;
    money_forecast_put put = bench_put_of(&record);
    if (variant == 1u) put.call.ticket.tool = CALL_TOOL_MAX + 1;
    if (variant == 2u) put.call.ticket.caller = 0;
    if (variant == 3u) put.call.address.slot = CALL_SLOT_MAX + 1;
    if (variant == 4u) put.call.address.system = 0;
    if (variant == 5u && expected.n_nights > 0u) put = bench_put_of(&expected.record[0]);
    return put;
}

static void run_put(reader *input) {
    money_forecast_put put = pick_put(input);
    model_request request = {.put = &put, .time_us = pick_time(input)};
    forecast_model_put(&expected, &request, &predicted);
    require(forecast_bench_put(&put, request.time_us, false) == EVTEST_OK);
    compare_outputs();
    require(evtest_kit_fold_outputs(forecast_bench_kit()) == EVTEST_OK);
    model_fold_output(&expected, &predicted, request.time_us);
    compare_state();
}

static void run_direct(reader *input) {
    money_forecast_put put = pick_put(input);
    model_request request = {.put = &put, .time_us = pick_time(input)};
    put.reserved[next_byte(input) % 3u] = (uint8_t)(next_byte(input) % 2u);
    put.call.args_bytes = next_byte(input) % 2u == 0u ? 0u : CALL_ARGS_MAX + 1u;
    forecast_model_put(&expected, &request, &predicted);
    forecast_direct_put(&put, bench_nights(), request.time_us, &sink);
    require(sink.commits == predicted.count);
    for (uint32_t index = 0; index < predicted.count; index++) {
        require(sink.kinds[index] == predicted.record[index].kind);
        require(memcmp(sink.bytes[index], predicted.record[index].bytes, predicted.record[index].length) == 0);
    }
}

static void preset_table(uint8_t choice) {
    static const uint32_t sizes[] = {0, 0, 3, 64, 1023, 1024, 1024, 1024};
    uint32_t count = sizes[choice % 8u];
    memset(&preset, 0, sizeof preset);
    for (uint32_t index = 0; index < count; index++) preset.record[index] = bench_record(BENCH_NIGHT + (int32_t)index * 2, 1000 + index, BENCH_MADE);
    preset.n_nights = count;
    if (choice % 8u == 7u) preset.n_nights = UINT32_MAX;
    require(forecast_bench_preset(&preset));
    expected = preset;
}

static void refold_case(void) {
    require(evtest_kit_refold(forecast_bench_kit()) == EVTEST_OK);
    compare_state();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {data, size, 0};
    uint8_t header = next_byte(&input);
    uint32_t stored = next_byte(&input) % (STORED_MAX + 1u);
    require(forecast_bench_open());
    memset(&expected, 0, sizeof expected);
    if ((header & 2u) != 0u) preset_table(next_byte(&input));
    for (uint32_t index = 0; index < stored; index++) stored_record(&input);
    compare_state();
    for (uint32_t index = 0; index <= (header >> 6) % OPS_MAX; index++) {
        if ((header & 4u) != 0u && index == 0u) run_direct(&input);
        else run_put(&input);
    }
    if ((header & 1u) != 0u) refold_case();
    return 0;
}
