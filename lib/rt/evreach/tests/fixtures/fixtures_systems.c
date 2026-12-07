#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreach/tests/fixtures/fixtures.h"

static _Alignas(8) unsigned char tally_counter_state[COUNTER_STATE_BYTES];
static _Alignas(8) unsigned char tally_roll_state[ROLL_LABEL_BYTES];
static _Alignas(8) unsigned char kiosk_desk_state[DESK_STATE_BYTES];
static _Alignas(8) unsigned char kiosk_roll_state[ROLL_LABEL_BYTES];
static _Alignas(8) unsigned char kiosk_copy_state[SMALL_STATE_BYTES];
static _Alignas(8) unsigned char depot_roster_state[SMALL_STATE_BYTES];
static _Alignas(8) unsigned char depot_roll_state[ROLL_LABEL_BYTES];
static _Alignas(8) unsigned char money_sales_state[SMALL_STATE_BYTES];
static _Alignas(8) unsigned char money_memo_state[MEMO_STATE_BYTES];
static _Alignas(8) unsigned char bank_teller_state[SMALL_STATE_BYTES];
static _Alignas(8) unsigned char bank_memo_state[MEMO_STATE_BYTES];
static _Alignas(8) unsigned char money_totals_state[SMALL_STATE_BYTES];

const ev_instance kiosk_copy_instance = {.module = &kiosk_copy_module, .state = kiosk_copy_state,
                                         .state_bytes = SMALL_STATE_BYTES};

static const ev_instance tally_counts_instances[] = {
    {.module = &evreach_counter_module, .state = tally_counter_state, .state_bytes = COUNTER_STATE_BYTES},
    {.module = &evreach_roll_module, .state = tally_roll_state, .state_bytes = ROLL_LABEL_BYTES},
};

static const ev_subsystem tally_subsystems[] = {
    {.name = "counts", .catalog = &evreach_counts_catalog, .instances = tally_counts_instances, .instance_count = 2},
};

const ev_system evreach_tally_system = {.name = "tally", .subsystems = tally_subsystems, .subsystem_count = 1,
                                .step_bytes = 1024};

static const ev_instance kiosk_desk_instances[] = {
    {.module = &evreach_desk_module, .state = kiosk_desk_state, .state_bytes = DESK_STATE_BYTES},
    {.module = &evreach_roll_module, .state = kiosk_roll_state, .state_bytes = ROLL_LABEL_BYTES},
};

static const ev_subsystem kiosk_subsystems[] = {
    {.name = "desk", .catalog = &evreach_desk_catalog, .instances = kiosk_desk_instances, .instance_count = 2},
};

static const ev_kind_ref kiosk_inputs[] = {{.kind = DESK_ASK, .entry = &evreach_desk_ask_entry}};

static const ev_kind_ref kiosk_outlets[] = {{.kind = DESK_ANSWER, .entry = &evreach_desk_answer_entry}};

const ev_system evreach_kiosk_system = {.name = "kiosk", .subsystems = kiosk_subsystems, .subsystem_count = 1,
                                .foreign = &evreach_kiosk_foreign_catalog, .inputs = kiosk_inputs, .input_count = 1,
                                .outlets = kiosk_outlets, .outlet_count = 1, .step_bytes = 1024,
                                .inbox_bytes = 8192, .inbox_inputs = 64};

static const ev_instance depot_stock_instances[] = {
    {.module = &stock_roster_module, .state = depot_roster_state, .state_bytes = SMALL_STATE_BYTES},
    {.module = &evreach_roll_module, .state = depot_roll_state, .state_bytes = ROLL_LABEL_BYTES},
};

static const ev_subsystem depot_subsystems[] = {
    {.name = "stock", .catalog = &stock_catalog, .instances = depot_stock_instances, .instance_count = 2},
};

const ev_system depot_system = {.name = "depot", .subsystems = depot_subsystems, .subsystem_count = 1,
                                .step_bytes = 1024};

static const ev_system *const demo_systems[] = {&evreach_kiosk_system, &evreach_tally_system};

static const ev_route demo_routes[] = {
    {DEMO_KIOSK, FOREIGN_COUNTS_ADD, DEMO_TALLY, COUNTS_ADD, &evreach_counts_add_entry, false},
    {DEMO_TALLY, COUNTS_ADDED, DEMO_KIOSK, FOREIGN_COUNTS_ADDED, &evreach_counts_added_entry, false},
    {DEMO_TALLY, COUNTS_REFUSED, DEMO_KIOSK, FOREIGN_COUNTS_REFUSED, &evreach_counts_refused_entry, false},
    {DEMO_TALLY, COUNTS_ROLL_PRESENT, DEMO_KIOSK, DESK_ROLL_PRESENT, &evreach_roll_present_entry, false},
};

const ev_application evreach_demo_application = {.name = "demo", .systems = demo_systems, .system_count = 2,
                                         .routes = demo_routes, .route_count = 4};

static const ev_system *const fleet_systems[] = {&evreach_kiosk_system, &evreach_tally_system, &depot_system};

static const ev_route fleet_routes[] = {
    {DEMO_KIOSK, FOREIGN_COUNTS_ADD, DEMO_TALLY, COUNTS_ADD, &evreach_counts_add_entry, false},
    {DEMO_TALLY, COUNTS_ADDED, DEMO_KIOSK, FOREIGN_COUNTS_ADDED, &evreach_counts_added_entry, false},
    {DEMO_TALLY, COUNTS_REFUSED, DEMO_KIOSK, FOREIGN_COUNTS_REFUSED, &evreach_counts_refused_entry, false},
    {DEMO_TALLY, COUNTS_ROLL_PRESENT, DEMO_KIOSK, DESK_ROLL_PRESENT, &evreach_roll_present_entry, false},
    {DEMO_TALLY, COUNTS_ROLL_PRESENT, FLEET_DEPOT, STOCK_ROLL_PRESENT, &evreach_roll_present_entry, true},
    {FLEET_DEPOT, STOCK_ROLL_PRESENT, DEMO_KIOSK, DESK_ROLL_PRESENT, &evreach_roll_present_entry, false},
};

const ev_application fleet_application = {.name = "fleet", .systems = fleet_systems, .system_count = 3,
                                          .routes = fleet_routes, .route_count = 6};

static const ev_instance money_money_instances[] = {
    {.module = &evreach_money_sales_module, .state = money_sales_state, .state_bytes = SMALL_STATE_BYTES},
    {.module = &roll_memo_module, .state = money_memo_state, .state_bytes = MEMO_STATE_BYTES},
};

static const ev_instance money_bank_instances[] = {
    {.module = &bank_teller_module, .state = bank_teller_state, .state_bytes = SMALL_STATE_BYTES},
    {.module = &roll_memo_module, .state = bank_memo_state, .state_bytes = MEMO_STATE_BYTES},
};

static const ev_subsystem money_subsystems[] = {
    {.name = "money", .catalog = &evreach_money_catalog, .instances = money_money_instances, .instance_count = 2},
    {.name = "bank", .catalog = &evreach_bank_catalog, .instances = money_bank_instances, .instance_count = 2},
};

static const ev_instance money_shared[] = {
    {.module = &money_totals_module, .state = money_totals_state, .state_bytes = SMALL_STATE_BYTES},
};

static const ev_kind_ref money_inputs[] = {
    {.kind = MONEY_SALE, .entry = &evreach_money_sale_entry},
    {.kind = BANK_PAID, .entry = &bank_paid_entry},
};

const ev_system evreach_money_system = {.name = "money", .subsystems = money_subsystems, .subsystem_count = 2,
                                .shared = money_shared, .shared_count = 1, .inputs = money_inputs, .input_count = 2,
                                .step_bytes = 1024, .inbox_bytes = 4096, .inbox_inputs = 16};

static const ev_system *const ledger_systems[] = {&evreach_money_system};

const ev_application ledger_application = {.name = "ledger", .systems = ledger_systems, .system_count = 1};
