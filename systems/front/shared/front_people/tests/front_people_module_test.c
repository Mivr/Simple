#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/shared/front_people/tests/front_people_bench.h"

static void t_the_module_is_named_front_people_and_holds_one_selector(ctest_t *test) {
    CHECK_EQ_STR(test, front_people_module.name, "front.people");
    CHECK_EQ_U64(test, front_people_module.selector_count, 1);
    CHECK_EQ_STR(test, front_people_module.selectors[0].name, "front.people");
    CHECK_EQ_U64(test, front_people_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, front_people_module.selectors[0].bytes, FRONT_PEOPLE_STATE_BYTES);
    CHECK_EQ_U64(test, front_people_module.state_bytes, FRONT_PEOPLE_STATE_BYTES);
}

static void t_the_module_has_no_handler_and_no_read(ctest_t *test) {
    CHECK_EQ_U64(test, front_people_module.handler_count, 0);
    CHECK_EQ_U64(test, front_people_module.read_count, 0);
    CHECK_EQ_U64(test, front_people_module.slot_count, 0);
    CHECK_EQ_U64(test, front_people_module.scratch_bytes, 0);
}

static void t_the_module_folds_the_four_foreign_facts_in_order(ctest_t *test) {
    static const uint16_t kinds[] = {FRONT_FOREIGN_PEOPLE_ADDED, FRONT_FOREIGN_PEOPLE_NAMED, FRONT_FOREIGN_PEOPLE_EMAIL_SET,
                                     FRONT_FOREIGN_PEOPLE_REMOVED};
    const ev_selector *selector = &front_people_module.selectors[0];
    CHECK_EQ_U64(test, selector->fold_count, 4);
    for (uint32_t index = 0; index < 4 && index < selector->fold_count; index++) {
        CHECK_EQ_U64(test, selector->folds[index].kind, kinds[index]);
        CHECK_EQ_U64(test, selector->folds[index].least, selector->folds[index].entry->fixed_bytes);
        CHECK(test, selector->folds[index].entry->border == EV_EXTERNAL);
    }
}

static void t_the_bench_plans_it_as_a_system_scope_instance(ctest_t *test) {
    CHECK(test, front_people_bench_open());
    CHECK(test, front_people_bench_people() != NULL);
}

CTEST_SUITE("front_people_module",
    {"the_module_is_named_front_people_and_holds_one_selector", t_the_module_is_named_front_people_and_holds_one_selector},
    {"the_module_has_no_handler_and_no_read", t_the_module_has_no_handler_and_no_read},
    {"the_module_folds_the_four_foreign_facts_in_order", t_the_module_folds_the_four_foreign_facts_in_order},
    {"the_bench_plans_it_as_a_system_scope_instance", t_the_bench_plans_it_as_a_system_scope_instance})
