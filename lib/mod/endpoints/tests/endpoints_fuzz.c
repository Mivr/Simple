#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/endpoints/tests/endpoints_bench.h"
#include "lib/mod/endpoints/tests/endpoints_model.h"
#include "lib/mod/endpoints/tests/endpoints_rows.h"
#include "lib/mod/endpoints/tests/endpoints_twin.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { ROW_BYTES = 8, PRESET_BYTES = 10, PRESET_MAX = 8, SEQUENCE_MAX = 12, RAW_MAX = 96, PATHS = 6, STEP_FROM = 0xE0 };

static bench_record record;
static httproute_row space[ENDPOINTS_ROWS_MAX];
static const char *const probe_paths[PATHS] = {"/p0", "/p1", "/p4", "/mcp", "", "/p0/"};

static void require(bool holds) {
    if (!holds) abort();
}

static uint16_t extreme_value(uint8_t choice, uint8_t raw) {
    static const uint16_t values[4] = {0, 17, UINT16_MAX, DECLARE_ROW_MAX + 1};
    return choice % 5 < 4 ? values[choice % 5] : (uint16_t)(raw * 257u);
}

static void spoil_lengths(void) {
    for (uint32_t index = 0; index < 10; index++) record.wire[index] = 0xFF;
    rows_rehash(&record);
}

static void make_field_extreme(uint8_t field, uint8_t raw) {
    uint16_t value = extreme_value(raw, raw);
    switch (field) {
    case 1: record.row.address.system = value; break;
    case 2: record.row.address.slot = value; break;
    case 3: record.row.row_kind = (uint8_t)(raw % 2 ? 0 : 6 + raw % 250); break;
    case 4: record.row.row = value; break;
    case 5: spoil_lengths(); break;
    case 6: record.row.hash[raw % DECLARE_HASH_BYTES] ^= 1u; break;
    default: break;
    }
}

static void make_extreme(const uint8_t *bytes) {
    uint8_t field = bytes[8] % 8;
    if (field != 7) {
        make_field_extreme(field, bytes[9]);
        return;
    }
    for (uint8_t each = 1; each <= 4; each++) make_field_extreme(each, (uint8_t)(bytes[9] + each));
}

static void fold_presets(const uint8_t *data, size_t count) {
    bool answered = false;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *bytes = data + index * PRESET_BYTES;
        rows_generated(&record, bytes);
        make_extreme(bytes);
        (void)model_take(&record, record.row.wire_bytes, &answered);
        require(endpoints_bench_take(BENCH_FOLD, &record, record.row.wire_bytes, true) == EVTEST_OK);
    }
}

static bool verdict_is(uint8_t verdict, bool answered) {
    endpoints_verdict seen;
    if (!answered) return endpoints_bench_outputs() == 0;
    if (endpoints_bench_outputs() != 1 || !endpoints_bench_verdict(0, &seen)) return false;
    if (seen.verdict < ENDPOINTS_ACCEPTED || seen.verdict > ENDPOINTS_MALFORMED) return false;
    return seen.verdict == verdict && seen.generation == model_table.generation && seen.row == record.row.row &&
           seen.row_kind == record.row.row_kind && memcmp(seen.hash, record.row.hash, DECLARE_HASH_BYTES) == 0;
}

static void step_row(void) {
    bool answered = false;
    uint8_t verdict = model_take(&record, record.row.wire_bytes, &answered);
    require(endpoints_bench_take(BENCH_STEP, &record, record.row.wire_bytes, true) == EVTEST_OK);
    require(verdict_is(verdict, answered));
}

static void decide_and_fold_row(void) {
    bool answered = false;
    endpoints_decision decision;
    endpoints_input input = {.row = &record.row, .tail = record.wire, .tail_bytes = record.row.wire_bytes};
    uint8_t verdict = model_take(&record, record.row.wire_bytes, &answered);
    require(endpoints_decide(endpoints_bench_state(), &input, &decision));
    require(decision.answered == answered && decision.verdict == verdict);
    require(!answered || decision.generation == model_table.generation);
    require(endpoints_bench_take(BENCH_FOLD, &record, record.row.wire_bytes, true) == EVTEST_OK);
}

static size_t raw_row(const uint8_t *data, size_t size) {
    size_t bytes = size < 2 ? 0 : 2 + data[1] % RAW_MAX;
    if (bytes > size) bytes = size;
    memset(&record.row, 0, sizeof record.row);
    record.row.address = endpoints_bench_front();
    record.row.row_kind = (uint8_t)(1 + data[0] % 5);
    record.row.row = (uint16_t)(data[0] / 5 % 9);
    memcpy(record.wire, data, bytes);
    record.row.wire_bytes = (uint32_t)bytes;
    rows_rehash(&record);
    return bytes;
}

static void probe_routes(void) {
    httproute_table route;
    if (!endpoints_route_table(&endpoints_bench_state()->rows, space, &route)) abort();
    for (uint32_t index = 0; index < PATHS; index++) {
        uint16_t found = 0;
        httproute_rc result = httproute_match(&route, core_str_from_cstr(probe_paths[index]), HTTPROUTE_POST, &found);
        require(result == HTTPROUTE_NO_PATH || found < route.count);
    }
}

static size_t next_row(const uint8_t *data, size_t size) {
    if (data[0] == 0xFF) return 1 + raw_row(data + 1, size - 1);
    rows_generated(&record, data);
    return ROW_BYTES;
}

static void step_sequence(const uint8_t *data, size_t size, bool step_last) {
    size_t place = 0;
    for (uint32_t steps = 0; steps < SEQUENCE_MAX && place + ROW_BYTES <= size; steps++) {
        place += next_row(data + place, size - place);
        if (!step_last || (place + ROW_BYTES <= size && steps + 1 < SEQUENCE_MAX)) {
            decide_and_fold_row();
        } else {
            step_row();
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t presets;
    if (size < 1) return 0;
    presets = data[0] % (PRESET_MAX + 1);
    if (presets * PRESET_BYTES > size - 1) presets = (size - 1) / PRESET_BYTES;
    require(twin_open_front());
    fold_presets(data + 1, presets);
    step_sequence(data + 1 + presets * PRESET_BYTES, size - 1 - presets * PRESET_BYTES, data[0] >= STEP_FROM);
    require(model_matches(endpoints_bench_state()));
    require(endpoints_bench_texts_sound(endpoints_bench_state()));
    probe_routes();
    return 0;
}
