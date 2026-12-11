#include <stddef.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_group.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/http/http.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/money/system/money_system.h"
#include "systems/outside/system/outside_system.h"
#include "systems/venue/system/venue_system.h"

enum {
    CLUB_GROUP_BYTES = 4194304,
    CLUB_WINDOW_BYTES = 73728,
    CLUB_BLOCK_BYTES = 4096,
    CLUB_WINDOWS = CLUB_SYSTEMS + 1,
    CLUB_INBOX_BYTES = VENUE_INBOX_BYTES + MONEY_INBOX_BYTES + OUTSIDE_INBOX_BYTES + 131072,
    CLUB_HOST_BYTES = CLUB_GROUP_BYTES + RAWFILE_COMMIT_BYTES + CLUB_WINDOWS * CLUB_WINDOW_BYTES + CLUB_INBOX_BYTES,
    CLUB_REPLAY_BYTES = 2 * (CLUB_GROUP_BYTES + RAWFILE_COMMIT_BYTES) + CLUB_WINDOWS * CLUB_WINDOW_BYTES,
    CLUB_MEMORY_BYTES = CLUB_HOST_BYTES > CLUB_REPLAY_BYTES ? CLUB_HOST_BYTES : CLUB_REPLAY_BYTES
};

typedef union club_scratch {
    mcpserve_scratch serve;
    reply_scratch reply;
    declare_scratch declare;
    signin_fetch_scratch fetch;
    signin_scratch signin;
    http_route_scratch route;
    unsigned char venue[VENUE_SCRATCH_BYTES];
    unsigned char money[MONEY_SCRATCH_BYTES];
    unsigned char outside[OUTSIDE_SCRATCH_BYTES];
} club_scratch;

static _Alignas(8) unsigned char club_memory[CLUB_MEMORY_BYTES];
static _Alignas(16) club_scratch club_room;
static _Alignas(8) evplan_kind club_kinds[CLUB_PLAN_KINDS];
static _Alignas(8) evplan_ref club_refs[CLUB_PLAN_REFS];
static _Alignas(8) evplan_instance club_instances[CLUB_PLAN_INSTANCES];
static const evhost_wait_kind club_waits[] = {{.system = CLUB_FRONT, .kind = MCP_HTTP_CLOSED}};

const evhost_config club_host = {
    .application = &club_application,
    .tables = {.kinds = club_kinds, .kind_cap = CLUB_PLAN_KINDS, .refs = club_refs, .ref_cap = CLUB_PLAN_REFS,
               .instances = club_instances, .instance_cap = CLUB_PLAN_INSTANCES},
    .memory = {.bytes = club_memory, .size = sizeof club_memory},
    .scratch = &club_room,
    .scratch_bytes = sizeof club_room,
    .group_bytes = CLUB_GROUP_BYTES,
    .window_bytes = CLUB_WINDOW_BYTES,
    .block_bytes = CLUB_BLOCK_BYTES,
    .group_steps = CLUB_GROUP_STEPS,
    .wait_kinds = club_waits,
    .wait_kind_count = 1,
    .links_in_group = true,
};
