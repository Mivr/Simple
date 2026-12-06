#ifndef LIB_MOD_CALLER_CALLER_H
#define LIB_MOD_CALLER_CALLER_H

#include <stdint.h>

#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { CALLER_EMAILS_CAP = 256, CALLER_ENTRY_EMAIL_MAX = 64, CALLER_ENTRY_RESERVED_BYTES = 2 };

typedef struct caller_entry {
    uint32_t person;
    uint16_t email_bytes;
    char email[CALLER_ENTRY_EMAIL_MAX];
    uint8_t reserved[CALLER_ENTRY_RESERVED_BYTES];
} caller_entry;

typedef struct caller_emails {
    uint32_t count;
    uint32_t full;
    uint32_t ignored;
    uint32_t reserved;
    caller_entry entries[CALLER_EMAILS_CAP];
} caller_emails;

typedef struct caller_state {
    caller_emails emails;
} caller_state;

_Static_assert(sizeof(caller_entry) == 72, "a directory entry is 72 bytes");
_Static_assert(offsetof(caller_entry, person) == 0, "caller_entry.person is at 0");
_Static_assert(offsetof(caller_entry, email_bytes) == 4, "caller_entry.email_bytes is at 4");
_Static_assert(offsetof(caller_entry, email) == 6, "caller_entry.email is at 6");
_Static_assert(offsetof(caller_entry, reserved) == 70, "caller_entry.reserved is at 70");
_Static_assert(sizeof(caller_emails) == 18448, "the directory is 18,448 bytes");
_Static_assert(offsetof(caller_emails, count) == 0, "caller_emails.count is at 0");
_Static_assert(offsetof(caller_emails, full) == 4, "caller_emails.full is at 4");
_Static_assert(offsetof(caller_emails, ignored) == 8, "caller_emails.ignored is at 8");
_Static_assert(offsetof(caller_emails, reserved) == 12, "caller_emails.reserved is at 12");
_Static_assert(offsetof(caller_emails, entries) == 16, "caller_emails.entries is at 16");
_Static_assert(sizeof(caller_state) == sizeof(caller_emails), "the state is the directory");

extern const ev_module caller_module;

#endif
