#ifndef SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_FUZZ_H
#define SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    FUZZ_SEED_BYTES = 16,
    FUZZ_TEXT_BYTES = 200,
    FUZZ_LINES = 6,
    FUZZ_ENTRIES = 5,
    FUZZ_INVOICES = 3,
    FUZZ_REQUESTS = 3,
    FUZZ_CLOSED_MAX = 3,
    FUZZ_PERSON = 61,
    FUZZ_POOL_LEFT = 200
};

typedef struct fuzz_date {
    uint16_t year;
    uint8_t month;
    uint8_t day;
} fuzz_date;

typedef struct fuzz_line {
    uint8_t account;
    uint8_t voided;
    uint8_t has_euro;
    uint8_t reserved;
    fuzz_date date;
    int64_t amount_cents;
    int64_t euro_cents;
} fuzz_line;

typedef struct fuzz_entry {
    uint8_t direction;
    uint8_t correction;
    uint8_t voided;
    uint8_t reserved;
    fuzz_date date;
    int32_t amount_cents;
} fuzz_entry;

typedef struct fuzz_invoice {
    uint8_t kind;
    uint8_t read;
    uint16_t currency;
    int32_t gross_cents;
    int64_t signed_gross;
} fuzz_invoice;

typedef struct fuzz_request {
    uint8_t status;
    uint8_t linked;
    uint8_t usable;
    uint8_t reserved;
    int32_t amount_cents;
} fuzz_request;

typedef struct fuzz_stored {
    uint16_t kind;
    uint16_t reserved;
    uint32_t tail_length;
    books_recon_member_added member;
    books_recon_dissolved dissolved;
    books_recon_text_set text_set;
    books_recon_rejected rejected;
    char tail[FUZZ_TEXT_BYTES];
} fuzz_stored;

typedef struct fuzz_input {
    bool dissolve;
    uint32_t text_length;
    int64_t seconds;
    books_recon_member_added member;
    books_recon_dissolved dissolved;
    char text[FUZZ_TEXT_BYTES];
} fuzz_input;

extern const fuzz_line fuzz_lines[FUZZ_LINES];
extern const fuzz_entry fuzz_entries[FUZZ_ENTRIES];
extern const fuzz_invoice fuzz_invoices[FUZZ_INVOICES];
extern const fuzz_request fuzz_requests[FUZZ_REQUESTS];
extern const fuzz_date fuzz_closable[FUZZ_CLOSED_MAX];

void fuzz_read_stored(const uint8_t *seed, uint32_t matches_used, fuzz_stored *record);
void fuzz_read_input(const uint8_t *seed, uint32_t matches_used, fuzz_input *record);
int32_t fuzz_days(fuzz_date date);
int32_t fuzz_month_first(int32_t day);

#endif
