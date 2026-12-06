#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/calendar/calcase_cases.h"
#include "tools/parity/cases/calendar/calcase_seed_facts.h"
#include "tools/parity/cases/calendar/calcase_seed_worlds.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

typedef struct world_row {
    calcase_seed seed;
    void (*build)(void);
} world_row;

static const world_row worlds[] = {
    {CALCASE_SEED_NIGHTS, seed_world_nights},
    {CALCASE_SEED_UPCOMING, seed_world_upcoming},
    {CALCASE_SEED_SERIES, seed_world_series},
    {CALCASE_SEED_PAGES, seed_world_pages},
    {CALCASE_SEED_BAD_NAME, seed_world_bad_name},
    {CALCASE_SEED_BAD_SERIES, seed_world_bad_series},
    {CALCASE_SEED_CONFORMANCE, seed_world_conformance},
};

static bool world_log(calcase_seed seed, core_str_t *log) {
    size_t bytes = 0;
    for (size_t index = 0; index < sizeof worlds / sizeof worlds[0]; index++) {
        if (worlds[index].seed == seed) {
            worlds[index].build();
            *log = (core_str_t){(const char *)seed_image_of(&bytes), bytes};
            return true;
        }
    }
    return false;
}

bool calcase_seed_log(calcase_seed seed, core_str_t *log) {
    if (seed == CALCASE_SEED_TYPICAL) {
        *log = (core_str_t){(const char *)golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * CALCASE_SEED_RECORDS};
        return true;
    }
    return world_log(seed, log);
}
