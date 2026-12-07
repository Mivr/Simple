#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

enum { CAP = 128, INPUTS = 8, TICK_ENTRY = 16, NOTE_ENTRY = 40 };

static evinbox inbox;
static kit_storage *storage;

static void open_inbox(ctest_t *test) {
    kit_shape shape = {.inbox_bytes = CAP, .inbox_inputs = INPUTS, .text_max = 64};
    storage = kit_storage_open(CAP);
    CHECK(test, evinbox_kit_open(&inbox, storage, &shape));
}

static void open_three(ctest_t *test) {
    open_inbox(test);
    for (uint32_t value = 1; value <= 3; value++) CHECK_EQ_I64(test, kit_push_tick(&inbox, value), EVINBOX_OK);
    CHECK(test, evinbox_sound(&inbox));
}

static void poke_length(uint32_t offset, uint32_t length) {
    memcpy(storage->bytes + offset + 4, &length, sizeof length);
}

static void expect_unsound(ctest_t *test) {
    evinbox_entry entry = {.kind = 9, .len = 9, .payload = NULL};
    CHECK(test, !evinbox_sound(&inbox));
    CHECK(test, !evinbox_peek(&inbox, &entry));
    CHECK_EQ_U64(test, entry.kind, 9);
    CHECK(test, evinbox_kit_guards_hold(storage, CAP));
}

static void t_an_empty_inbox_is_sound(ctest_t *test) {
    open_inbox(test);
    CHECK(test, evinbox_sound(&inbox));
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_OK);
    evinbox_take(&inbox);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
    CHECK(test, evinbox_sound(&inbox));
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 2), EVINBOX_OK);
    evinbox_clear(&inbox);
    CHECK(test, evinbox_sound(&inbox));
}

static void t_a_full_inbox_is_sound_by_count_and_by_bytes(ctest_t *test) {
    open_inbox(test);
    for (uint32_t value = 0; value < INPUTS; value++) CHECK_EQ_I64(test, kit_push_tick(&inbox, value), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 9), EVINBOX_FULL);
    CHECK_EQ_U64(test, inbox.end, CAP);
    CHECK(test, evinbox_sound(&inbox));
    open_inbox(test);
    for (uint32_t index = 0; index < 3; index++) CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'a'), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 1, 'b'), EVINBOX_FULL);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 3);
    CHECK(test, evinbox_sound(&inbox));
}

static void t_a_wrapped_inbox_is_sound_and_stays_sound_while_it_drains(ctest_t *test) {
    open_inbox(test);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'a'), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'b'), EVINBOX_OK);
    evinbox_take(&inbox);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 3), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 24, 'd'), EVINBOX_OK);
    CHECK(test, inbox.first == NOTE_ENTRY && inbox.end == NOTE_ENTRY);
    CHECK(test, evinbox_sound(&inbox));
    while (evinbox_count(&inbox) > 0) {
        evinbox_take(&inbox);
        CHECK(test, evinbox_sound(&inbox));
    }
    CHECK(test, evinbox_kit_all_zero(storage->bytes, CAP));
}

static void t_a_first_that_is_unaligned_or_past_cap_is_unsound(ctest_t *test) {
    open_three(test);
    inbox.first = 4;
    expect_unsound(test);
    inbox.first = CAP + 8;
    expect_unsound(test);
    inbox.first = 0xFFFFFFF8u;
    expect_unsound(test);
    inbox.first = CAP;
    expect_unsound(test);
}

static void t_an_end_that_is_unaligned_or_past_cap_is_unsound(ctest_t *test) {
    open_three(test);
    inbox.end = 3 * TICK_ENTRY + 4;
    expect_unsound(test);
    inbox.end = CAP + 8;
    expect_unsound(test);
    inbox.end = 0xFFFFFFF8u;
    expect_unsound(test);
}

static void t_entries_above_max_entries_are_unsound(ctest_t *test) {
    open_three(test);
    inbox.entries = INPUTS + 1;
    expect_unsound(test);
    inbox.entries = UINT32_MAX;
    expect_unsound(test);
    inbox.entries = INPUTS;
    CHECK(test, evinbox_sound(&inbox));
}

static void t_entries_of_zero_with_bytes_waiting_are_unsound(ctest_t *test) {
    open_three(test);
    inbox.entries = 0;
    expect_unsound(test);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 4), EVINBOX_ARG);
    inbox.first = 0;
    inbox.end = 0;
    CHECK(test, evinbox_sound(&inbox));
    open_three(test);
    evinbox_take(&inbox);
    inbox.entries = 0;
    inbox.end = 0;
    expect_unsound(test);
}

static void t_a_stored_kind_of_zero_is_unsound(ctest_t *test) {
    open_three(test);
    storage->bytes[0] = 0;
    storage->bytes[1] = 0;
    expect_unsound(test);
}

static void t_a_stored_reserved_field_is_unsound(ctest_t *test) {
    open_three(test);
    storage->bytes[3] = 0x80;
    expect_unsound(test);
}

static void t_a_stored_len_past_end_is_unsound(ctest_t *test) {
    open_three(test);
    poke_length(0, 3 * TICK_ENTRY);
    expect_unsound(test);
    poke_length(0, UINT32_MAX);
    expect_unsound(test);
    poke_length(0, 0xFFFFFFF8u);
    expect_unsound(test);
    poke_length(0, 2 * TICK_ENTRY);
    CHECK(test, evinbox_sound(&inbox));
}

static void t_a_cap_max_entries_or_system_other_than_the_plan_is_unsound(ctest_t *test) {
    open_three(test);
    inbox.cap = CAP + 8;
    expect_unsound(test);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 4), EVINBOX_ARG);
    inbox.cap = CAP;
    inbox.max_entries = INPUTS + 1;
    expect_unsound(test);
    inbox.max_entries = INPUTS;
    inbox.system = 1;
    expect_unsound(test);
    inbox.system = 0;
    CHECK(test, evinbox_sound(&inbox));
}

static void t_null_pointers_are_unsound(ctest_t *test) {
    const evplan *plan;
    open_three(test);
    CHECK(test, !evinbox_sound(NULL));
    plan = inbox.plan;
    inbox.plan = NULL;
    expect_unsound(test);
    inbox.plan = plan;
    inbox.bytes = NULL;
    CHECK(test, !evinbox_sound(&inbox));
}

static void t_a_damaged_older_entry_hides_nothing_once_it_is_the_front(ctest_t *test) {
    open_three(test);
    storage->bytes[TICK_ENTRY + 2] = 1;
    CHECK(test, evinbox_sound(&inbox));
    evinbox_take(&inbox);
    expect_unsound(test);
}

CTEST_SUITE("evinbox_sound", {"an_empty_inbox_is_sound", t_an_empty_inbox_is_sound},
            {"a_full_inbox_is_sound_by_count_and_by_bytes", t_a_full_inbox_is_sound_by_count_and_by_bytes},
            {"a_wrapped_inbox_is_sound_and_stays_sound_while_it_drains",
             t_a_wrapped_inbox_is_sound_and_stays_sound_while_it_drains},
            {"a_first_that_is_unaligned_or_past_cap_is_unsound", t_a_first_that_is_unaligned_or_past_cap_is_unsound},
            {"an_end_that_is_unaligned_or_past_cap_is_unsound", t_an_end_that_is_unaligned_or_past_cap_is_unsound},
            {"entries_above_max_entries_are_unsound", t_entries_above_max_entries_are_unsound},
            {"entries_of_zero_with_bytes_waiting_are_unsound", t_entries_of_zero_with_bytes_waiting_are_unsound},
            {"a_stored_kind_of_zero_is_unsound", t_a_stored_kind_of_zero_is_unsound},
            {"a_stored_reserved_field_is_unsound", t_a_stored_reserved_field_is_unsound},
            {"a_stored_len_past_end_is_unsound", t_a_stored_len_past_end_is_unsound},
            {"a_cap_max_entries_or_system_other_than_the_plan_is_unsound",
             t_a_cap_max_entries_or_system_other_than_the_plan_is_unsound},
            {"null_pointers_are_unsound", t_null_pointers_are_unsound},
            {"a_damaged_older_entry_hides_nothing_once_it_is_the_front",
             t_a_damaged_older_entry_hides_nothing_once_it_is_the_front})
