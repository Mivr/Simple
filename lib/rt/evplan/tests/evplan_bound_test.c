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

static void set_handler(kit_module *module, uint16_t row, uint16_t kind, const ev_entry *entry) {
    module->handlers[row] = (ev_handler){kind, sizeof(fix_mark), entry, fix_handle, module->emits[row], 0};
    if (module->module.handler_count <= row) module->module.handler_count = (uint16_t)(row + 1u);
}

static void add_emit(kit_module *module, uint16_t row, uint16_t kind, uint16_t most) {
    const ev_entry *entry = kind == BANK_PAID ? &bank_paid_entry : kind == BANK_SLIP ? &bank_slip_entry : &bank_stub_entry;
    module->emits[row][module->handlers[row].emit_count] = (ev_emit){kind, most, entry};
    module->handlers[row].emit_count++;
}

static kit_app *fan_out(void) {
    kit_app *kit = kit_ledger();
    kit_module *teller = kit_module_named(kit, "bank.teller");
    set_handler(teller, 0, BANK_PAID, &bank_paid_entry);
    add_emit(teller, 0, BANK_SLIP, 3);
    add_emit(teller, 0, BANK_STUB, 2);
    set_handler(teller, 1, BANK_SLIP, &bank_slip_entry);
    add_emit(teller, 1, BANK_STUB, 4);
    return kit;
}

static void t_demo_step_bounds_match_the_design(ctest_t *test) {
    const evplan *plan = box_plan();
    CHECK_EQ_I64(test, box_build(&demo_application, EVWIRE_STRICT), EVPLAN_OK);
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
    CHECK_EQ_I64(test, box_build(&demo_application, EVWIRE_STRICT), EVPLAN_OK);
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
    kit_system(kit, LEDGER_MONEY)->step_bytes = 2048;
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, BANK_PAID, false), 56 + 3 * (56 + 4 * 56) + 2 * 56);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), LEDGER_MONEY, BANK_SLIP)->bound, 56 + 4 * 56);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, MONEY_SALE, false), 112);
}

static void t_open_slot_emit_counts_its_primary_kind_only(ctest_t *test) {
    CHECK_EQ_I64(test, box_build(&wide_application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, BANK_PAID, false), 112);
}

static void t_budget_finding_names_bound_and_limit(ctest_t *test) {
    kit_app *kit = fan_out();
    const expect_report expect = {EVWIRE_STEP_BUDGET, LEDGER_MONEY, NONE, NONE, BANK_PAID, NONE, 1008, 1024};
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_step_bound(box_plan(), LEDGER_MONEY, BANK_PAID, false), 1008);
}

static void t_budget_counts_routed_starts(ctest_t *test) {
    kit_app *kit = kit_demo();
    const expect_report routed = {EVWIRE_STEP_BUDGET, DEMO_TALLY, NONE, NONE, COUNTS_ADD, NONE, 256, 335};
    kit_system(kit, DEMO_TALLY)->step_bytes = 335;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &routed);
    kit_system(kit, DEMO_TALLY)->step_bytes = 336;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
}

static void t_budget_counts_a_routed_refusal(ctest_t *test) {
    kit_app *kit = kit_ledger();
    const expect_report refusal = {EVWIRE_STEP_BUDGET, LEDGER_MONEY, NONE, NONE, EV_KIND_STEP_REFUSED, NONE, 96, 175};
    kit_module_named(kit, "money.sales")->module.handler_count = 0;
    kit_system(kit, LEDGER_MONEY)->step_bytes = 175;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &refusal);
    kit_system(kit, LEDGER_MONEY)->step_bytes = 176;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
}

static void t_budget_of_zero_refuses_the_first_start_kind(ctest_t *test) {
    kit_app *kit = kit_demo();
    const expect_report started = {EVWIRE_STEP_BUDGET, DEMO_TALLY, NONE, NONE, EV_KIND_STARTED, NONE, 152, 0};
    kit_system(kit, DEMO_TALLY)->step_bytes = 0;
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
    kit_app *kit = kit_ledger();
    kit_module *teller = kit_module_named(kit, "bank.teller");
    set_handler(teller, 0, BANK_PAID, &bank_paid_entry);
    add_emit(teller, 0, entry_kind, 1);
    set_handler(teller, 1, BANK_SLIP, &bank_slip_entry);
    add_emit(teller, 1, BANK_STUB, 1);
    set_handler(teller, 2, BANK_STUB, &bank_stub_entry);
    add_emit(teller, 2, BANK_PAID, 1);
    return kit;
}

static bool on_loop(uint16_t kind, uint16_t first, uint16_t last) {
    return kind >= first && kind <= last;
}

static void t_three_kind_cycle_is_refused_in_both_modes(ctest_t *test) {
    kit_app *kit = looped(BANK_SLIP);
    expect_wiring_passes(test, &kit->application, EVWIRE_STRICT);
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
    kit_module_named(kit, "bank.teller")->emits[2][0] = (ev_emit){BANK_SLIP, 1, &bank_slip_entry};
    CHECK_EQ_I64(test, box_build(&kit->application, EVWIRE_BENCH), EVPLAN_WIRING);
    CHECK_EQ_I64(test, box_report()->finding, EVWIRE_CYCLE);
    CHECK(test, on_loop(box_report()->kind, BANK_SLIP, BANK_STUB));
}

static void t_inbox_findings_name_value_and_limit(ctest_t *test) {
    kit_app *kit = kit_ledger();
    expect_report expect = {EVWIRE_INBOX, LEDGER_MONEY, NONE, NONE, NONE, NONE, 8, 16};
    kit_system(kit, LEDGER_MONEY)->inbox_bytes = 8;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    expect_result(test, &kit->application, EVWIRE_BENCH, EVPLAN_OK);
    kit_system(kit, LEDGER_MONEY)->inbox_bytes = EV_MAX_INBOX_BYTES + 8u;
    expect = (expect_report){EVWIRE_INBOX, LEDGER_MONEY, NONE, NONE, NONE, NONE, EV_MAX_INBOX_BYTES + 8u,
                             EV_MAX_INBOX_BYTES};
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    kit_system(kit, LEDGER_MONEY)->inbox_bytes = 16;
    kit_system(kit, LEDGER_MONEY)->inbox_inputs = 0;
    expect = (expect_report){EVWIRE_INBOX, LEDGER_MONEY, NONE, NONE, NONE, NONE, 0, 1};
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    kit_system(kit, LEDGER_MONEY)->inbox_inputs = EV_MAX_INBOX_INPUTS + 1u;
    expect.bytes = EV_MAX_INBOX_INPUTS + 1u;
    expect.limit = EV_MAX_INBOX_INPUTS;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    kit_system(kit, LEDGER_MONEY)->inbox_inputs = EV_MAX_INBOX_INPUTS;
    expect_result(test, &kit->application, EVWIRE_STRICT, EVPLAN_OK);
}

static void t_inbox_findings_for_step_size_and_systems_without_inputs(ctest_t *test) {
    kit_app *kit = kit_demo();
    expect_report expect = {EVWIRE_INBOX, DEMO_TALLY, NONE, NONE, NONE, NONE, 64, 0};
    kit_system(kit, DEMO_TALLY)->inbox_bytes = 64;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    kit_system(kit, DEMO_TALLY)->inbox_bytes = 0;
    kit_system(kit, DEMO_TALLY)->inbox_inputs = 3;
    expect.bytes = 3;
    expect_refused(test, &kit->application, EVPLAN_WIRING, &expect);
    kit_system(kit, DEMO_TALLY)->inbox_inputs = 0;
    kit_system(kit, DEMO_KIOSK)->step_bytes = EV_MAX_STEP_BYTES + 8u;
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
            {"open_slot_emit_counts_its_primary_kind_only", t_open_slot_emit_counts_its_primary_kind_only},
            {"budget_finding_names_bound_and_limit", t_budget_finding_names_bound_and_limit},
            {"budget_counts_routed_starts", t_budget_counts_routed_starts},
            {"budget_counts_a_routed_refusal", t_budget_counts_a_routed_refusal},
            {"budget_of_zero_refuses_the_first_start_kind", t_budget_of_zero_refuses_the_first_start_kind},
            {"largest_counts_saturate_instead_of_wrapping", t_largest_counts_saturate_instead_of_wrapping},
            {"three_kind_cycle_is_refused_in_both_modes", t_three_kind_cycle_is_refused_in_both_modes},
            {"cycle_report_names_a_kind_on_the_cycle", t_cycle_report_names_a_kind_on_the_cycle},
            {"inbox_findings_name_value_and_limit", t_inbox_findings_name_value_and_limit},
            {"inbox_findings_for_step_size_and_systems_without_inputs",
             t_inbox_findings_for_step_size_and_systems_without_inputs})
