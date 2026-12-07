#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/root/demo_root.h"
#include "apps/demo/root/tests/variant.h"
#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_front/system/front_system.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counts_ask/counts_ask.h"
#include "systems/demo_tally/counts/counts_ask/src/counts_ask_glue.h"
#include "systems/demo_tally/system/tally_system.h"

enum { VARIANT_ASK_INSTANCE = 4, VARIANT_TALLY_INSTANCES = 7 };

static const char REFUSING_ARGUMENT[] = "\"counter\":62";
static const char SILENT_ARGUMENT[] = "\"counter\":63";

static ev_handler variant_handler;
static ev_module variant_ask;
static ev_instance variant_instances[VARIANT_TALLY_INSTANCES];
static ev_subsystem variant_subsystem;
static ev_system variant_system;
static const ev_system *variant_systems[3];
static ev_application variant_application;
static evhost_config variant_host;
static root_config variant_config;

static bool names(const ev_head *head, const unsigned char *payload, const char *argument) {
    core_str_t tail = {(const char *)payload + sizeof(call_request), 0};
    if (head->len <= sizeof(call_request)) return false;
    tail.len = head->len - sizeof(call_request);
    return core_str_find(tail, core_str_from_cstr(argument)) != CORE_NPOS;
}

static void refuse_with_an_undeclared_kind(ev_out *out) {
    counts_add stray = {.ticket = 1, .counter = VARIANT_REFUSING_COUNTER, .amount = 1};
    unsigned char *place = ev_reserve(out, COUNTS_ADD, sizeof stray);
    if (place == NULL) return;
    memcpy(place, &stray, sizeof stray);
    ev_commit(out);
}

static void variant_on_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    if (names(head, payload, REFUSING_ARGUMENT)) {
        refuse_with_an_undeclared_kind(out);
        return;
    }
    if (names(head, payload, SILENT_ARGUMENT)) return;
    memcpy(&event, payload, sizeof event);
    counts_ask_on_call_asked(view, head, &event, out);
}

static void system_init(void) {
    const ev_subsystem *counts = &tally_served_system.subsystems[0];
    variant_handler = counts_ask_module.handlers[0];
    variant_handler.handle = variant_on_asked;
    variant_ask = counts_ask_module;
    variant_ask.handlers = &variant_handler;
    memcpy(variant_instances, counts->instances, sizeof variant_instances);
    variant_instances[VARIANT_ASK_INSTANCE].module = &variant_ask;
    variant_subsystem = *counts;
    variant_subsystem.instances = variant_instances;
    variant_system = tally_served_system;
    variant_system.subsystems = &variant_subsystem;
}

const root_config *variant_tally_root(void) {
    system_init();
    variant_systems[DEMO_SERVED_KIOSK] = &kiosk_system;
    variant_systems[DEMO_SERVED_TALLY] = &variant_system;
    variant_systems[DEMO_SERVED_FRONT] = &demo_front_system;
    variant_application = demo_served_application;
    variant_application.systems = variant_systems;
    variant_host = demo_served_host;
    variant_host.application = &variant_application;
    variant_config = demo_root_config;
    variant_config.host = &variant_host;
    return &variant_config;
}
