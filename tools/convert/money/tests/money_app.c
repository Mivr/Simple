#include <stddef.h>

#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "tools/convert/money/tests/money_app.h"

enum { STEP_BYTES = 16384 };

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
    {.name = "pos", .catalog = &pos_catalog},
    {.name = "bank", .catalog = &bank_catalog},
    {.name = "books", .catalog = &books_catalog},
    {.name = "invoices", .catalog = &invoices_catalog},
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
