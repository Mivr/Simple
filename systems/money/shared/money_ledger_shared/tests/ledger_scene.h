#ifndef SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_TESTS_LEDGER_SCENE_H
#define SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_TESTS_LEDGER_SCENE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    SCENE_NIGHT = 20790,
    SCENE_PERSON = 7,
    SCENE_OTHER_PERSON = 9,
    SCENE_FACT_BYTES = 2048,
    SCENE_TIME_US = 7000000,
    SCENE_ORDER_BYTES = 512,
    SCENE_PAGE = 16
};

typedef struct ledger_scene_fact {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[SCENE_FACT_BYTES];
} ledger_scene_fact;

typedef struct ledger_scene_entry {
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    uint8_t flags;
    uint8_t text_missing;
    int32_t night;
    int32_t amount_cents;
    uint32_t replaces;
    uint32_t import_key;
    const char *counterparty;
    const char *note;
} ledger_scene_entry;

typedef struct ledger_scene_count {
    int32_t night;
    int32_t counted_cents;
    uint32_t correction_entry;
    int64_t book_cents;
    uint32_t import_key;
    uint8_t flags;
    uint8_t text_missing;
    const char *note;
} ledger_scene_count;

ledger_scene_entry ledger_scene_given(uint8_t direction, int32_t amount_cents, int32_t night);
ledger_scene_entry ledger_scene_typed(uint8_t direction, uint8_t kind, uint8_t category, int32_t amount_cents);
ledger_scene_count ledger_scene_count_given(int32_t night, int32_t counted_cents);
const ledger_scene_fact *ledger_scene_entry_fact(uint32_t number, const ledger_scene_entry *given);
const ledger_scene_fact *ledger_scene_void_fact(uint32_t number, uint32_t entry, const char *reason);
const ledger_scene_fact *ledger_scene_void_flagged_fact(uint32_t number, uint32_t entry, const char *reason, uint8_t flags);
const ledger_scene_fact *ledger_scene_count_fact(uint32_t number, const ledger_scene_count *given);
const ledger_scene_fact *ledger_scene_rejected_fact(void);
ledger_scene_fact *ledger_scene_bare_fact(uint16_t kind, const void *fixed, uint32_t fixed_bytes);
void ledger_scene_set_tail(ledger_scene_fact *fact, const void *tail, uint32_t tail_bytes);

void ledger_scene_reset(money_ledger_shared_ledger *ledger);
void ledger_scene_deliver(money_ledger_shared_ledger *ledger, int64_t time_us, const ledger_scene_fact *fact);
uint32_t ledger_scene_add(money_ledger_shared_ledger *ledger, const ledger_scene_entry *given);
uint32_t ledger_scene_cash(money_ledger_shared_ledger *ledger, uint8_t direction, int32_t amount_cents, int32_t night);
uint32_t ledger_scene_void(money_ledger_shared_ledger *ledger, uint32_t entry, const char *reason);
uint32_t ledger_scene_void_flagged(money_ledger_shared_ledger *ledger, uint32_t entry, const char *reason, uint8_t flags);
uint32_t ledger_scene_record(money_ledger_shared_ledger *ledger, const ledger_scene_count *given);
uint32_t ledger_scene_record_cash(money_ledger_shared_ledger *ledger, int32_t night, int32_t counted_cents, bool settle);

money_ledger_shared_filter ledger_scene_everything(void);
const char *ledger_scene_order(const money_ledger_shared_ledger *ledger);
bool ledger_scene_text_is(core_str_t text, const char *expected);
core_str_t ledger_scene_str(const char *text);

#endif
