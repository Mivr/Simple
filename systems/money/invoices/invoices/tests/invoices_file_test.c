#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices/tests/invoices_bench.h"

static bench_record found;

static void expect_file_refused(ctest_t *test, const bench_file *file, uint8_t reason) {
    invoices_answered_files answer;
    CHECK_EQ_U64(test, bench_send_file(file), EVTEST_OK);
    answer = bench_files_answer();
    CHECK_EQ_U64(test, invoices_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_refusal(), reason);
    CHECK_EQ_U64(test, invoices_bench_rejected().command, INVOICES_COMMAND_ADD_FILE);
    CHECK_EQ_U64(test, invoices_bench_rejected().invoice, 0);
    CHECK_EQ_U64(test, answer.outcome, INVOICES_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answer.refusal, reason);
    CHECK_EQ_U64(test, answer.invoice, 0);
}

static void expect_parts_refused(ctest_t *test, const invoices_submit_file *fixed, const char *path, const char *drive_id) {
    bench_parts parts = {.kind = INVOICES_SUBMIT_FILE, .fixed = fixed, .fixed_bytes = sizeof *fixed, .texts = {path, drive_id}};
    CHECK_EQ_U64(test, bench_send_parts(&parts), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bench_files_answer().outcome, INVOICES_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_FILE_ADDED), 0);
}

static void t_a_new_file_gets_the_next_id_and_keeps_the_rest(ctest_t *test) {
    bench_file file = bench_file_of(1);
    invoices_file_added added;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_kind(0), INVOICES_FILE_ADDED);
    CHECK_EQ_U64(test, invoices_bench_kind(1), INVOICES_ANSWERED_FILES);
    CHECK(test, invoices_bench_find(INVOICES_FILE_ADDED, 0, &found));
    memcpy(&added, found.bytes, sizeof added);
    CHECK_EQ_U64(test, added.invoice, 1);
    CHECK_EQ_U64(test, added.size, file.file.size);
    CHECK_EQ_I64(test, added.modified_utc, file.file.modified_utc);
    CHECK_EQ_MEM(test, added.checksum, 16, file.file.checksum, 16);
    CHECK_EQ_U64(test, added.mime, INVOICES_MIME_PDF);
    CHECK_EQ_U64(test, found.length, sizeof added + strlen(file.path) + strlen(file.drive_id));
    CHECK_EQ_U64(test, bench_files_answer().invoice, 1);
    CHECK_EQ_U64(test, bench_files_answer().result, INVOICES_RESULT_DONE);
    CHECK(test, invoices_bench_caused_by_the_request());
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_PATH), file.path));
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_DRIVE_ID), file.drive_id));
    CHECK_EQ_I64(test, bench_invoices()->records[0].seen_utc, invoices_bench_time_of(BENCH_DAY) / BENCH_MICROS);
    CHECK_EQ_U64(test, invoices_bench_add_file(2), 2);
    CHECK_EQ_U64(test, money_invoices_state_of(bench_invoices(), 2), INVOICES_NEW);
}

static void t_the_answer_carries_the_path_and_drive_id(ctest_t *test) {
    bench_file file = bench_file_of(1);
    invoices_answered_files answer;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK(test, invoices_bench_find(INVOICES_ANSWERED_FILES, 0, &found));
    memcpy(&answer, found.bytes, sizeof answer);
    CHECK_EQ_U64(test, answer.path_len, strlen(file.path));
    CHECK_EQ_U64(test, answer.drive_id_len, strlen(file.drive_id));
    CHECK_EQ_U64(test, answer.text_bytes, 0);
    CHECK_EQ_MEM(test, found.bytes + sizeof answer, answer.path_len, file.path, strlen(file.path));
    CHECK_EQ_MEM(test, found.bytes + sizeof answer + answer.path_len, answer.drive_id_len, file.drive_id,
                 strlen(file.drive_id));
    CHECK_EQ_U64(test, found.length, sizeof answer + answer.path_len + answer.drive_id_len);
}

static void t_a_known_checksum_adds_nothing(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    file.path = "Invoices/elsewhere/copy.pdf";
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_files_answer().outcome, INVOICES_OUTCOME_DONE);
    CHECK_EQ_U64(test, bench_files_answer().result, INVOICES_RESULT_UNCHANGED);
    CHECK_EQ_U64(test, bench_files_answer().invoice, 1);
    CHECK_EQ_U64(test, bench_files_answer().flags, 0);
    CHECK_EQ_U64(test, bench_files_answer().path_len, strlen(file.path));
    CHECK_EQ_U64(test, money_invoices_count(bench_invoices()), 1);
}

static void t_add_file_refuses_bad_numbers(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, bench_open_direct());
    file.file.size = 0;
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file = bench_file_of(1);
    file.file.modified_utc = -1;
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file.file.modified_utc = 4102444800LL;
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file = bench_file_of(1);
    file.file.mime = 0;
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file.file.mime = INVOICES_MIME_OTHER + 1;
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file = bench_file_of(1);
    file.file.reserved[6] = 1;
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file = bench_file_of(1);
    memset(file.file.checksum, 0, sizeof file.file.checksum);
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, money_invoices_count(bench_invoices()), 0);
}

static void t_add_file_refuses_bad_texts(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, invoices_bench_open());
    file.path = "";
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file.path = invoices_bench_repeat("p", INVOICES_PATH_MAX + 1);
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file.path = "Invoices/tab\there.pdf";
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file.path = "Invoices/\xc3\x28.pdf";
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file = bench_file_of(1);
    file.drive_id = "";
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file.drive_id = invoices_bench_repeat("d", INVOICES_DRIVE_ID_MAX + 1);
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    file.drive_id = "Drive.File";
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, money_invoices_count(bench_invoices()), 0);
}

static void t_a_tail_that_does_not_match_is_a_bad_field(ctest_t *test) {
    bench_file file = bench_file_of(1);
    invoices_submit_file fixed = file.file;
    CHECK(test, bench_open_direct());
    fixed.path_len = (uint16_t)strlen(file.path);
    fixed.drive_id_len = (uint16_t)strlen(file.drive_id);
    expect_parts_refused(test, &fixed, file.path, "");
    expect_parts_refused(test, &fixed, file.path, "DriveFile_Alpha-01x");
    CHECK_EQ_U64(test, bench_files_answer().path_len, 0);
    CHECK_EQ_U64(test, bench_files_answer().drive_id_len, 0);
}

static void t_a_good_path_with_unknown_time_is_a_bad_field(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, bench_open_direct());
    invoices_bench_at(INT64_MIN);
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    invoices_bench_at(0);
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
    invoices_bench_at(BENCH_MICROS);
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
}

static void t_the_first_failure_wins_over_a_known_checksum(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    file.file.size = 0;
    expect_file_refused(test, &file, INVOICES_REJECT_BAD_FIELD);
}

static void t_a_call_outside_its_ranges_gets_no_answer(ctest_t *test) {
    bench_file file = bench_file_of(1);
    CHECK(test, bench_open_direct());
    file.file.call.ticket.caller = 0;
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 0);
    file = bench_file_of(1);
    file.file.call.address.slot = CALL_SLOT_MAX + 1;
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 0);
    file = bench_file_of(1);
    file.file.call.ticket.reserved = 1;
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), 0);
}

static void t_a_mark_makes_a_record_not_an_invoice(ctest_t *test) {
    invoices_marked marked;
    const money_invoices_record *record;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    CHECK_EQ_U64(test, bench_send_mark(1, "a delivery note"), EVTEST_OK);
    CHECK(test, invoices_bench_find(INVOICES_MARKED, 0, &found));
    memcpy(&marked, found.bytes, sizeof marked);
    CHECK_EQ_U64(test, marked.invoice, 1);
    CHECK_EQ_U64(test, marked.person, BENCH_PERSON);
    CHECK_EQ_U64(test, marked.note_len, strlen("a delivery note"));
    CHECK_EQ_U64(test, bench_list_answer().result, INVOICES_RESULT_DONE);
    CHECK_EQ_U64(test, bench_list_answer().invoice, 1);
    record = money_invoices_record_of(bench_invoices(), 1);
    CHECK_EQ_U64(test, record->verdict, MONEY_INVOICES_VERDICT_NOT_INVOICE);
    CHECK_EQ_U64(test, record->decided_by, BENCH_PERSON);
    CHECK(test, bench_text_is(money_invoices_text_of(bench_invoices(), 1, INVOICES_FIELD_PERSON_NOTE), "a delivery note"));
    CHECK_EQ_U64(test, money_invoices_state_of(bench_invoices(), 1), INVOICES_NOT_INVOICE);
}

static void expect_mark_refused(ctest_t *test, uint32_t invoice, const char *note, uint8_t reason) {
    CHECK_EQ_U64(test, bench_send_mark(invoice, note), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), reason);
    CHECK_EQ_U64(test, invoices_bench_rejected().command, INVOICES_COMMAND_MARK);
    CHECK_EQ_U64(test, bench_list_answer().outcome, INVOICES_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, bench_list_answer().refusal, reason);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_MARKED), 0);
}

static void t_mark_refusals_in_check_order(ctest_t *test) {
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_ELSEWHERE, 0, 4);
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    expect_mark_refused(test, 1, "", INVOICES_REJECT_BAD_FIELD);
    expect_mark_refused(test, 1, invoices_bench_repeat("n", INVOICES_NOTE_MAX + 1), INVOICES_REJECT_BAD_FIELD);
    expect_mark_refused(test, 1, "bad\x01note", INVOICES_REJECT_BAD_FIELD);
    expect_mark_refused(test, 99, "unknown", INVOICES_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bench_send_link(&link, "cash"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_PAYMENT_SET), 1);
    expect_mark_refused(test, 1, "linked", INVOICES_REJECT_LINKED);
    CHECK_EQ_U64(test, invoices_bench_add_file(2), 2);
    CHECK_EQ_U64(test, bench_send_mark(2, "a quote"), EVTEST_OK);
    expect_mark_refused(test, 2, "again", INVOICES_REJECT_ALREADY_MARKED);
}

static void t_a_mark_needs_a_person_and_a_time(ctest_t *test) {
    invoices_mark_not_invoice mark = {.call = invoices_bench_call(0), .invoice = 1, .note_len = 4};
    bench_parts parts = {.kind = INVOICES_MARK_NOT_INVOICE, .fixed = &mark, .fixed_bytes = sizeof mark, .texts = {"note"}};
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    CHECK_EQ_U64(test, bench_send_parts(&parts), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_BAD_FIELD);
    mark.call = invoices_bench_call(BENCH_PERSON);
    mark.reserved[1] = 1;
    CHECK_EQ_U64(test, bench_send_parts(&parts), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_BAD_FIELD);
    mark.reserved[1] = 0;
    invoices_bench_at(INT64_MIN);
    CHECK_EQ_U64(test, bench_send_parts(&parts), EVTEST_OK);
    CHECK_EQ_U64(test, bench_refusal(), INVOICES_REJECT_BAD_FIELD);
    invoices_bench_at(invoices_bench_time_of(BENCH_DAY));
    CHECK_EQ_U64(test, bench_send_parts(&parts), EVTEST_OK);
    CHECK_EQ_U64(test, bench_count_of(INVOICES_MARKED), 1);
}

CTEST_SUITE("invoices_file",
    {"a_new_file_gets_the_next_id_and_keeps_the_rest", t_a_new_file_gets_the_next_id_and_keeps_the_rest},
    {"the_answer_carries_the_path_and_drive_id", t_the_answer_carries_the_path_and_drive_id},
    {"a_known_checksum_adds_nothing", t_a_known_checksum_adds_nothing},
    {"add_file_refuses_bad_numbers", t_add_file_refuses_bad_numbers},
    {"add_file_refuses_bad_texts", t_add_file_refuses_bad_texts},
    {"a_tail_that_does_not_match_is_a_bad_field", t_a_tail_that_does_not_match_is_a_bad_field},
    {"a_good_path_with_unknown_time_is_a_bad_field", t_a_good_path_with_unknown_time_is_a_bad_field},
    {"the_first_failure_wins_over_a_known_checksum", t_the_first_failure_wins_over_a_known_checksum},
    {"a_call_outside_its_ranges_gets_no_answer", t_a_call_outside_its_ranges_gets_no_answer},
    {"a_mark_makes_a_record_not_an_invoice", t_a_mark_makes_a_record_not_an_invoice},
    {"mark_refusals_in_check_order", t_mark_refusals_in_check_order},
    {"a_mark_needs_a_person_and_a_time", t_a_mark_needs_a_person_and_a_time})
