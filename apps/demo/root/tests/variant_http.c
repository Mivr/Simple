#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/root/demo_root.h"
#include "apps/demo/root/tests/variant.h"
#include "lib/mod/http/http.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_front/system/front_system.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_tally/system/tally_system.h"

enum { VARIANT_HTTP_INSTANCE = 0 };

static ev_handler variant_handlers[2];
static ev_module variant_http;
static ev_instance variant_instances[FRONT_INSTANCES];
static ev_subsystem variant_subsystem;
static ev_system variant_system;
static const ev_system *variant_systems[3];
static ev_application variant_application;
static evhost_config variant_host;
static root_config variant_config;

static void refuse_with_an_undeclared_kind(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    io_line stray = {.bytes = 0, .stream = IO_STREAM_ERROR};
    unsigned char *place;
    (void)view;
    (void)head;
    (void)payload;
    place = ev_reserve(out, MCP_IO_LINE, sizeof stray);
    if (place == NULL) return;
    memcpy(place, &stray, sizeof stray);
    ev_commit(out);
}

static void system_init(void) {
    const ev_subsystem *serving = &demo_front_system.subsystems[0];
    memcpy(variant_handlers, http_module.handlers, sizeof variant_handlers);
    for (uint16_t index = 0; index < http_module.handler_count && index < 2; index++) {
        if (variant_handlers[index].entry == &http_refused_entry) variant_handlers[index].handle = refuse_with_an_undeclared_kind;
    }
    variant_http = http_module;
    variant_http.handlers = variant_handlers;
    memcpy(variant_instances, serving->instances, sizeof variant_instances);
    variant_instances[VARIANT_HTTP_INSTANCE].module = &variant_http;
    variant_subsystem = *serving;
    variant_subsystem.instances = variant_instances;
    variant_system = demo_front_system;
    variant_system.subsystems = &variant_subsystem;
}

const root_config *variant_refusing_front_root(void) {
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
