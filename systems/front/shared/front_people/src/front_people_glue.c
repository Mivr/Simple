#include <stddef.h>
#include <string.h>

#include "systems/front/foreign/front_foreign.h"
#include "systems/front/shared/front_people/src/front_people_glue.h"

static void front_people_people_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    front_people_people_on_added(state, head, &event, tail);
}

static void front_people_people_thunk_named(void *state, const ev_head *head, const unsigned char *payload) {
    people_named event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    front_people_people_on_named(state, head, &event, tail);
}

static void front_people_people_thunk_email_set(void *state, const ev_head *head, const unsigned char *payload) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    front_people_people_on_email_set(state, head, &event, tail);
}

static void front_people_people_thunk_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    front_people_people_on_removed(state, head, &event);
}

static const ev_fold front_people_people_folds[] = {
    {.kind = FRONT_FOREIGN_PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .fold = front_people_people_thunk_added},
    {.kind = FRONT_FOREIGN_PEOPLE_NAMED, .least = sizeof(people_named), .entry = &people_named_entry,
     .fold = front_people_people_thunk_named},
    {.kind = FRONT_FOREIGN_PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .fold = front_people_people_thunk_email_set},
    {.kind = FRONT_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = front_people_people_thunk_removed},
};

static const ev_selector front_people_selectors[] = {
    {.name = "front.people", .offset = offsetof(front_people_state, people), .bytes = sizeof(front_people_people),
     .folds = front_people_people_folds,
     .fold_count = sizeof front_people_people_folds / sizeof front_people_people_folds[0]},
};

const ev_module front_people_module = {
    .name = "front.people",
    .selectors = front_people_selectors,
    .selector_count = sizeof front_people_selectors / sizeof front_people_selectors[0],
    .state_bytes = sizeof(front_people_state),
};
