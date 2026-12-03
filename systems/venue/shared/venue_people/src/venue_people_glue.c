#include <stddef.h>
#include <string.h>

#include "systems/venue/shared/venue_people/src/venue_people_glue.h"

static void venue_people_people_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_people_people_on_added(state, head, &event, tail);
}

static void venue_people_people_thunk_named(void *state, const ev_head *head, const unsigned char *payload) {
    people_named event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_people_people_on_named(state, head, &event, tail);
}

static void venue_people_people_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    venue_people_people_on_email_set(state, head, &event, tail);
}

static void venue_people_people_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    venue_people_people_on_removed(state, head, &event);
}

static void venue_people_people_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    people_rejected event;
    memcpy(&event, payload, sizeof event);
    venue_people_people_on_rejected(state, head, &event);
}

static const ev_fold venue_people_people_folds[] = {
    {.kind = PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .fold = venue_people_people_thunk_added},
    {.kind = PEOPLE_NAMED, .least = sizeof(people_named), .entry = &people_named_entry,
     .fold = venue_people_people_thunk_named},
    {.kind = PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = venue_people_people_thunk_email_set},
    {.kind = PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = venue_people_people_thunk_removed},
    {.kind = PEOPLE_REJECTED, .least = sizeof(people_rejected), .entry = &people_rejected_entry,
     .fold = venue_people_people_thunk_rejected},
};

static const ev_selector venue_people_selectors[] = {
    {.name = "venue.people", .offset = offsetof(venue_people_state, people), .bytes = sizeof(venue_people_people),
     .folds = venue_people_people_folds,
     .fold_count = sizeof venue_people_people_folds / sizeof venue_people_people_folds[0]},
};

const ev_module venue_people_module = {
    .name = "venue.people",
    .selectors = venue_people_selectors,
    .selector_count = sizeof venue_people_selectors / sizeof venue_people_selectors[0],
    .state_bytes = sizeof(venue_people_state),
};
