#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/payreq/tests/prfx.h"

enum { AMOUNT = 4400, LIST_CAP = 8 };

static const char k_reason[] = "Cleaning supplies";

static prfx_desk_t g_desk;
static ev_t g_out[PRFX_FACTS_CAP];
static const payreq_record_t *g_list[LIST_CAP];

static bool close_paid(uint32_t request) {
    payreq_paid_t paid = prfx_paid(request, prfx_today());
    return prfx_run(&g_desk, PAYREQ_MARK_PAID, &paid, sizeof paid, g_out) == 1;
}

static bool close_cancelled(uint32_t request) {
    payreq_cancel_t cancel = prfx_cancel(request);
    return prfx_run(&g_desk, PAYREQ_CANCEL, &cancel, sizeof cancel, g_out) == 1;
}

static bool six_requests(void) {
    uint32_t made;
    memset(&g_desk, 0, sizeof g_desk);
    for (made = 1; made <= 6; made++) {
        if (prfx_open(&g_desk, AMOUNT + (int32_t)made, prfx_today() + (int32_t)made, k_reason) != made) return false;
    }
    return close_paid(2) && close_cancelled(3) && close_paid(5);
}

static bool listed(size_t written, const uint32_t *expected, size_t count) {
    size_t position;
    if (written != count) return false;
    for (position = 0; position < count; position++) {
        if (g_list[position]->request != expected[position]) return false;
    }
    return true;
}

static void t_all_requests_are_listed_newest_first(ctest_t *test) {
    static const uint32_t expected[] = {6, 5, 4, 3, 2, 1};
    size_t matched = 0;
    CHECK(test, six_requests());
    CHECK(test, listed(payreq_list(&g_desk.slice, 0, 0, g_list, LIST_CAP, &matched), expected, 6));
    CHECK_EQ_U64(test, matched, 6);
}

static void t_a_status_filter_keeps_only_that_status(ctest_t *test) {
    static const uint32_t open[] = {6, 4, 1};
    static const uint32_t paid[] = {5, 2};
    static const uint32_t cancelled[] = {3};
    size_t matched = 0;
    CHECK(test, six_requests());
    CHECK(test, listed(payreq_list(&g_desk.slice, PAYREQ_REQUESTED, 0, g_list, LIST_CAP, &matched), open, 3));
    CHECK_EQ_U64(test, matched, 3);
    CHECK(test, listed(payreq_list(&g_desk.slice, PAYREQ_PAID, 0, g_list, LIST_CAP, &matched), paid, 2));
    CHECK(test, listed(payreq_list(&g_desk.slice, PAYREQ_CANCELLED, 0, g_list, LIST_CAP, &matched), cancelled, 1));
    CHECK_EQ_U64(test, payreq_list(&g_desk.slice, 9, 0, g_list, LIST_CAP, &matched), 0);
    CHECK_EQ_U64(test, matched, 0);
}

static void t_skip_and_cap_page_the_list_while_matched_counts_all(ctest_t *test) {
    static const uint32_t page[] = {4, 3};
    static const uint32_t open_tail[] = {1};
    size_t matched = 0;
    CHECK(test, six_requests());
    CHECK(test, listed(payreq_list(&g_desk.slice, 0, 2, g_list, 2, &matched), page, 2));
    CHECK_EQ_U64(test, matched, 6);
    CHECK(test, listed(payreq_list(&g_desk.slice, PAYREQ_REQUESTED, 2, g_list, LIST_CAP, &matched), open_tail, 1));
    CHECK_EQ_U64(test, matched, 3);
    CHECK_EQ_U64(test, payreq_list(&g_desk.slice, 0, 6, g_list, LIST_CAP, &matched), 0);
    CHECK_EQ_U64(test, matched, 6);
    CHECK_EQ_U64(test, payreq_list(&g_desk.slice, 0, 0, g_list, 0, &matched), 0);
    CHECK_EQ_U64(test, matched, 6);
    CHECK_EQ_U64(test, payreq_list(&g_desk.slice, 0, 0, g_list, LIST_CAP, NULL), 6);
}

static void t_null_inputs_list_nothing(ctest_t *test) {
    size_t matched = 5;
    CHECK(test, six_requests());
    CHECK_EQ_U64(test, payreq_list(NULL, 0, 0, g_list, LIST_CAP, &matched), 0);
    CHECK_EQ_U64(test, matched, 0);
    matched = 5;
    CHECK_EQ_U64(test, payreq_list(&g_desk.slice, 0, 0, NULL, LIST_CAP, &matched), 0);
    CHECK_EQ_U64(test, matched, 0);
    CHECK(test, payreq_get(NULL, 1) == NULL);
    CHECK(test, payreq_get(&g_desk.slice, 0) == NULL);
    CHECK(test, payreq_get(&g_desk.slice, 7) == NULL);
    CHECK_EQ_U64(test, payreq_count(NULL), 0);
    CHECK(test, !payreq_full(NULL));
    CHECK(test, prfx_is(payreq_reason(NULL, 1), ""));
    CHECK(test, !payreq_reason_complete(NULL, 1));
    CHECK(test, !payreq_reason_complete(&g_desk.texts, 0));
    CHECK(test, prfx_is(payreq_reason(&g_desk.texts, 1), k_reason));
}

static void t_overdue_starts_the_day_after_the_due_day(ctest_t *test) {
    int32_t today = prfx_today();
    CHECK(test, six_requests());
    CHECK_EQ_U64(test, payreq_next_overdue(&g_desk.slice, today + 1, 0), 0);
    CHECK_EQ_U64(test, payreq_next_overdue(&g_desk.slice, today + 2, 0), 1);
    CHECK_EQ_U64(test, payreq_next_overdue(&g_desk.slice, today + 2, 1), 0);
}

static void t_overdue_skips_paid_and_cancelled_and_walks_upwards(ctest_t *test) {
    int32_t late = prfx_today() + 30;
    CHECK(test, six_requests());
    CHECK_EQ_U64(test, payreq_next_overdue(&g_desk.slice, late, 0), 1);
    CHECK_EQ_U64(test, payreq_next_overdue(&g_desk.slice, late, 1), 4);
    CHECK_EQ_U64(test, payreq_next_overdue(&g_desk.slice, late, 4), 6);
    CHECK_EQ_U64(test, payreq_next_overdue(&g_desk.slice, late, 6), 0);
    CHECK_EQ_U64(test, payreq_next_overdue(&g_desk.slice, late, UINT32_MAX), 0);
    CHECK_EQ_U64(test, payreq_next_overdue(NULL, late, 0), 0);
}

CTEST_SUITE("payreq_select",
    {"all_requests_are_listed_newest_first", t_all_requests_are_listed_newest_first},
    {"a_status_filter_keeps_only_that_status", t_a_status_filter_keeps_only_that_status},
    {"skip_and_cap_page_the_list_while_matched_counts_all", t_skip_and_cap_page_the_list_while_matched_counts_all},
    {"null_inputs_list_nothing", t_null_inputs_list_nothing},
    {"overdue_starts_the_day_after_the_due_day", t_overdue_starts_the_day_after_the_due_day},
    {"overdue_skips_paid_and_cancelled_and_walks_upwards", t_overdue_skips_paid_and_cancelled_and_walks_upwards})
