#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/demo_tally/counts/counts_members/src/counts_members_glue.h"

static void counts_members_ignore(counts_members_book *book) {
    if (book->ignored < UINT32_MAX) book->ignored++;
}

static void counts_members_append(counts_members_book *book, uint32_t person, core_str_t email) {
    counts_member *member = &book->members[book->count];
    memset(member, 0, sizeof *member);
    member->person = person;
    member->email_bytes = (uint16_t)email.len;
    memcpy(member->email, email.ptr, email.len);
    book->count++;
}

void counts_members_members_on_known(counts_members_book *state, const ev_head *head, const caller_known *event,
                                     ev_bytes tail) {
    core_str_t email = {(const char *)tail.bytes, event->email_bytes};
    uint32_t held;
    (void)head;
    if (tail.len != event->email_bytes || !counts_members_email_well_formed(email)) {
        counts_members_ignore(state);
        return;
    }
    held = counts_members_find(state, email);
    if (held != COUNTS_MEMBERS_NONE) {
        if (state->members[held].person != event->person) counts_members_ignore(state);
    } else if (state->count >= COUNTS_MEMBERS_MAX || event->person != state->count + 1u) {
        counts_members_ignore(state);
    } else {
        counts_members_append(state, event->person, email);
    }
}
