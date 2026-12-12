#ifndef LIB_MOD_OUTCALL_TESTS_OUTCALL_BENCH_H
#define LIB_MOD_OUTCALL_TESTS_OUTCALL_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/outcall/tests/outcall_codec.h"
#include "lib/rt/evtest/evtest.h"

enum {
    OUTCALL_BENCH_TICK = 4096,
    OUTCALL_BENCH_WANT = 4097,
    OUTCALL_BENCH_GO = 4098,
    OUTCALL_BENCH_RESULT = 4099,
    OUTCALL_BENCH_DONE = 4100,
    OUTCALL_BENCH_REQUEST = 4101,
    OUTCALL_BENCH_ANSWERED = 4102,
    OUTCALL_BENCH_STORED = 4103,
    OUTCALL_BENCH_WAKE = 4104
};

enum { OUTCALL_BENCH_SYSTEM = 3 };

enum { OUTCALL_BENCH_LEDGER = 64 };

typedef struct outcall_bench_want_line {
    uint32_t call;
    uint16_t service;
    uint8_t ended_unsure;
    uint8_t last_outcome;
    uint32_t dones;
    uint32_t gos;
    uint32_t requests;
    uint32_t reserved;
    uint64_t last_go_seq;
} outcall_bench_want_line;

typedef struct outcall_bench_ledger {
    outcall_bench_want_line lines[OUTCALL_BENCH_LEDGER];
    uint32_t count;
    uint32_t go_not_from_tick;
    uint32_t go_after_unsure;
    uint32_t request_after_unsure;
    uint32_t done_twice;
    uint32_t done_unasked;
} outcall_bench_ledger;

extern const int64_t outcall_bench_t0;

bool outcall_bench_open(void);
bool outcall_bench_reset(void);
evtest_kit *outcall_bench_kit(void);
const outcall_calls *outcall_bench_calls(void);
const outcall_blobs *outcall_bench_blobs(void);
const outcall_bench_ledger *outcall_bench_book(void);
outcall_want outcall_bench_want_of(uint32_t call, uint16_t service, uint32_t budget_ms, uint8_t attempts_max);
evtest_rc outcall_bench_step_want(const outcall_want *want, int64_t time_us);
evtest_rc outcall_bench_want(uint32_t call, uint16_t service);
evtest_rc outcall_bench_tick(int64_t time_us, uint32_t missed);
evtest_rc outcall_bench_result(const outcall_result *result, int64_t time_us);
evtest_rc outcall_bench_answered(const outcall_answered *answered, int64_t time_us);
evtest_rc outcall_bench_stored(const io_blob_stored *stored, int64_t time_us);
io_blob_stored outcall_bench_stored_of(uint16_t system, uint8_t source, uint8_t outcome);
evtest_rc outcall_bench_start(uint64_t starts, int64_t time_us);
evtest_rc outcall_bench_step(const evtest_event *event);
evtest_rc outcall_bench_step_stored(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
outcall_answered outcall_bench_answered_of(uint64_t go_seq, uint8_t outcome, uint16_t status);
uint64_t outcall_bench_send(uint32_t call, uint16_t service, int64_t time_us);
outcall_go outcall_bench_go_at(uint32_t nth);
outcall_done outcall_bench_done_at(uint32_t nth);
evtest_rc outcall_bench_fold(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
uint32_t outcall_bench_count(uint16_t kind);
bool outcall_bench_nth(uint16_t kind, uint32_t nth, void *payload, uint32_t length);
bool outcall_bench_only_done(const outcall_done *expected);
outcall_result outcall_bench_result_of(uint64_t go_seq, uint8_t outcome, uint8_t exchanged, uint16_t status);
uint64_t outcall_bench_go_seq(uint32_t call);
uint32_t outcall_bench_dones(uint32_t call);
uint32_t outcall_bench_gos(uint32_t call);
uint32_t outcall_bench_faults(void);

#endif
