#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

static money_invoices_slice kept;

static money_invoices_record *record_to_change(uint32_t invoice) {
    return &bench_slice_to_change()->records[invoice - 1u];
}

static void t_a_stored_record_count_past_the_array_never_indexes_past_it(ctest_t *test) {
    invoices_file_added file = bench_file(MONEY_INVOICES_CAP + 1u, 1);
    bench_tail tail = bench_tail_of(bench_path, bench_drive_id, NULL, NULL);
    money_invoices_space space;
    CHECK(test, money_invoices_bench_open());
    bench_slice_to_change()->n_records = UINT32_MAX;
    CHECK(test, money_invoices_exists(bench_slice(), MONEY_INVOICES_CAP));
    CHECK(test, !money_invoices_exists(bench_slice(), MONEY_INVOICES_CAP + 1u));
    CHECK_EQ_U64(test, money_invoices_count(bench_slice()), MONEY_INVOICES_CAP);
    CHECK(test, bench_only_counted(INVOICES_FILE_ADDED, &file, sizeof file, &tail));
    CHECK(test, money_invoices_space_of(bench_slice(), &space));
    CHECK_EQ_U64(test, space.records_free, 0);
    CHECK_EQ_U64(test, money_invoices_by_checksum(bench_slice(), file.checksum), 0);
    CHECK_EQ_U64(test, bench_slice()->n_records, UINT32_MAX);
}

static void t_a_stored_iban_count_past_the_table_never_indexes_past_it(ctest_t *test) {
    money_invoices_space space;
    invoices_corrected correction = bench_correction(1, bench_bit(INVOICES_FIELD_IBAN));
    bench_words given = {NULL, NULL, NULL, NULL, NULL, NULL, bench_iban_other};
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    bench_slice_to_change()->n_ibans = UINT32_MAX;
    CHECK(test, money_invoices_space_of(bench_slice(), &space));
    CHECK_EQ_U64(test, space.ibans_free, 0);
    CHECK_EQ_I64(test, bench_correct(&correction, &given), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->iban, 0);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 1);
    record_to_change(1)->iban = UINT16_MAX;
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_IBAN).len, 0);
    CHECK_EQ_U64(test, money_invoices_iban_of(bench_slice(), 1).len, 0);
}

static void t_a_stored_iban_entry_with_a_length_past_its_array_is_cut(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    bench_slice_to_change()->ibans[0].length = UINT8_MAX;
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_IBAN).len, INVOICES_IBAN_MAX);
}

static void t_a_stored_pool_use_past_the_pool_leaves_no_room(ctest_t *test) {
    money_invoices_space space;
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    bench_slice_to_change()->text_used = UINT32_MAX;
    CHECK(test, money_invoices_space_of(bench_slice(), &space));
    CHECK_EQ_U64(test, space.text_free, 0);
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_READER_NOTE, "note"), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_READER_NOTE).len, 0);
    CHECK_EQ_U64(test, bench_slice()->n_refused, 1);
    CHECK_EQ_U64(test, bench_slice()->text_used, UINT32_MAX);
}

static void t_a_stored_text_reference_past_the_pool_is_never_read_or_written(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    record_to_change(1)->text[MONEY_INVOICES_SLOT_PATH] =
        (money_invoices_text){.offset = MONEY_INVOICES_POOL_BYTES - 2u, .length = 200, .capacity = 255};
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PATH).len, 0);
    CHECK_EQ_U64(test, money_invoices_text_capacity(bench_slice(), 1, INVOICES_FIELD_PATH), 0);
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_PATH, "new path"), EVTEST_OK);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PATH), "new path"));
    CHECK(test, money_invoices_record_of(bench_slice(), 1)->text[MONEY_INVOICES_SLOT_PATH].offset < MONEY_INVOICES_POOL_BYTES - 200u);
    record_to_change(1)->text[MONEY_INVOICES_SLOT_PATH].offset = UINT32_MAX;
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PATH).len, 0);
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_PATH, "again"), EVTEST_OK);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_PATH), "again"));
}

static void t_a_due_day_past_the_range_is_cut_not_wrapped(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, INT32_MAX, 0), 1);
    CHECK_EQ_I64(test, money_invoices_due_day(bench_slice(), 1), INT32_MAX);
    record_to_change(1)->issued_day = INT32_MAX - 5;
    CHECK_EQ_I64(test, money_invoices_due_day(bench_slice(), 1), INT32_MAX);
    record_to_change(1)->issued_day = INT32_MIN;
    CHECK_EQ_I64(test, money_invoices_due_day(bench_slice(), 1), (int64_t)INT32_MIN + 14);
}

static void t_a_notification_window_past_the_range_does_not_wrap(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), INT32_MAX - 10), 1);
    record_to_change(1)->seen_utc = INT64_MAX;
    CHECK(test, money_invoices_should_notify(bench_slice(), 1, INT32_MAX, NULL));
    record_to_change(1)->seen_utc = 0;
    CHECK(test, money_invoices_should_notify(bench_slice(), 1, INT32_MAX - 9, NULL));
    CHECK(test, !money_invoices_should_notify(bench_slice(), 1, INT32_MAX - 10, NULL));
    record_to_change(1)->due_day = INT32_MIN;
    CHECK(test, !money_invoices_should_notify(bench_slice(), 1, INT32_MIN, NULL));
}

static void t_totals_and_gross_of_extreme_amounts_do_not_overflow(ctest_t *test) {
    invoices_reading_set reading = bench_reading(0, bench_today(), 0);
    bench_words words = bench_words_all();
    CHECK(test, money_invoices_bench_open());
    reading.net_cents = INT32_MAX;
    reading.vat_cents = INT32_MAX;
    reading.gross_cents = INT32_MIN;
    CHECK_EQ_U64(test, bench_invoice_worded(1, &reading, &words), 1);
    CHECK(test, (money_invoices_problems(bench_slice(), 1) & MONEY_INVOICES_PROBLEM_TOTALS) != 0);
    record_to_change(1)->currency = MONEY_INVOICES_CURRENCY_BGN;
    CHECK(test, money_invoices_gross_cents(bench_slice(), 1) < 0);
    record_to_change(1)->kind = INVOICES_KIND_CREDIT_NOTE;
    record_to_change(1)->gross_cents = INT32_MAX;
    CHECK(test, money_invoices_gross_cents(bench_slice(), 1) < 0);
    record_to_change(1)->currency = 0;
    CHECK_EQ_I64(test, money_invoices_gross_cents(bench_slice(), 1), 0);
}

static void t_a_found_time_past_the_clock_range_gives_a_clamped_day(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    record_to_change(1)->seen_utc = INT64_MAX;
    CHECK(test, money_invoices_found_day(bench_slice(), 1) > 0);
    record_to_change(1)->seen_utc = INT64_MIN;
    CHECK_EQ_I64(test, money_invoices_found_day(bench_slice(), 1), 0);
    record_to_change(1)->seen_utc = -1;
    CHECK_EQ_I64(test, money_invoices_date(bench_slice(), 1), 0);
}

static void t_a_step_of_unknown_time_stamps_nothing(ctest_t *test) {
    invoices_marked marked = bench_marked(1, NULL);
    bench_tail none = bench_tail_of(NULL, NULL, NULL, NULL);
    CHECK(test, money_invoices_bench_open());
    bench_time_unknown();
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_record_of(bench_slice(), 1)->seen_utc, 0);
    CHECK_EQ_I64(test, bench_fold_tail(INVOICES_MARKED, &marked, sizeof marked, &none), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_record_of(bench_slice(), 1)->decided_utc, 0);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 1), INVOICES_NOT_INVOICE);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    money_invoices_bench_time(BENCH_NOW_S);
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    money_invoices_bench_time(BENCH_NOW_S - BENCH_DAY_S);
    CHECK_EQ_I64(test, bench_add_file(2, 2), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_record_of(bench_slice(), 1)->seen_utc, BENCH_NOW_S);
    CHECK_EQ_I64(test, money_invoices_record_of(bench_slice(), 2)->seen_utc, BENCH_NOW_S - BENCH_DAY_S);
}

static void t_counters_at_their_limits_saturate(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    bench_slice_to_change()->n_refused = UINT32_MAX;
    bench_slice_to_change()->text_used = MONEY_INVOICES_POOL_BYTES;
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_READER_NOTE, "note"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_refused, UINT32_MAX);
    bench_slice_to_change()->n_rejected = UINT32_MAX;
    CHECK_EQ_I64(test, bench_reject(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_slice()->n_rejected, UINT32_MAX);
}

static void t_a_stored_record_with_odd_values_is_read_without_harm(ctest_t *test) {
    money_invoices_link live = {.request_status = UINT8_MAX, .entry_live = UINT8_MAX};
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    memset(record_to_change(1)->eik, 'x', sizeof record_to_change(1)->eik);
    record_to_change(1)->paid_by = UINT8_MAX;
    record_to_change(1)->kind = UINT8_MAX;
    record_to_change(1)->reader_state = UINT8_MAX;
    record_to_change(1)->verdict = UINT8_MAX;
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_EIK).len, INVOICES_EIK_MAX);
    CHECK(test, !money_invoices_link_live(bench_slice(), 1, &live));
    CHECK_EQ_U64(test, money_invoices_state_of(bench_slice(), 1), UINT8_MAX);
    CHECK_EQ_U64(test, money_invoices_pay_state(bench_slice(), 1, &live), INVOICES_PAY_NOT_PAYABLE);
    CHECK_EQ_U64(test, money_invoices_problems(bench_slice(), 1), 0);
    memcpy(&kept, bench_slice(), sizeof kept);
    CHECK_EQ_MEM(test, bench_slice(), sizeof kept, &kept, sizeof kept);
}

CTEST_SUITE("money_invoices_stored",
    {"a_stored_record_count_past_the_array_never_indexes_past_it",
     t_a_stored_record_count_past_the_array_never_indexes_past_it},
    {"a_stored_iban_count_past_the_table_never_indexes_past_it",
     t_a_stored_iban_count_past_the_table_never_indexes_past_it},
    {"a_stored_iban_entry_with_a_length_past_its_array_is_cut",
     t_a_stored_iban_entry_with_a_length_past_its_array_is_cut},
    {"a_stored_pool_use_past_the_pool_leaves_no_room", t_a_stored_pool_use_past_the_pool_leaves_no_room},
    {"a_stored_text_reference_past_the_pool_is_never_read_or_written",
     t_a_stored_text_reference_past_the_pool_is_never_read_or_written},
    {"a_due_day_past_the_range_is_cut_not_wrapped", t_a_due_day_past_the_range_is_cut_not_wrapped},
    {"a_notification_window_past_the_range_does_not_wrap", t_a_notification_window_past_the_range_does_not_wrap},
    {"totals_and_gross_of_extreme_amounts_do_not_overflow", t_totals_and_gross_of_extreme_amounts_do_not_overflow},
    {"a_found_time_past_the_clock_range_gives_a_clamped_day", t_a_found_time_past_the_clock_range_gives_a_clamped_day},
    {"a_step_of_unknown_time_stamps_nothing", t_a_step_of_unknown_time_stamps_nothing},
    {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
    {"counters_at_their_limits_saturate", t_counters_at_their_limits_saturate},
    {"a_stored_record_with_odd_values_is_read_without_harm", t_a_stored_record_with_odd_values_is_read_without_harm})
