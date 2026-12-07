#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

static const kit_shape SMALL = {.inbox_bytes = 256, .inbox_inputs = 8, .text_max = 64};

static evinbox inbox;
static kit_storage *storage;

static void open_small(ctest_t *test) {
    storage = kit_storage_open(256);
    CHECK(test, evinbox_kit_open(&inbox, storage, &SMALL));
}

static void expect_refused(ctest_t *test, const evinbox_entry *entry, evinbox_rc expected) {
    kit_snapshot(&inbox);
    CHECK_EQ_I64(test, evinbox_push(&inbox, entry), expected);
    CHECK(test, kit_unchanged(&inbox));
    CHECK(test, evinbox_kit_guards_hold(storage, 256));
}

static void t_push_copies_the_entry_in_and_returns_ok(ctest_t *test) {
    unsigned char payload[KIT_TICK_BYTES];
    evinbox_entry entry = {.kind = KIT_TICK, .payload = payload};
    evinbox_entry peeked;
    unsigned char header[8] = {0};
    open_small(test);
    entry.len = kit_tick(payload, 7);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_OK);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 1);
    CHECK(test, evinbox_peek(&inbox, &peeked));
    CHECK_EQ_U64(test, peeked.kind, KIT_TICK);
    CHECK_EQ_U64(test, peeked.len, KIT_TICK_BYTES);
    CHECK_EQ_MEM(test, peeked.payload, peeked.len, payload, sizeof payload);
    header[0] = KIT_TICK & 0xFF;
    header[1] = KIT_TICK >> 8;
    header[4] = KIT_TICK_BYTES;
    CHECK_EQ_MEM(test, storage->bytes, sizeof header, header, sizeof header);
    CHECK_EQ_U64(test, inbox.end, 16);
}

static void t_push_pads_the_entry_with_zero_to_eight(ctest_t *test) {
    open_small(test);
    memset(storage->bytes, 0x55, 256);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 5, 'x'), EVINBOX_OK);
    CHECK_EQ_U64(test, inbox.end, 8 + 16);
    CHECK(test, evinbox_kit_all_zero(storage->bytes + 8 + 8 + 5, 3));
    CHECK_EQ_U64(test, storage->bytes[8 + 8], 'x');
}

static void t_push_refuses_null_arguments_with_arg(ctest_t *test) {
    unsigned char payload[KIT_TICK_BYTES];
    evinbox_entry entry = {.kind = KIT_TICK, .payload = NULL, .len = KIT_TICK_BYTES};
    open_small(test);
    CHECK_EQ_I64(test, evinbox_push(NULL, &entry), EVINBOX_ARG);
    expect_refused(test, NULL, EVINBOX_ARG);
    expect_refused(test, &entry, EVINBOX_ARG);
    entry.payload = payload;
    entry.len = kit_tick(payload, 1);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_OK);
}

static void t_push_refuses_an_uninitialised_inbox_with_arg(ctest_t *test) {
    evinbox blank;
    evinbox_entry entry = {.kind = KIT_PING};
    memset(&blank, 0, sizeof blank);
    CHECK_EQ_I64(test, evinbox_push(&blank, &entry), EVINBOX_ARG);
    CHECK_EQ_U64(test, evinbox_count(&blank), 0);
}

static void t_push_refuses_a_kind_that_is_not_an_input(ctest_t *test) {
    unsigned char payload[KIT_TICK_BYTES];
    evinbox_entry entry = {.kind = KIT_DONE, .payload = payload, .len = KIT_TICK_BYTES};
    const uint16_t kinds[] = {KIT_DONE, KIT_UNDECLARED, EV_KIND_STARTED, EV_KIND_STEP_REFUSED, EV_NO_KIND};
    open_small(test);
    kit_tick(payload, 1);
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        entry.kind = kinds[index];
        expect_refused(test, &entry, EVINBOX_NOT_INPUT);
    }
}

static void t_push_refuses_a_payload_with_a_bad_layout(ctest_t *test) {
    unsigned char payload[KIT_TICK_BYTES + 8];
    evinbox_entry entry = {.kind = KIT_TICK, .payload = payload, .len = KIT_TICK_BYTES};
    open_small(test);
    kit_tick(payload, 1);
    payload[7] = 1;
    expect_refused(test, &entry, EVINBOX_INVALID);
    kit_tick(payload, 1);
    entry.len = KIT_TICK_BYTES - 4;
    expect_refused(test, &entry, EVINBOX_INVALID);
    entry.kind = KIT_PING;
    entry.len = 8;
    expect_refused(test, &entry, EVINBOX_INVALID);
    entry.kind = KIT_NOTE;
    entry.len = kit_note(payload, 0, 'a') + 4;
    expect_refused(test, &entry, EVINBOX_INVALID);
}

static void t_push_refuses_a_payload_with_a_bad_value(ctest_t *test) {
    unsigned char payload[KIT_TICK_BYTES];
    evinbox_entry entry = {.kind = KIT_TICK, .payload = payload, .len = KIT_TICK_BYTES};
    open_small(test);
    kit_tick(payload, KIT_TICK_MOST + 1);
    expect_refused(test, &entry, EVINBOX_INVALID);
    kit_tick(payload, KIT_TICK_MOST);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_OK);
}

static void t_push_refuses_a_length_past_the_event_cap(ctest_t *test) {
    static unsigned char big[KIT_PAYLOAD_CAP + 64];
    evinbox_entry entry = {.kind = KIT_NOTE, .payload = big, .len = KIT_PAYLOAD_CAP + 8};
    open_small(test);
    expect_refused(test, &entry, EVINBOX_INVALID);
    entry.len = 0xFFFFFFF8u;
    expect_refused(test, &entry, EVINBOX_INVALID);
}

static void t_push_checks_in_order_arg_then_kind_then_payload_then_room(ctest_t *test) {
    unsigned char payload[KIT_TICK_BYTES] = {0};
    evinbox_entry entry = {.kind = KIT_UNDECLARED, .payload = NULL, .len = 8};
    open_small(test);
    expect_refused(test, &entry, EVINBOX_ARG);
    entry.payload = payload;
    expect_refused(test, &entry, EVINBOX_NOT_INPUT);
    entry.kind = KIT_NOTE;
    payload[0] = 200;
    expect_refused(test, &entry, EVINBOX_INVALID);
    for (uint32_t count = 0; count < 8; count++) CHECK_EQ_I64(test, kit_push_tick(&inbox, count), EVINBOX_OK);
    entry.kind = KIT_NOTE;
    expect_refused(test, &entry, EVINBOX_INVALID);
}

CTEST_SUITE("evinbox_push",
            {"push_copies_the_entry_in_and_returns_ok", t_push_copies_the_entry_in_and_returns_ok},
            {"push_pads_the_entry_with_zero_to_eight", t_push_pads_the_entry_with_zero_to_eight},
            {"push_refuses_null_arguments_with_arg", t_push_refuses_null_arguments_with_arg},
            {"push_refuses_an_uninitialised_inbox_with_arg", t_push_refuses_an_uninitialised_inbox_with_arg},
            {"push_refuses_a_kind_that_is_not_an_input", t_push_refuses_a_kind_that_is_not_an_input},
            {"push_refuses_a_payload_with_a_bad_layout", t_push_refuses_a_payload_with_a_bad_layout},
            {"push_refuses_a_payload_with_a_bad_value", t_push_refuses_a_payload_with_a_bad_value},
            {"push_refuses_a_length_past_the_event_cap", t_push_refuses_a_length_past_the_event_cap},
            {"push_checks_in_order_arg_then_kind_then_payload_then_room",
             t_push_checks_in_order_arg_then_kind_then_payload_then_room})
