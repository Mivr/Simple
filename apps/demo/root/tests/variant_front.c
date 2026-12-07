#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/root/demo_root.h"
#include "apps/demo/root/tests/variant.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/declare/declare.h"
#include "systems/demo_front/system/front_system.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_tally/system/tally_system.h"

enum { VARIANT_ROWS_INSTANCE = 5 };

const char VARIANT_FRONT_PATH[] = "/other";

static const declare_endpoint variant_endpoints[] = {
    {.path = VARIANT_FRONT_PATH, .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1, .order = 0},
};

static declare_state variant_rows;
static ev_instance variant_instances[FRONT_INSTANCES];
static ev_subsystem variant_subsystem;
static ev_system variant_system;
static const ev_system *variant_systems[3];
static ev_application variant_application;
static evhost_config variant_host;
static root_config variant_config;

static void system_init(void) {
    const ev_subsystem *serving = &demo_front_system.subsystems[0];
    memcpy(variant_instances, serving->instances, sizeof variant_instances);
    memcpy(&variant_rows, variant_instances[VARIANT_ROWS_INSTANCE].initial, sizeof variant_rows);
    variant_rows.table.endpoints = variant_endpoints;
    variant_instances[VARIANT_ROWS_INSTANCE].initial = &variant_rows;
    variant_subsystem = *serving;
    variant_subsystem.instances = variant_instances;
    variant_system = demo_front_system;
    variant_system.subsystems = &variant_subsystem;
}

const root_config *variant_front_root(void) {
    system_init();
    variant_systems[DEMO_SERVED_KIOSK] = &kiosk_system;
    variant_systems[DEMO_SERVED_TALLY] = &tally_served_system;
    variant_systems[DEMO_SERVED_FRONT] = &variant_system;
    variant_application = demo_served_application;
    variant_application.systems = variant_systems;
    variant_host = demo_served_host;
    variant_host.application = &variant_application;
    variant_config = demo_root_config;
    variant_config.host = &variant_host;
    return &variant_config;
}
