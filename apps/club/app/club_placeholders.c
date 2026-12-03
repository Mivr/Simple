#include "apps/club/app/club_app.h"
#include "lib/mod/clock/catalog/clock_catalog.h"

enum { PLACEHOLDER_STEP_BYTES = 4096 };

static const ev_catalog *const placeholder_libraries[] = {&clock_library};
static const ev_entry *const placeholder_entries[] = {&clock_tick_entry};
static const ev_catalog placeholder_catalogs[1] = {{.name = "placeholder.idle", .scope = 1,
                                               .entries = placeholder_entries, .entry_count = 1,
                                               .libraries = placeholder_libraries, .library_count = 1}};
static const ev_subsystem placeholder_subsystems[] = {{.name = "idle", .catalog = &placeholder_catalogs[0]}};

const ev_system club_money_placeholder = {.name = "money", .subsystems = placeholder_subsystems,
                                          .subsystem_count = 1, .step_bytes = PLACEHOLDER_STEP_BYTES};
const ev_system club_outside_placeholder = {.name = "outside", .subsystems = placeholder_subsystems,
                                            .subsystem_count = 1, .step_bytes = PLACEHOLDER_STEP_BYTES};
