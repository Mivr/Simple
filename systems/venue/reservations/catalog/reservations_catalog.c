#include "systems/venue/reservations/catalog/reservations_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_entry *const reservations_entries[] = {
    &reservations_put_entry, &reservations_put_cancelled_entry, &reservations_drop_entry,
    &reservations_apply_entry, &reservations_fail_entry, &reservations_set_entry,
    &reservations_cancelled_at_entry, &reservations_text_set_entry, &reservations_removed_entry,
    &reservations_changed_outside_entry, &reservations_requested_entry, &reservations_applied_entry,
    &reservations_failed_entry, &reservations_change_forgotten_entry, &reservations_rejected_entry,
    &reservations_book_entry, &reservations_update_entry, &reservations_cancel_entry,
    &reservations_reinstate_entry, &reservations_answered_entry, &clock_tick_entry,
    &call_asked_entry, &call_reply_entry, &declare_row_entry, &clock_wake_entry};

static const ev_catalog *const reservations_libraries[] = {&clock_library, &call_library,
                                                           &declare_library};

const ev_catalog reservations_catalog = {
    .name = "venue.reservations",
    .scope = RESERVATIONS_SCOPE,
    .entries = reservations_entries,
    .entry_count = sizeof reservations_entries / sizeof reservations_entries[0],
    .libraries = reservations_libraries,
    .library_count = sizeof reservations_libraries / sizeof reservations_libraries[0],
};
