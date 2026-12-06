#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_MEMBERS_COUNTS_MEMBERS_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_MEMBERS_COUNTS_MEMBERS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { COUNTS_MEMBERS_MAX = 64, COUNTS_MEMBER_EMAIL_MAX = 64 };

typedef struct counts_member {
    uint32_t person;
    uint16_t email_bytes;
    uint16_t reserved;
    char email[COUNTS_MEMBER_EMAIL_MAX];
} counts_member;

typedef struct counts_members_book {
    uint32_t count;
    uint32_t ignored;
    counts_member members[COUNTS_MEMBERS_MAX];
} counts_members_book;

typedef struct counts_members_state {
    counts_members_book book;
} counts_members_state;

_Static_assert(sizeof(counts_member) == 72, "a member is 72 bytes");
_Static_assert(sizeof(counts_members_book) == 4616, "the book is 4,616 bytes");

extern const ev_module counts_members_module;

#endif
