#ifndef SYSTEMS_MONEY_INVOICES_VIEW_LIST_SRC_VIEW_LIST_GLUE_H
#define SYSTEMS_MONEY_INVOICES_VIEW_LIST_SRC_VIEW_LIST_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/invoices/view_list/view_list.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    VIEW_LIST_FIELD_COUNT = 20,
    VIEW_LIST_MIME_COUNT = 5,
    VIEW_LIST_CURRENCY_ROWS = 13,
    VIEW_LIST_LAST_DAY = 84005,
    VIEW_LIST_SECONDS_PER_DAY = 86400,
    VIEW_LIST_SECONDS_PER_HOUR = 3600,
    VIEW_LIST_SECONDS_PER_MINUTE = 60,
    VIEW_LIST_MICROSECONDS = 1000000,
    VIEW_LIST_CHECKSUM_HEX = 32,
    VIEW_LIST_TIME_BYTES = 16,
    VIEW_LIST_PERCENT = 100,
    VIEW_LIST_ENTRY_NIGHT_NONE = 0
};

typedef struct {
    const invoices_answered_list *answered;
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    const money_bank_bank *bank;
    const money_venue_venue *venue;
    view_list_scratch *scratch;
    core_str_t text;
    core_str_t supplier;
    int32_t today;
    uint32_t reserved;
} view_list_subject;

typedef struct {
    uint32_t invoice;
    uint8_t field;
    uint8_t reserved[3];
} view_list_ref;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_list_plan;

typedef struct {
    int64_t euro_cents;
    uint32_t invoices;
    uint32_t other;
    uint32_t duplicates;
    uint32_t groups;
    uint32_t matched;
    uint8_t status;
    uint8_t reserved[7];
} view_list_totals;

typedef struct {
    uint8_t status;
    int32_t from_day;
    int32_t to_day;
    core_str_t supplier;
} view_list_filter;

unsigned char *view_list_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const money_invoices_slice *view_list_read_invoices(const ev_view *view);
const money_ledger_shared_ledger *view_list_read_ledger(const ev_view *view);
const money_bank_bank *view_list_read_bank(const ev_view *view);
const money_venue_venue *view_list_read_venue(const ev_view *view);

void view_list_on_answered_list(const ev_view *view, const ev_head *head, const invoices_answered_list *event, ev_out *out);
view_list_plan view_list_plan_for(const view_list_subject *subject, uint32_t tail_bytes);
bool view_list_holds(const view_list_subject *subject);
bool view_list_refusal_needs_record(uint16_t tool, uint8_t reason);

void view_list_put_refusal(rows *builder, const char *what, uint8_t reason);
void view_list_put_request_active(rows *builder, const view_list_subject *subject, bool in_request_words);

void view_list_fill_bad_arguments(rows *builder, const void *subject);
void view_list_fill_broken(rows *builder, const void *subject);
void view_list_fill_list(rows *builder, const void *subject);
void view_list_fill_get(rows *builder, const void *subject);
void view_list_fill_correct(rows *builder, const void *subject);
void view_list_fill_correct_refused(rows *builder, const void *subject);
void view_list_fill_link(rows *builder, const void *subject);
void view_list_fill_link_refused(rows *builder, const void *subject);
void view_list_fill_unlink(rows *builder, const void *subject);
void view_list_fill_unlink_refused(rows *builder, const void *subject);
void view_list_fill_mark(rows *builder, const void *subject);
void view_list_fill_mark_refused(rows *builder, const void *subject);

int64_t view_list_seconds_of(int64_t time_us);
int64_t view_list_add(int64_t left, int64_t right);
void view_list_put_count(rows *builder, uint64_t count, const char *one, const char *many);
void view_list_put_number(rows *builder, uint64_t value);
void view_list_put_id(rows *builder, uint64_t value);
void view_list_put_date(rows *builder, int64_t day);
void view_list_put_time(rows *builder, int64_t utc);
void view_list_put_cents(rows *builder, int64_t cents);
void view_list_put_euro(rows *builder, int64_t cents);
void view_list_put_currency(rows *builder, uint16_t currency);
void view_list_put_amount(rows *builder, int64_t cents, uint16_t currency, bool with_euro);
void view_list_put_hex(rows *builder, const uint8_t *bytes, size_t count);
void view_list_put_user(rows *builder, core_str_t value);
void view_list_put_or(rows *builder, core_str_t value, bool missing, const char *fallback);
void view_list_put_person(rows *builder, const view_list_subject *subject, uint32_t person);
void view_list_put_field_names(rows *builder, uint32_t fields);

core_str_t view_list_field_name(uint8_t field);
core_str_t view_list_method_name(uint8_t method);
core_str_t view_list_kind_name(uint8_t kind);
core_str_t view_list_mime_name(uint8_t mime);
core_str_t view_list_currency_code(uint16_t currency);
uint16_t view_list_missing_bit(uint8_t field);
size_t view_list_text_limit(uint8_t field);
uint32_t view_list_incomplete_fields(uint16_t text_missing);

core_str_t view_list_text(const view_list_subject *subject, uint32_t invoice, uint8_t field);
bool view_list_text_missing(const view_list_subject *subject, uint32_t invoice, uint8_t field);
void view_list_put_note(rows *builder, const view_list_subject *subject, uint32_t invoice, uint8_t field);
void view_list_put_text_field(rows *builder, const view_list_subject *subject, view_list_ref ref, const char *fallback);
void view_list_put_code(rows *builder, const view_list_subject *subject, uint32_t invoice, uint8_t field);

money_invoices_link view_list_link_of(const view_list_subject *subject, uint32_t invoice);
uint8_t view_list_request_status(const view_list_subject *subject, uint32_t request);
bool view_list_entry_live(const view_list_subject *subject, uint32_t entry);
uint8_t view_list_pay_state(const view_list_subject *subject, uint32_t invoice);
void view_list_put_request_word(rows *builder, uint8_t status);
void view_list_put_state(rows *builder, const view_list_subject *subject, uint32_t invoice);
void view_list_put_pay(rows *builder, const view_list_subject *subject, uint32_t invoice);
void view_list_put_due(rows *builder, const view_list_subject *subject, uint32_t invoice);

void view_list_put_file_line(rows *builder, const view_list_subject *subject, uint32_t invoice);
void view_list_put_invoice_line(rows *builder, const view_list_subject *subject, uint32_t invoice);
void view_list_put_checks(rows *builder, const view_list_subject *subject, uint32_t invoice);
void view_list_put_warning(rows *builder, const view_list_subject *subject);
uint32_t view_list_warning_bytes(rows *builder, const view_list_subject *subject);
void view_list_put_iban_warning(rows *builder);
void view_list_put_field_lines(rows *builder, const view_list_subject *subject, uint32_t invoice);

void view_list_put_cash_entry(rows *builder, const view_list_subject *subject, uint32_t entry, bool show_voided);
void view_list_put_cash_candidates(rows *builder, const view_list_subject *subject, uint32_t invoice);
void view_list_put_entry_check(rows *builder, const view_list_subject *subject, uint32_t entry);
int64_t view_list_linked_euro(const view_list_subject *subject, uint32_t entry);

bool view_list_matches(const view_list_subject *subject, const view_list_filter *filter, uint32_t invoice);
view_list_filter view_list_filter_of(const view_list_subject *subject);
view_list_totals view_list_gather(const view_list_subject *subject, const view_list_filter *filter);
void view_list_put_totals(rows *builder, const view_list_subject *subject, const view_list_totals *totals);

#endif
