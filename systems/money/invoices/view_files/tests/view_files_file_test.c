#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_files/tests/view_files_bench.h"

static const char drive_id[] = "1Test0Fi1e0000000000000000000000A1";
static const char path[] = "inbox/scan_test_0001.pdf";
static bool opened(void) {
    vfb_file file = {.seed = 0, .path = path, .drive_id = drive_id, .md5 = "00112233445566778899aabbccddeeff", .size = 1234};
    if (!vfb_reset()) return false;
    vfb_set_now(vfb_local("2026-12-03", 10, 17));
    file.modified_utc = 0;
    return vfb_add_file(&file) == 1;
}

static invoices_answered_files known(uint8_t flags) {
    invoices_answered_files answered = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 1, INVOICES_RESULT_UNCHANGED);
    answered.flags = flags;
    return answered;
}

static void t_a_new_file_is_added_and_shown(ctest_t *test) {
    invoices_answered_files answered = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 1, INVOICES_RESULT_DONE);
    vfb_tail tail = {.path = path, .drive_id = drive_id};
    CHECK(test, opened());
    CHECK(test, vfb_ok_with(&answered, &tail)[0] == 'A');
    CHECK_EQ_STR(test, vfb_line(0), "Added invoice 1: waiting to be read.");
    CHECK_EQ_STR(test, vfb_line(1), "invoice 1 | found 2026-12-03 10:17 | waiting to be read | pdf | 1234 bytes | md5 "
                                    "00112233445566778899aabbccddeeff | Drive file 1Test0Fi1e0000000000000000000000A1 | "
                                    "inbox/scan_test_0001.pdf");
    CHECK_EQ_U64(test, vfb_lines(), 2);
}

static void t_a_known_checksum_adds_nothing_and_shows_the_file(ctest_t *test) {
    invoices_answered_files answered = known(0);
    vfb_tail tail = {.path = path, .drive_id = drive_id};
    CHECK(test, opened());
    CHECK(test, vfb_ok_with(&answered, &tail)[0] == 'A');
    CHECK_EQ_STR(test, vfb_line(0), "Already known: invoice 1 has the same content; nothing added.");
    CHECK_EQ_STR(test, vfb_line(1), "invoice 1 | found 2026-12-03 10:17 | waiting to be read | pdf | 1234 bytes | md5 "
                                    "00112233445566778899aabbccddeeff | Drive file 1Test0Fi1e0000000000000000000000A1 | "
                                    "inbox/scan_test_0001.pdf");
    CHECK_EQ_U64(test, vfb_lines(), 2);
}

static void t_a_new_copy_of_a_known_file_is_named(ctest_t *test) {
    invoices_answered_files answered = known(0);
    vfb_tail tail = {.path = "2026/12/a.pdf", .drive_id = "Other_Copy-2"};
    CHECK(test, opened());
    CHECK(test, vfb_ok_with(&answered, &tail)[0] == 'A');
    CHECK_EQ_STR(test, vfb_line(2), "This copy (Drive file Other_Copy-2, 2026/12/a.pdf) is not recorded.");
    CHECK_EQ_U64(test, vfb_lines(), 3);
}

static void t_a_top_up_that_did_not_fit_is_warned_about(ctest_t *test) {
    invoices_answered_files answered = known(INVOICES_FILES_TOPPED_UP | INVOICES_FILES_TEXT_INCOMPLETE);
    vfb_tail tail = {.path = path, .drive_id = drive_id};
    CHECK(test, opened());
    vfb_record(1)->text_missing = MONEY_INVOICES_MISSING_PATH | MONEY_INVOICES_MISSING_DRIVE_ID;
    CHECK(test, vfb_ok_with(&answered, &tail)[0] == 'A');
    CHECK_EQ_STR(test, vfb_line(1), "invoice 1 | found 2026-12-03 10:17 | waiting to be read | pdf | 1234 bytes | md5 "
                                    "00112233445566778899aabbccddeeff | Drive file (incomplete) | (incomplete)");
    CHECK_EQ_STR(test, vfb_line(2),
                 "Warning: the path or Drive file id was not recorded completely; submit the file again to complete it.");
}

static void t_a_topped_up_file_shows_the_nearly_full_warning(ctest_t *test) {
    invoices_answered_files answered = known(INVOICES_FILES_TOPPED_UP);
    vfb_tail tail = {.path = path, .drive_id = drive_id};
    CHECK(test, opened());
    vfb_invoices()->n_records = 7400;
    CHECK(test, vfb_ok_with(&answered, &tail)[0] == 'A');
    CHECK_EQ_STR(test, vfb_line(2), "Warning: the invoice list is nearly full: room for 792 more files, 1024 IBANs and 524230 "
                                    "bytes of text.");
}

static void t_an_added_file_in_a_nearly_full_list_is_warned_about(ctest_t *test) {
    invoices_answered_files answered = vfb_done(VIEW_FILES_TOOL_SUBMIT_FILE, 1, INVOICES_RESULT_DONE);
    vfb_tail tail = {.path = path, .drive_id = drive_id};
    CHECK(test, opened());
    vfb_invoices()->n_records = 7400;
    CHECK(test, vfb_ok_with(&answered, &tail)[0] == 'A');
    CHECK(test, vfb_has("Warning: the invoice list is nearly full: room for 792 more files"));
    CHECK(test, vfb_text_bytes() <= 24000);
}

static void t_each_refusal_has_its_text(ctest_t *test) {
    invoices_answered_files full = vfb_refused(VIEW_FILES_TOOL_SUBMIT_FILE, 0, INVOICES_REJECT_FULL);
    invoices_answered_files texts = vfb_refused(VIEW_FILES_TOOL_SUBMIT_FILE, 0, INVOICES_REJECT_TEXTS_FULL);
    invoices_answered_files bad = vfb_refused(VIEW_FILES_TOOL_SUBMIT_FILE, 0, INVOICES_REJECT_BAD_FIELD);
    CHECK(test, vfb_reset());
    CHECK_EQ_STR(test, vfb_error(&full), "Refused: the invoice list is full (8192 files); nothing changed.\n");
    CHECK_EQ_STR(test, vfb_error(&texts), "Refused: the invoice text space is full; nothing changed.\n");
    CHECK_EQ_STR(test, vfb_error(&bad), "Refused: the file is not valid (reason 1); nothing changed.\n");
}

CTEST_SUITE("view_files_file",
            {"a_new_file_is_added_and_shown", t_a_new_file_is_added_and_shown},
            {"a_known_checksum_adds_nothing_and_shows_the_file", t_a_known_checksum_adds_nothing_and_shows_the_file},
            {"a_new_copy_of_a_known_file_is_named", t_a_new_copy_of_a_known_file_is_named},
            {"a_top_up_that_did_not_fit_is_warned_about", t_a_top_up_that_did_not_fit_is_warned_about},
            {"a_topped_up_file_shows_the_nearly_full_warning", t_a_topped_up_file_shows_the_nearly_full_warning},
            {"an_added_file_in_a_nearly_full_list_is_warned_about", t_an_added_file_in_a_nearly_full_list_is_warned_about},
            {"each_refusal_has_its_text", t_each_refusal_has_its_text})
