#ifndef SYSTEMS_MONEY_MONEY_VIEW_CASH_BOOKS_TESTS_VIEW_CASH_BOOKS_BENCH_H
#define SYSTEMS_MONEY_MONEY_VIEW_CASH_BOOKS_TESTS_VIEW_CASH_BOOKS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/view_cash_books/view_cash_books.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    BOOKS_ANA = 1,
    BOOKS_BORIS = 2,
    BOOKS_VERA = 3,
    BOOKS_NAMELESS = 4,
    BOOKS_UNKNOWN = 9,
    BOOKS_UTC_OFFSET = 7200,
    BOOKS_EVENING_S = 28800,
    BOOKS_BOOK_BYTES = 70000,
    BOOKS_TEXT_BYTES = 4096,
    BOOKS_RECEIPT_AFTER_START_S = 28800
};

typedef struct books_book {
    unsigned char bytes[BOOKS_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} books_book;

typedef struct books_entry {
    const char *date;
    int32_t night;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    uint8_t flags;
    uint8_t text_missing;
    int32_t amount_cents;
    uint32_t person;
    uint32_t replaces;
    uint32_t import_key;
    int64_t at_utc;
    const char *counterparty;
    const char *note;
    uint16_t counterparty_bytes;
    uint16_t note_bytes;
} books_entry;

typedef struct books_count {
    const char *date;
    int32_t night;
    int32_t counted_cents;
    int32_t coins_cents;
    uint16_t pieces[MONEY_DENOMINATIONS];
    uint8_t flags;
    uint8_t text_missing;
    uint32_t person;
    uint32_t import_key;
    int64_t at_utc;
    const char *note;
} books_count;

typedef struct books_receipt {
    uint8_t reg;
    uint8_t kind;
    int32_t cash_cents;
    int32_t card_cents;
} books_receipt;

typedef struct books_direct {
    const char *tail;
    uint32_t tail_bytes;
    bool without_scratch;
    bool without_ledger;
    bool without_sales;
    bool without_venue;
} books_direct;

bool books_open(void);
evtest_kit *books_kit(void);
int32_t books_day(const char *date);
bool books_story(int last_step);
bool books_story_imported(void);
bool books_story_month(void);
int64_t books_local(const char *date, int32_t hour, int32_t minute);
void books_person(uint32_t number, const char *name, bool active);
void books_default_people(void);
const char *books_repeat(const char *piece, uint32_t times);
const char *books_line(const char *text, size_t index);
int64_t books_cents_after(const char *line, const char *label);

money_ledger_shared_ledger *books_ledger(void);
money_sales_shared_sales *books_sales(void);
money_venue_venue *books_venue(void);

books_entry books_entry_of(const char *date, uint8_t direction, int32_t amount_cents);
books_entry books_entry_typed(const char *date, uint8_t direction, uint8_t kind, uint8_t category);
uint32_t books_add(const books_entry *given);
bool books_void(uint32_t entry, const char *reason, uint32_t person, int64_t at_utc);
books_count books_count_of(const char *date, int32_t counted_cents);
uint32_t books_record(const books_count *given);
bool books_receipts(uint32_t first, uint32_t count, const char *date, const books_receipt *receipt);
bool books_totals(const char *date, int64_t bar_cents, int64_t door_cents);
bool books_taken(int64_t utc);

money_answered_cash_books books_answered(uint16_t tool);
money_answered_cash_books books_range(uint16_t tool, const char *from, const char *until);
evtest_rc books_publish(void);
evtest_rc books_deliver(const money_answered_cash_books *answered, const char *tail, bool stored);
evtest_rc books_deliver_bytes(const money_answered_cash_books *answered, const unsigned char *tail, uint32_t length);
bool books_rendered(core_str_t *text, bool *is_error);
bool books_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error);
typedef struct books_raw {
    uint16_t kind;
    uint32_t fixed_bytes;
    uint32_t tail_bytes;
    const void *fixed;
    const char *tail;
} books_raw;

bool books_fold_raw(const books_raw *given);
void books_clock(int64_t utc);
const char *books_text(const money_answered_cash_books *answered, bool *is_error);
bool books_says(const money_answered_cash_books *answered, const char *expected);
bool books_refuses(const money_answered_cash_books *answered, const char *tail, const char *expected);
bool books_broken_reply(const money_answered_cash_books *answered, const char *tail, bool stored);
void books_direct_run(const money_answered_cash_books *answered, const books_direct *given, books_book *book);

#endif
