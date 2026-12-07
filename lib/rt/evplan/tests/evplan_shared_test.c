#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/tests/box.h"
#include "lib/rt/evplan/tests/expect.h"
#include "lib/rt/evplan/tests/fixtures/fixtures.h"
#include "lib/rt/evplan/tests/kit.h"

static _Alignas(8) unsigned char block[2 * ROLL_LABEL_BYTES + 16];

static const unsigned char label_initial[ROLL_LABEL_BYTES] = {9, 8, 7, 6, 5, 4, 3, 2, 1};

static ev_instance *instance_at(kit_app *kit, uint16_t system, uint16_t subsystem, uint16_t instance) {
    evwire_place place = {system, subsystem, instance};
    return evplan_kit_instance(kit, &place);
}

static void expect_shared(ctest_t *test, kit_app *kit, const expect_report *expect) {
    evplan_expect_wiring_passes(test, &kit->application, EVWIRE_STRICT);
    expect_refused(test, &kit->application, EVPLAN_STATE_SHARED, expect);
    CHECK(test, box_tables_untouched());
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_STATE_SHARED);
}

static void t_two_instances_on_one_state_in_one_system(ctest_t *test) {
    kit_app *kit = evplan_kit_ledger();
    const expect_report expect = {EVWIRE_OK, LEDGER_MONEY, LEDGER_BANK_SUBSYSTEM, 1, LEDGER_MONEY, 1,
                                  MEMO_STATE_BYTES, 0};
    instance_at(kit, LEDGER_MONEY, LEDGER_BANK_SUBSYSTEM, 1)->state = instance_at(kit, LEDGER_MONEY, LEDGER_MONEY_SUBSYSTEM, 1)->state;
    expect_shared(test, kit, &expect);
}

static void t_two_instances_on_one_state_in_two_systems(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    const expect_report expect = {EVWIRE_OK, DEMO_TALLY, 0, 1, DEMO_KIOSK, 1, ROLL_LABEL_BYTES, 0};
    instance_at(kit, DEMO_TALLY, 0, 1)->state = instance_at(kit, DEMO_KIOSK, 0, 1)->state;
    expect_shared(test, kit, &expect);
}

static void t_one_instance_listed_by_two_subsystems(ctest_t *test) {
    kit_app *kit = evplan_kit_ledger();
    const expect_report expect = {EVWIRE_OK, LEDGER_MONEY, LEDGER_BANK_SUBSYSTEM, 0, LEDGER_MONEY, 1,
                                  MEMO_STATE_BYTES, 0};
    ev_subsystem *bank = evplan_kit_subsystem(kit, LEDGER_MONEY, LEDGER_BANK_SUBSYSTEM);
    bank->instances = instance_at(kit, LEDGER_MONEY, LEDGER_MONEY_SUBSYSTEM, 1);
    bank->instance_count = 1;
    evplan_kit_system(kit, LEDGER_MONEY)->input_count = 1;
    expect_shared(test, kit, &expect);
}

static void t_overlapping_ranges_without_a_shared_start(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    const expect_report expect = {EVWIRE_OK, DEMO_TALLY, 0, 1, DEMO_KIOSK, 1, ROLL_LABEL_BYTES - 8, 0};
    instance_at(kit, DEMO_KIOSK, 0, 1)->state = block;
    instance_at(kit, DEMO_TALLY, 0, 1)->state = block + 8;
    expect_shared(test, kit, &expect);
}

static void t_objects_end_to_end_do_not_overlap(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    instance_at(kit, DEMO_KIOSK, 0, 1)->state = block;
    instance_at(kit, DEMO_TALLY, 0, 1)->state = block + ROLL_LABEL_BYTES;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_OK);
}

static void t_an_instance_without_state_is_skipped(ctest_t *test) {
    kit_app *kit = evplan_kit_ledger();
    ev_instance *first = instance_at(kit, LEDGER_MONEY, LEDGER_MONEY_SUBSYSTEM, 1);
    ev_instance *second = instance_at(kit, LEDGER_MONEY, LEDGER_BANK_SUBSYSTEM, 1);
    kit_module *memo = evplan_kit_module_named(kit, "roll.memo");
    memo->module.selector_count = 0;
    memo->module.read_count = 0;
    memo->module.state_bytes = 0;
    first->state_bytes = 0;
    second->state_bytes = 0;
    second->state = first->state;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
}

static void t_shared_state_leaves_tables_and_states_unwritten(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    unsigned char before[ROLL_LABEL_BYTES];
    memset(block, 0x3C, sizeof block);
    memcpy(before, block, sizeof before);
    instance_at(kit, DEMO_KIOSK, 0, 1)->state = block;
    instance_at(kit, DEMO_TALLY, 0, 1)->state = block + 4;
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_STRICT), EVPLAN_STATE_SHARED);
    CHECK(test, box_tables_untouched());
    CHECK_EQ_MEM(test, block, sizeof before, before, sizeof before);
}

static void t_initial_that_is_its_own_state_object_is_refused(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    const expect_report expect = {EVWIRE_OK, DEMO_KIOSK, 0, 1, DEMO_KIOSK, 1, ROLL_LABEL_BYTES, 1};
    ev_instance *kiosk = instance_at(kit, DEMO_KIOSK, 0, 1);
    kiosk->initial = kiosk->state;
    expect_shared(test, kit, &expect);
}

static void t_initial_inside_another_instances_state_is_refused(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    const expect_report expect = {EVWIRE_OK, DEMO_TALLY, 0, 1, DEMO_KIOSK, 1, ROLL_LABEL_BYTES - 8, 1};
    instance_at(kit, DEMO_TALLY, 0, 1)->initial = (unsigned char *)instance_at(kit, DEMO_KIOSK, 0, 1)->state + 8;
    expect_shared(test, kit, &expect);
}

static void t_initial_overlapping_its_own_state_partially_is_refused(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    const expect_report expect = {EVWIRE_OK, DEMO_KIOSK, 0, 1, DEMO_KIOSK, 1, ROLL_LABEL_BYTES - 4, 1};
    ev_instance *kiosk = instance_at(kit, DEMO_KIOSK, 0, 1);
    kiosk->state = block + 8;
    kiosk->initial = block + 4;
    expect_shared(test, kit, &expect);
}

static void t_initial_in_its_own_const_object_passes(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    ev_instance *kiosk = instance_at(kit, DEMO_KIOSK, 0, 1);
    kiosk->initial = label_initial;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_OK);
    CHECK_EQ_MEM(test, kiosk->state, ROLL_LABEL_BYTES, label_initial, ROLL_LABEL_BYTES);
}

static void t_two_instances_may_share_one_initial_object(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    instance_at(kit, DEMO_KIOSK, 0, 1)->initial = label_initial;
    instance_at(kit, DEMO_TALLY, 0, 1)->initial = label_initial;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_OK);
    CHECK_EQ_MEM(test, instance_at(kit, DEMO_TALLY, 0, 1)->state, ROLL_LABEL_BYTES, label_initial, ROLL_LABEL_BYTES);
}

CTEST_SUITE("evplan_shared",
            {"two_instances_on_one_state_in_one_system", t_two_instances_on_one_state_in_one_system},
            {"two_instances_on_one_state_in_two_systems", t_two_instances_on_one_state_in_two_systems},
            {"one_instance_listed_by_two_subsystems", t_one_instance_listed_by_two_subsystems},
            {"overlapping_ranges_without_a_shared_start", t_overlapping_ranges_without_a_shared_start},
            {"objects_end_to_end_do_not_overlap", t_objects_end_to_end_do_not_overlap},
            {"an_instance_without_state_is_skipped", t_an_instance_without_state_is_skipped},
            {"shared_state_leaves_tables_and_states_unwritten", t_shared_state_leaves_tables_and_states_unwritten},
            {"initial_that_is_its_own_state_object_is_refused", t_initial_that_is_its_own_state_object_is_refused},
            {"initial_inside_another_instances_state_is_refused", t_initial_inside_another_instances_state_is_refused},
            {"initial_overlapping_its_own_state_partially_is_refused",
             t_initial_overlapping_its_own_state_partially_is_refused},
            {"initial_in_its_own_const_object_passes", t_initial_in_its_own_const_object_passes},
            {"two_instances_may_share_one_initial_object", t_two_instances_may_share_one_initial_object})
