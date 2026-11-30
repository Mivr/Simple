#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/payreq/tests/prfx.h"

enum { LOG_CAP = 64, AMOUNT = 33300 };

static const char k_first[] =
    "Invoice 0000009001 of 2026-06-01, bar fridge repair and two new door seals, technician visit on Friday 14:00";
static const char k_second[] = "Deposit for the autumn sound rental";

static prfx_desk_t g_live;
static prfx_desk_t g_replayed;
static ev_t g_log[LOG_CAP];
static size_t g_logged;

static void run(uint16_t type, const void *payload, size_t bytes) {
    ev_t out[PRFX_FACTS_CAP];
    if (prfx_run(&g_live, type, payload, bytes, out) == 1 && g_logged < LOG_CAP) g_log[g_logged++] = out[0];
}

static void request(const char *reason, int32_t amount_cents, const char *iban) {
    payreq_request_t made = prfx_request(amount_cents, prfx_today() + 4, (uint16_t)strlen(reason), iban);
    run(PAYREQ_REQUEST, &made, sizeof made);
}

static void part(uint32_t owner, const char *text, size_t number) {
    textparts_part_t piece = prfx_part(owner, text, number);
    run(PAYREQ_PUT_REASON, &piece, sizeof piece);
}

static void scenario(void) {
    payreq_paid_t paid = prfx_paid(1, prfx_today());
    payreq_cancel_t cancel = prfx_cancel(2);
    memset(&g_live, 0, sizeof g_live);
    g_logged = 0;
    request(k_first, AMOUNT, prfx_iban_bg);
    part(1, k_first, 0);
    part(1, k_first, 1);
    part(1, k_first, 0);
    part(1, k_first, 1);
    part(1, k_first, 2);
    part(1, k_first, 2);
    request(k_second, 0, prfx_iban_de);
    request(k_second, AMOUNT / 3, prfx_iban_de);
    part(2, k_second, 0);
    run(PAYREQ_MARK_PAID, &paid, sizeof paid);
    run(PAYREQ_MARK_PAID, &paid, sizeof paid);
    run(PAYREQ_CANCEL, &cancel, sizeof cancel);
}

static void replay(void) {
    size_t position;
    memset(&g_replayed, 0, sizeof g_replayed);
    for (position = 0; position < g_logged; position++) prfx_fold(&g_replayed, &g_log[position]);
}

static void t_the_scenario_logs_one_fact_per_command(ctest_t *test) {
    scenario();
    CHECK_EQ_U64(test, g_logged, 13);
    CHECK_EQ_U64(test, g_live.slice.n_requests, 2);
    CHECK_EQ_U64(test, g_live.slice.n_rejected, 3);
    CHECK(test, prfx_is(payreq_reason(&g_live.texts, 1), k_first));
    CHECK(test, prfx_is(payreq_reason(&g_live.texts, 2), k_second));
}

static void t_replaying_the_log_into_zero_slices_gives_the_same_bytes(ctest_t *test) {
    scenario();
    replay();
    CHECK_EQ_MEM(test, &g_replayed.slice, sizeof g_replayed.slice, &g_live.slice, sizeof g_live.slice);
    CHECK_EQ_MEM(test, &g_replayed.texts, sizeof g_replayed.texts, &g_live.texts, sizeof g_live.texts);
}

static void t_replaying_twice_from_zero_gives_the_same_bytes_again(ctest_t *test) {
    scenario();
    replay();
    memcpy(&g_live, &g_replayed, sizeof g_live);
    replay();
    CHECK(test, memcmp(&g_live, &g_replayed, sizeof g_live) == 0);
}

CTEST_SUITE("payreq_replay",
    {"the_scenario_logs_one_fact_per_command", t_the_scenario_logs_one_fact_per_command},
    {"replaying_the_log_into_zero_slices_gives_the_same_bytes",
     t_replaying_the_log_into_zero_slices_gives_the_same_bytes},
    {"replaying_twice_from_zero_gives_the_same_bytes_again", t_replaying_twice_from_zero_gives_the_same_bytes_again})
