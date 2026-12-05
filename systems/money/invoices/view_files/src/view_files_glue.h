#ifndef SYSTEMS_MONEY_INVOICES_VIEW_FILES_SRC_VIEW_FILES_GLUE_H
#define SYSTEMS_MONEY_INVOICES_VIEW_FILES_SRC_VIEW_FILES_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/invoices/view_files/view_files.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    VIEW_FILES_FIELD_COUNT = 20,
    VIEW_FILES_MIME_COUNT = 5,
    VIEW_FILES_CURRENCY_ROWS = 13,
    VIEW_FILES_LAST_DAY = 84005,
    VIEW_FILES_SECONDS_PER_DAY = 86400,
    VIEW_FILES_SECONDS_PER_HOUR = 3600,
    VIEW_FILES_SECONDS_PER_MINUTE = 60,
    VIEW_FILES_MICROSECONDS = 1000000,
    VIEW_FILES_CHECKSUM_HEX = 32,
    VIEW_FILES_TIME_BYTES = 16,
    VIEW_FILES_PERCENT = 100
};

typedef struct {
    const invoices_answered_files *answered;
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    const money_bank_bank *bank;
    const money_venue_venue *venue;
    core_str_t text;
    core_str_t path;
    core_str_t drive_id;
    int32_t today;
    uint32_t reserved;
} view_files_subject;

typedef struct {
    uint32_t invoice;
    uint8_t field;
    uint8_t reserved[3];
} view_files_ref;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_files_plan;

unsigned char *view_files_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const money_invoices_slice *view_files_read_invoices(const ev_view *view);
const money_ledger_shared_ledger *view_files_read_ledger(const ev_view *view);
const money_bank_bank *view_files_read_bank(const ev_view *view);
const money_venue_venue *view_files_read_venue(const ev_view *view);

void view_files_on_answered_files(const ev_view *view, const ev_head *head, const invoices_answered_files *event, ev_out *out);
view_files_plan view_files_plan_for(const view_files_subject *subject, uint32_t tail_bytes);
bool view_files_holds(const view_files_subject *subject);

void view_files_put_refusal(rows *builder, const char *what, uint8_t reason);
void view_files_fill_bad_arguments(rows *builder, const void *subject);
void view_files_fill_broken(rows *builder, const void *subject);
void view_files_fill_file(rows *builder, const void *subject);
void view_files_fill_file_refused(rows *builder, const void *subject);
void view_files_fill_waiting(rows *builder, const void *subject);
void view_files_fill_reading(rows *builder, const void *subject);
void view_files_fill_reading_refused(rows *builder, const void *subject);

int64_t view_files_seconds_of(int64_t time_us);
void view_files_put_count(rows *builder, uint64_t count, const char *one, const char *many);
void view_files_put_number(rows *builder, uint64_t value);
void view_files_put_id(rows *builder, uint64_t value);
void view_files_put_date(rows *builder, int64_t day);
void view_files_put_time(rows *builder, int64_t utc);
void view_files_put_cents(rows *builder, int64_t cents);
void view_files_put_euro(rows *builder, int64_t cents);
void view_files_put_currency(rows *builder, uint16_t currency);
void view_files_put_amount(rows *builder, int64_t cents, uint16_t currency, bool with_euro);
void view_files_put_hex(rows *builder, const uint8_t *bytes, size_t count);
void view_files_put_user(rows *builder, core_str_t value);
void view_files_put_or(rows *builder, core_str_t value, bool missing, const char *fallback);
void view_files_put_person(rows *builder, const view_files_subject *subject, uint32_t person);
void view_files_put_field_names(rows *builder, uint32_t fields);

core_str_t view_files_field_name(uint8_t field);
core_str_t view_files_method_name(uint8_t method);
core_str_t view_files_kind_name(uint8_t kind);
core_str_t view_files_mime_name(uint8_t mime);
core_str_t view_files_currency_code(uint16_t currency);
uint16_t view_files_missing_bit(uint8_t field);
size_t view_files_text_limit(uint8_t field);
uint32_t view_files_incomplete_fields(uint16_t text_missing);

core_str_t view_files_text(const view_files_subject *subject, uint32_t invoice, uint8_t field);
bool view_files_text_missing(const view_files_subject *subject, uint32_t invoice, uint8_t field);
void view_files_put_note(rows *builder, const view_files_subject *subject, uint32_t invoice, uint8_t field);
void view_files_put_text_field(rows *builder, const view_files_subject *subject, view_files_ref ref, const char *fallback);
void view_files_put_code(rows *builder, const view_files_subject *subject, uint32_t invoice, uint8_t field);

uint8_t view_files_request_status(const view_files_subject *subject, uint32_t request);
bool view_files_entry_live(const view_files_subject *subject, uint32_t entry);
uint8_t view_files_pay_state(const view_files_subject *subject, uint32_t invoice);
void view_files_put_state(rows *builder, const view_files_subject *subject, uint32_t invoice);
void view_files_put_pay(rows *builder, const view_files_subject *subject, uint32_t invoice);
void view_files_put_due(rows *builder, const view_files_subject *subject, uint32_t invoice);

void view_files_put_file_line(rows *builder, const view_files_subject *subject, uint32_t invoice);
void view_files_put_invoice_line(rows *builder, const view_files_subject *subject, uint32_t invoice);
void view_files_put_checks(rows *builder, const view_files_subject *subject, uint32_t invoice);
void view_files_put_warning(rows *builder, const view_files_subject *subject);
uint32_t view_files_warning_bytes(rows *builder, const view_files_subject *subject);
void view_files_put_iban_warning(rows *builder);

#endif
