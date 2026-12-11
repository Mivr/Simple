#ifndef TOOLS_CONVERT_MONEY_MONEY_CONVERT_H
#define TOOLS_CONVERT_MONEY_MONEY_CONVERT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "tools/convert/frame/convert.h"

enum {
    MONEY_CONVERT_SYSTEM = 1,
    MONEY_CONVERT_QUEUE = 8,
    MONEY_CONVERT_TEXT_BYTES = MONEY_NOTE_MAX,
    MONEY_CONVERT_PAYLOAD_BYTES = 1024,
    MONEY_CONVERT_NIGHTS = MONEY_NIGHT_MAX - MONEY_NIGHT_MIN + 1
};

typedef enum {
    MONEY_CONVERT_HELD_NONE = 0,
    MONEY_CONVERT_HELD_ENTRY,
    MONEY_CONVERT_HELD_COUNT,
    MONEY_CONVERT_HELD_REQUEST
} money_convert_held;

typedef struct money_convert_stage {
    uint32_t owner;
    uint8_t field;
    uint8_t open;
    uint16_t capacity;
    textparts_state_t state;
    uint8_t reserved[2];
    char text[MONEY_CONVERT_TEXT_BYTES];
} money_convert_stage;

typedef struct money_convert_hold {
    money_convert_held held;
    uint32_t queued;
    bool corrected;
    convert_old correction;
    unsigned char record[CONVERT_OLD_PAYLOAD_BYTES];
    convert_old queue[MONEY_CONVERT_QUEUE];
} money_convert_hold;

typedef struct money_convert_nights {
    uint32_t count;
    uint32_t reserved;
    int64_t time_us[MONEY_CONVERT_NIGHTS];
    uint8_t touched[MONEY_CONVERT_NIGHTS];
} money_convert_nights;

typedef struct money_convert {
    money_convert_hold hold;
    money_convert_stage note;
    money_convert_stage reason;
    money_convert_nights nights;
    money_ledger_shared_state ledger;
    money_bank_state bank;
    payreq_state reasons;
    _Alignas(8) unsigned char payload[MONEY_CONVERT_PAYLOAD_BYTES];
} money_convert;

void money_convert_reset(money_convert *money);
bool money_convert_claims(uint16_t type);
convert_mapping money_convert_mapping(money_convert *money);

#endif
