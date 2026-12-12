#include "apps/demo/root/demo_root.h"

#include "apps/demo/app/demo_app.h"
#include "lib/drv/clock/drvclock.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"

const root_config demo_root_config = {
    .host = &demo_served_host,
    .program = "demo",
    .bindings = demo_served_bindings,
    .check = demo_served_check,
    .check_context = NULL,
    .binding_count = DEMO_SERVED_BINDINGS,
    .front = DEMO_SERVED_FRONT,
    .issuer_kind = MCP_SIGNIN_ISSUER,
    .keys_selector = "signin.keys",
    .endpoints_selector = "endpoints.table",
    .pace_selector = "signin.pace",
    .clock_mode = DRVCLOCK_ASKED,
};
