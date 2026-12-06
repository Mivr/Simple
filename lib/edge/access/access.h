#ifndef LIB_EDGE_ACCESS_ACCESS_H
#define LIB_EDGE_ACCESS_ACCESS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum { EDGE_ORIGINS = 8, EDGE_HEADERS_MAX = 3328, EDGE_PATH_MAX = 256, EDGE_BODY_MAX = 61440 };

typedef enum edge_rc { EDGE_NEED_MORE = 0, EDGE_RECEIVED, EDGE_REFUSED } edge_rc;

typedef const signin_store *(*edge_keys_fn)(void *context);
typedef const endpoints_rows *(*edge_endpoints_fn)(void *context);

typedef struct edge_access_config {
    edge_keys_fn keys;
    void *keys_context;
    edge_endpoints_fn endpoints;
    void *endpoints_context;
    core_str_t issuer;
    core_str_t audience;
    core_str_t reader_client_id;
    core_str_t origins[EDGE_ORIGINS];
    uint8_t origin_count;
    uint8_t mode;
    uint8_t reserved[6];
} edge_access_config;

typedef struct edge_frame {
    unsigned char *bytes;
    uint32_t len;
    uint32_t capacity;
    int64_t now_utc;
    bool now_known;
    bool peer_done;
    uint8_t reserved[6];
} edge_frame;

typedef struct edge_out {
    unsigned char *event;
    uint32_t capacity;
    uint32_t len;
} edge_out;

edge_rc edge_access_frame(const edge_access_config *config, edge_frame *frame, uint64_t conn, edge_out *out);

#endif
