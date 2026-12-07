#ifndef SYSTEMS_MONEY_BOOKS_VIEW_LINES_TESTS_VIEW_LINES_BENCH_H
#define SYSTEMS_MONEY_BOOKS_VIEW_LINES_TESTS_VIEW_LINES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/books/view_lines/view_lines.h"

enum {
    LINES_SYSTEM = 2,
    LINES_SLOT = 5,
    LINES_CAPTURE_BYTES = 70000,
    LINES_EUR = 978,
    LINES_BGN = 975,
    LINES_USD = 840,
    LINES_TAIL_MAX = 4096
};

extern const char lines_not_available[];

typedef struct lines_capture {
    unsigned char bytes[LINES_CAPTURE_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint16_t spare;
    uint32_t reserves;
    uint32_t commits;
} lines_capture;

typedef struct lines_direct {
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool without_scratch;
    bool without_book;
    bool without_matches;
    bool without_ledger;
} lines_direct;

typedef struct lines_account_seed {
    const char *label;
    const char *iban;
    uint8_t kind;
    uint8_t reserved;
    uint16_t currency;
    const char *opened;
    const char *closed;
} lines_account_seed;

typedef struct lines_statement_seed {
    uint8_t account;
    const char *from;
    const char *until;
    int64_t opening_cents;
    int64_t closing_cents;
    uint32_t n_lines;
    uint32_t file;
} lines_statement_seed;

typedef struct lines_line_seed {
    uint16_t statement;
    const char *booked;
    int64_t amount_cents;
    uint16_t seq;
    uint8_t kind;
    const char *name;
    const char *reference;
    const char *party_account;
} lines_line_seed;

typedef struct lines_entry_seed {
    const char *night;
    uint8_t direction;
    int32_t amount_cents;
    uint8_t category;
    uint8_t flags;
    const char *counterparty;
} lines_entry_seed;

bool lines_open(void);
evtest_kit *lines_kit(void);
bankbook_book *lines_book(void);
recon_matches *lines_matches(void);
money_ledger_shared_ledger *lines_ledger(void);
int32_t lines_day(const char *text);
uint8_t lines_account(const lines_account_seed *seed);
uint16_t lines_statement(const lines_statement_seed *seed);
uint32_t lines_line(const lines_line_seed *seed);
uint32_t lines_entry(const lines_entry_seed *seed);
uint32_t lines_match(const uint32_t *lines, uint32_t count, bool balanced);
uint32_t lines_match_cash(uint32_t entry, bool balanced);
uint32_t lines_transfer(uint32_t line, int64_t cents, int32_t month);

books_answered lines_answered(uint16_t tool, uint8_t outcome);
books_answered lines_listing(uint8_t source, uint8_t status, const char *from, const char *until);
books_answered_batch lines_batch_answered(uint16_t statement, uint16_t count, uint8_t outcome);
books_line_result lines_result(uint8_t outcome, const char *booked, int64_t cents, uint8_t reason);

evtest_rc lines_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc lines_deliver_batch(const books_answered_batch *answered, const books_line_result *results, bool stored);
bool lines_rendered(core_str_t *text, bool *is_error);
bool lines_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error);
uint32_t lines_outputs(void);
const char *lines_text(const books_answered *answered, bool *is_error);
const char *lines_says(const books_answered *answered);
bool lines_error_is(const books_answered *answered, const char *tail, const char *expected);
bool lines_broken_reply(const books_answered *answered, const char *tail, bool stored);
const char *lines_batch_text(const books_answered_batch *answered, const books_line_result *results, bool *is_error);
const char *lines_row(const char *text, size_t index);
size_t lines_rows(const char *text);
bool lines_has_bytes(const void *needle, size_t length);
void lines_direct_run(const books_answered *answered, const lines_direct *given, lines_capture *capture);
void lines_direct_batch(const books_answered_batch *answered, const lines_direct *given, lines_capture *capture);

#endif
