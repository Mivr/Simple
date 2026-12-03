#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { AMOUNT = 4400, LIST_CAP = 8 };

static const char reason_text[] = "Cleaning supplies";

static const money_bank_request *listed[LIST_CAP];

static bool close_paid(uint32_t request) {
    bank_payreq_payment_marked paid = money_bank_bench_paid(request, money_bank_bench_today());
    return money_bank_bench_direct_fold(BANK_PAYREQ_PAYMENT_MARKED, &paid, sizeof paid);
}

static bool close_cancelled(uint32_t request) {
    bank_payreq_cancel_recorded cancelled = money_bank_bench_cancelled(request);
    return money_bank_bench_direct_fold(BANK_PAYREQ_CANCEL_RECORDED, &cancelled, sizeof cancelled);
}

static bool six_requests(void) {
    money_bank_bench_direct_reset();
    for (int32_t made = 1; made <= 6; made++) {
        if (money_bank_bench_direct_open(AMOUNT + made, money_bank_bench_today() + made, reason_text) != (uint32_t)made) {
            return false;
        }
    }
    return close_paid(2) && close_cancelled(3) && close_paid(5);
}

static bool listed_as(size_t written, const uint32_t *expected, size_t count) {
    if (written != count) return false;
    for (size_t position = 0; position < count; position++) {
        if (listed[position]->request != expected[position]) return false;
    }
    return true;
}

static size_t list(uint8_t status, size_t skip, size_t cap, size_t *matched) {
    money_bank_request_page page = {.status = status, .skip = skip, .out = listed, .cap = cap, .matched = 99};
    size_t written = money_bank_requests_list(money_bank_bench_direct(), &page);
    *matched = page.matched;
    return written;
}

static void t_all_requests_are_listed_newest_first(ctest_t *test) {
    static const uint32_t expected[] = {6, 5, 4, 3, 2, 1};
    size_t matched = 0;
    CHECK(test, six_requests());
    CHECK(test, listed_as(list(0, 0, LIST_CAP, &matched), expected, 6));
    CHECK_EQ_U64(test, matched, 6);
}

static void t_a_status_filter_keeps_only_that_status(ctest_t *test) {
    static const uint32_t open[] = {6, 4, 1};
    static const uint32_t paid[] = {5, 2};
    static const uint32_t cancelled[] = {3};
    size_t matched = 0;
    CHECK(test, six_requests());
    CHECK(test, listed_as(list(MONEY_BANK_REQUESTED, 0, LIST_CAP, &matched), open, 3));
    CHECK_EQ_U64(test, matched, 3);
    CHECK(test, listed_as(list(MONEY_BANK_PAID, 0, LIST_CAP, &matched), paid, 2));
    CHECK(test, listed_as(list(MONEY_BANK_CANCELLED, 0, LIST_CAP, &matched), cancelled, 1));
    CHECK_EQ_U64(test, list(9, 0, LIST_CAP, &matched), 0);
    CHECK_EQ_U64(test, matched, 0);
}

static void t_skip_and_cap_page_the_list_while_matched_counts_all(ctest_t *test) {
    static const uint32_t page[] = {4, 3};
    static const uint32_t open_tail[] = {1};
    size_t matched = 0;
    CHECK(test, six_requests());
    CHECK(test, listed_as(list(0, 2, 2, &matched), page, 2));
    CHECK_EQ_U64(test, matched, 6);
    CHECK(test, listed_as(list(MONEY_BANK_REQUESTED, 2, LIST_CAP, &matched), open_tail, 1));
    CHECK_EQ_U64(test, matched, 3);
    CHECK_EQ_U64(test, list(0, 6, LIST_CAP, &matched), 0);
    CHECK_EQ_U64(test, matched, 6);
    CHECK_EQ_U64(test, list(0, 0, 0, &matched), 0);
    CHECK_EQ_U64(test, matched, 6);
}

static void t_null_inputs_list_nothing(ctest_t *test) {
    money_bank_request_page page = {.status = 0, .skip = 0, .out = listed, .cap = LIST_CAP, .matched = 5};
    const money_bank_bank *state = money_bank_bench_direct();
    CHECK(test, six_requests());
    CHECK_EQ_U64(test, money_bank_requests_list(NULL, &page), 0);
    CHECK_EQ_U64(test, page.matched, 0);
    page.matched = 5;
    page.out = NULL;
    CHECK_EQ_U64(test, money_bank_requests_list(state, &page), 0);
    CHECK_EQ_U64(test, page.matched, 0);
    CHECK_EQ_U64(test, money_bank_requests_list(state, NULL), 0);
    CHECK(test, money_bank_request_of(NULL, 1) == NULL);
    CHECK(test, money_bank_request_of(state, 0) == NULL);
    CHECK(test, money_bank_request_of(state, 7) == NULL);
}

static void t_counts_and_reasons_read_empty_without_a_state(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    CHECK(test, six_requests());
    CHECK_EQ_U64(test, money_bank_request_count(NULL), 0);
    CHECK_EQ_U64(test, money_bank_request_count(state), 6);
    CHECK(test, !money_bank_requests_full(NULL));
    CHECK(test, !money_bank_requests_full(state));
    CHECK(test, money_bank_bench_is(money_bank_reason(NULL, 1), ""));
    CHECK(test, !money_bank_reason_complete(NULL, 1));
    CHECK(test, !money_bank_reason_complete(state, 0));
    CHECK(test, money_bank_bench_is(money_bank_reason(state, 1), reason_text));
    CHECK_EQ_U64(test, money_bank_reason_room(NULL), 0);
}

static void t_the_status_of_a_request_carries_the_paid_day(ctest_t *test) {
    int32_t paid_day = -1;
    const money_bank_bank *state = money_bank_bench_direct();
    CHECK(test, six_requests());
    CHECK_EQ_U64(test, money_bank_request_state(state, 2, &paid_day), MONEY_BANK_PAID);
    CHECK_EQ_I64(test, paid_day, money_bank_bench_today());
    CHECK_EQ_U64(test, money_bank_request_state(state, 1, &paid_day), MONEY_BANK_REQUESTED);
    CHECK_EQ_I64(test, paid_day, 0);
    CHECK_EQ_U64(test, money_bank_request_state(state, 3, NULL), MONEY_BANK_CANCELLED);
    CHECK_EQ_U64(test, money_bank_request_state(state, 7, &paid_day), MONEY_BANK_REQUEST_UNKNOWN);
    CHECK_EQ_U64(test, money_bank_request_state(NULL, 1, NULL), MONEY_BANK_REQUEST_UNKNOWN);
}

static void t_overdue_starts_the_day_after_the_due_day(ctest_t *test) {
    int32_t today = money_bank_bench_today();
    CHECK(test, six_requests());
    CHECK_EQ_U64(test, money_bank_next_overdue(money_bank_bench_direct(), today + 1, 0), 0);
    CHECK_EQ_U64(test, money_bank_next_overdue(money_bank_bench_direct(), today + 2, 0), 1);
    CHECK_EQ_U64(test, money_bank_next_overdue(money_bank_bench_direct(), today + 2, 1), 0);
}

static void t_overdue_skips_paid_and_cancelled_and_walks_upwards(ctest_t *test) {
    int32_t late = money_bank_bench_today() + 30;
    const money_bank_bank *state = money_bank_bench_direct();
    CHECK(test, six_requests());
    CHECK_EQ_U64(test, money_bank_next_overdue(state, late, 0), 1);
    CHECK_EQ_U64(test, money_bank_next_overdue(state, late, 1), 4);
    CHECK_EQ_U64(test, money_bank_next_overdue(state, late, 4), 6);
    CHECK_EQ_U64(test, money_bank_next_overdue(state, late, 6), 0);
    CHECK_EQ_U64(test, money_bank_next_overdue(state, late, UINT32_MAX), 0);
    CHECK_EQ_U64(test, money_bank_next_overdue(NULL, late, 0), 0);
}

CTEST_SUITE("money_bank_request_select",
    {"all_requests_are_listed_newest_first", t_all_requests_are_listed_newest_first},
    {"a_status_filter_keeps_only_that_status", t_a_status_filter_keeps_only_that_status},
    {"skip_and_cap_page_the_list_while_matched_counts_all", t_skip_and_cap_page_the_list_while_matched_counts_all},
    {"null_inputs_list_nothing", t_null_inputs_list_nothing},
    {"counts_and_reasons_read_empty_without_a_state", t_counts_and_reasons_read_empty_without_a_state},
    {"the_status_of_a_request_carries_the_paid_day", t_the_status_of_a_request_carries_the_paid_day},
    {"overdue_starts_the_day_after_the_due_day", t_overdue_starts_the_day_after_the_due_day},
    {"overdue_skips_paid_and_cancelled_and_walks_upwards", t_overdue_skips_paid_and_cancelled_and_walks_upwards})
