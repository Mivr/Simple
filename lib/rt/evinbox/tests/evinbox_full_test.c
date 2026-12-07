#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

static evinbox inbox;
static kit_storage *storage;

static void open_shape(ctest_t *test, uint32_t bytes, uint32_t inputs) {
    kit_shape shape = {.inbox_bytes = bytes, .inbox_inputs = inputs, .text_max = 64};
    storage = kit_storage_open(bytes);
    CHECK(test, evinbox_kit_open(&inbox, storage, &shape));
}

static void push_pings(ctest_t *test, uint32_t count) {
    evinbox_entry entry = {.kind = KIT_PING};
    for (uint32_t index = 0; index < count; index++) CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_OK);
}

static void expect_full(ctest_t *test, evinbox_rc result) {
    CHECK_EQ_I64(test, result, EVINBOX_FULL);
    CHECK(test, kit_unchanged(&inbox));
    CHECK(test, evinbox_kit_guards_hold(storage, inbox.cap));
}

static void t_full_by_count_at_exactly_the_limit_and_one_past(ctest_t *test) {
    evinbox_entry entry = {.kind = KIT_PING};
    open_shape(test, 4096, 5);
    push_pings(test, 5);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 5);
    kit_snapshot(&inbox);
    expect_full(test, evinbox_push(&inbox, &entry));
    expect_full(test, kit_push_tick(&inbox, 1));
    CHECK_EQ_U64(test, evinbox_count(&inbox), 5);
}

static void t_full_by_count_with_a_limit_of_one(ctest_t *test) {
    open_shape(test, 256, 1);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_OK);
    kit_snapshot(&inbox);
    expect_full(test, kit_push_tick(&inbox, 2));
    evinbox_take(&inbox);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 3), EVINBOX_OK);
}

static void t_full_by_bytes_at_exactly_the_limit_and_one_past(ctest_t *test) {
    open_shape(test, 256, 64);
    for (uint32_t index = 0; index < 3; index++) CHECK_EQ_I64(test, kit_push_note(&inbox, 64, 'a'), EVINBOX_OK);
    kit_snapshot(&inbox);
    expect_full(test, kit_push_note(&inbox, 1, 'b'));
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 9), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, 256);
    kit_snapshot(&inbox);
    expect_full(test, kit_push_tick(&inbox, 10));
}

static void t_full_by_bytes_one_granule_past_with_the_smallest_entry(ctest_t *test) {
    evinbox_entry entry = {.kind = KIT_PING};
    open_shape(test, 256, 64);
    push_pings(test, 32);
    CHECK_EQ_U64(test, inbox.end, 256);
    kit_snapshot(&inbox);
    expect_full(test, evinbox_push(&inbox, &entry));
    CHECK_EQ_U64(test, evinbox_count(&inbox), 32);
}

static void t_full_leaves_the_stored_inputs_intact_and_in_order(ctest_t *test) {
    evinbox_entry peeked;
    open_shape(test, 128, 64);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 64, 'a'), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 32, 'b'), EVINBOX_OK);
    kit_snapshot(&inbox);
    expect_full(test, kit_push_note(&inbox, 64, 'c'));
    CHECK(test, kit_front_is_note(&inbox, 64, 'a'));
    evinbox_take(&inbox);
    CHECK(test, kit_front_is_note(&inbox, 32, 'b'));
    CHECK(test, evinbox_peek(&inbox, &peeked));
    CHECK_EQ_U64(test, evinbox_count(&inbox), 1);
}

static void t_a_driver_can_push_the_same_input_again_after_a_take(ctest_t *test) {
    open_shape(test, 256, 2);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 2), EVINBOX_OK);
    kit_snapshot(&inbox);
    expect_full(test, kit_push_tick(&inbox, 3));
    evinbox_take(&inbox);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 3), EVINBOX_OK);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 2);
}

static void t_full_is_reported_after_the_checks_of_kind_and_payload(ctest_t *test) {
    unsigned char payload[KIT_TICK_BYTES];
    evinbox_entry entry = {.kind = KIT_DONE, .payload = payload, .len = KIT_TICK_BYTES};
    open_shape(test, 4096, 2);
    push_pings(test, 2);
    kit_tick(payload, 1);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_NOT_INPUT);
    entry.kind = KIT_TICK;
    payload[7] = 1;
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_INVALID);
}

CTEST_SUITE("evinbox_full",
            {"full_by_count_at_exactly_the_limit_and_one_past", t_full_by_count_at_exactly_the_limit_and_one_past},
            {"full_by_count_with_a_limit_of_one", t_full_by_count_with_a_limit_of_one},
            {"full_by_bytes_at_exactly_the_limit_and_one_past", t_full_by_bytes_at_exactly_the_limit_and_one_past},
            {"full_by_bytes_one_granule_past_with_the_smallest_entry",
             t_full_by_bytes_one_granule_past_with_the_smallest_entry},
            {"full_leaves_the_stored_inputs_intact_and_in_order", t_full_leaves_the_stored_inputs_intact_and_in_order},
            {"a_driver_can_push_the_same_input_again_after_a_take", t_a_driver_can_push_the_same_input_again_after_a_take},
            {"full_is_reported_after_the_checks_of_kind_and_payload",
             t_full_is_reported_after_the_checks_of_kind_and_payload})
