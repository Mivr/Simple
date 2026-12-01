#ifndef MONTHCHECK_INTERNAL_H
#define MONTHCHECK_INTERNAL_H

#include "systems/club/books/monthcheck/monthcheck.h"

enum { MONTHCHECK_EVENTS_PER_NIGHT = 4, MONTHCHECK_SHIFTS_PER_EVENT = 12 };

typedef struct {
    const monthcheck_inputs_t *inputs;
    int32_t month;
    int32_t last_day;
    int32_t next_month;
} monthcheck_scope_t;

typedef struct {
    uint32_t staffed;
    uint32_t unfixed;
    int64_t pay_cents;
} monthcheck_tally_t;

typedef struct {
    uint32_t staffed;
    uint32_t unstaffed_night;
    int32_t unstaffed_day;
    uint32_t unfixed;
    int32_t unfixed_day;
    int64_t pay_cents;
} monthcheck_staffing_t;

bool monthcheck_scope_of(const monthcheck_inputs_t *inputs, int32_t month_day, monthcheck_scope_t *out);
bool monthcheck_waived(const monthcheck_scope_t *scope, uint8_t item, uint8_t subject, uint8_t report);
bool monthcheck_confirmed(const monthcheck_scope_t *scope, uint8_t item, int64_t after_utc);
void monthcheck_open(monthcheck_item_t *item, uint8_t code, uint32_t subject);
void monthcheck_not_set_up(const monthcheck_scope_t *scope, uint8_t code, monthcheck_item_t *item);
bool monthcheck_any_account(const monthcheck_scope_t *scope);
bool monthcheck_any_device(const monthcheck_scope_t *scope);
void monthcheck_settle(const monthcheck_scope_t *scope, uint8_t item_kind, bool used_waiver, monthcheck_item_t *item);

bool monthcheck_account_failing(const monthcheck_scope_t *scope, uint8_t account, monthcheck_item_t *gap);
bool monthcheck_item_statements(const monthcheck_scope_t *scope, monthcheck_item_t *item);
bool monthcheck_device_failing(const monthcheck_scope_t *scope, uint8_t device, bool *waiver_used,
                               monthcheck_item_t *gap);
bool monthcheck_item_fiscal(const monthcheck_scope_t *scope, monthcheck_item_t *item);
bool monthcheck_item_invoices(const monthcheck_scope_t *scope, monthcheck_item_t *item);
bool monthcheck_item_matched(const monthcheck_scope_t *scope, monthcheck_item_t *item);
bool monthcheck_item_cash(const monthcheck_scope_t *scope, monthcheck_item_t *item);
bool monthcheck_item_shifts(const monthcheck_scope_t *scope, monthcheck_item_t *item);
void monthcheck_tally_event(const shifts_slice_t *shifts, const shifts_event_t *event, monthcheck_tally_t *tally);
bool monthcheck_staffing(const monthcheck_scope_t *scope, monthcheck_staffing_t *out);
bool monthcheck_unmirrored_device(const monthcheck_scope_t *scope, uint8_t *device);
int32_t monthcheck_invoice_month(const invoices_slice_t *slice, uint32_t invoice);
bool monthcheck_month_closed(const monthcheck_scope_t *scope);
bool monthcheck_changed(const monthcheck_scope_t *scope);
#endif
