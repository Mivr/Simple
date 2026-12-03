#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/shared/venue_people/tests/venue_people_bench.h"

enum { BENCH_AREA_BYTES = 4096, BENCH_JOURNAL_BYTES = 65536, BENCH_PAYLOAD_BYTES = 160, BENCH_TIME_US = 1000 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static venue_people_state bench_state;
static evtest_kit kit;

static const ev_instance bench_shared[] = {
    {.module = &venue_people_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "people", .catalog = &people_catalog};

bool venue_people_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &bench_subsystem, .shared = bench_shared,
                            .shared_count = 1, .module = "venue.people", .area = bench_area,
                            .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *venue_people_bench_kit(void) {
    return &kit;
}

const venue_people_people *venue_people_bench_people(void) {
    return evtest_state(&kit.bench, "venue.people", NULL);
}

evtest_rc venue_people_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_TIME_US, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc venue_people_bench_texts(uint32_t person, const char *name, const char *email, bool stored) {
    unsigned char payload[BENCH_PAYLOAD_BYTES] = {0};
    people_added added = {.person = person, .name_bytes = (uint16_t)strlen(name), .email_bytes = (uint16_t)strlen(email)};
    memcpy(payload, &added, sizeof added);
    memcpy(payload + sizeof added, name, added.name_bytes);
    memcpy(payload + sizeof added + added.name_bytes, email, added.email_bytes);
    return venue_people_bench_fold(PEOPLE_ADDED, payload, (uint32_t)sizeof added + added.name_bytes + added.email_bytes, stored);
}

evtest_rc venue_people_bench_added(uint32_t person, const char *name, const char *email) {
    return venue_people_bench_texts(person, name, email, true);
}

evtest_rc venue_people_bench_named(uint32_t person, const char *name) {
    unsigned char payload[BENCH_PAYLOAD_BYTES] = {0};
    people_named named = {.person = person, .name_bytes = (uint16_t)strlen(name)};
    memcpy(payload, &named, sizeof named);
    memcpy(payload + sizeof named, name, named.name_bytes);
    return venue_people_bench_fold(PEOPLE_NAMED, payload, (uint32_t)sizeof named + named.name_bytes, true);
}

evtest_rc venue_people_bench_email_set(uint32_t person, const char *email) {
    unsigned char payload[BENCH_PAYLOAD_BYTES] = {0};
    people_email_set event = {.person = person, .email_bytes = (uint16_t)strlen(email)};
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, email, event.email_bytes);
    return venue_people_bench_fold(PEOPLE_EMAIL_SET, payload, (uint32_t)sizeof event + event.email_bytes, true);
}

evtest_rc venue_people_bench_removed(uint32_t person) {
    people_removed removed = {.person = person};
    return venue_people_bench_fold(PEOPLE_REMOVED, &removed, sizeof removed, true);
}

evtest_rc venue_people_bench_rejected(void) {
    people_rejected rejected = {.person = 0, .holder = 1, .request = PEOPLE_REQUEST_ADD, .reason = PEOPLE_REJECT_FULL};
    return venue_people_bench_fold(PEOPLE_REJECTED, &rejected, sizeof rejected, true);
}

evtest_rc venue_people_bench_fill(uint32_t count) {
    char email[] = "staff000@example.com";
    for (uint32_t person = 1; person <= count; person++) {
        evtest_rc result;
        email[5] = (char)('0' + person / 100u);
        email[6] = (char)('0' + person / 10u % 10u);
        email[7] = (char)('0' + person % 10u);
        result = venue_people_bench_added(person, "", email);
        if (result != EVTEST_OK) return result;
    }
    return EVTEST_OK;
}

bool venue_people_bench_is(core_str_t value, const char *expected) {
    return value.len == strlen(expected) && (value.len == 0 || memcmp(value.ptr, expected, value.len) == 0);
}
