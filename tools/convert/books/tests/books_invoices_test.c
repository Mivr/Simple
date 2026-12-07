#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "tools/convert/books/tests/books_build.h"
#include "tools/convert/books/tests/books_kit.h"

enum { MICROS = 1000000 };

static const char PATH[] = "scans/2026/invoice-a.pdf";
static const char DRIVE[] = "drive-file-0001";
static const char SUPPLIER[] = "Example Supplies Ltd";
static const char NUMBER[] = "INV-0042";
static const char VAT_NO[] = "BG123456789";
static const char NOTE[] = "Totals checked against the paper copy.";
static const char EIK[] = "123456789";
static const char BIC[] = "TESTBGSF";
static const char IBAN[] = "BG80BNBG96611020345678";

static const build_texts ALL = {SUPPLIER, NUMBER, VAT_NO, NOTE, EIK, BIC, IBAN};

static bool converted(int *count) {
    convert_report report;
    *count = 0;
    if (convert_books_kit_convert(&report) != CONVERT_OK) return false;
    *count = convert_books_kit_read();
    return *count > 0;
}

static void t_file_added_moves_path_and_drive_id_to_the_tail(ctest_t *test) {
    invoices_file_added event;
    const unsigned char *payload;
    int count;
    CHECK(test, convert_books_kit_reset());
    build_file(0, 1, PATH, DRIVE);
    CHECK(test, converted(&count));
    payload = kit_payload(INVOICES_FILE_ADDED, 0);
    CHECK(test, payload != NULL);
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.invoice, 1);
    CHECK_EQ_U64(test, event.size, 4096);
    CHECK_EQ_U64(test, event.modified_utc, BUILD_STAMP - 3600);
    CHECK_EQ_U64(test, event.path_len, sizeof PATH - 1u);
    CHECK_EQ_U64(test, event.drive_id_len, sizeof DRIVE - 1u);
    CHECK_EQ_U64(test, event.text_missing, 0);
    CHECK_EQ_MEM(test, payload + sizeof event, sizeof PATH - 1u, PATH, sizeof PATH - 1u);
    CHECK_EQ_MEM(test, payload + sizeof event + sizeof PATH - 1u, sizeof DRIVE - 1u, DRIVE, sizeof DRIVE - 1u);
    CHECK_EQ_I64(test, convert_books_kit_records[convert_books_kit_find(INVOICES_FILE_ADDED, 0)].head.time_us, (int64_t)BUILD_STAMP * MICROS);
}

static char long_text[130];

static const char *long_of(size_t length, char letter) {
    memset(long_text, letter, length);
    long_text[length] = 0;
    return long_text;
}

static void t_file_added_with_a_cut_path_is_text_missing(ctest_t *test) {
    old_invoices_file_t file;
    invoices_file_added event;
    convert_report report;
    kit_text text = {OLD_INVOICES_TEXT_SET, 0, 3, OLD_INVOICES_FIELD_PATH, long_of(100, 'p'), 1};
    CHECK(test, convert_books_kit_reset());
    memset(&file, 0, sizeof file);
    file.invoice = 3;
    file.size = 1;
    file.modified_utc = BUILD_STAMP;
    file.mime = 1;
    file.path_len = 100;
    file.seen_utc = BUILD_STAMP;
    convert_books_kit_log(OLD_INVOICES_FILE_ADDED, 0, &file, sizeof file);
    CHECK_EQ_U64(test, convert_books_kit_log_text(&text), 1);
    CHECK_EQ_I64(test, convert_books_kit_convert(&report), CONVERT_OK);
    if (report.result != CONVERT_OK) {
        CHECK_EQ_STR(test, report.field, "none");
        return;
    }
    CHECK(test, convert_books_kit_read() > 0);
    memcpy(&event, kit_payload(INVOICES_FILE_ADDED, 0), sizeof event);
    CHECK_EQ_U64(test, event.path_len, 0);
    CHECK_EQ_U64(test, event.text_missing, INVOICES_MISSING_PATH);
}

static void t_reading_set_joins_its_texts_and_inline_codes(ctest_t *test) {
    invoices_reading_set event;
    const unsigned char *payload;
    int count;
    CHECK(test, convert_books_kit_reset());
    build_reading(0, 2, &ALL);
    CHECK(test, converted(&count));
    payload = kit_payload(INVOICES_READING_SET, 0);
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.invoice, 2);
    CHECK_EQ_U64(test, event.supplier_len, sizeof SUPPLIER - 1u);
    CHECK_EQ_U64(test, event.number_len, sizeof NUMBER - 1u);
    CHECK_EQ_U64(test, event.vat_no_len, sizeof VAT_NO - 1u);
    CHECK_EQ_U64(test, event.note_len, sizeof NOTE - 1u);
    CHECK_EQ_U64(test, event.eik_len, sizeof EIK - 1u);
    CHECK_EQ_U64(test, event.bic_len, sizeof BIC - 1u);
    CHECK_EQ_U64(test, event.iban_len, sizeof IBAN - 1u);
    CHECK_EQ_MEM(test, event.iban, sizeof IBAN - 1u, IBAN, sizeof IBAN - 1u);
    CHECK_EQ_MEM(test, payload + sizeof event, sizeof SUPPLIER - 1u, SUPPLIER, sizeof SUPPLIER - 1u);
    CHECK_EQ_U64(test, event.text_missing, 0);
    CHECK_EQ_U64(test, event.outcome, 2);
}

static void t_a_code_that_never_came_is_missing(ctest_t *test) {
    old_invoices_reading_t reading;
    invoices_reading_set event;
    build_texts texts = {SUPPLIER, NULL, NULL, NULL, NULL, NULL, IBAN};
    int count;
    CHECK(test, convert_books_kit_reset());
    reading = build_reading_of(4, &texts);
    convert_books_kit_log(OLD_INVOICES_READING_SET, 0, &reading, sizeof reading);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, 0, 4, OLD_INVOICES_FIELD_SUPPLIER}, SUPPLIER);
    CHECK(test, converted(&count));
    memcpy(&event, kit_payload(INVOICES_READING_SET, 0), sizeof event);
    CHECK_EQ_U64(test, event.iban_len, 0);
    CHECK_EQ_U64(test, event.text_missing, INVOICES_MISSING_IBAN);
    CHECK_EQ_U64(test, event.supplier_len, sizeof SUPPLIER - 1u);
}

static void t_corrected_carries_the_person_and_its_fields(ctest_t *test) {
    invoices_corrected event;
    build_texts texts = {SUPPLIER, NULL, NULL, NULL, EIK, NULL, NULL};
    int count;
    CHECK(test, convert_books_kit_reset());
    build_correction(0, 5, 0x0003, &texts);
    CHECK(test, converted(&count));
    memcpy(&event, kit_payload(INVOICES_CORRECTED, 0), sizeof event);
    CHECK_EQ_U64(test, event.invoice, 5);
    CHECK_EQ_U64(test, event.person, BUILD_PERSON);
    CHECK_EQ_U64(test, event.fields, 0x0003);
    CHECK_EQ_U64(test, event.supplier_len, sizeof SUPPLIER - 1u);
    CHECK_EQ_U64(test, event.eik_len, sizeof EIK - 1u);
    CHECK_EQ_MEM(test, event.eik, sizeof EIK - 1u, EIK, sizeof EIK - 1u);
    CHECK_EQ_I64(test, convert_books_kit_records[convert_books_kit_find(INVOICES_CORRECTED, 0)].head.time_us, (int64_t)(BUILD_STAMP + 90) * MICROS);
}

static void t_a_correction_that_clears_a_code_has_length_zero(ctest_t *test) {
    invoices_corrected event;
    build_texts texts = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    int count;
    CHECK(test, convert_books_kit_reset());
    build_correction(0, 5, 0x0002, &texts);
    CHECK(test, converted(&count));
    memcpy(&event, kit_payload(INVOICES_CORRECTED, 0), sizeof event);
    CHECK_EQ_U64(test, event.fields, 0x0002);
    CHECK_EQ_U64(test, event.eik_len, 0);
    CHECK_EQ_U64(test, event.text_missing, 0);
}

static void t_text_set_alone_becomes_one_text_event(ctest_t *test) {
    invoices_text_set event;
    const unsigned char *payload;
    int count;
    CHECK(test, convert_books_kit_reset());
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, 0, 6, OLD_INVOICES_FIELD_DRIVE_ID}, DRIVE);
    CHECK(test, converted(&count));
    payload = kit_payload(INVOICES_TEXT_SET, 0);
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.invoice, 6);
    CHECK_EQ_U64(test, event.field, OLD_INVOICES_FIELD_DRIVE_ID);
    CHECK_EQ_U64(test, event.text_bytes, sizeof DRIVE - 1u);
    CHECK_EQ_MEM(test, payload + sizeof event, sizeof DRIVE - 1u, DRIVE, sizeof DRIVE - 1u);
}

static void t_marked_carries_its_note(ctest_t *test) {
    invoices_marked event;
    const unsigned char *payload;
    int count;
    CHECK(test, convert_books_kit_reset());
    build_mark(0, 7, NOTE);
    CHECK(test, converted(&count));
    payload = kit_payload(INVOICES_MARKED, 0);
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.person, BUILD_PERSON);
    CHECK_EQ_U64(test, event.note_len, sizeof NOTE - 1u);
    CHECK_EQ_MEM(test, payload + sizeof event, sizeof NOTE - 1u, NOTE, sizeof NOTE - 1u);
    CHECK_EQ_I64(test, convert_books_kit_records[convert_books_kit_find(INVOICES_MARKED, 0)].head.time_us, (int64_t)(BUILD_STAMP + 120) * MICROS);
}

static void t_payment_set_carries_the_elsewhere_note(ctest_t *test) {
    invoices_payment_set event;
    const unsigned char *payload;
    int count;
    CHECK(test, convert_books_kit_reset());
    build_payment(0, 8, OLD_INVOICES_PAID_ELSEWHERE, NOTE);
    build_payment(0, 9, 1, NULL);
    CHECK(test, converted(&count));
    payload = kit_payload(INVOICES_PAYMENT_SET, 0);
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.paid_by, OLD_INVOICES_PAID_ELSEWHERE);
    CHECK_EQ_U64(test, event.note_len, sizeof NOTE - 1u);
    CHECK_EQ_MEM(test, payload + sizeof event, sizeof NOTE - 1u, NOTE, sizeof NOTE - 1u);
    memcpy(&event, kit_payload(INVOICES_PAYMENT_SET, 1), sizeof event);
    CHECK_EQ_U64(test, event.reference, 5);
    CHECK_EQ_U64(test, event.note_len, 0);
}

static void t_rejected_maps_each_old_command(ctest_t *test) {
    invoices_rejected event;
    int count;
    CHECK(test, convert_books_kit_reset());
    for (uint16_t command = 0x0E00; command <= 0x0E05; command++) {
        old_invoices_rejected_t old = {3, 4, command, 6, 17, 0};
        convert_books_kit_log(OLD_INVOICES_REJECTED, 0, &old, sizeof old);
    }
    CHECK(test, converted(&count));
    CHECK_EQ_I64(test, convert_books_kit_count(INVOICES_REJECTED), 6);
    for (int index = 0; index < 6; index++) {
        memcpy(&event, kit_payload(INVOICES_REJECTED, index), sizeof event);
        CHECK_EQ_U64(test, event.command, (uint64_t)index + 1u);
        CHECK_EQ_U64(test, event.reason, 6);
        CHECK_EQ_U64(test, event.field, 17);
    }
}

static void t_a_rejection_waits_behind_its_held_record(ctest_t *test) {
    old_invoices_rejected_t old = {2, 0, 0x0E03, 18, 2, 0};
    int count;
    CHECK(test, convert_books_kit_reset());
    build_reading(0, 2, &ALL);
    convert_books_kit_log(OLD_INVOICES_REJECTED, 0, &old, sizeof old);
    CHECK(test, converted(&count));
    CHECK(test, convert_books_kit_find(INVOICES_READING_SET, 0) < convert_books_kit_find(INVOICES_REJECTED, 0));
}

static void t_a_cut_alone_text_stops_with_its_field(ctest_t *test) {
    convert_report report;
    kit_text text = {OLD_INVOICES_TEXT_SET, 0, 6, OLD_INVOICES_FIELD_PATH, long_of(129, 'd'), 1};
    CHECK(test, convert_books_kit_reset());
    CHECK_EQ_U64(test, convert_books_kit_log_text(&text), 1);
    CHECK_EQ_I64(test, convert_books_kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "text_cut");
    CHECK_EQ_U64(test, report.value, 6);
}

static void t_a_code_without_its_record_stops(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_books_kit_reset());
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, 0, 6, OLD_INVOICES_FIELD_EIK}, EIK);
    CHECK_EQ_I64(test, convert_books_kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "text_field");
    CHECK_EQ_U64(test, report.value, OLD_INVOICES_FIELD_EIK);
}

CTEST_SUITE("books_convert_invoices", {"file_added_moves_path_and_drive_id_to_the_tail", t_file_added_moves_path_and_drive_id_to_the_tail},
            {"file_added_with_a_cut_path_is_text_missing", t_file_added_with_a_cut_path_is_text_missing},
            {"reading_set_joins_its_texts_and_inline_codes", t_reading_set_joins_its_texts_and_inline_codes},
            {"a_code_that_never_came_is_missing", t_a_code_that_never_came_is_missing},
            {"corrected_carries_the_person_and_its_fields", t_corrected_carries_the_person_and_its_fields},
            {"a_correction_that_clears_a_code_has_length_zero", t_a_correction_that_clears_a_code_has_length_zero},
            {"text_set_alone_becomes_one_text_event", t_text_set_alone_becomes_one_text_event},
            {"marked_carries_its_note", t_marked_carries_its_note},
            {"payment_set_carries_the_elsewhere_note", t_payment_set_carries_the_elsewhere_note},
            {"rejected_maps_each_old_command", t_rejected_maps_each_old_command},
            {"a_rejection_waits_behind_its_held_record", t_a_rejection_waits_behind_its_held_record},
            {"a_cut_alone_text_stops_with_its_field", t_a_cut_alone_text_stops_with_its_field},
            {"a_code_without_its_record_stops", t_a_code_without_its_record_stops})
