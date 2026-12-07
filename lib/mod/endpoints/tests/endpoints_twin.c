#include "lib/mod/endpoints/tests/endpoints_twin.h"

#include <string.h>

#include "lib/mod/endpoints/tests/endpoints_model.h"

bool twin_open(call_address own, uint16_t system_number) {
    endpoints_model_reset(own);
    return endpoints_bench_open(own, system_number);
}

bool twin_open_front(void) {
    return twin_open(endpoints_bench_front(), BENCH_FRONT_SYSTEM);
}

static bool output_is(const bench_record *record, uint8_t verdict, bool answered) {
    endpoints_verdict expected;
    if (!answered) return endpoints_bench_outputs() == 0;
    memset(&expected, 0, sizeof expected);
    expected.address = record->row.address;
    expected.row_kind = record->row.row_kind;
    expected.verdict = verdict;
    expected.row = record->row.row;
    expected.generation = model_table.generation;
    memcpy(expected.hash, record->row.hash, ENDPOINTS_HASH_BYTES);
    return evtest_only_output(&endpoints_bench_kit()->bench,
                              &(evtest_expect){BENCH_VERDICT_KIND, sizeof expected, &expected});
}

uint8_t twin_send(const bench_record *record) {
    bool answered = false;
    uint32_t tail = record->row.wire_bytes > DECLARE_WIRE_MAX ? DECLARE_WIRE_MAX : record->row.wire_bytes;
    uint8_t verdict = model_take(record, tail, &answered);
    if (endpoints_bench_take(BENCH_DELIVER, record, tail, true) != EVTEST_OK) return TWIN_MISMATCH;
    if (!output_is(record, verdict, answered)) return TWIN_MISMATCH;
    if (endpoints_bench_take(BENCH_FOLD, record, tail, true) != EVTEST_OK) return TWIN_MISMATCH;
    if (!model_matches(endpoints_bench_state())) return TWIN_MISMATCH;
    return answered ? verdict : TWIN_SILENT;
}

uint8_t twin_step(const bench_record *record) {
    bool answered = false;
    uint32_t tail = record->row.wire_bytes > DECLARE_WIRE_MAX ? DECLARE_WIRE_MAX : record->row.wire_bytes;
    uint8_t verdict = model_take(record, tail, &answered);
    if (endpoints_bench_take(BENCH_STEP, record, tail, true) != EVTEST_OK) return TWIN_MISMATCH;
    if (!output_is(record, verdict, answered)) return TWIN_MISMATCH;
    if (!model_matches(endpoints_bench_state())) return TWIN_MISMATCH;
    return answered ? verdict : TWIN_SILENT;
}
