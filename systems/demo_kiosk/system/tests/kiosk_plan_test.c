#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/roll.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/desk/desk.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_kiosk/system/tests/kiosk_bench.h"

static kiosk_bench bench;

static bool build_bench(void) {
    evwire_report report;
    kiosk_bench_describe(&bench);
    return kiosk_bench_build(&bench, EVWIRE_BENCH, &report) == EVPLAN_OK;
}

static uint32_t declared_handler_rows(void) {
    return (uint32_t)desk_module.handler_count + roll_module.handler_count;
}

static uint32_t declared_fold_rows(void) {
    const ev_module *modules[] = {&desk_module, &roll_module};
    uint32_t total = 0;
    for (uint32_t module = 0; module < 2; module++) {
        for (uint16_t selector = 0; selector < modules[module]->selector_count; selector++) {
            total += modules[module]->selectors[selector].fold_count;
        }
    }
    return total;
}

static uint32_t declared_selectors(void) {
    return (uint32_t)desk_module.selector_count + roll_module.selector_count;
}

static uint16_t desk_kind(uint16_t index) {
    return (uint16_t)(DESK_SCOPE * EV_SCOPE_KINDS + index);
}

static uint16_t foreign_kind(uint16_t index) {
    return (uint16_t)(KIOSK_FOREIGN_SCOPE * EV_SCOPE_KINDS + index);
}

static const evplan_kind *kind_row(uint16_t kind) {
    return evplan_kind_of(&bench.plan, KIOSK_BENCH_SYSTEM, kind);
}

static uint32_t rows_over_all_kinds(bool folds) {
    uint32_t rows = 0;
    for (uint16_t kind = EV_KIND_STEP_REFUSED; kind <= EV_KIND_STARTED; kind++) {
        rows += folds ? kind_row(kind)->fold_count : kind_row(kind)->handler_count;
    }
    for (uint16_t index = 0; index < desk_catalog.entry_count; index++) {
        rows += folds ? kind_row(desk_kind(index))->fold_count : kind_row(desk_kind(index))->handler_count;
    }
    for (uint16_t index = 0; index < kiosk_foreign.entry_count; index++) {
        rows += folds ? kind_row(foreign_kind(index))->fold_count : kind_row(foreign_kind(index))->handler_count;
    }
    return rows;
}

static void t_plan_needs_two_runtime_kinds_plus_every_desk_and_foreign_entry(ctest_t *test) {
    evplan_counts counts = {0};
    kiosk_bench_describe(&bench);
    CHECK(test, evplan_need(&bench.application, &counts));
    CHECK_EQ_U64(test, counts.kinds, 2u + desk_catalog.entry_count + kiosk_foreign.entry_count);
    CHECK_EQ_U64(test, counts.instances, kiosk_system.subsystems[0].instance_count);
    CHECK_EQ_U64(test, counts.refs, declared_handler_rows() + declared_fold_rows());
}

static void t_plan_has_one_kind_row_per_desk_entry(ctest_t *test) {
    CHECK(test, build_bench());
    for (uint16_t index = 0; index < desk_catalog.entry_count; index++) {
        const evplan_kind *kind = kind_row(desk_kind(index));
        CHECK(test, kind != NULL);
        if (kind != NULL) CHECK(test, kind->entry == desk_catalog.entries[index]);
    }
    CHECK(test, kind_row(desk_kind(desk_catalog.entry_count)) == NULL);
}

static void t_plan_has_one_kind_row_per_foreign_entry(ctest_t *test) {
    CHECK(test, build_bench());
    for (uint16_t index = 0; index < kiosk_foreign.entry_count; index++) {
        const evplan_kind *kind = kind_row(foreign_kind(index));
        CHECK(test, kind != NULL);
        if (kind != NULL) CHECK(test, kind->entry == kiosk_foreign.entries[index]);
    }
    CHECK(test, kind_row(foreign_kind(kiosk_foreign.entry_count)) == NULL);
}

static void t_plan_holds_every_handler_row_the_modules_declare(ctest_t *test) {
    CHECK(test, build_bench());
    CHECK_EQ_U64(test, rows_over_all_kinds(false), declared_handler_rows());
}

static void t_plan_holds_every_fold_row_the_modules_declare(ctest_t *test) {
    CHECK(test, build_bench());
    CHECK_EQ_U64(test, rows_over_all_kinds(true), declared_fold_rows());
}

static void t_plan_holds_every_selector_the_modules_declare(ctest_t *test) {
    const ev_module *modules[] = {&desk_module, &roll_module};
    CHECK(test, build_bench());
    CHECK_EQ_U64(test, bench.plan.systems[KIOSK_BENCH_SYSTEM].selector_count, declared_selectors());
    for (uint32_t module = 0; module < 2; module++) {
        for (uint16_t selector = 0; selector < modules[module]->selector_count; selector++) {
            const char *name = modules[module]->selectors[selector].name;
            CHECK(test, evplan_selector_named(&bench.plan, KIOSK_BENCH_SYSTEM, name) != EVPLAN_NONE);
        }
    }
}

static void t_plan_holds_both_instances_in_declaration_order(ctest_t *test) {
    CHECK(test, build_bench());
    CHECK_EQ_U64(test, evplan_instance_count(&bench.plan, KIOSK_BENCH_SYSTEM), 2);
    CHECK(test, evplan_instance_at(&bench.plan, KIOSK_BENCH_SYSTEM, 0)->module == &desk_module);
    CHECK(test, evplan_instance_at(&bench.plan, KIOSK_BENCH_SYSTEM, 1)->module == &roll_module);
}

static void t_desk_slots_are_relocated_to_the_foreign_kinds(ctest_t *test) {
    const evplan_instance *desk;
    CHECK(test, build_bench());
    desk = evplan_instance_at(&bench.plan, KIOSK_BENCH_SYSTEM, 0);
    CHECK_EQ_U64(test, desk_module.slot_count, 3);
    CHECK_EQ_U64(test, desk->slots[0], KIOSK_FOREIGN_COUNTS_ADD);
    CHECK_EQ_U64(test, desk->slots[1], KIOSK_FOREIGN_COUNTS_ADDED);
    CHECK_EQ_U64(test, desk->slots[2], KIOSK_FOREIGN_COUNTS_REFUSED);
    for (uint16_t slot = 0; slot < 3; slot++) {
        CHECK(test, kind_row(desk->slots[slot])->entry == desk_module.slots[slot]);
    }
}

static void t_roll_present_slot_is_relocated_to_desk_roll_present(ctest_t *test) {
    const evplan_instance *roll;
    CHECK(test, build_bench());
    roll = evplan_instance_at(&bench.plan, KIOSK_BENCH_SYSTEM, 1);
    CHECK_EQ_U64(test, roll_module.slot_count, 1);
    CHECK_EQ_U64(test, roll->slots[0], DESK_ROLL_PRESENT);
    CHECK(test, kind_row(roll->slots[0])->entry == &roll_present_entry);
}

static const void *selected(uint16_t selector, uint32_t expected_bytes, ctest_t *test) {
    uint32_t bytes = 0;
    const void *state = evplan_state(&bench.plan, KIOSK_BENCH_SYSTEM, selector, &bytes);
    CHECK_EQ_U64(test, bytes, expected_bytes);
    return state;
}

static void check_label_and_book_after(ctest_t *test) {
    uint16_t label = evplan_selector_named(&bench.plan, KIOSK_BENCH_SYSTEM, "roll.label");
    uint16_t book = evplan_selector_named(&bench.plan, KIOSK_BENCH_SYSTEM, "desk.book");
    uint16_t roster = evplan_selector_named(&bench.plan, KIOSK_BENCH_SYSTEM, "desk.roster");
    const roll_label *text = selected(label, sizeof(roll_label), test);
    const desk_book *booked = selected(book, sizeof(desk_book), test);
    const desk_roster *rostered = selected(roster, sizeof(desk_roster), test);
    CHECK(test, text != NULL && booked != NULL && rostered != NULL);
    if (text == NULL || booked == NULL || rostered == NULL) return;
    CHECK_EQ_U64(test, text->len, 10);
    CHECK_EQ_MEM(test, text->text, text->len, "kiosk desk", 10);
    CHECK_EQ_U64(test, booked->waiting, 0);
    for (uint32_t word = 0; word < DESK_BITMAP_WORDS; word++) {
        CHECK_EQ_U64(test, booked->forwarded[word], 0);
        CHECK_EQ_U64(test, booked->answered[word], 0);
    }
    for (uint32_t request = 0; request <= DESK_REQUEST_MAX; request++) CHECK_EQ_U64(test, booked->sent[request], 0);
    for (uint32_t system = 0; system < DESK_ROSTER_SYSTEMS; system++) CHECK_EQ_U64(test, rostered->presents[system], 0);
}

static void t_label_is_kiosk_desk_and_book_and_roster_zero_after_build(ctest_t *test) {
    CHECK(test, build_bench());
    check_label_and_book_after(test);
}

static void dirty_every_state(void) {
    for (uint16_t number = 0; number < evplan_instance_count(&bench.plan, KIOSK_BENCH_SYSTEM); number++) {
        evplan_instance *found = evplan_instance_at(&bench.plan, KIOSK_BENCH_SYSTEM, number);
        memset(found->state, 0xFF, found->module->state_bytes);
    }
}

static void t_label_is_kiosk_desk_and_book_and_roster_zero_after_state_reset(ctest_t *test) {
    CHECK(test, build_bench());
    dirty_every_state();
    evplan_clear_states(&bench.plan, KIOSK_BENCH_SYSTEM);
    check_label_and_book_after(test);
}

CTEST_SUITE("kiosk_plan",
            {"plan_needs_two_runtime_kinds_plus_every_desk_and_foreign_entry",
             t_plan_needs_two_runtime_kinds_plus_every_desk_and_foreign_entry},
            {"plan_has_one_kind_row_per_desk_entry", t_plan_has_one_kind_row_per_desk_entry},
            {"plan_has_one_kind_row_per_foreign_entry", t_plan_has_one_kind_row_per_foreign_entry},
            {"plan_holds_every_handler_row_the_modules_declare", t_plan_holds_every_handler_row_the_modules_declare},
            {"plan_holds_every_fold_row_the_modules_declare", t_plan_holds_every_fold_row_the_modules_declare},
            {"plan_holds_every_selector_the_modules_declare", t_plan_holds_every_selector_the_modules_declare},
            {"plan_holds_both_instances_in_declaration_order", t_plan_holds_both_instances_in_declaration_order},
            {"desk_slots_are_relocated_to_the_foreign_kinds", t_desk_slots_are_relocated_to_the_foreign_kinds},
            {"roll_present_slot_is_relocated_to_desk_roll_present",
             t_roll_present_slot_is_relocated_to_desk_roll_present},
            {"label_is_kiosk_desk_and_book_and_roster_zero_after_build",
             t_label_is_kiosk_desk_and_book_and_roster_zero_after_build},
            {"label_is_kiosk_desk_and_book_and_roster_zero_after_state_reset",
             t_label_is_kiosk_desk_and_book_and_roster_zero_after_state_reset})
