#include <string.h>

#include "systems/venue/shared/venue_calendar/src/venue_calendar_glue.h"
#include "systems/venue/shared/venue_calendar/src/venue_calendar_part.h"

static venue_calendar_entry *claim_free_slot(venue_calendar_calendar *calendar, const uint8_t *identity) {
    for (uint32_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        venue_calendar_entry *entry = &calendar->events[index];
        if (entry->used != 0) continue;
        memset(entry, 0, sizeof *entry);
        memcpy(entry->core.event_id, identity, VENUE_CALENDAR_ID_BYTES);
        entry->used = 1;
        if (calendar->event_count < UINT32_MAX) calendar->event_count++;
        return entry;
    }
    return NULL;
}

venue_calendar_entry *venue_calendar_entry_or_new(venue_calendar_calendar *calendar, const uint8_t *identity) {
    uint32_t index = venue_calendar_find_event(calendar, identity);
    if (index != VENUE_CALENDAR_NOT_FOUND) return &calendar->events[index];
    if (calendar->event_count >= VENUE_CALENDAR_EVENTS_CAP) return NULL;
    return claim_free_slot(calendar, identity);
}

void venue_calendar_calendar_on_event_set(venue_calendar_calendar *state, const ev_head *head,
                                          const calendar_event_set *event) {
    venue_calendar_entry *entry = venue_calendar_entry_or_new(state, event->event_id);
    (void)head;
    if (entry == NULL) {
        venue_calendar_count_unapplied(state);
        return;
    }
    memcpy(&entry->core, event, sizeof entry->core);
}

static void store_text(venue_calendar_calendar *state, const calendar_put_name *event, ev_bytes tail, bool slug) {
    venue_calendar_entry *entry;
    if (!venue_calendar_text_fits(event->text_bytes, VENUE_CALENDAR_TEXT, tail)) {
        venue_calendar_count_unapplied(state);
        return;
    }
    entry = venue_calendar_entry_or_new(state, event->event_id);
    if (entry == NULL) {
        venue_calendar_count_unapplied(state);
        return;
    }
    venue_calendar_copy_text(slug ? entry->slug : entry->name, VENUE_CALENDAR_TEXT, tail.bytes, event->text_bytes);
}

void venue_calendar_calendar_on_event_named(venue_calendar_calendar *state, const ev_head *head,
                                            const calendar_put_name *event, ev_bytes tail) {
    (void)head;
    store_text(state, event, tail, false);
}

void venue_calendar_calendar_on_event_slugged(venue_calendar_calendar *state, const ev_head *head,
                                              const calendar_put_name *event, ev_bytes tail) {
    (void)head;
    store_text(state, event, tail, true);
}

void venue_calendar_calendar_on_event_removed(venue_calendar_calendar *state, const ev_head *head,
                                              const calendar_drop_event *event) {
    uint32_t index = venue_calendar_find_event(state, event->event_id);
    (void)head;
    if (index == VENUE_CALENDAR_NOT_FOUND) return;
    memset(&state->events[index], 0, sizeof state->events[index]);
    if (state->event_count > 0) state->event_count--;
}

void venue_calendar_calendar_on_rejected(venue_calendar_calendar *state, const ev_head *head,
                                         const calendar_rejected *event) {
    (void)head;
    (void)event;
    venue_calendar_count_unapplied(state);
}

void venue_calendar_calendar_on_event_series_set(venue_calendar_calendar *state, const ev_head *head,
                                                 const calendar_put_event_series *event) {
    venue_calendar_entry *entry = venue_calendar_entry_or_new(state, event->event_id);
    (void)head;
    if (entry == NULL) {
        venue_calendar_count_unapplied(state);
        return;
    }
    memcpy(entry->series, event->series_id, sizeof entry->series);
}
