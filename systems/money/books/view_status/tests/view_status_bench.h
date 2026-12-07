#ifndef SYSTEMS_MONEY_BOOKS_VIEW_STATUS_TESTS_VIEW_STATUS_BENCH_H
#define SYSTEMS_MONEY_BOOKS_VIEW_STATUS_TESTS_VIEW_STATUS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/books/view_status/src/view_status_glue.h"
#include "systems/money/books/view_status/view_status.h"

enum {
    STATUS_SYSTEM = 2,
    STATUS_SLOT = 5,
    STATUS_CAPTURE_BYTES = 70000,
    STATUS_EUR = 978,
    STATUS_BGN = 975,
    STATUS_PERSON = 41,
    STATUS_TAIL_MAX = 4096
};

extern const char status_not_available[];

typedef struct status_capture {
    unsigned char bytes[STATUS_CAPTURE_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint16_t spare;
    uint32_t reserves;
    uint32_t commits;
} status_capture;

typedef struct status_direct {
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool without_scratch;
    bool without_book;
    bool without_months;
    bool without_venue;
    bool without_fiscal;
    int64_t time_us;
} status_direct;

typedef struct status_account_seed {
    const char *label;
    const char *opened;
    const char *closed;
    uint16_t currency;
    uint8_t reserved[6];
} status_account_seed;

typedef struct status_statement_seed {
    uint8_t account;
    const char *from;
    const char *until;
    int64_t opening_cents;
    int64_t closing_cents;
    uint32_t n_lines;
    uint32_t file;
} status_statement_seed;

typedef struct status_device_seed {
    const char *label;
    const char *from;
    uint8_t register_kind;
    uint8_t mirror;
    uint8_t reserved[6];
} status_device_seed;

typedef struct status_mark_seed {
    const char *month;
    uint8_t item;
    uint8_t action;
    uint8_t subject;
    uint8_t report;
    uint32_t person;
    int64_t decided_utc;
    const char *note;
} status_mark_seed;

typedef struct status_close_seed {
    const char *month;
    uint32_t person;
    uint8_t closes;
    uint8_t reopens;
    int64_t closed_utc;
    books_month_figures figures;
} status_close_seed;

bool status_open(void);
evtest_kit *status_kit(void);
bankbook_book *status_book(void);
monthend_months *status_months(void);
recon_matches *status_matches(void);
fiscal_book *status_fiscal(void);
money_ledger_shared_ledger *status_ledger(void);
money_invoices_slice *status_invoices(void);
money_sales_shared_sales *status_sales(void);
money_venue_venue *status_venue(void);
int32_t status_day(const char *text);
int64_t status_utc(const char *day, int32_t second);
void status_set_time(int64_t time_us);
void status_set_now(const char *day, int32_t second);
uint8_t status_account(const status_account_seed *seed);
uint16_t status_statement(const status_statement_seed *seed);
uint8_t status_device(const status_device_seed *seed);
void status_person(uint32_t number, const char *name);
void status_mark(const status_mark_seed *seed);
void status_closed(const status_close_seed *seed);

books_answered status_answered(uint16_t tool, uint8_t outcome);
books_answered status_read(const char *month);
books_answered status_confirm(const char *month, uint8_t item, uint8_t mark, uint8_t outcome);

evtest_rc status_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes, bool stored);
bool status_rendered(core_str_t *text, bool *is_error);
bool status_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error);
uint32_t status_outputs(void);
const char *status_text(const books_answered *answered, const char *tail, bool *is_error);
const char *status_says(const books_answered *answered, const char *tail);
bool status_error_is(const books_answered *answered, const char *tail, const char *expected);
bool status_broken_reply(const books_answered *answered, const char *tail, bool stored);
const char *status_row(const char *text, size_t index);
size_t status_rows(const char *text);
void status_direct_run(const books_answered *answered, const status_direct *given, status_capture *capture);
bool status_listed(const char *month);
const monthcheck_list *status_list(void);
monthcheck_inputs status_inputs(void);
const char *status_inject(const books_answered *answered, const monthcheck_list *list, const char *tail);

#endif
