#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

enum { LARGEST_ENTRY = 8 + EV_MAX_PAYLOAD_BYTES };

static evinbox inbox;
static kit_storage *storage;

static void open_large(ctest_t *test, uint32_t bytes, uint32_t inputs) {
    kit_shape shape = {.inbox_bytes = bytes, .inbox_inputs = inputs, .text_max = KIT_BULK_TEXT};
    storage = kit_storage_open(bytes);
    CHECK(test, evinbox_kit_open(&inbox, storage, &shape));
}

static void open_zero(ctest_t *test, uint32_t bytes, uint32_t inputs) {
    kit_shape shape = {.inbox_bytes = bytes, .inbox_inputs = inputs, .text_max = 8};
    storage = kit_storage_open(bytes);
    CHECK(test, evinbox_kit_open(&inbox, storage, &shape));
}

static void t_an_input_of_the_largest_size_the_event_cap_allows(ctest_t *test) {
    evinbox_entry entry;
    open_large(test, LARGEST_ENTRY, 4);
    CHECK_EQ_I64(test, kit_push_note(&inbox, KIT_BULK_TEXT, 'm'), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, LARGEST_ENTRY);
    CHECK(test, evinbox_peek(&inbox, &entry));
    CHECK_EQ_U64(test, entry.len, EV_MAX_PAYLOAD_BYTES);
    CHECK(test, kit_front_is_note(&inbox, KIT_BULK_TEXT, 'm'));
    CHECK(test, evinbox_kit_guards_hold(storage, LARGEST_ENTRY));
}

static void t_a_second_largest_input_is_full_when_only_one_fits(ctest_t *test) {
    open_large(test, LARGEST_ENTRY, 4);
    CHECK_EQ_I64(test, kit_push_note(&inbox, KIT_BULK_TEXT, 'm'), EVINBOX_OK);
    kit_snapshot(&inbox);
    CHECK_EQ_I64(test, kit_push_note(&inbox, KIT_BULK_TEXT, 'n'), EVINBOX_FULL);
    CHECK(test, kit_unchanged(&inbox));
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_FULL);
    evinbox_take(&inbox);
    CHECK(test, evinbox_kit_all_zero(storage->bytes, LARGEST_ENTRY));
    CHECK_EQ_I64(test, kit_push_note(&inbox, KIT_BULK_TEXT, 'n'), EVINBOX_OK);
}

static void t_largest_inputs_wrap_and_keep_their_order(ctest_t *test) {
    open_large(test, 2 * LARGEST_ENTRY, 4);
    CHECK_EQ_I64(test, kit_push_note(&inbox, KIT_BULK_TEXT, 'a'), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_note(&inbox, KIT_BULK_TEXT, 'b'), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_note(&inbox, KIT_BULK_TEXT, 'x'), EVINBOX_FULL);
    evinbox_take(&inbox);
    CHECK_EQ_I64(test, kit_push_note(&inbox, KIT_BULK_TEXT, 'c'), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, LARGEST_ENTRY);
    CHECK(test, kit_front_is_note(&inbox, KIT_BULK_TEXT, 'b'));
    evinbox_take(&inbox);
    CHECK(test, kit_front_is_note(&inbox, KIT_BULK_TEXT, 'c'));
    CHECK(test, evinbox_kit_guards_hold(storage, 2 * LARGEST_ENTRY));
}

static void t_an_input_of_zero_payload_bytes(ctest_t *test) {
    evinbox_entry entry = {.kind = KIT_PING, .payload = NULL, .len = 0};
    evinbox_entry peeked;
    open_zero(test, 64, 4);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, 8);
    CHECK(test, evinbox_peek(&inbox, &peeked));
    CHECK_EQ_U64(test, peeked.kind, KIT_PING);
    CHECK_EQ_U64(test, peeked.len, 0);
    CHECK(test, peeked.payload != NULL);
    evinbox_take(&inbox);
    CHECK(test, evinbox_kit_all_zero(storage->bytes, 64));
}

static void t_zero_payload_inputs_with_a_payload_pointer_and_in_a_row(ctest_t *test) {
    unsigned char spare[8] = {0};
    evinbox_entry entry = {.kind = KIT_PING, .payload = spare, .len = 0};
    open_zero(test, 24, 4);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_OK);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_OK);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_OK);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_FULL);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 3);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 0, 'q'), EVINBOX_FULL);
}

static void t_a_note_with_no_text_is_an_entry_of_sixteen_bytes(ctest_t *test) {
    open_zero(test, 64, 4);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 0, 'q'), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, 16);
    CHECK(test, kit_front_is_note(&inbox, 0, 'q'));
}

static void t_a_ping_with_bytes_is_not_a_zero_payload_input(ctest_t *test) {
    unsigned char spare[8] = {0};
    evinbox_entry entry = {.kind = KIT_PING, .payload = spare, .len = 8};
    open_zero(test, 64, 4);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_INVALID);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
}

CTEST_SUITE("evinbox_size",
            {"an_input_of_the_largest_size_the_event_cap_allows", t_an_input_of_the_largest_size_the_event_cap_allows},
            {"a_second_largest_input_is_full_when_only_one_fits", t_a_second_largest_input_is_full_when_only_one_fits},
            {"largest_inputs_wrap_and_keep_their_order", t_largest_inputs_wrap_and_keep_their_order},
            {"an_input_of_zero_payload_bytes", t_an_input_of_zero_payload_bytes},
            {"zero_payload_inputs_with_a_payload_pointer_and_in_a_row",
             t_zero_payload_inputs_with_a_payload_pointer_and_in_a_row},
            {"a_note_with_no_text_is_an_entry_of_sixteen_bytes", t_a_note_with_no_text_is_an_entry_of_sixteen_bytes},
            {"a_ping_with_bytes_is_not_a_zero_payload_input", t_a_ping_with_bytes_is_not_a_zero_payload_input})
