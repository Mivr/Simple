#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/front/foreign/front_foreign.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/front/shared/front_people/tests/front_people_bench.h"

enum { BENCH_AREA_BYTES = 4096, BENCH_JOURNAL_BYTES = 65536, BENCH_PAYLOAD_BYTES = 160, BENCH_TIME_US = 1000 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static front_people_state bench_state;
static evtest_kit kit;
static bool refusing;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, NOTIFY_REFUSED, sizeof(uint64_t));
}

static const ev_handler refuser_handlers[] = {
    {.kind = FRONT_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .handle = refuser_on_fact},
    {.kind = FRONT_FOREIGN_PEOPLE_NAMED, .least = sizeof(people_named), .entry = &people_named_entry,
     .handle = refuser_on_fact},
    {.kind = FRONT_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .handle = refuser_on_fact},
    {.kind = FRONT_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .handle = refuser_on_fact},
};

static const ev_module refuser_module = {.name = "notify.refuser", .handlers = refuser_handlers, .handler_count = 4};

static const ev_instance bench_instances[] = {{.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &front_people_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "notify", .catalog = &notify_catalog,
                                             .instances = bench_instances, .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {FRONT_FOREIGN_PEOPLE_ADDED, &people_added_entry},
    {FRONT_FOREIGN_PEOPLE_NAMED, &people_named_entry},
    {FRONT_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {FRONT_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
};

bool front_people_bench_open(void) {
    evtest_config config = {.system_name = "front", .subsystem = &bench_subsystem, .foreign = &front_foreign,
                            .shared = bench_shared, .shared_count = 1, .module = "notify.refuser",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *front_people_bench_kit(void) {
    return &kit;
}

const front_people_people *front_people_bench_people(void) {
    return evtest_state(&kit.bench, "front.people", NULL);
}

void front_people_bench_refusing(bool value) {
    refusing = value;
}

evtest_rc front_people_bench_step(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_TIME_US, .stored = true};
    return evtest_kit_step(&kit, &event);
}

evtest_rc front_people_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_TIME_US, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

static uint32_t pack_added(unsigned char *payload, uint32_t person, const char *name, const char *email) {
    people_added added = {.person = person, .name_bytes = (uint16_t)strlen(name), .email_bytes = (uint16_t)strlen(email)};
    memcpy(payload, &added, sizeof added);
    memcpy(payload + sizeof added, name, added.name_bytes);
    memcpy(payload + sizeof added + added.name_bytes, email, added.email_bytes);
    return (uint32_t)sizeof added + added.name_bytes + added.email_bytes;
}

evtest_rc front_people_bench_texts(uint32_t person, const char *name, const char *email, bool stored) {
    unsigned char payload[BENCH_PAYLOAD_BYTES] = {0};
    uint32_t length = pack_added(payload, person, name, email);
    return front_people_bench_fold(FRONT_FOREIGN_PEOPLE_ADDED, payload, length, stored);
}

evtest_rc front_people_bench_added_step(uint32_t person, const char *name, const char *email) {
    unsigned char payload[BENCH_PAYLOAD_BYTES] = {0};
    uint32_t length = pack_added(payload, person, name, email);
    return front_people_bench_step(FRONT_FOREIGN_PEOPLE_ADDED, payload, length);
}

evtest_rc front_people_bench_added(uint32_t person, const char *name, const char *email) {
    return front_people_bench_texts(person, name, email, true);
}

evtest_rc front_people_bench_named(uint32_t person, const char *name) {
    unsigned char payload[BENCH_PAYLOAD_BYTES] = {0};
    people_named named = {.person = person, .name_bytes = (uint16_t)strlen(name)};
    memcpy(payload, &named, sizeof named);
    memcpy(payload + sizeof named, name, named.name_bytes);
    return front_people_bench_fold(FRONT_FOREIGN_PEOPLE_NAMED, payload, (uint32_t)sizeof named + named.name_bytes, true);
}

evtest_rc front_people_bench_email_set(uint32_t person, const char *email) {
    unsigned char payload[BENCH_PAYLOAD_BYTES] = {0};
    people_email_set event = {.person = person, .email_bytes = (uint16_t)strlen(email)};
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, email, event.email_bytes);
    return front_people_bench_fold(FRONT_FOREIGN_PEOPLE_EMAIL_SET, payload, (uint32_t)sizeof event + event.email_bytes, true);
}

evtest_rc front_people_bench_removed(uint32_t person) {
    people_removed removed = {.person = person};
    return front_people_bench_fold(FRONT_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed, true);
}

evtest_rc front_people_bench_fill(uint32_t count) {
    char email[] = "staff000@example.com";
    for (uint32_t person = 1; person <= count; person++) {
        evtest_rc result;
        email[5] = (char)('0' + person / 100u);
        email[6] = (char)('0' + person / 10u % 10u);
        email[7] = (char)('0' + person % 10u);
        result = front_people_bench_added(person, "", email);
        if (result != EVTEST_OK) return result;
    }
    return EVTEST_OK;
}

bool front_people_bench_is(core_str_t value, const char *expected) {
    return value.len == strlen(expected) && (value.len == 0 || memcmp(value.ptr, expected, value.len) == 0);
}
