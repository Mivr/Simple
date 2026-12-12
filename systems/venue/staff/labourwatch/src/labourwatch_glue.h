#ifndef SYSTEMS_VENUE_STAFF_LABOURWATCH_SRC_LABOURWATCH_GLUE_H
#define SYSTEMS_VENUE_STAFF_LABOURWATCH_SRC_LABOURWATCH_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/labourwatch/labourwatch.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    LABOURWATCH_SLOT_NOTIFY_RAISE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    LABOURWATCH_SLOT_NOTIFY_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    LABOURWATCH_SLOT_NOTIFY_REJECTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    LABOURWATCH_SLOT_EVENT_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + LABOURWATCH_BIND_EVENT_SET,
    LABOURWATCH_SLOT_EVENT_REMOVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + LABOURWATCH_BIND_EVENT_REMOVED,
    LABOURWATCH_SLOT_EVENT_SERIES_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + LABOURWATCH_BIND_EVENT_SERIES_SET
};

enum { LABOURWATCH_RAISE_BYTES = 32, LABOURWATCH_REFUSAL_BYTES = 24 };

_Static_assert(sizeof(notify_raise) == LABOURWATCH_RAISE_BYTES, "notify.raise is 32 bytes");
_Static_assert(sizeof(staff_raise_refusal) == LABOURWATCH_REFUSAL_BYTES, "staff.raise_refused is 24 bytes");

const labourwatch_raises *labourwatch_read_raises(const ev_view *view);
const contracts_book *labourwatch_read_contracts(const ev_view *view);
const shifts_roster *labourwatch_read_roster(const ev_view *view);
const venue_calendar_calendar *labourwatch_read_calendar(const ev_view *view);
const venue_money_money *labourwatch_read_money(const ev_view *view);

unsigned char *labourwatch_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes);
bool labourwatch_emit_raise_refused(ev_out *out, const staff_raise_refusal *event);

void labourwatch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void labourwatch_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void labourwatch_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void labourwatch_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out);
void labourwatch_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out);
void labourwatch_on_contract_set(const ev_view *view, const ev_head *head, const staff_contract *event, ev_out *out);
void labourwatch_on_role_set(const ev_view *view, const ev_head *head, const staff_role *event, ev_out *out);
void labourwatch_on_approved(const ev_view *view, const ev_head *head, const staff_approval *event, ev_out *out);
void labourwatch_on_planned_set(const ev_view *view, const ev_head *head, const staff_planned *event, ev_out *out);
void labourwatch_on_position_set(const ev_view *view, const ev_head *head, const staff_position *event, ev_out *out);
void labourwatch_on_defaults_set(const ev_view *view, const ev_head *head, const staff_defaults *event, ev_out *out);
void labourwatch_on_row_set(const ev_view *view, const ev_head *head, const staff_shift_row *event, ev_out *out);
void labourwatch_on_row_dropped(const ev_view *view, const ev_head *head, const staff_row_drop *event, ev_out *out);
void labourwatch_on_event_frozen(const ev_view *view, const ev_head *head, const staff_frozen *event, ev_out *out);
void labourwatch_on_event_set(const ev_view *view, const ev_head *head, const calendar_event_set *event, ev_out *out);
void labourwatch_on_event_removed(const ev_view *view, const ev_head *head, const calendar_drop_event *event, ev_out *out);
void labourwatch_on_event_series_set(const ev_view *view, const ev_head *head, const calendar_put_event_series *event, ev_out *out);
void labourwatch_on_device_set(const ev_view *view, const ev_head *head, const books_fiscal_device_set *event,
                               ev_out *out);
void labourwatch_on_sales_night(const ev_view *view, const ev_head *head, const money_sales_night_figures *event, ev_out *out);

void labourwatch_raises_on_raise(labourwatch_raises *state, const ev_head *head, const notify_raise *event,
                                 ev_bytes tail);
void labourwatch_raises_on_opened(labourwatch_raises *state, const ev_head *head, const notify_opened *event,
                                  ev_bytes tail);
void labourwatch_raises_on_rejected(labourwatch_raises *state, const ev_head *head, const notify_rejected *event);
void labourwatch_raises_on_raise_refused(labourwatch_raises *state, const ev_head *head,
                                         const staff_raise_refusal *event);
void labourwatch_raises_on_started(labourwatch_raises *state, const ev_head *head, const ev_started *event);
void labourwatch_raises_on_clock_tick(labourwatch_raises *state, const ev_head *head, const clock_tick *event);
void labourwatch_raises_on_clock_wake(labourwatch_raises *state, const ev_head *head, const clock_wake *event);

#endif
