#ifndef SYSTEMS_MONEY_MONEY_ASK_CASH_TESTS_ASK_CASH_BENCH_H
#define SYSTEMS_MONEY_MONEY_ASK_CASH_TESTS_ASK_CASH_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/ask_cash/ask_cash.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum {
    CASH_BENCH_NIGHT = 20793,
    CASH_BENCH_TAIL_MAX = 65472,
    CASH_BENCH_BOOK_BYTES = 8192,
    CASH_BENCH_UTC_OFFSET = 7200,
    CASH_BENCH_SYSTEM = 2,
    CASH_BENCH_READS = 2,
    CASH_BENCH_HEAD = 64,
    CASH_BENCH_POOL_HEAD = 65536
};

typedef struct cash_bench_book {
    unsigned char bytes[CASH_BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} cash_bench_book;

typedef struct cash_bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    uint8_t reads;
    int64_t time_us;
} cash_bench_scene;

typedef struct cash_bench_entry {
    const char *date;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    uint8_t text_missing;
    int32_t amount_cents;
    const char *counterparty;
    const char *note;
} cash_bench_entry;

typedef struct cash_bench_receipt {
    uint8_t reg;
    uint8_t kind;
    int32_t cash_cents;
    int32_t card_cents;
} cash_bench_receipt;

typedef struct cash_bench_added {
    money_ledger_add request;
    const char *counterparty;
    const char *note;
} cash_bench_added;

bool cash_bench_start(void);
bool cash_bench_restart(void);
evtest_kit *cash_bench_kit(void);
int64_t cash_bench_local(const char *date, int32_t hour, int32_t minute);
int32_t cash_bench_day(const char *date);
void cash_bench_now(int64_t utc);
int64_t cash_bench_now_us(void);
money_ledger_shared_ledger *cash_bench_ledger(void);
money_sales_shared_sales *cash_bench_sales(void);
const char *cash_bench_repeat(const char *piece, uint32_t times);

uint32_t cash_bench_add(const cash_bench_entry *given);
bool cash_bench_void(uint32_t entry, const char *reason);
uint32_t cash_bench_count(const char *date, int32_t counted_cents);
bool cash_bench_receipts(uint32_t first, uint32_t count, const char *date, const cash_bench_receipt *receipt);
bool cash_bench_totals(const char *date, int64_t bar_cents, int64_t door_cents);
bool cash_bench_taken(int64_t utc);

call_request cash_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc cash_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc cash_bench_ask(uint16_t tool, const char *arguments);
uint32_t cash_bench_outputs(void);
bool cash_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes);
bool cash_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool cash_bench_broken(uint16_t tool, const char *arguments);
bool cash_bench_read_is(uint16_t tool, const char *arguments, const money_answered_cash_books *answered);
bool cash_bench_not_booked(const char *arguments, const money_answered_cash_write *answered, const char *text);
bool cash_bench_adds(uint16_t tool, const char *arguments, const cash_bench_added *added);
bool cash_bench_voids(const char *arguments, const money_ledger_void *request, const char *reason);
bool cash_bench_counts(const char *arguments, const money_ledger_count *request, const char *note);
cash_bench_added cash_bench_entry_of(int32_t night, uint8_t direction, int32_t amount_cents);
void cash_bench_direct(const cash_bench_scene *scene, const call_request *call, cash_bench_book *book);

#endif
