#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/bank/cardpay/tests/cpfx.h"

enum { NIGHT = CPFX_NIGHT, HUB_MEMORY = 2097152, FACTS_CAP = 32 };

static hub_t g_live, g_replay;
static _Alignas(64) unsigned char g_live_memory[HUB_MEMORY];
static _Alignas(64) unsigned char g_replay_memory[HUB_MEMORY];
static ev_t g_facts[FACTS_CAP];
static hub_memlog_t g_log;
static cardpay_match_t g_match;
static const club_module_t *const g_modules[] = {&sales_module, &cardpay_module};

static hub_rc_t open_hub(hub_t *hub, unsigned char *memory) {
    hub_report_t report;
    return hub_open(hub, g_modules, 2, memory, HUB_MEMORY, &report);
}

static bool start(void) {
    memset(&g_log, 0, sizeof g_log);
    g_log.facts = g_facts;
    g_log.facts_cap = FACTS_CAP;
    return open_hub(&g_live, g_live_memory) == HUB_OK;
}

static unsigned run(uint16_t type, const void *payload, size_t bytes) {
    ev_t command = cpfx_ev(type, payload, bytes);
    hub_out_t out = hub_memlog_out(&g_log);
    hub_ran_t ran;
    if (hub_run(&g_live, &command, &out, &ran) != HUB_OK) return 1000;
    return ran.facts;
}

static unsigned put_sale(uint32_t number, int64_t offset_s, int32_t amount) {
    cardpay_sale_t sale = cpfx_sale_at(number, cpfx_evening(NIGHT) + offset_s, amount);
    return run(CARDPAY_PUT_SALE, &sale, sizeof sale);
}

static unsigned put_receipt(uint32_t receipt, int64_t offset_s, int32_t card) {
    sales_receipt_t made = cpfx_receipt(receipt, cpfx_evening(NIGHT) + offset_s, card);
    return run(SALES_PUT_RECEIPT, &made, sizeof made);
}

static unsigned put_marks(int64_t up_to_utc) {
    cardpay_taken_up_to_t viva_mark = {up_to_utc};
    sales_taken_up_to_t fiscal_mark = {up_to_utc};
    return run(CARDPAY_PUT_TAKEN_UP_TO, &viva_mark, sizeof viva_mark) +
           run(SALES_PUT_TAKEN_UP_TO, &fiscal_mark, sizeof fiscal_mark);
}

static unsigned run_a_night(void) {
    cardpay_sale_t bad = cpfx_sale(9, NIGHT, 100);
    unsigned facts = put_sale(1, 0, 2500) + put_sale(2, 300, 1800) + put_sale(1, 0, 2500);
    bad.reserved = 1;
    facts += run(CARDPAY_PUT_SALE, &bad, sizeof bad);
    facts += put_receipt(41, 20, 2500) + put_receipt(42, 400, 1600);
    return facts + put_marks(cpfx_start(NIGHT + 1));
}

static void t_both_modules_open_in_the_hub(ctest_t *test) {
    CHECK(test, hub_memory_bytes(g_modules, 2) <= HUB_MEMORY);
    CHECK_EQ_U64(test, open_hub(&g_live, g_live_memory), HUB_OK);
    CHECK(test, hub_slice(&g_live, CARDPAY_SLICE) != NULL);
    CHECK_EQ_U64(test, hub_slice_bytes(&g_live, CARDPAY_SLICE), sizeof(cardpay_slice_t));
    CHECK(test, hub_type(&g_live, CARDPAY_REJECTED) != NULL);
}

static void t_commands_through_the_hub_give_one_fact_each_or_none(ctest_t *test) {
    cardpay_sale_t bad = cpfx_sale(9, NIGHT, 100);
    bad.reserved = 1;
    CHECK(test, start());
    CHECK_EQ_U64(test, put_sale(1, 0, 2500), 1);
    CHECK_EQ_U64(test, put_sale(1, 0, 2500), 0);
    CHECK_EQ_U64(test, run(CARDPAY_PUT_SALE, &bad, sizeof bad), 1);
    CHECK_EQ_U64(test, g_facts[1].h.type, CARDPAY_REJECTED);
    CHECK_EQ_U64(test, put_marks(cpfx_start(NIGHT + 1)), 2);
    CHECK_EQ_U64(test, g_log.n_facts, 4);
    CHECK_EQ_U64(test, cardpay_night(hub_slice(&g_live, CARDPAY_SLICE), NIGHT)->sales, 1);
    CHECK_EQ_U64(test, ((const cardpay_slice_t *)hub_slice(&g_live, CARDPAY_SLICE))->n_rejected, 1);
}

static void t_the_night_compares_across_the_two_slices(ctest_t *test) {
    const cardpay_slice_t *cardpay;
    const sales_slice_t *sales;
    int64_t gap = 0;
    CHECK(test, start());
    CHECK_EQ_U64(test, run_a_night(), 7);
    cardpay = hub_slice(&g_live, CARDPAY_SLICE);
    sales = hub_slice(&g_live, SALES_SLICE);
    CHECK(test, cardpay_match_night(cardpay, sales, NIGHT, &g_match));
    CHECK_EQ_U64(test, g_match.viva_final + g_match.fiscal_final, 2);
    CHECK_EQ_U64(test, g_match.matched_near, 1);
    CHECK_EQ_U64(test, g_match.viva_left, 1);
    CHECK_EQ_U64(test, g_match.fiscal_left, 1);
    CHECK_EQ_I64(test, g_match.difference_cents, 200);
    CHECK(test, cardpay_gap(cardpay, sales, NIGHT, &gap));
    CHECK_EQ_I64(test, gap, 200);
}

static void t_replaying_the_logged_facts_rebuilds_both_slices(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_U64(test, run_a_night(), 7);
    CHECK_EQ_U64(test, g_log.n_facts, 7);
    CHECK_EQ_U64(test, open_hub(&g_replay, g_replay_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_memlog_replay(&g_replay, &g_log), HUB_OK);
    CHECK_EQ_MEM(test, hub_slice(&g_replay, CARDPAY_SLICE), sizeof(cardpay_slice_t), hub_slice(&g_live, CARDPAY_SLICE),
                 sizeof(cardpay_slice_t));
    CHECK_EQ_MEM(test, hub_slice(&g_replay, SALES_SLICE), sizeof(sales_slice_t), hub_slice(&g_live, SALES_SLICE),
                 sizeof(sales_slice_t));
}

CTEST_SUITE("cardpay_hub",
    {"both_modules_open_in_the_hub", t_both_modules_open_in_the_hub},
    {"commands_through_the_hub_give_one_fact_each_or_none", t_commands_through_the_hub_give_one_fact_each_or_none},
    {"the_night_compares_across_the_two_slices", t_the_night_compares_across_the_two_slices},
    {"replaying_the_logged_facts_rebuilds_both_slices", t_replaying_the_logged_facts_rebuilds_both_slices})
