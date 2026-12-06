#include <stdio.h>
#include <string.h>

#include "tools/parity/cases/calendar/calcase_seed_facts.h"
#include "tools/parity/cases/calendar/calcase_seed_worlds.h"

enum { SHORT_EVENTS = 101, LONG_EVENTS = 100, FEW_EVENTS = 3, DEC_04_2000 = 1796407200, LONG_NAME = 56, TEXT_ROOM = 64 };

static const char long_series[] = "Long Series Name Example Long Series Name Example Long S";

static void short_night(void) {
    for (uint32_t index = 0; index < SHORT_EVENTS; index++) {
        seed_event event = {index + 1, DEC_04_2000 + (int64_t)index * 60, SEED_DEC_05_0600, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
        seed_event_put(&event, "Short", NULL);
    }
}

static void few_night(void) {
    int64_t shift = 7 * SEED_DAY;
    for (uint32_t index = 0; index < FEW_EVENTS; index++) {
        seed_event event = {401 + index, DEC_04_2000 + shift + (int64_t)index * 60, SEED_DEC_05_0600 + shift, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
        seed_event_put(&event, "Short", NULL);
    }
}

static void long_night(void) {
    char name[TEXT_ROOM];
    int64_t shift = 14 * SEED_DAY;
    for (uint32_t index = 0; index < LONG_EVENTS; index++) {
        seed_event event = {201 + index, DEC_04_2000 + shift + (int64_t)index * 60, SEED_DEC_05_0600 + shift, 1, 0, SEED_STATUS_PUBLISHED, 1, 0};
        snprintf(name, sizeof name, "Event %03u with a long invented name to fill the field ab", index + 1u);
        seed_event_put(&event, name, NULL);
        seed_in_series(201 + index, 1);
    }
}

void seed_world_pages(void) {
    seed_begin(0xE1, 0x5E);
    seed_brand(1, "Party Hall", "https://events.example/e/");
    seed_series_bytes(1, long_series, strlen(long_series));
    short_night();
    few_night();
    long_night();
}
