#ifndef TOOLS_CONVERT_FRONT_FRONT_CONVERT_H
#define TOOLS_CONVERT_FRONT_FRONT_CONVERT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "tools/convert/frame/convert.h"
#include "tools/convert/front/old/old_notify.h"

enum {
    FRONT_CONVERT_SYSTEM = 3,
    FRONT_CONVERT_PAYLOAD_BYTES = 176,
    FRONT_CONVERT_VIVA_NIGHTS = 64
};

typedef struct front_convert {
    uint16_t system;
    bool held;
    uint8_t reserved[5];
    uint32_t pool_used;
    uint32_t reserved_tail;
    old_notify_done_t done;
    textparts_state_t state;
    char note[NOTIFY_NOTE_MAX];
    _Alignas(8) unsigned char payload[FRONT_CONVERT_PAYLOAD_BYTES];
    int32_t viva_nights[FRONT_CONVERT_VIVA_NIGHTS];
    uint32_t viva_count;
    uint32_t reserved_viva;
} front_convert;

void front_convert_reset(front_convert *front, uint16_t system);
bool front_convert_claims(uint16_t type);
convert_mapping front_convert_mapping(front_convert *front);

#endif
