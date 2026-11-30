#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static invfx_world_t g_world;
static ev_t g_out[INVFX_FACTS_CAP];

static uint16_t bit(uint8_t field) {
    return (uint16_t)(1u << (field - 1u));
}

static void reset(void) {
    memset(&g_world, 0, sizeof g_world);
}

static int32_t found_day(void) {
    return eutime_local_day(INVFX_NOW_UTC - 20 * INVFX_DAY_S, CLUB_UTC_OFFSET_S);
}

static bool notify_on(uint32_t invoice, int32_t today) {
    invoices_requests_t requests = invfx_requests(&g_world);
    return invoices_should_notify(&g_world.slice, &g_world.texts, &g_world.ledger, &requests, invoice, today);
}

static bool corrected(const invoices_reading_t *correction) {
    return invfx_answered(invfx_run(&g_world, INVOICES_CORRECT, correction, sizeof *correction, g_out), g_out,
                          INVOICES_CORRECTED);
}

static bool linked(uint32_t invoice, uint32_t request) {
    invoices_payment_t payment = invfx_payment(invoice, INVOICES_PAID_BY_REQUEST, request);
    return invfx_answered(invfx_run(&g_world, INVOICES_SET_PAYMENT, &payment, sizeof payment, g_out), g_out,
                          INVOICES_PAYMENT_SET);
}

static void t_a_printed_due_day_itself_is_not_overdue(ctest_t *test) {
    int32_t due = found_day() + 3;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, found_day() - 10, due), 1);
    CHECK(test, !notify_on(1, due));
    CHECK(test, notify_on(1, due + 1));
}

static void t_without_a_due_day_it_is_overdue_after_fourteen_days(ctest_t *test) {
    int32_t issued = found_day() - 2;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, issued, 0), 1);
    CHECK(test, !notify_on(1, issued + 14));
    CHECK(test, notify_on(1, issued + 15));
}

static void t_due_on_the_day_its_own_file_arrived_is_notified(ctest_t *test) {
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, found_day() - 10, found_day()), 1);
    CHECK(test, notify_on(1, found_day() + 1));
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 2, found_day() - 14, 0), 2);
    CHECK(test, notify_on(2, found_day() + 1));
}

static void t_due_the_day_before_its_own_file_arrived_is_never_notified(ctest_t *test) {
    int32_t today;
    reset();
    CHECK_EQ_U64(test, invfx_add_at(&g_world, 9, INVFX_NOW_UTC - 40 * INVFX_DAY_S), 1);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, found_day() - 10, found_day() - 1), 2);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 2, found_day() - 16, 0), 3);
    for (today = found_day() - 1; today <= found_day() + 70; today++) {
        CHECK(test, !notify_on(2, today));
        CHECK(test, !notify_on(3, today));
    }
}

static void t_sixty_days_past_due_is_the_last_day(ctest_t *test) {
    int32_t due = found_day() + 1;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, found_day(), due), 1);
    CHECK(test, notify_on(1, due + 60));
    CHECK(test, !notify_on(1, due + 61));
}

static void t_a_requested_payment_is_not_notified_and_a_cancelled_one_is(ctest_t *test) {
    int32_t due = found_day() + 1;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, found_day(), due), 1);
    CHECK(test, linked(1, invfx_request(&g_world, PAYREQ_REQUESTED)));
    CHECK(test, !notify_on(1, due + 1));
    invfx_set_request(&g_world, 1, PAYREQ_PAID);
    CHECK(test, !notify_on(1, due + 1));
    invfx_set_request(&g_world, 1, PAYREQ_CANCELLED);
    CHECK(test, notify_on(1, due + 1));
}

static void t_only_read_invoices_and_debit_notes_are_notified(ctest_t *test) {
    invoices_reading_t correction = invfx_correction(1, bit(INVOICES_FIELD_KIND));
    int32_t due = found_day() + 1;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, found_day(), due), 1);
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
    correction.kind = INVOICES_KIND_DEBIT_NOTE;
    CHECK(test, corrected(&correction));
    CHECK(test, notify_on(1, due + 1));
    correction.kind = INVOICES_KIND_PROFORMA;
    CHECK(test, corrected(&correction));
    CHECK(test, !notify_on(1, due + 1));
    correction.kind = INVOICES_KIND_CREDIT_NOTE;
    CHECK(test, corrected(&correction));
    CHECK(test, !notify_on(1, due + 1));
    CHECK(test, !notify_on(2, due + 1));
    CHECK(test, !notify_on(3, due + 1));
}

static void t_the_pay_state_is_asked_only_after_the_date_rules(ctest_t *test) {
    unsigned calls = 0;
    invfx_fake_requests_t fake = {{0}, &calls};
    invoices_requests_t requests = invfx_fake(&fake);
    int32_t due = found_day() + 1;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, found_day(), due), 1);
    CHECK(test, linked(1, invfx_request(&g_world, PAYREQ_REQUESTED)));
    fake.status[1] = INVOICES_REQUEST_CANCELLED;
    CHECK(test, !invoices_should_notify(&g_world.slice, &g_world.texts, &g_world.ledger, &requests, 1, due));
    CHECK(test, !invoices_should_notify(&g_world.slice, &g_world.texts, &g_world.ledger, &requests, 1, due + 61));
    CHECK_EQ_U64(test, calls, 0);
    CHECK(test, invoices_should_notify(&g_world.slice, &g_world.texts, &g_world.ledger, &requests, 1, due + 1));
    CHECK_EQ_U64(test, calls, 1);
    CHECK(test, !invoices_should_notify(NULL, &g_world.texts, &g_world.ledger, &requests, 1, due + 1));
    CHECK(test, !invoices_should_notify(&g_world.slice, NULL, &g_world.ledger, &requests, 1, due + 1));
}

CTEST_SUITE("invoices_notify",
    {"a_printed_due_day_itself_is_not_overdue", t_a_printed_due_day_itself_is_not_overdue},
    {"without_a_due_day_it_is_overdue_after_fourteen_days", t_without_a_due_day_it_is_overdue_after_fourteen_days},
    {"due_on_the_day_its_own_file_arrived_is_notified", t_due_on_the_day_its_own_file_arrived_is_notified},
    {"due_the_day_before_its_own_file_arrived_is_never_notified",
     t_due_the_day_before_its_own_file_arrived_is_never_notified},
    {"sixty_days_past_due_is_the_last_day", t_sixty_days_past_due_is_the_last_day},
    {"a_requested_payment_is_not_notified_and_a_cancelled_one_is",
     t_a_requested_payment_is_not_notified_and_a_cancelled_one_is},
    {"only_read_invoices_and_debit_notes_are_notified", t_only_read_invoices_and_debit_notes_are_notified},
    {"the_pay_state_is_asked_only_after_the_date_rules", t_the_pay_state_is_asked_only_after_the_date_rules})
