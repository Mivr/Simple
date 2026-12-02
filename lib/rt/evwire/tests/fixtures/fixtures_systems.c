#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evwire/tests/fixtures/fixtures.h"

static _Alignas(8) unsigned char tally_counter_state[COUNTER_STATE_BYTES];
static _Alignas(8) unsigned char tally_roll_state[ROLL_LABEL_BYTES];
static _Alignas(8) unsigned char kiosk_desk_state[DESK_STATE_BYTES];
static _Alignas(8) unsigned char kiosk_roll_state[ROLL_LABEL_BYTES];
static _Alignas(8) unsigned char money_sales_state[MONEY_STATE_BYTES];
static _Alignas(8) unsigned char money_roll_state[ROLL_LABEL_BYTES];
static _Alignas(8) unsigned char bank_roll_state[ROLL_LABEL_BYTES];
static _Alignas(8) unsigned char money_shared_state[MONEY_STATE_BYTES];
static const unsigned char roll_initial[ROLL_LABEL_BYTES] = {5};

static const ev_instance tally_counts_instances[] = {
    {.module = &counter_module, .state = tally_counter_state, .state_bytes = COUNTER_STATE_BYTES},
    {.module = &roll_module, .state = tally_roll_state, .initial = roll_initial, .state_bytes = ROLL_LABEL_BYTES},
};

static const ev_subsystem tally_subsystems[] = {
    {.name = "counts", .catalog = &counts_catalog, .instances = tally_counts_instances, .instance_count = 2},
};

const ev_system tally_system = {.name = "tally", .subsystems = tally_subsystems, .subsystem_count = 1,
                                .step_bytes = 1024};

static const ev_instance kiosk_desk_instances[] = {
    {.module = &desk_module, .state = kiosk_desk_state, .state_bytes = DESK_STATE_BYTES},
    {.module = &roll_module, .state = kiosk_roll_state, .initial = roll_initial, .state_bytes = ROLL_LABEL_BYTES},
};

static const ev_subsystem kiosk_subsystems[] = {
    {.name = "desk", .catalog = &desk_catalog, .instances = kiosk_desk_instances, .instance_count = 2},
};

static const ev_kind_ref kiosk_inputs[] = {{.kind = DESK_ASK, .entry = &desk_ask_entry}};

static const ev_kind_ref kiosk_outlets[] = {{.kind = DESK_ANSWER, .entry = &desk_answer_entry}};

const ev_system kiosk_system = {.name = "kiosk", .subsystems = kiosk_subsystems, .subsystem_count = 1,
                                .foreign = &kiosk_foreign_catalog, .inputs = kiosk_inputs, .input_count = 1,
                                .outlets = kiosk_outlets, .outlet_count = 1, .step_bytes = 1024,
                                .inbox_bytes = 8192, .inbox_inputs = 64};

static const ev_system *const demo_systems[] = {&kiosk_system, &tally_system};

static const ev_route demo_routes[] = {
    {DEMO_KIOSK, FOREIGN_COUNTS_ADD, DEMO_TALLY, COUNTS_ADD, &counts_add_entry, false},
    {DEMO_TALLY, COUNTS_ADDED, DEMO_KIOSK, FOREIGN_COUNTS_ADDED, &counts_added_entry, false},
    {DEMO_TALLY, COUNTS_REFUSED, DEMO_KIOSK, FOREIGN_COUNTS_REFUSED, &counts_refused_entry, false},
    {DEMO_TALLY, COUNTS_ROLL_PRESENT, DEMO_KIOSK, DESK_ROLL_PRESENT, &roll_present_entry, false},
};

const ev_application demo_application = {.name = "demo", .systems = demo_systems, .system_count = 2,
                                         .routes = demo_routes, .route_count = 4};

static const ev_instance money_money_instances[] = {
    {.module = &money_sales_module, .state = money_sales_state, .state_bytes = MONEY_STATE_BYTES},
    {.module = &roll_module, .state = money_roll_state, .state_bytes = ROLL_LABEL_BYTES},
};

static const ev_instance money_bank_instances[] = {
    {.module = &roll_module, .state = bank_roll_state, .state_bytes = ROLL_LABEL_BYTES},
};

static const ev_subsystem money_subsystems[] = {
    {.name = "money", .catalog = &money_catalog, .instances = money_money_instances, .instance_count = 2},
    {.name = "bank", .catalog = &bank_catalog, .instances = money_bank_instances, .instance_count = 1},
};

static const ev_instance money_shared[] = {
    {.module = &money_sales_book_module, .state = money_shared_state, .state_bytes = MONEY_STATE_BYTES},
};

const ev_system money_system = {.name = "money", .subsystems = money_subsystems, .subsystem_count = 2,
                                .shared = money_shared, .shared_count = 1, .step_bytes = 1024};

static const ev_system *const money_systems[] = {&money_system};

const ev_application money_application = {.name = "ledger", .systems = money_systems, .system_count = 1};
