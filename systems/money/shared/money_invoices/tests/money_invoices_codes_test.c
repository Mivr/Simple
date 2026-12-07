#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

static bool refused_code(const bench_words *words) {
    invoices_reading_set reading = bench_reading(1, bench_today(), 0);
    uint32_t before = bench_slice()->n_rejected;
    return bench_read(&reading, words) == EVTEST_OK && bench_slice()->n_rejected == before + 1u;
}

static void t_each_code_format_is_checked(ctest_t *test) {
    static const char *const bad_eiks[] = {"20412345", "20412345A", "2041234540", "204 123 454"};
    static const char *const bad_ibans[] = {"bg31XMPL96611012345678", "B231XMPL96611012345678", "BGX1XMPL9661101",
                                            "BG31XMPL9661", "BG31XMPL96611012345678-"};
    static const char *const bad_bics[] = {"XMPLBG", "XMPLBGSFX", "XMP1BGSF", "xmplbgsf", "XMPLBGSF00A1"};
    bench_words words = bench_words_none();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    for (size_t position = 0; position < sizeof bad_eiks / sizeof bad_eiks[0]; position++) {
        words.eik = bad_eiks[position];
        CHECK(test, refused_code(&words));
    }
    words.eik = NULL;
    for (size_t position = 0; position < sizeof bad_ibans / sizeof bad_ibans[0]; position++) {
        words.iban = bad_ibans[position];
        CHECK(test, refused_code(&words));
    }
    words.iban = NULL;
    for (size_t position = 0; position < sizeof bad_bics / sizeof bad_bics[0]; position++) {
        words.bic = bad_bics[position];
        CHECK(test, refused_code(&words));
    }
}

static void t_a_code_that_fails_its_format_is_left_out_and_the_rest_stays(ctest_t *test) {
    bench_words words = bench_words_all();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    words.eik = "20412345A";
    words.iban = "bg31XMPL96611012345678";
    CHECK_EQ_I64(test, bench_read(&(invoices_reading_set){.invoice = 1, .outcome = INVOICES_READ}, &words), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_EIK).len, 0);
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_IBAN).len, 0);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->text_missing, MONEY_INVOICES_MISSING_IBAN);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_BIC), bench_bic));
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_SUPPLIER), bench_supplier));
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 2);
}

static void t_codes_that_pass_the_format_are_stored_with_any_check_digits(ctest_t *test) {
    bench_words words = {NULL, NULL, NULL, NULL, "2041234540008", "XMPLBGSF001", "BG31XMPL96611012345679"};
    invoices_reading_set reading = bench_reading(1, bench_today(), 0);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_read(&reading, &words), EVTEST_OK);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_EIK), "2041234540008"));
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_BIC), "XMPLBGSF001"));
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_IBAN), "BG31XMPL96611012345679"));
    CHECK_EQ_U64(test, bench_slice()->n_rejected, 0);
}

static void t_ibans_are_interned_across_records(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK_EQ_U64(test, bench_invoice(2, bench_today(), 0), 2);
    CHECK_EQ_U64(test, bench_slice()->n_ibans, 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->iban, 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 2)->iban, 1);
    CHECK(test, bench_is(money_invoices_iban_of(bench_slice(), 2), money_invoices_bench_iban));
}

static void t_a_code_bit_with_length_zero_clears_the_code(ctest_t *test) {
    invoices_corrected correction = bench_correction(1, bench_bit(INVOICES_FIELD_EIK) | bench_bit(INVOICES_FIELD_BIC));
    bench_words none = bench_words_none();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK_EQ_I64(test, bench_correct(&correction, &none), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_EIK).len, 0);
    CHECK_EQ_U64(test, money_invoices_code(bench_slice(), 1, INVOICES_FIELD_BIC).len, 0);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_IBAN), money_invoices_bench_iban));
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->eik[0], 0);
}

static void t_a_code_without_its_bit_is_left_alone(ctest_t *test) {
    invoices_corrected correction = bench_correction(1, bench_bit(MONEY_INVOICES_FIELD_NET));
    bench_words other = bench_words_all();
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    other.eik = bench_eik_other;
    other.supplier = "Another Supplier";
    CHECK_EQ_I64(test, bench_correct(&correction, &other), EVTEST_OK);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_EIK), bench_eik));
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_SUPPLIER), bench_supplier));
}

static void t_a_shorter_code_is_padded_with_zero_bytes(ctest_t *test) {
    bench_words wide = {NULL, NULL, NULL, NULL, "2041234540008", NULL, NULL};
    bench_words narrow = {NULL, NULL, NULL, NULL, bench_eik, NULL, NULL};
    invoices_reading_set reading = bench_reading(1, bench_today(), 0);
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_read(&reading, &wide), EVTEST_OK);
    CHECK_EQ_I64(test, bench_read(&reading, &narrow), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->eik[9], 0);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_slice(), 1)->eik[12], 0);
    CHECK(test, bench_is(money_invoices_code(bench_slice(), 1, INVOICES_FIELD_EIK), bench_eik));
}

CTEST_SUITE("money_invoices_codes",
    {"each_code_format_is_checked", t_each_code_format_is_checked},
    {"a_code_that_fails_its_format_is_left_out_and_the_rest_stays",
     t_a_code_that_fails_its_format_is_left_out_and_the_rest_stays},
    {"codes_that_pass_the_format_are_stored_with_any_check_digits",
     t_codes_that_pass_the_format_are_stored_with_any_check_digits},
    {"ibans_are_interned_across_records", t_ibans_are_interned_across_records},
    {"a_code_bit_with_length_zero_clears_the_code", t_a_code_bit_with_length_zero_clears_the_code},
    {"a_code_without_its_bit_is_left_alone", t_a_code_without_its_bit_is_left_alone},
    {"a_shorter_code_is_padded_with_zero_bytes", t_a_shorter_code_is_padded_with_zero_bytes})
