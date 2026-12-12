#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_TESTS_ICASH_PARSE_RECEIPTS_BENCH_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_TESTS_ICASH_PARSE_RECEIPTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"

enum {
    BENCH_SYSTEM = 3,
    BENCH_CALL = 3,
    BENCH_SERVICE = 1,
    BENCH_NOW = 1830002400,
    BENCH_DOC_BYTES = 1048576,
    BENCH_RECORDS_CAP = 2400,
    BENCH_RECORD_BYTES = 160,
    BENCH_WALK_TICKS = 20,
    BENCH_NO_INDEX = 0x7FFFFFFF,
    BENCH_EVENING = 1764961200,
    BENCH_LATER = 1764964800
};

typedef struct bench_record {
    uint64_t seq;
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char bytes[BENCH_RECORD_BYTES];
} bench_record;

typedef struct bench_parsed {
    uint32_t commands;
    uint32_t steps;
    uint32_t retry_after_s;
    uint16_t http_status;
    uint8_t outcome;
    uint8_t exchanged;
    bool ended;
    icash_done done;
} bench_parsed;

typedef struct bench_row {
    const char *status;
    const char *type;
    const char *complete;
    const char *create;
    const char *reg;
    const char *payed;
} bench_row;

typedef struct bench_sort {
    uint8_t status;
    uint8_t kind;
    uint8_t reg;
} bench_sort;

typedef struct bench_chunk {
    uint8_t listing;
    uint32_t prev_id;
    uint8_t flags;
} bench_chunk;

bool receipts_bench_reset(void);
bool bench_reset_queued(void);
evtest_kit *receipts_bench_kit(void);
const icash_parse_receipts_receipts *bench_receipts(void);
icash_parse_receipts_tills bench_default_tills(void);
void bench_set_tills(const icash_parse_receipts_tills *tills);
void receipts_bench_at(int64_t now_s);
int64_t receipts_bench_now(void);
void receipts_bench_refusing(bool enabled);
void receipts_bench_blob_missing(bool missing);
uint32_t receipts_bench_blob_reads(void);
uint32_t receipts_bench_blob_reads_most(void);
void receipts_bench_set_blob(const unsigned char *hash, const unsigned char *bytes, uint32_t length);

icash_arg receipts_bench_arg(void);
uint64_t receipts_bench_go(uint16_t operation, const icash_arg *arg);
outcall_answered receipts_bench_answered(uint64_t go_seq);
evtest_rc receipts_bench_answer_blob(const outcall_answered *answered, const char *json);
evtest_rc receipts_bench_answer_inline(const outcall_answered *answered, const char *json);
evtest_rc receipts_bench_tick(void);
evtest_rc receipts_bench_tick_at(uint32_t at_s);
evtest_rc receipts_bench_want(uint16_t operation, const icash_arg *arg);
evtest_rc receipts_bench_refused(uint64_t origin_seq, uint16_t origin_system);
bench_parsed receipts_bench_walk(void);
bench_parsed receipts_bench_parse(uint16_t operation, const icash_arg *arg, const char *json);
bench_parsed receipts_bench_parse_body(uint16_t operation, const icash_arg *arg, uint16_t status, const char *json);

void receipts_bench_clear(void);
void bench_keep_outputs(void);
uint32_t receipts_bench_records(void);
const bench_record *bench_record_at(uint32_t index);
uint32_t receipts_bench_find(uint16_t kind, uint32_t nth);
bool receipts_bench_output(uint16_t kind, void *into, uint32_t length);
uint32_t receipts_bench_count(void);
uint32_t receipts_bench_count_of(uint16_t kind);
uint16_t bench_command_kind(uint32_t index);
bool receipts_bench_command_is(uint32_t index, uint16_t kind, const void *payload, uint32_t length);
bool bench_nth_is(uint16_t kind, uint32_t nth, const void *payload, uint32_t length);
bool receipts_bench_step_outputs(const uint16_t *kinds, uint32_t count);

void bench_doc_begin(void);
void bench_doc_put(const char *text);
const char *bench_doc(void);
bench_row bench_normal_row(void);
void bench_list_begin(void);
void bench_list_add(uint32_t receipt, const bench_row *row);
void bench_list_many(uint32_t first, uint32_t count, const bench_row *row);
const char *bench_list_end(const char *total);
bench_parsed bench_list_finish(uint16_t operation, const icash_arg *arg, const char *total);
const char *bench_open_page(uint32_t first, uint32_t rows, const char *total);

money_sales_receipt receipts_bench_receipt(uint32_t receipt, int64_t night_utc, bench_sort sort);
icash_listed receipts_bench_listed(bench_chunk chunk, uint32_t first, uint8_t count);

#endif
