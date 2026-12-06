#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_export/tests/view_export_world.h"

static uint32_t bought(const char *issued, uint8_t kind, int32_t gross, uint16_t currency) {
    export_invoice_seed seed = {.issued = issued, .eik = "175000011", .number = "F/12 3-x", .supplier = "Example Bar Supply",
                                .vat_no = "BG175000011", .path = "inbox/Bill.PDF", .net_cents = gross, .gross_cents = gross,
                                .currency = currency, .kind = kind, .mime = 3};
    return export_invoice(&seed);
}

static bool purchases_month(void) {
    uint32_t line, match;
    export_line_seed seed = {.account = 1, .kind = world_line_kind("transfer_out"), .rows = 1, .booked = "2026-11-20",
                             .amount_cents = -10000, .balance_cents = BANKBOOK_NO_BALANCE};
    if (!export_open() || export_account("bank-main", EXPORT_EUR, NULL) != 1) return false;
    export_closed("2026-11-01", export_utc("2026-12-09", 64800), NULL);
    line = export_line(&seed);
    match = export_match("2026-11-01", RECON_MATCH_BALANCED);
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_LINE, .ref = line});
    export_member(match, &(recon_member){.kind = BOOKS_MEMBER_INVOICE, .ref = bought("2026-11-02", INVOICES_KIND_INVOICE, 19558, EXPORT_BGN)});
    export_invoices()->records[bought("2026-11-03", INVOICES_KIND_CREDIT_NOTE, 2500, EXPORT_EUR) - 1u].paid_by = INVOICES_PAID_BY_REQUEST;
    export_invoices()->records[0].paid_by = INVOICES_PAID_ELSEWHERE;
    export_invoices()->records[1].paid_ref = 7;
    (void)bought("2026-11-04", INVOICES_KIND_PROFORMA, 900, EXPORT_EUR);
    (void)bought("2026-10-30", INVOICES_KIND_INVOICE, 900, EXPORT_EUR);
    export_invoices()->records[bought("2026-10-31", INVOICES_KIND_DEBIT_NOTE, 100, EXPORT_EUR) - 1u].tax_day =
        export_day("2026-11-01");
    export_class("175000011", BOOKS_CLASS_STOCK);
    return true;
}

static void t_purchases_follow_the_payment_and_the_class(ctest_t *test) {
    const char *text;
    CHECK(test, purchases_month());
    text = world_part(BOOKS_PART_PURCHASES, 0);
    CHECK_EQ_U64(test, export_rows(text), 4);
    CHECK_EQ_STR(test, export_row(text, 1),
                 "1;03-purchases/2026-11-02-175000011-F123-x.pdf;F/12 3-x;2026-11-02;;;Example Bar Supply;175000011;"
                 "BG175000011;invoice;195.58;0.00;195.58;BGN;100.00;bank;1;stock");
    CHECK_EQ_STR(test, export_row(text, 2),
                 "2;03-purchases/2026-11-03-175000011-F123-x.pdf;F/12 3-x;2026-11-03;;;Example Bar Supply;175000011;"
                 "BG175000011;credit_note;25.00;0.00;25.00;EUR;-25.00;request;7;stock");
    CHECK_EQ_STR(test, export_row(text, 3),
                 "5;03-purchases/2026-10-31-175000011-F123-x.pdf;F/12 3-x;2026-10-31;2026-11-01;;Example Bar Supply;"
                 "175000011;BG175000011;debit_note;1.00;0.00;1.00;EUR;1.00;;;stock");
}

static void t_the_manifest_sums_the_purchases(ctest_t *test) {
    CHECK(test, purchases_month());
    CHECK_EQ_STR(test, export_row(world_part(BOOKS_PART_MANIFEST, 0), 6), "Part purchases: 3 invoices, gross 76.00 EUR.");
}

static void t_a_path_without_extension_uses_the_file_type(ctest_t *test) {
    money_invoices_record *record;
    CHECK(test, purchases_month());
    record = &export_invoices()->records[0];
    export_invoices()->pool[record->text[MONEY_INVOICES_SLOT_PATH].offset + 10u] = '_';
    CHECK(test, strstr(export_row(world_part(BOOKS_PART_FILES, 0), 1), "-F123-x.xlsx") != NULL);
    record->mime = 9;
    CHECK(test, strstr(export_row(world_part(BOOKS_PART_FILES, 0), 1), "-F123-x.bin") != NULL);
}

CTEST_SUITE("view_export_purchases",
            {"purchases_follow_the_payment_and_the_class", t_purchases_follow_the_payment_and_the_class},
            {"the_manifest_sums_the_purchases", t_the_manifest_sums_the_purchases},
            {"a_path_without_extension_uses_the_file_type", t_a_path_without_extension_uses_the_file_type})
