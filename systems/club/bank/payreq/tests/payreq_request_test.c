#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/payreq/tests/prfx.h"

enum { REASON_LEN = 24, AMOUNT = 24580 };

static prfx_desk_t g_desk;
static ev_t g_out[PRFX_FACTS_CAP];

static payreq_request_t valid(void) {
    return prfx_request(AMOUNT, prfx_today() + 5, REASON_LEN, prfx_iban_bg);
}

static unsigned ask(const payreq_request_t *request) {
    return prfx_run(&g_desk, PAYREQ_REQUEST, request, sizeof *request, g_out);
}

static bool refused(payreq_request_t request, uint8_t reason) {
    memset(&g_desk, 0, sizeof g_desk);
    return prfx_refused_with(ask(&request), g_out, reason) && prfx_rejected(&g_out[0]).request == 0 &&
           prfx_rejected(&g_out[0]).command == PAYREQ_REQUEST && g_desk.slice.n_requests == 0;
}

static bool accepted(payreq_request_t request) {
    memset(&g_desk, 0, sizeof g_desk);
    return prfx_added_as(ask(&request), g_out, 1) && g_desk.slice.n_requests == 1;
}

static void t_a_valid_request_is_added_with_the_next_id(ctest_t *test) {
    payreq_request_t request = valid();
    ev_t command = prfx_ev(PAYREQ_REQUEST, &request, sizeof request);
    payreq_request_t added;
    memset(&g_desk, 0, sizeof g_desk);
    command.h.corr = 31;
    command.h.mono_ms = 9000;
    CHECK_EQ_U64(test, prfx_deliver(&g_desk, &command, g_out), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, PAYREQ_ADDED);
    CHECK_EQ_U64(test, g_out[0].h.corr, 31);
    CHECK_EQ_U64(test, g_out[0].h.mono_ms, 9000);
    CHECK(test, ev_get(&g_out[0], prfx_row(PAYREQ_ADDED), &added, sizeof added));
    request.request = 1;
    CHECK_EQ_MEM(test, &added, sizeof added, &request, sizeof request);
    request = valid();
    CHECK(test, prfx_added_as(ask(&request), g_out, 2));
    CHECK_EQ_U64(test, payreq_count(&g_desk.slice), 2);
}

static void t_field_errors_are_bad_field(ctest_t *test) {
    payreq_request_t request = valid();
    request.request = 4;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_FIELD));
    request = valid();
    request.requested_by = 0;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_FIELD));
    request = valid();
    request.reason_len = 0;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_FIELD));
    request.reason_len = PAYREQ_REASON_MAX + 1;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_FIELD));
    request.reason_len = PAYREQ_REASON_MAX;
    CHECK(test, accepted(request));
    request = valid();
    request.reserved = 1;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_FIELD));
    request = valid();
    request.reserved2[9] = 1;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_FIELD));
}

static void t_iban_errors_are_bad_iban(ctest_t *test) {
    payreq_request_t request = valid();
    request.iban_len = WALLET_IBAN_MIN - 1;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_IBAN));
    request.iban_len = WALLET_IBAN_MAX + 1;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_IBAN));
    request = valid();
    request.iban[request.iban_len + 2] = 'X';
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_IBAN));
    request = valid();
    request.iban[21] = request.iban[21] == '3' ? '4' : '3';
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_IBAN));
    request = valid();
    request.iban[4] = 'p';
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_IBAN));
}

static void t_ibans_of_several_countries_are_accepted(ctest_t *test) {
    CHECK(test, accepted(prfx_request(AMOUNT, prfx_today(), REASON_LEN, prfx_iban_bg)));
    CHECK(test, accepted(prfx_request(AMOUNT, prfx_today(), REASON_LEN, prfx_iban_de)));
    CHECK(test, accepted(prfx_request(AMOUNT, prfx_today(), REASON_LEN, prfx_iban_nl)));
    CHECK(test, accepted(prfx_request(AMOUNT, prfx_today(), REASON_LEN, prfx_iban_longest)));
    CHECK_EQ_U64(test, payreq_get(&g_desk.slice, 1)->iban_len, WALLET_IBAN_MAX);
}

static void t_amounts_outside_one_cent_to_the_maximum_are_bad_amount(ctest_t *test) {
    payreq_request_t request = valid();
    request.amount_cents = 0;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_AMOUNT));
    request.amount_cents = -500;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_AMOUNT));
    request.amount_cents = PAYREQ_MAX_CENTS + 1;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_AMOUNT));
    request.amount_cents = PAYREQ_MAX_CENTS;
    CHECK(test, accepted(request));
    request.amount_cents = 1;
    CHECK(test, accepted(request));
}

static void t_dates_out_of_range_or_before_today_are_bad_date(ctest_t *test) {
    payreq_request_t request = valid();
    request.requested_utc = 0;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_DATE));
    request = valid();
    request.due_day = prfx_today() - 1;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_DATE));
    request.due_day = PAYREQ_DAY_MAX + 1;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_DATE));
    request.due_day = PAYREQ_DAY_MAX;
    CHECK(test, accepted(request));
    request.requested_utc = 86400;
    request.due_day = PAYREQ_DAY_MIN - 1;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_DATE));
    request = valid();
    request.due_day = prfx_today();
    CHECK(test, accepted(request));
}

static void t_the_first_failing_check_names_the_reason(ctest_t *test) {
    payreq_request_t request = valid();
    request.requested_by = 0;
    request.iban_len = 3;
    request.amount_cents = 0;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_FIELD));
    request.requested_by = PRFX_PERSON;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_IBAN));
    request = valid();
    request.amount_cents = 0;
    request.due_day = 0;
    CHECK(test, refused(request, PAYREQ_REJECT_BAD_AMOUNT));
}

static void t_wrong_inputs_produce_nothing(ctest_t *test) {
    payreq_request_t request = valid();
    ev_t command = prfx_ev(PAYREQ_REQUEST, &request, sizeof request);
    ev_t fact = prfx_ev(PAYREQ_ADDED, &request, sizeof request);
    const void *slices[2] = {&g_desk.slice, NULL};
    rx_emit_t emit = {g_out, 0, PRFX_FACTS_CAP};
    memset(&g_desk, 0, sizeof g_desk);
    command.h.ver = PAYREQ_TYPE_VERSION + 1;
    CHECK_EQ_U64(test, prfx_react(&g_desk, &command, g_out), 0);
    CHECK_EQ_U64(test, prfx_react(&g_desk, &fact, g_out), 0);
    command.h.ver = PAYREQ_TYPE_VERSION;
    payreq_react(slices, &command, &emit);
    payreq_react(NULL, &command, &emit);
    slices[1] = &g_desk.texts;
    payreq_react(slices, NULL, &emit);
    payreq_react(slices, &command, NULL);
    CHECK_EQ_U64(test, emit.n, 0);
}

CTEST_SUITE("payreq_request",
    {"a_valid_request_is_added_with_the_next_id", t_a_valid_request_is_added_with_the_next_id},
    {"field_errors_are_bad_field", t_field_errors_are_bad_field},
    {"iban_errors_are_bad_iban", t_iban_errors_are_bad_iban},
    {"ibans_of_several_countries_are_accepted", t_ibans_of_several_countries_are_accepted},
    {"amounts_outside_one_cent_to_the_maximum_are_bad_amount",
     t_amounts_outside_one_cent_to_the_maximum_are_bad_amount},
    {"dates_out_of_range_or_before_today_are_bad_date", t_dates_out_of_range_or_before_today_are_bad_date},
    {"the_first_failing_check_names_the_reason", t_the_first_failing_check_names_the_reason},
    {"wrong_inputs_produce_nothing", t_wrong_inputs_produce_nothing})
