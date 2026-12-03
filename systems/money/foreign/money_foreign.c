#include "systems/money/foreign/money_foreign.h"

static const ev_entry *const money_foreign_entries[] = {
    &call_request_2_entry,
    &endpoints_verdict_entry,
    &calendar_event_set_entry,
    &calendar_event_named_entry,
    &calendar_event_slugged_entry,
    &calendar_event_removed_entry,
    &calendar_event_series_set_entry,
    &people_added_entry,
    &people_named_entry,
    &people_email_set_entry,
    &people_removed_entry,
    &staff_shifts_position_set_entry,
    &staff_shifts_defaults_set_entry,
    &staff_shifts_row_set_entry,
    &staff_shifts_row_dropped_entry,
    &staff_shifts_event_frozen_entry,
    &notify_raise_entry,
    &notify_opened_entry,
    &notify_rejected_entry,
};

const ev_catalog money_foreign = {
    .name = "money.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = money_foreign_entries,
    .entry_count = sizeof money_foreign_entries / sizeof money_foreign_entries[0],
};
