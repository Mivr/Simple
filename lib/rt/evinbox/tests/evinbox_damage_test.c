#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

enum { CAP = 256, ENTRY = 16 };

static evinbox inbox;
static kit_storage *storage;

static void open_three(ctest_t *test) {
    kit_shape shape = {.inbox_bytes = CAP, .inbox_inputs = 8, .text_max = 64};
    storage = kit_storage_open(CAP);
    CHECK(test, evinbox_kit_open(&inbox, storage, &shape));
    for (uint32_t value = 1; value <= 3; value++) CHECK_EQ_I64(test, kit_push_tick(&inbox, value), EVINBOX_OK);
}

static void poke_length(uint32_t offset, uint32_t length) {
    memcpy(storage->bytes + offset + 4, &length, sizeof length);
}

static void expect_unreadable(ctest_t *test) {
    evinbox_entry entry = {.kind = 9, .len = 9, .payload = NULL};
    CHECK(test, !evinbox_peek(&inbox, &entry));
    CHECK_EQ_U64(test, entry.kind, 9);
    CHECK_EQ_U64(test, entry.len, 9);
    CHECK(test, entry.payload == NULL);
    CHECK(test, evinbox_kit_guards_hold(storage, CAP));
}

static void expect_dropped_by_take(ctest_t *test) {
    evinbox_take(&inbox);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
    CHECK(test, evinbox_kit_all_zero(storage->bytes, CAP));
    CHECK(test, !inbox.inbox_next);
    CHECK(test, !evinbox_first(&inbox, false));
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_OK);
    CHECK(test, evinbox_kit_guards_hold(storage, CAP));
}

static void t_a_zero_kind_at_the_front_is_unreadable_and_take_drops_the_inbox(ctest_t *test) {
    open_three(test);
    storage->bytes[0] = 0;
    storage->bytes[1] = 0;
    expect_unreadable(test);
    expect_dropped_by_take(test);
}

static void t_a_nonzero_reserved_field_is_unreadable(ctest_t *test) {
    open_three(test);
    storage->bytes[2] = 1;
    expect_unreadable(test);
    expect_dropped_by_take(test);
}

static void t_a_huge_length_is_unreadable_and_reads_nothing_out_of_bounds(ctest_t *test) {
    open_three(test);
    poke_length(0, 0xFFFFFFFFu);
    expect_unreadable(test);
    poke_length(0, 0x7FFFFFF8u);
    expect_unreadable(test);
    poke_length(0, EV_MAX_PAYLOAD_BYTES + 8);
    expect_unreadable(test);
    expect_dropped_by_take(test);
}

static void t_a_length_that_runs_past_the_stored_entries_is_unreadable(ctest_t *test) {
    evinbox_entry entry;
    open_three(test);
    poke_length(0, 48);
    expect_unreadable(test);
    expect_dropped_by_take(test);
    open_three(test);
    poke_length(0, 40);
    CHECK(test, evinbox_peek(&inbox, &entry));
    CHECK_EQ_U64(test, entry.len, 40);
}

static void t_a_damaged_second_entry_is_found_when_it_becomes_the_front(ctest_t *test) {
    evinbox_entry entry;
    open_three(test);
    storage->bytes[ENTRY] = 0;
    storage->bytes[ENTRY + 1] = 0;
    CHECK(test, evinbox_peek(&inbox, &entry));
    evinbox_take(&inbox);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 2);
    expect_unreadable(test);
    expect_dropped_by_take(test);
}

static void t_a_front_that_starts_at_the_end_or_in_the_skip_is_unreadable(ctest_t *test) {
    open_three(test);
    inbox.first = CAP;
    expect_unreadable(test);
    inbox.first = CAP - 8;
    expect_unreadable(test);
}

static void t_a_front_with_a_length_past_the_storage_is_unreadable(ctest_t *test) {
    open_three(test);
    memset(storage->bytes, 0, CAP);
    storage->bytes[CAP - 16] = KIT_TICK & 0xFF;
    storage->bytes[CAP - 15] = KIT_TICK >> 8;
    poke_length(CAP - 16, 64);
    inbox.first = CAP - 16;
    inbox.end = 8;
    expect_unreadable(test);
    expect_dropped_by_take(test);
}

static void t_a_damaged_inbox_record_makes_push_and_clear_defined(ctest_t *test) {
    open_three(test);
    inbox.first = CAP + 8;
    expect_unreadable(test);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_ARG);
    evinbox_take(&inbox);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
    CHECK(test, evinbox_kit_guards_hold(storage, CAP));
    evinbox_clear(&inbox);
    CHECK(test, evinbox_kit_all_zero(storage->bytes, CAP));
}

static void t_unsound_fields_refuse_push_and_never_touch_the_storage(ctest_t *test) {
    evinbox saved;
    open_three(test);
    saved = inbox;
    inbox.first = 4;
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_ARG);
    inbox = saved;
    inbox.end = CAP + 8;
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_ARG);
    inbox = saved;
    inbox.entries = inbox.max_entries + 1;
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_ARG);
    inbox = saved;
    inbox.cap = CAP + 4;
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_ARG);
    inbox = saved;
    inbox.bytes = NULL;
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_ARG);
    CHECK(test, !evinbox_peek(&inbox, &(evinbox_entry){0}));
    CHECK(test, evinbox_kit_guards_hold(storage, CAP));
}

static void t_clear_of_an_unsound_inbox_resets_the_fields_and_skips_the_bytes(ctest_t *test) {
    open_three(test);
    inbox.bytes = NULL;
    inbox.cap = 0xFFFFFFF8u;
    evinbox_clear(&inbox);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
    CHECK_EQ_U64(test, inbox.first, 0);
    CHECK(test, inbox.inbox_next);
}

static void t_push_does_not_read_the_storage_so_damage_is_found_by_peek(ctest_t *test) {
    open_three(test);
    storage->bytes[0] = 0;
    storage->bytes[1] = 0;
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 4), EVINBOX_OK);
    expect_unreadable(test);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 4);
}

CTEST_SUITE("evinbox_damage",
            {"a_zero_kind_at_the_front_is_unreadable_and_take_drops_the_inbox",
             t_a_zero_kind_at_the_front_is_unreadable_and_take_drops_the_inbox},
            {"a_nonzero_reserved_field_is_unreadable", t_a_nonzero_reserved_field_is_unreadable},
            {"a_huge_length_is_unreadable_and_reads_nothing_out_of_bounds",
             t_a_huge_length_is_unreadable_and_reads_nothing_out_of_bounds},
            {"a_length_that_runs_past_the_stored_entries_is_unreadable",
             t_a_length_that_runs_past_the_stored_entries_is_unreadable},
            {"a_damaged_second_entry_is_found_when_it_becomes_the_front",
             t_a_damaged_second_entry_is_found_when_it_becomes_the_front},
            {"a_front_that_starts_at_the_end_or_in_the_skip_is_unreadable",
             t_a_front_that_starts_at_the_end_or_in_the_skip_is_unreadable},
            {"a_front_with_a_length_past_the_storage_is_unreadable",
             t_a_front_with_a_length_past_the_storage_is_unreadable},
            {"a_damaged_inbox_record_makes_push_and_clear_defined",
             t_a_damaged_inbox_record_makes_push_and_clear_defined},
            {"unsound_fields_refuse_push_and_never_touch_the_storage",
             t_unsound_fields_refuse_push_and_never_touch_the_storage},
            {"clear_of_an_unsound_inbox_resets_the_fields_and_skips_the_bytes",
             t_clear_of_an_unsound_inbox_resets_the_fields_and_skips_the_bytes},
            {"push_does_not_read_the_storage_so_damage_is_found_by_peek",
             t_push_does_not_read_the_storage_so_damage_is_found_by_peek})
