#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_bench.h"

static monthcheck_raises before;
static uint8_t november[BOOKS_SUBJECT_BYTES];
static uint8_t december[BOOKS_SUBJECT_BYTES];

static bool opened_bench(void) {
    bench_month_subject(november, "2026-11-01", 0);
    bench_month_subject(december, "2026-12-01", 0);
    return monthcheck_bench_open();
}

static uint64_t raise_seq_at(const char *day) {
    if (monthcheck_bench_tick(monthcheck_bench_at(day)) != EVTEST_OK) return 0;
    return monthcheck_bench_seq_of(MONEY_FOREIGN_NOTIFY_RAISE);
}

static bool only_refused_about(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    books_raise_refused refused;
    ev_head head;
    const unsigned char *payload = NULL;
    if (monthcheck_bench_outputs() != 1 || !monthcheck_bench_output(BOOKS_RAISE_REFUSED, 0, &head, &payload)) return false;
    memcpy(&refused, payload, sizeof refused);
    return refused.kind == kind && memcmp(refused.subject, subject, BOOKS_SUBJECT_BYTES) == 0;
}

static void keep_before(void) {
    memcpy(&before, monthcheck_bench_raises(), sizeof before);
}

static bool unchanged(void) {
    return memcmp(&before, monthcheck_bench_raises(), sizeof before) == 0;
}

static bool counted_ledger(void) {
    world_reset();
    return world_count("2026-11-30") && monthcheck_bench_preset("money.ledger_shared", &world_now()->ledger.ledger,
                                                     sizeof world_now()->ledger.ledger) == EVTEST_OK;
}

static void t_raises_at_most_one_per_tick(ctest_t *test) {
    CHECK(test, opened_bench());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-11")), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 1);
    CHECK(test, monthcheck_bench_raised_about(BOOKS_NOTIFY_UNMATCHED, november));
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-11") + 60), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    CHECK(test, monthcheck_bench_raised_about(BOOKS_NOTIFY_MONTH_OPEN, november));
}

static void t_pending_raise_is_not_repeated(ctest_t *test) {
    CHECK(test, opened_bench());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")), EVTEST_OK);
    CHECK(test, monthcheck_waiting(monthcheck_bench_raises(), BOOKS_NOTIFY_UNMATCHED, november));
    CHECK(test, !monthcheck_raised(monthcheck_bench_raises(), BOOKS_NOTIFY_UNMATCHED, november));
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09") + 60), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 0);
}

static void t_a_rejected_raise_is_raised_again_later_while_the_finding_holds(ctest_t *test) {
    CHECK(test, opened_bench());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")), EVTEST_OK);
    CHECK_EQ_I64(test, monthcheck_bench_rejected(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    CHECK(test, !monthcheck_waiting(monthcheck_bench_raises(), BOOKS_NOTIFY_UNMATCHED, november));
    CHECK(test, !monthcheck_raised(monthcheck_bench_raises(), BOOKS_NOTIFY_UNMATCHED, november));
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09") + 60), EVTEST_OK);
    CHECK(test, monthcheck_bench_raised_about(BOOKS_NOTIFY_UNMATCHED, november));
    CHECK_EQ_I64(test, monthcheck_bench_rejected(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    CHECK(test, counted_ledger());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09") + 120), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 0);
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    uint64_t seq;
    CHECK(test, opened_bench());
    seq = raise_seq_at("2026-12-09");
    CHECK(test, seq != 0);
    CHECK_EQ_I64(test, monthcheck_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, only_refused_about(BOOKS_NOTIFY_UNMATCHED, november));
    CHECK_EQ_U64(test, monthcheck_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 0);
    CHECK(test, !monthcheck_waiting(monthcheck_bench_raises(), BOOKS_NOTIFY_UNMATCHED, november));
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09") + 60), EVTEST_OK);
    CHECK(test, monthcheck_bench_raised_about(BOOKS_NOTIFY_UNMATCHED, november));
}

static void t_a_refusal_routed_back_forwards_nothing(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, opened_bench());
    CHECK_EQ_I64(test, monthcheck_bench_refusal(raise_seq_at("2026-12-09"), BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 1);
    CHECK(test, evtest_output(&monthcheck_bench_kit()->bench, 0, &head, &payload));
    CHECK(test, head.kind / EV_SCOPE_KINDS == BOOKS_SCOPE);
}

static void t_the_book_remembers_the_seq_of_its_own_notify_raise(ctest_t *test) {
    uint64_t seq;
    const monthcheck_pending *pending = NULL;
    CHECK(test, opened_bench());
    seq = raise_seq_at("2026-12-09");
    CHECK(test, seq != 0);
    for (uint32_t slot = 0; slot < MONTHCHECK_PENDING_CAP; slot++) {
        if (monthcheck_bench_raises()->pending[slot].used != 0) pending = &monthcheck_bench_raises()->pending[slot];
    }
    CHECK(test, pending != NULL);
    if (pending == NULL) return;
    CHECK_EQ_U64(test, pending->seq, seq);
    CHECK_EQ_U64(test, pending->kind, BOOKS_NOTIFY_UNMATCHED);
    CHECK_EQ_MEM(test, pending->subject, BOOKS_SUBJECT_BYTES, november, BOOKS_SUBJECT_BYTES);
}

static void t_a_second_refusal_for_the_same_forward_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, opened_bench());
    seq = raise_seq_at("2026-12-09");
    CHECK_EQ_I64(test, monthcheck_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_I64(test, monthcheck_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 0);
}

static void t_a_refusal_for_a_request_never_forwarded_answers_nothing(ctest_t *test) {
    CHECK(test, opened_bench());
    CHECK(test, raise_seq_at("2026-12-09") != 0);
    keep_before();
    CHECK_EQ_I64(test, monthcheck_bench_refusal(BENCH_NEVER_SEQ, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 0);
    CHECK_EQ_I64(test, monthcheck_bench_refusal(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 0);
    CHECK(test, unchanged());
}

static void t_a_refusal_from_another_system_number_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, opened_bench());
    seq = raise_seq_at("2026-12-09");
    keep_before();
    CHECK_EQ_I64(test, monthcheck_bench_refusal(seq, BENCH_OTHER_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 0);
    CHECK(test, unchanged());
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, opened_bench());
    keep_before();
    monthcheck_bench_refusing(true);
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")), EVTEST_REFUSED);
    monthcheck_bench_refusing(false);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 1);
    CHECK(test, evtest_output(&monthcheck_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09") + 60), EVTEST_OK);
    CHECK(test, monthcheck_bench_raised_about(BOOKS_NOTIFY_UNMATCHED, november));
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    CHECK(test, opened_bench());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")), EVTEST_OK);
    CHECK_EQ_I64(test, monthcheck_bench_opened(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    CHECK(test, monthcheck_raised(monthcheck_bench_raises(), BOOKS_NOTIFY_UNMATCHED, november));
    CHECK(test, !monthcheck_waiting(monthcheck_bench_raises(), BOOKS_NOTIFY_UNMATCHED, november));
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09") + 60), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 0);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    CHECK(test, opened_bench());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")), EVTEST_OK);
    CHECK_EQ_I64(test, monthcheck_bench_opened(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, monthcheck_bench_opened(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    CHECK_EQ_I64(test, monthcheck_bench_rejected(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    CHECK(test, unchanged());
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    CHECK(test, opened_bench());
    keep_before();
    CHECK_EQ_I64(test, monthcheck_bench_rejected(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, monthcheck_bench_opened(BOOKS_NOTIFY_MONTH_OPEN, december), EVTEST_OK);
    CHECK(test, monthcheck_raised(monthcheck_bench_raises(), BOOKS_NOTIFY_MONTH_OPEN, december));
    CHECK(test, raise_seq_at("2026-12-09") != 0);
    CHECK(test, monthcheck_bench_raised_about(BOOKS_NOTIFY_UNMATCHED, november));
}

static void t_a_reply_it_does_not_know_still_completes_the_conversation(ctest_t *test) {
    uint8_t stray[BOOKS_SUBJECT_BYTES];
    CHECK(test, opened_bench());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, monthcheck_bench_opened(0x0D01, november), EVTEST_OK);
    CHECK_EQ_I64(test, monthcheck_bench_rejected(0x0D01, november), EVTEST_OK);
    CHECK(test, unchanged());
    bench_month_subject(stray, "2026-11-01", 0);
    stray[BOOKS_SUBJECT_BYTES - 1u] = 1;
    CHECK_EQ_I64(test, monthcheck_bench_opened(BOOKS_NOTIFY_UNMATCHED, stray), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_raises()->n_ignored, 1);
    CHECK_EQ_I64(test, monthcheck_bench_opened(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    CHECK(test, monthcheck_raised(monthcheck_bench_raises(), BOOKS_NOTIFY_UNMATCHED, november));
    CHECK(test, !monthcheck_waiting(monthcheck_bench_raises(), BOOKS_NOTIFY_UNMATCHED, november));
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    CHECK(test, opened_bench());
    CHECK_EQ_I64(test, monthcheck_bench_opened(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    keep_before();
    CHECK_EQ_I64(test, monthcheck_bench_opened(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 0);
}

static void t_a_full_pending_table_raises_nothing_more(ctest_t *test) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    CHECK(test, opened_bench());
    for (uint8_t number = 1; number <= MONTHCHECK_PENDING_CAP; number++) {
        bench_numbered_subject(subject, number <= 16 ? number : number - 16, number <= 16 ? "2026-01-01" : "2026-02-01");
        CHECK_EQ_I64(test, monthcheck_bench_fold_raise(BOOKS_NOTIFY_STATEMENT_MISSING, subject), EVTEST_OK);
    }
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_outputs(), 0);
    CHECK_EQ_I64(test, monthcheck_bench_fold_raise(BOOKS_NOTIFY_UNMATCHED, november), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_raises()->n_pending_full, 1);
    bench_numbered_subject(subject, 1, "2026-01-01");
    CHECK_EQ_I64(test, monthcheck_bench_rejected(BOOKS_NOTIFY_STATEMENT_MISSING, subject), EVTEST_OK);
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-09") + 60), EVTEST_OK);
    CHECK(test, monthcheck_bench_raised_about(BOOKS_NOTIFY_UNMATCHED, november));
}

CTEST_SUITE("monthcheck_raise",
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
