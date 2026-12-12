#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/evwire/tests/expect.h"
#include "lib/rt/evwire/tests/fixtures/fixtures.h"
#include "lib/rt/evwire/tests/kit.h"

enum { NONE = EVWIRE_NONE, UNLISTED = FIX_SCOPE_BASE + 4, BANK_NOTE = 2 * EV_SCOPE_KINDS + 2 };

static void found(ctest_t *test, kit_app *kit, expect_report expect) {
    expect_found(test, &kit->application, &expect);
}

static void passes(ctest_t *test, kit_app *kit) {
    expect_passes(test, &kit->application);
}

static void t_kind_unknown_in_handler_emit_and_fold_rows(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *counter = kit_module_named(kit, "counts.counter");
    counter->handlers[0].kind = UNLISTED;
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_KIND, DEMO_TALLY, 0, 0, UNLISTED, 0});
    counter->handlers[0].kind = 2 * EV_SCOPE_KINDS;
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_KIND, DEMO_TALLY, 0, 0, 2 * EV_SCOPE_KINDS, 0});
    counter->handlers[0].kind = COUNTS_ADD;
    counter->emits[0][1].kind = UNLISTED;
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_KIND, DEMO_TALLY, 0, 0, UNLISTED, 0});
    counter->emits[0][1].kind = COUNTS_REFUSED;
    counter->folds[0][0].kind = FOREIGN_COUNTS_ADDED;
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_KIND, DEMO_TALLY, 0, 0, FOREIGN_COUNTS_ADDED, 1});
    counter->folds[0][0].kind = COUNTS_ADDED;
    passes(test, kit);
}

static void t_kind_unknown_in_inputs_outlets_and_routes(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit->copies[DEMO_KIOSK].inputs[0].kind = UNLISTED;
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_KIND, DEMO_KIOSK, NONE, NONE, UNLISTED, 0});
    kit->copies[DEMO_KIOSK].inputs[0].kind = DESK_ASK;
    kit->copies[DEMO_KIOSK].outlets[0].kind = EV_NO_KIND;
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_KIND, DEMO_KIOSK, NONE, NONE, EV_NO_KIND, 0});
    kit->copies[DEMO_KIOSK].outlets[0].kind = DESK_ANSWER;
    kit->routes[1] = (ev_route){DEMO_TALLY, UNLISTED, DEMO_KIOSK, FOREIGN_COUNTS_ADDED, &evwire_counts_added_entry, false};
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_KIND, DEMO_TALLY, NONE, NONE, UNLISTED, 1});
    kit->routes[1] = (ev_route){DEMO_TALLY, COUNTS_ADDED, DEMO_KIOSK, UNLISTED, &evwire_counts_added_entry, false};
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_KIND, DEMO_KIOSK, NONE, NONE, UNLISTED, 1});
    kit->routes[1] = evwire_demo_application.routes[1];
    passes(test, kit);
}

static void t_route_systems_out_of_range_are_left_to_evreach(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit->routes[1] = (ev_route){DEMO_TALLY, COUNTS_ADDED, 7, UNLISTED, &evwire_counts_added_entry, false};
    passes(test, kit);
    kit->routes[1] = (ev_route){9, UNLISTED, DEMO_KIOSK, FOREIGN_COUNTS_ADDED, &evwire_counts_added_entry, false};
    passes(test, kit);
}

static void t_entry_mismatch_in_rows_and_least(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *counter = kit_module_named(kit, "counts.counter");
    evwire_args args = {.application = &kit->application, .mode = EVWIRE_STRICT};
    evwire_report report;
    counter->handlers[0].entry = &evwire_counts_added_entry;
    found(test, kit, (expect_report){EVWIRE_ENTRY_MISMATCH, DEMO_TALLY, 0, 0, COUNTS_ADD, 0});
    counter->handlers[0].entry = &evwire_counts_add_entry;
    counter->handlers[0].least = 16;
    found(test, kit, (expect_report){EVWIRE_ENTRY_MISMATCH, DEMO_TALLY, 0, 0, COUNTS_ADD, 0});
    CHECK_EQ_I64(test, evwire_check(&args, &report), EVWIRE_ENTRY_MISMATCH);
    CHECK_EQ_U64(test, report.bytes, 16);
    CHECK_EQ_U64(test, report.limit, sizeof(counts_add));
    counter->handlers[0].least = sizeof(counts_add);
    counter->emits[0][0].entry = &evwire_counts_refused_entry;
    found(test, kit, (expect_report){EVWIRE_ENTRY_MISMATCH, DEMO_TALLY, 0, 0, COUNTS_ADDED, 0});
    counter->emits[0][0].entry = &evwire_counts_added_entry;
    counter->folds[0][0].least = sizeof(counts_added) + 8;
    found(test, kit, (expect_report){EVWIRE_ENTRY_MISMATCH, DEMO_TALLY, 0, 0, COUNTS_ADDED, 1});
    counter->folds[0][0].least = sizeof(counts_added);
    passes(test, kit);
}

static void t_entry_mismatch_in_inputs_outlets_and_routes(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit->copies[DEMO_KIOSK].inputs[0].entry = &evwire_desk_answer_entry;
    found(test, kit, (expect_report){EVWIRE_ENTRY_MISMATCH, DEMO_KIOSK, NONE, NONE, DESK_ASK, 0});
    kit->copies[DEMO_KIOSK].inputs[0].entry = &evwire_desk_ask_entry;
    kit->copies[DEMO_KIOSK].outlets[0].entry = &evwire_desk_ask_entry;
    found(test, kit, (expect_report){EVWIRE_ENTRY_MISMATCH, DEMO_KIOSK, NONE, NONE, DESK_ANSWER, 0});
    kit->copies[DEMO_KIOSK].outlets[0].entry = &evwire_desk_answer_entry;
    kit->routes[0].entry = &evwire_counts_added_entry;
    found(test, kit, (expect_report){EVWIRE_ENTRY_MISMATCH, DEMO_KIOSK, NONE, NONE, FOREIGN_COUNTS_ADD, 0});
    kit->routes[0].entry = &evwire_counts_add_entry;
    kit->routes[1] = (ev_route){DEMO_TALLY, COUNTS_ADDED, DEMO_KIOSK, FOREIGN_COUNTS_REFUSED, &evwire_counts_added_entry, false};
    found(test, kit, (expect_report){EVWIRE_ENTRY_MISMATCH, DEMO_KIOSK, NONE, NONE, FOREIGN_COUNTS_REFUSED, 1});
    kit->routes[1] = evwire_demo_application.routes[1];
    passes(test, kit);
}

static void t_runtime_kind_handled_or_emitted(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *roll = kit_module_named(kit, "roll.call");
    const ev_handler started = roll->handlers[0];
    roll->handlers[0].kind = EV_KIND_STEP_REFUSED;
    roll->handlers[0].entry = &ev_rt_step_refused_entry;
    roll->handlers[0].least = sizeof(ev_step_refused);
    passes(test, kit);
    roll->handlers[0] = started;
    roll->emits[0][0] = (ev_emit){.kind = EV_KIND_STARTED, .most = 1, .entry = &ev_rt_started_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, 0, 1, EV_KIND_STARTED, 0});
    roll->emits[0][0] = (ev_emit){.kind = EV_KIND_STEP_REFUSED, .most = 1, .entry = &ev_rt_step_refused_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, 0, 1, EV_KIND_STEP_REFUSED, 0});
    roll->emits[0][0] = (ev_emit){.kind = SLOT_FIRST, .most = 1, .entry = &evwire_roll_present_entry};
    passes(test, kit);
}

static kit_module *desk_answering_refusals(kit_app *kit) {
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->emits[3][0] = (ev_emit){.kind = DESK_ANSWER, .most = 1, .entry = &evwire_desk_answer_entry};
    desk->handlers[3] = (ev_handler){.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused),
                                     .entry = &ev_rt_step_refused_entry, .handle = fix_handle,
                                     .emits = desk->emits[3], .emit_count = 1};
    desk->module.handler_count = 4;
    return desk;
}

static void t_a_handler_of_a_routed_refusal_passes(ctest_t *test) {
    kit_app *kit = kit_demo();
    desk_answering_refusals(kit);
    passes(test, kit);
}

static void t_a_fold_and_a_handler_of_a_refusal_in_one_module_pass(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = desk_answering_refusals(kit);
    desk->folds[0][3] = (ev_fold){EV_KIND_STEP_REFUSED, sizeof(ev_step_refused), &ev_rt_step_refused_entry, fix_fold};
    desk->selectors[0].fold_count = 4;
    passes(test, kit);
}

static void t_a_refusal_handler_emitting_a_runtime_kind_is_finding_13(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = desk_answering_refusals(kit);
    desk->emits[3][1] = (ev_emit){.kind = EV_KIND_STEP_REFUSED, .most = 1, .entry = &ev_rt_step_refused_entry};
    desk->handlers[3].emit_count = 2;
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, 0, 0, EV_KIND_STEP_REFUSED, 3});
    desk->emits[3][1] = (ev_emit){.kind = EV_KIND_STARTED, .most = 1, .entry = &ev_rt_started_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, 0, 0, EV_KIND_STARTED, 3});
    desk->handlers[3].emit_count = 1;
    passes(test, kit);
}

static void t_an_emit_of_either_runtime_kind_is_still_finding_13(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->emits[0][2] = (ev_emit){.kind = EV_KIND_STEP_REFUSED, .most = 1, .entry = &ev_rt_step_refused_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, 0, 0, EV_KIND_STEP_REFUSED, 0});
    desk->emits[0][2] = (ev_emit){.kind = EV_KIND_STARTED, .most = 1, .entry = &ev_rt_started_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, 0, 0, EV_KIND_STARTED, 0});
    desk->emits[0][2] = (ev_emit){.kind = SLOT_FIRST, .most = 1, .entry = &evwire_counts_add_entry};
    passes(test, kit);
}

static void t_runtime_kind_folded_passes(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *counter = kit_module_named(kit, "counts.counter");
    counter->folds[0][1] = (ev_fold){EV_KIND_STEP_REFUSED, sizeof(ev_step_refused), &ev_rt_step_refused_entry, fix_fold};
    counter->folds[0][2] = (ev_fold){EV_KIND_STARTED, sizeof(ev_started), &ev_rt_started_entry, fix_fold};
    counter->selectors[0].fold_count = 3;
    passes(test, kit);
}

static void t_runtime_kind_as_input_outlet_or_route(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit->copies[DEMO_KIOSK].inputs[0] = (ev_kind_ref){EV_KIND_STARTED, &ev_rt_started_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, NONE, NONE, EV_KIND_STARTED, 0});
    kit->copies[DEMO_KIOSK].inputs[0] = (ev_kind_ref){DESK_ASK, &evwire_desk_ask_entry};
    kit->copies[DEMO_KIOSK].outlets[0] = (ev_kind_ref){EV_KIND_STEP_REFUSED, &ev_rt_step_refused_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, NONE, NONE, EV_KIND_STEP_REFUSED, 0});
    kit->copies[DEMO_KIOSK].outlets[0] = (ev_kind_ref){DESK_ANSWER, &evwire_desk_answer_entry};
    kit->routes[2] = (ev_route){DEMO_TALLY, EV_KIND_STARTED, DEMO_KIOSK, EV_KIND_STARTED, &ev_rt_started_entry, false};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_TALLY, NONE, NONE, EV_KIND_STARTED, 2});
    kit->routes[2] = evwire_demo_application.routes[2];
    passes(test, kit);
}

static void t_each_input_outlet_and_route_of_a_runtime_kind_is_finding_13(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit->copies[DEMO_KIOSK].inputs[0] = (ev_kind_ref){EV_KIND_STEP_REFUSED, &ev_rt_step_refused_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, NONE, NONE, EV_KIND_STEP_REFUSED, 0});
    kit->copies[DEMO_KIOSK].inputs[0] = (ev_kind_ref){DESK_ASK, &evwire_desk_ask_entry};
    kit->copies[DEMO_KIOSK].outlets[0] = (ev_kind_ref){EV_KIND_STARTED, &ev_rt_started_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, NONE, NONE, EV_KIND_STARTED, 0});
    kit->copies[DEMO_KIOSK].outlets[0] = (ev_kind_ref){DESK_ANSWER, &evwire_desk_answer_entry};
    kit->routes[2] = (ev_route){DEMO_TALLY, EV_KIND_STEP_REFUSED, DEMO_KIOSK, EV_KIND_STEP_REFUSED,
                                &ev_rt_step_refused_entry, false};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_TALLY, NONE, NONE, EV_KIND_STEP_REFUSED, 2});
    kit->routes[2] = evwire_demo_application.routes[2];
    passes(test, kit);
}

static void t_a_refusal_handler_beside_a_runtime_input_is_finding_13(ctest_t *test) {
    kit_app *kit = kit_demo();
    desk_answering_refusals(kit);
    kit->copies[DEMO_KIOSK].inputs[0] = (ev_kind_ref){EV_KIND_STEP_REFUSED, &ev_rt_step_refused_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, NONE, NONE, EV_KIND_STEP_REFUSED, 0});
    kit->copies[DEMO_KIOSK].inputs[0] = (ev_kind_ref){DESK_ASK, &evwire_desk_ask_entry};
    kit->copies[DEMO_KIOSK].outlets[0] = (ev_kind_ref){EV_KIND_STEP_REFUSED, &ev_rt_step_refused_entry};
    found(test, kit, (expect_report){EVWIRE_RUNTIME_KIND, DEMO_KIOSK, NONE, NONE, EV_KIND_STEP_REFUSED, 0});
    kit->copies[DEMO_KIOSK].outlets[0] = (ev_kind_ref){DESK_ANSWER, &evwire_desk_answer_entry};
    passes(test, kit);
}

static void t_handler_twice_after_relocation(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    const ev_handler refused = desk->handlers[2];
    desk->handlers[2] = desk->handlers[1];
    found(test, kit, (expect_report){EVWIRE_HANDLER_TWICE, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADDED, 2});
    desk->handlers[2].kind = FOREIGN_COUNTS_ADDED;
    found(test, kit, (expect_report){EVWIRE_HANDLER_TWICE, DEMO_KIOSK, 0, 0, FOREIGN_COUNTS_ADDED, 2});
    desk->handlers[2] = refused;
    passes(test, kit);
}

static void t_emit_or_fold_twice_in_one_row_list(ctest_t *test) {
    kit_app *kit = kit_demo();
    kit_module *desk = kit_module_named(kit, "desk.desk");
    desk->emits[0][1] = desk->emits[0][0];
    found(test, kit, (expect_report){EVWIRE_HANDLER_TWICE, DEMO_KIOSK, 0, 0, DESK_ANSWER, 0});
    desk->emits[0][1] = (ev_emit){DESK_WAITING, 1, &evwire_desk_waiting_entry, 0, 0};
    desk->folds[0][2] = desk->folds[0][0];
    found(test, kit, (expect_report){EVWIRE_HANDLER_TWICE, DEMO_KIOSK, 0, 0, DESK_ASK, 5});
    desk->folds[0][2] = (ev_fold){DESK_ANSWER, sizeof(desk_answer), &evwire_desk_answer_entry, fix_fold};
    desk->folds[1][1] = desk->folds[0][0];
    desk->selectors[1].fold_count = 2;
    passes(test, kit);
}

static void t_internal_kind_of_another_subsystem_folded_or_emitted(ctest_t *test) {
    kit_app *kit = kit_money();
    kit_module *sales = kit_module_named(kit, "money.sales");
    sales->folds[0][1] = (ev_fold){BANK_NOTE, sizeof(fix_mark), &bank_note_entry, fix_fold};
    sales->selectors[0].fold_count = 2;
    found(test, kit, (expect_report){EVWIRE_INTERNAL_CROSSES, 0, 0, 0, BANK_NOTE, 1});
    sales->folds[0][1] = (ev_fold){BANK_PAID, sizeof(fix_mark), &evwire_bank_paid_entry, fix_fold};
    passes(test, kit);
    sales->emits[0][0] = (ev_emit){BANK_NOTE, 1, &bank_note_entry, 0, 0};
    sales->handlers[0] = (ev_handler){MONEY_SALE, sizeof(fix_mark), &money_sale_entry, fix_handle, sales->emits[0], 1};
    sales->module.handler_count = 1;
    found(test, kit, (expect_report){EVWIRE_INTERNAL_CROSSES, 0, 0, 0, BANK_NOTE, 0});
    sales->emits[0][0] = (ev_emit){BANK_PAID, 1, &evwire_bank_paid_entry, 0, 0};
    passes(test, kit);
}

static void t_shared_selector_folds_internal_kind(ctest_t *test) {
    kit_app *kit = kit_money();
    kit_module *book = kit_module_named(kit, "money.sales_book");
    book->folds[0][0] = (ev_fold){BANK_NOTE, sizeof(fix_mark), &bank_note_entry, fix_fold};
    found(test, kit, (expect_report){EVWIRE_INTERNAL_CROSSES, 0, NONE, 0, BANK_NOTE, 0});
    book->folds[0][0] = (ev_fold){BANK_PAID, sizeof(fix_mark), &evwire_bank_paid_entry, fix_fold};
    passes(test, kit);
}

static void t_route_names_internal_kind(ctest_t *test) {
    kit_app *kit = kit_money();
    kit->routes[0] = (ev_route){0, BANK_NOTE, 0, BANK_NOTE, &bank_note_entry, false};
    kit->application.route_count = 1;
    found(test, kit, (expect_report){EVWIRE_INTERNAL_CROSSES, 0, NONE, NONE, BANK_NOTE, 0});
    kit->routes[0] = (ev_route){0, BANK_PAID, 0, BANK_PAID, &evwire_bank_paid_entry, false};
    passes(test, kit);
}

CTEST_SUITE("evwire_kinds",
            {"kind_unknown_in_handler_emit_and_fold_rows", t_kind_unknown_in_handler_emit_and_fold_rows},
            {"kind_unknown_in_inputs_outlets_and_routes", t_kind_unknown_in_inputs_outlets_and_routes},
            {"route_systems_out_of_range_are_left_to_evreach", t_route_systems_out_of_range_are_left_to_evreach},
            {"entry_mismatch_in_rows_and_least", t_entry_mismatch_in_rows_and_least},
            {"entry_mismatch_in_inputs_outlets_and_routes", t_entry_mismatch_in_inputs_outlets_and_routes},
            {"runtime_kind_handled_or_emitted", t_runtime_kind_handled_or_emitted},
            {"a_handler_of_a_routed_refusal_passes", t_a_handler_of_a_routed_refusal_passes},
            {"a_fold_and_a_handler_of_a_refusal_in_one_module_pass",
             t_a_fold_and_a_handler_of_a_refusal_in_one_module_pass},
            {"a_refusal_handler_emitting_a_runtime_kind_is_finding_13",
             t_a_refusal_handler_emitting_a_runtime_kind_is_finding_13},
            {"an_emit_of_either_runtime_kind_is_still_finding_13",
             t_an_emit_of_either_runtime_kind_is_still_finding_13},
            {"runtime_kind_folded_passes", t_runtime_kind_folded_passes},
            {"runtime_kind_as_input_outlet_or_route", t_runtime_kind_as_input_outlet_or_route},
            {"each_input_outlet_and_route_of_a_runtime_kind_is_finding_13",
             t_each_input_outlet_and_route_of_a_runtime_kind_is_finding_13},
            {"a_refusal_handler_beside_a_runtime_input_is_finding_13",
             t_a_refusal_handler_beside_a_runtime_input_is_finding_13},
            {"handler_twice_after_relocation", t_handler_twice_after_relocation},
            {"emit_or_fold_twice_in_one_row_list", t_emit_or_fold_twice_in_one_row_list},
            {"internal_kind_of_another_subsystem_folded_or_emitted",
             t_internal_kind_of_another_subsystem_folded_or_emitted},
            {"shared_selector_folds_internal_kind", t_shared_selector_folds_internal_kind},
            {"route_names_internal_kind", t_route_names_internal_kind})
