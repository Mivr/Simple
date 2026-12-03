#include <stddef.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "tools/convert/venue/tests/venue_fuzz_app.h"

enum { FUZZ_STEP_BYTES = 4096, STAFF_STEP_BYTES = 16384 };

static const ev_subsystem fuzz_subsystems[] = {
    {.name = "calendar", .catalog = &calendar_catalog},
    {.name = "people", .catalog = &people_catalog},
    {.name = "reservations", .catalog = &reservations_catalog},
};

static const ev_system fuzz_venue = {.name = "venue", .subsystems = fuzz_subsystems,
                                     .subsystem_count = sizeof fuzz_subsystems / sizeof fuzz_subsystems[0],
                                     .step_bytes = FUZZ_STEP_BYTES};

static const ev_catalog *const idle_libraries[] = {&clock_library};
static const ev_entry *const idle_entries[] = {&clock_tick_entry};
static const ev_catalog idle_calendar = {.name = "idle.calendar", .scope = CALENDAR_SCOPE, .entries = idle_entries,
                                         .entry_count = 1, .libraries = idle_libraries, .library_count = 1};
static const ev_catalog idle_reservations = {.name = "idle.reservations", .scope = RESERVATIONS_SCOPE,
                                             .entries = idle_entries, .entry_count = 1, .libraries = idle_libraries,
                                             .library_count = 1};

static const ev_subsystem staff_subsystems[] = {
    {.name = "calendar", .catalog = &idle_calendar},
    {.name = "people", .catalog = &people_catalog},
    {.name = "reservations", .catalog = &idle_reservations},
    {.name = "staff", .catalog = &staff_catalog},
    {.name = "feedback", .catalog = &feedback_catalog},
};

static const ev_system staff_venue = {.name = "venue", .subsystems = staff_subsystems,
                                      .subsystem_count = sizeof staff_subsystems / sizeof staff_subsystems[0],
                                      .step_bytes = STAFF_STEP_BYTES};

static const ev_system *const fuzz_systems[] = {&fuzz_venue};
static const ev_system *const staff_systems[] = {&staff_venue};

const ev_application venue_fuzz_app = {.name = "venue_fuzz", .systems = fuzz_systems, .system_count = 1};

const ev_application venue_staff_app = {.name = "venue_staff", .systems = staff_systems, .system_count = 1};
