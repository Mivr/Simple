#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

static bool fill_all_but_one(void) {
    return alerts_bench_open() && alerts_bench_fill(NOTIFY_CAP - 1u);
}

static void t_the_last_free_record_opens_as_id_2048(ctest_t *test) {
    bench_raise last = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, BENCH_NIGHT);
    CHECK(test, fill_all_but_one());
    CHECK_EQ_U64(test, alerts_free(alerts_bench_list()), 1);
    CHECK_EQ_I64(test, alerts_bench_raise(&last, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_free(alerts_bench_list()), 0);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), NOTIFY_CAP);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), NOTIFY_CAP)->kind, NOTIFY_KIND_CARD_GAP);
}

static void t_a_raise_on_a_full_list_is_rejected_and_changes_nothing(ctest_t *test) {
    bench_raise last = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, BENCH_NIGHT);
    bench_raise more = alerts_bench_spec(NOTIFY_KIND_PAYMENT_OVERDUE, 1);
    CHECK(test, fill_all_but_one());
    CHECK_EQ_I64(test, alerts_bench_raise(&last, true), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_raise(&more, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_count(), 1);
    CHECK(test, alerts_bench_rejected(0, &more, NOTIFY_REJECT_LIST_FULL));
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), NOTIFY_CAP);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 0);
}

static void t_an_opened_fact_beyond_the_cap_is_ignored(ctest_t *test) {
    bench_raise more = alerts_bench_spec(NOTIFY_KIND_PAYMENT_OVERDUE, 1);
    CHECK(test, alerts_bench_open() && alerts_bench_fill(NOTIFY_CAP));
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&more, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), NOTIFY_CAP);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 1);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), NOTIFY_CAP);
}

static void t_done_records_still_count_against_the_cap(ctest_t *test) {
    bench_mark first = {.notification = 1, .person = BENCH_PERSON};
    bench_mark last = {.notification = NOTIFY_CAP, .person = BENCH_PERSON};
    CHECK(test, fill_all_but_one());
    CHECK_EQ_I64(test, alerts_bench_mark(&first, true), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_CARD_GAP, BENCH_NIGHT), NOTIFY_CAP);
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_CARD_GAP, BENCH_NIGHT + 1u), 0);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), NOTIFY_CAP - 1u);
    CHECK_EQ_I64(test, alerts_bench_mark(&last, false), EVTEST_OK);
    CHECK(test, alerts_bench_done(0, &last));
}

CTEST_SUITE("alerts_capacity",
            {"the_last_free_record_opens_as_id_2048", t_the_last_free_record_opens_as_id_2048},
            {"a_raise_on_a_full_list_is_rejected_and_changes_nothing",
             t_a_raise_on_a_full_list_is_rejected_and_changes_nothing},
            {"an_opened_fact_beyond_the_cap_is_ignored", t_an_opened_fact_beyond_the_cap_is_ignored},
            {"done_records_still_count_against_the_cap", t_done_records_still_count_against_the_cap})
