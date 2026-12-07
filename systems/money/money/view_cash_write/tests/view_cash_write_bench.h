#ifndef SYSTEMS_MONEY_MONEY_VIEW_CASH_WRITE_TESTS_VIEW_CASH_WRITE_BENCH_H
#define SYSTEMS_MONEY_MONEY_VIEW_CASH_WRITE_TESTS_VIEW_CASH_WRITE_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/view_cash_write/view_cash_write.h"

enum { CWB_ANA = 1, CWB_BORIS = 2, CWB_VERA = 3, CWB_NAMELESS = 4 };

enum { CWB_TEXT_MAX = 8192, CWB_DIRECT_BYTES = 16384, CWB_NO_TIME = INT32_MIN };

typedef struct cwb_entry {
    const char *date;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    uint8_t flags;
    uint8_t text_missing;
    uint8_t reserved[2];
    int32_t amount_cents;
    uint32_t person;
    int64_t utc;
    const char *counterparty;
    const char *note;
} cwb_entry;

typedef struct cwb_receipt {
    uint8_t kind;
    int32_t cash_cents;
    int32_t card_cents;
} cwb_receipt;

typedef struct cwb_direct_spec {
    const money_answered_cash_write *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t reads;
    bool with_scratch;
    const money_ledger_shared_ledger *ledger;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
} cwb_direct_spec;

typedef struct cwb_direct_run {
    unsigned char bytes[CWB_DIRECT_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    bool with_scratch;
    uint8_t reads;
} cwb_direct_run;

bool cwb_open(void);
bool cwb_prepare(void);
bool cwb_kit_reset(void);
void cwb_now(int64_t utc);
void cwb_caller(uint32_t person);
int64_t cwb_local(const char *date, int32_t hour, int32_t minute);
int32_t cwb_day(const char *date);
evtest_kit *cwb_kit(void);
const char *cwb_repeat(const char *piece, uint32_t times);

const char *cwb_call(uint16_t tool, const char *arguments, bool *is_error);
const char *cwb_ok(uint16_t tool, const char *arguments);
const char *cwb_line(const char *text, size_t index);
uint8_t cwb_last_reason(void);

bool cwb_receipts(uint32_t first, uint32_t count, const char *date, const cwb_receipt *receipt);
bool cwb_totals(const char *date, int64_t bar_cents, int64_t door_cents);
bool cwb_taken(int64_t utc);

cwb_entry cwb_plain(const char *date, uint8_t direction, int32_t amount_cents);
uint32_t cwb_stage_entry(const cwb_entry *entry);
bool cwb_stage_void(uint32_t entry, uint32_t person, int64_t utc, const char *reason);
uint32_t cwb_stage_count(const char *date, int32_t counted_cents, bool settle);
void cwb_stage_clear(void);
bool cwb_publish(void);
money_ledger_shared_ledger *cwb_staged(void);
money_sales_shared_sales *cwb_staged_sales(void);
money_venue_venue *cwb_staged_venue(void);
const money_ledger_shared_ledger *cwb_ledger(void);

money_answered_cash_write cwb_answered(uint16_t tool, uint8_t outcome);
evtest_rc cwb_answer(const money_answered_cash_write *answered, const char *tail, bool stored);
evtest_rc cwb_answer_bytes(const money_answered_cash_write *answered, const unsigned char *tail, uint32_t length);
bool cwb_rendered(core_str_t *text, bool *is_error);
bool cwb_says(const money_answered_cash_write *answered, const char *tail, const char *expected, bool is_error);
const cwb_direct_run *cwb_direct(const cwb_direct_spec *spec);
const cwb_direct_run *cwb_direct_plain(const money_answered_cash_write *answered, const char *tail);
bool cwb_direct_text(const cwb_direct_run *run, core_str_t *text, bool *is_error);

#endif
