#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/watch/tests/watch_bench.h"

enum { LATER_S = BENCH_NOW_S + 60, OTHER_SYSTEM = 5, NEVER_SEQ = 999999 };

static watch_raises before;

static bool overdue_open(uint32_t count) {
    if (!watch_bench_open()) return false;
    for (uint32_t invoice = 1; invoice <= count; invoice++) {
        if (bench_overdue() != invoice) return false;
    }
    return true;
}

static uint64_t raise_seq_at(int64_t now_s) {
    if (watch_bench_tick(now_s) != EVTEST_OK) return 0;
    return watch_bench_seq_of(MONEY_FOREIGN_NOTIFY_RAISE);
}

static uint32_t outputs(void) {
    return evtest_output_count(&bench_kit()->bench);
}

static void keep_before(void) {
    memcpy(&before, watch_bench_raises(), sizeof before);
}

static bool unchanged(void) {
    return memcmp(&before, watch_bench_raises(), sizeof before) == 0;
}

static void t_raises_at_most_one_per_tick(ctest_t *test) {
    CHECK(test, overdue_open(3));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, watch_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    CHECK_EQ_U64(test, outputs(), 1);
    CHECK_EQ_I64(test, watch_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 1);
    CHECK(test, bench_raised_about(2));
}

static void t_pending_raise_is_not_repeated(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, watch_waiting(watch_bench_raises(), 1));
    CHECK(test, !watch_raised(watch_bench_raises(), 1));
    CHECK_EQ_I64(test, watch_bench_tick(LATER_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
}

static void t_a_rejected_raise_is_raised_again_later_while_the_finding_holds(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_rejected(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    CHECK(test, !watch_waiting(watch_bench_raises(), 1));
    CHECK(test, !watch_raised(watch_bench_raises(), 1));
    CHECK_EQ_I64(test, watch_bench_tick(LATER_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
    CHECK_EQ_I64(test, watch_bench_rejected(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    CHECK(test, watch_bench_link(1, INVOICES_PAID_ELSEWHERE, 0));
    CHECK_EQ_I64(test, watch_bench_tick(LATER_S + 60), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    uint64_t seq;
    CHECK(test, overdue_open(1));
    seq = raise_seq_at(BENCH_NOW_S);
    CHECK(test, seq != 0);
    CHECK_EQ_I64(test, watch_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, bench_only_refused_about(1));
    CHECK(test, !watch_waiting(watch_bench_raises(), 1));
    CHECK_EQ_I64(test, watch_bench_tick(LATER_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

static void t_a_refusal_routed_back_forwards_nothing(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, watch_bench_refusal(raise_seq_at(BENCH_NOW_S), BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 1);
    CHECK(test, evtest_output(&bench_kit()->bench, 0, &head, &payload));
    CHECK(test, head.kind / EV_SCOPE_KINDS == INVOICES_SCOPE);
}

static void t_the_book_remembers_the_seq_of_its_own_notify_raise(ctest_t *test) {
    uint64_t seq;
    const watch_pending *pending = NULL;
    CHECK(test, overdue_open(1));
    seq = raise_seq_at(BENCH_NOW_S);
    CHECK(test, seq != 0);
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        if (watch_bench_raises()->pending[slot].used != 0) pending = &watch_bench_raises()->pending[slot];
    }
    CHECK(test, pending != NULL);
    if (pending == NULL) return;
    CHECK_EQ_U64(test, pending->seq, seq);
    CHECK_EQ_U64(test, pending->kind, INVOICES_NOTIFY_UNPAID);
    CHECK_EQ_U64(test, pending->invoice, 1);
}

static void t_a_second_refusal_for_the_same_forward_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, overdue_open(1));
    seq = raise_seq_at(BENCH_NOW_S);
    CHECK_EQ_I64(test, watch_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
}

static void t_a_refusal_for_a_request_never_forwarded_answers_nothing(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK(test, raise_seq_at(BENCH_NOW_S) != 0);
    keep_before();
    CHECK_EQ_I64(test, watch_bench_refusal(NEVER_SEQ, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK_EQ_I64(test, watch_bench_refusal(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK(test, unchanged());
}

static void t_a_refusal_from_another_system_number_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, overdue_open(1));
    seq = raise_seq_at(BENCH_NOW_S);
    keep_before();
    CHECK_EQ_I64(test, watch_bench_refusal(seq, OTHER_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK(test, unchanged());
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, overdue_open(1));
    keep_before();
    watch_bench_refusing(true);
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_REFUSED);
    watch_bench_refusing(false);
    CHECK_EQ_U64(test, outputs(), 1);
    CHECK(test, evtest_output(&bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, watch_bench_tick(LATER_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_opened(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    CHECK(test, watch_raised(watch_bench_raises(), 1));
    CHECK(test, !watch_waiting(watch_bench_raises(), 1));
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_opened(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, watch_bench_opened(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_rejected(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    CHECK(test, unchanged());
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    CHECK(test, overdue_open(1));
    keep_before();
    CHECK_EQ_I64(test, watch_bench_rejected(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, watch_bench_opened(INVOICES_NOTIFY_UNPAID, 2), EVTEST_OK);
    CHECK(test, watch_raised(watch_bench_raises(), 2));
    CHECK(test, raise_seq_at(BENCH_NOW_S) != 0);
    CHECK(test, bench_raised_about(1));
}

static void t_a_reply_it_does_not_know_still_completes_the_conversation(ctest_t *test) {
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, watch_bench_opened(BENCH_OTHER_KIND, 1), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_rejected(BENCH_OTHER_KIND, 1), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, watch_bench_opened(INVOICES_NOTIFY_UNPAID, WATCH_INVOICES_CAP + 1u), EVTEST_OK);
    CHECK_EQ_U64(test, watch_bench_raises()->n_ignored, 1);
    CHECK_EQ_I64(test, watch_bench_opened(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    CHECK(test, watch_raised(watch_bench_raises(), 1));
    CHECK(test, !watch_waiting(watch_bench_raises(), 1));
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    notify_opened opened = {.kind = INVOICES_NOTIFY_UNPAID, .title_bytes = 0, .night = 0, .amount_cents = 1};
    uint32_t invoice = 1;
    memcpy(opened.subject, &invoice, sizeof invoice);
    CHECK(test, overdue_open(1));
    CHECK_EQ_I64(test, watch_bench_fold(MONEY_FOREIGN_NOTIFY_OPENED, &opened, sizeof opened, true), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, watch_bench_opened(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
}

static void t_a_full_pending_table_raises_nothing_more(ctest_t *test) {
    CHECK(test, overdue_open(1));
    for (uint32_t invoice = 2; invoice <= WATCH_PENDING_CAP + 1u; invoice++) {
        CHECK_EQ_I64(test, watch_bench_fold_raise(INVOICES_NOTIFY_UNPAID, invoice), EVTEST_OK);
    }
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK_EQ_U64(test, outputs(), 0);
    CHECK_EQ_I64(test, watch_bench_fold_raise(INVOICES_NOTIFY_UNPAID, 1), EVTEST_OK);
    CHECK_EQ_U64(test, watch_bench_raises()->n_pending_full, 1);
    CHECK_EQ_I64(test, watch_bench_rejected(INVOICES_NOTIFY_UNPAID, 2), EVTEST_OK);
    CHECK_EQ_I64(test, watch_bench_tick(LATER_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

static void t_raises_of_other_kinds_are_not_this_books(ctest_t *test) {
    CHECK(test, overdue_open(1));
    keep_before();
    CHECK_EQ_I64(test, watch_bench_fold_raise(BENCH_OTHER_KIND, 1), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, watch_bench_tick(BENCH_NOW_S), EVTEST_OK);
    CHECK(test, bench_raised_about(1));
}

CTEST_SUITE("watch_raise",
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
            {"a_full_pending_table_raises_nothing_more", t_a_full_pending_table_raises_nothing_more},
            {"raises_of_other_kinds_are_not_this_books", t_raises_of_other_kinds_are_not_this_books})
