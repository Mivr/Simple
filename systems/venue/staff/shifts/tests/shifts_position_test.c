#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

static bool answered(uint32_t index, uint8_t outcome, uint8_t reason, uint8_t position) {
    bench_answer answer = {.tool = STAFF_TOOL_SET_POSITION, .outcome = outcome, .reason = reason,
                           .position = position};
    return bench_is_answered(index, &answer);
}

static bool answered_holding(uint32_t index, uint8_t outcome, uint8_t position, uint32_t holder) {
    bench_answer answer = {.tool = STAFF_TOOL_SET_POSITION, .outcome = outcome, .position = position, .holder = holder};
    return bench_is_answered(index, &answer);
}

static uint8_t refused_with(uint8_t number, const char *name, int32_t pay_cents) {
    uint32_t count;
    if (bench_put_position(number, name, pay_cents, true) != EVTEST_OK) return 0xFF;
    count = shifts_bench_count();
    if (count != 2 || shifts_bench_kind(0) != STAFF_SHIFTS_REJECTED || shifts_bench_kind(1) != STAFF_ANSWERED_SHIFTS) return 0xFE;
    for (uint8_t reason = 1; reason <= STAFF_SHIFT_REASON_LAST; reason++) {
        if (bench_is_rejected(0, STAFF_SHIFT_COMMAND_PUT_POSITION, reason)) return reason;
    }
    return 0xFD;
}

static void t_put_position_adds_at_the_lowest_free_id(ctest_t *test) {
    CHECK(test, shifts_bench_open());
    CHECK_EQ_I64(test, bench_put_position(0, "barman", 7000, true), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 2);
    CHECK(test, bench_is_position_set(0, 1, "barman", 7000));
    CHECK(test, answered_holding(1, STAFF_OUTCOME_CHANGED, 1, 1));
    CHECK_EQ_I64(test, bench_put_position(0, "host", SHIFTS_NO_PAY, true), EVTEST_OK);
    CHECK(test, bench_is_position_set(0, 2, "host", SHIFTS_NO_PAY));
    CHECK_EQ_U64(test, shifts_position_by_name(bench_roster(), core_str_from_cstr("HOST")), 2);
    CHECK_EQ_I64(test, shifts_position_of(bench_roster(), 2)->pay_cents, SHIFTS_NO_PAY);
}

static void t_put_position_changes_a_set_id_and_is_silent_when_identical(ctest_t *test) {
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_positions());
    CHECK_EQ_I64(test, bench_put_position(1, "barman", 7500, true), EVTEST_OK);
    CHECK(test, bench_is_position_set(0, 1, "barman", 7500));
    CHECK_EQ_I64(test, shifts_position_of(bench_roster(), 1)->pay_cents, 7500);
    CHECK_EQ_I64(test, bench_put_position(1, "barman", 7500, true), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK(test, answered(0, STAFF_OUTCOME_UNCHANGED, 0, 1));
    CHECK_EQ_I64(test, bench_put_position(1, "bar staff", 7500, true), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_position_by_name(bench_roster(), core_str_from_cstr("bar staff")), 1);
    CHECK_EQ_U64(test, shifts_position_by_name(bench_roster(), core_str_from_cstr("barman")), 0);
}

static void t_a_new_position_answers_holder_1(ctest_t *test) {
    CHECK(test, shifts_bench_open());
    CHECK_EQ_I64(test, bench_put_position(0, "barman", 7000, true), EVTEST_OK);
    CHECK(test, answered_holding(1, STAFF_OUTCOME_CHANGED, 1, 1));
    CHECK(test, !answered_holding(1, STAFF_OUTCOME_CHANGED, 1, 0));
}

static void t_changing_a_set_position_answers_holder_0(ctest_t *test) {
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_positions());
    CHECK_EQ_I64(test, bench_put_position(1, "bar staff", 7500, true), EVTEST_OK);
    CHECK(test, answered_holding(1, STAFF_OUTCOME_CHANGED, 1, 0));
    CHECK(test, !answered_holding(1, STAFF_OUTCOME_CHANGED, 1, 1));
}

static void t_an_unchanged_position_answers_holder_0(ctest_t *test) {
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_positions());
    CHECK_EQ_I64(test, bench_put_position(1, "barman", 7500, true), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put_position(1, "barman", 7500, true), EVTEST_OK);
    CHECK(test, answered_holding(0, STAFF_OUTCOME_UNCHANGED, 1, 0));
}

static void t_put_position_rejects_in_check_order(ctest_t *test) {
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_positions());
    CHECK_EQ_U64(test, refused_with(33, " x", -2), STAFF_SHIFT_REASON_NO_POSITION);
    CHECK(test, answered(1, STAFF_OUTCOME_REFUSED, STAFF_SHIFT_REASON_NO_POSITION, 33));
    CHECK_EQ_U64(test, refused_with(9, "x", 1), STAFF_SHIFT_REASON_NO_POSITION);
    CHECK_EQ_U64(test, refused_with(1, " x", -2), STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_U64(test, refused_with(1, "x", -2), STAFF_SHIFT_REASON_BAD_PAY);
    CHECK_EQ_U64(test, refused_with(1, "x", SHIFTS_PAY_MAX_CENTS + 1), STAFF_SHIFT_REASON_BAD_PAY);
    CHECK_EQ_U64(test, refused_with(1, "HOST", 1), STAFF_SHIFT_REASON_NAME_TAKEN);
    CHECK_EQ_U64(test, refused_with(0, "Door", 1), STAFF_SHIFT_REASON_NAME_TAKEN);
    CHECK_EQ_U64(test, bench_roster()->n_rejected, 7);
}

static void t_a_rejection_names_the_position_asked_for(ctest_t *test) {
    staff_shift_refusal refusal;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_positions());
    CHECK_EQ_U64(test, refused_with(33, "x", 1), STAFF_SHIFT_REASON_NO_POSITION);
    CHECK(test, evtest_output(&shifts_bench_kit()->bench, 0, &head, &payload));
    memcpy(&refusal, payload, sizeof refusal);
    CHECK_EQ_U64(test, refusal.subject[0], 33);
    CHECK_EQ_U64(test, refusal.command, STAFF_SHIFT_COMMAND_PUT_POSITION);
    CHECK_EQ_U64(test, refusal.position, 0);
}

static void t_a_position_name_follows_the_text_rules(ctest_t *test) {
    staff_put_position request = {.call = shifts_bench_call(STAFF_TOOL_SET_POSITION), .pay_cents = 1};
    CHECK(test, shifts_bench_open());
    CHECK_EQ_U64(test, refused_with(0, "", 1), STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_U64(test, refused_with(0, "bar ", 1), STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_U64(test, refused_with(0, "bar|man", 1), STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_U64(test, refused_with(0, "bar\tman", 1), STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_U64(test, refused_with(0, "bar\x7f" "man", 1), STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_U64(test, refused_with(0, "\xc0\xaf", 1), STAFF_SHIFT_REASON_BAD_TEXT);
    CHECK_EQ_U64(test, refused_with(0, "\xed\xa0\x80", 1), STAFF_SHIFT_REASON_BAD_TEXT);
    memcpy(request.name, "a\0b", 3);
    CHECK_EQ_I64(test, shifts_bench_send(STAFF_SHIFTS_PUT_POSITION, &(bench_payload){&request, sizeof request, NULL, 0}), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_kind(0), STAFF_SHIFTS_REJECTED);
    CHECK(test, bench_is_rejected(0, STAFF_SHIFT_COMMAND_PUT_POSITION, STAFF_SHIFT_REASON_BAD_TEXT));
    CHECK_EQ_I64(test, bench_put_position(0, "garderobe \xc3\xa9t\xc3\xa9 crew 24b", 1, true), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_kind(0), STAFF_SHIFTS_POSITION_SET);
    CHECK_EQ_U64(test, shifts_position_of(bench_roster(), 1)->name[23], 'b');
}

static void t_a_request_with_a_call_out_of_range_is_dropped_without_an_answer(ctest_t *test) {
    staff_put_position request = {.call = shifts_bench_call(STAFF_TOOL_SET_POSITION), .pay_cents = 1};
    CHECK(test, shifts_bench_open());
    memcpy(request.name, "barman", 6);
    request.call.ticket.tool = CALL_TOOL_MAX + 1;
    CHECK_EQ_I64(test, shifts_bench_send(STAFF_SHIFTS_PUT_POSITION, &(bench_payload){&request, sizeof request, NULL, 0}), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
    request.call = shifts_bench_call(STAFF_TOOL_SET_POSITION);
    request.call.address.slot = CALL_SLOT_MAX + 1;
    CHECK_EQ_I64(test, shifts_bench_send(STAFF_SHIFTS_PUT_POSITION, &(bench_payload){&request, sizeof request, NULL, 0}), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
    CHECK(test, shifts_position_of(bench_roster(), 1) == NULL);
}

CTEST_SUITE("shifts_position",
    {"put_position_adds_at_the_lowest_free_id", t_put_position_adds_at_the_lowest_free_id},
    {"put_position_changes_a_set_id_and_is_silent_when_identical",
     t_put_position_changes_a_set_id_and_is_silent_when_identical},
    {"a_new_position_answers_holder_1", t_a_new_position_answers_holder_1},
    {"changing_a_set_position_answers_holder_0", t_changing_a_set_position_answers_holder_0},
    {"an_unchanged_position_answers_holder_0", t_an_unchanged_position_answers_holder_0},
    {"put_position_rejects_in_check_order", t_put_position_rejects_in_check_order},
    {"a_rejection_names_the_position_asked_for", t_a_rejection_names_the_position_asked_for},
    {"a_position_name_follows_the_text_rules", t_a_position_name_follows_the_text_rules},
    {"a_request_with_a_call_out_of_range_is_dropped_without_an_answer",
     t_a_request_with_a_call_out_of_range_is_dropped_without_an_answer})
