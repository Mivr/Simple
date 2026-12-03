#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static money_venue_event *claim_free_slot(money_venue_calendar *calendar, const uint8_t *identity) {
    for (uint32_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        money_venue_event *entry = &calendar->events[index];
        if (entry->used != 0) continue;
        memset(entry, 0, sizeof *entry);
        memcpy(entry->core.event_id, identity, MONEY_VENUE_ID_BYTES);
        entry->used = 1;
        if (calendar->n_events < UINT32_MAX) calendar->n_events++;
        return entry;
    }
    return NULL;
}

money_venue_event *money_venue_calendar_entry_or_new(money_venue_calendar *calendar, const uint8_t *identity) {
    uint32_t index = money_venue_calendar_find_event(calendar, identity);
    if (index != MONEY_VENUE_CALENDAR_NOT_FOUND) return &calendar->events[index];
    if (calendar->n_events >= MONEY_VENUE_EVENTS_CAP) return NULL;
    return claim_free_slot(calendar, identity);
}

void money_venue_apply_event_set(money_venue_calendar *state, const calendar_event_set *event) {
    money_venue_event *entry = money_venue_calendar_entry_or_new(state, event->event_id);
    if (entry == NULL) {
        money_venue_calendar_count_unapplied(state);
        return;
    }
    memcpy(&entry->core, event, sizeof entry->core);
}

static void store_text(money_venue_calendar *state, const calendar_put_name *event, ev_bytes tail, bool slug) {
    money_venue_event *entry;
    if (!money_venue_calendar_text_fits(event->text_bytes, MONEY_VENUE_TEXT, tail)) {
        money_venue_calendar_count_unapplied(state);
        return;
    }
    entry = money_venue_calendar_entry_or_new(state, event->event_id);
    if (entry == NULL) {
        money_venue_calendar_count_unapplied(state);
        return;
    }
    money_venue_calendar_copy_text(slug ? entry->slug : entry->name, MONEY_VENUE_TEXT, tail.bytes, event->text_bytes);
}

void money_venue_apply_event_named(money_venue_calendar *state, const calendar_put_name *event, ev_bytes tail) {
    store_text(state, event, tail, false);
}

void money_venue_apply_event_slugged(money_venue_calendar *state, const calendar_put_name *event, ev_bytes tail) {
    store_text(state, event, tail, true);
}

void money_venue_apply_event_removed(money_venue_calendar *state, const calendar_drop_event *event) {
    uint32_t index = money_venue_calendar_find_event(state, event->event_id);
    if (index == MONEY_VENUE_CALENDAR_NOT_FOUND) return;
    memset(&state->events[index], 0, sizeof state->events[index]);
    if (state->n_events > 0) state->n_events--;
}

void money_venue_apply_event_series_set(money_venue_calendar *state, const calendar_put_event_series *event) {
    money_venue_event *entry = money_venue_calendar_entry_or_new(state, event->event_id);
    if (entry == NULL) {
        money_venue_calendar_count_unapplied(state);
        return;
    }
    memcpy(entry->series, event->series_id, sizeof entry->series);
}
