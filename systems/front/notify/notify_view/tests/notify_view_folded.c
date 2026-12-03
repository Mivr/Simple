#include "systems/front/notify/notify_view/tests/notify_view_folded.h"

#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/notify/catalog/notify_catalog.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 262144, PAYLOAD_BYTES = 256, MICROSECONDS = 1000000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char payload[PAYLOAD_BYTES];
static alerts_state alerts_instance;
static front_people_state people_instance;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &alerts_module, .state = &alerts_instance, .state_bytes = sizeof alerts_instance},
};

static const ev_instance shared[] = {
    {.module = &front_people_module, .state = &people_instance, .state_bytes = sizeof people_instance},
};

static const ev_subsystem subsystem = {.name = "notify", .catalog = &notify_catalog, .instances = instances,
                                       .instance_count = 1};

bool folded_open(void) {
    evtest_config config = {.system_name = "front", .subsystem = &subsystem, .foreign = &front_foreign, .shared = shared,
                            .shared_count = 1, .module = "notify.alerts", .area = area, .area_bytes = sizeof area,
                            .system_number = 4};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static bool fold(uint16_t kind, uint32_t length, int64_t utc) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = utc * MICROSECONDS, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool folded_person(uint32_t number, const char *name) {
    people_added added = {.person = number, .name_bytes = (uint16_t)strlen(name)};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &added, sizeof added);
    memcpy(payload + sizeof added, name, added.name_bytes);
    return fold(FRONT_FOREIGN_PEOPLE_ADDED, (uint32_t)sizeof added + added.name_bytes, 1);
}

bool folded_opened(const folded_raise *raise) {
    notify_opened opened = {.kind = raise->kind, .title_bytes = (uint16_t)strlen(raise->title), .night = raise->night,
                            .amount_cents = raise->amount};
    for (uint32_t place = 0; place < 4u; place++) opened.subject[place] = (uint8_t)(raise->number >> (8u * place));
    memset(payload, 0, sizeof payload);
    memcpy(payload, &opened, sizeof opened);
    memcpy(payload + sizeof opened, raise->title, opened.title_bytes);
    return fold(NOTIFY_OPENED, (uint32_t)sizeof opened + opened.title_bytes, raise->raised_utc);
}

bool folded_closed(const folded_done *done) {
    notify_done record = {.notification = done->notification, .person = done->person,
                          .note_bytes = done->note == NULL ? 0u : (uint16_t)strlen(done->note)};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &record, sizeof record);
    if (record.note_bytes > 0u) memcpy(payload + sizeof record, done->note, record.note_bytes);
    return fold(NOTIFY_DONE, (uint32_t)sizeof record + record.note_bytes, done->done_utc);
}

const alerts_list *folded_list(void) {
    return evtest_state(&kit.bench, "notify.list", NULL);
}

const front_people_people *folded_people(void) {
    return evtest_state(&kit.bench, "front.people", NULL);
}
