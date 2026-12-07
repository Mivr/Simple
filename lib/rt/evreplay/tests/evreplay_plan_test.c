#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

typedef struct run_facts {
    evreplay_rc result;
    uint64_t steps;
    uint64_t records;
    uint64_t imported;
    uint64_t pending;
    uint64_t next_front;
    uint64_t next_tally;
} run_facts;

static run_facts facts_of(evreplay_rc result, const evreplay_report *report) {
    run_facts facts = {result, report->steps, report->records, report->imported, report->pending,
                       evreplay_next_seq(kit_replayed(), FRONT), evreplay_next_seq(kit_replayed(), TALLY)};
    return facts;
}

static run_facts run_once(const evreplay_config *config) {
    evreplay_report report;
    evreplay_rc result = replay_kit_replay(config, &report);
    return facts_of(result, &report);
}

static bool facts_equal(const run_facts *left, const run_facts *right) {
    if (left->result != right->result || left->steps != right->steps || left->records != right->records) return false;
    if (left->imported != right->imported || left->pending != right->pending) return false;
    return left->next_front == right->next_front && left->next_tally == right->next_tally;
}

static bool wiring_clean(const evwire_report *wiring) {
    if (wiring->finding != EVWIRE_OK || wiring->system != EVWIRE_NONE || wiring->kind != EVWIRE_NONE) return false;
    return wiring->bytes == 0 && wiring->catalog.result == EVCAT_OK;
}

static void t_a_planned_replay_runs_like_a_fresh_one_twice(ctest_t *test) {
    static evreplay_config config;
    static evwire_report wiring;
    static kit_model model;
    static run_facts fresh;
    static run_facts fold;
    static run_facts planned;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    config.fold_only = true;
    fold = run_once(&config);
    config.fold_only = false;
    fresh = run_once(&config);
    CHECK_EQ_I64(test, evreplay_plan(kit_replayed(), &replay_app, config.tables, &wiring), EVREPLAY_SAME);
    CHECK(test, wiring_clean(&wiring));
    config.fold_only = true;
    planned = run_once(&config);
    CHECK(test, facts_equal(&planned, &fold));
    CHECK_EQ_U64(test, kit_replayed()->planned, EVREPLAY_PLANNED);
    config.fold_only = false;
    planned = run_once(&config);
    CHECK(test, facts_equal(&planned, &fresh));
    CHECK_EQ_U64(test, kit_replayed()->planned, EVREPLAY_PLANNED);
    CHECK(test, wiring_clean(&kit_replayed()->report.wiring));
    CHECK(test, kit_model_fold(&model));
    CHECK(test, evreplay_kit_states_match(&model));
}

static void t_other_tables_or_application_build_a_new_plan(ctest_t *test) {
    static evreplay_config config;
    static run_facts fresh;
    static run_facts smaller;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    fresh = run_once(&config);
    CHECK_EQ_I64(test, evreplay_plan(kit_replayed(), &replay_app, config.tables, NULL), EVREPLAY_SAME);
    config.tables.kind_cap = KIT_KINDS - 1u;
    smaller = run_once(&config);
    CHECK(test, facts_equal(&smaller, &fresh));
    CHECK(test, kit_replayed()->planned != EVREPLAY_PLANNED);
    CHECK_EQ_I64(test, evreplay_plan(kit_replayed(), &replay_app, config.tables, NULL), EVREPLAY_SAME);
    config = evreplay_kit_config(&replay_app_broken);
    CHECK(test, replay_kit_replay(&config, NULL) != EVREPLAY_SAME);
    CHECK(test, kit_replayed()->planned != EVREPLAY_PLANNED);
}

static void t_a_failed_plan_is_not_kept(ctest_t *test) {
    static evreplay_config config;
    static evwire_report wiring;
    static run_facts fresh;
    static run_facts again;
    CHECK_EQ_I64(test, evreplay_plan(NULL, &replay_app, evreplay_kit_config(&replay_app).tables, NULL), EVREPLAY_ARG);
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app_broken);
    fresh = run_once(&config);
    CHECK(test, fresh.result != EVREPLAY_SAME);
    CHECK_EQ_I64(test, evreplay_plan(kit_replayed(), &replay_app_broken, config.tables, &wiring), fresh.result);
    CHECK(test, kit_replayed()->planned != EVREPLAY_PLANNED);
    CHECK(test, wiring.finding != EVWIRE_OK);
    again = run_once(&config);
    CHECK(test, facts_equal(&again, &fresh));
}

static void t_a_failed_run_keeps_the_plan_but_answers_nothing(ctest_t *test) {
    static evreplay_config config;
    uint32_t bytes = 0;
    CHECK(test, kit_clean_file());
    config = evreplay_kit_config(&replay_app);
    CHECK_EQ_I64(test, evreplay_plan(kit_replayed(), &replay_app, config.tables, NULL), EVREPLAY_SAME);
    CHECK(test, kit_seal_change(RAWFILE_HEADER_BYTES + 24, 0x01));
    CHECK(test, replay_kit_replay(&config, NULL) != EVREPLAY_SAME);
    CHECK_EQ_U64(test, kit_replayed()->planned, EVREPLAY_PLANNED);
    CHECK_EQ_U64(test, evreplay_selector(kit_replayed(), FRONT, "desk.book"), EVPLAN_NONE);
    CHECK(test, evreplay_state(kit_replayed(), FRONT, 0, &bytes) == NULL);
    CHECK(test, kit_seal_change(RAWFILE_HEADER_BYTES + 24, 0x01));
    CHECK_EQ_I64(test, replay_kit_replay(&config, NULL), EVREPLAY_SAME);
    CHECK(test, evreplay_selector(kit_replayed(), FRONT, "desk.book") != EVPLAN_NONE);
}

CTEST_SUITE("evreplay_plan", {"a_planned_replay_runs_like_a_fresh_one_twice", t_a_planned_replay_runs_like_a_fresh_one_twice},
            {"other_tables_or_application_build_a_new_plan", t_other_tables_or_application_build_a_new_plan},
            {"a_failed_plan_is_not_kept", t_a_failed_plan_is_not_kept},
            {"a_failed_run_keeps_the_plan_but_answers_nothing", t_a_failed_run_keeps_the_plan_but_answers_nothing})
