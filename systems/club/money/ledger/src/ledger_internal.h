#ifndef LEDGER_SRC_INTERNAL_H
#define LEDGER_SRC_INTERNAL_H

#include "systems/club/money/ledger/ledger.h"

enum { LEDGER_VALID = 0, LEDGER_SAME = 0xFF, LEDGER_NO_INDEX = LEDGER_LINES_CAP };

typedef struct {
    const ledger_slice_t *ledger;
    const ledger_texts_t *texts;
    const ev_t *command;
    rx_emit_t *out;
} ledger_ctx_t;

const ev_type_t *ledger_row(uint16_t type);

bool ledger_night_ok(int32_t night);
size_t ledger_text_len(const char *text, size_t cap);
bool ledger_text_ok(const char *text, size_t cap);
uint8_t ledger_entry_problem(const ledger_entry_t *entry, bool imported);
uint8_t ledger_void_problem(const ledger_void_t *voiding);
uint8_t ledger_count_problem(const ledger_count_t *count, bool imported);
bool ledger_entry_fact_ok(const ledger_entry_t *entry);
bool ledger_count_fact_ok(const ledger_count_t *count);

uint32_t ledger_lines_used(const ledger_slice_t *ledger);
bool ledger_line_is_count(uint16_t line);
int32_t ledger_line_night(const ledger_slice_t *ledger, uint16_t line);
uint32_t ledger_line_index(const ledger_slice_t *ledger, uint16_t line);
uint32_t ledger_last_count_index(const ledger_slice_t *ledger);
bool ledger_count_follows(const ledger_slice_t *ledger, uint32_t position);
int32_t ledger_last_night_not_voided(const ledger_slice_t *ledger);
uint32_t ledger_entry_position(const ledger_slice_t *ledger, const ledger_entry_t *entry);
uint32_t ledger_count_position(const ledger_slice_t *ledger, int32_t night);
void ledger_order_insert(ledger_slice_t *ledger, uint32_t position, uint16_t line);

int64_t ledger_signed_cents(const ledger_record_t *record);
int64_t ledger_balance_before(const ledger_slice_t *ledger, uint32_t index);
uint32_t ledger_void_index(const ledger_slice_t *ledger, uint32_t entry);

const ledger_text_ref_t *ledger_entry_ref(const ledger_texts_t *texts, uint32_t entry);
const ledger_text_ref_t *ledger_count_ref(const ledger_texts_t *texts, uint32_t count);
bool ledger_ref_complete(const ledger_text_ref_t *ref);
core_str_t ledger_ref_note(const ledger_texts_t *texts, const ledger_text_ref_t *ref);
bool ledger_part_matches(core_str_t note, const textparts_part_t *part);
uint32_t ledger_text_free(const ledger_texts_t *texts);

void ledger_emit(const ledger_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes);
void ledger_reject(const ledger_ctx_t *ctx, ledger_rejected_t rejected, uint8_t reason);
ledger_rejected_t ledger_rejection(uint32_t record, int32_t night, uint32_t import_key);

void ledger_react_add_entry(const ledger_ctx_t *ctx);
void ledger_react_imported_entry(const ledger_ctx_t *ctx);
void ledger_react_void(const ledger_ctx_t *ctx);
void ledger_react_count(const ledger_ctx_t *ctx);
void ledger_react_imported_count(const ledger_ctx_t *ctx);
void ledger_react_text(const ledger_ctx_t *ctx);
#endif
