#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/fixture.h"

static evtest bench;
static evtest unopened;

static evtest_rc deliver_raw(uint16_t kind, const void *payload, uint32_t len, bool stored) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = 1000, .stored = stored};
    return evtest_deliver(&bench, &event);
}

enum { OUTPUT_BYTES = 16 };

_Static_assert(sizeof(counts_added) == OUTPUT_BYTES && sizeof(counts_refused) == OUTPUT_BYTES, "outputs are 16 bytes");

static void expect_output(ctest_t *test, uint32_t index, uint16_t kind, const void *fixed) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, evtest_output(&bench, index, &head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(test, head.kind, kind);
    CHECK_EQ_U64(test, head.len, OUTPUT_BYTES);
    CHECK_EQ_MEM(test, payload, head.len, fixed, OUTPUT_BYTES);
}

static void t_deliver_calls_the_handler_and_keeps_its_output(ctest_t *test) {
    counts_added expected = {.ticket = 7, .counter = 3, .total = 25};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 3, 25), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
    expect_output(test, 0, COUNTS_ADDED, &expected);
}

static void t_deliver_folds_nothing(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 3, 25), EVTEST_OK);
    CHECK_EQ_U64(test, fixture_state(&bench)->changes, 0);
    CHECK_EQ_I64(test, fixture_state(&bench)->total[2], 0);
}

static void t_deliver_handler_sees_folded_state(ctest_t *test) {
    counts_added expected = {.ticket = 7, .counter = 3, .total = 15};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 3, 40), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 3, -25), EVTEST_OK);
    expect_output(test, 0, COUNTS_ADDED, &expected);
}

static void t_deliver_to_a_handler_with_no_output_leaves_none(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_NONE, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_NONE);
}

static void t_not_handled_by_the_named_module(ctest_t *test) {
    counts_poke poke = {.act = POKE_NONE, .arg = 0, .reserved = 0};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, deliver_raw(COUNTS_POKE, &poke, sizeof poke, false), EVTEST_NOT_HANDLED);
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_NOT_HANDLED);
}

static void t_not_handled_kinds_that_the_system_knows(ctest_t *test) {
    counts_note note = {.serial = 1, .text_bytes = 0, .reserved = 0};
    fixture_signal signal = {.value = 4};
    ev_started started = {.starts = 1};
    counts_added added = {.ticket = 1, .counter = 1, .total = 1};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, deliver_raw(COUNTS_NOTE, &note, sizeof note, false), EVTEST_NOT_HANDLED);
    CHECK_EQ_I64(test, deliver_raw(FIXTURE_SIGNAL, &signal, sizeof signal, false), EVTEST_NOT_HANDLED);
    CHECK_EQ_I64(test, deliver_raw(EV_KIND_STARTED, &started, sizeof started, false), EVTEST_NOT_HANDLED);
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADDED, &added, sizeof added, true), EVTEST_NOT_HANDLED);
}

static void t_not_handled_changes_nothing(ctest_t *test) {
    counts_note note = {.serial = 1, .text_bytes = 0, .reserved = 0};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 3, 25), EVTEST_OK);
    CHECK_EQ_I64(test, deliver_raw(COUNTS_NOTE, &note, sizeof note, false), EVTEST_NOT_HANDLED);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 3);
}

static void t_unknown_kind_is_its_own_result(ctest_t *test) {
    counts_add add = {.ticket = 1, .counter = 1, .amount = 1, .reserved = 0};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, deliver_raw(COUNTS_POKE + 1, &add, sizeof add, false), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_I64(test, deliver_raw(2 * EV_SCOPE_KINDS, &add, sizeof add, false), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_I64(test, deliver_raw(EV_NO_KIND, NULL, 0, false), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 1);
}

static void t_invalid_event_layout_and_values(ctest_t *test) {
    counts_add add = {.ticket = 1, .counter = 1, .amount = 1, .reserved = 0};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, &add, sizeof add - 1, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, &add, EV_MAX_PAYLOAD_BYTES + 1, false), EVTEST_INVALID);
    add.reserved = 1;
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, &add, sizeof add, false), EVTEST_INVALID);
    add.reserved = 0;
    add.counter = 0;
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 0, 1), EVTEST_INVALID);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, FIXTURE_LIMIT + 1), EVTEST_INVALID);
}

static void t_invalid_event_changes_nothing(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 3, 25), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 0, 1), EVTEST_INVALID);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 3);
}

static void t_stored_skips_the_value_check_only(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 0, .reason = REFUSED_UNKNOWN, .reserved = 0};
    counts_add add = {.ticket = 7, .counter = 0, .amount = 1, .reserved = 0};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, &add, sizeof add, true), EVTEST_OK);
    expect_output(test, 0, COUNTS_REFUSED, &expected);
}

static void t_stored_still_checks_layout(ctest_t *test) {
    counts_add add = {.ticket = 7, .counter = 0, .amount = 1, .reserved = 5};
    unsigned char longer[sizeof add + 8] = {0};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, &add, sizeof add, true), EVTEST_INVALID);
    add.reserved = 0;
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, &add, sizeof add - 4, true), EVTEST_INVALID);
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, longer, sizeof longer, true), EVTEST_INVALID);
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, NULL, 0, true), EVTEST_INVALID);
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, NULL, sizeof add, true), EVTEST_ARG);
}

static void t_stored_still_checks_the_handler_row_and_the_outputs(ctest_t *test) {
    counts_add add = {.ticket = 7, .counter = 99, .amount = 5000, .reserved = 0};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, &add, sizeof add, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
    CHECK_EQ_I64(test, deliver_raw(COUNTS_ADD, &add, sizeof add, false), EVTEST_INVALID);
}

static void t_refusal_is_reported_with_its_reason(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_UNDECLARED_EMIT);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
}

static void t_every_refusal_of_a_misbehaving_handler_has_its_reason(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_BAD_VALUE, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_INVALID_EMIT);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_OPEN, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_OPEN_RESERVATION);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_TOUCH_STATE, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_STATE_CHANGED);
}

static void t_a_write_past_the_reservation_is_refused(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_STRAY, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_INVALID_EMIT);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_STRAY, 200), EVTEST_REFUSED);
    CHECK(test, fixture_area_zero_from(&bench, 0));
}

static void t_refusal_leaves_the_state_as_it_was(ctest_t *test) {
    static counts_totals before;
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 9, 123), EVTEST_OK);
    memcpy(&before, fixture_state(&bench), sizeof before);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK_EQ_MEM(test, fixture_state(&bench), sizeof before, &before, sizeof before);
}

static void t_refusal_zeroes_the_area_and_drops_earlier_outputs(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_THREE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 3);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_OPEN, 1), EVTEST_REFUSED);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
    CHECK(test, fixture_area_zero_from(&bench, 0));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_NONE, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_NONE);
}

static void t_refused_delivery_still_takes_its_number(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 2);
    CHECK_EQ_I64(test, fixture_deliver_poke(&bench, POKE_NONE, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 3);
}

static void t_deliver_arguments(ctest_t *test) {
    evtest_event event = {.kind = COUNTS_ADD, .len = sizeof(counts_add), .payload = NULL};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, evtest_deliver(NULL, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_deliver(&bench, NULL), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_deliver(&bench, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_deliver(&unopened, &event), EVTEST_ARG);
}

static void t_deliver_numbers_stop_before_they_could_wrap(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    bench.next_seq = UINT64_MAX - EV_MAX_STEP_BYTES;
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_ARG);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
}

static evtest_rc deliver_in_area_of(uint32_t area_bytes) {
    evtest_config config = fixture_config("counts.counter");
    evwire_report report;
    config.area_bytes = area_bytes;
    if (evtest_open(&bench, &config, &report) != EVTEST_OK) return EVTEST_ARG;
    return fixture_deliver_add(&bench, 1, 1);
}

static void t_an_area_that_cannot_hold_the_output_gives_a_refusal(ctest_t *test) {
    CHECK_EQ_I64(test, deliver_in_area_of(EV_STEP_REFUSAL_BYTES), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_OVER_BUDGET);
    CHECK_EQ_I64(test, deliver_in_area_of(EV_STEP_REFUSAL_BYTES + 63), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_OVER_BUDGET);
}

static void t_an_area_that_holds_exactly_the_output_delivers(ctest_t *test) {
    CHECK_EQ_I64(test, deliver_in_area_of(EV_STEP_REFUSAL_BYTES + 64), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
    CHECK_EQ_I64(test, deliver_in_area_of(FIXTURE_AREA_BYTES), EVTEST_OK);
}

CTEST_SUITE("deliver",
            {"deliver_calls_the_handler_and_keeps_its_output", t_deliver_calls_the_handler_and_keeps_its_output},
            {"deliver_folds_nothing", t_deliver_folds_nothing},
            {"deliver_handler_sees_folded_state", t_deliver_handler_sees_folded_state},
            {"deliver_to_a_handler_with_no_output_leaves_none", t_deliver_to_a_handler_with_no_output_leaves_none},
            {"not_handled_by_the_named_module", t_not_handled_by_the_named_module},
            {"not_handled_kinds_that_the_system_knows", t_not_handled_kinds_that_the_system_knows},
            {"not_handled_changes_nothing", t_not_handled_changes_nothing},
            {"unknown_kind_is_its_own_result", t_unknown_kind_is_its_own_result},
            {"invalid_event_layout_and_values", t_invalid_event_layout_and_values},
            {"invalid_event_changes_nothing", t_invalid_event_changes_nothing},
            {"stored_skips_the_value_check_only", t_stored_skips_the_value_check_only},
            {"stored_still_checks_layout", t_stored_still_checks_layout},
            {"stored_still_checks_the_handler_row_and_the_outputs",
             t_stored_still_checks_the_handler_row_and_the_outputs},
            {"refusal_is_reported_with_its_reason", t_refusal_is_reported_with_its_reason},
            {"every_refusal_of_a_misbehaving_handler_has_its_reason",
             t_every_refusal_of_a_misbehaving_handler_has_its_reason},
            {"a_write_past_the_reservation_is_refused", t_a_write_past_the_reservation_is_refused},
            {"refusal_leaves_the_state_as_it_was", t_refusal_leaves_the_state_as_it_was},
            {"refusal_zeroes_the_area_and_drops_earlier_outputs", t_refusal_zeroes_the_area_and_drops_earlier_outputs},
            {"refused_delivery_still_takes_its_number", t_refused_delivery_still_takes_its_number},
            {"deliver_arguments", t_deliver_arguments},
            {"deliver_numbers_stop_before_they_could_wrap", t_deliver_numbers_stop_before_they_could_wrap},
            {"an_area_that_cannot_hold_the_output_gives_a_refusal",
             t_an_area_that_cannot_hold_the_output_gives_a_refusal},
            {"an_area_that_holds_exactly_the_output_delivers", t_an_area_that_holds_exactly_the_output_delivers})
