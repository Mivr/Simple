#include <stddef.h>

#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "tools/convert/front/tests/front_fuzz_app.h"

enum { FUZZ_STEP_BYTES = 4096 };

static const ev_subsystem fuzz_subsystems[] = {
    {.name = "mcp", .catalog = &mcp_catalog},
    {.name = "notify", .catalog = &notify_catalog},
};

static const ev_system fuzz_front = {.name = "front", .subsystems = fuzz_subsystems,
                                     .subsystem_count = sizeof fuzz_subsystems / sizeof fuzz_subsystems[0],
                                     .step_bytes = FUZZ_STEP_BYTES};

static const ev_system *const fuzz_systems[] = {&fuzz_front};

const ev_application front_fuzz_app = {.name = "front_fuzz", .systems = fuzz_systems, .system_count = 1};
