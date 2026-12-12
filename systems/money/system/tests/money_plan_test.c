#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/system/money_system.h"
#include "systems/money/system/tests/money_bench.h"

enum { MONTHCHECK_VENUE_LIFTS = 8 };

static money_bench bench;

static bool build_strict(void) {
    money_bench_describe(&bench);
    return money_bench_build(&bench, EVWIRE_STRICT) == EVPLAN_OK;
}

static void check_own_address(ctest_t *test, const char *selector_name, uint16_t slot) {
    uint32_t bytes = 0;
    uint16_t selector;
    const declare_progress *progress;
    CHECK(test, build_strict());
    selector = evplan_selector_named(&bench.plan, MONEY_BENCH_MONEY, selector_name);
    CHECK(test, selector != EVPLAN_NONE);
    progress = evplan_state(&bench.plan, MONEY_BENCH_MONEY, selector, &bytes);
    CHECK_EQ_U64(test, bytes, sizeof(declare_progress));
    CHECK(test, progress != NULL);
    if (progress == NULL) return;
    CHECK_EQ_U64(test, progress->own.system, MONEY_BENCH_MONEY + 1u);
    CHECK_EQ_U64(test, progress->own.slot, slot);
}

static void t_declare_rows_own_address_matches_the_plan_for_money(ctest_t *test) {
    check_own_address(test, "money/declare.progress", MONEY_MONEY_SLOT);
}

static void t_declare_rows_own_address_matches_the_plan_for_pos(ctest_t *test) {
    check_own_address(test, "pos/declare.progress", MONEY_POS_SLOT);
}

static void t_declare_rows_own_address_matches_the_plan_for_bank(ctest_t *test) {
    check_own_address(test, "bank/declare.progress", MONEY_BANK_SLOT);
}

static void t_declare_rows_own_address_matches_the_plan_for_invoices(ctest_t *test) {
    check_own_address(test, "invoices/declare.progress", MONEY_INVOICES_SLOT);
}

static void t_declare_rows_own_address_matches_the_plan_for_books(ctest_t *test) {
    check_own_address(test, "books/declare.progress", MONEY_BOOKS_SLOT);
}

static void check_unwrap(ctest_t *test, uint16_t subsystem, uint16_t asked) {
    const evplan_instance *instance;
    CHECK(test, build_strict());
    instance = money_bench_find(&bench, subsystem, "call.unwrap_2");
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->slots[0], MONEY_FOREIGN_CALL_REQUEST_2);
    CHECK_EQ_U64(test, instance->slots[1], asked);
}

static void t_call_unwrap_2_resolves_the_foreign_request_in_money(ctest_t *test) {
    check_unwrap(test, 0, MONEY_CALL_ASKED);
}

static void t_call_unwrap_2_resolves_the_foreign_request_in_pos(ctest_t *test) {
    check_unwrap(test, 1, POS_CALL_ASKED);
}

static void t_call_unwrap_2_resolves_the_foreign_request_in_bank(ctest_t *test) {
    check_unwrap(test, 2, BANK_CALL_ASKED);
}

static void t_call_unwrap_2_resolves_the_foreign_request_in_invoices(ctest_t *test) {
    check_unwrap(test, 3, INVOICES_CALL_ASKED);
}

static void t_call_unwrap_2_resolves_the_foreign_request_in_books(ctest_t *test) {
    check_unwrap(test, 4, BOOKS_CALL_ASKED);
}

static void check_raise_slots(ctest_t *test, uint16_t subsystem, const char *module) {
    const evplan_instance *instance;
    CHECK(test, build_strict());
    instance = money_bench_find(&bench, subsystem, module);
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->slots[0], MONEY_FOREIGN_NOTIFY_RAISE);
    CHECK_EQ_U64(test, instance->slots[1], MONEY_FOREIGN_NOTIFY_OPENED);
    CHECK_EQ_U64(test, instance->slots[2], MONEY_FOREIGN_NOTIFY_REJECTED);
}

static void t_the_notify_slots_of_payreq_resolve_through_foreign(ctest_t *test) {
    check_raise_slots(test, 2, "bank.payreq");
}

static void t_the_notify_slots_of_watch_resolve_through_foreign(ctest_t *test) {
    check_raise_slots(test, 3, "invoices.watch");
}

static void t_the_notify_slots_of_monthcheck_resolve_through_foreign(ctest_t *test) {
    check_raise_slots(test, 4, "books.monthcheck");
    check_raise_slots(test, 4, "books.monthchange");
}

static uint16_t selector_of_read(const char *subsystem, const char *name) {
    char scoped[96];
    uint16_t selector;
    (void)snprintf(scoped, sizeof scoped, "%s/%s", subsystem, name);
    selector = evplan_selector_named(&bench.plan, MONEY_BENCH_MONEY, scoped);
    if (selector != EVPLAN_NONE) return selector;
    return evplan_selector_named(&bench.plan, MONEY_BENCH_MONEY, name);
}

static void check_reads(ctest_t *test, const ev_subsystem *subsystem) {
    for (uint16_t index = 0; index < subsystem->instance_count; index++) {
        const ev_module *module = subsystem->instances[index].module;
        for (uint16_t read = 0; read < module->read_count; read++) {
            uint32_t bytes = 0;
            uint16_t selector = selector_of_read(subsystem->name, module->reads[read].selector);
            CHECK(test, selector != EVPLAN_NONE);
            CHECK(test, evplan_state(&bench.plan, MONEY_BENCH_MONEY, selector, &bytes) != NULL);
            CHECK_EQ_U64(test, bytes, module->reads[read].bytes);
        }
    }
}

static void t_every_selector_read_is_declared_with_its_size(ctest_t *test) {
    CHECK(test, build_strict());
    for (uint16_t index = 0; index < money_system.subsystem_count; index++) check_reads(test, &money_system.subsystems[index]);
}

static void check_tick(ctest_t *test, uint16_t kind, uint16_t handlers, uint16_t folds) {
    const evplan_kind *row;
    CHECK(test, build_strict());
    row = evplan_kind_of(&bench.plan, MONEY_BENCH_MONEY, kind);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->handler_count, handlers);
    CHECK_EQ_U64(test, row->fold_count, folds);
}

static void t_the_ticks_of_money_and_pos_are_handled_by_declare_rows_alone(ctest_t *test) {
    check_tick(test, MONEY_CLOCK_TICK, 1, 1);
    check_tick(test, POS_CLOCK_TICK, 1, 1);
}

static void t_the_ticks_of_bank_invoices_and_books_reach_their_watches(ctest_t *test) {
    check_tick(test, BANK_CLOCK_TICK, 2, 2);
    check_tick(test, INVOICES_CLOCK_TICK, 2, 2);
    check_tick(test, BOOKS_CLOCK_TICK, 3, 3);
}

static void t_a_refused_step_reaches_four_raising_modules_and_five_declare_tables(ctest_t *test) {
    const evplan_kind *row;
    CHECK(test, build_strict());
    row = evplan_kind_of(&bench.plan, MONEY_BENCH_MONEY, EV_KIND_STEP_REFUSED);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->handler_count, 9);
    CHECK_EQ_U64(test, row->fold_count, 5);
}

static void t_the_foreign_facts_are_folded_and_only_the_month_change_wakes(ctest_t *test) {
    uint64_t handlers = 0;
    CHECK(test, build_strict());
    for (uint16_t index = MONEY_FOREIGN_CALENDAR_EVENT_SET - MONEY_FOREIGN_SCOPE * EV_SCOPE_KINDS;
         index <= MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN - MONEY_FOREIGN_SCOPE * EV_SCOPE_KINDS; index++) {
        const evplan_kind *row = evplan_kind_of(&bench.plan, MONEY_BENCH_MONEY, (uint16_t)(MONEY_FOREIGN_SCOPE * EV_SCOPE_KINDS + index));
        CHECK(test, row != NULL);
        if (row == NULL) continue;
        handlers += row->handler_count;
        CHECK(test, row->handler_count <= 1);
        CHECK_EQ_U64(test, row->fold_count, 1);
    }
    CHECK_EQ_U64(test, handlers, MONTHCHECK_VENUE_LIFTS);
}

CTEST_SUITE("money_plan",
            {"declare_rows_own_address_matches_the_plan_for_money", t_declare_rows_own_address_matches_the_plan_for_money},
            {"declare_rows_own_address_matches_the_plan_for_pos", t_declare_rows_own_address_matches_the_plan_for_pos},
            {"declare_rows_own_address_matches_the_plan_for_bank", t_declare_rows_own_address_matches_the_plan_for_bank},
            {"declare_rows_own_address_matches_the_plan_for_invoices",
             t_declare_rows_own_address_matches_the_plan_for_invoices},
            {"declare_rows_own_address_matches_the_plan_for_books", t_declare_rows_own_address_matches_the_plan_for_books},
            {"call_unwrap_2_resolves_the_foreign_request_in_money", t_call_unwrap_2_resolves_the_foreign_request_in_money},
            {"call_unwrap_2_resolves_the_foreign_request_in_pos", t_call_unwrap_2_resolves_the_foreign_request_in_pos},
            {"call_unwrap_2_resolves_the_foreign_request_in_bank", t_call_unwrap_2_resolves_the_foreign_request_in_bank},
            {"call_unwrap_2_resolves_the_foreign_request_in_invoices",
             t_call_unwrap_2_resolves_the_foreign_request_in_invoices},
            {"call_unwrap_2_resolves_the_foreign_request_in_books", t_call_unwrap_2_resolves_the_foreign_request_in_books},
            {"the_notify_slots_of_payreq_resolve_through_foreign",
             t_the_notify_slots_of_payreq_resolve_through_foreign},
            {"the_notify_slots_of_watch_resolve_through_foreign",
             t_the_notify_slots_of_watch_resolve_through_foreign},
            {"the_notify_slots_of_monthcheck_resolve_through_foreign",
             t_the_notify_slots_of_monthcheck_resolve_through_foreign},
            {"every_selector_read_is_declared_with_its_size", t_every_selector_read_is_declared_with_its_size},
            {"the_ticks_of_money_and_pos_are_handled_by_declare_rows_alone",
             t_the_ticks_of_money_and_pos_are_handled_by_declare_rows_alone},
            {"the_ticks_of_bank_invoices_and_books_reach_their_watches",
             t_the_ticks_of_bank_invoices_and_books_reach_their_watches},
            {"a_refused_step_reaches_four_raising_modules_and_five_declare_tables", t_a_refused_step_reaches_four_raising_modules_and_five_declare_tables},
            {"the_foreign_facts_are_folded_and_only_the_month_change_wakes",
             t_the_foreign_facts_are_folded_and_only_the_month_change_wakes})
