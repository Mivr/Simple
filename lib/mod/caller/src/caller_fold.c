#include <stdint.h>
#include <string.h>

#include "lib/mod/caller/src/caller_glue.h"
#include "lib/mod/caller/src/caller_rules.h"

static uint32_t entry_for_known(caller_emails *state, uint32_t owner, uint32_t holder) {
    uint32_t count = caller_held_count(state);
    if (owner != CALLER_NO_ENTRY) return owner;
    if (holder != CALLER_NO_ENTRY) return holder;
    if (count >= CALLER_EMAILS_CAP) return CALLER_NO_ENTRY;
    state->count = count + 1u;
    return count;
}

void caller_emails_on_known(caller_emails *state, const ev_head *head, const caller_known *event, ev_bytes tail) {
    core_str_t email = {(const char *)tail.bytes, event->email_bytes};
    uint32_t owner;
    uint32_t holder;
    uint32_t target;
    (void)head;
    if (!caller_email_admitted(event, tail)) {
        caller_count_up(&state->ignored);
        return;
    }
    owner = caller_find_person(state, event->person);
    holder = caller_find_email(state, email);
    target = entry_for_known(state, owner, holder);
    if (target == CALLER_NO_ENTRY) {
        caller_count_up(&state->full);
        return;
    }
    caller_write_entry(&state->entries[target], event->person, email);
    if (holder != CALLER_NO_ENTRY && holder != target) caller_remove_entry(state, holder);
}

void caller_emails_on_gone(caller_emails *state, const ev_head *head, const caller_gone *event) {
    (void)head;
    caller_remove_entry(state, caller_find_person(state, event->person));
}

void caller_emails_on_started(caller_emails *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(state, 0, sizeof *state);
}
