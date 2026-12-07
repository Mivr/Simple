#ifndef SYSTEMS_MONEY_BOOKS_VIEW_MATCH_TESTS_VIEW_MATCH_BENCH_H
#define SYSTEMS_MONEY_BOOKS_VIEW_MATCH_TESTS_VIEW_MATCH_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/books/view_match/view_match.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    VM_SYSTEM = 2,
    VM_SLOT = 5,
    VM_CAPTURE_BYTES = 70000,
    VM_EUR = 978,
    VM_BGN = 975,
    VM_USD = 840,
    VM_TAIL_MAX = 4096
};

extern const char vm_not_available[];

typedef struct vm_capture {
    unsigned char bytes[VM_CAPTURE_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint16_t spare;
    uint32_t reserves;
    uint32_t commits;
} vm_capture;

typedef struct vm_direct {
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool without_scratch;
    bool without_book;
    bool without_matches;
    bool without_ledger;
    bool without_invoices;
    bool without_bank;
    bool without_venue;
} vm_direct;

typedef struct vm_account_seed {
    const char *label;
    const char *iban;
    uint8_t kind;
    uint8_t reserved;
    uint16_t currency;
    const char *opened;
    const char *closed;
} vm_account_seed;

typedef struct vm_statement_seed {
    uint8_t account;
    const char *from;
    const char *until;
    int64_t opening_cents;
    int64_t closing_cents;
    uint32_t n_lines;
    uint32_t file;
} vm_statement_seed;

typedef struct vm_line_seed {
    uint16_t statement;
    const char *booked;
    int64_t amount_cents;
    uint16_t seq;
    uint8_t kind;
    const char *name;
    const char *reference;
    const char *party_account;
} vm_line_seed;

typedef struct vm_entry_seed {
    const char *night;
    uint8_t direction;
    int32_t amount_cents;
    uint8_t category;
    uint8_t flags;
    const char *counterparty;
} vm_entry_seed;

bool vm_open(void);
evtest_kit *vm_kit(void);
bankbook_book *vm_book(void);
recon_matches *vm_matches(void);
money_ledger_shared_ledger *vm_ledger(void);
money_invoices_slice *vm_invoices(void);
money_bank_bank *vm_bank(void);
money_venue_venue *vm_venue(void);
int32_t vm_day(const char *text);
uint8_t vm_account(const vm_account_seed *seed);
uint16_t vm_statement(const vm_statement_seed *seed);
uint32_t vm_line(const vm_line_seed *seed);
uint32_t vm_entry(const vm_entry_seed *seed);
uint32_t vm_match(const uint32_t *lines, uint32_t count, bool balanced);
uint32_t vm_match_cash(uint32_t entry, bool balanced);
uint32_t vm_match_of(const recon_member *given, uint32_t count);
uint32_t vm_transfer(uint32_t line, int64_t cents, int32_t month);

books_answered vm_answered(uint16_t tool, uint8_t outcome);

evtest_rc vm_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes, bool stored);
bool vm_rendered(core_str_t *text, bool *is_error);
bool vm_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error);
uint32_t vm_outputs(void);
const char *match_vm_text(const books_answered *answered, bool *is_error);
const char *vm_says(const books_answered *answered);
bool vm_error_is(const books_answered *answered, const char *tail, const char *expected);
bool vm_broken_reply(const books_answered *answered, const char *tail, bool stored);
void vm_direct_run(const books_answered *answered, const vm_direct *given, vm_capture *capture);

#endif
