#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices_lines/tests/invoices_lines_bench.h"

static void draw_checks(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_checks(builder, world, invoice);
}

static void draw_warning(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    (void)invoice;
    invoices_lines_put_warning(builder, world);
}

static void draw_iban_warning(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    (void)world;
    (void)invoice;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    invoices_lines_put_iban_warning(builder);
}

static bool has(const char *text, const char *part) {
    return strstr(text, part) != NULL;
}

static bool opened(void) {
    ilb_clear();
    ilb_set_now(ilb_local("2026-12-01", 10, 0));
    return ilb_seed_people();
}

static void t_a_clean_invoice_has_no_checks(ctest_t *test) {
    CHECK(test, opened() && ilb_invoice(1, "204123454", "2026-11-20", 100) == 1);
    CHECK_EQ_STR(test, ilb_shown_for(draw_checks, 1), "");
    CHECK_EQ_STR(test, ilb_shown_for(draw_checks, 77), "");
}

static void t_unread_fields_are_listed(ctest_t *test) {
    ilb_reading reading;
    CHECK(test, opened() && ilb_filler(1) == 1);
    reading = ilb_reading_of(1, "204123454", "2026-11-20", 0);
    reading.currency = 0;
    CHECK(test, ilb_read(&reading));
    CHECK(test, has(ilb_shown_for(draw_checks, 1), "Check: "));
    CHECK(test, has(ilb_shown_for(draw_checks, 1), "gross"));
    CHECK(test, has(ilb_shown_for(draw_checks, 1), "currency"));
    CHECK(test, has(ilb_shown_for(draw_checks, 1), " not read.\n"));
}

static void t_a_bad_eik_and_iban_are_named(ctest_t *test) {
    ilb_reading reading;
    CHECK(test, opened() && ilb_filler(1) == 1);
    reading = ilb_reading_of(1, "123456780", "2026-11-20", 100);
    reading.iban = "BG00XXXX00000000000000";
    reading.method = INVOICES_METHOD_BANK;
    CHECK(test, ilb_read(&reading));
    CHECK(test, has(ilb_shown_for(draw_checks, 1), "Check: the EIK 123456780 fails its check digit.\n"));
    CHECK(test, has(ilb_shown_for(draw_checks, 1), "Check: the IBAN BG00XXXX00000000000000 fails its check digits;"));
}

static void t_totals_that_do_not_add_up_are_shown(ctest_t *test) {
    ilb_reading reading;
    CHECK(test, opened() && ilb_filler(1) == 1);
    reading = ilb_reading_of(1, "204123454", "2026-11-20", 1000);
    reading.net_cents = 800;
    reading.vat_cents = 100;
    CHECK(test, ilb_read(&reading));
    CHECK(test, has(ilb_shown_for(draw_checks, 1), "Check: net 8.00 EUR + VAT 1.00 EUR is 9.00 EUR, not the gross 10.00 EUR.\n"));
}

static void t_a_twin_is_named(ctest_t *test) {
    ilb_reading reading;
    CHECK(test, opened() && ilb_invoice(1, "204123454", "2026-11-20", 100) == 1);
    CHECK(test, ilb_filler(2) == 2);
    reading = ilb_reading_of(2, "204123454", "2026-11-20", 100);
    reading.number = "N1";
    CHECK(test, ilb_read(&reading));
    CHECK(test, has(ilb_shown_for(draw_checks, 2), "Check: invoice 1 has the same supplier EIK and number;"));
}

static void t_the_reader_review_is_listed(ctest_t *test) {
    ilb_reading reading;
    CHECK(test, opened() && ilb_filler(1) == 1);
    reading = ilb_reading_of(1, "204123454", "2026-11-20", 100);
    reading.review = 1;
    CHECK(test, ilb_read(&reading));
    CHECK(test, has(ilb_shown_for(draw_checks, 1), "Check: the reader asks a person to check supplier_name;"));
}

static void t_the_list_is_not_nearly_full_when_it_is_empty(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_STR(test, ilb_shown(draw_warning), "");
}

static void t_the_list_warns_when_a_tenth_of_it_is_left(ctest_t *test) {
    CHECK(test, opened());
    ilb_invoices()->n_records = MONEY_INVOICES_CAP - MONEY_INVOICES_CAP / 10u + 1u;
    CHECK(test, has(ilb_shown(draw_warning), "Warning: the invoice list is nearly full: room for "));
    ilb_invoices()->n_records = MONEY_INVOICES_CAP - MONEY_INVOICES_CAP / 10u - 1u;
    CHECK_EQ_STR(test, ilb_shown(draw_warning), "");
}

static void t_the_full_iban_warning_names_the_cap(ctest_t *test) {
    CHECK(test, has(ilb_shown(draw_iban_warning), "Warning: the IBAN was not recorded: the list of IBANs is full ("));
}

CTEST_SUITE("invoices_lines_checks",
            {"a_clean_invoice_has_no_checks", t_a_clean_invoice_has_no_checks},
            {"unread_fields_are_listed", t_unread_fields_are_listed},
            {"a_bad_eik_and_iban_are_named", t_a_bad_eik_and_iban_are_named},
            {"totals_that_do_not_add_up_are_shown", t_totals_that_do_not_add_up_are_shown},
            {"a_twin_is_named", t_a_twin_is_named},
            {"the_reader_review_is_listed", t_the_reader_review_is_listed},
            {"the_list_is_not_nearly_full_when_it_is_empty", t_the_list_is_not_nearly_full_when_it_is_empty},
            {"the_list_warns_when_a_tenth_of_it_is_left", t_the_list_warns_when_a_tenth_of_it_is_left},
            {"the_full_iban_warning_names_the_cap", t_the_full_iban_warning_names_the_cap})
