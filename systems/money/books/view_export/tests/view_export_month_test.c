#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_export/tests/view_export_world.h"

static void t_the_manifest_example_is_exact(ctest_t *test) {
    CHECK(test, world_november());
    CHECK_EQ_STR(test, world_part(BOOKS_PART_MANIFEST, 0), world_manifest);
}

static void t_files_name_every_source_file(ctest_t *test) {
    const char *text;
    CHECK(test, world_november());
    text = world_part(BOOKS_PART_FILES, 0);
    CHECK_EQ_U64(test, export_rows(text), 6);
    CHECK_EQ_STR(test, export_row(text, 0), "part;file_id;drive_id;source_path;target_name");
    CHECK_EQ_STR(test, export_row(text, 1), "bank;1201;drive-1201;scans/scan-1201;01-bank/pay-old-2026-11-s13.pdf");
    CHECK_EQ_STR(test, export_row(text, 2), "bank;1202;drive-1202;scans/scan-1202;01-bank/wallet-eur-2026-11-s14.pdf");
    CHECK_EQ_STR(test, export_row(text, 3), "fiscal;1402;drive-1402;scans/scan-1402;02-fiscal/bar-1-payments-2026-11.pdf");
    CHECK_EQ_STR(test, export_row(text, 4), "fiscal;1403;drive-1403;scans/scan-1403;02-fiscal/bar-1-vat-2026-11.pdf");
    CHECK_EQ_STR(test, export_row(text, 5),
                 "purchases;1545;drive-invoice;scans/invoice.pdf;03-purchases/2026-11-10-204000028-F-142.pdf");
}

static void t_the_fiscal_example_is_exact(ctest_t *test) {
    CHECK(test, world_november());
    CHECK_EQ_STR(test, world_part(BOOKS_PART_FISCAL, 0), world_fiscal);
}

static void t_a_purchase_row_has_every_column(ctest_t *test) {
    const char *text;
    CHECK(test, world_november());
    text = world_part(BOOKS_PART_PURCHASES, 0);
    CHECK_EQ_U64(test, export_rows(text), 2);
    CHECK_EQ_STR(test, export_row(text, 0), "invoice_id;target_name;number;issue_date;tax_date;due_date;supplier;eik;"
                                            "vat_number;kind;net;vat;gross;currency;gross_eur;paid_by;paid_ref;class");
    CHECK_EQ_STR(test, export_row(text, 1),
                 "1545;03-purchases/2026-11-10-204000028-F-142.pdf;F-142;2026-11-10;;2026-11-24;Example Foods Ltd;"
                 "204000028;;invoice;103.50;20.70;124.20;EUR;124.20;;;");
}

static bool world_more(void) {
    static monthend_mark_row till = {.item = BOOKS_ITEM_FISCAL, .subject = 3, .report = BOOKS_REPORT_VAT, .person = EXPORT_PERSON,
                                     .note = "Till broken"};
    static monthend_mark_row unused = {.item = BOOKS_ITEM_STATEMENTS, .subject = 4, .note = "No account yet"};
    export_device_seed spare = {.label = "till-1", .from = "2026-01-01"};
    if (!world_november()) return false;
    export_book()->statements[12].source_file = 1201;
    export_book()->statements[13].void_reason = 1;
    (void)export_statement(1, "2026-11-15", 50000, 0);
    export_book()->accounts[export_account("spare", EXPORT_EUR, NULL) - 1u].opened_day = export_day("2026-12-01");
    (void)export_account("", EXPORT_BGN, NULL);
    (void)export_device(&spare);
    spare.from = "2026-12-05";
    (void)export_device(&spare);
    till.decided_utc = unused.decided_utc = export_utc("2026-12-06", 36000);
    export_waive("2026-11-01", &till);
    export_waive("2026-11-01", &unused);
    export_waive("2026-11-01", &unused);
    export_months()->marks[export_months()->n_marks - 1u].action = BOOKS_MARK_CONFIRM;
    return true;
}

static void t_the_manifest_lists_accounts_devices_and_waivers(ctest_t *test) {
    const char *text;
    CHECK(test, world_more());
    text = world_part(BOOKS_PART_MANIFEST, 0);
    CHECK_EQ_U64(test, export_rows(text), 19);
    CHECK_EQ_STR(test, export_row(text, 3), "Part files: 5 files.");
    CHECK_EQ_STR(test, export_row(text, 8),
                 "Account 1 pay-old | EUR | IBAN LT123500010001234567 | statements 13, 15 | closing 0.00 EUR on 2026-11-30");
    CHECK_EQ_STR(test, export_row(text, 9), "Account 2 wallet-eur | EUR | IBAN BG18XMPL91550123456789 | statements none | no closing");
    CHECK_EQ_STR(test, export_row(text, 10), "Account 4 account 4 | BGN | IBAN none | statements none | no closing");
    CHECK_EQ_STR(test, export_row(text, 13), "Device 3 till-1 | other | other | not mirrored | payments missing, vat waived");
    CHECK_EQ_STR(test, export_row(text, 15), "Waived: fiscal for till-1 (vat report) by Ana Petrova on 2026-12-06: Till broken.");
    CHECK_EQ_STR(test, export_row(text, 16), "Waived: statements for account 4 by nobody on 2026-12-06: No account yet.");
}

static void t_files_skip_void_statements_and_name_sources(ctest_t *test) {
    const char *text;
    CHECK(test, world_more());
    text = world_part(BOOKS_PART_FILES, 0);
    CHECK_EQ_U64(test, export_rows(text), 6);
    CHECK_EQ_STR(test, export_row(text, 1), "bank;1201;drive-1201;scans/scan-1201;01-bank/pay-old-2026-11-s13.pdf");
    CHECK_EQ_STR(test, export_row(text, 2), "bank;1201;drive-1201;scans/scan-1201;01-bank/pay-old-2026-11-s13-source.pdf");
    CHECK_EQ_STR(test, export_row(text, 3), "fiscal;1402;drive-1402;scans/scan-1402;02-fiscal/bar-1-payments-2026-11.pdf");
}

static void t_aligned_lines_follow_the_column(ctest_t *test) {
    CHECK(test, world_november());
    for (uint8_t part = BOOKS_PART_MANIFEST; part <= BOOKS_PART_CASH; part++) {
        const char *text = world_part(part, 0);
        CHECK(test, strstr(text, "  ") == NULL);
        CHECK(test, strstr(text, "\n ") == NULL && text[0] != ' ');
    }
}

CTEST_SUITE("view_export_month", {"the_manifest_example_is_exact", t_the_manifest_example_is_exact},
            {"files_name_every_source_file", t_files_name_every_source_file},
            {"the_fiscal_example_is_exact", t_the_fiscal_example_is_exact},
            {"a_purchase_row_has_every_column", t_a_purchase_row_has_every_column},
            {"the_manifest_lists_accounts_devices_and_waivers", t_the_manifest_lists_accounts_devices_and_waivers},
            {"files_skip_void_statements_and_name_sources", t_files_skip_void_statements_and_name_sources},
            {"aligned_lines_follow_the_column", t_aligned_lines_follow_the_column})
