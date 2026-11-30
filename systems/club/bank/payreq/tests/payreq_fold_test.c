#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/payreq/tests/prfx.h"

enum { AMOUNT = 7300, REASON_LEN = 30 };

static const char k_reason[] = "Glass washer service, May 2026";

enum { FACTS_MAX = 6 };

static prfx_desk_t g_desk;
static prfx_desk_t g_once;
static ev_t g_facts[FACTS_MAX];

static void fold_all(size_t count) {
    size_t position;
    for (position = 0; position < count && position < FACTS_MAX; position++) prfx_fold(&g_desk, &g_facts[position]);
}

static ev_t added(uint32_t request) {
    payreq_request_t made = prfx_request(AMOUNT, prfx_today() + 1, REASON_LEN, prfx_iban_nl);
    made.request = request;
    return prfx_ev(PAYREQ_ADDED, &made, sizeof made);
}

static ev_t marked(uint32_t request) {
    payreq_paid_t paid = prfx_paid(request, prfx_today());
    return prfx_ev(PAYREQ_PAYMENT_MARKED, &paid, sizeof paid);
}

static ev_t cancelled(uint32_t request) {
    payreq_cancel_t cancel = prfx_cancel(request);
    return prfx_ev(PAYREQ_CANCEL_RECORDED, &cancel, sizeof cancel);
}

static ev_t reason_part(uint32_t request, size_t part) {
    textparts_part_t piece = prfx_part(request, k_reason, part);
    return prfx_ev(PAYREQ_REASON_SET, &piece, sizeof piece);
}

static bool desks_equal(void) {
    return memcmp(&g_desk, &g_once, sizeof g_desk) == 0;
}

static void t_added_writes_the_record_and_its_text_length(ctest_t *test) {
    ev_t fact = added(1);
    const payreq_record_t *record;
    memset(&g_desk, 0, sizeof g_desk);
    prfx_fold(&g_desk, &fact);
    record = payreq_get(&g_desk.slice, 1);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record->request, 1);
    CHECK_EQ_U64(test, record->requested_by, PRFX_PERSON);
    CHECK_EQ_I64(test, record->requested_utc, PRFX_NOW_UTC);
    CHECK_EQ_I64(test, record->amount_cents, AMOUNT);
    CHECK_EQ_I64(test, record->due_day, prfx_today() + 1);
    CHECK_EQ_U64(test, record->status, PAYREQ_REQUESTED);
    CHECK_EQ_U64(test, record->iban_len, strlen(prfx_iban_nl));
    CHECK_EQ_MEM(test, record->iban, record->iban_len, prfx_iban_nl, strlen(prfx_iban_nl));
    CHECK_EQ_U64(test, g_desk.texts.texts[0].reason_len, REASON_LEN);
    CHECK_EQ_U64(test, g_desk.slice.n_requests, 1);
}

static void t_every_fact_applied_twice_equals_once(ctest_t *test) {
    size_t position;
    g_facts[0] = added(1);
    g_facts[1] = added(2);
    g_facts[2] = reason_part(1, 0);
    g_facts[3] = marked(1);
    g_facts[4] = cancelled(2);
    g_facts[5] = reason_part(2, 0);
    memset(&g_desk, 0, sizeof g_desk);
    memset(&g_once, 0, sizeof g_once);
    for (position = 0; position < FACTS_MAX; position++) {
        prfx_fold(&g_once, &g_facts[position]);
        prfx_fold(&g_desk, &g_facts[position]);
        prfx_fold(&g_desk, &g_facts[position]);
    }
    CHECK(test, desks_equal());
    CHECK_EQ_U64(test, g_desk.slice.n_rejected, 0);
    CHECK_EQ_U64(test, g_desk.texts.n_refused, 0);
    CHECK(test, payreq_reason_complete(&g_desk.texts, 1));
}

static void t_an_added_out_of_order_only_counts(ctest_t *test) {
    ev_t first = added(1), skipping = added(3), zero = added(0);
    memset(&g_desk, 0, sizeof g_desk);
    prfx_fold(&g_desk, &first);
    prfx_fold(&g_desk, &skipping);
    prfx_fold(&g_desk, &zero);
    CHECK_EQ_U64(test, g_desk.slice.n_requests, 1);
    CHECK_EQ_U64(test, g_desk.slice.n_rejected, 2);
    CHECK(test, payreq_get(&g_desk.slice, 3) == NULL);
}

static void t_closing_a_missing_or_closed_record_only_counts(ctest_t *test) {
    g_facts[0] = added(1);
    g_facts[1] = marked(2);
    g_facts[2] = cancelled(2);
    g_facts[3] = cancelled(1);
    g_facts[4] = marked(1);
    memset(&g_desk, 0, sizeof g_desk);
    fold_all(5);
    CHECK_EQ_U64(test, g_desk.slice.n_rejected, 3);
    CHECK_EQ_U64(test, payreq_status(&g_desk.slice, 1, NULL), PAYREQ_CANCELLED);
}

static void t_a_rejection_fact_is_counted(ctest_t *test) {
    payreq_rejected_t rejected = {0, PAYREQ_REQUEST, PAYREQ_REJECT_BAD_IBAN, {0}};
    ev_t fact = prfx_ev(PAYREQ_REJECTED, &rejected, sizeof rejected);
    memset(&g_desk, 0, sizeof g_desk);
    prfx_fold(&g_desk, &fact);
    CHECK_EQ_U64(test, g_desk.slice.n_rejected, 1);
    CHECK_EQ_U64(test, g_desk.slice.n_requests, 0);
}

static void t_a_text_part_without_its_request_is_refused(ctest_t *test) {
    ev_t orphan = reason_part(4, 0), first = added(1), late = reason_part(1, 1);
    memset(&g_desk, 0, sizeof g_desk);
    prfx_fold(&g_desk, &orphan);
    prfx_fold(&g_desk, &first);
    prfx_fold(&g_desk, &late);
    CHECK_EQ_U64(test, g_desk.texts.n_refused, 2);
    CHECK(test, !payreq_reason_complete(&g_desk.texts, 1));
}

static void t_a_second_added_with_another_length_is_refused_by_the_texts(ctest_t *test) {
    ev_t first = added(1), part = reason_part(1, 0);
    payreq_request_t other = prfx_request(AMOUNT, prfx_today() + 1, REASON_LEN + 5, prfx_iban_nl);
    ev_t changed;
    other.request = 1;
    changed = prfx_ev(PAYREQ_ADDED, &other, sizeof other);
    memset(&g_desk, 0, sizeof g_desk);
    prfx_fold(&g_desk, &first);
    prfx_fold(&g_desk, &part);
    prfx_fold(&g_desk, &changed);
    CHECK_EQ_U64(test, g_desk.texts.n_refused, 1);
    CHECK(test, prfx_is(payreq_reason(&g_desk.texts, 1), k_reason));
}

static void t_unknown_types_and_null_arguments_change_nothing(ctest_t *test) {
    payreq_request_t request = prfx_request(AMOUNT, prfx_today(), REASON_LEN, prfx_iban_bg);
    ev_t command = prfx_ev(PAYREQ_REQUEST, &request, sizeof request);
    ev_t fact = added(1);
    memset(&g_desk, 0, sizeof g_desk);
    memset(&g_once, 0, sizeof g_once);
    prfx_fold(&g_desk, &command);
    payreq_fold(NULL, &fact);
    payreq_fold(&g_desk.slice, NULL);
    payreq_texts_fold(NULL, &fact);
    payreq_texts_fold(&g_desk.texts, NULL);
    CHECK(test, desks_equal());
}

CTEST_SUITE("payreq_fold",
    {"added_writes_the_record_and_its_text_length", t_added_writes_the_record_and_its_text_length},
    {"every_fact_applied_twice_equals_once", t_every_fact_applied_twice_equals_once},
    {"an_added_out_of_order_only_counts", t_an_added_out_of_order_only_counts},
    {"closing_a_missing_or_closed_record_only_counts", t_closing_a_missing_or_closed_record_only_counts},
    {"a_rejection_fact_is_counted", t_a_rejection_fact_is_counted},
    {"a_text_part_without_its_request_is_refused", t_a_text_part_without_its_request_is_refused},
    {"a_second_added_with_another_length_is_refused_by_the_texts",
     t_a_second_added_with_another_length_is_refused_by_the_texts},
    {"unknown_types_and_null_arguments_change_nothing", t_unknown_types_and_null_arguments_change_nothing})
