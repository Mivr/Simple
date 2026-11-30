#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/wallet/tests/wlfx.h"
#include "systems/club/base/hub/hub.h"

enum { HUB_MEMORY = 327680, HUB_FACTS = 64 };

static hub_t g_live;
static hub_t g_replay;
static _Alignas(64) unsigned char g_live_memory[HUB_MEMORY];
static _Alignas(64) unsigned char g_replay_memory[HUB_MEMORY];
static ev_t g_facts[HUB_FACTS];
static hub_memlog_t g_log;
static const club_module_t *const g_modules[] = {&wallet_module};

static hub_rc_t open_live(void) {
    hub_report_t report;
    g_log = (hub_memlog_t){g_facts, HUB_FACTS, 0, NULL, 0, 0, 0};
    return hub_open(&g_live, g_modules, 1, g_live_memory, sizeof g_live_memory, &report);
}

static size_t run(uint16_t type, const void *payload, size_t bytes) {
    hub_out_t out = hub_memlog_out(&g_log);
    hub_ran_t ran;
    ev_t command = wlfx_ev(type, payload, bytes);
    size_t before = g_log.n_facts;
    if (hub_run(&g_live, &command, &out, &ran) != HUB_OK) return HUB_FACTS + 1u;
    return g_log.n_facts - before;
}

static size_t run_beneficiary(unsigned number, unsigned prev) {
    wallet_beneficiary_t beneficiary = wlfx_beneficiary(number, prev, wlfx_iban(number));
    return run(WALLET_PUT_BENEFICIARY, &beneficiary, sizeof beneficiary);
}

static const wallet_slice_t *live_wallet(void) { return hub_slice(&g_live, WALLET_SLICE); }

static const wallet_payee_t *live_payee(unsigned number) {
    uint8_t account[CLUB_ID_BYTES];
    wlfx_account(account, number);
    return wallet_payee(live_wallet(), account);
}

static void t_the_module_opens_in_a_hub_with_its_slice(ctest_t *t) {
    CHECK(t, hub_memory_bytes(g_modules, 1) <= sizeof g_live_memory);
    CHECK_EQ_U64(t, open_live(), HUB_OK);
    CHECK_EQ_U64(t, hub_slice_bytes(&g_live, WALLET_SLICE), sizeof(wallet_slice_t));
    CHECK(t, hub_type(&g_live, WALLET_PUT_TXN) != NULL);
}

static void t_commands_through_the_hub_give_facts_and_the_expected_slice(ctest_t *t) {
    wallet_balance_t balance = wlfx_balance(WLFX_WALLET_EUR, 431250, WLFX_EUR, 1);
    wallet_name_t name = wlfx_name(2, WALLET_NAME_FRIENDLY, "Ice supplier");
    wallet_beneficiary_t marker = wlfx_end(1);
    CHECK_EQ_U64(t, open_live(), HUB_OK);
    CHECK_EQ_U64(t, run(WALLET_PUT_BALANCE, &balance, sizeof balance), 1);
    CHECK_EQ_U64(t, g_facts[0].h.type, WALLET_BALANCE_SET);
    CHECK_EQ_U64(t, run(WALLET_PUT_BALANCE, &balance, sizeof balance), 0);
    CHECK_EQ_U64(t, run_beneficiary(1, 0) + run_beneficiary(2, 1), 2);
    CHECK_EQ_U64(t, run(WALLET_PUT_BENEFICIARY_NAME, &name, sizeof name), 1);
    CHECK_EQ_U64(t, run(WALLET_PUT_BENEFICIARY, &marker, sizeof marker), 1);
    CHECK_EQ_U64(t, g_facts[g_log.n_facts - 1u].h.type, WALLET_BENEFICIARY_SET);
    CHECK_EQ_I64(t, wallet_primary(live_wallet(), WLFX_EUR)->amount_cents, 431250);
    CHECK(t, wlfx_is(wallet_payee_friendly(live_payee(2)), "Ice supplier"));
    CHECK(t, (live_payee(2)->flags & WALLET_BENEFICIARY_GONE) != 0);
}

static void t_a_refused_command_is_answered_with_one_rejected_fact(ctest_t *t) {
    wallet_name_t name = wlfx_name(5, WALLET_NAME_BENEFICIARY, "Nobody Ltd");
    CHECK_EQ_U64(t, open_live(), HUB_OK);
    CHECK_EQ_U64(t, run(WALLET_PUT_BENEFICIARY_NAME, &name, sizeof name), 1);
    CHECK_EQ_U64(t, g_facts[0].h.type, WALLET_REJECTED);
    CHECK_EQ_U64(t, live_wallet()->n_rejected, 1);
}

static void t_replaying_the_hub_facts_into_a_fresh_hub_gives_the_same_bytes(ctest_t *t) {
    wallet_txn_t txn = wlfx_txn(1, WLFX_TIME, -1200);
    wallet_balance_t balance = wlfx_balance(WLFX_WALLET_BGN, 9900, WLFX_BGN, 0);
    hub_report_t report;
    CHECK_EQ_U64(t, open_live(), HUB_OK);
    CHECK_EQ_U64(t, run_beneficiary(1, 0) + run_beneficiary(3, 1) + run_beneficiary(4, 3), 3);
    CHECK_EQ_U64(t, run_beneficiary(4, 1), 1);
    CHECK_EQ_U64(t, run(WALLET_PUT_TXN, &txn, sizeof txn) + run(WALLET_PUT_BALANCE, &balance, sizeof balance), 2);
    txn.amount_cents = 0;
    CHECK_EQ_U64(t, run(WALLET_PUT_TXN, &txn, sizeof txn), 1);
    CHECK_EQ_U64(t, hub_open(&g_replay, g_modules, 1, g_replay_memory, sizeof g_replay_memory, &report), HUB_OK);
    CHECK_EQ_U64(t, hub_memlog_replay(&g_replay, &g_log), HUB_OK);
    CHECK_EQ_MEM(t, hub_slice(&g_replay, WALLET_SLICE), sizeof(wallet_slice_t), live_wallet(),
                 sizeof(wallet_slice_t));
}

CTEST_SUITE("wallet_hub",
    {"the_module_opens_in_a_hub_with_its_slice", t_the_module_opens_in_a_hub_with_its_slice},
    {"commands_through_the_hub_give_facts_and_the_expected_slice",
     t_commands_through_the_hub_give_facts_and_the_expected_slice},
    {"a_refused_command_is_answered_with_one_rejected_fact", t_a_refused_command_is_answered_with_one_rejected_fact},
    {"replaying_the_hub_facts_into_a_fresh_hub_gives_the_same_bytes",
     t_replaying_the_hub_facts_into_a_fresh_hub_gives_the_same_bytes})
