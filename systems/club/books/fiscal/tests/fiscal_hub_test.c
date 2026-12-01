#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/books/fiscal/tests/fifx.h"

enum { HUB_MEMORY = 2097152, FACTS_CAP = 32, MODULES = 3, NO_RUN = 1000, TILL = 1, CARD = 482000, TIPS = 12000 };

static hub_t g_live, g_replay;
static _Alignas(64) unsigned char g_live_memory[HUB_MEMORY];
static _Alignas(64) unsigned char g_replay_memory[HUB_MEMORY];
static ev_t g_facts[FACTS_CAP];
static hub_memlog_t g_log;
static fiscal_compare_t g_compare;
static const club_module_t *const g_modules[MODULES] = {&sales_module, &monthend_module, &fiscal_module};

static hub_rc_t open_hub(hub_t *hub, unsigned char *memory) {
    hub_report_t report;
    return hub_open(hub, g_modules, MODULES, memory, HUB_MEMORY, &report);
}

static unsigned run(uint16_t type, const void *payload, size_t bytes) {
    ev_t command = fifx_ev(type, payload, bytes);
    hub_out_t out = hub_memlog_out(&g_log);
    hub_ran_t ran;
    if (hub_run(&g_live, &command, &out, &ran) != HUB_OK) return NO_RUN;
    return ran.facts;
}

static int32_t november(void) {
    return fifx_month("2026-11");
}

static bool put_receipt(void) {
    fifx_sale_t sale = fifx_sale(1, fifx_day("2026-11-21"), SALES_REG_BAR, CARD, TIPS);
    sales_receipt_t receipt = fifx_receipt(&sale);
    return run(SALES_PUT_RECEIPT, &receipt, sizeof receipt) == 1;
}

static bool put_till_and_reports(void) {
    fiscal_device_t till = fifx_device("bar-1", "XB000101", SALES_REG_BAR, FISCAL_MIRROR_POS, fifx_month("2026-06"));
    fiscal_report_t payments = fifx_payments(TILL, november(), FISCAL_SOURCE_PRINTED, 0, CARD);
    fiscal_report_t vat = fifx_vat(TILL, november(), FISCAL_SOURCE_PRINTED, TIPS, CARD - TIPS);
    return run(FISCAL_PUT_DEVICE, &till, sizeof till) == 1 && run(FISCAL_PUT_REPORT, &payments, sizeof payments) == 1 &&
           run(FISCAL_PUT_REPORT, &vat, sizeof vat) == 1;
}

static bool a_month_closed_then_a_late_report(void) {
    monthend_close_t closing = fifx_closing(november());
    fiscal_report_t late = fifx_payments(TILL, november(), FISCAL_SOURCE_PRINTED, 100, CARD);
    memset(&g_log, 0, sizeof g_log);
    g_log.facts = g_facts;
    g_log.facts_cap = FACTS_CAP;
    if (open_hub(&g_live, g_live_memory) != HUB_OK) return false;
    return put_receipt() && put_till_and_reports() && run(MONTHEND_CLOSE, &closing, sizeof closing) == 1 &&
           run(FISCAL_PUT_REPORT, &late, sizeof late) == 1;
}

static const fiscal_slice_t *fiscal_of(const hub_t *hub) {
    return hub_slice(hub, FISCAL_SLICE);
}

static void t_the_three_modules_open_together(ctest_t *test) {
    CHECK(test, hub_memory_bytes(g_modules, MODULES) <= HUB_MEMORY);
    CHECK_EQ_U64(test, open_hub(&g_live, g_live_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_slice_bytes(&g_live, FISCAL_SLICE), sizeof(fiscal_slice_t));
    CHECK(test, hub_type(&g_live, FISCAL_PUT_REPORT) != NULL);
    CHECK(test, hub_type(&g_live, FISCAL_REJECTED) != NULL);
}

static void t_a_closed_month_refuses_a_late_report_through_the_hub(ctest_t *test) {
    CHECK(test, a_month_closed_then_a_late_report());
    CHECK_EQ_U64(test, g_log.n_facts, 6);
    CHECK_EQ_U64(test, g_facts[1].h.type, FISCAL_DEVICE_SET);
    CHECK_EQ_U64(test, g_facts[3].h.type, FISCAL_REPORT_SET);
    CHECK_EQ_U64(test, g_facts[4].h.type, MONTHEND_CLOSED);
    CHECK_EQ_U64(test, g_facts[5].h.type, FISCAL_REJECTED);
    CHECK_EQ_U64(test, fifx_rejected(&g_facts[5]).reason, FISCAL_REJECT_CLOSED);
    CHECK_EQ_U64(test, fiscal_of(&g_live)->n_reports, 2);
    CHECK_EQ_U64(test, fiscal_of(&g_live)->n_rejected, 1);
}

static void t_the_reports_compare_with_the_mirrored_receipts(ctest_t *test) {
    CHECK(test, a_month_closed_then_a_late_report());
    CHECK(test, fiscal_compare(fiscal_of(&g_live), hub_slice(&g_live, SALES_SLICE), SALES_REG_BAR, november(),
                               &g_compare));
    CHECK_EQ_I64(test, g_compare.expected.card_cents, CARD);
    CHECK_EQ_I64(test, g_compare.vat_difference[FISCAL_GROUP_A], 0);
    CHECK_EQ_I64(test, g_compare.payments_difference[FISCAL_PAY_TOTAL], 0);
    CHECK(test, g_compare.ok);
}

static void t_replaying_the_logged_facts_rebuilds_the_slices(ctest_t *test) {
    CHECK(test, a_month_closed_then_a_late_report());
    CHECK_EQ_U64(test, open_hub(&g_replay, g_replay_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_memlog_replay(&g_replay, &g_log), HUB_OK);
    CHECK_EQ_MEM(test, fiscal_of(&g_replay), sizeof(fiscal_slice_t), fiscal_of(&g_live), sizeof(fiscal_slice_t));
    CHECK_EQ_MEM(test, hub_slice(&g_replay, SALES_SLICE), sizeof(sales_slice_t), hub_slice(&g_live, SALES_SLICE),
                 sizeof(sales_slice_t));
}

CTEST_SUITE("fiscal_hub",
    {"the_three_modules_open_together", t_the_three_modules_open_together},
    {"a_closed_month_refuses_a_late_report_through_the_hub", t_a_closed_month_refuses_a_late_report_through_the_hub},
    {"the_reports_compare_with_the_mirrored_receipts", t_the_reports_compare_with_the_mirrored_receipts},
    {"replaying_the_logged_facts_rebuilds_the_slices", t_replaying_the_logged_facts_rebuilds_the_slices})
