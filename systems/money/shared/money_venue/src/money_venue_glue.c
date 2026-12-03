#include <stddef.h>
#include <string.h>

#include "systems/money/foreign/money_foreign.h"
#include "systems/money/shared/money_venue/src/money_venue_glue.h"

static void money_venue_venue_thunk_calendar_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    money_venue_venue_on_calendar_event_set(state, head, &event);
}

static void money_venue_venue_thunk_calendar_event_named(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_venue_venue_on_calendar_event_named(state, head, &event, tail);
}

static void money_venue_venue_thunk_calendar_event_slugged(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_name event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_venue_venue_on_calendar_event_slugged(state, head, &event, tail);
}

static void money_venue_venue_thunk_calendar_event_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    money_venue_venue_on_calendar_event_removed(state, head, &event);
}

static void money_venue_venue_thunk_calendar_event_series_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_put_event_series event;
    memcpy(&event, payload, sizeof event);
    money_venue_venue_on_calendar_event_series_set(state, head, &event);
}

static void money_venue_venue_thunk_people_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_venue_venue_on_people_added(state, head, &event, tail);
}

static void money_venue_venue_thunk_people_named(void *state, const ev_head *head, const unsigned char *payload) {
    people_named event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_venue_venue_on_people_named(state, head, &event, tail);
}

static void money_venue_venue_thunk_people_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_venue_venue_on_people_email_set(state, head, &event, tail);
}

static void money_venue_venue_thunk_people_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    money_venue_venue_on_people_removed(state, head, &event);
}

static void money_venue_venue_thunk_shifts_position_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_position event;
    memcpy(&event, payload, sizeof event);
    money_venue_venue_on_shifts_position_set(state, head, &event);
}

static void money_venue_venue_thunk_shifts_defaults_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_defaults event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_venue_venue_on_shifts_defaults_set(state, head, &event, tail);
}

static void money_venue_venue_thunk_shifts_row_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_shift_row event;
    memcpy(&event, payload, sizeof event);
    money_venue_venue_on_shifts_row_set(state, head, &event);
}

static void money_venue_venue_thunk_shifts_row_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    staff_row_drop event;
    memcpy(&event, payload, sizeof event);
    money_venue_venue_on_shifts_row_dropped(state, head, &event);
}

static void money_venue_venue_thunk_shifts_event_frozen(void *state, const ev_head *head, const unsigned char *payload) {
    staff_frozen event;
    memcpy(&event, payload, sizeof event);
    money_venue_venue_on_shifts_event_frozen(state, head, &event);
}

static const ev_fold money_venue_venue_folds[] = {
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set),
     .entry = &calendar_event_set_entry, .fold = money_venue_venue_thunk_calendar_event_set},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_NAMED, .least = sizeof(calendar_put_name),
     .entry = &calendar_event_named_entry, .fold = money_venue_venue_thunk_calendar_event_named},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, .least = sizeof(calendar_put_name),
     .entry = &calendar_event_slugged_entry, .fold = money_venue_venue_thunk_calendar_event_slugged},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event),
     .entry = &calendar_event_removed_entry, .fold = money_venue_venue_thunk_calendar_event_removed},
    {.kind = MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, .least = sizeof(calendar_put_event_series),
     .entry = &calendar_event_series_set_entry, .fold = money_venue_venue_thunk_calendar_event_series_set},
    {.kind = MONEY_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added),
     .entry = &people_added_entry, .fold = money_venue_venue_thunk_people_added},
    {.kind = MONEY_FOREIGN_PEOPLE_NAMED, .least = sizeof(people_named),
     .entry = &people_named_entry, .fold = money_venue_venue_thunk_people_named},
    {.kind = MONEY_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set),
     .entry = &people_email_set_entry, .fold = money_venue_venue_thunk_people_email_set},
    {.kind = MONEY_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed),
     .entry = &people_removed_entry, .fold = money_venue_venue_thunk_people_removed},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, .least = sizeof(staff_position),
     .entry = &staff_shifts_position_set_entry, .fold = money_venue_venue_thunk_shifts_position_set},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, .least = sizeof(staff_defaults),
     .entry = &staff_shifts_defaults_set_entry, .fold = money_venue_venue_thunk_shifts_defaults_set},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, .least = sizeof(staff_shift_row),
     .entry = &staff_shifts_row_set_entry, .fold = money_venue_venue_thunk_shifts_row_set},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, .least = sizeof(staff_row_drop),
     .entry = &staff_shifts_row_dropped_entry, .fold = money_venue_venue_thunk_shifts_row_dropped},
    {.kind = MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, .least = sizeof(staff_frozen),
     .entry = &staff_shifts_event_frozen_entry, .fold = money_venue_venue_thunk_shifts_event_frozen},
};

static const ev_selector money_venue_selectors[] = {
    {.name = "money.venue", .offset = offsetof(money_venue_state, venue), .bytes = sizeof(money_venue_venue),
     .folds = money_venue_venue_folds,
     .fold_count = sizeof money_venue_venue_folds / sizeof money_venue_venue_folds[0]},
};

const ev_module money_venue_module = {
    .name = "money.venue",
    .selectors = money_venue_selectors,
    .selector_count = sizeof money_venue_selectors / sizeof money_venue_selectors[0],
    .state_bytes = sizeof(money_venue_state),
};
