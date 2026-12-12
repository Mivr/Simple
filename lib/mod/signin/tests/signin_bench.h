#ifndef LIB_MOD_SIGNIN_TESTS_SIGNIN_BENCH_H
#define LIB_MOD_SIGNIN_TESTS_SIGNIN_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/mod/signin/signin.h"
#include "lib/rt/evtest/evtest.h"

enum {
    SIGNIN_BENCH_TICK = 4096,
    SIGNIN_BENCH_LINE = 4097,
    SIGNIN_BENCH_RECEIVED = 4098,
    SIGNIN_BENCH_REFUSED = 4099,
    SIGNIN_BENCH_ISSUER = 4100,
    SIGNIN_BENCH_WANTED = 4101,
    SIGNIN_BENCH_FETCHED = 4102,
    SIGNIN_BENCH_WAKE = 4103
};

enum { SIGNIN_BENCH_RECORD_BYTES = 4096, SIGNIN_BENCH_SECOND = 1000000, SIGNIN_BENCH_TEXT = 1100 };

typedef struct signin_bench_call {
    caller_check check;
    const char *kid;
    const char *email;
    const char *claim;
    uint8_t reason;
    uint8_t reserved[7];
} signin_bench_call;

typedef struct signin_bench_record {
    _Alignas(8) unsigned char bytes[SIGNIN_BENCH_RECORD_BYTES];
    uint32_t length;
    uint32_t reserved;
} signin_bench_record;

extern const int64_t signin_bench_t0;
extern const char signin_bench_host[];

bool signin_bench_open(void);
bool signin_bench_reset(void);
evtest_kit *signin_bench_kit(void);
const signin_store *signin_bench_keys(void);
const signin_limiter *signin_bench_limiter(void);
signin_bench_call signin_bench_checked(uint8_t verdict, uint8_t mode, const char *kid);
void signin_bench_received_record(signin_bench_record *record, const signin_bench_call *call);
void signin_bench_refused_record(signin_bench_record *record, const signin_bench_call *call);
void signin_bench_issuer_record(signin_bench_record *record, const void *host, uint32_t host_bytes);
void signin_bench_fetched_record(signin_bench_record *record, const char *issuer, const void *keys, uint32_t bytes);
void signin_bench_keys_of(unsigned char *keys, uint32_t count, uint32_t seed);
evtest_rc signin_bench_step(uint16_t kind, const signin_bench_record *record, int64_t time_us, bool stored);
evtest_rc signin_bench_fold(uint16_t kind, const signin_bench_record *record, int64_t time_us, bool stored);
evtest_rc signin_bench_received(const signin_bench_call *call, int64_t time_us);
evtest_rc signin_bench_refused(const signin_bench_call *call, int64_t time_us);
evtest_rc signin_bench_issuer(const char *host, int64_t time_us);
evtest_rc signin_bench_fetched(const char *issuer, uint32_t count, int64_t time_us);
evtest_rc signin_bench_tick(int64_t time_us, uint32_t missed);
evtest_rc signin_bench_start(uint64_t starts, int64_t time_us);
evtest_rc signin_bench_fold_started(uint64_t starts);
evtest_rc signin_bench_fold_wake(uint32_t after_s);
void signin_bench_fold_directly(uint32_t selector, uint32_t row, const signin_bench_record *record, int64_t time_us);
uint32_t signin_bench_count(uint16_t kind);
bool signin_bench_line(uint32_t nth, char *text, uint32_t cap);
uint8_t signin_bench_wanted(void);
bool signin_bench_said(const char *expected);

#endif
