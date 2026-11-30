#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/payreq/tests/prfx.h"

enum { AMOUNT = 61000 };

static const char k_reason[] = "Sound rental November";

static prfx_desk_t g_desk;
static ev_t g_out[PRFX_FACTS_CAP];

static uint32_t start(void) {
    memset(&g_desk, 0, sizeof g_desk);
    return prfx_open(&g_desk, AMOUNT, prfx_today() + 2, k_reason);
}

static unsigned mark(const payreq_paid_t *paid) {
    return prfx_run(&g_desk, PAYREQ_MARK_PAID, paid, sizeof *paid, g_out);
}

static unsigned cancel(const payreq_cancel_t *cancel) {
    return prfx_run(&g_desk, PAYREQ_CANCEL, cancel, sizeof *cancel, g_out);
}

static bool refused(unsigned emitted, uint16_t command, uint32_t request, uint8_t reason) {
    return prfx_refused_with(emitted, g_out, reason) && prfx_rejected(&g_out[0]).request == request &&
           prfx_rejected(&g_out[0]).command == command;
}

static bool mark_refused(payreq_paid_t paid, uint8_t reason) {
    return refused(mark(&paid), PAYREQ_MARK_PAID, paid.request, reason) &&
           payreq_get(&g_desk.slice, 1)->status == PAYREQ_REQUESTED;
}

static void t_marking_paid_records_who_when_and_the_paid_day(ctest_t *test) {
    uint32_t request = start();
    payreq_paid_t paid = prfx_paid(request, prfx_today() - 1);
    const payreq_record_t *record;
    CHECK_EQ_U64(test, mark(&paid), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, PAYREQ_PAYMENT_MARKED);
    CHECK_EQ_MEM(test, g_out[0].p.b, sizeof paid, &paid, sizeof paid);
    record = payreq_get(&g_desk.slice, request);
    CHECK_EQ_U64(test, record->status, PAYREQ_PAID);
    CHECK_EQ_I64(test, record->paid_day, prfx_today() - 1);
    CHECK_EQ_U64(test, record->paid_by, PAYREQ_PAID_BY_PERSON);
    CHECK_EQ_U64(test, record->closed_by, PRFX_PERSON + 1);
    CHECK_EQ_I64(test, record->closed_utc, PRFX_NOW_UTC + 600);
    CHECK_EQ_I64(test, record->amount_cents, AMOUNT);
}

static void t_paid_again_or_cancelled_after_paid_is_not_requested(ctest_t *test) {
    uint32_t request = start();
    payreq_paid_t paid = prfx_paid(request, prfx_today());
    payreq_cancel_t cancelling = prfx_cancel(request);
    CHECK_EQ_U64(test, mark(&paid), 1);
    CHECK(test, refused(mark(&paid), PAYREQ_MARK_PAID, request, PAYREQ_REJECT_NOT_REQUESTED));
    CHECK(test, refused(cancel(&cancelling), PAYREQ_CANCEL, request, PAYREQ_REJECT_NOT_REQUESTED));
    CHECK_EQ_U64(test, payreq_status(&g_desk.slice, request, NULL), PAYREQ_PAID);
    CHECK_EQ_U64(test, g_desk.slice.n_rejected, 2);
}

static void t_cancelling_closes_the_request_once(ctest_t *test) {
    uint32_t request = start();
    payreq_cancel_t cancelling = prfx_cancel(request);
    payreq_paid_t paid = prfx_paid(request, prfx_today());
    const payreq_record_t *record;
    CHECK_EQ_U64(test, cancel(&cancelling), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, PAYREQ_CANCEL_RECORDED);
    record = payreq_get(&g_desk.slice, request);
    CHECK_EQ_U64(test, record->status, PAYREQ_CANCELLED);
    CHECK_EQ_U64(test, record->closed_by, PRFX_PERSON + 2);
    CHECK_EQ_I64(test, record->closed_utc, PRFX_NOW_UTC + 900);
    CHECK(test, refused(cancel(&cancelling), PAYREQ_CANCEL, request, PAYREQ_REJECT_NOT_REQUESTED));
    CHECK(test, refused(mark(&paid), PAYREQ_MARK_PAID, request, PAYREQ_REJECT_NOT_REQUESTED));
}

static void t_mark_field_errors_are_bad_field(ctest_t *test) {
    uint32_t request = start();
    payreq_paid_t paid = prfx_paid(request, prfx_today());
    paid.marked_by = 0;
    CHECK(test, mark_refused(paid, PAYREQ_REJECT_BAD_FIELD));
    paid = prfx_paid(request, prfx_today());
    paid.paid_by = 0;
    CHECK(test, mark_refused(paid, PAYREQ_REJECT_BAD_FIELD));
    paid.paid_by = PAYREQ_PAID_BY_WALLET + 1;
    CHECK(test, mark_refused(paid, PAYREQ_REJECT_BAD_FIELD));
    paid.paid_by = PAYREQ_PAID_BY_WALLET;
    CHECK(test, mark_refused(paid, PAYREQ_REJECT_BAD_FIELD));
    paid.paid_by = PAYREQ_PAID_BY_PERSON;
    paid.txn[3] = 0x5D;
    CHECK(test, mark_refused(paid, PAYREQ_REJECT_BAD_FIELD));
    paid = prfx_paid(request, prfx_today());
    paid.reserved[2] = 1;
    CHECK(test, mark_refused(paid, PAYREQ_REJECT_BAD_FIELD));
    paid = prfx_paid(request + 9, prfx_today());
    paid.marked_by = 0;
    CHECK(test, mark_refused(paid, PAYREQ_REJECT_BAD_FIELD));
}

static void t_a_wallet_payment_keeps_its_transaction(ctest_t *test) {
    uint32_t request = start();
    payreq_paid_t paid = prfx_paid(request, prfx_today());
    paid.paid_by = PAYREQ_PAID_BY_WALLET;
    memset(paid.txn, 0x3C, sizeof paid.txn);
    CHECK_EQ_U64(test, mark(&paid), 1);
    CHECK_EQ_U64(test, payreq_get(&g_desk.slice, request)->paid_by, PAYREQ_PAID_BY_WALLET);
    CHECK_EQ_MEM(test, payreq_get(&g_desk.slice, request)->txn, CLUB_ID_BYTES, paid.txn, CLUB_ID_BYTES);
}

static void t_mark_for_no_such_request_is_unknown(ctest_t *test) {
    uint32_t request = start();
    CHECK(test, mark_refused(prfx_paid(0, prfx_today()), PAYREQ_REJECT_UNKNOWN));
    CHECK(test, mark_refused(prfx_paid(request + 1, prfx_today()), PAYREQ_REJECT_UNKNOWN));
}

static void t_mark_dates_out_of_range_or_after_the_marking_day_are_bad_date(ctest_t *test) {
    uint32_t request = start();
    payreq_paid_t paid = prfx_paid(request, prfx_today());
    paid.marked_utc = 0;
    CHECK(test, mark_refused(paid, PAYREQ_REJECT_BAD_DATE));
    paid = prfx_paid(request, prfx_today() + 1);
    CHECK(test, mark_refused(paid, PAYREQ_REJECT_BAD_DATE));
    paid = prfx_paid(request, PAYREQ_DAY_MIN - 1);
    CHECK(test, mark_refused(paid, PAYREQ_REJECT_BAD_DATE));
    paid = prfx_paid(request, PAYREQ_DAY_MIN);
    CHECK_EQ_U64(test, mark(&paid), 1);
}

static void t_cancel_errors_follow_the_check_order(ctest_t *test) {
    uint32_t request = start();
    payreq_cancel_t cancelling = prfx_cancel(request + 3);
    cancelling.cancelled_by = 0;
    CHECK(test, refused(cancel(&cancelling), PAYREQ_CANCEL, request + 3, PAYREQ_REJECT_BAD_FIELD));
    cancelling.cancelled_by = PRFX_PERSON;
    CHECK(test, refused(cancel(&cancelling), PAYREQ_CANCEL, request + 3, PAYREQ_REJECT_UNKNOWN));
    cancelling = prfx_cancel(request);
    cancelling.cancelled_utc = 0;
    CHECK(test, refused(cancel(&cancelling), PAYREQ_CANCEL, request, PAYREQ_REJECT_BAD_DATE));
    CHECK_EQ_U64(test, payreq_status(&g_desk.slice, request, NULL), PAYREQ_REQUESTED);
}

static void t_status_reports_each_state_and_the_paid_day(ctest_t *test) {
    payreq_paid_t paid;
    payreq_cancel_t cancelling;
    int32_t paid_day = 99;
    CHECK_EQ_U64(test, start(), 1);
    CHECK_EQ_U64(test, prfx_open(&g_desk, AMOUNT, prfx_today(), k_reason), 2);
    CHECK_EQ_U64(test, prfx_open(&g_desk, AMOUNT, prfx_today(), k_reason), 3);
    paid = prfx_paid(2, prfx_today() - 4);
    cancelling = prfx_cancel(3);
    CHECK_EQ_U64(test, mark(&paid), 1);
    CHECK_EQ_U64(test, cancel(&cancelling), 1);
    CHECK_EQ_U64(test, payreq_status(&g_desk.slice, 1, &paid_day), PAYREQ_REQUESTED);
    CHECK_EQ_I64(test, paid_day, 0);
    CHECK_EQ_U64(test, payreq_status(&g_desk.slice, 2, &paid_day), PAYREQ_PAID);
    CHECK_EQ_I64(test, paid_day, prfx_today() - 4);
    CHECK_EQ_U64(test, payreq_status(&g_desk.slice, 3, &paid_day), PAYREQ_CANCELLED);
    CHECK_EQ_I64(test, paid_day, 0);
    paid_day = 99;
    CHECK_EQ_U64(test, payreq_status(&g_desk.slice, 4, &paid_day), PAYREQ_UNKNOWN);
    CHECK_EQ_I64(test, paid_day, 0);
    CHECK_EQ_U64(test, payreq_status(&g_desk.slice, 0, NULL), PAYREQ_UNKNOWN);
    CHECK_EQ_U64(test, payreq_status(NULL, 1, &paid_day), PAYREQ_UNKNOWN);
}

CTEST_SUITE("payreq_close",
    {"marking_paid_records_who_when_and_the_paid_day", t_marking_paid_records_who_when_and_the_paid_day},
    {"paid_again_or_cancelled_after_paid_is_not_requested", t_paid_again_or_cancelled_after_paid_is_not_requested},
    {"cancelling_closes_the_request_once", t_cancelling_closes_the_request_once},
    {"mark_field_errors_are_bad_field", t_mark_field_errors_are_bad_field},
    {"a_wallet_payment_keeps_its_transaction", t_a_wallet_payment_keeps_its_transaction},
    {"mark_for_no_such_request_is_unknown", t_mark_for_no_such_request_is_unknown},
    {"mark_dates_out_of_range_or_after_the_marking_day_are_bad_date",
     t_mark_dates_out_of_range_or_after_the_marking_day_are_bad_date},
    {"cancel_errors_follow_the_check_order", t_cancel_errors_follow_the_check_order},
    {"status_reports_each_state_and_the_paid_day", t_status_reports_each_state_and_the_paid_day})
