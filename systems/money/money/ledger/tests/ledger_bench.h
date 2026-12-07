#ifndef SYSTEMS_MONEY_MONEY_LEDGER_TESTS_LEDGER_BENCH_H
#define SYSTEMS_MONEY_MONEY_LEDGER_TESTS_LEDGER_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/ledger/ledger.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_SLOT = 1,
    BENCH_NIGHT = 20790,
    BENCH_PERSON = 7,
    BENCH_OTHER_PERSON = 9,
    BENCH_RECORD_BYTES = 2048,
    BENCH_RECORDS = 8,
    BENCH_HOUR_S = 3600,
    BENCH_MICROS = 1000000,
    BENCH_LATER_NIGHTS = 10
};

typedef struct bench_record {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[BENCH_RECORD_BYTES];
} bench_record;

typedef struct bench_entry {
    money_ledger_add add;
    const char *counterparty;
    const char *note;
} bench_entry;

typedef struct bench_void {
    money_ledger_void voiding;
    const char *reason;
} bench_void;

typedef struct bench_count {
    money_ledger_count count;
    const char *note;
} bench_count;

typedef struct bench_fact {
    uint32_t entry;
    uint8_t flags;
    uint8_t text_missing;
    uint32_t import_key;
    int64_t book_cents;
    uint32_t correction_entry;
} bench_fact;

bool bench_open(void);
bool ledger_bench_open_direct(void);
bool ledger_bench_direct(void);
evtest_kit *money_ledger_bench_kit(void);
const money_ledger_shared_ledger *bench_ledger(void);
void ledger_bench_at(int64_t time_us);
int64_t bench_time_of(int32_t night);
void ledger_bench_person(uint32_t person);

call_request ledger_bench_call(uint16_t tool);
bench_entry bench_cash(uint8_t direction, int32_t amount_cents, int32_t night);
bench_entry bench_typed(uint8_t direction, uint8_t kind, uint8_t category, int32_t amount_cents);
bench_void bench_voiding(uint32_t entry, const char *reason);
bench_count bench_counting(int32_t night, int32_t counted_cents, bool settle);

void bench_entry_record(const bench_entry *entry, bench_record *record);
void bench_void_record(const bench_void *voiding, bench_record *record);
void bench_count_record(const bench_count *count, bench_record *record);
evtest_rc ledger_bench_send(const bench_record *record);
evtest_rc bench_send_entry(const bench_entry *entry);
evtest_rc bench_send_void(const bench_void *voiding);
evtest_rc bench_send_count(const bench_count *count);
evtest_rc money_ledger_bench_fold(const bench_record *record, bool stored);
bool ledger_bench_preset(const money_ledger_shared_ledger *ledger);

uint32_t ledger_bench_outputs(void);
bool bench_output_at(uint32_t index, bench_record *record);
uint16_t ledger_bench_kind(uint32_t index);
bool bench_caused_by_the_request(void);
money_answered_cash_write ledger_bench_answered(void);
money_ledger_rejected ledger_bench_rejected(void);
money_ledger_entry_added bench_added_at(uint32_t index);
money_ledger_count_recorded bench_counted(void);
money_ledger_entry_voided bench_voided(void);

uint32_t bench_add(const bench_entry *entry);
uint32_t bench_add_cash(uint8_t direction, int32_t amount_cents, int32_t night);
uint32_t bench_record_count(const bench_count *count);
uint32_t bench_record_cash(int32_t night, int32_t counted_cents, bool settle);
uint32_t bench_void_entry(uint32_t entry, uint8_t flags);
uint8_t bench_entry_refusal(const bench_entry *entry);
uint8_t bench_count_refusal(const bench_count *count);
uint8_t bench_void_refusal(const bench_void *voiding);
uint8_t bench_last_reason(void);

void bench_entry_fact(const bench_entry *entry, const bench_fact *fact, bench_record *record);
void bench_count_fact(const bench_count *count, const bench_fact *fact, bench_record *record);
void bench_void_fact(uint32_t entry, uint32_t number, const char *reason, bench_record *record);
uint32_t bench_import(const bench_entry *entry, uint32_t import_key);
uint32_t bench_import_count(int32_t night, uint32_t import_key, int32_t counted_cents);
void bench_fill(money_ledger_shared_ledger *ledger, uint32_t entries, int32_t amount_cents);

const char *bench_repeat(const char *unit, uint32_t times);
bool ledger_bench_text_is(core_str_t text, const char *expected);
const char *bench_order(void);

#endif
