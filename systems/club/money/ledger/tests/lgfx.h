#ifndef LEDGER_TESTS_LGFX_H
#define LEDGER_TESTS_LGFX_H

#include "systems/club/money/ledger/ledger.h"

enum {
    LGFX_NIGHT = 20790,
    LGFX_PERSON = 7,
    LGFX_OTHER_PERSON = 9,
    LGFX_NO_FACT = 0xFF,
    LGFX_FACTS = 8,
    LGFX_LOG_CAP = 16384,
    LGFX_NOTE_BYTES = 1024
};

typedef struct {
    ledger_slice_t ledger;
    ledger_texts_t texts;
} lgfx_store_t;

void lgfx_reset(lgfx_store_t *store);
const ev_type_t *lgfx_row(uint16_t type);
ev_t lgfx_ev(uint16_t type, const void *payload, size_t bytes);
int64_t lgfx_time(int32_t night);
core_str_t lgfx_str(const char *text);
bool lgfx_str_is(core_str_t text, const char *expected);
void lgfx_set_text(char *field, size_t cap, const char *text);

ledger_entry_t lgfx_entry(uint8_t direction, int32_t amount_cents, int32_t night);
ledger_entry_t lgfx_typed(uint8_t direction, uint8_t kind, uint8_t category, int32_t amount_cents, int32_t night);
ledger_entry_t lgfx_imported(uint8_t direction, int32_t amount_cents, int32_t night, uint32_t import_key);
ledger_void_t lgfx_voiding(uint32_t entry, const char *reason);
ledger_count_t lgfx_count(int32_t night, int32_t counted_cents, bool settle);
ledger_count_t lgfx_imported_count(int32_t night, uint32_t import_key, int32_t counted_cents);

unsigned lgfx_react(const lgfx_store_t *store, const ev_t *command, ev_t *out, uint8_t cap);
void lgfx_fold(lgfx_store_t *store, const ev_t *fact);
unsigned lgfx_send(lgfx_store_t *store, uint16_t type, const void *payload, size_t bytes);
const ev_t *lgfx_fact(unsigned slot);
uint8_t lgfx_reason(const ev_t *fact);
ledger_rejected_t lgfx_rejected(const ev_t *fact);
ledger_entry_t lgfx_added(const ev_t *fact);
ledger_count_t lgfx_counted(const ev_t *fact);
ledger_void_t lgfx_voided(const ev_t *fact);
textparts_part_t lgfx_text_set(const ev_t *fact);

uint8_t lgfx_refusal(lgfx_store_t *store, uint16_t type, const void *payload, size_t bytes);
uint32_t lgfx_add(lgfx_store_t *store, const ledger_entry_t *entry);
uint32_t lgfx_add_cash(lgfx_store_t *store, uint8_t direction, int32_t amount_cents, int32_t night);
uint32_t lgfx_add_noted(lgfx_store_t *store, const ledger_entry_t *entry, const char *note);
uint32_t lgfx_import(lgfx_store_t *store, const ledger_entry_t *entry);
uint32_t lgfx_record(lgfx_store_t *store, const ledger_count_t *count);
uint32_t lgfx_record_cash(lgfx_store_t *store, int32_t night, int32_t counted_cents, bool settle);
uint32_t lgfx_void(lgfx_store_t *store, uint32_t entry, uint8_t flags);
uint8_t lgfx_last_reason(void);

void lgfx_owner_id(uint8_t owner[TEXTPARTS_OWNER_BYTES], uint32_t number);
void lgfx_owner_import(uint8_t owner[TEXTPARTS_OWNER_BYTES], int32_t night, uint32_t import_key);
textparts_part_t lgfx_part(const uint8_t owner[TEXTPARTS_OWNER_BYTES], uint8_t field, const char *text, size_t part);
unsigned lgfx_send_note(lgfx_store_t *store, const uint8_t owner[TEXTPARTS_OWNER_BYTES], uint8_t field,
                        const char *text);
const char *lgfx_repeat(const char *unit, size_t times);
ledger_filter_t lgfx_everything(void);
const char *lgfx_order(const ledger_slice_t *ledger);

void lgfx_log_reset(void);
size_t lgfx_log_size(void);
const ev_t *lgfx_log_at(size_t slot);
void lgfx_replay(lgfx_store_t *store);

rx_wiring_t lgfx_wiring(void);
#endif
