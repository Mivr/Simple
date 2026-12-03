#include <stddef.h>

#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "tools/convert/venue/tests/venue_fuzz_app.h"

enum { FUZZ_STEP_BYTES = 16384 };

static const ev_subsystem fuzz_subsystems[] = {
    {.name = "calendar", .catalog = &calendar_catalog},
    {.name = "people", .catalog = &people_catalog},
    {.name = "reservations", .catalog = &reservations_catalog},
    {.name = "staff", .catalog = &staff_catalog},
    {.name = "feedback", .catalog = &feedback_catalog},
};

static const ev_system fuzz_venue = {.name = "venue", .subsystems = fuzz_subsystems,
                                     .subsystem_count = sizeof fuzz_subsystems / sizeof fuzz_subsystems[0],
                                     .step_bytes = FUZZ_STEP_BYTES};

static const ev_system *const fuzz_systems[] = {&fuzz_venue};

const ev_application venue_fuzz_app = {.name = "venue_fuzz", .systems = fuzz_systems, .system_count = 1};
