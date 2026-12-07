#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices/tests/invoices_bench.h"
#include "systems/money/invoices/invoices/tests/invoices_direct.h"

static bench_record found;
static char path[INVOICES_PATH_MAX + 1];

static void stored_file(uint32_t invoice, uint8_t text_missing, const char *drive_id) {
    bench_file file = bench_file_of(invoice);
    invoices_file_added added = {.invoice = invoice, .size = file.file.size, .modified_utc = file.file.modified_utc,
                                 .drive_id_len = (uint16_t)strlen(drive_id), .mime = INVOICES_MIME_PDF,
                                 .text_missing = text_missing};
    bench_parts parts = {.kind = INVOICES_FILE_ADDED, .fixed = &added, .fixed_bytes = sizeof added, .texts = {drive_id}};
    memcpy(added.checksum, file.file.checksum, sizeof added.checksum);
    invoices_bench_pack(&parts, &found);
    (void)invoices_bench_fold(&found);
}

static void expect_code_refused(ctest_t *test, uint8_t field, const char *code) {
    bench_reading reading = bench_read_of(1);
    uint8_t length = (uint8_t)strlen(code);
    if (field == INVOICES_FIELD_EIK) reading.reading.eik_len = length;
    if (field == INVOICES_FIELD_EIK) memcpy(reading.reading.eik, code, length);
    if (field == INVOICES_FIELD_BIC) reading.reading.bic_len = length;
    if (field == INVOICES_FIELD_BIC) memcpy(reading.reading.bic, code, length);
    if (field == INVOICES_FIELD_IBAN) reading.reading.iban_len = length;
    if (field == INVOICES_FIELD_IBAN) memcpy(reading.reading.iban, code, length);
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_BAD_FIELD);
}

static void t_a_cyrillic_supplier_name_arrives_whole(ctest_t *test) {
    bench_reading reading = bench_read_of(1);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    reading.supplier = invoices_bench_repeat("\xd0\x96", INVOICES_SUPPLIER_MAX / 2);
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_READING_SET), 1);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_SUPPLIER),
                              invoices_bench_repeat("\xd0\x96", INVOICES_SUPPLIER_MAX / 2)));
}

static void t_a_long_path_arrives_whole(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, invoices_bench_open());
    memcpy(path, invoices_bench_repeat("p", INVOICES_PATH_MAX), INVOICES_PATH_MAX);
    file.path = path;
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, bench_files_answer().invoice, 1);
    CHECK_EQ_U64(test, bench_files_answer().path_len, INVOICES_PATH_MAX);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_PATH), path));
}

static void t_bad_texts_are_bad_fields(ctest_t *test) {
    bench_reading reading = bench_read_of(1);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    reading.number = "VS\x1f";
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_BAD_FIELD);
    reading.number = "\xe0\x80\x80";
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_BAD_FIELD);
    reading.number = "\xd0";
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_BAD_FIELD);
    reading.number = "\xd0\x96-42";
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_READING_SET), 1);
}

static void t_each_code_format_is_checked(ctest_t *test) {
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    expect_code_refused(test, INVOICES_FIELD_EIK, "2012345678");
    expect_code_refused(test, INVOICES_FIELD_EIK, "20123456A");
    expect_code_refused(test, INVOICES_FIELD_BIC, "TSTBBGS");
    expect_code_refused(test, INVOICES_FIELD_BIC, "tstbbgsf");
    expect_code_refused(test, INVOICES_FIELD_BIC, "TST1BGSF");
    expect_code_refused(test, INVOICES_FIELD_IBAN, "BG00TSTB000000");
    expect_code_refused(test, INVOICES_FIELD_IBAN, "BGX0TSTB00000000000001");
    expect_code_refused(test, INVOICES_FIELD_IBAN, "bg00TSTB00000000000001");
    expect_code_refused(test, INVOICES_FIELD_IBAN, "BG00TSTB0000000000000a");
}

static void t_the_longest_codes_are_taken(ctest_t *test) {
    bench_reading reading = bench_read_of(1);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    reading.reading.eik_len = INVOICES_EIK_MAX;
    memcpy(reading.reading.eik, "2012345670001", INVOICES_EIK_MAX);
    reading.reading.bic_len = INVOICES_BIC_MAX;
    memcpy(reading.reading.bic, "TSTBBGSF001", INVOICES_BIC_MAX);
    reading.reading.iban_len = INVOICES_IBAN_MAX;
    memcpy(reading.reading.iban, "MT00TSTB0000000000000000000000000Z", INVOICES_IBAN_MAX);
    reading.vat_no = "BG2012345670AB";
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_READING_SET), 1);
    CHECK(test, bench_text_is(money_invoices_code(bench_invoices(), 1, INVOICES_FIELD_IBAN), "MT00TSTB0000000000000000000000000Z"));
    CHECK(test, bench_text_is(money_invoices_code(bench_invoices(), 1, INVOICES_FIELD_BIC), "TSTBBGSF001"));
    CHECK_EQ_U64(test, bench_invoices()->n_rejected, 0);
}

static void t_ibans_are_interned_across_records(ctest_t *test) {
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_U64(test, bench_add_read(2), 2);
    CHECK_EQ_U64(test, bench_invoices()->n_ibans, 1);
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 2)->iban, 1);
}

static void check_the_path_is_set(ctest_t *test, size_t path_bytes) {
    invoices_text_set set;
    CHECK(test, invoices_bench_find(INVOICES_TEXT_SET, 0, &found));
    memcpy(&set, found.bytes, sizeof set);
    CHECK_EQ_U64(test, set.field, INVOICES_FIELD_PATH);
    CHECK_EQ_U64(test, set.text_bytes, path_bytes);
}

static void check_unchanged_and_topped_up(ctest_t *test) {
    invoices_answered_files answer = bench_files_answer();
    CHECK_EQ_U64(test, answer.result, INVOICES_RESULT_UNCHANGED);
    CHECK_EQ_U64(test, answer.flags, INVOICES_FILES_TOPPED_UP);
}

static void t_a_known_file_tops_up_a_missing_path(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, invoices_bench_open());
    stored_file(1, INVOICES_MISSING_PATH, file.drive_id);
    CHECK_EQ_U64(test, money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_PATH).len, 0);
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_TEXT_SET), 1);
    check_the_path_is_set(test, strlen(file.path));
    check_unchanged_and_topped_up(test);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_PATH), file.path));
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->text_missing, 0);
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_files_answer().flags, 0);
}

static void t_both_missing_texts_are_topped_up_in_one_request(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, invoices_bench_open());
    stored_file(1, INVOICES_MISSING_FILE_ALL, "");
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_TEXT_SET), 2);
    CHECK_EQ_U64(test, invoices_bench_kind(2), INVOICES_ANSWERED_FILES);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_DRIVE_ID), file.drive_id));
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->text_missing, 0);
}

static void t_a_top_up_that_does_not_fit_is_incomplete(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, bench_open_direct());
    stored_file(1, INVOICES_MISSING_FILE_ALL, "");
    direct_invoices()->text_used = MONEY_INVOICES_POOL_BYTES - (uint32_t)strlen(file.path);
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_TEXT_SET), 1);
    CHECK_EQ_U64(test, bench_files_answer().flags, INVOICES_FILES_TOPPED_UP | INVOICES_FILES_TEXT_INCOMPLETE);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_PATH), file.path));
    CHECK_EQ_U64(test, money_invoices_record_of(bench_invoices(), 1)->text_missing, MONEY_INVOICES_MISSING_DRIVE_ID);
    CHECK_EQ_U64(test, bench_invoices()->n_refused, 0);
}

static void t_an_unchanged_reading_says_a_text_is_still_missing(ctest_t *test) {
    bench_reading reading = bench_read_of(1);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    direct_invoices()->records[0].text_missing |= MONEY_INVOICES_MISSING_SUPPLIER;
    CHECK_EQ_U64(test, bench_send_reading(&reading), EVTEST_OK);
    CHECK_EQ_U64(test, bench_files_answer().result, INVOICES_RESULT_UNCHANGED);
    CHECK_EQ_U64(test, bench_files_answer().flags, INVOICES_FILES_TEXT_INCOMPLETE);
}

CTEST_SUITE("invoices_text",
    {"a_cyrillic_supplier_name_arrives_whole", t_a_cyrillic_supplier_name_arrives_whole},
    {"a_long_path_arrives_whole", t_a_long_path_arrives_whole},
    {"bad_texts_are_bad_fields", t_bad_texts_are_bad_fields},
    {"each_code_format_is_checked", t_each_code_format_is_checked},
    {"the_longest_codes_are_taken", t_the_longest_codes_are_taken},
    {"ibans_are_interned_across_records", t_ibans_are_interned_across_records},
    {"a_known_file_tops_up_a_missing_path", t_a_known_file_tops_up_a_missing_path},
    {"both_missing_texts_are_topped_up_in_one_request", t_both_missing_texts_are_topped_up_in_one_request},
    {"a_top_up_that_does_not_fit_is_incomplete", t_a_top_up_that_does_not_fit_is_incomplete},
    {"an_unchanged_reading_says_a_text_is_still_missing", t_an_unchanged_reading_says_a_text_is_still_missing})
