#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/contracts/tests/cfx.h"

enum { NIGHT_MINUTES = 480, ROWS = 2 };

static contracts_slice_t g_twice, g_once;
static contracts_coverage_t g_live_coverage, g_replayed_coverage;
static contracts_finding_t g_live_found[CFX_FINDINGS_CAP], g_replayed_found[CFX_FINDINGS_CAP];

static bool night_shift(unsigned event, const char *night, uint32_t person) {
    cfx_shift_t record = {event, night, 22, 0, NIGHT_MINUTES, CFX_BAR, person, true};
    return cfx_shift(&record);
}

static bool history(void) {
    contracts_contract_t ben = cfx_summarised(CFX_BEN, "2026-10-15", "2026-11");
    contracts_contract_t refused = cfx_contract(99, CONTRACTS_PART_TIME, "2026-10-15", CFX_PART_DAILY);
    contracts_row_t rows[ROWS];
    bool ready = cfx_open() && cfx_put(&ben) && cfx_role(CFX_BAR, CONTRACTS_ROLE_BAR);
    ready = ready && cfx_send(CONTRACTS_PUT, &refused, sizeof refused) == 1;
    ready = ready && night_shift(1, "2026-11-06", CFX_BEN) && night_shift(2, "2026-11-07", CFX_BEN);
    rows[0] = cfx_row(cfx_at("2026-11-06", 22, 0), NIGHT_MINUTES, CFX_BEN, CFX_BAR, 1);
    rows[1] = cfx_row(cfx_at("2026-11-07", 22, 0), NIGHT_MINUTES, CFX_BEN, CFX_BAR, 1);
    ready = ready && cfx_stage(cfx_month("2026-11"), rows, ROWS) == CFX_ACCEPTED;
    ready = ready && cfx_approve_now(cfx_month("2026-11"), cfx_at("2026-10-28", 12, 0)) == CFX_ACCEPTED;
    ready = ready && cfx_stage(cfx_month("2026-11"), rows, 1) == CFX_ACCEPTED;
    ready = ready && cfx_approve_now(cfx_month("2026-11"), cfx_at("2026-10-29", 12, 0)) == CFX_ACCEPTED;
    ready = ready && cfx_receipts(cfx_day("2026-11-07"), SALES_REG_BAR, 11, 50, 700);
    return ready && cfx_tick(cfx_at("2026-11-25", 12, 30)) && cfx_tick(cfx_at("2026-11-25", 12, 40));
}

static bool contracts_fact(uint16_t type) {
    return type >= CONTRACTS_CONTRACT_SET && type <= CONTRACTS_PLANNED_SET;
}

static void fold_logged(contracts_slice_t *slice, bool state_twice) {
    size_t index;
    for (index = 0; index < cfx_logged_facts(); index++) {
        const ev_t *fact = cfx_logged(index);
        if (!contracts_fact(fact->h.type)) continue;
        contracts_fold(slice, fact);
        if (state_twice && fact->h.type != CONTRACTS_REJECTED) contracts_fold(slice, fact);
    }
}

static void t_replaying_the_log_rebuilds_the_contracts_and_notify_slices(ctest_t *test) {
    CHECK(test, history());
    CHECK_EQ_U64(test, cfx_contracts()->approvals_made, 2);
    CHECK_EQ_U64(test, cfx_contracts()->n_rejected, 1);
    CHECK(test, notify_count(cfx_notify()) >= 1);
    CHECK(test, cfx_reopen_for_replay());
    CHECK_EQ_MEM(test, hub_slice(cfx_replayed(), CONTRACTS_SLICE), sizeof(contracts_slice_t), cfx_contracts(),
                 sizeof(contracts_slice_t));
    CHECK_EQ_MEM(test, hub_slice(cfx_replayed(), NOTIFY_SLICE), sizeof(notify_slice_t), cfx_notify(),
                 sizeof(notify_slice_t));
}

static void t_the_logged_facts_folded_alone_give_the_live_bytes(ctest_t *test) {
    CHECK(test, history());
    memset(&g_once, 0, sizeof g_once);
    fold_logged(&g_once, false);
    CHECK_EQ_MEM(test, &g_once, sizeof g_once, cfx_contracts(), sizeof g_once);
}

static void t_state_facts_applied_twice_give_the_bytes_of_once(ctest_t *test) {
    CHECK(test, history());
    memset(&g_once, 0, sizeof g_once);
    memset(&g_twice, 0, sizeof g_twice);
    fold_logged(&g_once, false);
    fold_logged(&g_twice, true);
    CHECK_EQ_MEM(test, &g_twice, sizeof g_twice, &g_once, sizeof g_once);
}

static void t_the_selectors_give_the_same_answers_after_a_replay(ctest_t *test) {
    const contracts_slice_t *slice;
    size_t live, replayed;
    CHECK(test, history() && cfx_reopen_for_replay());
    slice = hub_slice(cfx_replayed(), CONTRACTS_SLICE);
    live = cfx_findings("2026-11-01", "2026-11-30", g_live_found);
    replayed = contracts_findings(slice, hub_slice(cfx_replayed(), SHIFTS_SLICE),
                                  hub_slice(cfx_replayed(), CLUB_SLICE_CALENDAR),
                                  hub_slice(cfx_replayed(), CLUB_SLICE_PEOPLE), cfx_day("2026-11-01"),
                                  cfx_day("2026-11-30"), g_replayed_found, CFX_FINDINGS_CAP, NULL);
    CHECK(test, live > 0);
    CHECK_EQ_U64(test, replayed, live);
    CHECK_EQ_MEM(test, g_replayed_found, replayed * sizeof g_live_found[0], g_live_found,
                 live * sizeof g_live_found[0]);
    CHECK(test, contracts_coverage(cfx_contracts(), cfx_shifts(), cfx_cal(), cfx_sales(), NULL, cfx_day("2026-11-07"),
                                   &g_live_coverage));
    CHECK(test, contracts_coverage(slice, hub_slice(cfx_replayed(), SHIFTS_SLICE),
                                   hub_slice(cfx_replayed(), CLUB_SLICE_CALENDAR),
                                   hub_slice(cfx_replayed(), SALES_SLICE), NULL, cfx_day("2026-11-07"),
                                   &g_replayed_coverage));
    CHECK_EQ_MEM(test, &g_replayed_coverage, sizeof g_replayed_coverage, &g_live_coverage, sizeof g_live_coverage);
}

CTEST_SUITE("contracts_replay",
    {"replaying_the_log_rebuilds_the_contracts_and_notify_slices",
     t_replaying_the_log_rebuilds_the_contracts_and_notify_slices},
    {"the_logged_facts_folded_alone_give_the_live_bytes", t_the_logged_facts_folded_alone_give_the_live_bytes},
    {"state_facts_applied_twice_give_the_bytes_of_once", t_state_facts_applied_twice_give_the_bytes_of_once},
    {"the_selectors_give_the_same_answers_after_a_replay", t_the_selectors_give_the_same_answers_after_a_replay})
