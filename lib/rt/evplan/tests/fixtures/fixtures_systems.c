#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/tests/fixtures/fixtures.h"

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

const ev_instance evplan_kiosk_copy_instance = {.module = &evplan_kiosk_copy_module, .state = kiosk_copy_state,
                                         .state_bytes = SMALL_STATE_BYTES};

static const ev_instance tally_counts_instances[] = {
    {.module = &evplan_counter_module, .state = tally_counter_state, .state_bytes = COUNTER_STATE_BYTES},
    {.module = &evplan_roll_module, .state = tally_roll_state, .state_bytes = ROLL_LABEL_BYTES},
};

static const ev_subsystem tally_subsystems[] = {
    {.name = "counts", .catalog = &evplan_counts_catalog, .instances = tally_counts_instances, .instance_count = 2},
};

const ev_system evplan_tally_system = {.name = "tally", .subsystems = tally_subsystems, .subsystem_count = 1,
                                .step_bytes = 1024};

static const ev_instance kiosk_desk_instances[] = {
    {.module = &evplan_desk_module, .state = kiosk_desk_state, .state_bytes = DESK_STATE_BYTES},
    {.module = &evplan_roll_module, .state = kiosk_roll_state, .state_bytes = ROLL_LABEL_BYTES},
};

static const ev_subsystem kiosk_subsystems[] = {
    {.name = "desk", .catalog = &evplan_desk_catalog, .instances = kiosk_desk_instances, .instance_count = 2},
};

static const ev_kind_ref kiosk_inputs[] = {{.kind = DESK_ASK, .entry = &evplan_desk_ask_entry}};

static const ev_kind_ref kiosk_outlets[] = {{.kind = DESK_ANSWER, .entry = &evplan_desk_answer_entry}};

const ev_system evplan_kiosk_system = {.name = "kiosk", .subsystems = kiosk_subsystems, .subsystem_count = 1,
                                .foreign = &evplan_kiosk_foreign_catalog, .inputs = kiosk_inputs, .input_count = 1,
                                .outlets = kiosk_outlets, .outlet_count = 1, .step_bytes = 1024,
                                .inbox_bytes = 8192, .inbox_inputs = 64};

static const ev_instance depot_stock_instances[] = {
    {.module = &evplan_stock_roster_module, .state = depot_roster_state, .state_bytes = SMALL_STATE_BYTES},
    {.module = &evplan_roll_module, .state = depot_roll_state, .state_bytes = ROLL_LABEL_BYTES},
};

static const ev_subsystem depot_subsystems[] = {
    {.name = "stock", .catalog = &evplan_stock_catalog, .instances = depot_stock_instances, .instance_count = 2},
};

const ev_system evplan_depot_system = {.name = "depot", .subsystems = depot_subsystems, .subsystem_count = 1,
                                .step_bytes = 1024};

static const ev_system *const demo_systems[] = {&evplan_kiosk_system, &evplan_tally_system};

static const ev_route demo_routes[] = {
    {DEMO_KIOSK, FOREIGN_COUNTS_ADD, DEMO_TALLY, COUNTS_ADD, &evplan_counts_add_entry, false},
    {DEMO_TALLY, COUNTS_ADDED, DEMO_KIOSK, FOREIGN_COUNTS_ADDED, &evplan_counts_added_entry, false},
    {DEMO_TALLY, COUNTS_REFUSED, DEMO_KIOSK, FOREIGN_COUNTS_REFUSED, &evplan_counts_refused_entry, false},
    {DEMO_TALLY, COUNTS_ROLL_PRESENT, DEMO_KIOSK, DESK_ROLL_PRESENT, &evplan_roll_present_entry, false},
};

const ev_application evplan_demo_application = {.name = "demo", .systems = demo_systems, .system_count = 2,
                                         .routes = demo_routes, .route_count = 4};

static const ev_system *const fleet_systems[] = {&evplan_kiosk_system, &evplan_tally_system, &evplan_depot_system};

static const ev_route fleet_routes[] = {
    {DEMO_KIOSK, FOREIGN_COUNTS_ADD, DEMO_TALLY, COUNTS_ADD, &evplan_counts_add_entry, false},
    {DEMO_TALLY, COUNTS_ADDED, DEMO_KIOSK, FOREIGN_COUNTS_ADDED, &evplan_counts_added_entry, false},
    {DEMO_TALLY, COUNTS_REFUSED, DEMO_KIOSK, FOREIGN_COUNTS_REFUSED, &evplan_counts_refused_entry, false},
    {DEMO_TALLY, COUNTS_ROLL_PRESENT, DEMO_KIOSK, DESK_ROLL_PRESENT, &evplan_roll_present_entry, false},
    {DEMO_TALLY, COUNTS_ROLL_PRESENT, FLEET_DEPOT, STOCK_ROLL_PRESENT, &evplan_roll_present_entry, true},
    {FLEET_DEPOT, STOCK_ROLL_PRESENT, DEMO_KIOSK, DESK_ROLL_PRESENT, &evplan_roll_present_entry, false},
};

const ev_application evplan_fleet_application = {.name = "fleet", .systems = fleet_systems, .system_count = 3,
                                          .routes = fleet_routes, .route_count = 6};

static const ev_instance money_money_instances[] = {
    {.module = &evplan_money_sales_module, .state = money_sales_state, .state_bytes = SMALL_STATE_BYTES},
    {.module = &evplan_roll_memo_module, .state = money_memo_state, .state_bytes = MEMO_STATE_BYTES},
};

static const ev_instance money_bank_instances[] = {
    {.module = &evplan_bank_teller_module, .state = bank_teller_state, .state_bytes = SMALL_STATE_BYTES},
    {.module = &evplan_roll_memo_module, .state = bank_memo_state, .state_bytes = MEMO_STATE_BYTES},
};

static const ev_subsystem money_subsystems[] = {
    {.name = "money", .catalog = &evplan_money_catalog, .instances = money_money_instances, .instance_count = 2},
    {.name = "bank", .catalog = &evplan_bank_catalog, .instances = money_bank_instances, .instance_count = 2},
};

static const ev_instance money_shared[] = {
    {.module = &evplan_money_totals_module, .state = money_totals_state, .state_bytes = SMALL_STATE_BYTES},
};

static const ev_kind_ref money_inputs[] = {
    {.kind = MONEY_SALE, .entry = &evplan_money_sale_entry},
    {.kind = BANK_PAID, .entry = &evplan_bank_paid_entry},
};

const ev_system evplan_money_system = {.name = "money", .subsystems = money_subsystems, .subsystem_count = 2,
                                .shared = money_shared, .shared_count = 1, .inputs = money_inputs, .input_count = 2,
                                .step_bytes = 1024, .inbox_bytes = 4096, .inbox_inputs = 16};

static const ev_system *const ledger_systems[] = {&evplan_money_system};

const ev_application evplan_ledger_application = {.name = "ledger", .systems = ledger_systems, .system_count = 1};

static _Alignas(8) unsigned char wide_sales_state[SMALL_STATE_BYTES];
static _Alignas(8) unsigned char wide_money_memo_state[MEMO_STATE_BYTES];
static _Alignas(8) unsigned char wide_roster_state[SMALL_STATE_BYTES];
static _Alignas(8) unsigned char wide_teller_state[SMALL_STATE_BYTES];
static _Alignas(8) unsigned char wide_bank_memo_state[MEMO_STATE_BYTES];
static _Alignas(8) unsigned char wide_totals_state[SMALL_STATE_BYTES];

const unsigned char wide_sales_initial[SMALL_STATE_BYTES] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

static const ev_bind roster_binds[] = {{.slot = 0, .kind = MONEY_ROLL_PRESENT}, {.slot = 0, .kind = BANK_ROLL_PRESENT}};

static const ev_bind relay_binds[] = {{.slot = 0, .kind = BANK_STUB}, {.slot = 0, .kind = BANK_SLIP}};

static const ev_instance wide_money_instances[] = {
    {.module = &evplan_money_sales_module, .state = wide_sales_state, .initial = wide_sales_initial,
     .state_bytes = SMALL_STATE_BYTES},
    {.module = &evplan_roll_memo_module, .state = wide_money_memo_state, .state_bytes = MEMO_STATE_BYTES},
    {.module = &money_roster_module, .state = wide_roster_state, .state_bytes = SMALL_STATE_BYTES,
     .binds = roster_binds, .bind_count = 2},
};

static const ev_instance wide_bank_instances[] = {
    {.module = &evplan_bank_teller_module, .state = wide_teller_state, .state_bytes = SMALL_STATE_BYTES},
    {.module = &evplan_roll_memo_module, .state = wide_bank_memo_state, .state_bytes = MEMO_STATE_BYTES},
    {.module = &bank_relay_module, .binds = relay_binds, .bind_count = 2},
};

static const ev_subsystem wide_subsystems[] = {
    {.name = "money", .catalog = &evplan_money_catalog, .instances = wide_money_instances, .instance_count = 3},
    {.name = "bank", .catalog = &evplan_bank_catalog, .instances = wide_bank_instances, .instance_count = 3},
};

static const ev_instance wide_shared[] = {
    {.module = &evplan_money_totals_module, .state = wide_totals_state, .state_bytes = SMALL_STATE_BYTES},
};

static const ev_system wide_money_system = {.name = "money", .subsystems = wide_subsystems, .subsystem_count = 2,
                                            .shared = wide_shared, .shared_count = 1, .inputs = money_inputs,
                                            .input_count = 2, .step_bytes = 1024, .inbox_bytes = 4096,
                                            .inbox_inputs = 16};

static const ev_system *const wide_systems[] = {&wide_money_system};

const ev_application evplan_wide_application = {.name = "wide", .systems = wide_systems, .system_count = 1};

static const ev_instance chain_instances[] = {{.module = &evplan_chain_relay_module}};

static const ev_subsystem chain_subsystems[] = {
    {.name = "link", .catalog = &evplan_chain_catalog, .instances = chain_instances, .instance_count = 1},
};

static const ev_kind_ref chain_inputs[] = {{.kind = CHAIN_FIRST, .entry = &chain_entries[0]}};

static const ev_kind_ref chain_outlets[] = {{.kind = CHAIN_FIRST + CHAIN_KINDS - 1, .entry = &chain_entries[8]}};

static const ev_system chain_system = {.name = "chain", .subsystems = chain_subsystems, .subsystem_count = 1,
                                       .inputs = chain_inputs, .input_count = 1, .outlets = chain_outlets,
                                       .outlet_count = 1, .step_bytes = EV_MAX_STEP_BYTES, .inbox_bytes = 131072,
                                       .inbox_inputs = 2};

static const ev_system *const chain_systems[] = {&chain_system};

const ev_application chain_application = {.name = "chain", .systems = chain_systems, .system_count = 1};
