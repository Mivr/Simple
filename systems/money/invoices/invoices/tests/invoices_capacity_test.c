#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices/tests/invoices_bench.h"
#include "systems/money/invoices/invoices/tests/invoices_direct.h"

enum { SUPPLIER = 1u << (INVOICES_FIELD_SUPPLIER - 1), IBAN = 1u << (INVOICES_FIELD_IBAN - 1), FILE_TEXT = 46 };

static bench_record found;

static void t_the_last_record_is_accepted_and_one_more_is_full(ctest_t *test) {
    CHECK(test, invoices_bench_open());
    bench_invoices_image()->n_records = INVOICES_ID_MAX - 1u;
    CHECK(test, bench_push_invoices());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), INVOICES_ID_MAX);
    CHECK_EQ_U64(test, invoices_bench_add_file(2), 0);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_FULL);
    CHECK_EQ_U64(test, bench_files_answer().refusal, INVOICES_REJECT_FULL);
    CHECK_EQ_U64(test, money_invoices_count(bench_invoices()), INVOICES_ID_MAX);
}

static void t_the_last_pool_bytes_take_a_file_and_one_less_does_not(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, strlen(file.path) + strlen(file.drive_id), FILE_TEXT);
    bench_invoices_image()->text_used = MONEY_INVOICES_POOL_BYTES - FILE_TEXT + 1u;
    CHECK(test, bench_push_invoices());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 0);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_TEXTS_FULL);
    bench_invoices_image()->text_used = MONEY_INVOICES_POOL_BYTES - FILE_TEXT;
    CHECK(test, bench_push_invoices());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    CHECK_EQ_U64(test, bench_invoices()->text_used, MONEY_INVOICES_POOL_BYTES);
    CHECK_EQ_U64(test, bench_invoices()->n_refused, 0);
}

static void t_every_text_declaring_command_needs_its_pool_bytes(ctest_t *test) {
    bench_reading reading = bench_read_of(2);
    bench_reading other = bench_other_of(2, INVOICES_UNREADABLE, "torn");
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_ELSEWHERE, 0, 4);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_U64(test, invoices_bench_add_file(2), 2);
    direct_invoices()->text_used = MONEY_INVOICES_POOL_BYTES;
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, bench_send_reading(&other), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, bench_send_mark(2, "a quote"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, bench_send_link(&link, "cash"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_TEXTS_FULL);
    reading.supplier = "";
    reading.number = "";
    reading.vat_no = "";
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_READING_SET), 1);
}

static void t_a_text_that_fits_its_slot_needs_no_new_bytes(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, SUPPLIER);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    direct_invoices()->text_used = MONEY_INVOICES_POOL_BYTES;
    correction.supplier = "Velvet Supplies Ltd.";
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_TEXTS_FULL);
    correction.supplier = "Velvet Supplies Co.";
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_CORRECTED), 1);
    correction.supplier = "Velvet Supplies";
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_CORRECTED), 1);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_SUPPLIER), "Velvet Supplies"));
    CHECK_EQ_U64(test, bench_invoices()->n_refused, 0);
}

static void read_with_iban(uint32_t invoice, const char *iban) {
    static bench_reading reading;
    reading = bench_read_of(invoice);
    reading.reading.iban_len = (uint8_t)strlen(iban);
    memset(reading.reading.iban, 0, sizeof reading.reading.iban);
    memcpy(reading.reading.iban, iban, reading.reading.iban_len);
    (void)bench_send_reading(&reading);
}

static uint8_t answer_flags(void) {
    return bench_files_answer().flags;
}

static uint8_t answer_result(void) {
    return bench_files_answer().result;
}

static void t_the_last_iban_entry_is_taken_and_one_more_is_dropped(ctest_t *test) {
    static invoices_reading_set made;
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    CHECK_EQ_U64(test, invoices_bench_add_file(2), 2);
    CHECK_EQ_U64(test, invoices_bench_add_file(3), 3);
    direct_invoices()->n_ibans = MONEY_INVOICES_IBANS_CAP - 1u;
    read_with_iban(1, "BG00TSTB00000000000001");
    CHECK_EQ_U64(test, answer_flags(), 0);
    CHECK_EQ_U64(test, bench_invoices()->n_ibans, MONEY_INVOICES_IBANS_CAP);
    read_with_iban(2, "BG00TSTB00000000000002");
    CHECK(test, invoices_bench_find(INVOICES_READING_SET, 0, &found));
    memcpy(&made, found.bytes, sizeof made);
    CHECK_EQ_U64(test, made.iban_len, 0);
    CHECK_EQ_U64(test, made.text_missing, INVOICES_MISSING_IBAN);
    CHECK_EQ_U64(test, answer_flags(), INVOICES_FILES_IBANS_FULL);
    CHECK_EQ_U64(test, answer_result(), INVOICES_RESULT_DONE);
    CHECK(test, (money_invoices_record_of(bench_invoices(), 2)->text_missing & MONEY_INVOICES_MISSING_IBAN) != 0);
    CHECK_EQ_U64(test, bench_invoices()->n_rejected, 0);
    read_with_iban(2, "BG00TSTB00000000000002");
    CHECK_EQ_U64(test, answer_result(), INVOICES_RESULT_UNCHANGED);
    CHECK_EQ_U64(test, answer_flags(), INVOICES_FILES_IBANS_FULL);
    read_with_iban(3, "BG00TSTB00000000000001");
    CHECK_EQ_U64(test, answer_flags(), 0);
    CHECK(test, bench_text_is(money_invoices_code(bench_invoices(), 3, INVOICES_FIELD_IBAN), "BG00TSTB00000000000001"));
}

static void t_a_correction_with_a_new_iban_while_full_says_so(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, IBAN);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    direct_invoices()->n_ibans = MONEY_INVOICES_IBANS_CAP;
    correction.correct.iban_len = 22;
    memcpy(correction.correct.iban, "BG00TSTB00000000000009", 22);
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_CORRECTED), 1);
    CHECK_EQ_U64(test, bench_list_answer().flags, INVOICES_LIST_IBANS_FULL);
    CHECK_EQ_U64(test, money_invoices_code(bench_invoices(), 1, INVOICES_FIELD_IBAN).len, 0);
    CHECK(test, (money_invoices_record_of(bench_invoices(), 1)->text_missing & MONEY_INVOICES_MISSING_IBAN) != 0);
}

CTEST_SUITE("invoices_capacity",
    {"the_last_record_is_accepted_and_one_more_is_full", t_the_last_record_is_accepted_and_one_more_is_full},
    {"the_last_pool_bytes_take_a_file_and_one_less_does_not", t_the_last_pool_bytes_take_a_file_and_one_less_does_not},
    {"every_text_declaring_command_needs_its_pool_bytes", t_every_text_declaring_command_needs_its_pool_bytes},
    {"a_text_that_fits_its_slot_needs_no_new_bytes", t_a_text_that_fits_its_slot_needs_no_new_bytes},
    {"the_last_iban_entry_is_taken_and_one_more_is_dropped", t_the_last_iban_entry_is_taken_and_one_more_is_dropped},
    {"a_correction_with_a_new_iban_while_full_says_so", t_a_correction_with_a_new_iban_while_full_says_so})
