#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/tests/box.h"
#include "lib/rt/evplan/tests/expect.h"
#include "lib/rt/evplan/tests/fixtures/fixtures.h"
#include "lib/rt/evplan/tests/kit.h"

static const uint16_t NONE = EVWIRE_NONE;

enum { BANK_BULK = FIX_SECOND + 4, BULK_TAIL_BYTES = 944, BULK_RECORD_BYTES = 1000, REFUSAL_BOUND = 96 };

typedef struct bulk_note {
    uint32_t text_bytes;
    uint32_t reserved;
} bulk_note;

static const ev_field bulk_fields[] = {
    {.name = "text_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(bulk_note, text_bytes),
     .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(bulk_note, reserved), .count = 1},
};

static const ev_entry bulk_entry = {.name = "bank.bulk", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                    .fixed_bytes = sizeof(bulk_note), .fields = bulk_fields, .field_count = 2,
                                    .tail = EV_TAIL_TEXT, .tail_max_bytes = BULK_TAIL_BYTES};

static const ev_entry *const bulk_bank_entries[] = {&evplan_bank_paid_entry, &evplan_bank_slip_entry, &evplan_bank_stub_entry,
                                                    &evplan_roll_present_entry, &bulk_entry};

static const ev_catalog *const bulk_libraries[] = {&evplan_roll_library};

static const ev_catalog bulk_bank_catalog = {.name = "money.bank", .scope = 2, .entries = bulk_bank_entries,
                                             .entry_count = 5, .libraries = bulk_libraries, .library_count = 1};

static void set_handler(kit_module *module, uint16_t row, uint16_t kind, const ev_entry *entry) {
    module->handlers[row] = (ev_handler){kind, sizeof(fix_mark), entry, evplan_fix_handle, module->emits[row], 0};
    if (module->module.handler_count <= row) module->module.handler_count = (uint16_t)(row + 1u);
}

static void add_emit(kit_module *module, uint16_t row, uint16_t kind, uint16_t most) {
    const ev_entry *entry = kind == BANK_PAID ? &evplan_bank_paid_entry : kind == BANK_SLIP ? &evplan_bank_slip_entry : &evplan_bank_stub_entry;
    module->emits[row][module->handlers[row].emit_count] = (ev_emit){kind, most, entry, 0, 0};
    module->handlers[row].emit_count++;
}

static kit_app *fan_out(void) {
    kit_app *kit = evplan_kit_ledger();
    kit_module *teller = evplan_kit_module_named(kit, "bank.teller");
    set_handler(teller, 0, BANK_PAID, &evplan_bank_paid_entry);
    add_emit(teller, 0, BANK_SLIP, 3);
    add_emit(teller, 0, BANK_STUB, 2);
    set_handler(teller, 1, BANK_SLIP, &evplan_bank_slip_entry);
    add_emit(teller, 1, BANK_STUB, 4);
    return kit;
}

static void t_demo_step_bounds_match_the_design(ctest_t *test) {
    const evplan *plan = box_plan();
    CHECK_EQ_I64(test, box_build(&evplan_demo_application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, DESK_ASK, false), 328);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, EV_KIND_STARTED, false), 152);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, FOREIGN_COUNTS_ADDED, true), 160);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, FOREIGN_COUNTS_REFUSED, true), 152);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, DESK_ROLL_PRESENT, true), 112);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, EV_KIND_STEP_REFUSED, true), 96);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_TALLY, COUNTS_ADD, true), 256);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_TALLY, EV_KIND_STARTED, false), 152);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_TALLY, EV_KIND_STEP_REFUSED, true), 96);
    CHECK_EQ_U64(test, evplan_largest_input(plan, DEMO_KIOSK), 56);
    CHECK_EQ_U64(test, evplan_largest_input(plan, DEMO_TALLY), 0);
    CHECK_EQ_U64(test, evplan_step_bytes(plan, DEMO_KIOSK), 1024);
}

static void t_step_bound_is_zero_for_a_kind_that_cannot_start_that_step(ctest_t *test) {
    const evplan *plan = box_plan();
    CHECK_EQ_I64(test, box_build(&evplan_demo_application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, DESK_ASK, true), 0);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, FOREIGN_COUNTS_ADDED, false), 0);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, EV_KIND_STEP_REFUSED, false), 0);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, DESK_WAITING, false), 0);
    CHECK_EQ_U64(test, evplan_step_bound(plan, DEMO_KIOSK, FIX_SECOND, false), 0);
    CHECK_EQ_U64(test, evplan_step_bound(plan, 2, EV_KIND_STARTED, false), 0);
    CHECK_EQ_U64(test, evplan_step_bound(NULL, 0, EV_KIND_STARTED, false), 0);
}

static void t_fan_out_bound_is_exact(ctest_t *test) {
    kit_app *kit = fan_out();
    evplan_kit_system(kit, LEDGER_MONEY)->step_bytes = 2048;
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, BANK_PAID, false), 56 + 3 * (56 + 4 * 56) + 2 * 56);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), LEDGER_MONEY, BANK_SLIP)->bound, 56 + 4 * 56);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, MONEY_SALE, false), 112);
}

static void group_emit(kit_module *module, uint16_t row, uint16_t emit, uint16_t group, uint16_t group_most) {
    module->emits[row][emit].group = group;
    module->emits[row][emit].group_most = group_most;
}

static void t_a_group_adds_its_most_times_its_largest_bound_not_the_sum(ctest_t *test) {
    kit_app *kit = fan_out();
    kit_module *teller = evplan_kit_module_named(kit, "bank.teller");
    group_emit(teller, 0, 0, 1, 3);
    group_emit(teller, 0, 1, 1, 3);
    evplan_kit_system(kit, LEDGER_MONEY)->step_bytes = 2048;
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, BANK_PAID, false), 56 + 3 * (56 + 4 * 56));
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), LEDGER_MONEY, BANK_SLIP)->bound, 56 + 4 * 56);
}

static void t_a_group_of_one_row_bounds_like_that_row_alone(ctest_t *test) {
    kit_app *kit = fan_out();
    group_emit(evplan_kit_module_named(kit, "bank.teller"), 0, 0, 1, 3);
    evplan_kit_system(kit, LEDGER_MONEY)->step_bytes = 2048;
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, BANK_PAID, false), 56 + 3 * (56 + 4 * 56) + 2 * 56);
}

static void t_open_slot_emit_counts_its_primary_kind_only(ctest_t *test) {
    CHECK_EQ_I64(test, box_build(&evplan_wide_application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, BANK_PAID, false), 112);
}

static void t_budget_finding_names_bound_and_limit(ctest_t *test) {
    kit_app *kit = fan_out();
    const expect_report expect = {EVWIRE_STEP_BUDGET, LEDGER_MONEY, NONE, NONE, BANK_PAID, NONE, 1008, 1024};
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, BANK_PAID, false), 1008);
}

static kit_app *blank_demo(const ev_entry *routed) {
    kit_app *kit = evplan_kit_demo();
    ev_system *kiosk = evplan_kit_system(kit, DEMO_KIOSK);
    evplan_kit_subsystem(kit, DEMO_TALLY, 0)->catalog = routed == &counts_blank_entry ? &counts_blank_catalog : &counts_noted_catalog;
    kiosk->foreign = routed == &counts_blank_entry ? &kiosk_foreign_blank_catalog : &kiosk_foreign_noted_catalog;
    kit->copies[DEMO_KIOSK].inputs[1] = (ev_kind_ref){FOREIGN_COUNTS_NOTED, routed};
    kiosk->input_count = 2;
    kit->routes[4] = (ev_route){DEMO_KIOSK, FOREIGN_COUNTS_NOTED, DEMO_TALLY, COUNTS_NOTED, routed, false};
    kit->application.route_count = 5;
    return kit;
}

static void t_a_routed_kind_without_payload_reserves_a_whole_reference(ctest_t *test) {
    kit_app *kit = blank_demo(&counts_blank_entry);
    evplan_kit_system(kit, DEMO_TALLY)->step_bytes = 336;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), DEMO_TALLY, COUNTS_NOTED)->bound, 48);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_TALLY, COUNTS_NOTED, true), 72);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_TALLY, COUNTS_NOTED, false), 0);
}

static void t_a_routed_kind_with_a_small_payload_keeps_its_bound(ctest_t *test) {
    kit_app *kit = blank_demo(&counts_noted_entry);
    evplan_kit_system(kit, DEMO_TALLY)->step_bytes = 336;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), DEMO_TALLY, COUNTS_NOTED)->bound, 56);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_TALLY, COUNTS_NOTED, true), 72);
}

static void t_every_other_routed_bound_is_unchanged(ctest_t *test) {
    CHECK_EQ_I64(test, box_build(&evplan_demo_application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_KIOSK, FOREIGN_COUNTS_ADDED, true), 160);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_KIOSK, FOREIGN_COUNTS_REFUSED, true), 152);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_KIOSK, DESK_ROLL_PRESENT, true), 112);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_TALLY, COUNTS_ADD, true), 256);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_TALLY, EV_KIND_STEP_REFUSED, true), 96);
    CHECK_EQ_I64(test, box_build(&evplan_fleet_application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), FLEET_DEPOT, STOCK_ROLL_PRESENT, true), 112);
}

static void t_budget_counts_routed_starts(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    const expect_report routed = {EVWIRE_STEP_BUDGET, DEMO_TALLY, NONE, NONE, COUNTS_ADD, NONE, 256, 335};
    evplan_kit_system(kit, DEMO_TALLY)->step_bytes = 335;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &routed);
    evplan_kit_system(kit, DEMO_TALLY)->step_bytes = 336;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
}

static void t_budget_counts_a_routed_refusal(ctest_t *test) {
    kit_app *kit = evplan_kit_ledger();
    const expect_report refusal = {EVWIRE_STEP_BUDGET, LEDGER_MONEY, NONE, NONE, EV_KIND_STEP_REFUSED, NONE, 96, 175};
    evplan_kit_module_named(kit, "money.sales")->module.handler_count = 0;
    evplan_kit_system(kit, LEDGER_MONEY)->step_bytes = 175;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &refusal);
    evplan_kit_system(kit, LEDGER_MONEY)->step_bytes = 176;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
}

static uint64_t bound_of(uint16_t system, uint16_t kind) {
    const evplan_kind *row = evplan_kind_of(box_plan(), system, kind);
    return row == NULL ? 0 : row->bound;
}

static kit_app *ledger_answering_refusals(void) {
    kit_app *kit = evplan_kit_ledger();
    kit_module *teller = evplan_kit_module_named(kit, "bank.teller");
    uint16_t row = teller->module.handler_count;
    evplan_kit_subsystem(kit, LEDGER_MONEY, LEDGER_BANK_SUBSYSTEM)->catalog = &bulk_bank_catalog;
    teller->emits[row][0] = (ev_emit){BANK_BULK, 1, &bulk_entry, 0, 0};
    teller->handlers[row] = (ev_handler){EV_KIND_STEP_REFUSED, sizeof(ev_step_refused), &ev_rt_step_refused_entry,
                                         evplan_fix_handle, teller->emits[row], 1};
    teller->module.handler_count = (uint16_t)(row + 1u);
    return kit;
}

static void t_a_handled_routed_refusal_counts_its_handlers_in_the_budget(ctest_t *test) {
    kit_app *kit = ledger_answering_refusals();
    const uint64_t bound = BULK_RECORD_BYTES + REFUSAL_BOUND;
    const expect_report refusal = {EVWIRE_STEP_BUDGET, LEDGER_MONEY, NONE, NONE, EV_KIND_STEP_REFUSED, NONE, bound,
                                   bound + EV_STEP_REFUSAL_BYTES - 1u};
    evplan_kit_system(kit, LEDGER_MONEY)->step_bytes = (uint32_t)(bound + EV_STEP_REFUSAL_BYTES - 1u);
    expect_refused(test, &kit->application, EVPLAN_WIRING, &refusal);
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_OK);
    evplan_kit_system(kit, LEDGER_MONEY)->step_bytes = (uint32_t)(bound + EV_STEP_REFUSAL_BYTES);
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    CHECK(test, bound_of(LEDGER_MONEY, BANK_BULK) == BULK_RECORD_BYTES);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, EV_KIND_STEP_REFUSED, true), bound);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, EV_KIND_STEP_REFUSED, false), 0);
}

static void t_a_handled_routed_refusal_counts_its_whole_cascade(ctest_t *test) {
    kit_app *kit = ledger_answering_refusals();
    kit_module *teller = evplan_kit_module_named(kit, "bank.teller");
    uint16_t row = (uint16_t)(teller->module.handler_count - 1u);
    teller->emits[row][0] = (ev_emit){BANK_SLIP, 2, &evplan_bank_slip_entry, 0, 0};
    set_handler(teller, (uint16_t)(row + 1u), BANK_SLIP, &evplan_bank_slip_entry);
    teller->emits[row + 1u][0] = (ev_emit){BANK_BULK, 3, &bulk_entry, 0, 0};
    teller->handlers[row + 1u].emit_count = 1;
    evplan_kit_system(kit, LEDGER_MONEY)->step_bytes = 8192;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, EV_KIND_STEP_REFUSED, true),
                 REFUSAL_BOUND + 2u * (56u + 3u * BULK_RECORD_BYTES));
}

static void t_an_unhandled_routed_refusal_keeps_its_fixed_bound(ctest_t *test) {
    kit_app *kit = evplan_kit_ledger();
    kit_module *teller = evplan_kit_module_named(kit, "bank.teller");
    const expect_report refusal = {EVWIRE_STEP_BUDGET, LEDGER_MONEY, NONE, NONE, EV_KIND_STEP_REFUSED, NONE, 96, 175};
    const evplan_kind *refusal_row;
    teller->folds[0][1] = (ev_fold){EV_KIND_STEP_REFUSED, sizeof(ev_step_refused), &ev_rt_step_refused_entry, evplan_fix_fold};
    teller->selectors[0].fold_count = 2;
    evplan_kit_module_named(kit, "money.sales")->module.handler_count = 0;
    evplan_kit_system(kit, LEDGER_MONEY)->step_bytes = 175;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &refusal);
    evplan_kit_system(kit, LEDGER_MONEY)->step_bytes = 176;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    refusal_row = evplan_kind_of(box_plan(), LEDGER_MONEY, EV_KIND_STEP_REFUSED);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, EV_KIND_STEP_REFUSED, true), REFUSAL_BOUND);
    CHECK(test, refusal_row != NULL && refusal_row->fold_count == 1 && refusal_row->handler_count == 0);
}

static void t_an_unhandled_refusal_keeps_its_bound_beside_a_handled_one(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    kit_module *desk = evplan_kit_module_named(kit, "desk.desk");
    desk->emits[3][0] = (ev_emit){DESK_ANSWER, 1, &evplan_desk_answer_entry, 0, 0};
    desk->handlers[3] = (ev_handler){EV_KIND_STEP_REFUSED, sizeof(ev_step_refused), &ev_rt_step_refused_entry,
                                     evplan_fix_handle, desk->emits[3], 1};
    desk->module.handler_count = 4;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_KIOSK, EV_KIND_STEP_REFUSED, true), 80 + 72 + 16);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_TALLY, EV_KIND_STEP_REFUSED, true), REFUSAL_BOUND);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_KIOSK, DESK_ASK, false), 328);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), DEMO_TALLY, COUNTS_ADD, true), 256);
}

static void t_budget_of_zero_refuses_the_first_start_kind(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    const expect_report started = {EVWIRE_STEP_BUDGET, DEMO_TALLY, NONE, NONE, EV_KIND_STARTED, NONE, 152, 0};
    evplan_kit_system(kit, DEMO_TALLY)->step_bytes = 0;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &started);
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_OK);
}

static void t_largest_counts_saturate_instead_of_wrapping(ctest_t *test) {
    const expect_report expect = {EVWIRE_STEP_BUDGET, 0, NONE, NONE, CHAIN_FIRST, NONE, UINT64_MAX, EV_MAX_STEP_BYTES};
    expect_refused(test, &chain_application, EVPLAN_WIRING, &expect);
    CHECK_EQ_I64(test, box_build(&chain_application, EVWIRE_BENCH), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), 0, CHAIN_FIRST, false), UINT64_MAX);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), 0, CHAIN_FIRST + 1)->bound, 292876947195823120ull);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), 0, CHAIN_FIRST + 7)->bound, 65552u * 65u);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), 0, CHAIN_FIRST + 8)->bound, 65552u);
    CHECK_EQ_U64(test, evplan_largest_input(box_plan(), 0), 8 + 65504);
}

static kit_app *looped(uint16_t entry_kind) {
    kit_app *kit = evplan_kit_ledger();
    kit_module *teller = evplan_kit_module_named(kit, "bank.teller");
    set_handler(teller, 0, BANK_PAID, &evplan_bank_paid_entry);
    add_emit(teller, 0, entry_kind, 1);
    set_handler(teller, 1, BANK_SLIP, &evplan_bank_slip_entry);
    add_emit(teller, 1, BANK_STUB, 1);
    set_handler(teller, 2, BANK_STUB, &evplan_bank_stub_entry);
    add_emit(teller, 2, BANK_PAID, 1);
    return kit;
}

static bool on_loop(uint16_t kind, uint16_t first, uint16_t last) {
    return kind >= first && kind <= last;
}

static void t_three_kind_cycle_is_refused_in_both_modes(ctest_t *test) {
    kit_app *kit = looped(BANK_SLIP);
    evplan_expect_wiring_passes(test, &kit->application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_STRICT), EVPLAN_WIRING);
    CHECK_EQ_I64(test, box_report()->finding, EVWIRE_CYCLE);
    CHECK_EQ_U64(test, box_report()->system, LEDGER_MONEY);
    CHECK(test, on_loop(box_report()->kind, BANK_PAID, BANK_STUB));
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_BENCH), EVPLAN_WIRING);
    CHECK_EQ_I64(test, box_report()->finding, EVWIRE_CYCLE);
    CHECK(test, box_guards_hold());
}

static void t_cycle_report_names_a_kind_on_the_cycle(ctest_t *test) {
    kit_app *kit = looped(BANK_SLIP);
    evplan_kit_module_named(kit, "bank.teller")->emits[2][0] = (ev_emit){BANK_SLIP, 1, &evplan_bank_slip_entry, 0, 0};
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_BENCH), EVPLAN_WIRING);
    CHECK_EQ_I64(test, box_report()->finding, EVWIRE_CYCLE);
    CHECK(test, on_loop(box_report()->kind, BANK_SLIP, BANK_STUB));
}

static void t_inbox_findings_name_value_and_limit(ctest_t *test) {
    kit_app *kit = evplan_kit_ledger();
    expect_report expect = {EVWIRE_INBOX, LEDGER_MONEY, NONE, NONE, NONE, NONE, 8, 16};
    evplan_kit_system(kit, LEDGER_MONEY)->inbox_bytes = 8;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_OK);
    evplan_kit_system(kit, LEDGER_MONEY)->inbox_bytes = EV_MAX_INBOX_BYTES + 8u;
    expect = (expect_report){EVWIRE_INBOX, LEDGER_MONEY, NONE, NONE, NONE, NONE, EV_MAX_INBOX_BYTES + 8u,
                             EV_MAX_INBOX_BYTES};
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    evplan_kit_system(kit, LEDGER_MONEY)->inbox_bytes = 16;
    evplan_kit_system(kit, LEDGER_MONEY)->inbox_inputs = 0;
    expect = (expect_report){EVWIRE_INBOX, LEDGER_MONEY, NONE, NONE, NONE, NONE, 0, 1};
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    evplan_kit_system(kit, LEDGER_MONEY)->inbox_inputs = EV_MAX_INBOX_INPUTS + 1u;
    expect.bytes = EV_MAX_INBOX_INPUTS + 1u;
    expect.limit = EV_MAX_INBOX_INPUTS;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    evplan_kit_system(kit, LEDGER_MONEY)->inbox_inputs = EV_MAX_INBOX_INPUTS;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
}

static void t_inbox_findings_for_step_size_and_systems_without_inputs(ctest_t *test) {
    kit_app *kit = evplan_kit_demo();
    expect_report expect = {EVWIRE_INBOX, DEMO_TALLY, NONE, NONE, NONE, NONE, 64, 0};
    evplan_kit_system(kit, DEMO_TALLY)->inbox_bytes = 64;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    evplan_kit_system(kit, DEMO_TALLY)->inbox_bytes = 0;
    evplan_kit_system(kit, DEMO_TALLY)->inbox_inputs = 3;
    expect.bytes = 3;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    evplan_kit_system(kit, DEMO_TALLY)->inbox_inputs = 0;
    evplan_kit_system(kit, DEMO_KIOSK)->step_bytes = EV_MAX_STEP_BYTES + 8u;
    expect = (expect_report){EVWIRE_INBOX, DEMO_KIOSK, NONE, NONE, NONE, NONE, EV_MAX_STEP_BYTES + 8u,
                             EV_MAX_STEP_BYTES};
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_OK);
}

CTEST_SUITE("evplan_bound",
            {"demo_step_bounds_match_the_design", t_demo_step_bounds_match_the_design},
            {"step_bound_is_zero_for_a_kind_that_cannot_start_that_step",
             t_step_bound_is_zero_for_a_kind_that_cannot_start_that_step},
            {"fan_out_bound_is_exact", t_fan_out_bound_is_exact},
            {"a_group_adds_its_most_times_its_largest_bound", t_a_group_adds_its_most_times_its_largest_bound_not_the_sum},
            {"a_group_of_one_row_bounds_like_that_row_alone", t_a_group_of_one_row_bounds_like_that_row_alone},
            {"open_slot_emit_counts_its_primary_kind_only", t_open_slot_emit_counts_its_primary_kind_only},
            {"budget_finding_names_bound_and_limit", t_budget_finding_names_bound_and_limit},
            {"a_routed_kind_without_payload_reserves_a_whole_reference",
             t_a_routed_kind_without_payload_reserves_a_whole_reference},
            {"a_routed_kind_with_a_small_payload_keeps_its_bound", t_a_routed_kind_with_a_small_payload_keeps_its_bound},
            {"every_other_routed_bound_is_unchanged", t_every_other_routed_bound_is_unchanged},
            {"budget_counts_routed_starts", t_budget_counts_routed_starts},
            {"budget_counts_a_routed_refusal", t_budget_counts_a_routed_refusal},
            {"a_handled_routed_refusal_counts_its_handlers_in_the_budget",
             t_a_handled_routed_refusal_counts_its_handlers_in_the_budget},
            {"a_handled_routed_refusal_counts_its_whole_cascade", t_a_handled_routed_refusal_counts_its_whole_cascade},
            {"an_unhandled_routed_refusal_keeps_its_fixed_bound", t_an_unhandled_routed_refusal_keeps_its_fixed_bound},
            {"an_unhandled_refusal_keeps_its_bound_beside_a_handled_one",
             t_an_unhandled_refusal_keeps_its_bound_beside_a_handled_one},
            {"budget_of_zero_refuses_the_first_start_kind", t_budget_of_zero_refuses_the_first_start_kind},
            {"largest_counts_saturate_instead_of_wrapping", t_largest_counts_saturate_instead_of_wrapping},
            {"three_kind_cycle_is_refused_in_both_modes", t_three_kind_cycle_is_refused_in_both_modes},
            {"cycle_report_names_a_kind_on_the_cycle", t_cycle_report_names_a_kind_on_the_cycle},
            {"inbox_findings_name_value_and_limit", t_inbox_findings_name_value_and_limit},
            {"inbox_findings_for_step_size_and_systems_without_inputs",
             t_inbox_findings_for_step_size_and_systems_without_inputs})
