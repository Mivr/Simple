#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/tests/fixtures/fixtures.h"
#include "lib/rt/evcat/tests/kit.h"
#include "lib/rt/evdecl/evdecl.h"

enum { PAYLOAD_CAP = 256 };

static unsigned char payload[PAYLOAD_CAP];

static uint32_t counts_add_payload(uint16_t label_bytes, uint32_t tail_bytes) {
    counts_add event = {.ticket = 7, .counter = 3, .amount = -2, .label_bytes = label_bytes};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &event, sizeof event);
    memset(payload + sizeof event, 'q', tail_bytes);
    return (uint32_t)sizeof event + tail_bytes;
}

static uint32_t probe_payload(uint32_t count, uint32_t records) {
    probe_nested event = {.call = {.scope = 1, .kind = 2}, .name = "probe", .count = count};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &event, sizeof event);
    for (uint32_t record = 0; record < records; record++) {
        probe_record value = {.value = -(int64_t)record};
        memcpy(payload + sizeof event + record * sizeof value, &value, sizeof value);
    }
    return (uint32_t)(sizeof event + records * sizeof(probe_record));
}

static uint32_t two_words(uint32_t first, uint32_t second, uint32_t tail_bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, &first, sizeof first);
    memcpy(payload + 4, &second, sizeof second);
    return 8 + tail_bytes;
}

static void t_valid_for_each_tail_form(ctest_t *test) {
    counts_added added = {.ticket = 1, .total = 9, .counter = 2};
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, payload, counts_add_payload(5, 5)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, payload, counts_add_payload(0, 0)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, payload, counts_add_payload(32, 32)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&probe_nested_entry, payload, probe_payload(2, 2)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&probe_nested_entry, payload, probe_payload(0, 0)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&probe_nested_entry, payload, probe_payload(8, 8)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_added_entry, (const unsigned char *)&added, sizeof added), EVCAT_VALID);
}

static void t_short_below_fixed_or_without_entry_or_bytes(ctest_t *test) {
    uint32_t len = counts_add_payload(0, 0);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, payload, len - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, payload, 0), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(NULL, payload, len), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, NULL, len), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, NULL, 0), EVCAT_SHORT);
}

static void t_long_past_fixed_plus_tail(ctest_t *test) {
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, payload, counts_add_payload(33, 33)), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_added_entry, payload, 25), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_layout(&probe_nested_entry, payload, probe_payload(9, 9)), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_added_entry, payload, UINT32_MAX), EVCAT_LONG);
}

static void t_not_zero_in_reserved_fixed_field(ctest_t *test) {
    uint32_t len = counts_add_payload(1, 1);
    payload[offsetof(counts_add, reserved) + 5] = 1;
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, payload, len), EVCAT_NOT_ZERO);
    len = probe_payload(1, 1);
    payload[offsetof(probe_nested, call.reserved) + 1] = 0x80;
    CHECK_EQ_I64(test, evcat_layout(&probe_nested_entry, payload, len), EVCAT_NOT_ZERO);
}

static void t_not_zero_in_reserved_record_field(ctest_t *test) {
    uint32_t count = 3;
    uint32_t len = two_words(count, 0, 3 * 16);
    payload[8 + 2 * 16 + 8 + 7] = 2;
    CHECK_EQ_I64(test, evcat_layout(kit_wrap_records_entry(), payload, len), EVCAT_NOT_ZERO);
    payload[8 + 2 * 16 + 8 + 7] = 0;
    CHECK_EQ_I64(test, evcat_layout(kit_wrap_records_entry(), payload, len), EVCAT_VALID);
}

static void t_tail_mismatch_for_text_parts(ctest_t *test) {
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, payload, counts_add_payload(6, 5)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, payload, counts_add_payload(4, 5)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, payload, counts_add_payload(0, 1)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(kit_wrap_parts_entry(), payload, two_words(3, 4, 7)), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(kit_wrap_parts_entry(), payload, two_words(3, 4, 8)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(kit_wrap_parts_entry(), payload, two_words(3, 5, 7)), EVCAT_TAIL_MISMATCH);
}

static void t_tail_mismatch_for_record_count(ctest_t *test) {
    CHECK_EQ_I64(test, evcat_layout(&probe_nested_entry, payload, probe_payload(3, 2)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&probe_nested_entry, payload, probe_payload(1, 2)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&probe_nested_entry, payload, probe_payload(1, 1) + 4), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&probe_nested_entry, payload, probe_payload(UINT32_MAX, 1)), EVCAT_TAIL_MISMATCH);
}

static void t_wrap_parts_summing_past_two_to_the_32(ctest_t *test) {
    const ev_entry *entry = kit_wrap_parts_entry();
    CHECK_EQ_I64(test, evcat_entry_check(entry, NULL), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, two_words(UINT32_MAX, 9, 8)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, two_words(9, UINT32_MAX, 8)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, two_words(0x80000000u, 0x80000008u, 8)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, two_words(UINT32_MAX, 1, 0)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, two_words(8, 0, 8)), EVCAT_VALID);
}

static void t_wrap_count_times_size_past_two_to_the_32(ctest_t *test) {
    const ev_entry *entry = kit_wrap_records_entry();
    CHECK_EQ_I64(test, evcat_entry_check(entry, NULL), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, two_words(0x10000001u, 0, 16)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, two_words(0x10000000u, 0, 0)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, two_words(0x10000004u, 0, 64)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, two_words(UINT32_MAX, 0, 48)), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, two_words(1, 0, 16)), EVCAT_VALID);
}

static void t_layout_ignores_ranges(ctest_t *test) {
    counts_add event = {.ticket = 1, .counter = 0, .amount = INT32_MIN};
    CHECK_EQ_I64(test, evcat_layout(&evcat_counts_add_entry, (const unsigned char *)&event, sizeof event), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&evcat_counts_add_entry, (const unsigned char *)&event, sizeof event),
                 EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("evcat_layout",
            {"valid_for_each_tail_form", t_valid_for_each_tail_form},
            {"short_below_fixed_or_without_entry_or_bytes", t_short_below_fixed_or_without_entry_or_bytes},
            {"long_past_fixed_plus_tail", t_long_past_fixed_plus_tail},
            {"not_zero_in_reserved_fixed_field", t_not_zero_in_reserved_fixed_field},
            {"not_zero_in_reserved_record_field", t_not_zero_in_reserved_record_field},
            {"tail_mismatch_for_text_parts", t_tail_mismatch_for_text_parts},
            {"tail_mismatch_for_record_count", t_tail_mismatch_for_record_count},
            {"wrap_parts_summing_past_two_to_the_32", t_wrap_parts_summing_past_two_to_the_32},
            {"wrap_count_times_size_past_two_to_the_32", t_wrap_count_times_size_past_two_to_the_32},
            {"layout_ignores_ranges", t_layout_ignores_ranges})
