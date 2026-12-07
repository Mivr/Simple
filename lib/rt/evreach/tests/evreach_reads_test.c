#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evreach/evreach.h"
#include "lib/rt/evreach/tests/expect.h"
#include "lib/rt/evreach/tests/fixtures/fixtures.h"
#include "lib/rt/evreach/tests/kit.h"

enum { NONE = EVWIRE_NONE, BANK = LEDGER_BANK_SUBSYSTEM, MONEY = LEDGER_MONEY_SUBSYSTEM };

static void found(ctest_t *test, kit_app *kit, expect_report expect) {
    evreach_expect_found(test, &kit->application, &expect);
}

static void passes(ctest_t *test, kit_app *kit) {
    evreach_expect_passes(test, &kit->application);
}

static void t_selector_unknown_and_its_twin(ctest_t *test) {
    kit_app *kit = kit_ledger();
    ev_read *read = &evreach_kit_module_named(kit, "bank.teller")->reads[0];
    read->selector = "bank.nowhere";
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_SELECTOR, LEDGER_MONEY, BANK, 0, NONE, 0});
    evreach_expect_mode(test, &kit->application, EVWIRE_BENCH,
                &(expect_report){EVWIRE_UNKNOWN_SELECTOR, LEDGER_MONEY, BANK, 0, NONE, 0});
    read->selector = "bank.ledger";
    passes(test, kit);
}

static void t_selector_of_another_system_is_unknown(ctest_t *test) {
    kit_app *kit = evreach_kit_demo();
    ev_read *read = &evreach_kit_module_named(kit, "counts.counter")->reads[0];
    read->selector = "desk.book";
    read->bytes = DESK_BOOK_BYTES;
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_SELECTOR, DEMO_TALLY, 0, 0, NONE, 0});
    read->selector = "counts.totals";
    read->bytes = COUNTER_STATE_BYTES;
    passes(test, kit);
}

static void t_selector_unknown_from_a_system_scope_reader(ctest_t *test) {
    kit_app *kit = kit_ledger();
    kit_module *totals = evreach_kit_module_named(kit, "money.totals_book");
    totals->reads[0] = (ev_read){.selector = "money.nowhere", .bytes = SMALL_STATE_BYTES};
    totals->module.reads = totals->reads;
    totals->module.read_count = 1;
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_SELECTOR, LEDGER_MONEY, NONE, 0, NONE, 0});
    totals->reads[0].selector = "money.totals";
    passes(test, kit);
}

static void t_read_outside_subsystem_and_system_scope_twin(ctest_t *test) {
    kit_app *kit = kit_ledger();
    ev_read *read = &evreach_kit_module_named(kit, "bank.teller")->reads[1];
    read->selector = "money.book";
    found(test, kit, (expect_report){EVWIRE_READ_OUTSIDE, LEDGER_MONEY, BANK, 0, NONE, 1});
    read->selector = "money.totals";
    passes(test, kit);
}

static void t_read_outside_from_a_system_scope_reader(ctest_t *test) {
    kit_app *kit = kit_ledger();
    kit_module *totals = evreach_kit_module_named(kit, "money.totals_book");
    totals->reads[0] = (ev_read){.selector = "money.book", .bytes = SMALL_STATE_BYTES};
    totals->module.reads = totals->reads;
    totals->module.read_count = 1;
    found(test, kit, (expect_report){EVWIRE_READ_OUTSIDE, LEDGER_MONEY, NONE, 0, NONE, 0});
    totals->reads[0].selector = "money.totals";
    passes(test, kit);
}

static void t_read_resolves_in_own_subsystem_first(ctest_t *test) {
    kit_app *kit = kit_ledger();
    ev_read *read = &evreach_kit_module_named(kit, "bank.teller")->reads[1];
    *read = (ev_read){.selector = "roll.memo", .bytes = MEMO_STATE_BYTES};
    evreach_kit_subsystem(kit, LEDGER_MONEY, BANK)->instance_count = 1;
    found(test, kit, (expect_report){EVWIRE_READ_OUTSIDE, LEDGER_MONEY, BANK, 0, NONE, 1});
    evreach_kit_subsystem(kit, LEDGER_MONEY, BANK)->instance_count = 2;
    passes(test, kit);
}

static void t_generic_module_in_two_subsystems_reads_its_own_instance(ctest_t *test) {
    kit_app *kit = kit_ledger();
    evreach_kit_subsystem(kit, LEDGER_MONEY, MONEY)->instance_count = 1;
    passes(test, kit);
    evreach_kit_subsystem(kit, LEDGER_MONEY, MONEY)->instance_count = 2;
    evreach_kit_subsystem(kit, LEDGER_MONEY, BANK)->instance_count = 1;
    passes(test, kit);
}

static void t_read_size_reports_bytes_and_limit(ctest_t *test) {
    kit_app *kit = kit_ledger();
    ev_read *read = &evreach_kit_module_named(kit, "bank.teller")->reads[1];
    evwire_report report;
    read->bytes = 8;
    found(test, kit, (expect_report){EVWIRE_READ_SIZE, LEDGER_MONEY, BANK, 0, NONE, 1});
    report = expect_report_of(&kit->application, EVWIRE_STRICT);
    CHECK_EQ_U64(test, report.bytes, 8);
    CHECK_EQ_U64(test, report.limit, SMALL_STATE_BYTES);
    read->bytes = SMALL_STATE_BYTES;
    passes(test, kit);
}

static void t_read_size_of_an_own_selector(ctest_t *test) {
    kit_app *kit = kit_ledger();
    ev_read *read = &evreach_kit_module_named(kit, "money.sales")->reads[0];
    evwire_report report;
    read->bytes = SMALL_STATE_BYTES + 8;
    found(test, kit, (expect_report){EVWIRE_READ_SIZE, LEDGER_MONEY, MONEY, 0, NONE, 0});
    report = expect_report_of(&kit->application, EVWIRE_BENCH);
    CHECK_EQ_U64(test, report.bytes, SMALL_STATE_BYTES + 8);
    CHECK_EQ_U64(test, report.limit, SMALL_STATE_BYTES);
    read->bytes = SMALL_STATE_BYTES;
    passes(test, kit);
}

static void t_findings_17_to_19_run_in_number_order(ctest_t *test) {
    kit_app *kit = kit_ledger();
    kit_module *teller = evreach_kit_module_named(kit, "bank.teller");
    kit_module *sales = evreach_kit_module_named(kit, "money.sales");
    teller->reads[0].selector = "bank.nowhere";
    sales->reads[1].selector = "bank.ledger";
    sales->reads[0].bytes = 8;
    found(test, kit, (expect_report){EVWIRE_UNKNOWN_SELECTOR, LEDGER_MONEY, BANK, 0, NONE, 0});
    teller->reads[0].selector = "bank.ledger";
    found(test, kit, (expect_report){EVWIRE_READ_OUTSIDE, LEDGER_MONEY, MONEY, 0, NONE, 1});
    sales->reads[1].selector = "money.totals";
    found(test, kit, (expect_report){EVWIRE_READ_SIZE, LEDGER_MONEY, MONEY, 0, NONE, 0});
    sales->reads[0].bytes = SMALL_STATE_BYTES;
    passes(test, kit);
}

CTEST_SUITE("evreach_reads",
            {"selector_unknown_and_its_twin", t_selector_unknown_and_its_twin},
            {"selector_of_another_system_is_unknown", t_selector_of_another_system_is_unknown},
            {"selector_unknown_from_a_system_scope_reader", t_selector_unknown_from_a_system_scope_reader},
            {"read_outside_subsystem_and_system_scope_twin", t_read_outside_subsystem_and_system_scope_twin},
            {"read_outside_from_a_system_scope_reader", t_read_outside_from_a_system_scope_reader},
            {"read_resolves_in_own_subsystem_first", t_read_resolves_in_own_subsystem_first},
            {"generic_module_in_two_subsystems_reads_its_own_instance",
             t_generic_module_in_two_subsystems_reads_its_own_instance},
            {"read_size_reports_bytes_and_limit", t_read_size_reports_bytes_and_limit},
            {"read_size_of_an_own_selector", t_read_size_of_an_own_selector},
            {"findings_17_to_19_run_in_number_order", t_findings_17_to_19_run_in_number_order})
