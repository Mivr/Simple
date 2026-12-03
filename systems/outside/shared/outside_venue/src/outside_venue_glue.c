#include <stddef.h>
#include <string.h>

#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/shared/outside_venue/src/outside_venue_glue.h"

static void outside_venue_venue_thunk_calendar_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    outside_venue_venue_on_calendar_event_set(state, head, &event);
}

static void outside_venue_venue_thunk_calendar_event_named(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    outside_venue_venue_on_calendar_event_named(state, head, &event, tail);
}

static void outside_venue_venue_thunk_calendar_event_slugged(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    outside_venue_venue_on_calendar_event_slugged(state, head, &event, tail);
}

static void outside_venue_venue_thunk_calendar_event_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    outside_venue_venue_on_calendar_event_removed(state, head, &event);
}

static void outside_venue_venue_thunk_calendar_event_series_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    outside_venue_venue_on_calendar_event_series_set(state, head, &event);
}

static void outside_venue_venue_thunk_calendar_series_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_series event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    outside_venue_venue_on_calendar_series_set(state, head, &event, tail);
}

static void outside_venue_venue_thunk_calendar_series_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_series event;
    memcpy(&event, payload, sizeof event);
    outside_venue_venue_on_calendar_series_removed(state, head, &event);
}

static void outside_venue_venue_thunk_reservations_requested(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_requested event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    outside_venue_venue_on_reservations_requested(state, head, &event, tail);
}

static void outside_venue_venue_thunk_reservations_applied(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_outcome event;
    memcpy(&event, payload, sizeof event);
    outside_venue_venue_on_reservations_applied(state, head, &event);
}

static void outside_venue_venue_thunk_reservations_failed(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_outcome event;
    memcpy(&event, payload, sizeof event);
    outside_venue_venue_on_reservations_failed(state, head, &event);
}

static void outside_venue_venue_thunk_reservations_change_forgotten(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_forgotten event;
    memcpy(&event, payload, sizeof event);
    outside_venue_venue_on_reservations_change_forgotten(state, head, &event);
}

static void outside_venue_venue_thunk_reservations_set(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_core event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    outside_venue_venue_on_reservations_set(state, head, &event, tail);
}

static void outside_venue_venue_thunk_reservations_removed(void *state, const ev_head *head, const unsigned char *payload) {
    reservations_removal event;
    memcpy(&event, payload, sizeof event);
    outside_venue_venue_on_reservations_removed(state, head, &event);
}

static const ev_fold outside_venue_venue_folds[] = {
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set),
     .entry = &calendar_event_set_entry, .fold = outside_venue_venue_thunk_calendar_event_set},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name),
     .entry = &calendar_event_named_entry, .fold = outside_venue_venue_thunk_calendar_event_named},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_SLUGGED, .least = sizeof(calendar_put_name),
     .entry = &calendar_event_slugged_entry, .fold = outside_venue_venue_thunk_calendar_event_slugged},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event),
     .entry = &calendar_event_removed_entry, .fold = outside_venue_venue_thunk_calendar_event_removed},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series),
     .entry = &calendar_event_series_set_entry, .fold = outside_venue_venue_thunk_calendar_event_series_set},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_SERIES_SET, .least = sizeof(calendar_put_series),
     .entry = &calendar_series_set_entry, .fold = outside_venue_venue_thunk_calendar_series_set},
    {.kind = OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED, .least = sizeof(calendar_drop_series),
     .entry = &calendar_series_removed_entry, .fold = outside_venue_venue_thunk_calendar_series_removed},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED, .least = sizeof(reservations_requested),
     .entry = &reservations_requested_entry, .fold = outside_venue_venue_thunk_reservations_requested},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, .least = sizeof(reservations_outcome),
     .entry = &reservations_applied_entry, .fold = outside_venue_venue_thunk_reservations_applied},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_FAILED, .least = sizeof(reservations_outcome),
     .entry = &reservations_failed_entry, .fold = outside_venue_venue_thunk_reservations_failed},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, .least = sizeof(reservations_forgotten),
     .entry = &reservations_change_forgotten_entry, .fold = outside_venue_venue_thunk_reservations_change_forgotten},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_SET, .least = sizeof(reservations_core),
     .entry = &reservations_set_entry, .fold = outside_venue_venue_thunk_reservations_set},
    {.kind = OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, .least = sizeof(reservations_removal),
     .entry = &reservations_removed_entry, .fold = outside_venue_venue_thunk_reservations_removed},
};

static const ev_selector outside_venue_selectors[] = {
    {.name = "outside.venue", .offset = offsetof(outside_venue_state, venue), .bytes = sizeof(outside_venue_venue),
     .folds = outside_venue_venue_folds,
     .fold_count = sizeof outside_venue_venue_folds / sizeof outside_venue_venue_folds[0]},
};

const ev_module outside_venue_module = {
    .name = "outside.venue",
    .selectors = outside_venue_selectors,
    .selector_count = sizeof outside_venue_selectors / sizeof outside_venue_selectors[0],
    .state_bytes = sizeof(outside_venue_state),
};
