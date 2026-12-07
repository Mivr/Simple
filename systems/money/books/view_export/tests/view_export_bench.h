#ifndef SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_TESTS_VIEW_EXPORT_BENCH_H
#define SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_TESTS_VIEW_EXPORT_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/books/view_export/view_export.h"

enum {
    EXPORT_SYSTEM = 2,
    EXPORT_SLOT = 5,
    EXPORT_CAPTURE_BYTES = 70000,
    EXPORT_EUR = 978,
    EXPORT_BGN = 975,
    EXPORT_PERSON = 41,
    EXPORT_ROW_MAX = 4096
};

extern const char export_not_available[];

typedef struct export_capture {
    unsigned char bytes[EXPORT_CAPTURE_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint16_t spare;
    uint32_t reserves;
    uint32_t commits;
} export_capture;

typedef struct export_direct {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint8_t without;
    bool without_scratch;
    uint8_t reserved[2];
} export_direct;

typedef struct export_line_seed {
    uint8_t account;
    uint8_t kind;
    uint16_t rows;
    const char *booked;
    const char *value;
    int64_t amount_cents;
    int64_t balance_cents;
    const char *name;
    const char *party;
    const char *reference;
    const char *ref;
} export_line_seed;

typedef struct export_device_seed {
    const char *label;
    const char *serial;
    const char *from;
    uint8_t vendor;
    uint8_t register_kind;
    uint8_t mirror;
    uint8_t reserved;
    uint16_t pos_register;
    uint16_t spare;
} export_device_seed;

typedef struct export_entry_seed {
    const char *night;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t flags;
    int32_t amount_cents;
    const char *counterparty;
} export_entry_seed;

typedef struct export_invoice_seed {
    const char *issued;
    const char *tax;
    const char *due;
    const char *eik;
    const char *number;
    const char *supplier;
    const char *vat_no;
    const char *path;
    const char *drive_id;
    int32_t net_cents;
    int32_t vat_cents;
    int32_t gross_cents;
    uint16_t currency;
    uint8_t kind;
    uint8_t mime;
    uint8_t paid_by;
    uint8_t reserved[3];
    uint32_t paid_ref;
} export_invoice_seed;

bool export_open(void);
evtest_kit *export_kit(void);
monthend_months *export_months(void);
bankbook_book *export_book(void);
recon_matches *export_matches(void);
fiscal_book *export_fiscal(void);
money_ledger_shared_ledger *export_ledger(void);
money_invoices_slice *export_invoices(void);
money_sales_shared_sales *export_sales(void);
money_venue_venue *export_venue(void);
int32_t export_day(const char *text);
int64_t export_utc(const char *day, int32_t second);

uint8_t export_account(const char *label, uint16_t currency, const char *iban);
uint16_t export_statement(uint8_t account, const char *until, int64_t closing_cents, uint32_t file);
uint32_t export_line(const export_line_seed *seed);
void export_allocate(uint32_t line, int64_t euro_cents);
uint8_t export_device(const export_device_seed *seed);
void export_report(const books_fiscal_report_set *report);
uint32_t export_entry(const export_entry_seed *seed);
uint32_t export_count(const char *night, int32_t counted_cents, int64_t book_cents);
uint32_t export_invoice(const export_invoice_seed *seed);
uint32_t export_match(const char *month, uint16_t flags);
void export_member(uint32_t match, const recon_member *given);
void export_note(uint32_t match, const char *note);
void export_person(uint32_t number, const char *name);
void export_waive(const char *month, const monthend_mark_row *mark);
void export_closed(const char *month, int64_t closed_utc, const books_month_figures *figures);
void export_class(const char *eik, uint8_t class_kind);
bool export_receipt(const char *night, uint8_t reg, int32_t cash_cents, int32_t card_cents);

books_answered export_answered(uint16_t tool, uint8_t outcome);
books_answered export_read(const char *month, uint8_t part, uint32_t offset);
books_answered export_refused(const char *month);

evtest_rc export_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes);
bool export_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error);
uint32_t export_outputs(void);
bool export_rendered(core_str_t *text, bool *is_error);
const char *export_text(const books_answered *answered, const char *tail, bool *is_error);
const char *export_says(const books_answered *answered);
bool export_error_is(const books_answered *answered, const char *tail, const char *expected);
bool export_broken_reply(const books_answered *answered, const char *tail);
const char *export_row(const char *text, size_t index);
size_t export_rows(const char *text);
void export_direct_run(const books_answered *answered, const export_direct *given, export_capture *capture);

#endif
