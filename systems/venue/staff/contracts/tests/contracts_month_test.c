#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { NIGHT_MINUTES = 480, ROWS = 4, FIRST_SLOT = 1 };

static contracts_finding g_found[BENCH_FINDINGS_CAP];
static staff_schedule_row g_rows[ROWS];

static int32_t november(void) {
    return contracts_bench_month("2026-11");
}

static bool night_shift(unsigned event, const char *night, uint32_t person) {
    bench_shift_spec record = {event, night, 22, 0, NIGHT_MINUTES, BENCH_BAR, person, true};
    return bench_shift(&record);
}

static bool scene(void) {
    staff_contract ben = bench_summarised(BENCH_BEN, "2026-10-15", "2026-11");
    staff_contract cai = bench_summarised(BENCH_CAI, "2026-10-15", "2026-11");
    bool ready = bench_scene() && contracts_bench_put(&ben) && contracts_bench_put(&cai);
    ready = ready && night_shift(1, "2026-11-06", BENCH_CAI) && night_shift(1, "2026-11-06", BENCH_BEN);
    ready = ready && night_shift(2, "2026-11-07", BENCH_BEN) && night_shift(3, "2026-11-07", BENCH_DIA);
    ready = ready && night_shift(4, "2026-12-01", BENCH_BEN);
    g_rows[0] = contracts_bench_row(bench_at("2026-11-06", 22, 0), NIGHT_MINUTES, BENCH_BEN, (bench_place){BENCH_BAR, FIRST_SLOT + 1});
    g_rows[1] = contracts_bench_row(bench_at("2026-11-06", 22, 0), NIGHT_MINUTES, BENCH_CAI, (bench_place){BENCH_BAR, FIRST_SLOT});
    g_rows[2] = contracts_bench_row(bench_at("2026-11-07", 22, 0), NIGHT_MINUTES, BENCH_BEN, (bench_place){BENCH_BAR, FIRST_SLOT});
    return ready;
}

static size_t month_findings(void) {
    return bench_findings("2026-11-01", "2026-11-30", g_found);
}

static void t_the_fingerprint_hashes_the_declared_shifts_of_the_month_in_order(ctest_t *test) {
    contracts_print fingerprint;
    contracts_world world = contracts_bench_world();
    CHECK(test, scene());
    CHECK(test, contracts_fingerprint(&world, november(), &fingerprint));
    CHECK_EQ_U64(test, fingerprint.shifts, 3);
    CHECK_EQ_U64(test, fingerprint.minutes, 3 * 450);
    CHECK_EQ_U64(test, fingerprint.hash, bench_hash(g_rows, 3));
}

static void t_a_month_with_declared_shifts_and_no_approval_is_rule_12(ctest_t *test) {
    size_t count;
    CHECK(test, scene());
    count = month_findings();
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED)->night, november());
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED)->value, 3);
    CHECK_EQ_U64(test, bench_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED)->person, 0);
}

static void t_a_month_with_only_undeclared_shifts_needs_no_schedule(ctest_t *test) {
    size_t count;
    CHECK(test, bench_scene() && night_shift(1, "2026-11-06", BENCH_DIA));
    count = month_findings();
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED), 0);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_NOT_DECLARED), 1);
}

static void t_the_staged_shifts_approve_on_time_and_clear_rule_12(ctest_t *test) {
    size_t count;
    CHECK(test, scene());
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), g_rows, 3, bench_at("2026-10-28", 12, 0)), BENCH_ACCEPTED);
    count = month_findings();
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED), 0);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_APPROVED_LATE), 0);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_CHANGED_SINCE_APPROVAL), 0);
}

static void t_an_approval_after_the_month_started_is_rule_14(ctest_t *test) {
    size_t count;
    CHECK(test, scene());
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), g_rows, 3, bench_at("2026-11-02", 12, 0)), BENCH_ACCEPTED);
    count = month_findings();
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_APPROVED_LATE), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_APPROVED_LATE)->value, 3);
}

static void t_a_shift_added_after_approval_is_rule_15_and_approved_rows_stay(ctest_t *test) {
    const staff_schedule_row *rows[ROWS];
    contracts_rows_page page = {.rows = rows, .skip = 0, .cap = ROWS};
    size_t count;
    CHECK(test, scene());
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), g_rows, 3, bench_at("2026-10-28", 12, 0)), BENCH_ACCEPTED);
    CHECK(test, night_shift(5, "2026-11-20", BENCH_CAI));
    count = month_findings();
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_CHANGED_SINCE_APPROVAL), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_CHANGED_SINCE_APPROVAL)->value, 4);
    CHECK_EQ_U64(test, contracts_approved_rows(contracts_bench_book(), november(), &page), 3);
    CHECK_EQ_MEM(test, rows[2], sizeof g_rows[2], &g_rows[2], sizeof g_rows[2]);
}

static void t_a_new_approval_of_the_changed_month_clears_rule_15(ctest_t *test) {
    size_t count;
    CHECK(test, scene());
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), g_rows, 3, bench_at("2026-10-28", 12, 0)), BENCH_ACCEPTED);
    CHECK(test, night_shift(5, "2026-11-20", BENCH_CAI));
    g_rows[3] = contracts_bench_row(bench_at("2026-11-20", 22, 0), NIGHT_MINUTES, BENCH_CAI, (bench_place){BENCH_BAR, FIRST_SLOT});
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), g_rows, ROWS, bench_at("2026-10-29", 12, 0)),
                 BENCH_ACCEPTED);
    count = month_findings();
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_CHANGED_SINCE_APPROVAL), 0);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals_made, 2);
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
