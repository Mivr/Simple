#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/people/people/src/people_glue.h"

static void people_thunk_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_add event;
    memcpy(&event, payload, sizeof event);
    people_on_add(view, head, &event, out);
}

static void people_thunk_update(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_update event;
    memcpy(&event, payload, sizeof event);
    people_on_update(view, head, &event, out);
}

static void people_thunk_remove(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_remove event;
    memcpy(&event, payload, sizeof event);
    people_on_remove(view, head, &event, out);
}

static void people_thunk_caller_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    caller_ask event;
    memcpy(&event, payload, sizeof event);
    people_on_caller_ask(view, head, &event, out);
}

static void people_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    people_on_started(view, head, &event, out);
}

static void people_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    people_on_clock_tick(view, head, &event, out);
}

static void people_thunk_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_added event;
    memcpy(&event, payload, sizeof event);
    people_on_added(view, head, &event, out);
}

static void people_thunk_email_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_email_set event;
    memcpy(&event, payload, sizeof event);
    people_on_email_set(view, head, &event, out);
}

static void people_thunk_removed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    people_on_removed(view, head, &event, out);
}

static void people_seed_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    people_seed_on_started(state, head, &event);
}

static void people_seed_thunk_seed_next(void *state, const ev_head *head, const unsigned char *payload) {
    people_seed_next event;
    memcpy(&event, payload, sizeof event);
    people_seed_on_seed_next(state, head, &event);
}

static void people_seed_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    people_seed_on_clock_tick(state, head, &event);
}

static void people_seed_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    people_seed_on_clock_wake(state, head, &event);
}

static const ev_emit people_add_emits[] = {
    {.kind = PEOPLE_ADDED, .most = 1, .entry = &people_added_entry},
    {.kind = PEOPLE_REJECTED, .most = 1, .entry = &people_rejected_entry},
    {.kind = PEOPLE_ANSWERED, .most = 1, .entry = &people_answered_entry},
};

static const ev_emit people_update_emits[] = {
    {.kind = PEOPLE_EMAIL_SET, .most = 1, .entry = &people_email_set_entry},
    {.kind = PEOPLE_NAMED, .most = 1, .entry = &people_named_entry},
    {.kind = PEOPLE_REJECTED, .most = 1, .entry = &people_rejected_entry},
    {.kind = PEOPLE_ANSWERED, .most = 1, .entry = &people_answered_entry},
};

static const ev_emit people_remove_emits[] = {
    {.kind = PEOPLE_REMOVED, .most = 1, .entry = &people_removed_entry},
    {.kind = PEOPLE_REJECTED, .most = 1, .entry = &people_rejected_entry},
    {.kind = PEOPLE_ANSWERED, .most = 1, .entry = &people_answered_entry},
};

static const ev_emit people_caller_ask_emits[] = {
    {.kind = PEOPLE_ADDED, .most = 1, .entry = &people_added_entry},
    {.kind = PEOPLE_REJECTED, .most = 1, .entry = &people_rejected_entry},
    {.kind = PEOPLE_CALLER_KNOWN, .most = 1, .entry = &caller_known_entry},
    {.kind = PEOPLE_CALLER_REFUSED, .most = 1, .entry = &caller_refused_entry},
};

static const ev_emit people_started_emits[] = {
    {.kind = PEOPLE_CALLER_KNOWN, .most = PEOPLE_BATCH, .entry = &caller_known_entry},
    {.kind = PEOPLE_SEED_NEXT, .most = 1, .entry = &people_seed_next_entry},
    {.kind = PEOPLE_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit people_clock_tick_emits[] = {
    {.kind = PEOPLE_CALLER_KNOWN, .most = PEOPLE_BATCH, .entry = &caller_known_entry},
    {.kind = PEOPLE_SEED_NEXT, .most = 1, .entry = &people_seed_next_entry},
    {.kind = PEOPLE_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit people_added_emits[] = {
    {.kind = PEOPLE_CALLER_KNOWN, .most = 1, .entry = &caller_known_entry},
};

static const ev_emit people_email_set_emits[] = {
    {.kind = PEOPLE_CALLER_KNOWN, .most = 1, .entry = &caller_known_entry},
    {.kind = PEOPLE_CALLER_GONE, .most = 1, .entry = &caller_gone_entry},
};

static const ev_emit people_removed_emits[] = {
    {.kind = PEOPLE_CALLER_GONE, .most = 1, .entry = &caller_gone_entry},
};

static const ev_handler people_handlers[] = {
    {.kind = PEOPLE_ADD, .least = sizeof(people_add), .entry = &people_add_entry,
     .handle = people_thunk_add, .emits = people_add_emits,
     .emit_count = sizeof people_add_emits / sizeof people_add_emits[0]},
    {.kind = PEOPLE_UPDATE, .least = sizeof(people_update), .entry = &people_update_entry,
     .handle = people_thunk_update, .emits = people_update_emits,
     .emit_count = sizeof people_update_emits / sizeof people_update_emits[0]},
    {.kind = PEOPLE_REMOVE, .least = sizeof(people_remove), .entry = &people_remove_entry,
     .handle = people_thunk_remove, .emits = people_remove_emits,
     .emit_count = sizeof people_remove_emits / sizeof people_remove_emits[0]},
    {.kind = PEOPLE_CALLER_ASK, .least = sizeof(caller_ask), .entry = &caller_ask_entry,
     .handle = people_thunk_caller_ask, .emits = people_caller_ask_emits,
     .emit_count = sizeof people_caller_ask_emits / sizeof people_caller_ask_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = people_thunk_started, .emits = people_started_emits,
     .emit_count = sizeof people_started_emits / sizeof people_started_emits[0]},
    {.kind = PEOPLE_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = people_thunk_clock_tick, .emits = people_clock_tick_emits,
     .emit_count = sizeof people_clock_tick_emits / sizeof people_clock_tick_emits[0]},
    {.kind = PEOPLE_ADDED, .least = sizeof(people_added), .entry = &people_added_entry,
     .handle = people_thunk_added, .emits = people_added_emits,
     .emit_count = sizeof people_added_emits / sizeof people_added_emits[0]},
    {.kind = PEOPLE_EMAIL_SET, .least = sizeof(people_email_set), .entry = &people_email_set_entry,
     .handle = people_thunk_email_set, .emits = people_email_set_emits,
     .emit_count = sizeof people_email_set_emits / sizeof people_email_set_emits[0]},
    {.kind = PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .handle = people_thunk_removed, .emits = people_removed_emits,
     .emit_count = sizeof people_removed_emits / sizeof people_removed_emits[0]},
};

static const ev_fold people_seed_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = people_seed_thunk_started},
    {.kind = PEOPLE_SEED_NEXT, .least = sizeof(people_seed_next), .entry = &people_seed_next_entry,
     .fold = people_seed_thunk_seed_next},
    {.kind = PEOPLE_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = people_seed_thunk_clock_tick},
    {.kind = PEOPLE_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = people_seed_thunk_clock_wake},
};

static const ev_selector people_selectors[] = {
    {.name = "people.seed", .offset = offsetof(people_state, seed), .bytes = sizeof(people_seed),
     .folds = people_seed_folds, .fold_count = sizeof people_seed_folds / sizeof people_seed_folds[0]},
};

static const ev_read people_reads[] = {
    {.selector = "people.seed", .bytes = sizeof(people_seed)},
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
};

const ev_module people_module = {
    .name = "people.people",
    .handlers = people_handlers,
    .handler_count = sizeof people_handlers / sizeof people_handlers[0],
    .reads = people_reads,
    .read_count = sizeof people_reads / sizeof people_reads[0],
    .selectors = people_selectors,
    .selector_count = sizeof people_selectors / sizeof people_selectors[0],
    .state_bytes = sizeof(people_state),
};

const people_seed *people_read_seed(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(people_seed));
}

const venue_people_people *people_read_people(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(venue_people_people));
}

unsigned char *people_emit_people_added(ev_out *out, const people_added *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_ADDED, PEOPLE_ADDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *people_emit_people_named(ev_out *out, const people_named *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_NAMED, PEOPLE_NAMED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *people_emit_people_email_set(ev_out *out, const people_email_set *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_EMAIL_SET, PEOPLE_EMAIL_SET_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool people_emit_people_removed(ev_out *out, const people_removed *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool people_emit_people_rejected(ev_out *out, const people_rejected *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *people_emit_people_answered(ev_out *out, const people_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_ANSWERED, PEOPLE_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool people_emit_people_seed_next(ev_out *out, const people_seed_next *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_SEED_NEXT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *people_emit_caller_known(ev_out *out, const caller_known *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_CALLER_KNOWN, CALLER_KNOWN_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool people_emit_caller_gone(ev_out *out, const caller_gone *event) {
    unsigned char *payload = ev_reserve(out, PEOPLE_CALLER_GONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *people_emit_caller_refused(ev_out *out, const caller_refused *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, PEOPLE_CALLER_REFUSED, CALLER_REFUSED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
