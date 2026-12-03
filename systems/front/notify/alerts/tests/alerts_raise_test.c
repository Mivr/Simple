#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

enum { SUBJECT = 31 };

static bool one_answer(const bench_raise *spec) {
    return alerts_bench_raise(spec, false) == EVTEST_OK && alerts_bench_count() == 1;
}

static void t_the_first_raise_emits_opened_with_the_raise_fields(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, SUBJECT);
    CHECK(test, alerts_bench_open());
    CHECK(test, one_answer(&spec));
    CHECK(test, alerts_bench_opened(0, &spec));
    CHECK_EQ_U64(test, alerts_bench_list()->n_records, 0);
}

static void t_the_fold_opens_the_first_raise_as_id_one(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, SUBJECT);
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    const alerts_record *record;
    CHECK(test, alerts_bench_open());
    alerts_bench_subject(subject, SUBJECT);
    CHECK_EQ_I64(test, alerts_bench_raise(&spec, true), EVTEST_OK);
    record = alerts_get(alerts_bench_list(), 1);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->state, ALERTS_STATE_OPEN);
    CHECK_EQ_U64(test, record->kind, NOTIFY_KIND_INVOICE_UNPAID);
    CHECK_EQ_I64(test, record->raised_utc, BENCH_NOW_S);
    CHECK_EQ_I64(test, record->done_utc, 0);
    CHECK_EQ_U64(test, record->done_by, 0);
    CHECK_EQ_I64(test, record->amount_cents, BENCH_AMOUNT);
    CHECK_EQ_I64(test, record->night, BENCH_NIGHT);
    CHECK_EQ_U64(test, record->title_bytes, 24);
    CHECK(test, alerts_raised(alerts_bench_list(), NOTIFY_KIND_INVOICE_UNPAID, subject));
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 1);
}

static void t_a_second_raise_of_the_same_pair_answers_opened_again(ctest_t *test) {
    bench_raise first = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, SUBJECT);
    bench_raise again = first;
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON};
    again.title = "A later title";
    again.amount = 5;
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, alerts_bench_raise(&first, true), EVTEST_OK);
    CHECK(test, one_answer(&again));
    CHECK(test, alerts_bench_opened(0, &first));
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, true), EVTEST_OK);
    CHECK(test, one_answer(&again));
    CHECK(test, alerts_bench_opened(0, &first));
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 1);
}

static void t_same_kind_and_subject_opens_once(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, SUBJECT);
    CHECK(test, alerts_bench_open());
    for (uint32_t round = 0; round < 3; round++) CHECK_EQ_I64(test, alerts_bench_raise(&spec, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 1);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 1);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 2);
}

static void t_the_same_subject_with_another_kind_opens_a_new_one(ctest_t *test) {
    CHECK(test, alerts_bench_open());
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_PAYMENT_OVERDUE, SUBJECT), 1);
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_CARD_GAP, SUBJECT), 2);
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_CARD_GAP, SUBJECT + 1), 3);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 3);
}

static void t_a_raise_of_another_kind_is_opened_not_answered_as_existing(ctest_t *test) {
    bench_raise other = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, SUBJECT);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_PAYMENT_OVERDUE, SUBJECT), 1);
    CHECK(test, one_answer(&other));
    CHECK(test, alerts_bench_opened(0, &other));
}

static void t_two_raises_in_two_steps_are_folded_as_ids_one_and_two(ctest_t *test) {
    bench_raise first = alerts_bench_spec(NOTIFY_KIND_PAYMENT_OVERDUE, 4);
    bench_raise second = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, 9);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, alerts_bench_raise(&first, true), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_raise(&second, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 2);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 0);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->kind, NOTIFY_KIND_PAYMENT_OVERDUE);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->kind, NOTIFY_KIND_INVOICE_UNPAID);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->subject[0], 9);
}

static void t_a_negative_or_zero_amount_is_a_valid_raise(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, BENCH_NIGHT);
    CHECK(test, alerts_bench_open());
    spec.amount = -2350;
    CHECK(test, one_answer(&spec));
    CHECK(test, alerts_bench_opened(0, &spec));
    spec.amount = 0;
    spec.night = 0;
    CHECK(test, one_answer(&spec));
    CHECK(test, alerts_bench_opened(0, &spec));
}

CTEST_SUITE("alerts_raise",
            {"the_first_raise_emits_opened_with_the_raise_fields", t_the_first_raise_emits_opened_with_the_raise_fields},
            {"the_fold_opens_the_first_raise_as_id_one", t_the_fold_opens_the_first_raise_as_id_one},
            {"a_second_raise_of_the_same_pair_answers_opened_again",
             t_a_second_raise_of_the_same_pair_answers_opened_again},
            {"same_kind_and_subject_opens_once", t_same_kind_and_subject_opens_once},
            {"the_same_subject_with_another_kind_opens_a_new_one", t_the_same_subject_with_another_kind_opens_a_new_one},
            {"a_raise_of_another_kind_is_opened_not_answered_as_existing",
             t_a_raise_of_another_kind_is_opened_not_answered_as_existing},
            {"two_raises_in_two_steps_are_folded_as_ids_one_and_two",
             t_two_raises_in_two_steps_are_folded_as_ids_one_and_two},
            {"a_negative_or_zero_amount_is_a_valid_raise", t_a_negative_or_zero_amount_is_a_valid_raise})
