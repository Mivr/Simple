#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

enum { HUB_MEMORY = 8388608, FACTS_CAP = 32, MODULES = 2, NO_RUN = 1000, NOON_S = 43200, CLOSE_ON_DAY = 10 };

static hub_t g_live, g_replay;
static _Alignas(64) unsigned char g_live_memory[HUB_MEMORY];
static _Alignas(64) unsigned char g_replay_memory[HUB_MEMORY];
static ev_t g_facts[FACTS_CAP];
static hub_memlog_t g_log;
static const club_module_t *const g_modules[MODULES] = {&monthend_module, &bankbook_module};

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

static unsigned run(uint16_t type, const void *payload, size_t bytes) {
    ev_t command = bbfx_ev(type, payload, bytes);
    return run_any(&command);
}

static unsigned close_september(void) {
    monthend_close_t closing;
    ev_t command;
    size_t row;
    memset(&closing, 0, sizeof closing);
    memset(&command, 0, sizeof command);
    closing.month_day = bbfx_day("2026-09-01");
    closing.person = BBFX_PERSON;
    closing.decided_utc =
        eutime_local_to_utc(bbfx_day("2026-10-01") + CLOSE_ON_DAY - 1, NOON_S, CLUB_UTC_OFFSET_S);
    for (row = 0; row < monthend_n_types; row++) {
        if (monthend_types[row].id == MONTHEND_CLOSE &&
            !ev_put(&command, &monthend_types[row], &closing, sizeof closing)) {
            return NO_RUN;
        }
    }
    return run_any(&command);
}

static const bankbook_slice_t *book(void) {
    return hub_slice(&g_live, BANKBOOK_SLICE);
}

static bool account_and_statement(void) {
    bankbook_account_t account = bbfx_account("main-bank", BBFX_EUR, bbfx_day("2026-01-01"));
    bankbook_statement_t statement = bbfx_statement(1, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), 0, 700);
    statement.n_lines = 1;
    return run(BANKBOOK_PUT_ACCOUNT, &account, sizeof account) == 1 &&
           run(BANKBOOK_PUT_STATEMENT, &statement, sizeof statement) == 1;
}

static bool line_and_text(void) {
    bankbook_line_t line = bbfx_line(1, bbfx_day("2026-10-04"), 700, 5);
    textparts_part_t part = bbfx_part(1, BANKBOOK_TEXT_REFERENCE, "Rent", 0);
    line.reference_len = 4;
    return run(BANKBOOK_PUT_LINE, &line, sizeof line) == 1 && run(BANKBOOK_PUT_TEXT, &part, sizeof part) == 1;
}

static bool book_kept(void) {
    bankbook_statement_t september = bbfx_statement(1, bbfx_day("2026-09-01"), bbfx_day("2026-09-30"), 0, 0);
    if (!start() || !account_and_statement() || !line_and_text() || close_september() != 1) return false;
    return run(BANKBOOK_PUT_STATEMENT, &september, sizeof september) == 1;
}

static void t_the_module_opens_in_the_hub_after_monthend(ctest_t *test) {
    CHECK(test, hub_memory_bytes(g_modules, MODULES) <= HUB_MEMORY);
    CHECK_EQ_U64(test, open_hub(&g_live, g_live_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_slice_bytes(&g_live, BANKBOOK_SLICE), sizeof(bankbook_slice_t));
    CHECK(test, hub_type(&g_live, BANKBOOK_VOIDED) != NULL);
    CHECK(test, hub_type(&g_live, BANKBOOK_PUT_ACCOUNT) != NULL);
}

static void t_commands_through_the_hub_give_one_fact_each(ctest_t *test) {
    uint32_t lines = 0;
    int64_t sum = 0;
    CHECK(test, book_kept());
    CHECK_EQ_U64(test, g_log.n_facts, 6);
    CHECK_EQ_U64(test, g_facts[0].h.type, BANKBOOK_ACCOUNT_SET);
    CHECK_EQ_U64(test, g_facts[1].h.type, BANKBOOK_STATEMENT_SET);
    CHECK_EQ_U64(test, g_facts[2].h.type, BANKBOOK_LINE_SET);
    CHECK_EQ_U64(test, g_facts[3].h.type, BANKBOOK_TEXT_SET);
    CHECK_EQ_U64(test, g_facts[4].h.type, MONTHEND_CLOSED);
    CHECK_EQ_U64(test, g_facts[5].h.type, BANKBOOK_REJECTED);
    CHECK_EQ_U64(test, bbfx_rejected(&g_facts[5]).reason, BANKBOOK_REJECT_CLOSED);
    CHECK(test, bankbook_statement_done(book(), 1, &lines, &sum));
    CHECK_EQ_U64(test, bankbook_text(book(), 1, BANKBOOK_TEXT_REFERENCE).len, 4);
    CHECK_EQ_U64(test, book()->n_rejected, 1);
}

static void t_replaying_the_logged_facts_rebuilds_the_slice(ctest_t *test) {
    CHECK(test, book_kept());
    CHECK_EQ_U64(test, open_hub(&g_replay, g_replay_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_memlog_replay(&g_replay, &g_log), HUB_OK);
    CHECK_EQ_MEM(test, hub_slice(&g_replay, BANKBOOK_SLICE), sizeof(bankbook_slice_t), book(),
                 sizeof(bankbook_slice_t));
}

CTEST_SUITE("bankbook_hub",
    {"the_module_opens_in_the_hub_after_monthend", t_the_module_opens_in_the_hub_after_monthend},
    {"commands_through_the_hub_give_one_fact_each", t_commands_through_the_hub_give_one_fact_each},
    {"replaying_the_logged_facts_rebuilds_the_slice", t_replaying_the_logged_facts_rebuilds_the_slice})
