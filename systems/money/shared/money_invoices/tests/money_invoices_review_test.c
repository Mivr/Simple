#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

static uint32_t read_with(uint32_t seed, const bench_words *words, const invoices_reading_set *values) {
    return bench_invoice_worded(seed, values, words);
}

static uint32_t problems(uint32_t invoice) {
    return money_invoices_problems(bench_slice(), invoice);
}

static uint16_t check_fields(uint32_t invoice) {
    return money_invoices_check_fields(bench_slice(), invoice);
}

static void t_the_lowest_other_twin_is_found(ctest_t *test) {
    bench_words words = bench_words_all();
    bench_words other = bench_words_all();
    invoices_reading_set values = bench_reading(0, bench_today(), 0);
    CHECK(test, money_invoices_bench_open());
    other.eik = bench_eik_other;
    CHECK_EQ_U64(test, read_with(1, &other, &values), 1);
    CHECK_EQ_U64(test, read_with(2, &words, &values), 2);
    CHECK_EQ_U64(test, read_with(3, &words, &values), 3);
    CHECK_EQ_U64(test, read_with(4, &words, &values), 4);
    CHECK_EQ_U64(test, money_invoices_twin(bench_slice(), 1), 0);
    CHECK_EQ_U64(test, money_invoices_twin(bench_slice(), 2), 3);
    CHECK_EQ_U64(test, money_invoices_twin(bench_slice(), 3), 2);
    CHECK_EQ_U64(test, money_invoices_twin(bench_slice(), 4), 2);
    CHECK_EQ_U64(test, problems(4) & MONEY_INVOICES_PROBLEM_TWIN, MONEY_INVOICES_PROBLEM_TWIN);
    CHECK_EQ_U64(test, problems(1) & MONEY_INVOICES_PROBLEM_TWIN, 0);
}

static void t_a_twin_needs_a_read_record_with_the_same_number(ctest_t *test) {
    bench_words words = bench_words_all();
    bench_words renumbered = bench_words_all();
    bench_words unnumbered = bench_words_all();
    invoices_reading_set values = bench_reading(0, bench_today(), 0);
    CHECK(test, money_invoices_bench_open());
    renumbered.number = "0000004712";
    unnumbered.number = NULL;
    CHECK_EQ_U64(test, read_with(1, &words, &values), 1);
    CHECK_EQ_U64(test, read_with(2, &words, &values), 2);
    CHECK_EQ_U64(test, read_with(3, &renumbered, &values), 3);
    CHECK_EQ_U64(test, read_with(4, &unnumbered, &values), 4);
    CHECK_EQ_U64(test, money_invoices_twin(bench_slice(), 1), 2);
    CHECK_EQ_I64(test, money_invoices_bench_mark(2, "three"), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_twin(bench_slice(), 1), 0);
    CHECK_EQ_U64(test, money_invoices_twin(bench_slice(), 2), 0);
    CHECK_EQ_U64(test, money_invoices_twin(bench_slice(), 3), 0);
    CHECK_EQ_U64(test, money_invoices_twin(bench_slice(), 4), 0);
    CHECK_EQ_U64(test, money_invoices_twin(NULL, 1), 0);
}

static void t_check_fields_are_the_review_and_the_missing_key_fields(ctest_t *test) {
    bench_words words = bench_words_all();
    bench_words bare = bench_words_none();
    invoices_reading_set values = bench_reading(0, bench_today(), 0);
    invoices_reading_set empty = bench_reading(0, 0, 0);
    CHECK(test, money_invoices_bench_open());
    values.review = bench_bit(MONEY_INVOICES_FIELD_VAT);
    empty.gross_cents = 0;
    empty.currency = 0;
    CHECK_EQ_U64(test, read_with(1, &words, &values), 1);
    CHECK_EQ_U64(test, check_fields(1), bench_bit(MONEY_INVOICES_FIELD_VAT));
    CHECK_EQ_U64(test, read_with(2, &bare, &empty), 2);
    CHECK_EQ_U64(test, check_fields(2), MONEY_INVOICES_MASK_KEY | bench_bit(INVOICES_FIELD_IBAN));
    empty.method = INVOICES_METHOD_CASH;
    CHECK_EQ_U64(test, read_with(3, &bare, &empty), 3);
    CHECK_EQ_U64(test, check_fields(3), MONEY_INVOICES_MASK_KEY);
    CHECK_EQ_I64(test, bench_add_file(4, 4), EVTEST_OK);
    CHECK_EQ_U64(test, check_fields(4), 0);
    CHECK_EQ_U64(test, money_invoices_check_fields(NULL, 1), 0);
}

static void t_failing_codes_are_problems(ctest_t *test) {
    bench_words words = bench_words_all();
    bench_words wrong = bench_words_all();
    invoices_reading_set values = bench_reading(0, bench_today(), 0);
    CHECK(test, money_invoices_bench_open());
    wrong.eik = "204123455";
    wrong.iban = "BG31XMPL96611012345679";
    wrong.number = "0000000001";
    CHECK_EQ_U64(test, read_with(1, &words, &values), 1);
    CHECK_EQ_U64(test, problems(1), 0);
    CHECK_EQ_U64(test, read_with(2, &wrong, &values), 2);
    CHECK_EQ_U64(test, problems(2), MONEY_INVOICES_PROBLEM_EIK_CHECK | MONEY_INVOICES_PROBLEM_IBAN_CHECK);
}

static void t_totals_review_and_missing_fields_are_problems(ctest_t *test) {
    bench_words words = bench_words_all();
    bench_words bare = bench_words_none();
    invoices_reading_set values = bench_reading(0, bench_today(), 0);
    CHECK(test, money_invoices_bench_open());
    values.gross_cents = BENCH_GROSS + 3;
    words.number = "0000000002";
    CHECK_EQ_U64(test, read_with(1, &words, &values), 1);
    CHECK_EQ_U64(test, problems(1), MONEY_INVOICES_PROBLEM_TOTALS);
    values.gross_cents = BENCH_GROSS - 2;
    words.number = "0000000003";
    CHECK_EQ_U64(test, read_with(2, &words, &values), 2);
    CHECK_EQ_U64(test, problems(2), 0);
    values.gross_cents = BENCH_GROSS;
    values.review = bench_bit(MONEY_INVOICES_FIELD_NET);
    words.number = "0000000004";
    CHECK_EQ_U64(test, read_with(3, &words, &values), 3);
    CHECK_EQ_U64(test, problems(3), MONEY_INVOICES_PROBLEM_REVIEW);
    values = bench_reading(0, 0, 0);
    values.method = INVOICES_METHOD_CASH;
    CHECK_EQ_U64(test, read_with(4, &bare, &values), 4);
    CHECK_EQ_U64(test, problems(4), MONEY_INVOICES_PROBLEM_MISSING);
}

static void t_incomplete_texts_unreadable_and_other_states(ctest_t *test) {
    invoices_reading_set values = bench_reading(1, bench_today(), 0);
    bench_words words = bench_words_all();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    values.text_missing = INVOICES_MISSING_SUPPLIER;
    words.supplier = NULL;
    CHECK_EQ_I64(test, bench_read(&values, &words), EVTEST_OK);
    CHECK_EQ_U64(test, problems(1) & MONEY_INVOICES_PROBLEM_INCOMPLETE, MONEY_INVOICES_PROBLEM_INCOMPLETE);
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_SUPPLIER, bench_supplier), EVTEST_OK);
    CHECK_EQ_U64(test, problems(1), 0);
    CHECK_EQ_I64(test, bench_add_file(2, 2), EVTEST_OK);
    CHECK_EQ_U64(test, problems(2), 0);
    CHECK_EQ_I64(test, money_invoices_bench_outcome(2, INVOICES_UNREADABLE, "no"), EVTEST_OK);
    CHECK_EQ_U64(test, problems(2), MONEY_INVOICES_PROBLEM_UNREADABLE);
    CHECK_EQ_U64(test, problems(3), 0);
    CHECK_EQ_U64(test, money_invoices_problems(NULL, 1), 0);
}

static void t_a_text_that_did_not_fit_is_incomplete(ctest_t *test) {
    invoices_reading_set values = bench_reading(0, bench_today(), 0);
    bench_words words = bench_words_all();
    CHECK(test, money_invoices_bench_open());
    bench_slice_to_change()->text_used = MONEY_INVOICES_POOL_BYTES - 10;
    CHECK_EQ_U64(test, read_with(1, &words, &values), 1);
    CHECK(test, (problems(1) & MONEY_INVOICES_PROBLEM_INCOMPLETE) != 0);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing & MONEY_INVOICES_MISSING_SUPPLIER,
                 MONEY_INVOICES_MISSING_SUPPLIER);
    CHECK(test, bench_slice()->n_refused > 0);
}

CTEST_SUITE("money_invoices_review",
    {"the_lowest_other_twin_is_found", t_the_lowest_other_twin_is_found},
    {"a_twin_needs_a_read_record_with_the_same_number", t_a_twin_needs_a_read_record_with_the_same_number},
    {"check_fields_are_the_review_and_the_missing_key_fields",
     t_check_fields_are_the_review_and_the_missing_key_fields},
    {"failing_codes_are_problems", t_failing_codes_are_problems},
    {"totals_review_and_missing_fields_are_problems", t_totals_review_and_missing_fields_are_problems},
    {"incomplete_texts_unreadable_and_other_states", t_incomplete_texts_unreadable_and_other_states},
    {"a_text_that_did_not_fit_is_incomplete", t_a_text_that_did_not_fit_is_incomplete})
