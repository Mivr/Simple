#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"

enum { AREA_BYTES = 64, SCRATCH_BYTES = 48, SAMPLE_KIND = 3 * EV_SCOPE_KINDS + 9, SAMPLE_LEN = 24 };

typedef struct recorder {
    _Alignas(8) unsigned char area[AREA_BYTES];
    _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
    ev_out *seen_out;
    uint32_t *seen_bytes;
    uint32_t seen_len;
    uint16_t seen_kind;
    bool refuse;
    unsigned reserve_calls;
    unsigned commit_calls;
    unsigned scratch_calls;
} recorder;

static unsigned char *fake_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    recorder *record = out->host;
    record->reserve_calls++;
    record->seen_out = out;
    record->seen_kind = kind;
    record->seen_len = len;
    if (record->refuse) return NULL;
    return record->area;
}

static void fake_commit(ev_out *out) {
    recorder *record = out->host;
    record->commit_calls++;
    record->seen_out = out;
}

static void *fake_scratch(ev_out *out, uint32_t *bytes) {
    recorder *record = out->host;
    record->scratch_calls++;
    record->seen_out = out;
    record->seen_bytes = bytes;
    if (record->refuse) {
        *bytes = 0;
        return NULL;
    }
    *bytes = SCRATCH_BYTES;
    return record->scratch;
}

static ev_out fake_out(recorder *record) {
    ev_out out;
    memset(record, 0, sizeof *record);
    memset(&out, 0, sizeof out);
    out.reserve = fake_reserve;
    out.commit = fake_commit;
    out.scratch = fake_scratch;
    out.host = record;
    return out;
}

static void t_reserve_reaches_its_function_with_out_kind_and_len(ctest_t *test) {
    recorder record;
    ev_out out = fake_out(&record);
    unsigned char *reserved = ev_reserve(&out, SAMPLE_KIND, SAMPLE_LEN);
    CHECK(test, reserved == record.area);
    CHECK_EQ_U64(test, record.reserve_calls, 1);
    CHECK(test, record.seen_out == &out);
    CHECK_EQ_U64(test, record.seen_kind, SAMPLE_KIND);
    CHECK_EQ_U64(test, record.seen_len, SAMPLE_LEN);
    CHECK_EQ_U64(test, record.commit_calls + record.scratch_calls, 0);
}

static void t_reserve_passes_extreme_kind_and_len_unchanged(ctest_t *test) {
    recorder record;
    ev_out out = fake_out(&record);
    CHECK(test, ev_reserve(&out, EV_NO_KIND, UINT32_MAX) == record.area);
    CHECK_EQ_U64(test, record.seen_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, record.seen_len, UINT32_MAX);
    CHECK(test, ev_reserve(&out, 0, 0) == record.area);
    CHECK_EQ_U64(test, record.seen_kind, 0);
    CHECK_EQ_U64(test, record.seen_len, 0);
    CHECK_EQ_U64(test, record.reserve_calls, 2);
}

static void t_reserve_passes_a_slot_kind_unchanged(ctest_t *test) {
    recorder record;
    ev_out out = fake_out(&record);
    uint16_t slot_kind = (uint16_t)(EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2);
    CHECK(test, ev_reserve(&out, slot_kind, EV_MAX_FIXED_BYTES) == record.area);
    CHECK_EQ_U64(test, record.seen_kind, slot_kind);
    CHECK_EQ_U64(test, record.seen_len, EV_MAX_FIXED_BYTES);
}

static void t_reserve_returns_null_when_its_function_does(ctest_t *test) {
    recorder record;
    ev_out out = fake_out(&record);
    record.refuse = true;
    CHECK(test, ev_reserve(&out, SAMPLE_KIND, SAMPLE_LEN) == NULL);
    CHECK_EQ_U64(test, record.reserve_calls, 1);
}

static void t_commit_reaches_its_function_with_out(ctest_t *test) {
    recorder record;
    ev_out out = fake_out(&record);
    ev_commit(&out);
    CHECK_EQ_U64(test, record.commit_calls, 1);
    CHECK(test, record.seen_out == &out);
    CHECK_EQ_U64(test, record.reserve_calls + record.scratch_calls, 0);
}

static void t_reserve_then_commit_reach_their_functions_in_order(ctest_t *test) {
    recorder record;
    ev_out out = fake_out(&record);
    unsigned char *reserved = ev_reserve(&out, SAMPLE_KIND, SAMPLE_LEN);
    CHECK_EQ_U64(test, record.commit_calls, 0);
    CHECK(test, reserved != NULL);
    ev_commit(&out);
    CHECK_EQ_U64(test, record.reserve_calls, 1);
    CHECK_EQ_U64(test, record.commit_calls, 1);
}

static void t_scratch_reaches_its_function_with_out_and_bytes(ctest_t *test) {
    recorder record;
    ev_out out = fake_out(&record);
    uint32_t bytes = 7;
    void *scratch = ev_scratch(&out, &bytes);
    CHECK(test, scratch == record.scratch);
    CHECK_EQ_U64(test, bytes, SCRATCH_BYTES);
    CHECK_EQ_U64(test, record.scratch_calls, 1);
    CHECK(test, record.seen_out == &out);
    CHECK(test, record.seen_bytes == &bytes);
    CHECK_EQ_U64(test, record.reserve_calls + record.commit_calls, 0);
}

static void t_scratch_returns_null_and_zero_when_its_function_does(ctest_t *test) {
    recorder record;
    ev_out out = fake_out(&record);
    uint32_t bytes = 7;
    record.refuse = true;
    CHECK(test, ev_scratch(&out, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, record.scratch_calls, 1);
}

CTEST_SUITE("evcontract_out",
    {"reserve_reaches_its_function_with_out_kind_and_len", t_reserve_reaches_its_function_with_out_kind_and_len},
    {"reserve_passes_extreme_kind_and_len_unchanged", t_reserve_passes_extreme_kind_and_len_unchanged},
    {"reserve_passes_a_slot_kind_unchanged", t_reserve_passes_a_slot_kind_unchanged},
    {"reserve_returns_null_when_its_function_does", t_reserve_returns_null_when_its_function_does},
    {"commit_reaches_its_function_with_out", t_commit_reaches_its_function_with_out},
    {"reserve_then_commit_reach_their_functions_in_order", t_reserve_then_commit_reach_their_functions_in_order},
    {"scratch_reaches_its_function_with_out_and_bytes", t_scratch_reaches_its_function_with_out_and_bytes},
    {"scratch_returns_null_and_zero_when_its_function_does", t_scratch_returns_null_and_zero_when_its_function_does})
