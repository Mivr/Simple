#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_bench.h"

enum { LATER_S = BENCH_NOW_S + 2 * BENCH_DAY_S, OTHER_SYSTEM = 5, INVOICES_KIND = 0x0D01, NEVER_SEQ = 999999 };

static payreq_raises before;

static bool overdue_open(uint32_t count) {
    if (!payreq_bench_open()) return false;
    for (uint32_t request = 1; request <= count; request++) {
        if (bench_open_due(payreq_bench_today()) != request) return false;
    }
    return true;
}

static uint64_t raise_seq_at(int64_t now_s) {
    if (payreq_bench_tick(now_s) != EVTEST_OK) return 0;
    return payreq_bench_seq_of(MONEY_FOREIGN_NOTIFY_RAISE);
}

static evtest_rc deliver_refusal(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .module = 0, .kind = 9, .emit_kind = 9, .origin_system = origin_system};
    evtest_event event = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof refusal, .payload = &refusal,
                          .time_us = bench_us(LATER_S + 30), .stored = true};
    evtest_rc delivered = evtest_kit_deliver(payreq_bench_kit(), &event);
    if (delivered != EVTEST_OK) return delivered;
    return evtest_kit_fold_delivery(payreq_bench_kit(), &event);
}

static bool only_refused_about(uint16_t kind, uint32_t subject) {
    bank_raise_refused refused;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t expected[BANK_SUBJECT_BYTES] = {0};
    memcpy(expected, &subject, sizeof subject);
    if (evtest_output_count(&payreq_bench_kit()->bench) != 1) return false;
    if (!payreq_bench_output(BANK_RAISE_REFUSED, 0, &head, &payload)) return false;
    memcpy(&refused, payload, sizeof refused);
    return refused.kind == kind && memcmp(refused.subject, expected, sizeof expected) == 0;
}

static void keep_before(void) {
    memcpy(&before, payreq_bench_raises(), sizeof before);
}

static bool unchanged(void) {
    return memcmp(&before, payreq_bench_raises(), sizeof before) == 0;
}

static void t_raises_at_most_one_per_tick(ctest_t *test) {
    CHECK(test, overdue_open(3));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_U64(test, payreq_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 1);
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + 60), EVTEST_OK);
    CHECK_EQ_U64(test, payreq_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 2));
}

static void t_pending_raise_is_not_repeated(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK(test, payreq_waiting(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK(test, !payreq_raised(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + 60), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
}

static void t_a_rejected_raise_is_raised_again_later_while_the_finding_holds(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_rejected(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK(test, !payreq_waiting(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK(test, !payreq_raised(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + 60), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK_EQ_I64(test, payreq_bench_rejected(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_mark(1, payreq_bench_today(), false), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + 120), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    uint64_t seq;
    CHECK(test, overdue_open(1));
    seq = raise_seq_at(LATER_S);
    CHECK(test, seq != 0);
    CHECK_EQ_I64(test, deliver_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, only_refused_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK_EQ_U64(test, payreq_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 0);
    CHECK(test, !payreq_waiting(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + 60), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
}

static void t_a_refusal_routed_back_forwards_nothing(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, deliver_refusal(raise_seq_at(LATER_S), BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&payreq_bench_kit()->bench, 0, &head, &payload));
    CHECK(test, head.kind / EV_SCOPE_KINDS == BANK_SCOPE);
}

static void t_the_book_remembers_the_seq_of_its_own_notify_raise(ctest_t *test) {
    uint64_t seq;
    const payreq_pending *pending = NULL;
    CHECK(test, overdue_open(1));
    seq = raise_seq_at(LATER_S);
    CHECK(test, seq != 0);
    for (uint32_t slot = 0; slot < PAYREQ_PENDING_CAP; slot++) {
        if (payreq_bench_raises()->pending[slot].used != 0) pending = &payreq_bench_raises()->pending[slot];
    }
    CHECK(test, pending != NULL);
    if (pending == NULL) return;
    CHECK_EQ_U64(test, pending->seq, seq);
    CHECK_EQ_U64(test, pending->kind, BANK_NOTIFY_PAYMENT_OVERDUE);
    CHECK_EQ_U64(test, pending->subject, 1);
}

static void t_a_second_refusal_for_the_same_forward_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, overdue_open(1));
    seq = raise_seq_at(LATER_S);
    CHECK_EQ_I64(test, deliver_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_I64(test, deliver_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
}

static void t_a_refusal_for_a_request_never_forwarded_answers_nothing(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK(test, raise_seq_at(LATER_S) != 0);
    keep_before();
    CHECK_EQ_I64(test, deliver_refusal(NEVER_SEQ, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, deliver_refusal(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
    CHECK(test, unchanged());
}

static void t_a_refusal_from_another_system_number_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, overdue_open(1));
    seq = raise_seq_at(LATER_S);
    keep_before();
    CHECK_EQ_I64(test, deliver_refusal(seq, OTHER_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
    CHECK(test, unchanged());
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, overdue_open(1));
    keep_before();
    payreq_bench_refusing(true);
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_REFUSED);
    payreq_bench_refusing(false);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&payreq_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + 60), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK(test, payreq_raised(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK(test, !payreq_waiting(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 1));
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_rejected(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK(test, unchanged());
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    CHECK(test, overdue_open(1));
    keep_before();
    CHECK_EQ_I64(test, payreq_bench_rejected(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, 2), EVTEST_OK);
    CHECK(test, payreq_raised(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 2));
    CHECK(test, raise_seq_at(LATER_S) != 0);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
}

static void t_a_reply_it_does_not_know_still_completes_the_conversation(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, bench_opened(INVOICES_KIND, 1), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_rejected(INVOICES_KIND, 1), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, PAYREQ_REQUESTS_CAP + 1u), EVTEST_OK);
    CHECK_EQ_U64(test, payreq_bench_raises()->n_ignored, 1);
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK(test, payreq_raised(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 1));
    CHECK(test, !payreq_waiting(payreq_bench_raises(), BANK_NOTIFY_PAYMENT_OVERDUE, 1));
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    notify_opened opened = {.kind = BANK_NOTIFY_PAYMENT_OVERDUE, .title_bytes = 0, .night = 0, .amount_cents = 1};
    uint32_t subject = 1;
    memcpy(opened.subject, &subject, sizeof subject);
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, payreq_bench_fold(MONEY_FOREIGN_NOTIFY_OPENED, &opened, sizeof opened, true), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, bench_opened(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
}

static void t_a_full_pending_table_raises_nothing_more(ctest_t *test) {
    CHECK(test, overdue_open(1));
    for (uint32_t subject = 0; subject < PAYREQ_PENDING_CAP; subject++) {
        CHECK_EQ_I64(test, payreq_bench_fold_raise(BANK_NOTIFY_CARD_GAP, PAYREQ_NIGHT_FIRST + subject), EVTEST_OK);
    }
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&payreq_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, payreq_bench_fold_raise(BANK_NOTIFY_PAYMENT_OVERDUE, 1), EVTEST_OK);
    CHECK_EQ_U64(test, payreq_bench_raises()->n_pending_full, 1);
    CHECK_EQ_I64(test, payreq_bench_rejected(BANK_NOTIFY_CARD_GAP, PAYREQ_NIGHT_FIRST), EVTEST_OK);
    CHECK_EQ_I64(test, payreq_bench_tick(LATER_S + 60), EVTEST_OK);
    CHECK(test, payreq_bench_raised_about(BANK_NOTIFY_PAYMENT_OVERDUE, 1));
}

CTEST_SUITE("payreq_raise",
            {"raises_at_most_one_per_tick", t_raises_at_most_one_per_tick},
            {"pending_raise_is_not_repeated", t_pending_raise_is_not_repeated},
            {"a_rejected_raise_is_raised_again_later_while_the_finding_holds",
             t_a_rejected_raise_is_raised_again_later_while_the_finding_holds},
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"a_refusal_routed_back_forwards_nothing", t_a_refusal_routed_back_forwards_nothing},
            {"the_book_remembers_the_seq_of_its_own_notify_raise", t_the_book_remembers_the_seq_of_its_own_notify_raise},
            {"a_second_refusal_for_the_same_forward_answers_nothing",
             t_a_second_refusal_for_the_same_forward_answers_nothing},
            {"a_refusal_for_a_request_never_forwarded_answers_nothing",
             t_a_refusal_for_a_request_never_forwarded_answers_nothing},
            {"a_refusal_from_another_system_number_answers_nothing",
             t_a_refusal_from_another_system_number_answers_nothing},
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_first_reply_for_an_open_request_is_answered", t_a_first_reply_for_an_open_request_is_answered},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_it_does_not_know_still_completes_the_conversation",
             t_a_reply_it_does_not_know_still_completes_the_conversation},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"a_full_pending_table_raises_nothing_more", t_a_full_pending_table_raises_nothing_more})
