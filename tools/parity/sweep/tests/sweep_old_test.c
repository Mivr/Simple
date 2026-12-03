#include "ctest/ctest.h"
#include "tools/parity/sweep/tests/sweepkit.h"
#include "tools/parity/sweep/tests/sweepold.h"

static bool runs_whole(const char *name) {
    if (sweepold_run(name) != PARITY_OLD_OK) {
        return false;
    }
    return sweepold_lines() == sweepold_steps() + 1u && sweepkit_lines(sweepold_transcript(), "case sweep-") == 1u;
}

static void t_a_sweep_case_runs_on_the_old_app(ctest_t *test) {
    CHECK(test, runs_whole("cash.void"));
    CHECK(test, sweepkit_has_line(sweepold_transcript(), "1 1 entry_id: required.\\n"));
    CHECK(test, sweepkit_has_line(sweepold_transcript(), "6 1 unknown argument: zz_unknown.\\n"));
}

static void t_every_wrong_value_is_an_answer_not_a_stop(ctest_t *test) {
    CHECK(test, runs_whole("labour.set_role"));
    CHECK(test, sweepkit_has_line(sweepold_transcript(), "1 1 position: required.\\n"));
    CHECK(test, sweepold_steps() > 30);
}

static void t_a_case_with_an_array_and_a_long_line_runs(ctest_t *test) {
    CHECK(test, runs_whole("books.submit_lines"));
    CHECK(test, sweepold_steps() > 30);
}

static void t_a_case_without_arguments_runs(ctest_t *test) {
    CHECK(test, runs_whole("calendar.series"));
    CHECK_EQ_U64(test, sweepold_steps(), 6);
}

static void t_one_action_of_every_family_runs(ctest_t *test) {
    static const char *const first_actions[] = {
        "calendar.upcoming",
    "people.list",
    "sync.status",
    "feedback.request",
    "money.get",
    "pos.list_products",
    "reservations.list",
    "shifts.list",
    "cash.list",
    "notifications.list",
    "bank.card_income",
    "invoices.submit_file",
    "books.accounts",
    "monthend.status",
    "labour.contracts",
    };
    size_t index;
    for (index = 0; index < sizeof first_actions / sizeof first_actions[0]; index++) {
        CHECK(test, runs_whole(first_actions[index]));
        CHECK(test, sweepold_steps() > 5u);
    }
}

CTEST_SUITE("sweep_old", {"one_action_of_every_family_runs", t_one_action_of_every_family_runs},
            {"a_sweep_case_runs_on_the_old_app", t_a_sweep_case_runs_on_the_old_app},
            {"every_wrong_value_is_an_answer_not_a_stop", t_every_wrong_value_is_an_answer_not_a_stop},
            {"a_case_with_an_array_and_a_long_line_runs", t_a_case_with_an_array_and_a_long_line_runs},
            {"a_case_without_arguments_runs", t_a_case_without_arguments_runs})
