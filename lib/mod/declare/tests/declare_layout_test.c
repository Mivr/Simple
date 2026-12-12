#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"

static void t_the_state_has_the_layout_of_the_header(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(declare_wait), 56);
    CHECK_EQ_U64(test, offsetof(declare_wait, seq), 32);
    CHECK_EQ_U64(test, offsetof(declare_wait, left_s), 40);
    CHECK_EQ_U64(test, offsetof(declare_wait, accepted), 49);
    CHECK_EQ_U64(test, sizeof(declare_progress), 8 + 385 * 56);
    CHECK_EQ_U64(test, offsetof(declare_progress, rows), 8);
    CHECK_EQ_U64(test, sizeof(declare_table), 48);
    CHECK_EQ_U64(test, offsetof(declare_state, progress), 48);
    CHECK_EQ_U64(test, sizeof(declare_state), 48 + 8 + 385 * 56);
    CHECK_EQ_U64(test, sizeof(declare_scratch), DECLARE_WIRE_MAX);
}

static void t_the_places_cover_every_row_a_table_can_hold(ctest_t *test) {
    CHECK_EQ_U64(test, DECLARE_PLACE_FAMILIES, DECLARE_PLACE_TOOLS + ENDPOINTS_TOOLS_MAX);
    CHECK_EQ_U64(test, DECLARE_PLACE_ACTIONS, DECLARE_PLACE_FAMILIES + ENDPOINTS_FAMILIES_MAX);
    CHECK_EQ_U64(test, DECLARE_PLACE_SERVER, DECLARE_PLACE_ACTIONS + ENDPOINTS_ACTIONS_MAX);
    CHECK_EQ_U64(test, DECLARE_PLACE_ENDPOINTS, DECLARE_PLACE_SERVER + 1);
    CHECK_EQ_U64(test, DECLARE_PLACES, DECLARE_PLACE_ENDPOINTS + ENDPOINTS_ROWS_MAX);
    CHECK_EQ_U64(test, DECLARE_WAIT_S, 60);
    CHECK_EQ_U64(test, DECLARE_SEND_MAX, 8);
}

static void t_the_descriptor_names_what_the_plan_names(ctest_t *test) {
    CHECK_EQ_STR(test, declare_module.name, "declare.rows");
    CHECK_EQ_U64(test, declare_module.state_bytes, sizeof(declare_state));
    CHECK_EQ_U64(test, declare_module.scratch_bytes, sizeof(declare_scratch));
    CHECK_EQ_U64(test, declare_module.slot_count, 4);
    CHECK_EQ_U64(test, declare_module.handler_count, 3);
    CHECK_EQ_U64(test, declare_module.read_count, 2);
    CHECK_EQ_U64(test, declare_module.selector_count, 2);
    CHECK_EQ_STR(test, declare_module.selectors[0].name, "declare.table");
    CHECK_EQ_U64(test, declare_module.selectors[0].fold_count, 0);
    CHECK_EQ_STR(test, declare_module.selectors[1].name, "declare.progress");
    CHECK_EQ_U64(test, declare_module.selectors[1].fold_count, 6);
    CHECK_EQ_U64(test, declare_module.selectors[1].offset, 48);
}

static void t_the_module_folds_the_foreign_verdict_and_handles_no_verdict(ctest_t *test) {
    CHECK(test, declare_module.slots[1] == &endpoints_verdict_entry);
    CHECK(test, declare_module.slots[3] == &clock_wake_entry);
    for (uint16_t index = 0; index < declare_module.handler_count; index++) {
        CHECK(test, declare_module.handlers[index].entry != &endpoints_verdict_entry);
        CHECK(test, declare_module.handlers[index].entry != &declare_row_entry);
    }
    CHECK_EQ_STR(test, declare_module.reads[0].selector, "declare.table");
    CHECK_EQ_STR(test, declare_module.reads[1].selector, "declare.progress");
}

CTEST_SUITE("declare_layout",
            {"the_state_has_the_layout_of_the_header", t_the_state_has_the_layout_of_the_header},
            {"the_places_cover_every_row_a_table_can_hold", t_the_places_cover_every_row_a_table_can_hold},
            {"the_descriptor_names_what_the_plan_names", t_the_descriptor_names_what_the_plan_names},
            {"the_module_folds_the_foreign_verdict_and_handles_no_verdict",
             t_the_module_folds_the_foreign_verdict_and_handles_no_verdict})
