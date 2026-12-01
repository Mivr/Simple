#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

enum { LOG_CAP = 64 };

static bankbook_slice_t g_live;
static bankbook_slice_t g_replayed;
static bankbook_slice_t g_doubled;
static monthend_slice_t g_months;
static const bbfx_t g_fixture = {&g_live, &g_months};
static ev_t g_log[LOG_CAP];
static size_t g_logged;

static const char k_name[] = "Морски Склад ООД, доставка на лед и чаши за летния сезон на бара";
static const char k_reference[] = "Order 7781";

static void run(uint16_t type, const void *payload, size_t bytes) {
    ev_t out[BBFX_FACTS_CAP];
    if (bbfx_run(&g_fixture, type, payload, bytes, out) == 1 && g_logged < LOG_CAP) g_log[g_logged++] = out[0];
}

static void put_text(uint32_t line, uint8_t field, const char *text) {
    size_t parts = textparts_count(core_str_from_cstr(text)), part;
    for (part = 0; part < parts; part++) {
        textparts_part_t made = bbfx_part(line, field, text, part);
        run(BANKBOOK_PUT_TEXT, &made, sizeof made);
    }
}

static void accounts(void) {
    bankbook_account_t main_bank = bbfx_account("main-bank", BBFX_EUR, bbfx_day("2026-01-01"));
    bankbook_account_t leva_bank = bbfx_account("leva-bank", BBFX_BGN, bbfx_day("2026-02-01"));
    run(BANKBOOK_PUT_ACCOUNT, &main_bank, sizeof main_bank);
    run(BANKBOOK_PUT_ACCOUNT, &leva_bank, sizeof leva_bank);
    run(BANKBOOK_PUT_ACCOUNT, &leva_bank, sizeof leva_bank);
    leva_bank.account = 2;
    leva_bank.closed_day = bbfx_day("2026-12-31");
    run(BANKBOOK_PUT_ACCOUNT, &leva_bank, sizeof leva_bank);
}

static void statements(void) {
    bankbook_statement_t october = bbfx_statement(1, bbfx_day("2026-10-01"), bbfx_day("2026-10-31"), 500, 900);
    bankbook_statement_t leva = bbfx_statement(2, bbfx_day("2026-10-01"), bbfx_day("2026-10-15"), 0, 0);
    october.n_lines = 2;
    run(BANKBOOK_PUT_STATEMENT, &october, sizeof october);
    run(BANKBOOK_PUT_STATEMENT, &october, sizeof october);
    run(BANKBOOK_PUT_STATEMENT, &leva, sizeof leva);
    october.statement = 1;
    october.file = 14;
    run(BANKBOOK_PUT_STATEMENT, &october, sizeof october);
}

static void lines(void) {
    bankbook_line_t first = bbfx_line(1, bbfx_day("2026-10-02"), 1000, 1);
    bankbook_line_t second = bbfx_line(1, bbfx_day("2026-10-09"), -600, 2);
    bankbook_line_t leva = bbfx_line(2, bbfx_day("2026-10-05"), 300, 3);
    first.name_len = (uint8_t)strlen(k_name);
    first.reference_len = (uint8_t)strlen(k_reference);
    second.seq = 2;
    leva.account = 2;
    run(BANKBOOK_PUT_LINE, &first, sizeof first);
    run(BANKBOOK_PUT_LINE, &second, sizeof second);
    run(BANKBOOK_PUT_LINE, &second, sizeof second);
    run(BANKBOOK_PUT_LINE, &leva, sizeof leva);
    second.amount_cents = -601;
    run(BANKBOOK_PUT_LINE, &second, sizeof second);
}

static void texts_and_voids(void) {
    textparts_part_t restart = bbfx_part(1, BANKBOOK_TEXT_NAME, k_name, 0);
    textparts_part_t undeclared = bbfx_part(2, BANKBOOK_TEXT_NAME, k_name, 0);
    bankbook_void_t leva = bbfx_void(BANKBOOK_VOID_STATEMENT, 2, BANKBOOK_VOID_WRONG_IMPORT);
    run(BANKBOOK_PUT_TEXT, &restart, sizeof restart);
    put_text(1, BANKBOOK_TEXT_NAME, k_name);
    put_text(1, BANKBOOK_TEXT_REFERENCE, k_reference);
    put_text(1, BANKBOOK_TEXT_REFERENCE, k_reference);
    run(BANKBOOK_PUT_TEXT, &undeclared, sizeof undeclared);
    run(BANKBOOK_VOID, &leva, sizeof leva);
    run(BANKBOOK_VOID, &leva, sizeof leva);
}

static void scenario(void) {
    bankbook_line_t late = bbfx_line(1, bbfx_day("2026-10-29"), 200, 8);
    bbfx_reset(&g_fixture);
    g_logged = 0;
    accounts();
    statements();
    lines();
    texts_and_voids();
    if (!bbfx_close_month(&g_fixture, bbfx_day("2026-10-01"))) g_logged = LOG_CAP;
    run(BANKBOOK_PUT_LINE, &late, sizeof late);
}

static void replay(bankbook_slice_t *slice, unsigned times) {
    size_t position;
    unsigned time;
    memset(slice, 0, sizeof *slice);
    for (position = 0; position < g_logged; position++) {
        unsigned applied = g_log[position].h.type == BANKBOOK_REJECTED ? 1u : times;
        for (time = 0; time < applied; time++) bankbook_fold(slice, &g_log[position]);
    }
}

static void t_the_scenario_logs_one_fact_per_accepted_or_refused_command(ctest_t *test) {
    scenario();
    CHECK_EQ_U64(test, g_logged, 20);
    CHECK_EQ_U64(test, g_live.n_accounts, 2);
    CHECK_EQ_U64(test, g_live.n_statements, 2);
    CHECK_EQ_U64(test, g_live.n_lines, 3);
    CHECK_EQ_U64(test, g_live.n_rejected, 5);
    CHECK_EQ_U64(test, g_live.n_refused, 0);
    CHECK_EQ_U64(test, bankbook_statement(&g_live, 1)->file, 14);
    CHECK_EQ_U64(test, bankbook_line(&g_live, 3)->void_reason, BANKBOOK_VOID_WRONG_IMPORT);
    CHECK_EQ_U64(test, bankbook_text(&g_live, 1, BANKBOOK_TEXT_NAME).len, strlen(k_name));
    CHECK_EQ_U64(test, bankbook_text(&g_live, 1, BANKBOOK_TEXT_REFERENCE).len, strlen(k_reference));
}

static void t_replaying_the_log_into_a_zero_slice_gives_the_same_bytes(ctest_t *test) {
    scenario();
    replay(&g_replayed, 1);
    CHECK_EQ_MEM(test, &g_replayed, sizeof g_replayed, &g_live, sizeof g_live);
    replay(&g_replayed, 1);
    CHECK(test, memcmp(&g_replayed, &g_live, sizeof g_live) == 0);
}

static void t_every_state_fact_applied_twice_equals_once(ctest_t *test) {
    scenario();
    replay(&g_replayed, 1);
    replay(&g_doubled, 2);
    CHECK(test, memcmp(&g_doubled, &g_replayed, sizeof g_replayed) == 0);
    CHECK_EQ_U64(test, g_doubled.n_lines, 3);
    CHECK_EQ_U64(test, g_doubled.pool_used, strlen(k_name) + strlen(k_reference));
}

CTEST_SUITE("bankbook_replay",
    {"the_scenario_logs_one_fact_per_accepted_or_refused_command",
     t_the_scenario_logs_one_fact_per_accepted_or_refused_command},
    {"replaying_the_log_into_a_zero_slice_gives_the_same_bytes",
     t_replaying_the_log_into_a_zero_slice_gives_the_same_bytes},
    {"every_state_fact_applied_twice_equals_once", t_every_state_fact_applied_twice_equals_once})
