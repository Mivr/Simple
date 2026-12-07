#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "tools/convert/books/tests/books_build.h"
#include "tools/convert/books/tests/books_kit.h"

static char long_text[200];

static const char *long_of(size_t length) {
    memset(long_text, 'q', length);
    long_text[length] = 0;
    return long_text;
}

static convert_rc run(convert_report *report) {
    memset(report, 0, sizeof *report);
    return convert_books_kit_convert(report);
}

static void t_bytes_past_the_old_payload_stop(ctest_t *test) {
    unsigned char payload[72];
    convert_report report;
    old_bankbook_void_t old = {7, 1, 2, 0, 5, 0, BUILD_STAMP};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &old, sizeof old);
    payload[60] = 1;
    CHECK(test, convert_books_kit_reset());
    convert_books_kit_log(OLD_BANKBOOK_VOIDED, 0, payload, sizeof payload);
    CHECK_EQ_I64(test, run(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "bytes_past_the_old_payload");
}

static void t_a_reading_with_a_person_stops(ctest_t *test) {
    old_invoices_reading_t old;
    convert_report report;
    build_texts texts = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    CHECK(test, convert_books_kit_reset());
    old = build_reading_of(1, &texts);
    old.person = 4;
    convert_books_kit_log(OLD_INVOICES_READING_SET, 0, &old, sizeof old);
    CHECK_EQ_I64(test, run(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "person");
}

static void t_a_correction_with_a_note_stops(ctest_t *test) {
    old_invoices_reading_t old;
    convert_report report;
    build_texts texts = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    CHECK(test, convert_books_kit_reset());
    old = build_reading_of(1, &texts);
    old.outcome = 0;
    old.note_len = 3;
    memset(old.confidence, 0, sizeof old.confidence);
    old.person = 4;
    old.decided_utc = BUILD_STAMP;
    convert_books_kit_log(OLD_INVOICES_CORRECTED, 0, &old, sizeof old);
    CHECK_EQ_I64(test, run(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "note_len");
}

static void t_a_text_short_of_its_length_is_missing(ctest_t *test) {
    build_texts texts = {"short", NULL, NULL, NULL, NULL, NULL, NULL};
    old_invoices_reading_t old;
    invoices_reading_set event;
    convert_report report;
    CHECK(test, convert_books_kit_reset());
    old = build_reading_of(1, &texts);
    old.supplier_len = 9;
    convert_books_kit_log(OLD_INVOICES_READING_SET, 0, &old, sizeof old);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, 0, 1, OLD_INVOICES_FIELD_SUPPLIER}, "short");
    CHECK_EQ_I64(test, run(&report), CONVERT_OK);
    CHECK(test, convert_books_kit_read() > 0);
    memcpy(&event, kit_payload(INVOICES_READING_SET, 0), sizeof event);
    CHECK_EQ_U64(test, event.supplier_len, 0);
    CHECK(test, event.text_missing != 0);
}

static void t_a_line_past_the_bankbook_pool_stops(ctest_t *test) {
    build_texts texts = {long_of(100), NULL, NULL, NULL, NULL, NULL, NULL};
    convert_report report;
    CHECK(test, convert_books_kit_reset());
    kit_books.bankbook.book.pool_used = BANKBOOK_POOL_BYTES - 10u;
    build_base();
    build_line(0, 1, &texts);
    CHECK_EQ_I64(test, run(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "bankbook_pool_bytes");
    CHECK(test, report.in_tail);
}

static void t_a_reading_past_the_invoices_pool_stops(ctest_t *test) {
    build_texts texts = {long_of(100), NULL, NULL, NULL, NULL, NULL, NULL};
    convert_report report;
    CHECK(test, convert_books_kit_reset());
    kit_books.invoices.invoices.text_used = MONEY_INVOICES_POOL_BYTES - 10u;
    build_file(0, 1, NULL, NULL);
    build_reading(0, 1, &texts);
    CHECK_EQ_I64(test, run(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "invoices_pool_bytes");
}

static void t_a_note_past_the_recon_pool_stops(ctest_t *test) {
    convert_report report;
    old_recon_member_t old;
    CHECK(test, convert_books_kit_reset());
    kit_books.recon.matches.pool_used = RECON_POOL_BYTES - 10u;
    memset(&old, 0, sizeof old);
    old.match = 1;
    old.kind = 1;
    old.ref = 1;
    old.amount_cents = 100;
    old.night = BUILD_NIGHT;
    old.note_len = 40;
    old.decided_utc = BUILD_STAMP;
    convert_books_kit_log(OLD_RECON_MEMBER_ADDED, 0, &old, sizeof old);
    build_text(&(build_slot){OLD_RECON_TEXT_SET, 0, 1, OLD_RECON_TEXT_NOTE}, long_of(40));
    CHECK_EQ_I64(test, run(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "recon_pool_bytes");
}

static void t_a_text_that_fits_the_pool_converts(ctest_t *test) {
    build_texts texts = {long_of(100), NULL, NULL, NULL, NULL, NULL, NULL};
    convert_report report;
    CHECK(test, convert_books_kit_reset());
    kit_books.invoices.invoices.text_used = MONEY_INVOICES_POOL_BYTES - 1000u;
    build_reading(0, 1, &texts);
    CHECK_EQ_I64(test, run(&report), CONVERT_OK);
}

static void t_a_refusal_of_another_cause_is_not_a_pool_stop(ctest_t *test) {
    convert_report report;
    old_recon_member_t old;
    CHECK(test, convert_books_kit_reset());
    memset(&old, 0, sizeof old);
    old.match = 1;
    old.kind = 1;
    old.ref = 1;
    old.amount_cents = 100;
    old.night = BUILD_NIGHT;
    old.note_len = 40;
    old.decided_utc = BUILD_STAMP;
    convert_books_kit_log(OLD_RECON_MEMBER_ADDED, 1, &old, sizeof old);
    build_text(&(build_slot){OLD_RECON_TEXT_SET, 2, 9, OLD_RECON_TEXT_NOTE}, long_of(40));
    CHECK_EQ_I64(test, run(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "text_refused");
}

static void t_an_announced_eik_that_never_came_stops(ctest_t *test) {
    build_texts texts = {NULL, NULL, NULL, NULL, "123456789", NULL, NULL};
    old_invoices_reading_t old;
    convert_report report;
    CHECK(test, convert_books_kit_reset());
    old = build_reading_of(3, &texts);
    convert_books_kit_log(OLD_INVOICES_READING_SET, 0, &old, sizeof old);
    CHECK_EQ_I64(test, run(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "eik_never_arrived");
    CHECK_EQ_U64(test, report.value, 3);
    CHECK(test, report.old_records > 0);
}

static void t_an_announced_bic_that_never_came_stops(ctest_t *test) {
    build_texts texts = {NULL, NULL, NULL, NULL, NULL, "TESTBGSF", NULL};
    old_invoices_reading_t old;
    convert_report report;
    CHECK(test, convert_books_kit_reset());
    old = build_reading_of(4, &texts);
    convert_books_kit_log(OLD_INVOICES_READING_SET, 0, &old, sizeof old);
    CHECK_EQ_I64(test, run(&report), CONVERT_MAPPING);
    CHECK_EQ_STR(test, report.field, "bic_never_arrived");
}

CTEST_SUITE("books_convert_checks", {"bytes_past_the_old_payload_stop", t_bytes_past_the_old_payload_stop},
            {"a_reading_with_a_person_stops", t_a_reading_with_a_person_stops},
            {"a_correction_with_a_note_stops", t_a_correction_with_a_note_stops},
            {"a_text_short_of_its_length_is_missing", t_a_text_short_of_its_length_is_missing},
            {"a_line_past_the_bankbook_pool_stops", t_a_line_past_the_bankbook_pool_stops},
            {"a_reading_past_the_invoices_pool_stops", t_a_reading_past_the_invoices_pool_stops},
            {"a_note_past_the_recon_pool_stops", t_a_note_past_the_recon_pool_stops},
            {"a_text_that_fits_the_pool_converts", t_a_text_that_fits_the_pool_converts},
            {"a_refusal_of_another_cause_is_not_a_pool_stop", t_a_refusal_of_another_cause_is_not_a_pool_stop},
            {"an_announced_eik_that_never_came_stops", t_an_announced_eik_that_never_came_stops},
            {"an_announced_bic_that_never_came_stops", t_an_announced_bic_that_never_came_stops})
