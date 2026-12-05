#include "systems/venue/calendar/catalog/calendar_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_entry *const calendar_entries[] = {
    &calendar_put_event_entry,        &calendar_put_name_entry,      &calendar_put_slug_entry,
    &calendar_put_brand_entry,        &calendar_drop_event_entry,    &calendar_put_event_series_entry,
    &calendar_put_series_entry,       &calendar_drop_series_entry,   &calendar_drop_event_gap_entry,
    &calendar_drop_series_gap_entry,  &calendar_event_set_entry,     &calendar_event_named_entry,
    &calendar_event_slugged_entry,    &calendar_brand_set_entry,     &calendar_event_removed_entry,
    &calendar_rejected_entry,         &calendar_event_series_set_entry, &calendar_series_set_entry,
    &calendar_series_removed_entry,   &calendar_answered_entry,      &clock_tick_entry,
    &call_asked_entry,                &call_reply_entry,             &declare_row_entry, &clock_wake_entry};

static const ev_catalog *const calendar_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog calendar_catalog = {
    .name = "venue.calendar",
    .scope = CALENDAR_SCOPE,
    .entries = calendar_entries,
    .entry_count = sizeof calendar_entries / sizeof calendar_entries[0],
    .libraries = calendar_libraries,
    .library_count = sizeof calendar_libraries / sizeof calendar_libraries[0],
};
