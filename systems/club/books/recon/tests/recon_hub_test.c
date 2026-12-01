#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/books/recon/tests/rcfx.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/notify/alerts/alerts.h"

enum { HUB_MEMORY = 25165824, FACTS_CAP = 32, MODULES = 9, NO_RUN = 1000 };

static hub_t g_live, g_replay;
static _Alignas(64) unsigned char g_live_memory[HUB_MEMORY];
static _Alignas(64) unsigned char g_replay_memory[HUB_MEMORY];
static ev_t g_facts[FACTS_CAP];
static hub_memlog_t g_log;
static const club_module_t *const g_modules[MODULES] = {
    &sales_module,    &cardpay_module, &alerts_module,   &payreq_module, &ledger_module,
    &invoices_module, &monthend_module, &bankbook_module, &recon_module,
};

static hub_rc_t open_hub(hub_t *hub, unsigned char *memory) {
    hub_report_t report;
    return hub_open(hub, g_modules, MODULES, memory, HUB_MEMORY, &report);
}

static bool start(void) {
    memset(&g_log, 0, sizeof g_log);
    g_log.facts = g_facts;
    g_log.facts_cap = FACTS_CAP;
    return open_hub(&g_live, g_live_memory) == HUB_OK;
}

static unsigned run_any(const ev_t *command) {
    hub_out_t out = hub_memlog_out(&g_log);
    hub_ran_t ran;
    if (hub_run(&g_live, command, &out, &ran) != HUB_OK) return NO_RUN;
    return ran.facts;
}

static unsigned run_book(uint16_t type, const void *payload, size_t bytes) {
    ev_t command;
    size_t row;
    memset(&command, 0, sizeof command);
    for (row = 0; row < bankbook_n_types; row++) {
        if (bankbook_types[row].id == type && !ev_put(&command, &bankbook_types[row], payload, bytes)) return NO_RUN;
    }
    return run_any(&command);
}

static unsigned run_recon(uint16_t type, const void *payload, size_t bytes) {
    ev_t command = rcfx_ev(type, payload, bytes);
    return run_any(&command);
}

static const recon_slice_t *recon(void) {
    return hub_slice(&g_live, RECON_SLICE);
}

static bool account_statement_and_line(void) {
    bankbook_account_t account;
    bankbook_statement_t statement;
    bankbook_line_t line;
    memset(&account, 0, sizeof account);
    memset(&statement, 0, sizeof statement);
    memset(&line, 0, sizeof line);
    account.kind = BANKBOOK_ACCOUNT_BANK;
    account.currency = RCFX_EUR;
    account.opened_day = rcfx_day("2026-01-01");
    account.label_len = 4;
    memcpy(account.label, "main", 4);
    statement.account = 1;
    statement.source = BANKBOOK_SOURCE_TYPED;
    statement.from_day = rcfx_day("2026-10-01");
    statement.to_day = rcfx_day("2026-10-31");
    line.statement = 1;
    line.account = 1;
    line.kind = BANKBOOK_KIND_FEE;
    line.booked_day = rcfx_day("2026-10-04");
    line.amount_cents = -45;
    line.balance_cents = BANKBOOK_NO_BALANCE;
    line.bank_ref[0] = 9;
    line.rows = 1;
    line.seq = 1;
    return run_book(BANKBOOK_PUT_ACCOUNT, &account, sizeof account) == 1 &&
           run_book(BANKBOOK_PUT_STATEMENT, &statement, sizeof statement) == 1 &&
           run_book(BANKBOOK_PUT_LINE, &line, sizeof line) == 1;
}

static unsigned add_line(uint32_t match, uint32_t line, int64_t amount) {
    recon_member_t member = rcfx_member(match, RECON_LINE, line, amount);
    return run_recon(RECON_ADD_MEMBER, &member, sizeof member);
}

static unsigned add_fee(uint32_t match, int64_t amount) {
    recon_member_t member = rcfx_reason(match, RECON_REASON_FEE, amount);
    return run_recon(RECON_ADD_MEMBER, &member, sizeof member);
}

static bool fee_matched(void) {
    if (!start() || !account_statement_and_line()) return false;
    return add_line(0, 1, -45) == 1 && add_fee(1, 45) == 1 && add_line(0, 2, -45) == 1;
}

static void t_the_module_opens_in_the_hub_after_what_it_reads(ctest_t *test) {
    CHECK(test, hub_memory_bytes(g_modules, MODULES) <= HUB_MEMORY);
    CHECK_EQ_U64(test, open_hub(&g_live, g_live_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_slice_bytes(&g_live, RECON_SLICE), sizeof(recon_slice_t));
    CHECK(test, hub_type(&g_live, RECON_ADD_MEMBER) != NULL);
    CHECK(test, hub_type(&g_live, RECON_REJECTED) != NULL);
}

static void t_commands_through_the_hub_give_one_fact_each(ctest_t *test) {
    const bankbook_slice_t *book;
    CHECK(test, fee_matched());
    book = hub_slice(&g_live, BANKBOOK_SLICE);
    CHECK_EQ_U64(test, g_log.n_facts, 6);
    CHECK_EQ_U64(test, g_facts[3].h.type, RECON_MEMBER_ADDED);
    CHECK_EQ_U64(test, g_facts[4].h.type, RECON_MEMBER_ADDED);
    CHECK_EQ_U64(test, g_facts[5].h.type, RECON_REJECTED);
    CHECK_EQ_U64(test, rcfx_rejected(&g_facts[5]).reason, RECON_REJECT_UNKNOWN);
    CHECK(test, recon_line_matched(recon(), book, 1));
    CHECK_EQ_U64(test, recon()->n_rejected, 1);
}

static void t_replaying_the_logged_facts_rebuilds_the_slice(ctest_t *test) {
    CHECK(test, fee_matched());
    CHECK_EQ_U64(test, open_hub(&g_replay, g_replay_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_memlog_replay(&g_replay, &g_log), HUB_OK);
    CHECK_EQ_MEM(test, hub_slice(&g_replay, RECON_SLICE), sizeof(recon_slice_t), recon(), sizeof(recon_slice_t));
}

CTEST_SUITE("recon_hub",
    {"the_module_opens_in_the_hub_after_what_it_reads", t_the_module_opens_in_the_hub_after_what_it_reads},
    {"commands_through_the_hub_give_one_fact_each", t_commands_through_the_hub_give_one_fact_each},
    {"replaying_the_logged_facts_rebuilds_the_slice", t_replaying_the_logged_facts_rebuilds_the_slice})
