#ifndef LIB_MOD_MCPSERVE_SRC_MCPSERVE_DIRECTORY_H
#define LIB_MOD_MCPSERVE_SRC_MCPSERVE_DIRECTORY_H

#include <stddef.h>
#include <stdint.h>

enum { MCPSERVE_DIRECTORY_CAP = 256, MCPSERVE_DIRECTORY_EMAIL_MAX = 64, MCPSERVE_DIRECTORY_RESERVED_BYTES = 2 };

typedef struct mcpserve_directory_entry {
    uint32_t person;
    uint16_t email_bytes;
    char email[MCPSERVE_DIRECTORY_EMAIL_MAX];
    uint8_t reserved[MCPSERVE_DIRECTORY_RESERVED_BYTES];
} mcpserve_directory_entry;

typedef struct mcpserve_directory {
    uint32_t count;
    uint32_t full;
    uint32_t ignored;
    uint32_t reserved;
    mcpserve_directory_entry entries[MCPSERVE_DIRECTORY_CAP];
} mcpserve_directory;

_Static_assert(sizeof(mcpserve_directory_entry) == 72, "a directory entry is 72 bytes, as caller_entry");
_Static_assert(offsetof(mcpserve_directory_entry, person) == 0, "person is at 0, as in caller_entry");
_Static_assert(offsetof(mcpserve_directory_entry, email_bytes) == 4, "email_bytes is at 4, as in caller_entry");
_Static_assert(offsetof(mcpserve_directory_entry, email) == 6, "email is at 6, as in caller_entry");
_Static_assert(sizeof(mcpserve_directory) == 18448, "the directory is 18,448 bytes, as caller_emails");
_Static_assert(offsetof(mcpserve_directory, count) == 0, "count is at 0, as in caller_emails");
_Static_assert(offsetof(mcpserve_directory, entries) == 16, "entries are at 16, as in caller_emails");

#endif
