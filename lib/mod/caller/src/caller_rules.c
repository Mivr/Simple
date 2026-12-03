#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/caller/src/caller_rules.h"
#include "lib/view/caller/caller.h"

uint32_t caller_held_count(const caller_emails *state) {
    return state->count < CALLER_EMAILS_CAP ? state->count : CALLER_EMAILS_CAP;
}

static core_str_t entry_email(const caller_entry *entry) {
    uint32_t bytes = entry->email_bytes < CALLER_ENTRY_EMAIL_MAX ? entry->email_bytes : CALLER_ENTRY_EMAIL_MAX;
    return (core_str_t){entry->email, bytes};
}

uint32_t caller_find_person(const caller_emails *state, uint32_t person) {
    uint32_t count = caller_held_count(state);
    for (uint32_t index = 0; index < count; index++) {
        if (state->entries[index].person == person) return index;
    }
    return CALLER_NO_ENTRY;
}

uint32_t caller_find_email(const caller_emails *state, core_str_t email) {
    uint32_t count = caller_held_count(state);
    for (uint32_t index = 0; index < count; index++) {
        if (caller_email_equal(entry_email(&state->entries[index]), email)) return index;
    }
    return CALLER_NO_ENTRY;
}

bool caller_email_admitted(const caller_known *event, ev_bytes tail) {
    if (event->person == 0u || event->email_bytes == 0u) return false;
    if (event->email_bytes > CALLER_ENTRY_EMAIL_MAX || event->email_bytes > tail.len) return false;
    return tail.bytes != NULL;
}

void caller_write_entry(caller_entry *entry, uint32_t person, core_str_t email) {
    memset(entry, 0, sizeof *entry);
    entry->person = person;
    entry->email_bytes = (uint16_t)email.len;
    memcpy(entry->email, email.ptr, email.len);
}

void caller_remove_entry(caller_emails *state, uint32_t index) {
    uint32_t count = caller_held_count(state);
    if (index >= count) return;
    memmove(&state->entries[index], &state->entries[index + 1u], (count - index - 1u) * sizeof state->entries[0]);
    memset(&state->entries[count - 1u], 0, sizeof state->entries[0]);
    state->count = count - 1u;
}

void caller_count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}
