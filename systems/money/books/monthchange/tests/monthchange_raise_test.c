#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthchange/tests/monthchange_world.h"

static uint8_t october[BOOKS_SUBJECT_BYTES];

static bool raised_october(uint8_t closes) {
    notify_raise raise;
    char title[NOTIFY_TITLE_MAX + 1];
    monthchange_bench_subject(october, "2026-10-01", closes);
    if (!monthchange_bench_raised(&raise, title)) return false;
    return raise.kind == BOOKS_NOTIFY_CLOSED_CHANGED && memcmp(raise.subject, october, BOOKS_SUBJECT_BYTES) == 0 &&
           strcmp(title, "Closed month 2026-10 changed") == 0 && raise.night == 0 && raise.amount_cents == 0;
}

static uint64_t raise_seq(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    return monthchange_bench_output(MONEY_FOREIGN_NOTIFY_RAISE, 0, &head, &payload) ? head.seq : 0u;
}

static void t_a_changed_closed_month_is_raised_once(ctest_t *test) {
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01")), EVTEST_OK);
    CHECK(test, raised_october(1));
    CHECK(test, monthchange_waiting(monthchange_bench_raises(), world_day("2026-10-01"), 1));
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01") + 60), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_outputs(), 0);
    CHECK_EQ_I64(test, monthchange_bench_opened(october), EVTEST_OK);
    CHECK(test, monthchange_raised(monthchange_bench_raises(), world_day("2026-10-01"), 1));
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-20")), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_outputs(), 0);
}

static void t_nothing_is_raised_for_a_clean_closed_month(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, world_close("2026-11-01", world_utc("2026-12-09", WORLD_NOON)));
    CHECK(test, monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-11")), EVTEST_OK);
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2027-01-02")), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_outputs(), 0);
}

static void t_a_month_closed_again_is_a_new_subject(ctest_t *test) {
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01")), EVTEST_OK);
    CHECK(test, raised_october(1));
    CHECK_EQ_I64(test, monthchange_bench_opened(october), EVTEST_OK);
    CHECK(test, world_reopen("2026-10-01", world_utc("2026-12-01", WORLD_NOON + 60)));
    CHECK(test, world_close("2026-10-01", world_utc("2026-12-01", WORLD_NOON + 180)));
    CHECK_EQ_I64(test, monthchange_bench_preset_world(), EVTEST_OK);
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01") + 240), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_outputs(), 0);
    CHECK(test, monthcheck_world_cash("2026-10-21", LEDGER_SHARED_IN, 300) != 0);
    CHECK_EQ_I64(test, monthchange_bench_preset_world(), EVTEST_OK);
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01") + 300), EVTEST_OK);
    CHECK(test, raised_october(2));
}

static void t_only_the_three_months_before_are_watched(ctest_t *test) {
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2027-02-10")), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_outputs(), 0);
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2027-01-10")), EVTEST_OK);
    CHECK(test, raised_october(1));
}

static void t_a_refused_raise_is_answered_and_raised_again(ctest_t *test) {
    uint64_t seq;
    books_raise_refused refused;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01")), EVTEST_OK);
    CHECK(test, raised_october(1));
    seq = raise_seq();
    CHECK_EQ_I64(test, monthchange_bench_refusal(BENCH_NEVER_SEQ, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_count(BOOKS_RAISE_REFUSED), 0);
    CHECK_EQ_I64(test, monthchange_bench_refusal(seq, BENCH_OTHER_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_count(BOOKS_RAISE_REFUSED), 0);
    CHECK_EQ_I64(test, monthchange_bench_refusal(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, monthchange_bench_output(BOOKS_RAISE_REFUSED, 0, &head, &payload));
    memcpy(&refused, payload, sizeof refused);
    CHECK_EQ_U64(test, refused.kind, BOOKS_NOTIFY_CLOSED_CHANGED);
    CHECK_EQ_MEM(test, refused.subject, BOOKS_SUBJECT_BYTES, october, BOOKS_SUBJECT_BYTES);
    CHECK(test, !monthchange_waiting(monthchange_bench_raises(), world_day("2026-10-01"), 1));
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-02")), EVTEST_OK);
    CHECK(test, raised_october(1));
}

static void t_a_rejected_raise_is_raised_again(ctest_t *test) {
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01")), EVTEST_OK);
    CHECK(test, raised_october(1));
    CHECK_EQ_I64(test, monthchange_bench_rejected(october), EVTEST_OK);
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-02")), EVTEST_OK);
    CHECK(test, raised_october(1));
}

static void t_other_kinds_and_bad_subjects_are_not_its_own(ctest_t *test) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    CHECK(test, monthchange_bench_open());
    monthchange_bench_subject(subject, "2026-10-01", 1);
    subject[BOOKS_SUBJECT_BYTES - 1] = 1;
    CHECK_EQ_I64(test, monthchange_bench_fold_raise(subject), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_raises()->n_ignored, 1);
    monthchange_bench_subject(subject, "1999-12-01", 0);
    CHECK_EQ_I64(test, monthchange_bench_opened(subject), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_raises()->n_ignored, 2);
    CHECK_EQ_U64(test, monthchange_bench_raises()->pending[0].used, 0);
}

static void t_a_full_pending_table_raises_nothing_more(ctest_t *test) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    for (uint8_t closes = 2; closes < 2 + MONTHCHANGE_PENDING_CAP; closes++) {
        monthchange_bench_subject(subject, "2026-01-01", closes);
        CHECK_EQ_I64(test, monthchange_bench_fold_raise(subject), EVTEST_OK);
    }
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01")), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_outputs(), 0);
    monthchange_bench_subject(subject, "2026-01-01", 2);
    CHECK_EQ_I64(test, monthchange_bench_rejected(subject), EVTEST_OK);
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01") + 60), EVTEST_OK);
    CHECK(test, raised_october(1));
}

CTEST_SUITE("monthchange_raise",
            {"a_changed_closed_month_is_raised_once", t_a_changed_closed_month_is_raised_once},
            {"nothing_is_raised_for_a_clean_closed_month", t_nothing_is_raised_for_a_clean_closed_month},
            {"a_month_closed_again_is_a_new_subject", t_a_month_closed_again_is_a_new_subject},
            {"only_the_three_months_before_are_watched", t_only_the_three_months_before_are_watched},
            {"a_refused_raise_is_answered_and_raised_again", t_a_refused_raise_is_answered_and_raised_again},
            {"a_rejected_raise_is_raised_again", t_a_rejected_raise_is_raised_again},
            {"other_kinds_and_bad_subjects_are_not_its_own", t_other_kinds_and_bad_subjects_are_not_its_own},
            {"a_full_pending_table_raises_nothing_more", t_a_full_pending_table_raises_nothing_more})
