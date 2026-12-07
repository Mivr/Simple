#ifndef SYSTEMS_MONEY_POS_CHANGES_TESTS_CHANGES_DIRECT_H
#define SYSTEMS_MONEY_POS_CHANGES_TESTS_CHANGES_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/changes/changes.h"
#include "systems/money/pos/items/items.h"

enum { DIRECT_RECORDS = 16, DIRECT_RECORD_BYTES = 128 };

typedef struct direct_sink {
    uint16_t kinds[DIRECT_RECORDS];
    uint32_t lengths[DIRECT_RECORDS];
    unsigned char bytes[DIRECT_RECORDS][DIRECT_RECORD_BYTES];
    uint32_t reserves;
    uint32_t commits;
} direct_sink;

typedef struct direct_call {
    uint16_t kind;
    const void *payload;
    uint32_t payload_bytes;
    const items_menu *menu;
} direct_call;

void changes_direct_run(const direct_call *call, direct_sink *sink);
pos_rejected direct_rejected(const direct_sink *sink, uint32_t index);
uint16_t direct_kind(const direct_sink *sink, uint32_t index);

#endif
