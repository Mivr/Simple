#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/money/bank/bank_ask/bank_ask.h"
#include "systems/money/bank/cardpay/cardpay.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/bank/view_card/view_card.h"
#include "systems/money/bank/view_requests/view_requests.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/books/ask_close/ask_close.h"
#include "systems/money/books/ask_lines/ask_lines.h"
#include "systems/money/books/ask_match/ask_match.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthchange/monthchange.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/planner/planner.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/books/rules/rules.h"
#include "systems/money/books/view_devices/view_devices.h"
#include "systems/money/books/view_export/view_export.h"
#include "systems/money/books/view_lines/view_lines.h"
#include "systems/money/books/view_match/view_match.h"
#include "systems/money/books/view_pnl/view_pnl.h"
#include "systems/money/books/view_status/view_status.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/invoices/invoices.h"
#include "systems/money/invoices/invoices_ask/invoices_ask.h"
#include "systems/money/invoices/view_files/view_files.h"
#include "systems/money/invoices/view_list/view_list.h"
#include "systems/money/invoices/watch/watch.h"
#include "systems/money/money/ask_cash/ask_cash.h"
#include "systems/money/money/ask_money/ask_money.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/forecast/forecast.h"
#include "systems/money/money/ledger/ledger.h"
#include "systems/money/money/sales/sales.h"
#include "systems/money/money/view_cash_books/view_cash_books.h"
#include "systems/money/money/view_cash_write/view_cash_write.h"
#include "systems/money/money/view_money/view_money.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/changes/changes.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/pos/pos_ask/pos_ask.h"
#include "systems/money/pos/view_categories/view_categories.h"
#include "systems/money/pos/view_products/view_products.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"
#include "systems/money/system/money_system.h"

enum { PAYREQ_SALES_BINDS = 5 };

static uint64_t binds_of(const ev_module *module) {
    if (module == &payreq_module) return PAYREQ_SALES_BINDS;
    if (module == &watch_module) return WATCH_BIND_COUNT;
    if (module == &monthchange_module) return MONTHCHANGE_BIND_COUNT;
    return module == &monthcheck_module ? MONTHCHECK_BIND_COUNT : 0u;
}

static const ev_module *const money_order[] = {&sales_module, &forecast_module, &ledger_module, &ask_money_module,
                                               &ask_cash_module, &view_money_module, &view_cash_books_module,
                                               &view_cash_write_module, &declare_module, &call_2_module};

static const ev_module *const pos_order[] = {&items_module, &changes_module, &pos_ask_module, &view_products_module,
                                             &view_categories_module, &declare_module, &call_2_module};

static const ev_module *const bank_order[] = {&cardpay_module, &wallet_module, &payreq_module, &bank_ask_module,
                                              &view_card_module, &view_requests_module, &declare_module, &call_2_module};

static const ev_module *const invoices_order[] = {&invoices_module, &watch_module, &invoices_ask_module,
                                                  &view_list_module, &view_files_module, &declare_module, &call_2_module};

static const ev_module *const books_order[] = {
    &bankbook_module, &recon_module, &fiscal_module, &monthend_module, &monthcheck_module, &monthchange_module, &rules_module,
    &planner_module, &ask_lines_module, &ask_match_module, &ask_close_module, &view_lines_module, &view_match_module,
    &view_status_module, &view_pnl_module, &view_devices_module, &view_export_module, &declare_module, &call_2_module};

static void check_instances(ctest_t *test, const ev_subsystem *subsystem, const ev_module *const *order, uint16_t count) {
    CHECK_EQ_U64(test, subsystem->instance_count, count);
    for (uint16_t index = 0; index < subsystem->instance_count && index < count; index++) {
        const ev_instance *instance = &subsystem->instances[index];
        CHECK(test, instance->module == order[index]);
        CHECK_EQ_U64(test, instance->state_bytes, instance->module->state_bytes);
        CHECK_EQ_U64(test, instance->state != NULL, instance->state_bytes != 0);
        CHECK_EQ_U64(test, instance->bind_count, binds_of(instance->module));
    }
}

static void t_the_system_has_five_subsystems_in_slot_order(ctest_t *test) {
    const ev_catalog *const catalogs[] = {&money_catalog, &pos_catalog, &bank_catalog, &invoices_catalog, &books_catalog};
    const char *const names[] = {"money", "pos", "bank", "invoices", "books"};
    CHECK_EQ_STR(test, money_system.name, "money");
    CHECK_EQ_U64(test, money_system.subsystem_count, 5);
    for (uint16_t index = 0; index < money_system.subsystem_count && index < 5; index++) {
        CHECK_EQ_STR(test, money_system.subsystems[index].name, names[index]);
        CHECK(test, money_system.subsystems[index].catalog == catalogs[index]);
        CHECK_EQ_U64(test, money_system.subsystems[index].catalog->scope, index + 1u);
    }
}

static void t_the_slots_are_the_positions_of_the_subsystems(ctest_t *test) {
    CHECK_EQ_U64(test, MONEY_SYSTEM_NUMBER, 2);
    CHECK_EQ_U64(test, MONEY_MONEY_SLOT, 1);
    CHECK_EQ_U64(test, MONEY_POS_SLOT, 2);
    CHECK_EQ_U64(test, MONEY_BANK_SLOT, 3);
    CHECK_EQ_U64(test, MONEY_INVOICES_SLOT, 4);
    CHECK_EQ_U64(test, MONEY_BOOKS_SLOT, 5);
    CHECK(test, money_system.foreign == &money_foreign);
}

static void t_the_money_instances_are_in_order(ctest_t *test) {
    check_instances(test, &money_system.subsystems[0], money_order, MONEY_MONEY_INSTANCES);
}

static void t_the_pos_instances_are_in_order(ctest_t *test) {
    check_instances(test, &money_system.subsystems[1], pos_order, MONEY_POS_INSTANCES);
}

static void t_the_bank_instances_are_in_order(ctest_t *test) {
    check_instances(test, &money_system.subsystems[2], bank_order, MONEY_BANK_INSTANCES);
}

static void t_the_invoices_instances_are_in_order(ctest_t *test) {
    check_instances(test, &money_system.subsystems[3], invoices_order, MONEY_INVOICES_INSTANCES);
}

static void t_the_books_instances_are_in_order(ctest_t *test) {
    check_instances(test, &money_system.subsystems[4], books_order, MONEY_BOOKS_INSTANCES);
}

static void t_the_shared_instances_are_the_five_shared_modules(ctest_t *test) {
    const ev_module *const expected[] = {&money_sales_shared_module, &money_ledger_shared_module, &money_bank_module,
                                         &money_invoices_module, &money_venue_module};
    CHECK_EQ_U64(test, money_system.shared_count, MONEY_SHARED_INSTANCES);
    for (uint16_t index = 0; index < money_system.shared_count && index < 5; index++) {
        CHECK(test, money_system.shared[index].module == expected[index]);
        CHECK_EQ_U64(test, money_system.shared[index].state_bytes, money_system.shared[index].module->state_bytes);
        CHECK(test, money_system.shared[index].state != NULL);
        CHECK(test, money_system.shared[index].initial == NULL);
    }
}

CTEST_SUITE("money_instances",
            {"the_system_has_five_subsystems_in_slot_order", t_the_system_has_five_subsystems_in_slot_order},
            {"the_slots_are_the_positions_of_the_subsystems", t_the_slots_are_the_positions_of_the_subsystems},
            {"the_money_instances_are_in_order", t_the_money_instances_are_in_order},
            {"the_pos_instances_are_in_order", t_the_pos_instances_are_in_order},
            {"the_bank_instances_are_in_order", t_the_bank_instances_are_in_order},
            {"the_invoices_instances_are_in_order", t_the_invoices_instances_are_in_order},
            {"the_books_instances_are_in_order", t_the_books_instances_are_in_order},
            {"the_shared_instances_are_the_five_shared_modules", t_the_shared_instances_are_the_five_shared_modules})
