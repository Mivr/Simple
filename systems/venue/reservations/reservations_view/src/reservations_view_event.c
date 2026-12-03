#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/reservations/reservations_view/src/reservations_view_glue.h"

static bool reservations_view_known(const venue_calendar_entry *entry) {
    return entry != NULL && entry->core.brand != 0;
}

void reservations_view_put_event(rows *builder, const reservations_view_subject *subject, const uint8_t event[16]) {
    const venue_calendar_entry *entry = venue_calendar_event(subject->calendar, event);
    core_str_t name;
    reservations_view_put_uuid(builder, RESERVATIONS_VIEW_KEY_EVENT, event);
    if (!reservations_view_known(entry)) {
        rows_literal(builder, " (not in the calendar)");
        return;
    }
    name = reservations_view_padded(entry->name, sizeof entry->name);
    if (name.len > 0) {
        rows_literal(builder, " \"");
        reservations_view_put_value(builder, RESERVATIONS_VIEW_KEY_EVENT_NAME, name);
        rows_literal(builder, "\"");
    }
    rows_literal(builder, ", starts ");
    reservations_view_put_time(builder, RESERVATIONS_VIEW_KEY_TIME, entry->core.start_utc);
}

void reservations_view_put_person(rows *builder, const venue_people_people *people, uint32_t person) {
    core_str_t name = venue_people_name(people, person);
    if (name.len > 0) {
        reservations_view_put_value(builder, RESERVATIONS_VIEW_KEY_PERSON, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, RESERVATIONS_VIEW_KEY_PERSON, person);
}
