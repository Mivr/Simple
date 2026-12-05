#include <stddef.h>

#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "tools/convert/money/tests/money_app.h"

enum { STEP_BYTES = 16384, POS_FACT_ENTRIES = 35 };

static const ev_entry *const pos_entries[] = {
    &pos_put_item_entry, &pos_put_item_name_entry, &pos_put_group_entry, &pos_pull_complete_entry,
    &pos_put_category_entry, &pos_put_category_name_entry, &pos_categories_complete_entry, &pos_change_done_entry,
    &pos_change_refused_entry, &pos_category_done_entry, &pos_category_refused_entry, &pos_request_add_entry,
    &pos_request_change_entry, &pos_request_category_add_entry, &pos_request_category_change_entry,
    &pos_request_category_discard_entry, &pos_item_set_entry, &pos_item_named_entry, &pos_item_gone_entry,
    &pos_item_dropped_entry, &pos_group_set_entry, &pos_group_dropped_entry, &pos_change_set_entry,
    &pos_change_named_entry, &pos_change_applied_entry, &pos_change_failed_entry, &pos_rejected_entry,
    &pos_category_set_entry, &pos_category_gone_entry, &pos_category_change_set_entry, &pos_category_applied_entry,
    &pos_category_failed_entry, &pos_category_dropped_entry, &pos_answered_products_entry,
    &pos_answered_categories_entry};

_Static_assert(sizeof pos_entries / sizeof pos_entries[0] == POS_FACT_ENTRIES, "every pos entry before imported_call");

static const ev_catalog pos_without_call = {.name = "money.pos", .scope = POS_SCOPE, .entries = pos_entries,
                                            .entry_count = POS_FACT_ENTRIES};

static _Alignas(8) money_sales_shared_state sales_state;
static _Alignas(8) money_ledger_shared_state ledger_state;
static _Alignas(8) money_bank_state bank_state;

static const ev_instance money_shared[] = {
    {.module = &money_sales_shared_module, .state = &sales_state, .state_bytes = sizeof sales_state},
    {.module = &money_ledger_shared_module, .state = &ledger_state, .state_bytes = sizeof ledger_state},
    {.module = &money_bank_module, .state = &bank_state, .state_bytes = sizeof bank_state},
};

static const ev_subsystem money_subsystems[] = {
    {.name = "money", .catalog = &money_catalog},
    {.name = "pos", .catalog = &pos_without_call},
    {.name = "bank", .catalog = &bank_catalog},
};

static const ev_subsystem venue_subsystems[] = {
    {.name = "people", .catalog = &people_catalog},
};

static const ev_system venue_system = {.name = "venue", .subsystems = venue_subsystems, .subsystem_count = 1,
                                       .step_bytes = STEP_BYTES};

static const ev_system money_system = {.name = "money", .subsystems = money_subsystems,
                                       .subsystem_count = sizeof money_subsystems / sizeof money_subsystems[0],
                                       .shared = money_shared, .shared_count = sizeof money_shared / sizeof money_shared[0],
                                       .step_bytes = STEP_BYTES};

static const ev_system *const systems[] = {&venue_system, &money_system};

const ev_application money_test_app = {.name = "money_convert", .systems = systems, .system_count = 2};

static const ev_subsystem real_subsystems[] = {
    {.name = "money", .catalog = &money_catalog},
    {.name = "pos", .catalog = &pos_catalog},
    {.name = "bank", .catalog = &bank_catalog},
};

static const ev_system real_system = {.name = "money", .subsystems = real_subsystems,
                                      .subsystem_count = sizeof real_subsystems / sizeof real_subsystems[0],
                                      .shared = money_shared, .shared_count = sizeof money_shared / sizeof money_shared[0],
                                      .step_bytes = STEP_BYTES};

static const ev_system *const real_systems[] = {&venue_system, &real_system};

const ev_application money_real_pos_app = {.name = "money_real_pos", .systems = real_systems, .system_count = 2};
