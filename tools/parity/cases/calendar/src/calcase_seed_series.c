#include "tools/parity/cases/calendar/calcase_seed_facts.h"
#include "tools/parity/cases/calendar/calcase_seed_worlds.h"

static void catalog(void) {
    seed_begin(0xE1, 0x5E);
    seed_brand(1, "Party Hall", "https://events.example/e/");
    seed_series_put(3, "Workshop Example");
    seed_series_put(1, "Monthly Example");
    seed_series_put(2, "Monthly Example");
    seed_series_put(5, "");
    seed_series_put(6, "Tab\tName");
    seed_series_put(7, "Removed Example");
}

void seed_world_series(void) {
    seed_event draft = {4, SEED_DEC_04_2200 + 2 * SEED_DAY, SEED_DEC_05_0600 + 2 * SEED_DAY, 1, 0, SEED_STATUS_DRAFT, 1, 0};
    catalog();
    seed_event_published(1, SEED_DEC_04_2200, SEED_DEC_05_0600, "First");
    seed_in_series(1, 1);
    seed_event_published(2, SEED_DEC_04_2200 + SEED_DAY, SEED_DEC_05_0600 + SEED_DAY, "Second");
    seed_in_series(2, 1);
    seed_event_put(&draft, NULL, NULL);
    seed_in_series(4, 1);
    seed_event_published(5, SEED_DEC_04_2200, SEED_DEC_05_0600, "Third");
    seed_in_series(5, 3);
    seed_series_removed(7);
}
