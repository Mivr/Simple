#include <string.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/staff/shifts/tests/shifts_calendar.h"

static void name_kinds(shifts_calendar_foreign *foreign, uint16_t count) {
    foreign->event_set = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS;
    foreign->event_set += count;
    foreign->event_series_set = foreign->event_set;
    foreign->event_series_set++;
    foreign->event_removed = foreign->event_series_set;
    foreign->event_removed++;
}

bool shifts_calendar_foreign_open(shifts_calendar_foreign *foreign, const ev_catalog *base) {
    uint16_t count = base == NULL ? 0 : base->entry_count;
    memset(foreign, 0, sizeof *foreign);
    if (count > SHIFTS_CALENDAR_BASE_CAP) return false;
    if (count > 0) memcpy(foreign->entries, base->entries, count * sizeof foreign->entries[0]);
    foreign->entries[count] = &calendar_event_set_entry;
    foreign->entries[count + 1u] = &calendar_event_series_set_entry;
    foreign->entries[count + 2u] = &calendar_event_removed_entry;
    foreign->catalog = (ev_catalog){.name = base == NULL ? "venue.foreign" : base->name, .scope = EV_SCOPE_FOREIGN,
                                    .entries = foreign->entries, .entry_count = count};
    foreign->catalog.entry_count += SHIFTS_CALENDAR_ENTRIES;
    if (base != NULL) {
        foreign->catalog.libraries = base->libraries;
        foreign->catalog.library_count = base->library_count;
    }
    name_kinds(foreign, count);
    return true;
}
