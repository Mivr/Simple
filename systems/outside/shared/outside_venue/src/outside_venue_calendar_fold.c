#include <string.h>

#include "systems/outside/shared/outside_venue/src/outside_venue_part.h"

static outside_venue_event *claim_free_slot(outside_venue_calendar *calendar, const uint8_t *identity) {
    for (uint32_t index = 0; index < OUTSIDE_VENUE_EVENTS_CAP; index++) {
        outside_venue_event *entry = &calendar->events[index];
        if (entry->used != 0) continue;
        memset(entry, 0, sizeof *entry);
        memcpy(entry->core.event_id, identity, OUTSIDE_VENUE_ID_BYTES);
        entry->used = 1;
        outside_venue_count_up(&calendar->n_events);
        return entry;
    }
    return NULL;
}

outside_venue_event *outside_venue_entry_or_new(outside_venue_calendar *calendar, const uint8_t *identity) {
    uint32_t index = outside_venue_find_event(calendar, identity);
    if (index != OUTSIDE_VENUE_NOT_FOUND) return &calendar->events[index];
    if (calendar->n_events >= OUTSIDE_VENUE_EVENTS_CAP) return NULL;
    return claim_free_slot(calendar, identity);
}

void outside_venue_apply_event_set(outside_venue_calendar *state, const calendar_event_set *event) {
    outside_venue_event *entry = outside_venue_entry_or_new(state, event->event_id);
    if (entry == NULL) {
        outside_venue_count_up(&state->n_rejected);
        return;
    }
    memcpy(&entry->core, event, sizeof entry->core);
}

void outside_venue_apply_event_text(outside_venue_calendar *state, const calendar_put_name *event, ev_bytes tail,
                                    bool slug) {
    outside_venue_event *entry = NULL;
    if (outside_venue_text_fits(event->text_bytes, OUTSIDE_VENUE_TEXT, tail)) {
        entry = outside_venue_entry_or_new(state, event->event_id);
    }
    if (entry == NULL) {
        outside_venue_count_up(&state->n_rejected);
        return;
    }
    outside_venue_copy_text(slug ? entry->slug : entry->name, OUTSIDE_VENUE_TEXT, tail.bytes, event->text_bytes);
}

void outside_venue_apply_event_removed(outside_venue_calendar *state, const calendar_drop_event *event) {
    uint32_t index = outside_venue_find_event(state, event->event_id);
    if (index == OUTSIDE_VENUE_NOT_FOUND) return;
    memset(&state->events[index], 0, sizeof state->events[index]);
    if (state->n_events > 0) state->n_events--;
}

void outside_venue_apply_event_series_set(outside_venue_calendar *state, const calendar_put_event_series *event) {
    outside_venue_event *entry = outside_venue_entry_or_new(state, event->event_id);
    if (entry == NULL) {
        outside_venue_count_up(&state->n_rejected);
        return;
    }
    memcpy(entry->series, event->series_id, sizeof entry->series);
}

static outside_venue_series *series_or_free(outside_venue_calendar *state, const uint8_t *identity) {
    uint32_t index = outside_venue_find_series(state, identity);
    if (index != OUTSIDE_VENUE_NOT_FOUND) return &state->series[index];
    for (index = 0; index < OUTSIDE_VENUE_SERIES_CAP; index++) {
        if (!outside_venue_id_is_zero(state->series[index].series_id)) continue;
        outside_venue_count_up(&state->n_series);
        return &state->series[index];
    }
    return NULL;
}

void outside_venue_apply_series_set(outside_venue_calendar *state, const calendar_put_series *event, ev_bytes tail) {
    outside_venue_series *entry = NULL;
    bool holds = !outside_venue_id_is_zero(event->series_id);
    if (holds && outside_venue_text_fits(event->name_bytes, OUTSIDE_VENUE_TEXT, tail)) {
        entry = series_or_free(state, event->series_id);
    }
    if (entry == NULL) {
        outside_venue_count_up(&state->n_rejected);
        return;
    }
    memset(entry, 0, sizeof *entry);
    memcpy(entry->series_id, event->series_id, sizeof entry->series_id);
    outside_venue_copy_text(entry->name, sizeof entry->name, tail.bytes, event->name_bytes);
}

void outside_venue_apply_series_removed(outside_venue_calendar *state, const calendar_drop_series *event) {
    uint32_t index = outside_venue_find_series(state, event->series_id);
    if (index == OUTSIDE_VENUE_NOT_FOUND) return;
    memset(&state->series[index], 0, sizeof state->series[index]);
    if (state->n_series > 0) state->n_series--;
}
