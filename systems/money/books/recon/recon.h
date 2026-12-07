#ifndef SYSTEMS_MONEY_BOOKS_RECON_RECON_H
#define SYSTEMS_MONEY_BOOKS_RECON_RECON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    RECON_MATCHES_CAP = 16384,
    RECON_MEMBERS_CAP = 40960,
    RECON_MATCH_MEMBERS_MAX = 32,
    RECON_SUBJECT_MATCHES_MAX = 255,
    RECON_MONTHS_CAP = 240,
    RECON_POOL_BYTES = 524288,
    RECON_TEXTS = 2,
    RECON_NOTE_MAX = 160,
    RECON_LINES_CAP = 16384,
    RECON_ENTRIES_CAP = 6144,
    RECON_INVOICES_CAP = 8192,
    RECON_REQUESTS_CAP = 2048,
    RECON_DRAFT_MAX = 1024,
    RECON_CLOSED_CAP = 1200,
    RECON_MATCHES_BYTES = 3245984
};

enum { RECON_VALID = 0, RECON_UNCHECKED = 255 };

enum { RECON_MATCH_DISSOLVED = 1, RECON_MATCH_BALANCED = 2 };

enum { RECON_TEXT_EMPTY = 0, RECON_TEXT_STORED = 1, RECON_TEXT_MISSING = 2 };

typedef struct recon_match {
    int32_t month_day;
    uint16_t n_members;
    uint16_t flags;
    int64_t sum_cents;
    uint32_t first;
    uint32_t last;
    uint32_t opened_by;
    uint32_t dissolved_by;
} recon_match;

typedef struct recon_member {
    uint32_t match;
    uint32_t next;
    uint32_t ref;
    int32_t night;
    uint32_t payee;
    uint32_t decided_by;
    int64_t amount_cents;
    uint8_t kind;
    uint8_t reason;
    uint8_t undocumented;
    uint8_t flags;
    uint32_t reserved;
} recon_member;

typedef struct recon_month {
    int32_t month_day;
    uint32_t unbalanced;
} recon_month;

typedef struct recon_text_ref {
    uint32_t start;
    uint8_t length;
    uint8_t state;
    uint16_t reserved;
} recon_text_ref;

typedef struct recon_matches {
    recon_match matches[RECON_MATCHES_CAP];
    recon_member members[RECON_MEMBERS_CAP];
    int64_t line_allocated[RECON_LINES_CAP];
    int64_t cash_allocated[RECON_ENTRIES_CAP];
    int64_t invoice_allocated[RECON_INVOICES_CAP];
    int64_t request_allocated[RECON_REQUESTS_CAP];
    uint8_t line_unbalanced[RECON_LINES_CAP];
    uint8_t cash_unbalanced[RECON_ENTRIES_CAP];
    uint8_t invoice_unbalanced[RECON_INVOICES_CAP];
    uint8_t request_unbalanced[RECON_REQUESTS_CAP];
    recon_month months[RECON_MONTHS_CAP];
    recon_text_ref texts[RECON_MATCHES_CAP][RECON_TEXTS];
    uint8_t pool[RECON_POOL_BYTES];
    uint32_t n_matches;
    uint32_t n_members;
    uint32_t pool_used;
    uint32_t n_rejected;
    uint32_t n_refused;
    uint32_t n_months;
    uint32_t reserved[2];
} recon_matches;

typedef struct recon_state {
    recon_matches matches;
} recon_state;

typedef struct recon_line {
    int64_t euro_cents;
    int32_t booked_day;
    uint32_t line;
    uint8_t known;
    uint8_t voided;
    uint8_t has_euro;
    uint8_t reserved[5];
} recon_line;

typedef struct recon_closed {
    int32_t month_day[RECON_CLOSED_CAP];
    uint32_t count;
    uint32_t reserved;
} recon_closed;

typedef struct recon_reads {
    const recon_matches *book;
    const money_ledger_shared_ledger *ledger;
    const money_invoices_slice *invoices;
    const money_bank_bank *bank;
    const recon_closed *closed;
} recon_reads;

typedef struct recon_draft {
    books_recon_member_added member[RECON_DRAFT_MAX];
    uint32_t count;
    uint32_t opened;
} recon_draft;

typedef struct recon_candidate {
    books_recon_member_added member;
    recon_line line;
    core_str_t note;
    int64_t seconds;
} recon_candidate;

typedef struct recon_dissolving {
    books_recon_dissolved dissolved;
    core_str_t reason;
    int64_t seconds;
} recon_dissolving;

typedef struct recon_reason_filter {
    uint8_t reason;
    uint8_t undocumented;
} recon_reason_filter;

typedef struct recon_ref {
    uint32_t ref;
    uint8_t kind;
    uint8_t reserved[3];
} recon_ref;

typedef struct recon_in_transit {
    uint32_t count;
    uint32_t reserved;
    int64_t euro_cents;
} recon_in_transit;

typedef struct recon_open {
    uint32_t lines;
    uint32_t entries;
    int64_t lines_cents;
    int64_t entries_cents;
    uint32_t first_line;
    uint32_t first_entry;
    int32_t month_day;
    uint32_t reserved;
} recon_open;

_Static_assert(sizeof(recon_match) == 32, "a match record is 32 bytes");
_Static_assert(offsetof(recon_match, sum_cents) == 8, "recon_match has no implicit padding");
_Static_assert(offsetof(recon_match, dissolved_by) == 28, "recon_match has no implicit padding");
_Static_assert(sizeof(recon_member) == 40, "a member record is 40 bytes");
_Static_assert(offsetof(recon_member, amount_cents) == 24, "recon_member has no implicit padding");
_Static_assert(offsetof(recon_member, reserved) == 36, "recon_member has no implicit padding");
_Static_assert(sizeof(recon_month) == 8, "a month row is 8 bytes");
_Static_assert(sizeof(recon_text_ref) == 8, "a text reference is 8 bytes");
_Static_assert(offsetof(recon_matches, members) == 524288, "recon_matches has no implicit padding");
_Static_assert(offsetof(recon_matches, line_allocated) == 2162688, "recon_matches has no implicit padding");
_Static_assert(offsetof(recon_matches, line_unbalanced) == 2424832, "recon_matches has no implicit padding");
_Static_assert(offsetof(recon_matches, months) == 2457600, "recon_matches has no implicit padding");
_Static_assert(offsetof(recon_matches, texts) == 2459520, "recon_matches has no implicit padding");
_Static_assert(offsetof(recon_matches, pool) == 2721664, "recon_matches has no implicit padding");
_Static_assert(offsetof(recon_matches, n_matches) == 3245952, "recon_matches has no implicit padding");
_Static_assert(sizeof(recon_matches) == RECON_MATCHES_BYTES, "the matches selector is 3,245,984 bytes");
_Static_assert(sizeof(recon_state) == sizeof(recon_matches), "one selector, one state");
_Static_assert(sizeof(recon_line) == 24, "recon_line has no implicit padding");
_Static_assert(sizeof(recon_in_transit) == 16, "recon_in_transit has no implicit padding");
_Static_assert(sizeof(recon_open) == 40, "recon_open has no implicit padding");
_Static_assert(RECON_MATCHES_CAP == BOOKS_MATCHES_MAX, "the match ids of the catalog");
_Static_assert(RECON_LINES_CAP == BOOKS_LINES_MAX, "the line ids of the catalog");
_Static_assert(RECON_ENTRIES_CAP == LEDGER_SHARED_ENTRIES_CAP, "the cash entries of the ledger");
_Static_assert(RECON_INVOICES_CAP == MONEY_INVOICES_CAP, "the invoices of the invoice book");
_Static_assert(RECON_REQUESTS_CAP == MONEY_BANK_REQUESTS_CAP, "the payment requests of the bank");
_Static_assert(RECON_MATCH_MEMBERS_MAX == BOOKS_MATCH_MEMBERS_MAX, "the members of a match of the catalog");
_Static_assert(RECON_NOTE_MAX == BOOKS_NOTE_MAX, "the note limit of the catalog");

static const int64_t RECON_AMOUNT_MAX_CENTS = 10000000000;

extern const ev_module recon_module;

void recon_closed_clear(recon_closed *closed);
bool recon_closed_add(recon_closed *closed, int32_t day);
bool recon_closed_has(const recon_closed *closed, int32_t day);

void recon_draft_clear(recon_draft *draft);
bool recon_draft_add(recon_draft *draft, const recon_matches *book, const books_recon_member_added *fact);
uint8_t recon_member_check(const recon_reads *reads, const recon_draft *draft, const recon_candidate *candidate,
                           books_recon_member_added *fact);
uint8_t recon_dissolve_check(const recon_reads *reads, const recon_dissolving *dissolving);
books_recon_rejected recon_rejected_member(const books_recon_member_added *member, uint8_t reason);
books_recon_rejected recon_rejected_dissolve(uint32_t match, uint8_t reason);

const recon_match *recon_match_of(const recon_matches *book, uint32_t match);
size_t recon_members_of(const recon_matches *book, uint32_t match, const recon_member **listed, size_t cap);
int64_t recon_allocated_of(const recon_matches *book, uint8_t kind, uint32_t ref);
int64_t recon_line_allocated(const recon_matches *book, uint32_t line);
int64_t recon_cash_allocated(const recon_matches *book, uint32_t entry);
int64_t recon_invoice_allocated(const recon_matches *book, uint32_t invoice);
int64_t recon_request_allocated(const recon_matches *book, uint32_t request);
uint8_t recon_unbalanced_of(const recon_matches *book, uint8_t kind, uint32_t ref);
size_t recon_matches_of(const recon_matches *book, recon_ref subject, uint32_t *listed, size_t cap);
uint32_t recon_month_unbalanced(const recon_matches *book, int32_t month_day);
bool recon_line_matched(const recon_matches *book, const recon_line *line);
bool recon_cash_matched(const recon_matches *book, const money_ledger_shared_ledger *ledger, uint32_t entry);
bool recon_open_cash(const recon_matches *book, const money_ledger_shared_ledger *ledger, int32_t month_day,
                     recon_open *report);
bool recon_open_line(const recon_matches *book, const recon_line *line, recon_open *report);
bool recon_transit(const recon_matches *book, int32_t month_day, recon_in_transit *report);
bool recon_match_in_transit(const recon_matches *book, uint32_t match);
bool recon_reason_sum(const recon_matches *book, int32_t month_day, recon_reason_filter filter, int64_t *sum);
core_str_t recon_text(const recon_matches *book, uint32_t match, uint8_t field);
bool recon_text_missing(const recon_matches *book, uint32_t match, uint8_t field);

core_str_t recon_kind_name(uint8_t kind);
bool recon_kind_from_name(core_str_t name, uint8_t *kind);
core_str_t recon_reason_name(uint8_t reason);
bool recon_reason_from_name(core_str_t name, uint8_t *reason);
core_str_t recon_undocumented_name(uint8_t undocumented);
bool recon_undocumented_from_name(core_str_t name, uint8_t *undocumented);

#endif
