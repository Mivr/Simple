#ifndef LIB_MOD_ENDPOINTS_CATALOG_ENDPOINTS_CATALOG_H
#define LIB_MOD_ENDPOINTS_CATALOG_ENDPOINTS_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { ENDPOINTS_VERDICT_BYTES = 48, ENDPOINTS_HASH_BYTES = 32 };

enum {
    ENDPOINTS_ACCEPTED = 1, ENDPOINTS_NOT_FRONT = 2, ENDPOINTS_SECOND_SERVER = 3, ENDPOINTS_NAME_TAKEN = 4,
    ENDPOINTS_FULL = 5, ENDPOINTS_MALFORMED = 6
};

enum { ENDPOINTS_ENDPOINT_BYTES = 72, ENDPOINTS_ROWS_MAX = 8, ENDPOINTS_PATH_MAX = 64, ENDPOINTS_ENDPOINT_RESERVED_BYTES = 4 };

enum { ENDPOINTS_ROWS_BYTES = 584, ENDPOINTS_ROWS_HEAD_BYTES = 8, ENDPOINTS_ROWS_RESERVED_BYTES = 7 };

enum { ENDPOINTS_SERVE_MCP = 1, ENDPOINTS_VERB_CODE_MAX = 7 };

typedef struct {
    call_address address;
    uint8_t row_kind;
    uint8_t verdict;
    uint16_t row;
    uint32_t generation;
    uint32_t reserved;
    uint8_t hash[ENDPOINTS_HASH_BYTES];
} endpoints_verdict;

typedef struct {
    char path[ENDPOINTS_PATH_MAX];
    uint8_t path_bytes;
    uint8_t verbs;
    uint8_t serve;
    uint8_t accepted;
    uint32_t reserved;
} endpoints_endpoint;

typedef struct {
    uint8_t endpoint_count;
    uint8_t reserved[ENDPOINTS_ROWS_RESERVED_BYTES];
    endpoints_endpoint endpoints[ENDPOINTS_ROWS_MAX];
} endpoints_rows;

_Static_assert(sizeof(endpoints_verdict) == ENDPOINTS_VERDICT_BYTES, "endpoints_verdict is 48 bytes");
_Static_assert(offsetof(endpoints_verdict, address) == 0, "endpoints_verdict.address is at 0");
_Static_assert(offsetof(endpoints_verdict, address.system) == 0, "endpoints_verdict.address.system is at 0");
_Static_assert(offsetof(endpoints_verdict, address.slot) == 2, "endpoints_verdict.address.slot is at 2");
_Static_assert(offsetof(endpoints_verdict, row_kind) == 4, "endpoints_verdict.row_kind is at 4");
_Static_assert(offsetof(endpoints_verdict, verdict) == 5, "endpoints_verdict.verdict is at 5");
_Static_assert(offsetof(endpoints_verdict, row) == 6, "endpoints_verdict.row is at 6");
_Static_assert(offsetof(endpoints_verdict, generation) == 8, "endpoints_verdict.generation is at 8");
_Static_assert(offsetof(endpoints_verdict, reserved) == 12, "endpoints_verdict.reserved is at 12");
_Static_assert(offsetof(endpoints_verdict, hash) == 16, "endpoints_verdict.hash is at 16");

_Static_assert(sizeof(endpoints_endpoint) == ENDPOINTS_ENDPOINT_BYTES, "endpoints_endpoint is 72 bytes");
_Static_assert(offsetof(endpoints_endpoint, path) == 0, "endpoints_endpoint.path is at 0");
_Static_assert(offsetof(endpoints_endpoint, path_bytes) == 64, "endpoints_endpoint.path_bytes is at 64");
_Static_assert(offsetof(endpoints_endpoint, verbs) == 65, "endpoints_endpoint.verbs is at 65");
_Static_assert(offsetof(endpoints_endpoint, serve) == 66, "endpoints_endpoint.serve is at 66");
_Static_assert(offsetof(endpoints_endpoint, accepted) == 67, "endpoints_endpoint.accepted is at 67");
_Static_assert(offsetof(endpoints_endpoint, reserved) == 68, "endpoints_endpoint.reserved is at 68");

_Static_assert(sizeof(endpoints_rows) == ENDPOINTS_ROWS_BYTES, "endpoints_rows is 584 bytes");
_Static_assert(offsetof(endpoints_rows, endpoint_count) == 0, "endpoints_rows.endpoint_count is at 0");
_Static_assert(offsetof(endpoints_rows, reserved) == 1, "endpoints_rows.reserved is at 1");
_Static_assert(offsetof(endpoints_rows, endpoints) == ENDPOINTS_ROWS_HEAD_BYTES, "endpoints_rows.endpoints is at 8");

extern const ev_entry endpoints_verdict_entry;
extern const ev_catalog endpoints_library;

bool endpoints_route_table(const endpoints_rows *rows, httproute_row *row_space, httproute_table *table);

#endif
