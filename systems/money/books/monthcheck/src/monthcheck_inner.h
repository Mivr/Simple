#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_SRC_MONTHCHECK_INNER_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_SRC_MONTHCHECK_INNER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/monthcheck/src/monthcheck_glue.h"

enum {
    MONTHCHECK_EVENTS_PER_NIGHT = 4,
    MONTHCHECK_SHIFTS_PER_EVENT = 12,
    MONTHCHECK_MICROSECONDS = 1000000,
    MONTHCHECK_WORD_BITS = 64,
    MONTHCHECK_MONTHS_A_YEAR = 12,
    MONTHCHECK_FIRST_YEAR = 2000,
    MONTHCHECK_CLOSES_AT = 4
};

typedef struct {
    const monthcheck_inputs *inputs;
    int32_t month;
    int32_t last_day;
    int32_t next_month;
} monthcheck_scope;

typedef struct {
    int32_t needed_from;
    int32_t needed_to;
    int32_t first_gap_day;
    int32_t balance_break_day;
    int64_t closing_cents;
    uint16_t incomplete_statement;
    uint16_t no_file_statement;
    uint8_t in_order;
    uint8_t closed_not_zero;
} monthcheck_coverage;

typedef struct {
    const char *lead;
    const char *rest;
    int64_t amount_cents;
    int32_t month;
    uint16_t kind;
    uint8_t closes;
    uint8_t reserved;
} monthcheck_month_raise;

typedef struct {
    uint32_t staffed;
    uint32_t unfixed;
    int64_t pay_cents;
} monthcheck_tally;

typedef struct {
    uint32_t staffed;
    uint32_t unstaffed_night;
    int32_t unstaffed_day;
    uint32_t unfixed;
    int32_t unfixed_day;
    int64_t pay_cents;
} monthcheck_staffing;

int64_t monthcheck_sum(int64_t left, int64_t right);
bool monthcheck_add(int64_t left, int64_t right, int64_t *sum);
bool monthcheck_subtract(int64_t left, int64_t right, int64_t *difference);
uint64_t monthcheck_magnitude(int64_t value);
bool monthcheck_month_first(int32_t month_day);
bool monthcheck_now_s(const ev_head *head, int64_t *now_s);
int64_t monthcheck_seconds(const ev_head *head);

uint32_t monthcheck_accounts_used(const monthcheck_bank *bank);
uint32_t monthcheck_statements_used(const monthcheck_bank *bank);
uint32_t monthcheck_lines_used(const monthcheck_bank *bank);
const monthcheck_account *monthcheck_account_of(const monthcheck_bank *bank, uint32_t account);
bool monthcheck_active(const monthcheck_bank *bank, uint32_t account, int32_t from_day, int32_t to_day);
bool monthcheck_coverage_of(const monthcheck_bank *bank, uint32_t account, int32_t month_day,
                            monthcheck_coverage *result);
bool monthcheck_line_euro(const monthcheck_bank *bank, uint32_t line, int64_t *euro);
recon_line monthcheck_recon_line(const monthcheck_bank *bank, uint32_t line);

bool monthcheck_mark_valid(const books_monthend_marked *event, int64_t decided_s);
bool monthcheck_text_valid(const char *text, size_t capacity, size_t least, size_t most);
bool monthcheck_month_valid(int32_t month_day, int64_t decided_s);

bool monthcheck_scope_of(const monthcheck_inputs *inputs, int32_t month_day, monthcheck_scope *result);
bool monthcheck_waived(const monthcheck_scope *scope, uint8_t item, uint8_t subject, uint8_t report);
bool monthcheck_confirmed(const monthcheck_scope *scope, uint8_t item, int64_t after_s);
void monthcheck_open(monthcheck_item *item, uint8_t code, uint32_t subject);
void monthcheck_take_gap(monthcheck_item *item, const monthcheck_item *gap);
void monthcheck_not_set_up(const monthcheck_scope *scope, uint8_t code, monthcheck_item *item);
void monthcheck_settle(const monthcheck_scope *scope, uint8_t item_kind, bool used_waiver, monthcheck_item *item);
bool monthcheck_month_closed(const monthcheck_scope *scope);
bool monthcheck_any_account(const monthcheck_scope *scope);

bool monthcheck_account_failing(const monthcheck_scope *scope, uint32_t account, monthcheck_item *gap);
bool monthcheck_item_statements(const monthcheck_scope *scope, monthcheck_item *item);
bool monthcheck_device_failing(const monthcheck_scope *scope, uint8_t device, bool *waiver_used,
                               monthcheck_item *gap);
bool monthcheck_item_fiscal(const monthcheck_scope *scope, monthcheck_item *item);
bool monthcheck_item_invoices(const monthcheck_scope *scope, monthcheck_item *item);
bool monthcheck_open_money(const monthcheck_scope *scope, recon_open *result);
bool monthcheck_item_matched(const monthcheck_scope *scope, monthcheck_item *item);
bool monthcheck_item_cash(const monthcheck_scope *scope, monthcheck_item *item);
bool monthcheck_item_shifts(const monthcheck_scope *scope, monthcheck_item *item);
void monthcheck_tally_event(const money_venue_venue *venue, const money_venue_shifts_event *event,
                            monthcheck_tally *tally);
bool monthcheck_staffing_of(const monthcheck_scope *scope, monthcheck_staffing *result);
int32_t monthcheck_invoice_month(const money_invoices_slice *slice, uint32_t invoice);
bool monthcheck_changed(const monthcheck_scope *scope);

bool monthcheck_pair_bit(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t *bit);
bool monthcheck_free_pair(const monthcheck_raises *raises, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
bool monthcheck_pending_room(const monthcheck_raises *raises);
const monthcheck_pending *monthcheck_pending_by_seq(const monthcheck_raises *raises, uint64_t seq);
void monthcheck_subject_month(uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t offset, int32_t month_day);
void monthcheck_numbered_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], uint8_t number, int32_t month);
void monthcheck_month_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], int32_t month, uint8_t closes);
bool monthcheck_raise_numbered(ev_out *result, uint16_t kind, uint8_t number, int32_t month);
bool monthcheck_raise_month(ev_out *result, const monthcheck_month_raise *month_raise);

#endif
