#include "tools/parity/cases/calendar/calcase_seed_facts.h"
#include "tools/parity/cases/calendar/calcase_seed_worlds.h"

static void catalog(void) {
    seed_begin(0xE1, 0x5E);
    seed_brand(1, "Party Hall", "https://events.example/e/");
    seed_series_put(3, "Workshop Example");
}

void seed_world_bad_name(void) {
    static const char bad[] = "Bad \xC3\x28";
    catalog();
    seed_series_put(1, "Monthly Example");
    seed_event_published(1, SEED_DEC_04_2200, SEED_DEC_05_0600, "Example Night");
    seed_in_series(1, 1);
    seed_event_published(2, SEED_DEC_05_2300, SEED_DEC_06_0700, "Second Example");
    seed_event_bytes(2, bad, sizeof bad - 1u);
}

void seed_world_bad_series(void) {
    static const char bad[] = "W\xE2\x82";
    catalog();
    seed_series_bytes(1, bad, sizeof bad - 1u);
    seed_event_published(1, SEED_DEC_04_2200, SEED_DEC_05_0600, "Example Night");
    seed_in_series(1, 1);
    seed_event_published(5, SEED_DEC_05_2300, SEED_DEC_06_0700, "Third Example");
    seed_in_series(5, 3);
}

void seed_world_conformance(void) {
    seed_event event = {0xc0f0e001u, 1831579200, 1831608000, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
    seed_begin(0, 0);
    seed_brand(1, "Testclub", "https://club.example.com/e/");
    seed_series_put(0xc0f05e51u, "Conformance Series");
    seed_event_put(&event, "Conformance Night", "conformance-night");
    seed_in_series(0xc0f0e001u, 0xc0f05e51u);
}
