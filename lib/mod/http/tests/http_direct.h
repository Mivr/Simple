#ifndef LIB_MOD_HTTP_TESTS_HTTP_DIRECT_H
#define LIB_MOD_HTTP_TESTS_HTTP_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/http/http.h"
#include "lib/view/declare/declare.h"

enum { HTTP_DIRECT_ROOM = HTTP_SEND_BYTES + 512, HTTP_DIRECT_RECEIVED = 0, HTTP_DIRECT_REFUSED = 1 };

typedef struct http_direct_book {
    unsigned char bytes[HTTP_DIRECT_ROOM];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratches;
    bool refuse;
    bool no_scratch;
    uint32_t scratch_bytes;
} http_direct_book;

typedef struct http_direct_scene {
    const endpoints_state *table;
    uint32_t read_bytes;
    const declare_table *front;
    const unsigned char *tail;
    uint32_t tail_bytes;
    int64_t time_us;
} http_direct_scene;

void http_direct_run(const http_direct_scene *scene, uint32_t handler, const void *event, http_direct_book *book);
bool http_direct_sent(const http_direct_book *book, uint64_t conn, const char *bytes);

#endif
