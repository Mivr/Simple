#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/payreq/tests/prfx.h"

enum { AMOUNT = 1250, REASON_LEN = 12 };

static prfx_desk_t g_desk;
static ev_t g_out[PRFX_FACTS_CAP];

static unsigned ask(void) {
    payreq_request_t request = prfx_request(AMOUNT, prfx_today() + 1, REASON_LEN, prfx_iban_de);
    return prfx_run(&g_desk, PAYREQ_REQUEST, &request, sizeof request, g_out);
}

static uint32_t fill_but_one(void) {
    uint32_t made = 0;
    memset(&g_desk, 0, sizeof g_desk);
    while (made < PAYREQ_CAP - 1u && prfx_added_as(ask(), g_out, made + 1u)) made++;
    return made;
}

static void t_the_last_free_slot_takes_id_2048(ctest_t *test) {
    CHECK_EQ_U64(test, fill_but_one(), PAYREQ_CAP - 1);
    CHECK(test, !payreq_full(&g_desk.slice));
    CHECK(test, prfx_added_as(ask(), g_out, PAYREQ_CAP));
    CHECK(test, payreq_full(&g_desk.slice));
    CHECK_EQ_U64(test, payreq_count(&g_desk.slice), PAYREQ_CAP);
    CHECK_EQ_U64(test, payreq_get(&g_desk.slice, PAYREQ_CAP)->request, PAYREQ_CAP);
    CHECK_EQ_U64(test, g_desk.texts.texts[PAYREQ_CAP - 1].reason_len, REASON_LEN);
}

static void t_a_request_beyond_2048_is_full_and_changes_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, fill_but_one(), PAYREQ_CAP - 1);
    CHECK(test, prfx_added_as(ask(), g_out, PAYREQ_CAP));
    CHECK(test, prfx_refused_with(ask(), g_out, PAYREQ_REJECT_FULL));
    CHECK_EQ_U64(test, prfx_rejected(&g_out[0]).request, 0);
    CHECK_EQ_U64(test, payreq_count(&g_desk.slice), PAYREQ_CAP);
    CHECK_EQ_U64(test, g_desk.slice.n_rejected, 1);
}

static void t_a_full_list_still_checks_the_fields_first(ctest_t *test) {
    payreq_request_t request = prfx_request(0, prfx_today() + 1, REASON_LEN, prfx_iban_de);
    CHECK_EQ_U64(test, fill_but_one(), PAYREQ_CAP - 1);
    CHECK(test, prfx_added_as(ask(), g_out, PAYREQ_CAP));
    CHECK(test, prfx_refused_with(prfx_run(&g_desk, PAYREQ_REQUEST, &request, sizeof request, g_out), g_out,
                                  PAYREQ_REJECT_BAD_AMOUNT));
}

static void t_the_last_request_still_takes_its_reason_and_closes(ctest_t *test) {
    textparts_part_t piece = prfx_part(PAYREQ_CAP, "Ice, week 23", 0);
    payreq_paid_t paid = prfx_paid(PAYREQ_CAP, prfx_today());
    CHECK_EQ_U64(test, fill_but_one(), PAYREQ_CAP - 1);
    CHECK(test, prfx_added_as(ask(), g_out, PAYREQ_CAP));
    CHECK_EQ_U64(test, prfx_run(&g_desk, PAYREQ_PUT_REASON, &piece, sizeof piece, g_out), 1);
    CHECK_EQ_U64(test, g_out[0].h.type, PAYREQ_REASON_SET);
    CHECK(test, prfx_is(payreq_reason(&g_desk.texts, PAYREQ_CAP), "Ice, week 23"));
    CHECK_EQ_U64(test, prfx_run(&g_desk, PAYREQ_MARK_PAID, &paid, sizeof paid, g_out), 1);
    CHECK_EQ_U64(test, payreq_status(&g_desk.slice, PAYREQ_CAP, NULL), PAYREQ_PAID);
}

CTEST_SUITE("payreq_capacity",
    {"the_last_free_slot_takes_id_2048", t_the_last_free_slot_takes_id_2048},
    {"a_request_beyond_2048_is_full_and_changes_nothing", t_a_request_beyond_2048_is_full_and_changes_nothing},
    {"a_full_list_still_checks_the_fields_first", t_a_full_list_still_checks_the_fields_first},
    {"the_last_request_still_takes_its_reason_and_closes", t_the_last_request_still_takes_its_reason_and_closes})
