#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { NIGHT_MINUTES = 480, ROWS = 2 };

static contracts_book twice;
static contracts_book once;
static contracts_book before;
static contracts_finding live_found[BENCH_FINDINGS_CAP];
static contracts_finding replayed_found[BENCH_FINDINGS_CAP];

static bool night_shift(unsigned event, const char *night, uint32_t person) {
    bench_shift_spec record = {event, night, 22, 0, NIGHT_MINUTES, BENCH_BAR, person, true};
    return bench_shift(&record);
}

static bool history(void) {
    staff_contract ben = bench_summarised(BENCH_BEN, "2026-10-15", "2026-11");
    staff_contract refused = bench_contract(99, STAFF_KIND_PART_TIME, "2026-10-15", BENCH_PART_DAILY);
    staff_schedule_row rows[ROWS];
    bool ready = bench_scene() && contracts_bench_put(&ben) && contracts_bench_role(BENCH_BAR, STAFF_ROLE_BAR);
    ready = ready && bench_put_verdict(&refused) == STAFF_CONTRACT_REASON_UNKNOWN;
    ready = ready && night_shift(1, "2026-11-06", BENCH_BEN) && night_shift(2, "2026-11-07", BENCH_BEN);
    rows[0] = contracts_bench_row(bench_at("2026-11-06", 22, 0), NIGHT_MINUTES, BENCH_BEN, (bench_place){BENCH_BAR, 1});
    rows[1] = contracts_bench_row(bench_at("2026-11-07", 22, 0), NIGHT_MINUTES, BENCH_BEN, (bench_place){BENCH_BAR, 1});
    ready = ready && bench_stage_and_approve(contracts_bench_month("2026-11"), rows, ROWS, bench_at("2026-10-28", 12, 0)) ==
                         BENCH_ACCEPTED;
    return ready && bench_stage_and_approve(contracts_bench_month("2026-11"), rows, 1, bench_at("2026-10-29", 12, 0)) ==
                        BENCH_ACCEPTED;
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, history());
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals_made, 2);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rejected, 1);
    memcpy(&before, contracts_bench_book(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(contracts_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, contracts_bench_book(), sizeof before, &before, sizeof before);
}

static void t_the_logged_facts_folded_alone_give_the_live_bytes(ctest_t *test) {
    CHECK(test, history());
    CHECK(test, bench_replay_into(&once, false));
    CHECK_EQ_MEM(test, &once, sizeof once, contracts_bench_book(), sizeof once);
}

static void t_state_facts_applied_twice_give_the_bytes_of_once(ctest_t *test) {
    CHECK(test, history());
    CHECK(test, bench_replay_into(&once, false));
    CHECK(test, bench_replay_into(&twice, true));
    CHECK_EQ_MEM(test, &twice, sizeof twice, &once, sizeof once);
}

static void t_the_selectors_give_the_same_answers_after_a_refold(ctest_t *test) {
    size_t live;
    size_t replayed;
    CHECK(test, history());
    live = bench_findings("2026-11-01", "2026-11-30", live_found);
    CHECK_EQ_I64(test, evtest_kit_refold(contracts_bench_kit()), EVTEST_OK);
    replayed = bench_findings("2026-11-01", "2026-11-30", replayed_found);
    CHECK(test, live > 0);
    CHECK_EQ_U64(test, replayed, live);
    CHECK_EQ_MEM(test, replayed_found, replayed * sizeof live_found[0], live_found, live * sizeof live_found[0]);
}

CTEST_SUITE("contracts_replay",
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"the_logged_facts_folded_alone_give_the_live_bytes", t_the_logged_facts_folded_alone_give_the_live_bytes},
    {"state_facts_applied_twice_give_the_bytes_of_once", t_state_facts_applied_twice_give_the_bytes_of_once},
    {"the_selectors_give_the_same_answers_after_a_refold", t_the_selectors_give_the_same_answers_after_a_refold})
