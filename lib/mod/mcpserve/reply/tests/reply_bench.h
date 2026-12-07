#ifndef LIB_MOD_MCPSERVE_REPLY_TESTS_REPLY_BENCH_H
#define LIB_MOD_MCPSERVE_REPLY_TESTS_REPLY_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/mod/mcpserve/reply/tests/reply_menu.h"
#include "lib/rt/evtest/evtest.h"

enum {
    BENCH_TICK = 4096,
    BENCH_CLOSED = 4099,
    BENCH_SEND = 4100,
    BENCH_REQUEST_1 = 4101,
    BENCH_REQUEST_2 = 4102,
    BENCH_REPLY = 4118,
    BENCH_ASK = 4121,
    BENCH_PENDING = 4125,
    BENCH_RESUMED = 4126
};

enum { BENCH_FRONT = 3, BENCH_REFUSE_SEND = 1 };

enum { BENCH_ANSWER_ROOM = 270000, BENCH_SECOND = 1000000, BENCH_WAIT_S = 100, BENCH_TAIL_ROOM = 65536 };

enum { BENCH_FAMILY_TALLY = 0, BENCH_FAMILY_KIOSK = 1, BENCH_ACTION_ADD = 0, BENCH_ACTION_PING = 2 };

typedef struct bench_pending {
    uint64_t conn;
    uint8_t state;
    uint8_t headers;
    uint8_t reserved[6];
    const char *id_text;
    const char *version;
    const char *method;
    const char *name;
    const char *email;
    uint16_t family;
    uint16_t action;
    uint16_t tool;
    uint16_t reserved_too;
} bench_pending;

typedef struct bench_record {
    uint16_t kind;
    uint8_t reserved[6];
    ev_head head;
    const unsigned char *payload;
} bench_record;

extern const int64_t reply_bench_t0;

bool reply_bench_open(void);
bool reply_bench_reset(void);
evtest_kit *reply_bench_kit(void);
endpoints_state *reply_bench_table(void);
const reply_calls *reply_bench_calls(void);
void reply_bench_refuse(uint32_t kinds);
void reply_bench_store(bool stored);
int64_t reply_bench_time(void);

bench_pending reply_bench_sent(uint64_t conn);
bench_pending bench_parked(uint64_t conn);
uint32_t bench_pack_pending(const bench_pending *spec, unsigned char *payload, uint32_t room);
evtest_rc reply_bench_open_call(const bench_pending *spec);
evtest_rc reply_bench_envelope(uint64_t conn, uint16_t kind);
evtest_rc reply_bench_ask(uint64_t conn);

evtest_rc reply_bench_step_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
evtest_rc reply_bench_fold(uint16_t kind, const void *payload, uint32_t length);
evtest_rc reply_bench_tick(uint32_t missed, int64_t time_us);
evtest_rc bench_ticks(uint32_t count);
evtest_rc bench_closed(uint64_t conn);
evtest_rc reply_bench_send_last(uint64_t conn);
evtest_rc reply_bench_refused(uint64_t origin_seq, uint8_t reason);

typedef struct bench_text {
    const char *text;
    uint64_t conn;
    uint8_t is_error;
    uint8_t reserved[7];
} bench_text;

uint32_t bench_reply_tail(const bench_text *spec, call_reply *fixed, unsigned char *tail);
evtest_rc bench_reply(uint64_t conn, const char *text, uint8_t is_error);
evtest_rc bench_reply_raw(const call_reply *fixed, const unsigned char *tail, uint32_t tail_bytes);

uint32_t reply_bench_count(uint16_t kind);
bool reply_bench_nth(uint16_t kind, uint32_t nth, bench_record *record);
uint32_t reply_bench_outputs(void);
uint32_t reply_bench_answer(uint64_t conn, char *answer, uint32_t room);
const reply_call *reply_bench_call_of(uint64_t conn);
uint32_t reply_bench_used(void);
bool reply_bench_same_answer(uint64_t conn, const mcp_in_t *request, const menu_oracle_mode *mode);
mcp_in_t reply_bench_request(const bench_pending *spec, core_str_t body);

#endif
