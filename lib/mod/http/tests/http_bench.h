#ifndef LIB_MOD_HTTP_TESTS_HTTP_BENCH_H
#define LIB_MOD_HTTP_TESTS_HTTP_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/http/http.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/declare/declare.h"

enum {
    HTTP_BENCH_RECEIVED_KIND = 4096,
    HTTP_BENCH_REFUSED_KIND = 4097,
    HTTP_BENCH_SEND_KIND = 4099,
    HTTP_BENCH_TAIL_BYTES = 70000,
    HTTP_BENCH_POST = 1 << (1 - 1),
    HTTP_BENCH_GET = 1 << (2 - 1),
    HTTP_BENCH_HEAD = 1 << (3 - 1)
};

static const uint64_t http_bench_conn = 0x0000000700000003u;
static const int64_t http_bench_time = 1764965000000000;

typedef struct http_bench_request {
    uint16_t path_bytes;
    uint8_t verb;
    bool stored;
    int64_t time_us;
    const char *path;
} http_bench_request;

bool http_bench_open(void);
evtest_kit *http_bench_kit(void);
endpoints_state *http_bench_scene(void);
bool http_bench_preset(void);
bool http_bench_front(const declare_table *table);
const endpoints_state *http_bench_table_now(void);
const declare_table *http_bench_front_now(void);
void http_bench_add_row(uint8_t index, const char *path, uint8_t verbs);
void http_bench_mcp_table(void);
http_bench_request http_bench_ask(const char *path, uint8_t verb);
http_refused http_bench_refusal(uint8_t reason, uint16_t status);
http_received http_bench_receipt(void);
evtest_rc http_bench_deliver(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const http_bench_request *request);
evtest_rc http_bench_refuse(http_refused *event, const http_bench_request *request);
evtest_rc http_bench_receive(http_received *event, const http_bench_request *request);
bool http_bench_answers(uint64_t conn, const char *bytes);
bool http_bench_silent(void);

#endif
