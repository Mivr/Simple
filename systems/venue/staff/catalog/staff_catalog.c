#include "systems/venue/staff/catalog/staff_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_entry *const staff_entries[] = {
    &staff_shifts_put_position_entry, &staff_shifts_put_defaults_entry, &staff_shifts_assign_entry,
    &staff_shifts_unassign_entry, &staff_shifts_add_entry, &staff_shifts_remove_entry,
    &staff_contracts_put_entry, &staff_contracts_put_role_entry, &staff_contracts_approve_entry,
    &staff_shifts_position_set_entry, &staff_shifts_defaults_set_entry, &staff_shifts_row_set_entry,
    &staff_shifts_row_dropped_entry, &staff_shifts_note_set_entry, &staff_shifts_event_frozen_entry,
    &staff_shifts_rejected_entry, &staff_contracts_contract_set_entry, &staff_contracts_role_set_entry,
    &staff_contracts_approved_entry, &staff_contracts_planned_set_entry, &staff_contracts_rejected_entry,
    &staff_raise_refused_entry, &staff_answered_shifts_entry, &staff_answered_report_entry,
    &staff_answered_records_entry, &clock_tick_entry, &call_asked_entry, &call_reply_entry, &declare_row_entry, &clock_wake_entry};

static const ev_catalog *const staff_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog staff_catalog = {
    .name = "venue.staff",
    .scope = STAFF_SCOPE,
    .entries = staff_entries,
    .entry_count = sizeof staff_entries / sizeof staff_entries[0],
    .libraries = staff_libraries,
    .library_count = sizeof staff_libraries / sizeof staff_libraries[0],
};
