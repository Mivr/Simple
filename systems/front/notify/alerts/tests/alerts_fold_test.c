#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

static alerts_list before;
static alerts_list expected;

static bool only_counters_changed(uint32_t ignored, uint32_t rejected, uint32_t refused) {
    expected = before;
    expected.n_ignored += ignored;
    expected.n_rejected += rejected;
    expected.n_refused += refused;
    return memcmp(&expected, alerts_bench_list(), sizeof expected) == 0;
}

static void t_opened_numbers_records_in_log_order(ctest_t *test) {
    bench_raise first = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, 5);
    bench_raise second = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, 6);
    first.amount = 2350;
    first.title = "Card income above receipts";
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&second, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&first, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 2);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 2);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->subject[0], 6);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->subject[0], 5);
    CHECK_EQ_I64(test, alerts_get(alerts_bench_list(), 2)->amount_cents, 2350);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->reserved[0], 0);
    CHECK_EQ_U64(test, alerts_title(alerts_get(alerts_bench_list(), 2)).len, strlen(first.title));
}

static void t_a_duplicated_opened_is_ignored_by_the_index(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, 5);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&spec, alerts_bench_now_us()), EVTEST_OK);
    before = *alerts_bench_list();
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&spec, alerts_bench_now_us()), EVTEST_OK);
    CHECK(test, only_counters_changed(1, 0, 0));
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 1);
}

static void t_an_opened_with_a_bad_field_is_ignored(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, 5);
    CHECK(test, alerts_bench_open());
    before = *alerts_bench_list();
    spec.night = -1;
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&spec, alerts_bench_now_us()), EVTEST_OK);
    spec = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, 0);
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&spec, alerts_bench_now_us()), EVTEST_OK);
    spec = alerts_bench_spec(0x0C03, 5);
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&spec, alerts_bench_now_us()), EVTEST_OK);
    spec = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, 5);
    spec.title = "";
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&spec, alerts_bench_now_us()), EVTEST_OK);
    spec.title = "Bad \xD0 byte";
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&spec, alerts_bench_now_us()), EVTEST_OK);
    CHECK(test, only_counters_changed(5, 0, 0));
}

static void t_done_marks_the_record_and_lowers_the_open_count(ctest_t *test) {
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON};
    const alerts_record *record;
    CHECK(test, alerts_bench_open());
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_CARD_GAP, 5), 1);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&mark, alerts_bench_later_us()), EVTEST_OK);
    record = alerts_get(alerts_bench_list(), 1);
    CHECK_EQ_U64(test, record->state, ALERTS_STATE_DONE);
    CHECK_EQ_U64(test, record->done_by, BENCH_PERSON);
    CHECK_EQ_I64(test, record->done_utc, BENCH_NOW_S + 3600);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 0);
    CHECK_EQ_U64(test, alerts_count(alerts_bench_list()), 1);
    before = *alerts_bench_list();
    CHECK_EQ_I64(test, alerts_bench_fold_done(&mark, alerts_bench_now_us()), EVTEST_OK);
    CHECK(test, only_counters_changed(1, 0, 0));
}

static void t_done_for_no_record_is_ignored(ctest_t *test) {
    bench_mark zero = {.notification = 0, .person = BENCH_PERSON};
    bench_mark above = {.notification = 2, .person = BENCH_PERSON};
    bench_mark huge = {.notification = UINT32_MAX, .person = BENCH_PERSON};
    CHECK(test, alerts_bench_open());
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_CARD_GAP, 5), 1);
    before = *alerts_bench_list();
    CHECK_EQ_I64(test, alerts_bench_fold_done(&zero, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&above, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&huge, alerts_bench_now_us()), EVTEST_OK);
    CHECK(test, only_counters_changed(3, 0, 0));
}

static void t_rejected_and_refused_are_counted_and_nothing_else_changes(ctest_t *test) {
    CHECK(test, alerts_bench_open());
    CHECK_EQ_U64(test, alerts_bench_record(NOTIFY_KIND_CARD_GAP, 5), 1);
    before = *alerts_bench_list();
    CHECK_EQ_I64(test, alerts_bench_fold_rejected(NOTIFY_KIND_CARD_GAP, 9, NOTIFY_REJECT_LIST_FULL), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_rejected(NOTIFY_KIND_CARD_GAP, 9, NOTIFY_REJECT_BAD_FIELD), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_refused(7, NOTIFY_REQUEST_MARK_DONE, NOTIFY_REJECT_UNKNOWN), EVTEST_OK);
    CHECK(test, only_counters_changed(0, 2, 1));
}

static void t_done_with_a_note_reserves_pool_bytes_in_order(ctest_t *test) {
    bench_mark plain = {.notification = 1, .person = BENCH_PERSON};
    bench_mark forty = {.notification = 2, .person = BENCH_PERSON, .note = "0123456789012345678901234567890123456789"};
    bench_mark seven = {.notification = 3, .person = BENCH_PERSON, .note = "sevenby"};
    CHECK(test, alerts_bench_open() && alerts_bench_fill(3));
    CHECK_EQ_I64(test, alerts_bench_fold_done(&plain, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_list()->note_used, 0);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&forty, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&seven, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_bench_list()->note_used, 47);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->note_at, 0);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 2)->note_bytes, 40);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 3)->note_at, 40);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 3).len, 7);
    CHECK_EQ_U64(test, alerts_note_room(alerts_bench_list()), ALERTS_NOTE_POOL - 47);
}

static void t_a_note_that_cannot_be_kept_leaves_the_done_without_it(ctest_t *test) {
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON, .note = "ten bytes!"};
    CHECK(test, alerts_bench_open() && alerts_bench_fill(1));
    alerts_bench_preset_used(ALERTS_NOTE_POOL - 9);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&mark, alerts_bench_now_us()), EVTEST_OK);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->state, ALERTS_STATE_DONE);
    CHECK_EQ_U64(test, alerts_get(alerts_bench_list(), 1)->note_bytes, 0);
    CHECK_EQ_U64(test, alerts_bench_list()->note_used, ALERTS_NOTE_POOL - 9);
    CHECK_EQ_U64(test, alerts_bench_list()->n_ignored, 1);
    CHECK_EQ_U64(test, alerts_note(alerts_bench_list(), 1).len, 0);
}

static void t_a_time_of_unknown_value_is_stored_as_zero_seconds(ctest_t *test) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_CARD_GAP, 5);
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON};
    CHECK(test, alerts_bench_open());
    CHECK_EQ_I64(test, alerts_bench_fold_opened(&spec, INT64_MIN), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_get(alerts_bench_list(), 1)->raised_utc, 0);
    CHECK_EQ_I64(test, alerts_bench_fold_done(&mark, INT64_MAX), EVTEST_OK);
    CHECK_EQ_I64(test, alerts_get(alerts_bench_list(), 1)->done_utc, INT64_MAX / 1000000);
}

CTEST_SUITE("alerts_fold",
            {"opened_numbers_records_in_log_order", t_opened_numbers_records_in_log_order},
            {"a_duplicated_opened_is_ignored_by_the_index", t_a_duplicated_opened_is_ignored_by_the_index},
            {"an_opened_with_a_bad_field_is_ignored", t_an_opened_with_a_bad_field_is_ignored},
            {"done_marks_the_record_and_lowers_the_open_count", t_done_marks_the_record_and_lowers_the_open_count},
            {"done_for_no_record_is_ignored", t_done_for_no_record_is_ignored},
            {"rejected_and_refused_are_counted_and_nothing_else_changes",
             t_rejected_and_refused_are_counted_and_nothing_else_changes},
            {"done_with_a_note_reserves_pool_bytes_in_order", t_done_with_a_note_reserves_pool_bytes_in_order},
            {"a_note_that_cannot_be_kept_leaves_the_done_without_it",
             t_a_note_that_cannot_be_kept_leaves_the_done_without_it},
            {"a_time_of_unknown_value_is_stored_as_zero_seconds", t_a_time_of_unknown_value_is_stored_as_zero_seconds})
