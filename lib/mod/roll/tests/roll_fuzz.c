#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/roll.h"
#include "lib/rt/evtest/evtest.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_HEADER_BYTES = 3, FUZZ_AREA_BYTES = 4096, FUZZ_PAYLOAD_CAP = 80, FUZZ_LABEL_MAX = 32 };

static _Alignas(8) unsigned char fuzz_area[FUZZ_AREA_BYTES];
static roll_state fuzz_state;
static roll_state fuzz_initial;
static _Alignas(8) unsigned char fuzz_journal[256];
static evtest_kit fuzz_kit;

static const ev_instance fuzz_instances[] = {
    {.module = &roll_module, .state = &fuzz_state, .initial = &fuzz_initial, .state_bytes = sizeof fuzz_state}};
static const ev_entry *const fuzz_entries[] = {&roll_present_entry};
static const ev_catalog *const fuzz_libraries[] = {&roll_library};
static const ev_catalog fuzz_catalog = {.name = "demo.ring", .scope = 1, .entries = fuzz_entries, .entry_count = 1,
                                        .libraries = fuzz_libraries, .library_count = 1};
static const ev_subsystem fuzz_subsystem = {
    .name = "ring", .catalog = &fuzz_catalog, .instances = fuzz_instances, .instance_count = 1};

static void require(bool holds) {
    if (!holds) abort();
}

static void open_with_label(uint16_t length, const uint8_t *text, size_t text_bytes) {
    evtest_config config = {.system_name = "demo", .subsystem = &fuzz_subsystem, .module = "roll.call",
                            .area = fuzz_area, .area_bytes = sizeof fuzz_area};
    evtest_kit_config extra = {.journal = fuzz_journal, .journal_bytes = sizeof fuzz_journal};
    size_t copied = text_bytes < sizeof fuzz_initial.label.text ? text_bytes : sizeof fuzz_initial.label.text;
    memset(&fuzz_initial, 0, sizeof fuzz_initial);
    memcpy(fuzz_initial.label.text, text, copied);
    fuzz_initial.label.len = length;
    require(evtest_kit_open(&fuzz_kit, &config, &extra, NULL) == EVTEST_OK);
}

static void check_present(const roll_label *label, uint64_t starts) {
    ev_head head;
    const unsigned char *payload = NULL;
    roll_present present;
    require(evtest_output_count(&fuzz_kit.bench) == 1 && evtest_output(&fuzz_kit.bench, 0, &head, &payload));
    require(head.len == ROLL_PRESENT_BYTES + label->len);
    memcpy(&present, payload, sizeof present);
    require(present.system == 1 && present.base == 4096 && present.label_bytes == label->len && present.reserved == 0);
    require(present.starts == starts);
    require(memcmp(payload + sizeof present, label->text, label->len) == 0);
}

static void check_delivery(evtest_rc result, const evtest_event *event) {
    uint64_t starts = 0;
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    require((result == EVTEST_OK) == (event->len == sizeof(ev_started)));
    if (result != EVTEST_OK) return;
    memcpy(&starts, event->payload, sizeof starts);
    if (fuzz_initial.label.len > FUZZ_LABEL_MAX) require(evtest_output_count(&fuzz_kit.bench) == 0);
    else check_present(&fuzz_initial.label, starts);
}

static uint16_t label_length(const uint8_t *data) {
    uint16_t length = (uint16_t)(data[0] | (data[1] << 8));
    if ((data[2] & 4u) != 0) length = (uint16_t)(data[0] % (FUZZ_LABEL_MAX + 3));
    return length;
}

static evtest_event started_event(const uint8_t *data, size_t size, unsigned char *buffer) {
    size_t bytes = size - FUZZ_HEADER_BYTES;
    evtest_event event = {.kind = EV_KIND_STARTED, .payload = buffer, .time_us = (data[2] & 2u) != 0 ? INT64_MIN : 1,
                          .stored = (data[2] & 1u) != 0};
    if (bytes > FUZZ_PAYLOAD_CAP) bytes = FUZZ_PAYLOAD_CAP;
    memcpy(buffer, data + FUZZ_HEADER_BYTES, bytes);
    if ((data[2] & 8u) != 0) bytes = sizeof(ev_started);
    event.len = (uint32_t)bytes;
    return event;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    unsigned char buffer[FUZZ_PAYLOAD_CAP] = {0};
    evtest_event event;
    if (size < FUZZ_HEADER_BYTES) return 0;
    event = started_event(data, size, buffer);
    open_with_label(label_length(data), data + FUZZ_HEADER_BYTES, size - FUZZ_HEADER_BYTES);
    check_delivery(evtest_kit_deliver(&fuzz_kit, &event), &event);
    require(!evtest_kit_spoiled(&fuzz_kit) && fuzz_kit.journal_used == 0);
    return 0;
}
