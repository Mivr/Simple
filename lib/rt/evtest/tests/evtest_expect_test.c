#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"
#include "lib/rt/evtest/tests/fixture.h"

static evtest_kit kit;
static evtest bench;
static evtest unopened;
static const chain_hop delivered = {.from = 2, .depth = 1};

static bool deliver_one(void) {
    return chain_open(&kit, "chain.left", CHAIN_ALL) && chain_deliver_go(&kit, CHAIN_ACT_HOP, 2) == EVTEST_OK;
}

static void t_output_is_true_on_kind_length_and_bytes(ctest_t *test) {
    evtest_expect expect = {.kind = CHAIN_HOP1, .len = sizeof delivered, .payload = &delivered};
    CHECK(test, deliver_one());
    CHECK(test, evtest_output_is(&kit.bench, 0, &expect));
    CHECK(test, evtest_only_output(&kit.bench, &expect));
}

static void t_output_is_false_on_another_kind(ctest_t *test) {
    evtest_expect expect = {.kind = CHAIN_HOP2, .len = sizeof delivered, .payload = &delivered};
    CHECK(test, deliver_one());
    CHECK(test, !evtest_output_is(&kit.bench, 0, &expect));
    CHECK(test, !evtest_only_output(&kit.bench, &expect));
}

static void t_output_is_false_on_another_length(ctest_t *test) {
    static const unsigned char longer[sizeof(chain_hop) + 8] = {2, 0, 0, 0, 1};
    evtest_expect shorter = {.kind = CHAIN_HOP1, .len = sizeof delivered - 1, .payload = &delivered};
    evtest_expect wider = {.kind = CHAIN_HOP1, .len = sizeof longer, .payload = longer};
    evtest_expect empty = {.kind = CHAIN_HOP1, .len = 0, .payload = NULL};
    CHECK(test, deliver_one());
    CHECK(test, !evtest_output_is(&kit.bench, 0, &shorter));
    CHECK(test, !evtest_output_is(&kit.bench, 0, &wider));
    CHECK(test, !evtest_output_is(&kit.bench, 0, &empty));
    CHECK(test, !evtest_only_output(&kit.bench, &shorter));
}

static void t_output_is_false_on_one_byte(ctest_t *test) {
    unsigned char bytes[sizeof(chain_hop)];
    evtest_expect expect = {.kind = CHAIN_HOP1, .len = sizeof bytes, .payload = bytes};
    CHECK(test, deliver_one());
    for (uint32_t index = 0; index < sizeof bytes; index++) {
        memcpy(bytes, &delivered, sizeof bytes);
        bytes[index] ^= 0x01;
        CHECK(test, !evtest_output_is(&kit.bench, 0, &expect));
    }
    memcpy(bytes, &delivered, sizeof bytes);
    CHECK(test, evtest_output_is(&kit.bench, 0, &expect));
}

static void t_output_is_false_past_the_count(ctest_t *test) {
    evtest_expect expect = {.kind = CHAIN_HOP1, .len = sizeof delivered, .payload = &delivered};
    CHECK(test, deliver_one());
    CHECK(test, !evtest_output_is(&kit.bench, 1, &expect));
    CHECK(test, !evtest_output_is(&kit.bench, UINT32_MAX, &expect));
}

static void t_only_output_is_false_on_the_count(ctest_t *test) {
    chain_hop first = {.from = 1, .depth = 1};
    evtest_expect expect = {.kind = CHAIN_HOP1, .len = sizeof first, .payload = &first};
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK(test, !evtest_only_output(&kit.bench, &expect));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK(test, evtest_output_is(&kit.bench, 0, &expect));
    CHECK(test, !evtest_only_output(&kit.bench, &expect));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_QUIET, 0), EVTEST_OK);
    CHECK(test, !evtest_only_output(&kit.bench, &expect));
}

static void t_a_missing_expectation_is_false(ctest_t *test) {
    evtest_expect without_bytes = {.kind = CHAIN_HOP1, .len = sizeof delivered, .payload = NULL};
    CHECK(test, deliver_one());
    CHECK(test, !evtest_output_is(&kit.bench, 0, NULL));
    CHECK(test, !evtest_only_output(&kit.bench, NULL));
    CHECK(test, !evtest_output_is(&kit.bench, 0, &without_bytes));
}

static void t_expectations_of_a_bench_that_is_not_open_are_false(ctest_t *test) {
    evtest_expect expect = {.kind = CHAIN_HOP1, .len = sizeof delivered, .payload = &delivered};
    CHECK(test, !evtest_output_is(NULL, 0, &expect));
    CHECK(test, !evtest_output_is(&unopened, 0, &expect));
    CHECK(test, !evtest_only_output(NULL, &expect));
    CHECK(test, !evtest_only_output(&unopened, &expect));
}

static void t_expectations_work_on_a_plain_bench(ctest_t *test) {
    counts_added added = {.ticket = 7, .counter = 3, .total = 25};
    evtest_expect expect = {.kind = COUNTS_ADDED, .len = sizeof added, .payload = &added};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 3, 25), EVTEST_OK);
    CHECK(test, evtest_only_output(&bench, &expect));
    added.total = 26;
    CHECK(test, !evtest_only_output(&bench, &expect));
}

CTEST_SUITE("expect",
            {"output_is_true_on_kind_length_and_bytes", t_output_is_true_on_kind_length_and_bytes},
            {"output_is_false_on_another_kind", t_output_is_false_on_another_kind},
            {"output_is_false_on_another_length", t_output_is_false_on_another_length},
            {"output_is_false_on_one_byte", t_output_is_false_on_one_byte},
            {"output_is_false_past_the_count", t_output_is_false_past_the_count},
            {"only_output_is_false_on_the_count", t_only_output_is_false_on_the_count},
            {"a_missing_expectation_is_false", t_a_missing_expectation_is_false},
            {"expectations_of_a_bench_that_is_not_open_are_false",
             t_expectations_of_a_bench_that_is_not_open_are_false},
            {"expectations_work_on_a_plain_bench", t_expectations_work_on_a_plain_bench})
