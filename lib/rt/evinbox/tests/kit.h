#ifndef LIB_RT_EVINBOX_TESTS_KIT_H
#define LIB_RT_EVINBOX_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evplan/evplan.h"

enum {
    KIT_PING = 4096,
    KIT_TICK = 4097,
    KIT_NOTE = 4098,
    KIT_DONE = 4099,
    KIT_UNDECLARED = 4100,
    KIT_NOTE_FIXED = 8,
    KIT_TICK_BYTES = 8,
    KIT_TICK_MOST = 1000,
    KIT_BULK_TEXT = EV_MAX_PAYLOAD_BYTES - KIT_NOTE_FIXED,
    KIT_PAYLOAD_CAP = EV_MAX_PAYLOAD_BYTES,
    KIT_STORAGE_GUARD = 64,
    KIT_GUARD_BYTE = 0xA5
};

typedef struct kit_shape {
    uint32_t inbox_bytes;
    uint32_t inbox_inputs;
    uint32_t text_max;
} kit_shape;

typedef struct kit_storage {
    unsigned char before[KIT_STORAGE_GUARD];
    _Alignas(8) unsigned char bytes[KIT_PAYLOAD_CAP * 2 + 64];
    unsigned char after[KIT_STORAGE_GUARD];
} kit_storage;

const evplan *evinbox_kit_plan(const kit_shape *shape);
kit_storage *kit_storage_open(uint32_t used_bytes);
bool evinbox_kit_guards_hold(const kit_storage *storage, uint32_t used_bytes);
uint32_t kit_note(unsigned char *payload, uint32_t text_bytes, unsigned char letter);
uint32_t kit_tick(unsigned char *payload, uint32_t value);
evinbox_rc kit_push_note(evinbox *inbox, uint32_t text_bytes, unsigned char letter);
evinbox_rc kit_push_tick(evinbox *inbox, uint32_t value);
bool evinbox_kit_open(evinbox *inbox, kit_storage *storage, const kit_shape *shape);
void kit_snapshot(const evinbox *inbox);
bool kit_unchanged(const evinbox *inbox);
bool evinbox_kit_all_zero(const unsigned char *bytes, uint32_t length);
bool kit_front_is_note(const evinbox *inbox, uint32_t text_bytes, unsigned char letter);

#endif
