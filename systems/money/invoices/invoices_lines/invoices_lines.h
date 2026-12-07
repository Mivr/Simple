#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_LINES_INVOICES_LINES_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_LINES_INVOICES_LINES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { INVOICES_LINES_SHAPE_HEAD = 1, INVOICES_LINES_SHAPE_LINE = 2, INVOICES_LINES_SHAPE_TEXT = 3 };

enum {
    INVOICES_LINES_KEY_DATE = 1,
    INVOICES_LINES_KEY_TIME = 2,
    INVOICES_LINES_KEY_AMOUNT = 3,
    INVOICES_LINES_KEY_COUNT = 4,
    INVOICES_LINES_KEY_NAME = 5,
    INVOICES_LINES_KEY_ID = 6,
    INVOICES_LINES_KEY_TEXT = 7,
    INVOICES_LINES_KEY_CODE = 8,
    INVOICES_LINES_KEY_HASH = 9,
    INVOICES_LINES_KEY_SIZE = 10
};

enum {
    INVOICES_LINES_FIELD_COUNT = 20,
    INVOICES_LINES_MIME_COUNT = 5,
    INVOICES_LINES_CURRENCY_ROWS = 13,
    INVOICES_LINES_LAST_DAY = 84005,
    INVOICES_LINES_SECONDS_PER_DAY = 86400,
    INVOICES_LINES_SECONDS_PER_HOUR = 3600,
    INVOICES_LINES_SECONDS_PER_MINUTE = 60,
    INVOICES_LINES_MICROSECONDS = 1000000,
    INVOICES_LINES_CHECKSUM_HEX = 32,
    INVOICES_LINES_TIME_BYTES = 16,
    INVOICES_LINES_PERCENT = 100,
    INVOICES_LINES_NEARLY_FULL_PERCENT = 10
};

typedef struct invoices_lines_world {
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    const money_bank_bank *bank;
    const money_venue_venue *venue;
    int32_t today;
    uint32_t reserved;
} invoices_lines_world;

typedef struct invoices_lines_ref {
    uint32_t invoice;
    uint8_t field;
    uint8_t reserved[3];
} invoices_lines_ref;

int64_t invoices_lines_seconds_of(int64_t time_us);
int64_t invoices_lines_add(int64_t left, int64_t right);
void invoices_lines_put_count(rows *builder, uint64_t count, const char *one, const char *many);
void invoices_lines_put_number(rows *builder, uint64_t value);
void invoices_lines_put_id(rows *builder, uint64_t value);
void invoices_lines_put_date(rows *builder, int64_t day);
void invoices_lines_put_time(rows *builder, int64_t utc);
void invoices_lines_put_cents(rows *builder, int64_t cents);
void invoices_lines_put_euro(rows *builder, int64_t cents);
void invoices_lines_put_currency(rows *builder, uint16_t currency);
void invoices_lines_put_amount(rows *builder, int64_t cents, uint16_t currency, bool with_euro);
void invoices_lines_put_hex(rows *builder, const uint8_t *bytes, size_t count);
void invoices_lines_put_user(rows *builder, core_str_t value);
void invoices_lines_put_or(rows *builder, core_str_t value, bool missing, const char *fallback);
void invoices_lines_put_person(rows *builder, const invoices_lines_world *world, uint32_t person);
void invoices_lines_put_field_names(rows *builder, uint32_t fields);

core_str_t invoices_lines_field_name(uint8_t field);
core_str_t invoices_lines_method_name(uint8_t method);
core_str_t invoices_lines_kind_name(uint8_t kind);
core_str_t invoices_lines_mime_name(uint8_t mime);
core_str_t invoices_lines_currency_code(uint16_t currency);
uint16_t invoices_lines_missing_bit(uint8_t field);
size_t invoices_lines_text_limit(uint8_t field);
uint32_t invoices_lines_incomplete_fields(uint16_t text_missing);

core_str_t invoices_lines_text(const invoices_lines_world *world, uint32_t invoice, uint8_t field);
bool invoices_lines_text_missing(const invoices_lines_world *world, uint32_t invoice, uint8_t field);
void invoices_lines_put_note(rows *builder, const invoices_lines_world *world, uint32_t invoice, uint8_t field);
void invoices_lines_put_text_field(rows *builder, const invoices_lines_world *world, invoices_lines_ref ref, const char *fallback);
void invoices_lines_put_code(rows *builder, const invoices_lines_world *world, uint32_t invoice, uint8_t field);

money_invoices_link invoices_lines_link_of(const invoices_lines_world *world, uint32_t invoice);
uint8_t invoices_lines_request_status(const invoices_lines_world *world, uint32_t request);
bool invoices_lines_entry_live(const invoices_lines_world *world, uint32_t entry);
uint8_t invoices_lines_pay_state(const invoices_lines_world *world, uint32_t invoice);
void invoices_lines_put_request_word(rows *builder, uint8_t status);
void invoices_lines_put_state(rows *builder, const invoices_lines_world *world, uint32_t invoice);
void invoices_lines_put_pay(rows *builder, const invoices_lines_world *world, uint32_t invoice);
void invoices_lines_put_due(rows *builder, const invoices_lines_world *world, uint32_t invoice);

void invoices_lines_put_file_line(rows *builder, const invoices_lines_world *world, uint32_t invoice);
void invoices_lines_put_invoice_line(rows *builder, const invoices_lines_world *world, uint32_t invoice);
void invoices_lines_put_checks(rows *builder, const invoices_lines_world *world, uint32_t invoice);
void invoices_lines_put_warning(rows *builder, const invoices_lines_world *world);
uint32_t invoices_lines_warning_bytes(rows *builder, const invoices_lines_world *world);
void invoices_lines_put_iban_warning(rows *builder);

#endif
