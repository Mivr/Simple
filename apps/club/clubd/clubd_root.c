#include "apps/club/clubd/clubd_root.h"

#include "apps/club/app/club_app.h"
#include "apps/club/venue/club_venue.h"
#include "lib/drv/clock/drvclock.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

const root_config clubd_root_config = {
    .host = &club_host,
    .program = "clubd",
    .bindings = club_bindings,
    .check = club_check,
    .check_context = NULL,
    .binding_count = CLUB_BINDINGS,
    .front = CLUB_FRONT,
    .issuer_kind = MCP_SIGNIN_ISSUER,
    .keys_selector = "signin.keys",
    .endpoints_selector = "endpoints.table",
    .pace_selector = "signin.pace",
    .settings = club_settings,
    .setting_count = CLUB_SETTINGS,
    .clock_mode = DRVCLOCK_ASKED,
};
