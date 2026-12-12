#ifndef LIB_MOD_MCPSERVE_TESTS_MCPSERVE_BENCH_H
#define LIB_MOD_MCPSERVE_TESTS_MCPSERVE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/tests/mcpserve_menu.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/declare/declare.h"

enum {
    BENCH_TICK = 4096,
    BENCH_RECEIVED = 4097,
    BENCH_HTTP_REFUSED = 4098,
    BENCH_CLOSED = 4099,
    BENCH_SEND = 4100,
    BENCH_REQUEST_1 = 4101,
    BENCH_REQUEST_2 = 4102,
    BENCH_ASKED = 4117,
    BENCH_REPLY = 4118,
    BENCH_ROW = 4119,
    BENCH_VERDICT = 4120,
    BENCH_ASK = 4121,
    BENCH_KNOWN = 4122,
    BENCH_GONE = 4123,
    BENCH_CALLER_REFUSED = 4124,
    BENCH_PENDING = 4125,
    BENCH_RESUMED = 4126,
    BENCH_WAKE = 4127
};

enum { BENCH_FRONT = 3, BENCH_REFUSE_PENDING = 1, BENCH_REFUSE_RESUMED = 2, BENCH_REFUSE_ASK = 4 };

enum { BENCH_MODE_ENFORCE = 1, BENCH_MODE_LOG = 2, BENCH_IDENTITY_EMAIL = 1, BENCH_IDENTITY_READER = 2 };

enum { BENCH_ANSWER_ROOM = 270000, BENCH_SECOND = 1000000 };

typedef struct bench_http {
    uint64_t conn;
    caller_check check;
    const char *path;
    const char *kid;
    const char *email;
    const char *claim;
    const char *version;
    const char *method;
    const char *name;
    const char *body;
    uint32_t body_bytes;
    uint8_t verb;
    uint8_t headers;
    uint8_t force_headers;
    uint8_t reserved;
} bench_http;

typedef struct bench_record {
    uint16_t kind;
    uint8_t reserved[6];
    ev_head head;
    const unsigned char *payload;
} bench_record;

extern const int64_t bench_t0;

bool mcpserve_bench_open(void);
bool mcpserve_bench_reset(void);
bool bench_open_with(const endpoints_state *table);
bool bench_front(const declare_table *table);
const ev_catalog *bench_catalog_of(void);
evtest_kit *mcpserve_bench_kit(void);
endpoints_state *mcpserve_bench_table(void);
const mcpserve_calls *bench_calls(void);
void mcpserve_bench_refuse(uint32_t kinds);
void mcpserve_bench_store(bool stored);
int64_t mcpserve_bench_time(void);
bench_http mcpserve_bench_call(uint64_t conn, const char *email, const char *body);
uint32_t bench_pack(const bench_http *http, unsigned char *payload, uint32_t room);
evtest_rc bench_step_http(const bench_http *http);
evtest_rc bench_step_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
evtest_rc mcpserve_bench_fold(uint16_t kind, const void *payload, uint32_t length);
evtest_rc mcpserve_bench_route(const ev_step_refused *refused);
evtest_rc bench_known(uint64_t conn, uint32_t person, const char *email);
evtest_rc bench_caller_refused(uint64_t conn, uint8_t reason, const char *email);
evtest_rc mcpserve_bench_tick(uint32_t missed, int64_t time_us);
evtest_rc bench_send_last(uint64_t conn);
uint32_t mcpserve_bench_count(uint16_t kind);
bool bench_nth(uint16_t kind, uint32_t nth, bench_record *record);
uint32_t mcpserve_bench_outputs(void);
uint32_t mcpserve_bench_answer(uint64_t conn, char *answer, uint32_t room);
const mcpserve_call *bench_call_of(uint64_t conn);
uint32_t bench_used(void);
uint32_t bench_oracle(const bench_http *http, const menu_oracle_mode *mode, char *answer, uint32_t room);
bool bench_same_answer(uint64_t conn, const bench_http *http, const menu_oracle_mode *mode);
bool bench_envelope(uint32_t nth, call_request *request, core_str_t *args);

#endif
