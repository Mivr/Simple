#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices_lines/tests/invoices_lines_bench.h"

static int64_t sample;
static uint16_t sample_currency;
static bool sample_euro;
static uint64_t sample_count;

static void draw_count(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    (void)world;
    (void)invoice;
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_count(builder, sample_count, "file", "files");
}

static void draw_date(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    (void)world;
    (void)invoice;
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_date(builder, sample);
}

static void draw_time(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    (void)world;
    (void)invoice;
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_time(builder, sample);
}

static void draw_amount(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    (void)world;
    (void)invoice;
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_amount(builder, sample, sample_currency, sample_euro);
}

static void draw_hex(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    static const uint8_t bytes[] = {0x00, 0x1f, 0xa0, 0xff};
    (void)world;
    (void)invoice;
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_hex(builder, bytes, sizeof bytes);
}

static void draw_person(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_person(builder, world, invoice);
}

static void draw_fields(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    (void)world;
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_field_names(builder, invoice);
}

static void draw_request(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    (void)world;
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_request_word(builder, (uint8_t)invoice);
}

static void t_a_count_is_singular_only_for_one(ctest_t *test) {
    sample_count = 1;
    CHECK_EQ_STR(test, ilb_shown(draw_count), "1 file");
    sample_count = 0;
    CHECK_EQ_STR(test, ilb_shown(draw_count), "0 files");
    sample_count = 2;
    CHECK_EQ_STR(test, ilb_shown(draw_count), "2 files");
}

static void t_days_print_as_dates_and_are_clamped(ctest_t *test) {
    sample = ilb_day("2026-12-01");
    CHECK_EQ_STR(test, ilb_shown(draw_date), "2026-12-01");
    sample = -5;
    CHECK_EQ_STR(test, ilb_shown(draw_date), "1970-01-01");
    sample = INT64_MAX;
    CHECK_EQ_STR(test, ilb_shown(draw_date), "2199-12-31");
    sample = INVOICES_LINES_LAST_DAY + 1;
    CHECK_EQ_STR(test, ilb_shown(draw_date), "2199-12-31");
}

static void t_times_print_in_local_time_and_are_clamped(ctest_t *test) {
    sample = ilb_local("2026-12-01", 10, 5);
    CHECK_EQ_STR(test, ilb_shown(draw_time), "2026-12-01 10:05");
    sample = INT64_MIN;
    CHECK_EQ_STR(test, ilb_shown(draw_time), "1970-01-01 02:00");
    sample = ilb_local("2026-12-01", 23, 59);
    CHECK_EQ_STR(test, ilb_shown(draw_time), "2026-12-01 23:59");
}

static void t_amounts_show_the_currency_and_the_euro_value(ctest_t *test) {
    sample = 12345;
    sample_currency = 978;
    sample_euro = true;
    CHECK_EQ_STR(test, ilb_shown(draw_amount), "123.45 EUR");
    sample_currency = 975;
    CHECK(test, strncmp(ilb_shown(draw_amount), "123.45 BGN (", 12) == 0);
    sample_euro = false;
    CHECK_EQ_STR(test, ilb_shown(draw_amount), "123.45 BGN");
    sample_currency = 0;
    CHECK_EQ_STR(test, ilb_shown(draw_amount), "123.45 (currency not read)");
    sample_currency = 999;
    CHECK_EQ_STR(test, ilb_shown(draw_amount), "123.45 999");
}

static void t_a_checksum_is_printed_as_lower_case_hex(ctest_t *test) {
    CHECK_EQ_STR(test, ilb_shown(draw_hex), "001fa0ff");
}

static void t_a_person_is_named_or_numbered(ctest_t *test) {
    ilb_clear();
    CHECK(test, ilb_seed_people());
    CHECK(test, strlen(ilb_shown_for(draw_person, ILB_ANA)) > 0 && strncmp(ilb_shown_for(draw_person, ILB_ANA), "person", 6) != 0);
    CHECK_EQ_STR(test, ilb_shown_for(draw_person, ILB_UNKNOWN + 1000), "person 1009");
}

static void t_field_names_are_listed_in_field_order(ctest_t *test) {
    CHECK_EQ_STR(test, ilb_shown_for(draw_fields, 0), "");
    CHECK_EQ_STR(test, ilb_shown_for(draw_fields, 1), "supplier_name");
    CHECK_EQ_STR(test, ilb_shown_for(draw_fields, 5), "supplier_name, supplier_vat_number");
}

static void t_a_request_status_has_a_word(ctest_t *test) {
    CHECK_EQ_STR(test, ilb_shown_for(draw_request, MONEY_INVOICES_REQUEST_REQUESTED), "requested");
    CHECK_EQ_STR(test, ilb_shown_for(draw_request, MONEY_INVOICES_REQUEST_PAID), "paid");
    CHECK_EQ_STR(test, ilb_shown_for(draw_request, MONEY_INVOICES_REQUEST_CANCELLED), "cancelled");
    CHECK_EQ_STR(test, ilb_shown_for(draw_request, 99), "unknown");
}

static void t_seconds_and_sums_do_not_overflow(ctest_t *test) {
    CHECK_EQ_U64(test, (uint64_t)invoices_lines_seconds_of(INT64_MIN), 0);
    CHECK_EQ_U64(test, (uint64_t)invoices_lines_seconds_of(3 * INVOICES_LINES_MICROSECONDS), 3);
    CHECK_EQ_U64(test, (uint64_t)invoices_lines_add(INT64_MAX, 1), (uint64_t)INT64_MAX);
    CHECK(test, invoices_lines_add(INT64_MIN, -1) == INT64_MIN);
    CHECK(test, invoices_lines_add(-3, 5) == 2);
}

static void t_field_and_mime_names_stop_at_their_tables(ctest_t *test) {
    CHECK(test, invoices_lines_field_name(1).len > 0 && invoices_lines_field_name(0).len == 0);
    CHECK(test, invoices_lines_field_name(INVOICES_LINES_FIELD_COUNT).len > 0);
    CHECK(test, invoices_lines_field_name(INVOICES_LINES_FIELD_COUNT + 1).len == 0);
    CHECK(test, invoices_lines_mime_name(INVOICES_LINES_MIME_COUNT).len > 0);
    CHECK(test, invoices_lines_mime_name(INVOICES_LINES_MIME_COUNT + 1).len == 0);
}

static void t_kind_zero_and_past_the_table_have_no_pointer(ctest_t *test) {
    CHECK(test, invoices_lines_kind_name(0).ptr == NULL);
    CHECK(test, invoices_lines_kind_name(5).ptr == NULL);
    CHECK(test, invoices_lines_kind_name(255).ptr == NULL);
    CHECK(test, invoices_lines_kind_name(4).len == 8);
}

static void t_method_kind_and_currency_names_stop_at_their_tables(ctest_t *test) {
    CHECK(test, invoices_lines_method_name(1).len > 0 && invoices_lines_method_name(0).len == 0);
    CHECK(test, invoices_lines_method_name(9).len == 0);
    CHECK(test, invoices_lines_kind_name(1).len > 0 && invoices_lines_kind_name(0).len == 0);
    CHECK(test, invoices_lines_kind_name(9).len == 0);
    CHECK(test, invoices_lines_currency_code(978).len == 3 && invoices_lines_currency_code(1).len == 0);
    CHECK(test, invoices_lines_currency_code(949).len == 3);
}

CTEST_SUITE("invoices_lines_format",
            {"a_count_is_singular_only_for_one", t_a_count_is_singular_only_for_one},
            {"days_print_as_dates_and_are_clamped", t_days_print_as_dates_and_are_clamped},
            {"times_print_in_local_time_and_are_clamped", t_times_print_in_local_time_and_are_clamped},
            {"amounts_show_the_currency_and_the_euro_value", t_amounts_show_the_currency_and_the_euro_value},
            {"a_checksum_is_printed_as_lower_case_hex", t_a_checksum_is_printed_as_lower_case_hex},
            {"a_person_is_named_or_numbered", t_a_person_is_named_or_numbered},
            {"field_names_are_listed_in_field_order", t_field_names_are_listed_in_field_order},
            {"a_request_status_has_a_word", t_a_request_status_has_a_word},
            {"seconds_and_sums_do_not_overflow", t_seconds_and_sums_do_not_overflow},
            {"field_and_mime_names_stop_at_their_tables", t_field_and_mime_names_stop_at_their_tables},
            {"method_kind_and_currency_names_stop_at_their_tables", t_method_kind_and_currency_names_stop_at_their_tables},
            {"kind_zero_and_past_the_table_have_no_pointer", t_kind_zero_and_past_the_table_have_no_pointer})
