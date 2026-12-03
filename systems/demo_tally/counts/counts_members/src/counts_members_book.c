#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/caller/caller.h"
#include "systems/demo_tally/counts/counts_members/src/counts_members_glue.h"

enum { EMAIL_FIRST = 0x21, EMAIL_LAST = 0x7E };

bool counts_members_email_well_formed(core_str_t email) {
    size_t signs = 0;
    size_t sign_at = 0;
    if (email.len < 1u || email.len > COUNTS_MEMBER_EMAIL_MAX) return false;
    for (size_t place = 0; place < email.len; place++) {
        unsigned char letter = (unsigned char)email.ptr[place];
        if (letter < EMAIL_FIRST || letter > EMAIL_LAST) return false;
        if (letter == '@') {
            signs++;
            sign_at = place;
        }
    }
    return signs == 1u && sign_at > 0u && sign_at + 1u < email.len;
}

uint32_t counts_members_held_count(const counts_members_book *book) {
    return book->count < COUNTS_MEMBERS_MAX ? book->count : COUNTS_MEMBERS_MAX;
}

bool counts_members_held(const counts_member *member) {
    return member->person != 0u && member->email_bytes >= 1u && member->email_bytes <= COUNTS_MEMBER_EMAIL_MAX;
}

core_str_t counts_members_held_email(const counts_member *member) {
    return (core_str_t){member->email, member->email_bytes};
}

uint32_t counts_members_find(const counts_members_book *book, core_str_t email) {
    uint32_t count = counts_members_held_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const counts_member *member = &book->members[index];
        if (counts_members_held(member) && caller_email_equal(counts_members_held_email(member), email)) return index;
    }
    return COUNTS_MEMBERS_NONE;
}
