#ifndef LIB_MOD_DECLARE_CATALOG_DECLARE_CATALOG_H
#define LIB_MOD_DECLARE_CATALOG_DECLARE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { DECLARE_ROW_BYTES = 48, DECLARE_WIRE_MAX = 32768, DECLARE_HASH_BYTES = 32, DECLARE_ROW_MAX = 191 };

enum { DECLARE_TOOL = 1, DECLARE_FAMILY = 2, DECLARE_ACTION = 3, DECLARE_SERVER = 4, DECLARE_ENDPOINT = 5 };

typedef struct declare_row {
    call_address address;
    uint8_t row_kind;
    uint8_t reserved;
    uint16_t row;
    uint32_t wire_bytes;
    uint32_t reserved_wire;
    uint8_t hash[DECLARE_HASH_BYTES];
} declare_row;

_Static_assert(sizeof(declare_row) == DECLARE_ROW_BYTES, "declare_row is 48 bytes");
_Static_assert(offsetof(declare_row, address) == 0, "declare_row.address is at 0");
_Static_assert(offsetof(declare_row, address.system) == 0, "declare_row.address.system is at 0");
_Static_assert(offsetof(declare_row, address.slot) == 2, "declare_row.address.slot is at 2");
_Static_assert(offsetof(declare_row, row_kind) == 4, "declare_row.row_kind is at 4");
_Static_assert(offsetof(declare_row, reserved) == 5, "declare_row.reserved is at 5");
_Static_assert(offsetof(declare_row, row) == 6, "declare_row.row is at 6");
_Static_assert(offsetof(declare_row, wire_bytes) == 8, "declare_row.wire_bytes is at 8");
_Static_assert(offsetof(declare_row, reserved_wire) == 12, "declare_row.reserved_wire is at 12");
_Static_assert(offsetof(declare_row, hash) == 16, "declare_row.hash is at 16");

extern const ev_entry declare_row_entry;
extern const ev_catalog declare_library;

#endif
