#ifndef LEDGERTOOL_TESTS_LTFX_H
#define LEDGERTOOL_TESTS_LTFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/money/ledgertool/ledgertool.h"

enum { LTFX_ANA = 1, LTFX_BORIS = 2, LTFX_VERA = 3, LTFX_NAMELESS = 4, LTFX_NO_SLICE = 0xFF };

typedef struct {
    uint8_t reg;
    uint8_t kind;
    int32_t cash;
    int32_t card;
} ltfx_receipt_t;

bool ltfx_open(int64_t now_utc);
void ltfx_set_now(int64_t now_utc);
void ltfx_set_caller(uint32_t person);
ledgertool_ctx_t *ltfx_ctx(void);
bool ltfx_bind_without(uint8_t slice);

int32_t ltfx_night(const char *date);
int64_t ltfx_local(const char *date, int32_t hour, int32_t minute);

const char *ltfx_call(const char *tool, const char *arguments, bool *is_error);
const char *ltfx_ok(const char *tool, const char *arguments);
size_t ltfx_text_len(void);
const char *ltfx_line(const char *text, size_t line);

bool ltfx_receipts(uint32_t first_id, uint32_t count, const char *date, const ltfx_receipt_t *receipt);
bool ltfx_totals(const char *date, int64_t bar_cents, int64_t door_cents);
bool ltfx_taken(int64_t up_to_utc);

ledger_entry_t ltfx_entry(const char *date, uint8_t direction, uint8_t kind, uint8_t category, int32_t cents);
uint32_t ltfx_add(const ledger_entry_t *entry, const char *counterparty, const char *note);
uint32_t ltfx_count(const char *date, int32_t counted_cents, bool settle, const uint16_t *pieces);
bool ltfx_void(uint32_t entry, const char *reason);
bool ltfx_raw(uint16_t type, const void *payload, size_t bytes);
uint8_t ltfx_last_reason(void);

size_t ltfx_log_size(void);
uint16_t ltfx_log_type(size_t at);
const ev_t *ltfx_log_at(size_t at);
const char *ltfx_log_types(size_t from);

void ltfx_fail_submit(uint32_t nth);
void ltfx_forge_rejection(uint16_t command, uint8_t reason);
uint32_t ltfx_submits(void);

const char *ltfx_repeat(const char *unit, size_t times);
#endif
