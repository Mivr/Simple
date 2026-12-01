#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"

enum { FEE_LINES = 158, CASH_MATCHES = 80 };

static const char fiscal_part[] =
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

static const char bank_lines_example[] =
    "account;booked;value;amount;balance_after;name;party_account;reference;bank_ref;kind;rows;match;explained_by\n"
    "bank-main;2026-11-30;2026-11-30;-245.80;;Example Ice Ltd;BG95EXMP12341012345678;Invoice 0000001234;5120001;"
    "transfer_out;1;240;invoice 0000001234 Example Ice Ltd\n";

static char g_arguments[128];

static const char *part(const char *name, uint32_t offset) {
    char number[16];
    size_t used;
    strcpy(g_arguments, "{\"month\":\"2026-11\",\"part\":\"");
    strcat(g_arguments, name);
    strcat(g_arguments, "\"");
    if (offset > 0) {
        ctfx_numbered(number, sizeof number, ",\"offset\":", offset);
        strcat(g_arguments, number);
    }
    used = strlen(g_arguments);
    g_arguments[used] = '}';
    g_arguments[used + 1u] = 0;
    return ctfx_ok("export_month", g_arguments);
}

static size_t count_of(const char *text, const char *needle) {
    size_t count = 0;
    const char *found = strstr(text, needle);
    while (found != NULL) {
        count++;
        found = strstr(found + 1, needle);
    }
    return count;
}

static void same(ctest_t *test, const char *got, const char *want) {
    CHECK_EQ_STR(test, ctfx_tail(got, want), ctfx_tail(want, got));
}

static void t_files_name_every_source_file(ctest_t *test) {
    const char *text;
    CHECK(test, ctfx_package_ready());
    CHECK(test, ctfx_ok("close_month", "{\"month\":\"2026-11\"}")[0] == 'C');
    text = part("files", 0);
    CHECK_EQ_U64(test, ctfx_rows(text), 147);
    CHECK_EQ_STR(test, ctfx_row(text, 0), "part;file_id;drive_id;source_path;target_name");
    CHECK_EQ_STR(test, ctfx_row(text, 1), "bank;1201;drive-1201;scans/scan-1201;01-bank/pay-old-2026-11-s13.pdf");
    CHECK_EQ_STR(test, ctfx_row(text, 2), "bank;1202;drive-1202;scans/scan-1202;01-bank/wallet-eur-2026-11-s14.pdf");
    CHECK_EQ_STR(test, ctfx_row(text, 3),
                 "fiscal;1402;drive-1402;scans/scan-1402;02-fiscal/bar-1-payments-2026-11.pdf");
    CHECK_EQ_STR(test, ctfx_row(text, 4), "fiscal;1403;drive-1403;scans/scan-1403;02-fiscal/bar-1-vat-2026-11.pdf");
    CHECK_EQ_STR(test, ctfx_row(text, 146),
                 "purchases;1545;drive-invoice;scans/invoice.pdf;03-purchases/2026-11-10-204000028-F-142.pdf");
}

static void t_bank_lines_fiscal_purchases_and_cash(ctest_t *test) {
    const char *text;
    CHECK(test, ctfx_package_ready());
    CHECK(test, ctfx_ok("close_month", "{\"month\":\"2026-11\"}")[0] == 'C');
    text = part("bank_lines", 0);
    CHECK_EQ_U64(test, ctfx_rows(text), 161);
    CHECK_EQ_STR(test, ctfx_row(text, 1),
                 "wallet-eur;2026-11-02;2026-11-02;6210.00;;Owner;;Deposit;01000000-0000-0000-0000-0000000000c7;"
                 "transfer_in;1;1;owner");
    CHECK_EQ_STR(test, ctfx_row(text, 160),
                 "wallet-eur;2026-11-30;2026-11-30;-5801.42;;Staff;;Salaries;a0000000-0000-0000-0000-0000000000c7;"
                 "transfer_out;1;160;salary");
    CHECK_EQ_U64(test, count_of(text, ";fee\n"), FEE_LINES);
    same(test, part("fiscal", 0), fiscal_part);
    text = part("purchases", 0);
    CHECK_EQ_U64(test, ctfx_rows(text), 143);
    CHECK_EQ_STR(test, ctfx_row(text, 142),
                 "1545;03-purchases/2026-11-10-204000028-F-142.pdf;F-142;2026-11-10;;2026-11-24;Example Foods Ltd;"
                 "204000028;;invoice;103.50;20.70;124.20;EUR;124.20;;;");
    text = part("cash", 0);
    CHECK_EQ_U64(test, ctfx_rows(text), 129);
    CHECK_EQ_STR(test, ctfx_row(text, 0), "night;direction;amount;kind;category;counterparty;document");
    CHECK_EQ_STR(test, ctfx_row(text, 1), "2026-11-01;in;100.00;income;operations;;");
    CHECK_EQ_STR(test, ctfx_row(text, 96), "2026-11-06;out;78.00;expense;supplies;;salary");
    CHECK_EQ_STR(test, ctfx_row(text, 97), "night;count;counted;book;difference");
    CHECK_EQ_STR(test, ctfx_row(text, 127), "2026-11-30;30;500.00;500.00;0.00");
    CHECK_EQ_STR(test, ctfx_row(text, 128), ";;-2344.50;;;cash without documents;");
    CHECK_EQ_U64(test, count_of(text, "undocumented"), 0);
}

static bool bank_main(void) {
    ctfx_invoice_t ice;
    uint32_t position, line;
    ice = (ctfx_invoice_t){24580, 20483, CTFX_EUR, INVOICES_KIND_INVOICE, "Example Ice Ltd", "0000001234", NULL,
                           "2026-11-20", NULL};
    if (!ctfx_open(ctfx_local("2026-12-10", 9, 0)) || ctfx_account("bank-main", CTFX_EUR, NULL, "2025-01-01") != 1) {
        return false;
    }
    if (ctfx_statement(1, "2026-11-01", "2026-11-30", 100000, 100000 - 24580 - 159 * 100, 160, 0) != 1) return false;
    line = ctfx_line(1, "2026-11-03", -100, BANKBOOK_KIND_TRANSFER_OUT, "Crew", "Advance");
    if (line != 1 || ctfx_settle_line(line, RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_OTHER) != 1) return false;
    for (position = 0; position < FEE_LINES; position++) {
        line = ctfx_line(1, "2026-11-10", -100, BANKBOOK_KIND_FEE, NULL, NULL);
        if (line == 0 || ctfx_settle_line(line, RECON_REASON_FEE, 0) == 0) return false;
    }
    for (position = 0; position < CASH_MATCHES; position++) {
        uint32_t entry = ctfx_cash("2026-11-12", 1000, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, NULL);
        if (entry == 0 || ctfx_settle_cash(entry, RECON_REASON_SALARY, 0) == 0) return false;
    }
    line = ctfx_ref_line(1, "2026-11-30", -24580, "5120001", "Example Ice Ltd", "Invoice 0000001234",
                         "BG95EXMP12341012345678");
    return line == 160 && ctfx_pay_invoice(line, ctfx_invoice(&ice)) == 240 &&
           ctfx_close_month("2026-11-01", ctfx_local("2026-12-09", 18, 0));
}

static void t_the_bank_lines_example_is_exact(ctest_t *test) {
    const char *text;
    CHECK(test, bank_main());
    same(test, part("bank_lines", 159), bank_lines_example);
    text = part("bank_lines", 0);
    CHECK_EQ_STR(test, ctfx_row(text, 1),
                 "bank-main;2026-11-03;2026-11-03;-1.00;;Crew;;Advance;01000000-0000-0000-0000-0000000000c7;"
                 "transfer_out;1;1;no document");
    CHECK_EQ_U64(test, count_of(text, "no document"), 1);
    CHECK_EQ_U64(test, count_of(text, "undocumented"), 0);
}

static size_t page_of(ctest_t *test, uint32_t offset, uint32_t *next) {
    char cut[96];
    const char *text;
    size_t rows;
    strcpy(g_arguments, "{\"month\":\"2025-01\",\"part\":\"bank_lines\"");
    ctfx_numbered(g_arguments + strlen(g_arguments), 24, ",\"offset\":", offset);
    strcat(g_arguments, "}");
    text = ctfx_ok("export_month", g_arguments);
    rows = ctfx_rows(text);
    CHECK(test, strncmp(ctfx_row(text, 0), "account;booked;", 15) == 0);
    if (offset + rows - 1u >= 801) {
        *next = 0;
        return rows - 1u;
    }
    *next = offset + (uint32_t)rows - 2u;
    ctfx_numbered(cut, sizeof cut, "", 801 - *next);
    ctfx_numbered(cut + strlen(cut), sizeof cut - strlen(cut), " more rows not shown; call again with offset ", *next);
    strcat(cut, ".");
    CHECK_EQ_STR(test, ctfx_row(text, rows - 1u), cut);
    return rows - 2u;
}

static void t_a_long_part_comes_in_pages(ctest_t *test) {
    uint32_t offset = 0, next = 0, pages = 0;
    size_t total = 0;
    CHECK(test, ctfx_november());
    CHECK(test, ctfx_close_month("2025-01-01", ctfx_local("2025-02-10", 12, 0)));
    do {
        total += page_of(test, offset, &next);
        offset = next;
        pages++;
    } while (next != 0 && pages < 10);
    CHECK_EQ_U64(test, total, 801);
    CHECK_EQ_U64(test, pages, 4);
}

static void t_an_open_month_is_refused(ctest_t *test) {
    CHECK(test, ctfx_package_ready());
    CHECK_EQ_STR(test, ctfx_error("export_month", "{\"month\":\"2026-11\",\"part\":\"cash\"}"),
                 "Refused: 2026-11 is not closed; close it first.\n");
}

CTEST_SUITE("closetool_export", {"files_name_every_source_file", t_files_name_every_source_file},
            {"bank_lines_fiscal_purchases_and_cash", t_bank_lines_fiscal_purchases_and_cash},
            {"the_bank_lines_example_is_exact", t_the_bank_lines_example_is_exact},
            {"a_long_part_comes_in_pages", t_a_long_part_comes_in_pages},
            {"an_open_month_is_refused", t_an_open_month_is_refused})
