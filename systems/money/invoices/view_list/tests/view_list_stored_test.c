#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_list/tests/view_list_bench.h"

enum { BUDGET = 24000 };

static bool opened(void) {
    if (!vlb_reset() || !vlb_seed_people()) return false;
    vlb_set_now(vlb_local("2026-12-01", 10, 0));
    return true;
}

static const char *get_text(uint32_t invoice) {
    invoices_answered_list answered = vlb_get_invoice(invoice);
    return vlb_ok(&answered);
}

static void t_stored_counts_past_the_tables_are_read_as_the_tables(ctest_t *test) {
    invoices_answered_list answered = vlb_list(INVOICES_LIST_ALL, NULL, NULL, 0);
    CHECK(test, opened());
    vlb_invoices()->n_records = UINT32_MAX;
    vlb_invoices()->n_ibans = UINT32_MAX;
    vlb_invoices()->text_used = UINT32_MAX;
    vlb_ledger()->n_entries = UINT32_MAX;
    vlb_bank()->n_requests = UINT32_MAX;
    vlb_venue()->people.n_people = UINT32_MAX;
    CHECK(test, strcmp(vlb_listed(&answered, ""), "(error)") != 0);
    CHECK_EQ_STR(test, vlb_line(0), "8192 files.");
    CHECK(test, vlb_text_bytes() <= BUDGET && vlb_has("more files not shown; call again with offset "));
    CHECK(test, vlb_has("Warning: the invoice list is nearly full: room for 0 more files, 0 IBANs and 0 bytes of text.\n"));
    CHECK(test, (get_text(8192) != NULL && vlb_starts("Invoice 8192: unknown.\n")));
}

static void t_a_group_table_holds_512_groups_and_sums_the_rest(ctest_t *test) {
    invoices_answered_list answered = vlb_list(INVOICES_LIST_UNPAID, NULL, NULL, 0);
    char eik[16];
    CHECK(test, opened());
    for (uint32_t number = 1; number <= 520u; number++) {
        (void)snprintf(eik, sizeof eik, "2041%05u", (unsigned)number);
        CHECK(test, vlb_invoice(number, eik, "2026-11-02", 1000) == number);
    }
    CHECK(test, strcmp(vlb_listed(&answered, ""), "(error)") != 0);
    CHECK(test, vlb_has("To pay, by supplier and IBAN (512 groups):\n"));
    CHECK(test, vlb_has("\n482 more groups not shown.\nTotal unpaid: 5200.00 EUR in 520 invoices.\n"));
}

static void t_amounts_at_the_limits_are_printed_exactly(ctest_t *test) {
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-20", 1) == 1);
    vlb_record(1)->gross_cents = INT32_MIN;
    vlb_record(1)->net_cents = INT32_MAX;
    vlb_record(1)->vat_cents = INT32_MAX;
    get_text(1);
    CHECK(test, vlb_has("\ngross: -21474836.48 EUR (confidence 0%)") == false);
    CHECK(test, vlb_has("\ngross: -21474836.48 EUR\n"));
    CHECK(test, vlb_has("\nnet: 21474836.47 EUR\n"));
    CHECK(test, vlb_has("Check: net 21474836.47 EUR + VAT 21474836.47 EUR is 42949672.94 EUR, not the gross -21474836.48 EUR.\n"));
}

static void clamp_round(ctest_t *test, size_t index) {
    const int32_t days[4] = {INT32_MIN, INT32_MAX, -1, 84006};
    vlb_record(1)->issued_day = days[index];
    vlb_record(1)->due_day = days[3u - index];
    vlb_record(1)->tax_day = days[index];
    CHECK(test, (get_text(1) != NULL && vlb_starts("Invoice 1: read;")));
    CHECK(test, vlb_text_bytes() > 0 && vlb_text_bytes() <= BUDGET);
}

static void t_days_at_the_limits_are_clamped_and_never_overflow(ctest_t *test) {
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-20", 1000) == 1);
    for (size_t index = 0; index < 4u; index++) clamp_round(test, index);
    vlb_record(1)->issued_day = INT32_MAX;
    vlb_record(1)->due_day = 0;
    CHECK(test, (get_text(1) != NULL && vlb_starts("Invoice 1: read; unpaid, due 2199-12-31 (none printed).")));
    vlb_record(1)->due_day = INT32_MIN;
    CHECK(test, strstr(get_text(1), "due 1970-01-01") != NULL);
}

static void t_times_at_the_limits_are_clamped(ctest_t *test) {
    CHECK(test, opened() && vlb_filler(1) == 1);
    vlb_record(1)->seen_utc = INT64_MIN;
    vlb_record(1)->modified_utc = INT64_MAX;
    get_text(1);
    CHECK(test, vlb_has("| modified 2199-12-31 ") && vlb_has(" | found 1970-01-01 02:00\n"));
    vlb_record(1)->seen_utc = INT64_MAX;
    get_text(1);
    CHECK(test, vlb_has(" | found 2199-12-31 "));
    vlb_set_time_us(INT64_MAX);
    CHECK(test, (get_text(1) != NULL && vlb_starts("Invoice 1: waiting to be read.\n")));
}

static void t_text_references_past_the_pool_read_as_empty(ctest_t *test) {
    money_invoices_record *record;
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-20", 1000) == 1);
    record = vlb_record(1);
    record->text[MONEY_INVOICES_SLOT_SUPPLIER] = (money_invoices_text){.offset = UINT32_MAX, .length = 10, .capacity = 10};
    record->text[MONEY_INVOICES_SLOT_NUMBER] = (money_invoices_text){.offset = MONEY_INVOICES_POOL_BYTES - 4u, .length = 100, .capacity = 100};
    record->text[MONEY_INVOICES_SLOT_READER_NOTE] = (money_invoices_text){.offset = UINT32_MAX - 1u, .length = UINT16_MAX, .capacity = 1};
    get_text(1);
    CHECK(test, vlb_has("\nsupplier_name: not read\n") && vlb_has("\ninvoice_number: not read\n"));
    CHECK(test, !vlb_has("Reader note:"));
    record->text_missing = 0xFF;
    get_text(1);
    CHECK(test, vlb_has("\nsupplier_name: (incomplete)\n") && vlb_has("\nReader note: (incomplete)\n"));
    CHECK(test, vlb_has("Check: supplier_name, supplier_vat_number, iban, invoice_number, path, drive_file_id, reader_note, note "
                        "not recorded completely; send the same call again.\n"));
}

static void t_stored_enumerations_outside_their_names_are_printed_safely(ctest_t *test) {
    money_invoices_record *record;
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-20", 1000) == 1);
    record = vlb_record(1);
    record->mime = 255;
    record->method = 255;
    record->kind = 255;
    record->currency = 999;
    record->flags = 255;
    get_text(1);
    CHECK(test, vlb_has("| 10.00 999 |") == false);
    CHECK(test, vlb_has("\npayment_method: not read\n") && vlb_has("\ndocument_kind: not read\n") && vlb_has("\ncurrency: 999\n"));
    record->reader_state = 99;
    record->verdict = 99;
    CHECK(test, (get_text(1) != NULL && vlb_starts("Invoice 1: unknown.\n")));
}

static void t_stored_references_outside_their_tables_are_dead_links(ctest_t *test) {
    money_invoices_record *record;
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-20", 1000) == 1);
    record = vlb_record(1);
    record->paid_by = INVOICES_PAID_BY_LEDGER;
    record->paid_ref = UINT32_MAX;
    CHECK(test, strstr(get_text(1), "Invoice 1: read; unpaid; cash entry 4294967295 was voided,") != NULL);
    CHECK(test, vlb_has("\nCash entry 4294967295: not in the cash ledger.\n"));
    record->paid_by = INVOICES_PAID_BY_REQUEST;
    CHECK(test, strstr(get_text(1), "Invoice 1: read; unpaid; request 4294967295 was cancelled,") != NULL);
    CHECK(test, vlb_has("\nPayment request 4294967295: unknown.\n"));
    record->paid_by = 99;
    CHECK(test, strstr(get_text(1), "Invoice 1: read; unpaid,") != NULL);
}

static void t_a_stored_person_and_marker_outside_the_table_are_named_by_number(ctest_t *test) {
    CHECK(test, opened() && vlb_filler(1) == 1 && vlb_mark(1, VLB_ANA, "x"));
    vlb_record(1)->decided_by = UINT32_MAX;
    CHECK(test, (get_text(1) != NULL && vlb_starts("Invoice 1: not an invoice, marked by person 4294967295 2026-12-01 10:00: x.\n")));
    vlb_record(1)->decided_utc = INT64_MIN;
    CHECK(test, strstr(get_text(1), "marked by person 4294967295 1970-01-01 02:00: x.\n") != NULL);
}

static void t_cash_candidates_stop_at_the_ledger_table(ctest_t *test) {
    vlb_reading reading;
    CHECK(test, opened() && vlb_filler(1) == 1);
    reading = vlb_reading_of(1, "204123454", "2026-11-20", 4530);
    reading.method = INVOICES_METHOD_CASH;
    CHECK(test, vlb_read(&reading));
    vlb_ledger()->n_entries = UINT32_MAX;
    CHECK(test, strstr(get_text(1), "\nNo cash entry of 45.30 EUR found near the invoice date.\n") != NULL);
}

CTEST_SUITE("view_list_stored",
            {"stored_counts_past_the_tables_are_read_as_the_tables", t_stored_counts_past_the_tables_are_read_as_the_tables},
            {"a_group_table_holds_512_groups_and_sums_the_rest", t_a_group_table_holds_512_groups_and_sums_the_rest},
            {"amounts_at_the_limits_are_printed_exactly", t_amounts_at_the_limits_are_printed_exactly},
            {"days_at_the_limits_are_clamped_and_never_overflow", t_days_at_the_limits_are_clamped_and_never_overflow},
            {"times_at_the_limits_are_clamped", t_times_at_the_limits_are_clamped},
            {"text_references_past_the_pool_read_as_empty", t_text_references_past_the_pool_read_as_empty},
            {"stored_enumerations_outside_their_names_are_printed_safely",
             t_stored_enumerations_outside_their_names_are_printed_safely},
            {"stored_references_outside_their_tables_are_dead_links", t_stored_references_outside_their_tables_are_dead_links},
            {"a_stored_person_outside_the_table_is_named_by_number", t_a_stored_person_and_marker_outside_the_table_are_named_by_number},
            {"cash_candidates_stop_at_the_ledger_table", t_cash_candidates_stop_at_the_ledger_table})
