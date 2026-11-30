#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

enum { LIST_CAP = 16 };

static invfx_world_t g_world;
static ev_t g_out[INVFX_FACTS_CAP];
static uint32_t g_ids[LIST_CAP];

static void reset(void) {
    memset(&g_world, 0, sizeof g_world);
    memset(g_ids, 0, sizeof g_ids);
}

static bool put_outcome(uint32_t invoice, uint8_t outcome) {
    invoices_reading_t reading;
    memset(&reading, 0, sizeof reading);
    reading.invoice = invoice, reading.outcome = outcome, reading.note_len = 3;
    return invfx_answered(invfx_run(&g_world, INVOICES_PUT_READING, &reading, sizeof reading, g_out), g_out,
                          INVOICES_READING_SET);
}

static bool linked(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    invoices_payment_t payment = invfx_payment(invoice, paid_by, reference);
    if (paid_by == INVOICES_PAID_ELSEWHERE) payment.note_len = 2;
    return invfx_answered(invfx_run(&g_world, INVOICES_SET_PAYMENT, &payment, sizeof payment, g_out), g_out,
                          INVOICES_PAYMENT_SET);
}

static size_t listed(uint8_t status, const char *supplier, size_t skip, size_t cap, size_t *matched) {
    invoices_requests_t requests = invfx_requests(&g_world);
    invoices_filter_t filter;
    memset(&filter, 0, sizeof filter);
    filter.status = status;
    filter.supplier = core_str_from_cstr(supplier);
    return invoices_list(&g_world.slice, &g_world.texts, &g_world.ledger, &requests, &filter, skip, g_ids, cap,
                         matched);
}

static void t_waiting_files_page_in_order(ctest_t *test) {
    size_t matched = 99;
    uint32_t seed;
    reset();
    for (seed = 1; seed <= 6; seed++) CHECK_EQ_U64(test, invfx_add(&g_world, seed), seed);
    CHECK(test, put_outcome(2, INVOICES_UNREADABLE));
    CHECK(test, put_outcome(3, INVOICES_SKIPPED));
    CHECK(test, put_outcome(4, INVOICES_NOT_INVOICE));
    CHECK_EQ_U64(test, invoices_waiting(&g_world.slice, false, 0, g_ids, LIST_CAP, &matched), 3);
    CHECK_EQ_U64(test, matched, 3);
    CHECK_EQ_U64(test, g_ids[0] * 100 + g_ids[1] * 10 + g_ids[2], 156);
    CHECK_EQ_U64(test, invoices_waiting(&g_world.slice, true, 1, g_ids, 2, &matched), 2);
    CHECK_EQ_U64(test, matched, 4);
    CHECK_EQ_U64(test, g_ids[0] * 10 + g_ids[1], 25);
    CHECK_EQ_U64(test, invoices_waiting(&g_world.slice, true, 4, g_ids, 2, &matched), 0);
    CHECK_EQ_U64(test, matched, 4);
    CHECK_EQ_U64(test, invoices_waiting(&g_world.slice, true, 0, g_ids, 0, NULL), 0);
    CHECK_EQ_U64(test, invoices_waiting(NULL, true, 0, g_ids, 2, &matched), 0);
    CHECK_EQ_U64(test, matched, 0);
    matched = 5;
    CHECK_EQ_U64(test, invoices_waiting(&g_world.slice, true, 0, NULL, 2, &matched), 0);
    CHECK_EQ_U64(test, matched, 0);
}

static void t_the_list_filters_by_pay_state_and_problems(ctest_t *test) {
    size_t matched = 0;
    invfx_words_t words = invfx_words();
    invoices_reading_t reading;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today() - 5, 0), 1);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 2, invfx_today() - 4, 0), 2);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 3, invfx_today() - 3, 0), 3);
    CHECK_EQ_U64(test, invfx_add(&g_world, 4), 4);
    CHECK(test, linked(2, INVOICES_PAID_BY_REQUEST, invfx_request(&g_world, PAYREQ_REQUESTED)));
    CHECK(test, linked(3, INVOICES_PAID_ELSEWHERE, 0));
    CHECK_EQ_U64(test, listed(INVOICES_LIST_UNPAID, "", 0, LIST_CAP, &matched), 2);
    CHECK_EQ_U64(test, g_ids[0] * 10 + g_ids[1], 12);
    CHECK_EQ_U64(test, listed(INVOICES_LIST_PAID, "", 0, LIST_CAP, &matched), 1);
    CHECK_EQ_U64(test, g_ids[0], 3);
    CHECK_EQ_U64(test, listed(INVOICES_LIST_ALL, "", 0, LIST_CAP, &matched), 4);
    CHECK_EQ_U64(test, listed(INVOICES_LIST_PROBLEMS, "", 0, LIST_CAP, &matched), 3);
    CHECK_EQ_U64(test, matched, 3);
    words.number = invfx_number;
    reading = invfx_reading(4, invfx_today(), 0);
    CHECK(test, invfx_read(&g_world, &reading, &words));
    CHECK_EQ_U64(test, listed(INVOICES_LIST_PROBLEMS, "", 0, LIST_CAP, &matched), 4);
    CHECK_EQ_U64(test, listed(INVOICES_LIST_ALL, "", 1, 2, &matched), 2);
    CHECK_EQ_U64(test, g_ids[0] * 10 + g_ids[1], 23);
    CHECK_EQ_U64(test, matched, 4);
}

static void t_the_list_filters_by_date_and_supplier(ctest_t *test) {
    invoices_requests_t requests = invfx_requests(&g_world);
    invoices_filter_t filter;
    invfx_words_t other = invfx_words();
    invoices_reading_t reading;
    size_t matched = 0;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today() - 5, 0), 1);
    other.supplier = invfx_supplier_cyrillic, other.eik = invfx_eik_other, other.number = "77";
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    reading = invfx_reading(2, invfx_today() - 2, 0);
    CHECK(test, invfx_read(&g_world, &reading, &other));
    CHECK_EQ_U64(test, listed(INVOICES_LIST_ALL, "drinks", 0, LIST_CAP, &matched), 1);
    CHECK_EQ_U64(test, g_ids[0], 1);
    CHECK_EQ_U64(test, listed(INVOICES_LIST_ALL, "EXAMPLE D", 0, LIST_CAP, &matched), 1);
    CHECK_EQ_U64(test, listed(INVOICES_LIST_ALL, "Доставчик", 0, LIST_CAP, &matched), 1);
    CHECK_EQ_U64(test, g_ids[0], 2);
    CHECK_EQ_U64(test, listed(INVOICES_LIST_ALL, "доставчик", 0, LIST_CAP, &matched), 0);
    CHECK_EQ_U64(test, listed(INVOICES_LIST_ALL, invfx_eik_other, 0, LIST_CAP, &matched), 1);
    CHECK_EQ_U64(test, g_ids[0], 2);
    CHECK_EQ_U64(test, listed(INVOICES_LIST_ALL, "20412345", 0, LIST_CAP, &matched), 0);
    memset(&filter, 0, sizeof filter);
    filter.status = INVOICES_LIST_ALL;
    filter.from_day = invfx_today() - 4;
    CHECK_EQ_U64(test, invoices_list(&g_world.slice, &g_world.texts, &g_world.ledger, &requests, &filter, 0, g_ids,
                                     LIST_CAP, &matched), 1);
    CHECK_EQ_U64(test, g_ids[0], 2);
    filter.from_day = 0, filter.to_day = invfx_today() - 5;
    CHECK_EQ_U64(test, invoices_list(&g_world.slice, &g_world.texts, &g_world.ledger, &requests, &filter, 0, g_ids,
                                     LIST_CAP, &matched), 1);
    CHECK_EQ_U64(test, g_ids[0], 1);
    filter.from_day = invfx_today() - 4;
    CHECK_EQ_U64(test, invoices_list(&g_world.slice, &g_world.texts, &g_world.ledger, &requests, &filter, 0, g_ids,
                                     LIST_CAP, &matched), 0);
    CHECK_EQ_U64(test, matched, 0);
    filter.to_day = 0, filter.status = 0;
    CHECK_EQ_U64(test, invoices_list(&g_world.slice, &g_world.texts, &g_world.ledger, &requests, &filter, 0, g_ids,
                                     LIST_CAP, &matched), 0);
    CHECK_EQ_U64(test, invoices_list(&g_world.slice, &g_world.texts, &g_world.ledger, &requests, NULL, 0, g_ids,
                                     LIST_CAP, &matched), 0);
}

static void t_invoices_of_a_request_or_cash_entry(ctest_t *test) {
    uint32_t request, entry;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today(), 0), 1);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 2, invfx_today(), 0), 2);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 3, invfx_today(), 0), 3);
    request = invfx_request(&g_world, PAYREQ_REQUESTED);
    entry = invfx_cash(&g_world, invfx_today(), INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    CHECK(test, linked(1, INVOICES_PAID_BY_REQUEST, request));
    CHECK(test, linked(3, INVOICES_PAID_BY_REQUEST, request));
    CHECK(test, linked(2, INVOICES_PAID_BY_LEDGER, entry));
    CHECK_EQ_U64(test, invoices_of_request(&g_world.slice, request, g_ids, LIST_CAP), 2);
    CHECK_EQ_U64(test, g_ids[0] * 10 + g_ids[1], 13);
    CHECK_EQ_U64(test, invoices_of_request(&g_world.slice, request, g_ids, 1), 2);
    invfx_set_request(&g_world, request, PAYREQ_CANCELLED);
    CHECK_EQ_U64(test, invoices_of_request(&g_world.slice, request, g_ids, LIST_CAP), 2);
    CHECK_EQ_U64(test, invoices_of_ledger_entry(&g_world.slice, entry, g_ids, LIST_CAP), 1);
    CHECK_EQ_U64(test, g_ids[0], 2);
    CHECK_EQ_U64(test, invoices_of_ledger_entry(&g_world.slice, entry + 1u, g_ids, LIST_CAP), 0);
    CHECK_EQ_U64(test, invoices_of_request(NULL, request, g_ids, LIST_CAP), 0);
    CHECK_EQ_U64(test, invoices_of_request(&g_world.slice, request, NULL, LIST_CAP), 0);
    CHECK_EQ_U64(test, invoices_of_request(&g_world.slice, 0, g_ids, LIST_CAP), 0);
}

static void t_cash_candidates_match_amount_window_and_order(ctest_t *test) {
    int32_t issued = invfx_today() - 20;
    uint32_t far_before, edge_before, near, far_after, voided, in, other_kind, taken, edge_after;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, issued, issued + 5), 1);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 2, issued, 0), 2);
    far_before = invfx_cash(&g_world, issued - 3, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    edge_before = invfx_cash(&g_world, issued - 2, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    near = invfx_cash(&g_world, issued + 1, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    edge_after = invfx_cash(&g_world, issued + 12, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    far_after = invfx_cash(&g_world, issued + 13, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    voided = invfx_cash(&g_world, issued, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    invfx_void_cash(&g_world, voided);
    in = invfx_cash(&g_world, issued, INVFX_GROSS, LEDGER_IN, LEDGER_KIND_EXPENSE);
    other_kind = invfx_cash(&g_world, issued, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_TRANSFER);
    taken = invfx_cash(&g_world, issued, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    (void)invfx_cash(&g_world, issued, INVFX_GROSS + 1, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    CHECK(test, linked(2, INVOICES_PAID_BY_LEDGER, taken));
    CHECK_EQ_U64(test, invoices_cash_candidates(&g_world.slice, &g_world.ledger, 1, g_ids, LIST_CAP), 3);
    CHECK_EQ_U64(test, g_ids[0], near);
    CHECK_EQ_U64(test, g_ids[1], edge_before);
    CHECK_EQ_U64(test, g_ids[2], edge_after);
    CHECK_EQ_U64(test, invoices_cash_candidates(&g_world.slice, &g_world.ledger, 1, g_ids, 2), 2);
    CHECK_EQ_U64(test, g_ids[0] * 10 + g_ids[1], near * 10 + edge_before);
    CHECK_EQ_U64(test, invoices_cash_candidates(&g_world.slice, &g_world.ledger, 1, g_ids, 1), 1);
    CHECK_EQ_U64(test, g_ids[0], near);
    CHECK(test, far_before != 0 && far_after != 0 && in != 0 && other_kind != 0);
    CHECK_EQ_U64(test, invoices_cash_candidates(&g_world.slice, &g_world.ledger, 3, g_ids, LIST_CAP), 0);
    CHECK_EQ_U64(test, invoices_cash_candidates(&g_world.slice, NULL, 1, g_ids, LIST_CAP), 0);
    CHECK_EQ_U64(test, invoices_cash_candidates(&g_world.slice, &g_world.ledger, 1, NULL, LIST_CAP), 0);
}

static void t_the_window_ends_a_week_after_the_issue_day_without_a_due_day(ctest_t *test) {
    int32_t issued = invfx_today() - 20;
    uint32_t inside, outside;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, issued, 0), 1);
    inside = invfx_cash(&g_world, issued + 7, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    outside = invfx_cash(&g_world, issued + 8, INVFX_GROSS, LEDGER_OUT, LEDGER_KIND_EXPENSE);
    CHECK_EQ_U64(test, invoices_cash_candidates(&g_world.slice, &g_world.ledger, 1, g_ids, LIST_CAP), 1);
    CHECK_EQ_U64(test, g_ids[0], inside);
    CHECK(test, outside == inside + 1u);
}

static void t_texts_and_space(ctest_t *test) {
    invoices_space_t space;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today(), 0), 1);
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER), invfx_supplier));
    CHECK_EQ_U64(test, invoices_text(&g_world.texts, 1, INVOICES_FIELD_EIK).len, 0);
    CHECK_EQ_U64(test, invoices_text(&g_world.texts, 1, INVOICES_FIELD_READER_NOTE).len, 0);
    CHECK_EQ_U64(test, invoices_text(NULL, 1, INVOICES_FIELD_SUPPLIER).len, 0);
    CHECK_EQ_U64(test, invoices_text(&g_world.texts, 0, INVOICES_FIELD_SUPPLIER).len, 0);
    CHECK(test, !invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_SUPPLIER));
    CHECK(test, !invoices_text_waiting(NULL, 1, INVOICES_FIELD_SUPPLIER));
    CHECK(test, invoices_space(&g_world.slice, &g_world.texts, &space));
    CHECK_EQ_U64(test, space.records_free, INVOICES_CAP - 1);
    CHECK_EQ_U64(test, space.ibans_free, INVOICES_IBANS_CAP - 1);
    CHECK_EQ_U64(test, space.text_free, INVOICES_TEXT_POOL - g_world.texts.used);
    CHECK(test, !invoices_space(NULL, &g_world.texts, &space));
    CHECK(test, !invoices_space(&g_world.slice, NULL, &space));
    CHECK(test, !invoices_space(&g_world.slice, &g_world.texts, NULL));
}

CTEST_SUITE("invoices_list",
    {"waiting_files_page_in_order", t_waiting_files_page_in_order},
    {"the_list_filters_by_pay_state_and_problems", t_the_list_filters_by_pay_state_and_problems},
    {"the_list_filters_by_date_and_supplier", t_the_list_filters_by_date_and_supplier},
    {"invoices_of_a_request_or_cash_entry", t_invoices_of_a_request_or_cash_entry},
    {"cash_candidates_match_amount_window_and_order", t_cash_candidates_match_amount_window_and_order},
    {"the_window_ends_a_week_after_the_issue_day_without_a_due_day",
     t_the_window_ends_a_week_after_the_issue_day_without_a_due_day},
    {"texts_and_space", t_texts_and_space})
