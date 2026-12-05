#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices_lines/tests/invoices_lines_bench.h"

static void draw_invoice(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    invoices_lines_put_invoice_line(builder, world, invoice);
}

static void draw_file(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    invoices_lines_put_file_line(builder, world, invoice);
}

static void draw_pay(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_pay(builder, world, invoice);
}

static void draw_due(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_due(builder, world, invoice);
}

static void draw_state(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_state(builder, world, invoice);
}

static bool opened(void) {
    ilb_clear();
    ilb_set_now(ilb_local("2026-12-01", 10, 0));
    return ilb_seed_people();
}

static bool has(const char *text, const char *part) {
    return strstr(text, part) != NULL;
}

static void t_a_read_invoice_is_one_line_of_its_fields(ctest_t *test) {
    ilb_reading reading;
    CHECK(test, opened() && ilb_filler(1) == 1);
    reading = ilb_reading_of(1, "123456789", "2026-11-20", 12345);
    reading.supplier = "Example Supplier";
    reading.number = "A-77";
    reading.due_day = ilb_day("2026-12-20");
    CHECK(test, ilb_read(&reading));
    CHECK_EQ_STR(test, ilb_shown_for(draw_invoice, 1),
                 "invoice 1 | 2026-11-20 | Example Supplier | EIK 123456789 | no A-77 | 123.45 EUR | due 2026-12-20 | method not printed | IBAN none | "
                 "unpaid\n");
}

static void t_an_unread_file_is_the_file_line(ctest_t *test) {
    CHECK(test, opened() && ilb_filler(1) == 1);
    CHECK(test, has(ilb_shown_for(draw_invoice, 1), "waiting to be read"));
    CHECK_EQ_STR(test, ilb_shown_for(draw_invoice, 1), ilb_shown_for(draw_file, 1));
    CHECK(test, has(ilb_shown_for(draw_file, 1), "| Drive file "));
    CHECK_EQ_STR(test, ilb_shown_for(draw_file, 99), "");
}

static void t_a_missing_gross_and_date_are_said_so(ctest_t *test) {
    CHECK(test, opened() && ilb_invoice(1, "123456789", "2026-11-20", 0) == 1);
    CHECK(test, has(ilb_shown_for(draw_invoice, 1), "gross not read"));
    CHECK(test, opened() && ilb_invoice(1, "123456789", "1970-01-01", 100) == 1);
    CHECK(test, has(ilb_shown_for(draw_invoice, 1), "| found "));
}

static void t_the_state_names_every_stage(ctest_t *test) {
    CHECK(test, opened() && ilb_filler(1) == 1);
    CHECK_EQ_STR(test, ilb_shown_for(draw_state, 1), "waiting to be read");
    CHECK(test, ilb_invoice(2, "123456789", "2026-11-20", 100) == 2);
    CHECK_EQ_STR(test, ilb_shown_for(draw_state, 2), "read");
    CHECK(test, ilb_mark(2, ILB_ANA, "scan of a menu"));
    CHECK(test, has(ilb_shown_for(draw_state, 2), "not an invoice, marked by "));
    CHECK(test, has(ilb_shown_for(draw_state, 2), ": scan of a menu"));
}

static void t_the_pay_text_follows_how_it_was_paid(ctest_t *test) {
    CHECK(test, opened() && ilb_invoice(1, "123456789", "2026-11-20", 100) == 1);
    CHECK_EQ_STR(test, ilb_shown_for(draw_pay, 1), "unpaid");
    CHECK(test, ilb_pay(1, INVOICES_PAID_ELSEWHERE, 0, "by courier"));
    CHECK_EQ_STR(test, ilb_shown_for(draw_pay, 1), "paid elsewhere: by courier");
    CHECK(test, opened() && ilb_invoice(1, "123456789", "2026-11-20", 100) == 1);
    CHECK(test, ilb_pay(1, INVOICES_PAID_BY_REQUEST, ilb_request(MONEY_INVOICES_REQUEST_PAID), ""));
    CHECK(test, has(ilb_shown_for(draw_pay, 1), "paid by bank (request "));
}

static void t_a_dead_payment_link_is_unpaid_with_its_reason(ctest_t *test) {
    uint32_t request;
    CHECK(test, opened() && ilb_invoice(1, "123456789", "2026-11-20", 100) == 1);
    request = ilb_request(MONEY_INVOICES_REQUEST_REQUESTED);
    CHECK(test, ilb_pay(1, INVOICES_PAID_BY_REQUEST, request, ""));
    CHECK(test, has(ilb_shown_for(draw_pay, 1), "payment requested (request "));
    CHECK(test, ilb_set_request(request, MONEY_INVOICES_REQUEST_CANCELLED));
    CHECK(test, has(ilb_shown_for(draw_pay, 1), "unpaid; request "));
    CHECK(test, has(ilb_shown_for(draw_pay, 1), " was cancelled"));
}

static void t_due_days_say_when_and_how_late(ctest_t *test) {
    ilb_reading reading;
    CHECK(test, opened() && ilb_filler(1) == 1);
    reading = ilb_reading_of(1, "123456789", "2026-11-20", 100);
    CHECK(test, ilb_read(&reading));
    CHECK(test, has(ilb_shown_for(draw_due, 1), "due "));
    reading.due_day = ilb_day("2026-11-29");
    CHECK(test, ilb_read(&reading));
    CHECK_EQ_STR(test, ilb_shown_for(draw_due, 1), "due 2026-11-29 (2 days overdue)");
    reading.due_day = ilb_day("2026-11-30");
    CHECK(test, ilb_read(&reading));
    CHECK_EQ_STR(test, ilb_shown_for(draw_due, 1), "due 2026-11-30 (1 day overdue)");
    reading.due_day = ilb_day("2026-12-01");
    CHECK(test, ilb_read(&reading));
    CHECK_EQ_STR(test, ilb_shown_for(draw_due, 1), "due 2026-12-01");
}

CTEST_SUITE("invoices_lines_line",
            {"a_read_invoice_is_one_line_of_its_fields", t_a_read_invoice_is_one_line_of_its_fields},
            {"an_unread_file_is_the_file_line", t_an_unread_file_is_the_file_line},
            {"a_missing_gross_and_date_are_said_so", t_a_missing_gross_and_date_are_said_so},
            {"the_state_names_every_stage", t_the_state_names_every_stage},
            {"the_pay_text_follows_how_it_was_paid", t_the_pay_text_follows_how_it_was_paid},
            {"a_dead_payment_link_is_unpaid_with_its_reason", t_a_dead_payment_link_is_unpaid_with_its_reason},
            {"due_days_say_when_and_how_late", t_due_days_say_when_and_how_late})
