#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/books/ask_lines/ask_lines.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthchange/monthchange.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/watch/watch.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/forecast/forecast.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"
#include "systems/money/system/money_system.h"

static void t_the_state_sizes_of_the_shared_modules_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, money_sales_shared_module.state_bytes, 819232);
    CHECK_EQ_U64(test, money_ledger_shared_module.state_bytes, 578592);
    CHECK_EQ_U64(test, money_bank_module.state_bytes, 868408);
    CHECK_EQ_U64(test, money_invoices_module.state_bytes, 2134048);
    CHECK_EQ_U64(test, money_venue_module.state_bytes, 323624);
}

static void t_the_state_sizes_of_the_domain_modules_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, forecast_module.state_bytes, 57352);
    CHECK_EQ_U64(test, items_module.state_bytes, 117296);
    CHECK_EQ_U64(test, wallet_module.state_bytes, 316320);
    CHECK_EQ_U64(test, payreq_module.state_bytes, 54512);
    CHECK_EQ_U64(test, watch_module.state_bytes, 1544);
    CHECK_EQ_U64(test, bankbook_module.state_bytes, 2558048);
    CHECK_EQ_U64(test, recon_module.state_bytes, 3245984);
    CHECK_EQ_U64(test, fiscal_module.state_bytes, 74472);
    CHECK_EQ_U64(test, monthend_module.state_bytes, 182800);
    CHECK_EQ_U64(test, monthcheck_module.state_bytes, 4944);
    CHECK_EQ_U64(test, monthchange_module.state_bytes, 38544);
}

static void t_the_generic_instances_are_sized_by_their_modules(ctest_t *test) {
    CHECK_EQ_U64(test, declare_module.state_bytes, 21616);
    CHECK_EQ_U64(test, call_2_module.state_bytes, 8);
}

static uint32_t sum_state(const ev_instance *instances, uint16_t count) {
    uint32_t total = 0;
    for (uint16_t index = 0; index < count; index++) total += instances[index].state_bytes;
    return total;
}

static void t_the_state_of_all_instances_adds_up(ctest_t *test) {
    uint32_t total = sum_state(money_system.shared, money_system.shared_count);
    for (uint16_t sub = 0; sub < money_system.subsystem_count; sub++) {
        total += sum_state(money_system.subsystems[sub].instances, money_system.subsystems[sub].instance_count);
    }
    CHECK_EQ_U64(test, total, 11483840);
}

static bool state_seen_before(const ev_instance *instances, uint16_t count, const void *state) {
    for (uint16_t index = 0; index < count; index++) {
        if (instances[index].state == state) return true;
    }
    return false;
}

static void t_no_two_instances_share_a_state_object(ctest_t *test) {
    for (uint16_t sub = 0; sub < money_system.subsystem_count; sub++) {
        const ev_subsystem *subsystem = &money_system.subsystems[sub];
        for (uint16_t index = 0; index < subsystem->instance_count; index++) {
            const void *state = subsystem->instances[index].state;
            if (state == NULL) continue;
            CHECK(test, !state_seen_before(subsystem->instances, index, state));
            CHECK(test, !state_seen_before(money_system.shared, money_system.shared_count, state));
            for (uint16_t other = 0; other < sub; other++) {
                CHECK(test, !state_seen_before(money_system.subsystems[other].instances,
                                               money_system.subsystems[other].instance_count, state));
            }
        }
    }
}

static void t_the_inputs_are_the_ticks_of_the_five_subsystems(ctest_t *test) {
    const uint16_t kinds[] = {MONEY_CLOCK_TICK, POS_CLOCK_TICK, BANK_CLOCK_TICK, INVOICES_CLOCK_TICK, BOOKS_CLOCK_TICK};
    CHECK_EQ_U64(test, money_system.input_count, MONEY_INPUT_COUNT);
    for (uint16_t index = 0; index < money_system.input_count && index < MONEY_INPUT_COUNT; index++) {
        CHECK_EQ_U64(test, money_system.inputs[index].kind, kinds[index]);
        CHECK(test, money_system.inputs[index].entry == &clock_tick_entry);
    }
}

static void t_the_outlets_are_the_wakes_of_the_five_subsystems(ctest_t *test) {
    const uint16_t kinds[] = {MONEY_CLOCK_WAKE, POS_CLOCK_WAKE, BANK_CLOCK_WAKE, INVOICES_CLOCK_WAKE, BOOKS_CLOCK_WAKE};
    CHECK_EQ_U64(test, money_system.outlet_count, 5);
    for (uint16_t index = 0; index < money_system.outlet_count && index < 5; index++) {
        CHECK_EQ_U64(test, money_system.outlets[index].kind, kinds[index]);
        CHECK(test, money_system.outlets[index].entry == &clock_wake_entry);
    }
}

static void t_the_budgets_are_measured_not_4_8s(ctest_t *test) {
    CHECK_EQ_U64(test, money_system.step_bytes, MONEY_STEP_BYTES);
    CHECK_EQ_U64(test, MONEY_STEP_BYTES, 4194304);
    CHECK_EQ_U64(test, money_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, money_system.inbox_inputs, 5);
}

static uint32_t largest_scratch(const ev_subsystem *subsystem, uint32_t largest) {
    for (uint16_t index = 0; index < subsystem->instance_count; index++) {
        uint32_t bytes = subsystem->instances[index].module->scratch_bytes;
        if (bytes > largest) largest = bytes;
    }
    return largest;
}

static void t_the_scratch_is_the_largest_need_of_any_module(ctest_t *test) {
    uint32_t largest = 0;
    for (uint16_t index = 0; index < money_system.subsystem_count; index++) {
        largest = largest_scratch(&money_system.subsystems[index], largest);
    }
    CHECK_EQ_U64(test, largest, MONEY_SCRATCH_BYTES);
    CHECK_EQ_U64(test, ask_lines_module.scratch_bytes, 285040);
}

CTEST_SUITE("money_budget",
            {"the_state_sizes_of_the_shared_modules_are_pinned", t_the_state_sizes_of_the_shared_modules_are_pinned},
            {"the_state_sizes_of_the_domain_modules_are_pinned", t_the_state_sizes_of_the_domain_modules_are_pinned},
            {"the_generic_instances_are_sized_by_their_modules", t_the_generic_instances_are_sized_by_their_modules},
            {"the_state_of_all_instances_adds_up", t_the_state_of_all_instances_adds_up},
            {"no_two_instances_share_a_state_object", t_no_two_instances_share_a_state_object},
            {"the_inputs_are_the_ticks_of_the_five_subsystems", t_the_inputs_are_the_ticks_of_the_five_subsystems},
            {"the_outlets_are_the_wakes_of_the_five_subsystems", t_the_outlets_are_the_wakes_of_the_five_subsystems},
            {"the_budgets_are_measured_not_4_8s", t_the_budgets_are_measured_not_4_8s},
            {"the_scratch_is_the_largest_need_of_any_module", t_the_scratch_is_the_largest_need_of_any_module})
