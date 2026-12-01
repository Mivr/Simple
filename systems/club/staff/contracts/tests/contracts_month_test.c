#include "ctest/ctest.h"
#include "systems/club/staff/contracts/tests/cfx.h"

enum { NIGHT_MINUTES = 480, ROWS = 4, FIRST_SLOT = 1 };

static contracts_finding_t g_found[CFX_FINDINGS_CAP];
static contracts_row_t g_rows[ROWS];

static int32_t november(void) {
    return cfx_month("2026-11");
}

static bool night_shift(unsigned event, const char *night, uint32_t person) {
    cfx_shift_t record = {event, night, 22, 0, NIGHT_MINUTES, CFX_BAR, person, true};
    return cfx_shift(&record);
}

static bool scene(void) {
    contracts_contract_t ben = cfx_summarised(CFX_BEN, "2026-10-15", "2026-11");
    contracts_contract_t cai = cfx_summarised(CFX_CAI, "2026-10-15", "2026-11");
    bool ready = cfx_open() && cfx_put(&ben) && cfx_put(&cai);
    ready = ready && night_shift(1, "2026-11-06", CFX_CAI) && night_shift(1, "2026-11-06", CFX_BEN);
    ready = ready && night_shift(2, "2026-11-07", CFX_BEN) && night_shift(3, "2026-11-07", CFX_DIA);
    ready = ready && night_shift(4, "2026-12-01", CFX_BEN);
    g_rows[0] = cfx_row(cfx_at("2026-11-06", 22, 0), NIGHT_MINUTES, CFX_BEN, CFX_BAR, FIRST_SLOT + 1);
    g_rows[1] = cfx_row(cfx_at("2026-11-06", 22, 0), NIGHT_MINUTES, CFX_CAI, CFX_BAR, FIRST_SLOT);
    g_rows[2] = cfx_row(cfx_at("2026-11-07", 22, 0), NIGHT_MINUTES, CFX_BEN, CFX_BAR, FIRST_SLOT);
    return ready;
}

static size_t month_findings(void) {
    return cfx_findings("2026-11-01", "2026-11-30", g_found);
}

static void t_the_fingerprint_hashes_the_declared_shifts_of_the_month_in_order(ctest_t *test) {
    contracts_fingerprint_t fingerprint;
    CHECK(test, scene());
    CHECK(test, contracts_fingerprint(cfx_contracts(), cfx_shifts(), cfx_cal(), november(), &fingerprint));
    CHECK_EQ_U64(test, fingerprint.shifts, 3);
    CHECK_EQ_U64(test, fingerprint.minutes, 3 * 450);
    CHECK_EQ_U64(test, fingerprint.hash, cfx_hash(g_rows, 3));
}

static void t_a_month_with_declared_shifts_and_no_approval_is_rule_12(ctest_t *test) {
    size_t count;
    CHECK(test, scene());
    count = month_findings();
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED), 1);
    CHECK_EQ_I64(test, cfx_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED)->night, november());
    CHECK_EQ_I64(test, cfx_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED)->value, 3);
    CHECK_EQ_U64(test, cfx_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED)->person, 0);
}

static void t_a_month_with_only_undeclared_shifts_needs_no_schedule(ctest_t *test) {
    size_t count;
    CHECK(test, cfx_open() && night_shift(1, "2026-11-06", CFX_DIA));
    count = month_findings();
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED), 0);
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_NOT_DECLARED), 1);
}

static void t_the_staged_shifts_approve_on_time_and_clear_rule_12(ctest_t *test) {
    size_t count;
    CHECK(test, scene());
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 3), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(november(), cfx_at("2026-10-28", 12, 0)), CFX_ACCEPTED);
    count = month_findings();
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED), 0);
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_APPROVED_LATE), 0);
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_CHANGED_SINCE_APPROVAL), 0);
}

static void t_an_approval_after_the_month_started_is_rule_14(ctest_t *test) {
    size_t count;
    CHECK(test, scene());
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 3), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(november(), cfx_at("2026-11-02", 12, 0)), CFX_ACCEPTED);
    count = month_findings();
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_APPROVED_LATE), 1);
    CHECK_EQ_I64(test, cfx_rule(g_found, count, CONTRACTS_RULE_APPROVED_LATE)->value, 3);
}

static void t_a_shift_added_after_approval_is_rule_15_and_approved_rows_stay(ctest_t *test) {
    const contracts_row_t *rows[ROWS];
    size_t count;
    CHECK(test, scene());
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 3), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(november(), cfx_at("2026-10-28", 12, 0)), CFX_ACCEPTED);
    CHECK(test, night_shift(5, "2026-11-20", CFX_CAI));
    count = month_findings();
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_CHANGED_SINCE_APPROVAL), 1);
    CHECK_EQ_I64(test, cfx_rule(g_found, count, CONTRACTS_RULE_CHANGED_SINCE_APPROVAL)->value, 4);
    CHECK_EQ_U64(test, contracts_approved_rows(cfx_contracts(), november(), 0, rows, ROWS), 3);
    CHECK_EQ_MEM(test, rows[2], sizeof g_rows[2], &g_rows[2], sizeof g_rows[2]);
}

static void t_a_new_approval_of_the_changed_month_clears_rule_15(ctest_t *test) {
    size_t count;
    CHECK(test, scene());
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 3), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(november(), cfx_at("2026-10-28", 12, 0)), CFX_ACCEPTED);
    CHECK(test, night_shift(5, "2026-11-20", CFX_CAI));
    g_rows[3] = cfx_row(cfx_at("2026-11-20", 22, 0), NIGHT_MINUTES, CFX_CAI, CFX_BAR, FIRST_SLOT);
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, ROWS), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(november(), cfx_at("2026-10-29", 12, 0)), CFX_ACCEPTED);
    count = month_findings();
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_CHANGED_SINCE_APPROVAL), 0);
    CHECK_EQ_U64(test, cfx_contracts()->approvals_made, 2);
}

CTEST_SUITE("contracts_month",
    {"the_fingerprint_hashes_the_declared_shifts_of_the_month_in_order",
     t_the_fingerprint_hashes_the_declared_shifts_of_the_month_in_order},
    {"a_month_with_declared_shifts_and_no_approval_is_rule_12",
     t_a_month_with_declared_shifts_and_no_approval_is_rule_12},
    {"a_month_with_only_undeclared_shifts_needs_no_schedule", t_a_month_with_only_undeclared_shifts_needs_no_schedule},
    {"the_staged_shifts_approve_on_time_and_clear_rule_12", t_the_staged_shifts_approve_on_time_and_clear_rule_12},
    {"an_approval_after_the_month_started_is_rule_14", t_an_approval_after_the_month_started_is_rule_14},
    {"a_shift_added_after_approval_is_rule_15_and_approved_rows_stay",
     t_a_shift_added_after_approval_is_rule_15_and_approved_rows_stay},
    {"a_new_approval_of_the_changed_month_clears_rule_15", t_a_new_approval_of_the_changed_month_clears_rule_15})
