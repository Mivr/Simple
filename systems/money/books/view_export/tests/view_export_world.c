#include "systems/money/books/view_export/tests/view_export_world.h"

#include <string.h>

enum { SCAN_FIRST = 1201, REPORT_FILE = 1402, INVOICE = 1545, EARLIER_STATEMENTS = 12, BAR_POS = 2 };

const char world_manifest[] =
    "Package 2026-11\n"
    "Closed 2026-12-09 18:40 by Ana Petrova (close 1).\n"
    "Figures: bank net 329.58 EUR; cash net 812.50 EUR; invoices 10840.20 EUR; receipts 25930.10 EUR; fiscal 25930.10 "
    "EUR.\n"
    "Part files: 5 files.\n"
    "Part bank_lines: 0 lines, in 0.00 EUR, out 0.00 EUR, all matched.\n"
    "Part fiscal: 4 rows.\n"
    "Part purchases: 1 invoice, gross 124.20 EUR.\n"
    "Part cash: 0 entries, 0 counts, cash without documents 0.00 EUR.\n"
    "Account 1 pay-old | EUR | IBAN LT123500010001234567 | statements 13 | closing 0.00 EUR on 2026-11-30\n"
    "Account 2 wallet-eur | EUR | IBAN BG18XMPL91550123456789 | statements 14 | closing 3120.55 EUR on 2026-11-30\n"
    "Device 1 bar-1 | daisy | bar | pos 2 | payments printed (file 1402, checked), vat printed (file 1403, checked)\n"
    "Device 2 door-1 | datecs | door | not mirrored | payments Z sum Z 191-220 (30), vat Z sum Z 191-220 (30)\n"
    "Waived: shifts by Ana Petrova on 2026-12-06: Nights of door-1 checked by hand.\n"
    "In transit: none.\n"
    "Staff schedule and hours: labour export.\n";

const char world_fiscal[] =
    "register;device;vendor;serial;kind;source;currency;first_z;last_z;z_count;group_a;group_b;group_v;group_g;rate_a;"
    "rate_b;rate_v;rate_g;vat;cash;card;other;total;storno;receipts_cash;receipts_card;receipts_other;receipts_tips;"
    "receipts_refunds\n"
    "bar;bar-1;daisy;XB000101;payments;printed;EUR;0;0;0;;;;;;;;;;5000.00;8000.00;0.00;13000.00;0.00;5000.00;8000.00;"
    "0.00;0.00;0.00\n"
    "bar;bar-1;daisy;XB000101;vat;printed;EUR;0;0;0;0.00;13000.00;0.00;0.00;0.00;20.00;0.00;0.00;2166.67;;;;;;5000.00;"
    "8000.00;0.00;0.00;0.00\n"
    "door;door-1;datecs;XD000201;payments;zsum;EUR;191;220;30;;;;;;;;;;12930.10;0.00;0.00;12930.10;0.00;;;;;\n"
    "door;door-1;datecs;XD000201;vat;zsum;EUR;191;220;30;0.00;12930.10;0.00;0.00;0.00;20.00;0.00;0.00;2155.02;;;;;;;;;"
    ";\n";

uint8_t world_line_kind(const char *name) {
    uint8_t kind = 0;
    (void)bankbook_kind_from_name(core_str_from_cstr(name), &kind);
    return kind;
}

uint8_t world_ledger_kind(const char *name) {
    uint8_t kind = 0;
    (void)money_ledger_shared_kind_from_name(core_str_from_cstr(name), &kind);
    return kind;
}

uint8_t world_category(const char *name) {
    uint8_t category = 0;
    (void)money_ledger_shared_category_from_name(core_str_from_cstr(name), &category);
    return category;
}

static void scan_file(uint32_t file) {
    char drive[16] = "drive-";
    char path[24] = "scans/scan-";
    export_invoice_seed seed = {.drive_id = drive, .path = path, .mime = 1};
    uint32_t value = file;
    for (size_t place = 4; place-- > 0; value /= 10u) drive[6u + place] = path[11u + place] = (char)('0' + value % 10u);
    export_invoices()->n_records = file - 1u;
    (void)export_invoice(&seed);
    export_invoices()->records[file - 1u].verdict = 0;
}

static void accounts(void) {
    uint8_t old = export_account("pay-old", EXPORT_EUR, "LT123500010001234567");
    uint8_t wallet = export_account("wallet-eur", EXPORT_EUR, "BG18XMPL91550123456789");
    static const char *const ends[] = {"2026-05-31", "2026-06-30", "2026-07-31", "2026-08-31", "2026-09-30", "2026-10-31"};
    for (size_t place = 0; place < EARLIER_STATEMENTS; place++) {
        (void)export_statement(place % 2u == 0u ? old : wallet, ends[place / 2u], 0, 0);
    }
    (void)export_statement(old, "2026-11-30", 0, SCAN_FIRST);
    (void)export_statement(wallet, "2026-11-30", 312055, SCAN_FIRST + 1u);
    scan_file(SCAN_FIRST);
    scan_file(SCAN_FIRST + 1u);
}

static books_fiscal_report_set report_of(uint8_t device, uint8_t kind, uint8_t source, uint32_t file) {
    books_fiscal_report_set report;
    memset(&report, 0, sizeof report);
    report.device = device;
    report.kind = kind;
    report.source = source;
    report.file = file;
    report.currency = EXPORT_EUR;
    report.month_day = export_day("2026-11-01");
    report.flags = source == BOOKS_REPORT_PRINTED ? BOOKS_REPORT_CHECKED : 0u;
    if (source == BOOKS_REPORT_ZSUM) report = (books_fiscal_report_set){.device = device, .kind = kind, .source = source,
        .currency = EXPORT_EUR, .month_day = report.month_day, .first_z = 191, .last_z = 220, .z_count = 30};
    return report;
}

static void bar_reports(uint8_t bar) {
    books_fiscal_report_set payments = report_of(bar, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, REPORT_FILE);
    books_fiscal_report_set vat = report_of(bar, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED, REPORT_FILE + 1u);
    payments.amounts[0] = 500000;
    payments.amounts[1] = 800000;
    payments.amounts[3] = 1300000;
    vat.amounts[1] = 1300000;
    vat.rates[1] = 2000;
    vat.amounts[4] = 216667;
    export_report(&payments);
    export_report(&vat);
    scan_file(REPORT_FILE);
    scan_file(REPORT_FILE + 1u);
}

static void door_reports(uint8_t door) {
    books_fiscal_report_set payments = report_of(door, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_ZSUM, 0);
    books_fiscal_report_set vat = report_of(door, BOOKS_REPORT_VAT, BOOKS_REPORT_ZSUM, 0);
    payments.amounts[0] = 1293010;
    payments.amounts[3] = 1293010;
    vat.amounts[1] = 1293010;
    vat.rates[1] = 2000;
    vat.amounts[4] = 215502;
    export_report(&payments);
    export_report(&vat);
}

static bool devices(void) {
    export_device_seed bar = {.label = "bar-1", .serial = "XB000101", .from = "2026-06-01", .vendor = BOOKS_VENDOR_DAISY,
                              .register_kind = BOOKS_REGISTER_BAR, .mirror = BOOKS_MIRROR_POS, .pos_register = BAR_POS};
    export_device_seed door = {.label = "door-1", .serial = "XD000201", .from = "2026-02-01", .vendor = BOOKS_VENDOR_DATECS,
                               .register_kind = BOOKS_REGISTER_DOOR, .mirror = BOOKS_MIRROR_NONE};
    bar_reports(export_device(&bar));
    door_reports(export_device(&door));
    return export_receipt("2026-11-14", BOOKS_REGISTER_BAR, 500000, 800000);
}

static void purchase(void) {
    export_invoice_seed seed = {.issued = "2026-11-10", .due = "2026-11-24", .eik = "204000028", .number = "F-142",
                                .supplier = "Example Foods Ltd", .path = "scans/invoice.pdf", .drive_id = "drive-invoice",
                                .net_cents = 10350, .vat_cents = 2070, .gross_cents = 12420, .currency = EXPORT_EUR,
                                .kind = INVOICES_KIND_INVOICE, .mime = 1};
    export_invoices()->n_records = INVOICE - 1u;
    (void)export_invoice(&seed);
}

bool world_november(void) {
    static books_month_figures figures = {.bank_net_cents = 32958, .cash_net_cents = 81250, .invoices_euro_cents = 1084020,
                                   .receipts_cents = 2593010, .fiscal_cents = 2593010};
    static monthend_mark_row shifts = {.item = BOOKS_ITEM_SHIFTS, .person = EXPORT_PERSON,
                                       .note = "Nights of door-1 checked by hand"};
    shifts.decided_utc = export_utc("2026-12-06", 36000);
    if (!export_open()) return false;
    export_person(EXPORT_PERSON, "Ana Petrova");
    accounts();
    export_closed("2026-11-01", export_utc("2026-12-09", 18 * 3600 + 40 * 60), &figures);
    export_waive("2026-11-01", &shifts);
    if (!devices()) return false;
    purchase();
    return true;
}

const char *world_part(uint8_t part, uint32_t offset) {
    books_answered answered = export_read("2026-11-01", part, offset);
    return export_says(&answered);
}
