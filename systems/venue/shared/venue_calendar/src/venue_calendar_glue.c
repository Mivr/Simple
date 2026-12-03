#include <stddef.h>
#include <string.h>

#include "systems/venue/shared/venue_calendar/src/venue_calendar_glue.h"

static void venue_calendar_calendar_thunk_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    venue_calendar_calendar_on_event_set(state, head, &event);
}

static void venue_calendar_calendar_thunk_event_named(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_calendar_calendar_on_event_named(state, head, &event, tail);
}

static void venue_calendar_calendar_thunk_event_slugged(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_calendar_calendar_on_event_slugged(state, head, &event, tail);
}

static void venue_calendar_calendar_thunk_brand_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_brand_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_calendar_calendar_on_brand_set(state, head, &event, tail);
}

static void venue_calendar_calendar_thunk_event_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    venue_calendar_calendar_on_event_removed(state, head, &event);
}

static void venue_calendar_calendar_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_rejected event;
    memcpy(&event, payload, sizeof event);
    venue_calendar_calendar_on_rejected(state, head, &event);
}

static void venue_calendar_calendar_thunk_event_series_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    venue_calendar_calendar_on_event_series_set(state, head, &event);
}

static void venue_calendar_calendar_thunk_series_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_series event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_calendar_calendar_on_series_set(state, head, &event, tail);
}

static void venue_calendar_calendar_thunk_series_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_series event;
    memcpy(&event, payload, sizeof event);
    venue_calendar_calendar_on_series_removed(state, head, &event);
}

static const ev_fold venue_calendar_calendar_folds[] = {
    {.kind = CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set), .entry = &calendar_event_set_entry,
     .fold = venue_calendar_calendar_thunk_event_set},
    {.kind = CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name), .entry = &calendar_event_named_entry,
     .fold = venue_calendar_calendar_thunk_event_named},
    {.kind = CALENDAR_EVENT_SLUGGED, .least = sizeof(calendar_put_name), .entry = &calendar_event_slugged_entry,
     .fold = venue_calendar_calendar_thunk_event_slugged},
    {.kind = CALENDAR_BRAND_SET, .least = sizeof(calendar_brand_set), .entry = &calendar_brand_set_entry,
     .fold = venue_calendar_calendar_thunk_brand_set},
    {.kind = CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event), .entry = &calendar_event_removed_entry,
     .fold = venue_calendar_calendar_thunk_event_removed},
    {.kind = CALENDAR_REJECTED, .least = sizeof(calendar_rejected), .entry = &calendar_rejected_entry,
     .fold = venue_calendar_calendar_thunk_rejected},
    {.kind = CALENDAR_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series), .entry = &calendar_event_series_set_entry,
     .fold = venue_calendar_calendar_thunk_event_series_set},
    {.kind = CALENDAR_SERIES_SET, .least = sizeof(calendar_put_series), .entry = &calendar_series_set_entry,
     .fold = venue_calendar_calendar_thunk_series_set},
    {.kind = CALENDAR_SERIES_REMOVED, .least = sizeof(calendar_drop_series), .entry = &calendar_series_removed_entry,
     .fold = venue_calendar_calendar_thunk_series_removed},
};

static const ev_selector venue_calendar_selectors[] = {
    {.name = "venue.calendar", .offset = offsetof(venue_calendar_state, calendar), .bytes = sizeof(venue_calendar_calendar),
     .folds = venue_calendar_calendar_folds,
     .fold_count = sizeof venue_calendar_calendar_folds / sizeof venue_calendar_calendar_folds[0]},
};

const ev_module venue_calendar_module = {
    .name = "venue.calendar",
    .selectors = venue_calendar_selectors,
    .selector_count = sizeof venue_calendar_selectors / sizeof venue_calendar_selectors[0],
    .state_bytes = sizeof(venue_calendar_state),
};
