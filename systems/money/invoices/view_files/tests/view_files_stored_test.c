#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_files/tests/view_files_bench.h"

enum { BUDGET = 24000 };

static bool opened(void) {
    if (!vfb_reset() || !vfb_seed_people()) return false;
    vfb_set_now(vfb_local("2026-12-01", 10, 0));
    return true;
}

static const char *reading_text(uint32_t invoice) {
    invoices_answered_files answered = vfb_done(VIEW_FILES_TOOL_SUBMIT_READING, invoice, INVOICES_RESULT_UNCHANGED);
    return vfb_ok(&answered);
}

static void t_stored_counts_past_the_tables_are_read_as_the_tables(ctest_t *test) {
    invoices_answered_files answered = vfb_waiting(false, 0);
    CHECK(test, opened());
    vfb_invoices()->n_records = UINT32_MAX;
    vfb_invoices()->n_ibans = UINT32_MAX;
    vfb_invoices()->text_used = UINT32_MAX;
    vfb_ledger()->n_entries = UINT32_MAX;
    vfb_bank()->n_requests = UINT32_MAX;
    vfb_venue()->people.n_people = UINT32_MAX;
    CHECK(test, strcmp(vfb_ok(&answered), "(error)") != 0);
    CHECK_EQ_STR(test, vfb_line(0), "No files waiting to be read.");
    CHECK(test, vfb_has("Warning: the invoice list is nearly full: room for 0 more files, 0 IBANs and 0 bytes of text.\n"));
    CHECK(test, vfb_text_bytes() <= BUDGET);
}

static void t_a_full_table_of_waiting_files_is_cut_and_counted(ctest_t *test) {
    invoices_answered_files answered = vfb_waiting(false, 0);
    CHECK(test, opened() && vfb_fillers(300));
    vfb_invoices()->n_records = UINT32_MAX;
    CHECK(test, strcmp(vfb_ok(&answered), "(error)") != 0);
    CHECK(test, vfb_text_bytes() <= BUDGET);
    CHECK(test, vfb_has("more files not shown; call again with offset "));
}

static void t_days_at_the_limits_are_clamped_and_never_overflow(ctest_t *test) {
    const int32_t days[4] = {INT32_MIN, INT32_MAX, -1, 84006};
    CHECK(test, opened() && vfb_invoice(1, "204123454", "2026-11-20", 1000) == 1);
    for (size_t index = 0; index < 4u; index++) {
        vfb_record(1)->issued_day = days[index];
        vfb_record(1)->due_day = days[3u - index];
        vfb_record(1)->tax_day = days[index];
        CHECK(test, reading_text(1)[0] == 'A');
        CHECK(test, vfb_text_bytes() > 0);
        CHECK(test, vfb_text_bytes() <= BUDGET);
    }
}

static void t_the_largest_and_smallest_days_print_at_the_ends(ctest_t *test) {
    CHECK(test, opened() && vfb_invoice(1, "204123454", "2026-11-20", 1000) == 1);
    vfb_record(1)->issued_day = INT32_MAX;
    vfb_record(1)->due_day = 0;
    CHECK(test, reading_text(1)[0] == 'A' && vfb_has("| 2199-12-31 | "));
    vfb_record(1)->due_day = INT32_MIN;
    CHECK(test, reading_text(1)[0] == 'A' && vfb_has("| due 1970-01-01"));
}

static void t_amounts_at_the_limits_are_printed_exactly(ctest_t *test) {
    CHECK(test, opened() && vfb_invoice(1, "204123454", "2026-11-20", 1) == 1);
    vfb_record(1)->gross_cents = INT32_MIN;
    vfb_record(1)->net_cents = INT32_MAX;
    vfb_record(1)->vat_cents = INT32_MAX;
    CHECK(test, reading_text(1)[0] == 'A');
    CHECK(test, vfb_has("Check: net 21474836.47 EUR + VAT 21474836.47 EUR is 42949672.94 EUR, not the gross -21474836.48 EUR.\n"));
}

static void t_times_at_the_limits_are_clamped(ctest_t *test) {
    invoices_answered_files answered = vfb_waiting(false, 0);
    CHECK(test, opened() && vfb_filler(1) == 1);
    vfb_record(1)->seen_utc = INT64_MIN;
    CHECK(test, vfb_ok(&answered)[0] == '1' && vfb_has(" | found 1970-01-01 02:00 | "));
    vfb_record(1)->seen_utc = INT64_MAX;
    CHECK(test, vfb_ok(&answered)[0] == '1' && vfb_has(" | found 2199-12-31 "));
    vfb_set_time_us(INT64_MAX);
    CHECK(test, vfb_ok(&answered)[0] == '1');
}

static void t_text_references_past_the_pool_read_as_empty(ctest_t *test) {
    money_invoices_record *record;
    CHECK(test, opened() && vfb_invoice(1, "204123454", "2026-11-20", 1000) == 1);
    record = vfb_record(1);
    record->text[MONEY_INVOICES_SLOT_SUPPLIER] = (money_invoices_text){.offset = UINT32_MAX, .length = 10, .capacity = 10};
    record->text[MONEY_INVOICES_SLOT_NUMBER] = (money_invoices_text){.offset = MONEY_INVOICES_POOL_BYTES - 4u, .length = 100, .capacity = 100};
    CHECK(test, reading_text(1)[0] == 'A');
    CHECK(test, vfb_has("| (supplier not read) | ") && vfb_has(" | no none | "));
    record->text_missing = 0xFF;
    CHECK(test, reading_text(1)[0] == 'A');
    CHECK(test, vfb_has("| (incomplete) | EIK 204123454 | no (incomplete) | "));
    CHECK(test, vfb_has("Check: supplier_name, supplier_vat_number, iban, invoice_number, path, drive_file_id, reader_note, note "
                        "not recorded completely; send the same call again.\n"));
}

static void t_stored_enumerations_outside_their_names_are_printed_safely(ctest_t *test) {
    money_invoices_record *record;
    CHECK(test, opened() && vfb_invoice(1, "204123454", "2026-11-20", 1000) == 1);
    record = vfb_record(1);
    record->mime = 255;
    record->method = 255;
    record->kind = 255;
    record->currency = 999;
    record->flags = 255;
    CHECK(test, reading_text(1)[0] == 'A');
    CHECK(test, vfb_has(" | 10.00 999 | ") && vfb_has(" | method not printed | "));
    record->reader_state = 99;
    record->verdict = 99;
    vfb_record(1)->mime = 255;
    CHECK(test, strcmp(reading_text(1), "(error)") != 0 && vfb_has("| unknown | "));
}

static void t_stored_references_outside_their_tables_are_dead_links(ctest_t *test) {
    money_invoices_record *record;
    CHECK(test, opened() && vfb_invoice(1, "204123454", "2026-11-20", 1000) == 1);
    record = vfb_record(1);
    record->paid_by = INVOICES_PAID_BY_LEDGER;
    record->paid_ref = UINT32_MAX;
    CHECK(test, reading_text(1)[0] == 'A' && vfb_has(" | unpaid; cash entry 4294967295 was voided\n"));
    record->paid_by = INVOICES_PAID_BY_REQUEST;
    CHECK(test, reading_text(1)[0] == 'A' && vfb_has(" | unpaid; request 4294967295 was cancelled\n"));
    record->paid_by = 99;
    CHECK(test, reading_text(1)[0] == 'A' && vfb_has(" | unpaid\n"));
}

static void t_a_stored_person_outside_the_table_is_named_by_number(ctest_t *test) {
    invoices_answered_files answered = vfb_refused(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_REJECT_ALREADY_READ);
    CHECK(test, opened() && vfb_filler(1) == 1 && vfb_mark(1, VFB_ANA, "x"));
    vfb_record(1)->decided_by = UINT32_MAX;
    CHECK(test, strcmp(vfb_error(&answered), "(not an error)") != 0);
    CHECK(test, vfb_has("(not an invoice, marked by person 4294967295 2026-12-01 10:00: x)"));
    vfb_record(1)->decided_utc = INT64_MIN;
    CHECK(test, strcmp(vfb_error(&answered), "(not an error)") != 0 && vfb_has("marked by person 4294967295 1970-01-01 02:00: x)"));
}

CTEST_SUITE("view_files_stored",
            {"stored_counts_past_the_tables_are_read_as_the_tables", t_stored_counts_past_the_tables_are_read_as_the_tables},
            {"a_full_table_of_waiting_files_is_cut_and_counted", t_a_full_table_of_waiting_files_is_cut_and_counted},
            {"days_at_the_limits_are_clamped_and_never_overflow", t_days_at_the_limits_are_clamped_and_never_overflow},
            {"the_largest_and_smallest_days_print_at_the_ends", t_the_largest_and_smallest_days_print_at_the_ends},
            {"amounts_at_the_limits_are_printed_exactly", t_amounts_at_the_limits_are_printed_exactly},
            {"times_at_the_limits_are_clamped", t_times_at_the_limits_are_clamped},
            {"text_references_past_the_pool_read_as_empty", t_text_references_past_the_pool_read_as_empty},
            {"stored_enumerations_outside_their_names_are_printed_safely",
             t_stored_enumerations_outside_their_names_are_printed_safely},
            {"stored_references_outside_their_tables_are_dead_links", t_stored_references_outside_their_tables_are_dead_links},
            {"a_stored_person_outside_the_table_is_named_by_number", t_a_stored_person_outside_the_table_is_named_by_number})
