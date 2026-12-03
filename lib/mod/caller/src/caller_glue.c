#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/caller/src/caller_glue.h"

static void caller_emails_thunk_known(void *state, const ev_head *head, const unsigned char *payload) {
    caller_known event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    caller_emails_on_known(state, head, &event, tail);
}

static void caller_emails_thunk_gone(void *state, const ev_head *head, const unsigned char *payload) {
    caller_gone event;
    memcpy(&event, payload, sizeof event);
    caller_emails_on_gone(state, head, &event);
}

static void caller_emails_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    caller_emails_on_started(state, head, &event);
}

static const ev_entry *const caller_slots[] = {&caller_known_entry, &caller_gone_entry};

static const ev_fold caller_emails_folds[] = {
    {.kind = CALLER_SLOT_KNOWN, .least = sizeof(caller_known), .entry = &caller_known_entry,
     .fold = caller_emails_thunk_known},
    {.kind = CALLER_SLOT_GONE, .least = sizeof(caller_gone), .entry = &caller_gone_entry,
     .fold = caller_emails_thunk_gone},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = caller_emails_thunk_started},
};

static const ev_selector caller_selectors[] = {
    {.name = "caller.emails", .offset = offsetof(caller_state, emails), .bytes = sizeof(caller_emails),
     .folds = caller_emails_folds, .fold_count = sizeof caller_emails_folds / sizeof caller_emails_folds[0]},
};

const ev_module caller_module = {
    .name = "caller.directory",
    .selectors = caller_selectors,
    .selector_count = sizeof caller_selectors / sizeof caller_selectors[0],
    .slots = caller_slots,
    .slot_count = sizeof caller_slots / sizeof caller_slots[0],
    .state_bytes = sizeof(caller_state),
};
