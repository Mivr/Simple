#ifndef SYSTEMS_MONEY_MONEY_VIEW_CASH_WRITE_SRC_VIEW_CASH_WRITE_GLUE_H
#define SYSTEMS_MONEY_MONEY_VIEW_CASH_WRITE_SRC_VIEW_CASH_WRITE_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/view_cash_write/view_cash_write.h"

typedef struct {
    const money_answered_cash_write *answered;
    const money_ledger_shared_ledger *ledger;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
    view_cash_write_scratch *scratch;
    core_str_t text;
} view_cash_write_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_cash_write_plan;

typedef bool (*view_cash_write_visit)(const view_cash_write_subject *subject, const money_ledger_shared_view *row,
                                      void *context);

unsigned char *view_cash_write_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const money_ledger_shared_ledger *view_cash_write_read_ledger_shared(const ev_view *view);
const money_sales_shared_sales *view_cash_write_read_sales_shared(const ev_view *view);
const money_venue_venue *view_cash_write_read_venue(const ev_view *view);

void view_cash_write_on_answered_cash_write(const ev_view *view, const ev_head *head,
                                            const money_answered_cash_write *event, ev_out *out);
view_cash_write_plan view_cash_write_plan_for(const view_cash_write_subject *subject);

void view_cash_write_fill_text(rows *builder, const void *subject);
void view_cash_write_fill_broken(rows *builder, const void *subject);
void view_cash_write_fill_added(rows *builder, const void *subject);
void view_cash_write_fill_booked(rows *builder, const void *subject);
void view_cash_write_fill_voided(rows *builder, const void *subject);
void view_cash_write_fill_recorded(rows *builder, const void *subject);
void view_cash_write_fill_refused_add(rows *builder, const void *subject);
void view_cash_write_fill_refused_void(rows *builder, const void *subject);
void view_cash_write_fill_refused_count(rows *builder, const void *subject);

void view_cash_write_put_cents(rows *builder, int64_t cents);
void view_cash_write_put_signed(rows *builder, int64_t cents);
void view_cash_write_put_date(rows *builder, int32_t night);
void view_cash_write_put_weekday(rows *builder, int32_t night);
void view_cash_write_put_local_time(rows *builder, int64_t utc);
void view_cash_write_put_number(rows *builder, uint64_t number);
void view_cash_write_put_person(rows *builder, const view_cash_write_subject *subject, uint32_t person);
void view_cash_write_put_verdict(rows *builder, int64_t difference);
void view_cash_write_put_direction(rows *builder, uint8_t direction);
void view_cash_write_put_reference(rows *builder, const char *label, uint32_t identifier);
void view_cash_write_put_other(rows *builder, const char *what, uint8_t reason);
void view_cash_write_put_texts_full(rows *builder, const char *advice);
uint64_t view_cash_write_magnitude(int64_t value);
int64_t view_cash_write_saturating_add(int64_t first, int64_t second);

void view_cash_write_put_entry_line(rows *builder, const view_cash_write_subject *subject, uint32_t entry);
void view_cash_write_put_count_line(rows *builder, const view_cash_write_subject *subject,
                                    const money_ledger_shared_count_view *figures);

void view_cash_write_put_changed_counts(rows *builder, const view_cash_write_subject *subject, uint32_t entry,
                                        bool voiding);
void view_cash_write_put_balance_now(rows *builder, const view_cash_write_subject *subject);
void view_cash_write_put_nearly_full(rows *builder, const view_cash_write_subject *subject);
void view_cash_write_put_note_warning(rows *builder, bool note_missing);
void view_cash_write_put_entry_after(rows *builder, const view_cash_write_subject *subject, uint32_t entry);

void view_cash_write_each_row(const view_cash_write_subject *subject, int32_t from_night, view_cash_write_visit visit,
                              void *context);
bool view_cash_write_entry_row(const view_cash_write_subject *subject, uint32_t entry, money_ledger_shared_view *row);
uint32_t view_cash_write_first_count_after_night(const view_cash_write_subject *subject, int32_t night);
uint32_t view_cash_write_first_count_after_entry(const view_cash_write_subject *subject, uint32_t entry);
uint32_t view_cash_write_follow_counts(const view_cash_write_subject *subject, uint32_t entry, bool *more);

#endif
