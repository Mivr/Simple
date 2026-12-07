#ifndef LIB_RT_EVINBOX_SRC_EVINBOX_INTERNAL_H
#define LIB_RT_EVINBOX_SRC_EVINBOX_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evinbox/evinbox.h"

enum { EVINBOX_HEADER_BYTES = 8 };

typedef struct evinbox_header {
    uint16_t kind;
    uint16_t zero;
    uint32_t len;
} evinbox_header;

bool evinbox_storage_sound(const evinbox *inbox);
bool evinbox_fields_sound(const evinbox *inbox);
uint64_t evinbox_entry_bytes(uint32_t len);
bool evinbox_read_header(const evinbox *inbox, uint32_t offset, evinbox_header *header);
bool evinbox_front(const evinbox *inbox, evinbox_header *header);

#endif
