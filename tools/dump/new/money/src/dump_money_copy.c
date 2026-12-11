#include <string.h>

#include "systems/money/shared/money_venue/money_venue.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static bool event_used(const void *item) {
    return ((const money_venue_event *)item)->used != 0;
}

static int event_order(const void *left, const void *right) {
    return memcmp(((const money_venue_event *)left)->core.event_id, ((const money_venue_event *)right)->core.event_id,
                  MONEY_VENUE_ID_BYTES);
}

static bool series_set(const money_venue_event *entry) {
    static const uint8_t none[MONEY_VENUE_ID_BYTES];
    return memcmp(entry->series, none, MONEY_VENUE_ID_BYTES) != 0;
}

static void print_event(dump_new_writer *writer, const money_venue_event *entry) {
    dump_new_begin(writer, "money_venue.event");
    dump_new_hex(writer, "id", entry->core.event_id, MONEY_VENUE_ID_BYTES);
    dump_new_signed(writer, "start", entry->core.start_utc);
    dump_new_signed(writer, "end", entry->core.end_utc);
    dump_new_unsigned(writer, "brand", entry->core.brand);
    dump_new_unsigned(writer, "extra_brands", entry->core.extra_brands);
    dump_new_unsigned(writer, "status", entry->core.status);
    dump_new_unsigned(writer, "kind", entry->core.kind);
    dump_new_unsigned(writer, "flags", entry->core.flags);
    dump_new_text(writer, "name", entry->name, sizeof entry->name);
    dump_new_text(writer, "slug", entry->slug, sizeof entry->slug);
    if (series_set(entry)) dump_new_hex(writer, "series", entry->series, MONEY_VENUE_ID_BYTES);
    dump_new_end(writer);
}

static void print_person(dump_new_writer *writer, const money_venue_venue *venue, uint32_t person) {
    dump_new_begin(writer, "money_venue.person");
    dump_new_unsigned(writer, "id", person);
    dump_new_unsigned(writer, "active", money_venue_person_active(venue, person) ? 1u : 0u);
    dump_new_string(writer, "name", money_venue_person_name(venue, person));
    dump_new_string(writer, "email", money_venue_person_email(venue, person));
    dump_new_end(writer);
}

static void print_counts(dump_new_writer *writer, const money_venue_venue *venue) {
    dump_new_begin(writer, "money_venue.counts");
    dump_new_unsigned(writer, "events", venue->calendar.n_events);
    dump_new_unsigned(writer, "events_rejected", venue->calendar.n_rejected);
    dump_new_unsigned(writer, "people", money_venue_person_count(venue));
    dump_new_unsigned(writer, "people_rejected", venue->people.n_rejected);
    dump_new_unsigned(writer, "roster_events", venue->roster.n_events);
    dump_new_unsigned(writer, "roster_series", venue->roster.n_series);
    dump_new_unsigned(writer, "roster_unapplied", venue->roster.n_unapplied);
    dump_new_end(writer);
}

void dump_money_copy(dump_new_writer *writer) {
    const money_venue_venue *venue = dump_new_state_of(writer, "money.venue", sizeof(money_venue_venue));
    const money_venue_event *events;
    dump_money_walk walk;
    const void *entry;
    if (venue == NULL) return;
    events = venue->calendar.events;
    walk = (dump_money_walk){events, sizeof events[0], MONEY_VENUE_EVENTS_CAP, event_used, event_order};
    for (entry = dump_money_walk_next(&walk, NULL); entry != NULL && dump_new_status(writer) == DUMP_NEW_OK;
         entry = dump_money_walk_next(&walk, entry)) {
        print_event(writer, entry);
    }
    for (uint32_t person = 1; money_venue_person_exists(venue, person) && dump_new_status(writer) == DUMP_NEW_OK; person++) {
        print_person(writer, venue, person);
    }
    print_counts(writer, venue);
}
