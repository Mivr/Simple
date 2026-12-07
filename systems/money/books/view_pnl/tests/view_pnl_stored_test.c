#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"

enum { MANY_UNCOUNTED = 6000 };

static void t_a_stored_amount_past_the_range_saturates(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_reason("2026-11-01", BOOKS_REASON_SALARY, 0, INT64_MIN) != 0);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Salaries                           92233720368547758.07\n"
                 "Result                             92233720368547758.07\n");
}

static void t_a_stored_vat_of_the_lowest_amount_prints_its_magnitude(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_reason("2026-11-01", BOOKS_REASON_VAT, 0, INT64_MIN) != 0);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Result                                   0.00\n"
                 "VAT refunded by the tax office: 92233720368547758.07 EUR (not in the result).\n");
}

static void t_two_stored_amounts_that_overflow_count_as_nothing(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_reason("2026-11-01", BOOKS_REASON_CONTRIBUTIONS, 0, INT64_MAX) != 0);
    CHECK(test, vp_reason("2026-11-01", BOOKS_REASON_CONTRIBUTIONS, 0, INT64_MAX) != 0);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Result                                   0.00\n");
}

static void t_a_stored_class_past_nine_counts_as_none(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    vp_invoice_seed seed = {.kind = INVOICES_KIND_INVOICE, .currency = VP_EUR, .net_cents = 2500, .gross_cents = 3000,
                            .issued_day = "2026-11-10", .eik = "204000028"};
    monthend_months *months = vp_months();
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, vp_invoice(&seed), 1);
    memcpy(months->classes[0].eik, "204000028", 9);
    months->classes[0].supplier_class = 200;
    months->n_classes = 1;
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Purchases: unclassified (1 EIK)        -25.00\n"
                 "Result                                 -25.00\n");
}

static void t_counts_past_the_arrays_are_read_as_the_arrays(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_REAL);
    CHECK(test, vp_open());
    vp_invoices()->n_records = UINT32_MAX;
    vp_matches()->n_members = UINT32_MAX;
    vp_matches()->n_matches = UINT32_MAX;
    vp_months()->n_classes = UINT32_MAX;
    vp_months()->n_months = UINT32_MAX;
    vp_fiscal()->n_devices = UINT32_MAX;
    vp_bank()->n_nights = UINT32_MAX;
    vp_sales()->n_nights = UINT32_MAX;
    CHECK(test, strncmp(view_pnl_vp_says(&answered, NULL), "Profit and loss 2026-11", 23) == 0 || vp_outputs() == 1u);
}

static void t_a_closed_time_past_the_range_shows_the_last_day(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    monthend_months *months = vp_months();
    CHECK(test, vp_open());
    months->months[0] = (monthend_month_row){.month_day = vp_day("2026-11-01"), .state = MONTHEND_STATE_CLOSED,
                                             .closes = 1, .closed_utc = INT64_MAX};
    months->n_months = 1;
    CHECK(test, strstr(view_pnl_vp_says(&answered, NULL), "(closed on 2199-12-31") != NULL);
    months->months[0].closed_utc = INT64_MIN;
    CHECK(test, strstr(view_pnl_vp_says(&answered, NULL), "(closed on 1970-01-01") != NULL);
}

static void t_a_reply_past_the_text_limit_is_flagged_overflow(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    vp_invoice_seed seed = {.kind = INVOICES_KIND_INVOICE, .currency = VP_USD, .net_cents = 100, .gross_cents = 120,
                            .issued_day = "2026-11-10", .eik = "204000028"};
    CHECK(test, vp_open());
    for (uint32_t place = 0; place < MANY_UNCOUNTED; place++) CHECK(test, vp_invoice(&seed) == place + 1u);
    CHECK(test, view_pnl_vp_deliver(&answered, "", 0, false) == EVTEST_OK);
    CHECK(test, vp_overflowed());
}

CTEST_SUITE("view_pnl_stored", {"a_stored_amount_past_the_range_saturates", t_a_stored_amount_past_the_range_saturates},
            {"a_stored_vat_of_the_lowest_amount_prints_its_magnitude", t_a_stored_vat_of_the_lowest_amount_prints_its_magnitude},
            {"two_stored_amounts_that_overflow_count_as_nothing", t_two_stored_amounts_that_overflow_count_as_nothing},
            {"a_stored_class_past_nine_counts_as_none", t_a_stored_class_past_nine_counts_as_none},
            {"counts_past_the_arrays_are_read_as_the_arrays", t_counts_past_the_arrays_are_read_as_the_arrays},
            {"a_closed_time_past_the_range_shows_the_last_day", t_a_closed_time_past_the_range_shows_the_last_day},
            {"a_reply_past_the_text_limit_is_flagged_overflow", t_a_reply_past_the_text_limit_is_flagged_overflow})
