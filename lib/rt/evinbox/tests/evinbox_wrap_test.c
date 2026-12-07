#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

enum { CAP = 128, NOTE_ENTRY = 40 };

static evinbox inbox;
static kit_storage *storage;

static void open_wrap(ctest_t *test) {
    kit_shape shape = {.inbox_bytes = CAP, .inbox_inputs = 32, .text_max = 64};
    storage = kit_storage_open(CAP);
    CHECK(test, evinbox_kit_open(&inbox, storage, &shape));
}

static void expect_tick(ctest_t *test, uint32_t value) {
    evinbox_entry entry;
    uint32_t stored = 0;
    CHECK(test, evinbox_peek(&inbox, &entry));
    CHECK_EQ_U64(test, entry.kind, KIT_TICK);
    memcpy(&stored, entry.payload, sizeof stored);
    CHECK_EQ_U64(test, stored, value);
    evinbox_take(&inbox);
}

static void fill_to_the_skip(ctest_t *test) {
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'a'), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'b'), EVINBOX_OK);
    evinbox_take(&inbox);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 3), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.first, NOTE_ENTRY);
    CHECK_EQ_U64(test, inbox.end, 2 * NOTE_ENTRY + 16);
}

static void t_skip_at_the_end_puts_the_entry_at_zero_when_it_fits_there(ctest_t *test) {
    open_wrap(test);
    fill_to_the_skip(test);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'd'), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, NOTE_ENTRY);
    CHECK_EQ_U64(test, inbox.first, NOTE_ENTRY);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 3);
    CHECK(test, evinbox_kit_all_zero(storage->bytes + 2 * NOTE_ENTRY + 16, CAP - 2 * NOTE_ENTRY - 16));
    CHECK(test, evinbox_kit_guards_hold(storage, CAP));
}

static void t_entries_before_and_after_the_skip_come_out_in_push_order(ctest_t *test) {
    open_wrap(test);
    fill_to_the_skip(test);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'd'), EVINBOX_OK);
    CHECK(test, kit_front_is_note(&inbox, 24, 'b'));
    evinbox_take(&inbox);
    expect_tick(test, 3);
    CHECK_EQ_U64(test, inbox.first, 0);
    CHECK(test, kit_front_is_note(&inbox, 24, 'd'));
    evinbox_take(&inbox);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
    CHECK(test, evinbox_kit_all_zero(storage->bytes, CAP));
}

static void t_a_push_that_fits_only_without_the_skip_is_full(ctest_t *test) {
    open_wrap(test);
    fill_to_the_skip(test);
    kit_snapshot(&inbox);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 32, 'e'), EVINBOX_FULL);
    CHECK(test, kit_unchanged(&inbox));
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'e'), EVINBOX_OK);
}

static void t_the_wrapped_part_must_leave_the_oldest_entry_alone(ctest_t *test) {
    open_wrap(test);
    fill_to_the_skip(test);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'd'), EVINBOX_OK);
    kit_snapshot(&inbox);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 4), EVINBOX_FULL);
    CHECK(test, kit_unchanged(&inbox));
    evinbox_take(&inbox);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 4), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, NOTE_ENTRY + 16);
}

static void t_skip_with_no_space_left_at_all_wraps_to_zero(ctest_t *test) {
    open_wrap(test);
    for (uint32_t value = 1; value <= 8; value++) CHECK_EQ_I64(test, kit_push_tick(&inbox, value), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, CAP);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 99), EVINBOX_FULL);
    evinbox_take(&inbox);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 9), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, 16);
    for (uint32_t value = 2; value <= 9; value++) expect_tick(test, value);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
    CHECK(test, evinbox_kit_all_zero(storage->bytes, CAP));
}

static void t_an_entry_that_fits_exactly_at_the_end_needs_no_skip(ctest_t *test) {
    open_wrap(test);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'a'), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'b'), EVINBOX_OK);
    evinbox_take(&inbox);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 32, 'c'), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, 2 * NOTE_ENTRY + 48);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 5), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, 16);
    CHECK_EQ_U64(test, inbox.first, NOTE_ENTRY);
}

static void t_many_wraps_keep_the_order_and_the_guards(ctest_t *test) {
    uint32_t pushed = 0;
    uint32_t taken = 0;
    open_wrap(test);
    for (uint32_t round = 0; round < 500; round++) {
        if (kit_push_tick(&inbox, pushed) == EVINBOX_OK) pushed++;
        if (round % 3 != 0) continue;
        expect_tick(test, taken);
        taken++;
    }
    while (evinbox_count(&inbox) > 0) expect_tick(test, taken++);
    CHECK_EQ_U64(test, taken, pushed);
    CHECK(test, evinbox_kit_all_zero(storage->bytes, CAP));
    CHECK(test, evinbox_kit_guards_hold(storage, CAP));
}

CTEST_SUITE("evinbox_wrap",
            {"skip_at_the_end_puts_the_entry_at_zero_when_it_fits_there",
             t_skip_at_the_end_puts_the_entry_at_zero_when_it_fits_there},
            {"entries_before_and_after_the_skip_come_out_in_push_order",
             t_entries_before_and_after_the_skip_come_out_in_push_order},
            {"a_push_that_fits_only_without_the_skip_is_full", t_a_push_that_fits_only_without_the_skip_is_full},
            {"the_wrapped_part_must_leave_the_oldest_entry_alone", t_the_wrapped_part_must_leave_the_oldest_entry_alone},
            {"skip_with_no_space_left_at_all_wraps_to_zero", t_skip_with_no_space_left_at_all_wraps_to_zero},
            {"an_entry_that_fits_exactly_at_the_end_needs_no_skip",
             t_an_entry_that_fits_exactly_at_the_end_needs_no_skip},
            {"many_wraps_keep_the_order_and_the_guards", t_many_wraps_keep_the_order_and_the_guards})
