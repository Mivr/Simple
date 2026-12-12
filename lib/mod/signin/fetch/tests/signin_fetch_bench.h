#ifndef LIB_MOD_SIGNIN_FETCH_TESTS_SIGNIN_FETCH_BENCH_H
#define LIB_MOD_SIGNIN_FETCH_TESTS_SIGNIN_FETCH_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "lib/rt/evtest/evtest.h"

enum {
    SIGNIN_FETCH_BENCH_TICK = 4096,
    SIGNIN_FETCH_BENCH_LINE = 4097,
    SIGNIN_FETCH_BENCH_RECEIVED = 4098,
    SIGNIN_FETCH_BENCH_REFUSED = 4099,
    SIGNIN_FETCH_BENCH_ISSUER = 4100,
    SIGNIN_FETCH_BENCH_WANTED = 4101,
    SIGNIN_FETCH_BENCH_NOW = 4102,
    SIGNIN_FETCH_BENCH_STATUS = 4103,
    SIGNIN_FETCH_BENCH_FETCHED = 4104,
    SIGNIN_FETCH_BENCH_WANT = 4105,
    SIGNIN_FETCH_BENCH_GO = 4106,
    SIGNIN_FETCH_BENCH_RESULT = 4107,
    SIGNIN_FETCH_BENCH_DONE = 4108,
    SIGNIN_FETCH_BENCH_REQUEST = 4109,
    SIGNIN_FETCH_BENCH_ANSWERED = 4110,
    SIGNIN_FETCH_BENCH_WAKE = 4112,
    SIGNIN_FETCH_BENCH_HOLD = 4113
};

enum {
    SIGNIN_FETCH_BENCH_SECOND = 1000000,
    SIGNIN_FETCH_BENCH_TAIL = 512,
    SIGNIN_FETCH_BENCH_FETCHED_BYTES = 2888
};

typedef struct signin_fetch_bench_ledger {
    uint32_t started;
    uint32_t ended;
    uint32_t wants;
    uint32_t gos;
    uint32_t requests;
    uint32_t results;
    uint32_t fetched;
    uint32_t dones;
    signin_fetch_status last_started;
    signin_fetch_status last_ended;
    outcall_want last_want;
    outcall_request last_request;
    outcall_result last_result;
    outcall_done last_done;
    uint64_t last_go_seq;
    uint32_t request_tail_bytes;
    uint32_t fetched_bytes;
    char request_tail[SIGNIN_FETCH_BENCH_TAIL];
    _Alignas(8) unsigned char last_fetched[SIGNIN_FETCH_BENCH_FETCHED_BYTES];
} signin_fetch_bench_ledger;

extern const int64_t signin_fetch_bench_t0;
extern const char signin_fetch_bench_host[];

bool signin_fetch_bench_open(void);
evtest_kit *signin_fetch_bench_kit(void);
const signin_fetch_bench_ledger *signin_fetch_bench_book(void);
const signin_pace *signin_fetch_bench_pace(void);
const signin_store *signin_fetch_bench_keys(void);
const outcall_calls *signin_fetch_bench_calls(void);
int64_t signin_fetch_bench_now(void);
void signin_fetch_bench_pass(uint32_t seconds);
void signin_fetch_bench_refuse(bool wanted);
void signin_fetch_bench_blob(const void *bytes, uint32_t length, const unsigned char *hash);
evtest_rc signin_fetch_bench_step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
evtest_rc signin_fetch_bench_kit_step(const evtest_event *event);
evtest_rc signin_fetch_bench_tick_at(int64_t time_us, uint32_t missed);
evtest_rc signin_fetch_bench_tick(uint32_t missed);
uint32_t signin_fetch_bench_ticks_until_ended(uint32_t most);
uint32_t signin_fetch_bench_ticks_until_started(uint32_t most);
evtest_rc signin_fetch_bench_issuer(const char *host);
evtest_rc signin_fetch_bench_fetch_now(void);
evtest_rc signin_fetch_bench_token(uint8_t verdict);
outcall_answered signin_fetch_bench_answered_of(uint64_t go_seq, uint8_t outcome, uint16_t status);
evtest_rc signin_fetch_bench_answered(const outcall_answered *fixed, const void *body, uint32_t bytes);
evtest_rc signin_fetch_bench_answer(uint16_t status, const void *body, uint32_t bytes);
evtest_rc signin_fetch_bench_start(uint64_t starts);
evtest_rc signin_fetch_bench_preset(const signin_pace *pace);
evtest_rc signin_fetch_bench_fold(uint16_t kind, const void *payload, uint32_t length, bool stored);
evtest_rc signin_fetch_bench_deliver(uint16_t kind, const void *payload, uint32_t length, bool stored);
bool signin_fetch_bench_in_flight(void);
bool signin_fetch_bench_begin(void);
uint32_t signin_fetch_bench_count(uint16_t kind);

#endif
