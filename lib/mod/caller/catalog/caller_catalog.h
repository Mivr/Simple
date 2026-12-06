#ifndef LIB_MOD_CALLER_CATALOG_CALLER_CATALOG_H
#define LIB_MOD_CALLER_CATALOG_CALLER_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { CALLER_ASK_BYTES = 16, CALLER_KNOWN_BYTES = 16, CALLER_GONE_BYTES = 8, CALLER_REFUSED_BYTES = 16 };

enum { CALLER_EMAIL_MAX = 254, CALLER_NAME_MAX = 64, CALLER_ASK_TAIL_MAX = 318 };

enum { CALLER_ASK_RESERVED_BYTES = 3, CALLER_REFUSED_RESERVED_BYTES = 5 };

enum { CALLER_BAD_EMAIL = 1, CALLER_FULL = 2, CALLER_NOT_ADDED = 3 };

typedef struct caller_ask {
    uint64_t conn;
    uint16_t email_bytes;
    uint16_t name_bytes;
    uint8_t reader;
    uint8_t reserved[CALLER_ASK_RESERVED_BYTES];
} caller_ask;

typedef struct caller_known {
    uint64_t conn;
    uint32_t person;
    uint16_t email_bytes;
    uint16_t reserved;
} caller_known;

typedef struct caller_gone {
    uint32_t person;
    uint32_t reserved;
} caller_gone;

typedef struct caller_refused {
    uint64_t conn;
    uint16_t email_bytes;
    uint8_t reason;
    uint8_t reserved[CALLER_REFUSED_RESERVED_BYTES];
} caller_refused;

_Static_assert(sizeof(caller_ask) == CALLER_ASK_BYTES, "caller_ask is 16 bytes");
_Static_assert(offsetof(caller_ask, conn) == 0, "caller_ask.conn is at 0");
_Static_assert(offsetof(caller_ask, email_bytes) == 8, "caller_ask.email_bytes is at 8");
_Static_assert(offsetof(caller_ask, name_bytes) == 10, "caller_ask.name_bytes is at 10");
_Static_assert(offsetof(caller_ask, reader) == 12, "caller_ask.reader is at 12");
_Static_assert(offsetof(caller_ask, reserved) == 13, "caller_ask.reserved is at 13");
_Static_assert(sizeof(((caller_ask *)0)->reserved) == CALLER_ASK_RESERVED_BYTES, "caller_ask.reserved is 3 bytes");

_Static_assert(sizeof(caller_known) == CALLER_KNOWN_BYTES, "caller_known is 16 bytes");
_Static_assert(offsetof(caller_known, conn) == 0, "caller_known.conn is at 0");
_Static_assert(offsetof(caller_known, person) == 8, "caller_known.person is at 8");
_Static_assert(offsetof(caller_known, email_bytes) == 12, "caller_known.email_bytes is at 12");
_Static_assert(offsetof(caller_known, reserved) == 14, "caller_known.reserved is at 14");

_Static_assert(sizeof(caller_gone) == CALLER_GONE_BYTES, "caller_gone is 8 bytes");
_Static_assert(offsetof(caller_gone, person) == 0, "caller_gone.person is at 0");
_Static_assert(offsetof(caller_gone, reserved) == 4, "caller_gone.reserved is at 4");

_Static_assert(sizeof(caller_refused) == CALLER_REFUSED_BYTES, "caller_refused is 16 bytes");
_Static_assert(offsetof(caller_refused, conn) == 0, "caller_refused.conn is at 0");
_Static_assert(offsetof(caller_refused, email_bytes) == 8, "caller_refused.email_bytes is at 8");
_Static_assert(offsetof(caller_refused, reason) == 10, "caller_refused.reason is at 10");
_Static_assert(offsetof(caller_refused, reserved) == 11, "caller_refused.reserved is at 11");
_Static_assert(sizeof(((caller_refused *)0)->reserved) == CALLER_REFUSED_RESERVED_BYTES, "caller_refused.reserved is 5 bytes");

extern const ev_entry caller_ask_entry;
extern const ev_entry caller_known_entry;
extern const ev_entry caller_gone_entry;
extern const ev_entry caller_refused_entry;
extern const ev_catalog caller_library;

#endif
