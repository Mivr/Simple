#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv/tests/resv_bench.h"

static const bench_texts called = {{NULL, NULL, NULL, NULL, "Guest called"}};

static bool open_with_change(void) {
    resv_request request = bench_cancel(1);
    if (!resv_bench_open() || bench_seed_row(1, 1, "booth-1") != 1) return false;
    return bench_ask(&request, &called) == 1;
}

static uint32_t answers(uint32_t outputs) {
    uint32_t count = 0;
    if (outputs > 100) return 1000;
    for (uint32_t index = 0; index < outputs; index++) {
        uint16_t kind = resv_bench_kind(index);
        if (kind == RESERVATIONS_APPLIED || kind == RESERVATIONS_FAILED) count++;
    }
    return count;
}

static uint32_t send_outcome(uint16_t kind, const reservations_outcome *outcome) {
    return bench_send(kind, outcome, sizeof *outcome);
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    CHECK(test, open_with_change());
    CHECK_EQ_U64(test, bench_fail(1, "website: table taken"), 1);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_FAILED);
    CHECK_EQ_STR(test, bench_outcome(0).reason, "website: table taken");
    CHECK(test, open_with_change());
    CHECK_EQ_U64(test, bench_apply(1), 1);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_APPLIED);
    CHECK_EQ_U64(test, bench_outcome(0).change, 1);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    CHECK(test, open_with_change());
    CHECK_EQ_U64(test, answers(bench_apply(1)), 1);
    CHECK_EQ_U64(test, answers(bench_apply(1)), 0);
    CHECK_EQ_U64(test, answers(bench_fail(1, "website: busy")), 0);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_NOT_WAITING);
    CHECK(test, open_with_change());
    CHECK_EQ_U64(test, answers(bench_fail(1, "website: busy")), 1);
    CHECK_EQ_U64(test, answers(bench_fail(1, "website: busy")), 0);
    CHECK_EQ_U64(test, answers(bench_apply(1)), 0);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_NOT_WAITING);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    CHECK(test, open_with_change());
    CHECK_EQ_U64(test, bench_apply(9), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bench_fail(9, "website: busy"), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, resv_bench_rejected(0).change, 9);
    CHECK_EQ_U64(test, answers(bench_apply(0)), 0);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_WAITING);
}

static void fold_stored_answer(uint16_t kind) {
    reservations_outcome outcome = resv_bench_result(1, kind == RESERVATIONS_FAILED ? "website: busy" : NULL);
    outcome.kind = RESERVATIONS_KIND_CANCEL;
    (void)bench_fold_stored(kind, &outcome, sizeof outcome);
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    CHECK(test, open_with_change());
    fold_stored_answer(RESERVATIONS_FAILED);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_FAILED);
    CHECK_EQ_U64(test, answers(bench_fail(1, "website: busy")), 0);
    CHECK_EQ_U64(test, answers(bench_apply(1)), 0);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_NOT_WAITING);
    CHECK(test, open_with_change());
    fold_stored_answer(RESERVATIONS_APPLIED);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_APPLIED);
    CHECK_EQ_U64(test, bench_apply(1), 0);
    CHECK_EQ_U64(test, answers(bench_fail(1, "website: busy")), 0);
}

static void check_unknown_completes(ctest_t *test, uint16_t kind, reservations_outcome outcome, const char *reason) {
    CHECK(test, open_with_change());
    CHECK_EQ_U64(test, send_outcome(kind, &outcome), 2);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_REJECTED);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, resv_bench_kind(1), RESERVATIONS_FAILED);
    CHECK_EQ_STR(test, bench_outcome(1).reason, reason);
    CHECK_EQ_U64(test, bench_outcome(1).kind, RESERVATIONS_KIND_CANCEL);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_FAILED);
    CHECK_EQ_U64(test, answers(send_outcome(kind, &outcome)), 0);
}

static void t_a_reply_it_does_not_know_still_completes_the_conversation(ctest_t *test) {
    reservations_outcome outcome = resv_bench_result(1, "website: odd");
    outcome.kind = RESERVATIONS_KIND_BOOK + 1;
    check_unknown_completes(test, RESERVATIONS_APPLY, outcome, "website: odd");
    outcome = resv_bench_result(1, NULL);
    outcome.fields = 0xFF;
    check_unknown_completes(test, RESERVATIONS_APPLY, outcome, "");
    outcome = resv_bench_result(1, "website: odd");
    outcome.texts = 0xFF;
    check_unknown_completes(test, RESERVATIONS_FAIL, outcome, "website: odd");
    outcome = resv_bench_result(1, "website: odd");
    outcome.applies = 2;
    outcome.reason[3] = (char)0xFF;
    check_unknown_completes(test, RESERVATIONS_FAIL, outcome, "");
}

static uint8_t lone_refusal(uint16_t kind, const reservations_outcome *outcome) {
    if (send_outcome(kind, outcome) != 1) return BENCH_NO_OUTPUT;
    return resv_bench_reason(0);
}

static void t_a_known_kind_fields_or_texts_in_a_reply_is_bad_field(ctest_t *test) {
    static const uint16_t commands[2] = {RESERVATIONS_APPLY, RESERVATIONS_FAIL};
    CHECK(test, open_with_change());
    for (size_t index = 0; index < 2; index++) {
        reservations_outcome outcome = resv_bench_result(1, commands[index] == RESERVATIONS_FAIL ? "website: odd" : NULL);
        outcome.kind = RESERVATIONS_KIND_CANCEL;
        CHECK_EQ_U64(test, lone_refusal(commands[index], &outcome), RESERVATIONS_REJECT_BAD_FIELD);
        outcome.kind = 0;
        outcome.fields = RESERVATIONS_CHANGE_STATUS;
        CHECK_EQ_U64(test, lone_refusal(commands[index], &outcome), RESERVATIONS_REJECT_BAD_FIELD);
        outcome.fields = 0;
        outcome.texts = RESERVATIONS_TEXT_BIT_REASON;
        CHECK_EQ_U64(test, lone_refusal(commands[index], &outcome), RESERVATIONS_REJECT_BAD_FIELD);
        CHECK_EQ_U64(test, resv_bench_rejected(0).command,
                     commands[index] == RESERVATIONS_APPLY ? RESERVATIONS_COMMAND_APPLY : RESERVATIONS_COMMAND_FAIL);
    }
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_WAITING);
}

static void t_an_apply_carrying_a_reason_is_bad_field(ctest_t *test) {
    reservations_outcome outcome = resv_bench_result(1, "website: odd");
    CHECK(test, open_with_change());
    CHECK_EQ_U64(test, lone_refusal(RESERVATIONS_APPLY, &outcome), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_WAITING);
}

static void t_a_stored_change_with_unknown_values_is_answered_in_range(ctest_t *test) {
    resv_request request = bench_cancel(1);
    CHECK(test, resv_bench_open());
    request.change = 1;
    request.kind = RESERVATIONS_KIND_BOOK + 1;
    request.fields = 0xFF;
    request.texts = 0xFF;
    CHECK_EQ_I64(test, bench_fold_requested(&request, NULL, true), EVTEST_OK);
    request.change = 2;
    CHECK_EQ_I64(test, bench_fold_requested(&request, NULL, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_fail(1, "website: odd"), 1);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_FAILED);
    CHECK_EQ_U64(test, bench_outcome(0).kind, 0);
    CHECK_EQ_U64(test, bench_outcome(0).fields, 0);
    CHECK_EQ_U64(test, bench_outcome(0).texts, 0);
    CHECK_EQ_U64(test, resv_bench_tick(), 1);
    CHECK_EQ_U64(test, bench_outcome(0).change, 2);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 2)->state, RESV_ENTRY_FAILED);
}

CTEST_SUITE("resv_reply", {"a_first_reply_for_an_open_request_is_answered", t_a_first_reply_for_an_open_request_is_answered},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"a_reply_it_does_not_know_still_completes_the_conversation",
             t_a_reply_it_does_not_know_still_completes_the_conversation},
            {"a_known_kind_fields_or_texts_in_a_reply_is_bad_field",
             t_a_known_kind_fields_or_texts_in_a_reply_is_bad_field},
            {"an_apply_carrying_a_reason_is_bad_field", t_an_apply_carrying_a_reason_is_bad_field},
            {"a_stored_change_with_unknown_values_is_answered_in_range",
             t_a_stored_change_with_unknown_values_is_answered_in_range})
