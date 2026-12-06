#ifndef SYSTEMS_MONEY_BOOKS_MONTHEND_TESTS_MONTHEND_BENCH_H
#define SYSTEMS_MONEY_BOOKS_MONTHEND_TESTS_MONTHEND_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/monthend/monthend.h"

enum { BENCH_SYSTEM = 2, BENCH_SLOT = 5, BENCH_TOOL = 12, BENCH_MICROS = 1000000 };

enum { BENCH_NOTHING = 100, BENCH_ACCEPTED = 101, BENCH_ODD = 102 };

enum { SINK_RECORDS = 4, SINK_RECORD_BYTES = 256 };

typedef struct direct_sink {
    uint16_t kinds[SINK_RECORDS];
    uint32_t lengths[SINK_RECORDS];
    _Alignas(8) unsigned char bytes[SINK_RECORDS][SINK_RECORD_BYTES];
    uint32_t reserves;
    uint32_t commits;
} direct_sink;

typedef struct bench_request {
    uint16_t kind;
    uint32_t length;
    const void *payload;
    int64_t seconds;
} bench_request;

bool bench_open(void);
evtest_kit *bench_kit(void);
const monthend_months *bench_months(void);
bool bench_preset(const monthend_months *months);
bool bench_fold(uint16_t kind, const void *payload, uint32_t length, int64_t seconds);
evtest_rc bench_deliver(const bench_request *request);
void bench_direct(const bench_request *request, const monthend_months *months, int64_t time_us, direct_sink *sink);
call_request bench_call(uint32_t person);

uint32_t bench_count(void);
uint16_t bench_kind(uint32_t index);
const unsigned char *bench_payload(uint32_t index, uint32_t *length);
bool bench_answered(uint32_t index, books_answered *answered);
uint8_t bench_outcome(const bench_request *request);
uint32_t bench_direct_folds(void);

#endif
