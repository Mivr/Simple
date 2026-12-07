#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/fixture.h"

static evtest bench;
static evtest unopened;

static void t_state_by_name_is_the_state_object_of_the_instance(ctest_t *test) {
    uint32_t bytes = 0;
    const void *state;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    state = evtest_state(&bench, "counts.totals", &bytes);
    CHECK(test, state == &fixture_totals);
    CHECK_EQ_U64(test, bytes, sizeof(counts_totals));
}

static void t_state_by_name_follows_folds(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 8, 77), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_state(&bench)->total[7], 77);
    CHECK_EQ_I64(test, fixture_totals.total[7], 77);
}

static void t_state_by_name_with_the_subsystem_prefix(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK(test, evtest_state(&bench, "counts/counts.totals", &bytes) == &fixture_totals);
    CHECK_EQ_U64(test, bytes, sizeof(counts_totals));
}

static void t_state_of_a_system_scope_selector(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK(test, evtest_state(&bench, "fixture.starts", &bytes) == &fixture_clock);
    CHECK_EQ_U64(test, bytes, sizeof(fixture_clock_state));
}

static void t_unknown_selector_has_no_state(ctest_t *test) {
    uint32_t bytes = 99;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK(test, evtest_state(&bench, "counts.missing", &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, evtest_state(&bench, "", &bytes) == NULL);
    CHECK(test, evtest_state(&bench, "counts.totalsx", &bytes) == NULL);
}

static void t_state_arguments(ctest_t *test) {
    uint32_t bytes = 99;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK(test, evtest_state(NULL, "counts.totals", &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, evtest_state(&bench, NULL, &bytes) == NULL);
    CHECK(test, evtest_state(&unopened, "counts.totals", &bytes) == NULL);
    CHECK(test, evtest_state(&bench, "counts.totals", NULL) == &fixture_totals);
}

static void t_accessors_of_a_bench_that_is_not_open(ctest_t *test) {
    ev_head head = {.kind = 5};
    const unsigned char *payload = NULL;
    CHECK_EQ_U64(test, evtest_output_count(NULL), 0);
    CHECK_EQ_U64(test, evtest_output_count(&unopened), 0);
    CHECK_EQ_U64(test, evtest_next_seq(NULL), 0);
    CHECK_EQ_U64(test, evtest_next_seq(&unopened), 0);
    CHECK_EQ_I64(test, evtest_refusal(NULL), EV_REFUSED_NONE);
    CHECK_EQ_I64(test, evtest_refusal(&unopened), EV_REFUSED_NONE);
    CHECK(test, !evtest_output(NULL, 0, &head, &payload));
    CHECK(test, !evtest_output(&unopened, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, 0);
}

static void t_capacity_constants_are_those_of_the_header(ctest_t *test) {
    CHECK_EQ_U64(test, EVTEST_MAX_KINDS, 512);
    CHECK_EQ_U64(test, EVTEST_MAX_REFS, 1024);
    CHECK_EQ_U64(test, EVTEST_MAX_INSTANCES, 28);
    CHECK_EQ_U64(test, EVTEST_MAX_INSTANCES, EV_MAX_INSTANCES + EV_MAX_SHARED);
}

static void t_bench_stays_under_64_kib(ctest_t *test) {
    CHECK(test, sizeof(evtest) < 65536);
}

static void t_result_codes_are_those_of_the_header(ctest_t *test) {
    CHECK_EQ_U64(test, EVTEST_OK, 0);
    CHECK_EQ_U64(test, EVTEST_ARG, 1);
    CHECK_EQ_U64(test, EVTEST_MEMORY, 2);
    CHECK_EQ_U64(test, EVTEST_WIRING, 3);
    CHECK_EQ_U64(test, EVTEST_UNKNOWN_KIND, 4);
    CHECK_EQ_U64(test, EVTEST_NOT_HANDLED, 5);
    CHECK_EQ_U64(test, EVTEST_INVALID, 6);
    CHECK_EQ_U64(test, EVTEST_REFUSED, 7);
    CHECK_EQ_U64(test, EVTEST_OUTPUT, 8);
}

CTEST_SUITE("state",
            {"state_by_name_is_the_state_object_of_the_instance", t_state_by_name_is_the_state_object_of_the_instance},
            {"state_by_name_follows_folds", t_state_by_name_follows_folds},
            {"state_by_name_with_the_subsystem_prefix", t_state_by_name_with_the_subsystem_prefix},
            {"state_of_a_system_scope_selector", t_state_of_a_system_scope_selector},
            {"unknown_selector_has_no_state", t_unknown_selector_has_no_state},
            {"state_arguments", t_state_arguments},
            {"accessors_of_a_bench_that_is_not_open", t_accessors_of_a_bench_that_is_not_open},
            {"capacity_constants_are_those_of_the_header", t_capacity_constants_are_those_of_the_header},
            {"bench_stays_under_64_kib", t_bench_stays_under_64_kib},
            {"result_codes_are_those_of_the_header", t_result_codes_are_those_of_the_header})
