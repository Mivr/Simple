#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { ROW_MINUTES = 60 };

static contracts_book before;
static contracts_book full;
static staff_schedule_row rows[CONTRACTS_STAGING_CAP];

static bool fold_planned_into(contracts_book *state, int32_t month, const staff_schedule_row *row) {
    staff_planned planned = {.month_day = month, .index = 0, .row_count = 1};
    unsigned char payload[sizeof planned + sizeof *row];
    memcpy(payload, &planned, sizeof planned);
    memcpy(payload + sizeof planned, row, sizeof *row);
    return bench_fold_into(state, STAFF_CONTRACTS_PLANNED_SET, payload, sizeof payload);
}

static bool fill_contracts(void) {
    for (uint16_t index = 1; index <= CONTRACTS_CAP; index++) {
        staff_contract contract = bench_contract(BENCH_EVA, STAFF_KIND_CIVIL, "2026-01-01", 0);
        contract.contract = index;
        contract.start_day += index;
        if (!bench_fold_into(&full, STAFF_CONTRACTS_CONTRACT_SET, &contract, sizeof contract)) return false;
    }
    for (uint8_t position = 1; position <= CONTRACTS_ROLES_CAP; position++) {
        staff_role role = {.position = position, .role = STAFF_ROLE_BAR};
        if (!bench_fold_into(&full, STAFF_CONTRACTS_ROLE_SET, &role, sizeof role)) return false;
    }
    return true;
}

static bool fill_approvals(void) {
    int32_t month = contracts_bench_month("2026-01");
    for (int index = 0; index < CONTRACTS_APPROVALS_CAP; index++) {
        staff_schedule_row row = contracts_bench_row(bench_at("2026-01-01", 22, 0) + index, ROW_MINUTES, BENCH_BEN, (bench_place){BENCH_BAR, 1});
        staff_approval approval = {.month_day = month, .person = BENCH_ANA, .shifts = 1};
        if (!fold_planned_into(&full, month, &row)) return false;
        if (!bench_fold_into(&full, STAFF_CONTRACTS_APPROVED, &approval, sizeof approval)) return false;
        month = eutime_month_next(month);
    }
    return true;
}

static bool fill_all(void) {
    memset(&full, 0, sizeof full);
    return fill_contracts() && fill_approvals();
}

static unsigned fold_extremes_of_contracts(void) {
    staff_contract contract = bench_contract(BENCH_EVA, STAFF_KIND_CIVIL, "2026-01-01", 0);
    staff_role role = {.position = CONTRACTS_ROLES_CAP + 1, .role = STAFF_ROLE_BAR};
    unsigned counted = 0;
    uint16_t ids[] = {0, CONTRACTS_CAP + 1, CONTRACTS_CAP + 2, UINT16_MAX};
    for (unsigned index = 0; index < sizeof ids / sizeof ids[0]; index++) {
        contract.contract = ids[index];
        counted += bench_fold_into(&full, STAFF_CONTRACTS_CONTRACT_SET, &contract, sizeof contract) ? 1u : 0u;
    }
    for (unsigned index = 0; index < 3; index++) {
        role.position = index == 0 ? 0 : (index == 1 ? CONTRACTS_ROLES_CAP + 1 : UINT8_MAX);
        counted += bench_fold_into(&full, STAFF_CONTRACTS_ROLE_SET, &role, sizeof role) ? 1u : 0u;
    }
    return counted;
}

static unsigned fold_extremes_of_approvals(void) {
    staff_approval approval = {.month_day = contracts_bench_month("2026-01") + 1, .person = BENCH_ANA, .shifts = UINT32_MAX};
    staff_schedule_row row = rows[0];
    unsigned counted = 0;
    counted += bench_fold_into(&full, STAFF_CONTRACTS_APPROVED, &approval, sizeof approval) ? 1u : 0u;
    approval.month_day = contracts_bench_month("2099-12");
    approval.shifts = 1;
    counted += bench_fold_into(&full, STAFF_CONTRACTS_APPROVED, &approval, sizeof approval) ? 1u : 0u;
    approval.month_day = INT32_MIN;
    counted += bench_fold_into(&full, STAFF_CONTRACTS_APPROVED, &approval, sizeof approval) ? 1u : 0u;
    approval.month_day = INT32_MAX;
    counted += bench_fold_into(&full, STAFF_CONTRACTS_APPROVED, &approval, sizeof approval) ? 1u : 0u;
    row.end_utc = INT64_MAX;
    row.start_utc = INT64_MIN;
    counted += fold_planned_into(&full, contracts_bench_month("2026-01"), &row) ? 1u : 0u;
    return counted;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    unsigned counted;
    rows[0] = contracts_bench_row(bench_at("2026-01-01", 22, 0), ROW_MINUTES, BENCH_BEN, (bench_place){BENCH_BAR, 1});
    CHECK(test, fill_all());
    CHECK_EQ_U64(test, full.n_contracts, CONTRACTS_CAP);
    CHECK_EQ_U64(test, full.n_approvals, CONTRACTS_APPROVALS_CAP);
    memcpy(&before, &full, sizeof before);
    counted = fold_extremes_of_contracts() + fold_extremes_of_approvals();
    before.n_rejected += counted;
    CHECK_EQ_U64(test, full.n_rejected, counted);
    CHECK_EQ_MEM(test, &full, sizeof full, &before, sizeof before);
}

static bool one_row_approval(void) {
    rows[0] = contracts_bench_row(bench_at("2026-11-06", 22, 0), ROW_MINUTES, BENCH_BEN, (bench_place){BENCH_BAR, 1});
    return bench_scene();
}

static uint8_t approve_one(void) {
    return bench_stage_and_approve(contracts_bench_month("2026-11"), rows, 1, bench_at("2026-10-28", 12, 0));
}

static void t_approve_on_a_stored_row_count_past_the_limit_is_refused_full(ctest_t *test) {
    CHECK(test, one_row_approval());
    bench_book_to_change()->n_rows = UINT32_MAX;
    CHECK_EQ_U64(test, approve_one(), STAFF_CONTRACT_REASON_FULL);
    bench_book_to_change()->n_rows = CONTRACTS_ROWS_CAP;
    CHECK_EQ_U64(test, approve_one(), STAFF_CONTRACT_REASON_FULL);
    bench_book_to_change()->n_rows = CONTRACTS_ROWS_CAP - 1;
    CHECK_EQ_U64(test, approve_one(), BENCH_ACCEPTED);
}

static void t_approve_over_stored_shifts_past_the_rows_is_refused_full(ctest_t *test) {
    CHECK(test, one_row_approval());
    bench_book_to_change()->approval[0] = (staff_approval){.month_day = contracts_bench_month("2026-11"), .person = 1,
                                                           .shifts = UINT32_MAX};
    bench_book_to_change()->n_approvals = 1;
    bench_book_to_change()->n_rows = 3;
    CHECK_EQ_U64(test, approve_one(), STAFF_CONTRACT_REASON_FULL);
    bench_book_to_change()->approval[0].shifts = 4;
    CHECK_EQ_U64(test, approve_one(), STAFF_CONTRACT_REASON_FULL);
    bench_book_to_change()->approval[0].shifts = 3;
    CHECK_EQ_U64(test, approve_one(), BENCH_ACCEPTED);
}

static void t_approve_on_a_stored_approval_count_past_the_limit_is_full(ctest_t *test) {
    CHECK(test, one_row_approval());
    bench_book_to_change()->n_approvals = UINT32_MAX;
    CHECK(test, contracts_approval_of(contracts_bench_book(), contracts_bench_month("2026-11")) == NULL);
    CHECK_EQ_U64(test, approve_one(), STAFF_CONTRACT_REASON_FULL);
}

static void t_a_put_on_a_stored_contract_count_past_the_limit_is_refused_full(ctest_t *test) {
    staff_contract contract = bench_contract(BENCH_BEN, STAFF_KIND_CIVIL, "2026-10-15", 0);
    CHECK(test, bench_scene());
    bench_book_to_change()->n_contracts = UINT32_MAX;
    CHECK_EQ_U64(test, contracts_used(contracts_bench_book()), CONTRACTS_CAP);
    CHECK(test, contracts_get(contracts_bench_book(), CONTRACTS_CAP + 1) == NULL);
    CHECK_EQ_U64(test, bench_put_verdict(&contract), STAFF_CONTRACT_REASON_FULL);
}

static void t_the_rows_of_stored_shifts_past_the_array_are_not_read(ctest_t *test) {
    const staff_schedule_row *held[2];
    contracts_rows_page page = {.rows = held, .skip = 0, .cap = 2};
    CHECK(test, bench_scene());
    bench_book_to_change()->approval[0] = (staff_approval){.month_day = contracts_bench_month("2026-10"), .person = 1,
                                                           .shifts = UINT32_MAX};
    bench_book_to_change()->approval[1] = (staff_approval){.month_day = contracts_bench_month("2026-11"), .person = 1,
                                                           .shifts = 2};
    bench_book_to_change()->n_approvals = 2;
    bench_book_to_change()->n_rows = 5;
    CHECK_EQ_U64(test, contracts_approved_rows(contracts_bench_book(), contracts_bench_month("2026-11"), &page), 0);
    page.skip = SIZE_MAX / 2;
    CHECK_EQ_U64(test, contracts_approved_rows(contracts_bench_book(), contracts_bench_month("2026-10"), &page), 0);
}

static void t_a_fold_over_stored_shifts_past_the_rows_is_counted(ctest_t *test) {
    int32_t month = contracts_bench_month("2026-11");
    staff_approval again = {.month_day = month, .person = BENCH_ANA, .shifts = 200, .minutes = 7};
    memset(&full, 0, sizeof full);
    full.approval[0] = (staff_approval){.month_day = month, .person = BENCH_ANA, .shifts = 200};
    full.n_approvals = 1;
    full.n_rows = 3;
    full.staging_month = month;
    full.n_staged = 200;
    memcpy(&before, &full, sizeof before);
    CHECK(test, bench_fold_into(&full, STAFF_CONTRACTS_APPROVED, &again, sizeof again));
    before.n_rejected = 1;
    CHECK_EQ_MEM(test, &full, sizeof full, &before, sizeof before);
}

CTEST_SUITE("contracts_stored",
    {"a_fold_over_stored_shifts_past_the_rows_is_counted", t_a_fold_over_stored_shifts_past_the_rows_is_counted},
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"approve_on_a_stored_row_count_past_the_limit_is_refused_full",
     t_approve_on_a_stored_row_count_past_the_limit_is_refused_full},
    {"approve_over_stored_shifts_past_the_rows_is_refused_full",
     t_approve_over_stored_shifts_past_the_rows_is_refused_full},
    {"approve_on_a_stored_approval_count_past_the_limit_is_full",
     t_approve_on_a_stored_approval_count_past_the_limit_is_full},
    {"a_put_on_a_stored_contract_count_past_the_limit_is_refused_full",
     t_a_put_on_a_stored_contract_count_past_the_limit_is_refused_full},
    {"the_rows_of_stored_shifts_past_the_array_are_not_read",
     t_the_rows_of_stored_shifts_past_the_array_are_not_read})
