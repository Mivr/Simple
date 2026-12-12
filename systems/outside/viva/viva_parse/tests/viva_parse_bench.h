#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_TESTS_VIVA_PARSE_BENCH_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_TESTS_VIVA_PARSE_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"

enum {
    BENCH_HTTP_OK = 200,
    BENCH_SYSTEM = 3,
    BENCH_CALL = 41,
    BENCH_SERVICE = 1,
    BENCH_NOW = 1796032800,
    BENCH_WINTER_FROM = 1795860000,
    BENCH_WINTER_TO = 1795946400,
    BENCH_START_DAY = 20785,
    BENCH_TAKEN_MAX = 8192,
    BENCH_DOC_ROOM = 1048576,
    BENCH_NONE = 0x7FFFFFFF
};

typedef struct bench_parsed {
    uint32_t steps;
    uint32_t commands;
    uint32_t retry_after_s;
    uint16_t http_status;
    uint8_t outcome;
    uint8_t exchanged;
    bool ended;
    viva_done done;
} bench_parsed;

bool viva_parse_bench_open(void);
bool bench_open_queued(void);
evtest_kit *viva_parse_bench_kit(void);
void viva_parse_bench_set_config(const viva_parse_config *config);
void bench_start_config(viva_parse_config *config);
const viva_parse_walk *bench_walk(void);
viva_arg viva_parse_bench_arg(void);
viva_arg bench_window_arg(void);
void viva_parse_bench_at(int64_t now_s);
int64_t viva_parse_bench_now(void);
void viva_parse_bench_refusing(bool enabled);
void bench_blob_missing(bool missing);
uint32_t bench_blob_reads(void);
uint32_t bench_blob_reads_most(void);
void bench_set_blob(const unsigned char *hash, core_str_t body);

uint64_t bench_go(uint16_t operation, const viva_arg *arg);
uint64_t viva_parse_bench_last_go(void);
outcall_answered bench_answered_of(uint16_t status);
evtest_rc viva_parse_bench_answered(const outcall_answered *fixed, core_str_t body);
evtest_rc viva_parse_bench_answer(uint16_t status, core_str_t body);
evtest_rc bench_answer_blob(uint16_t status, core_str_t body);
evtest_rc viva_parse_bench_tick(void);
evtest_rc viva_parse_bench_tick_at(uint32_t at_s);
evtest_rc bench_want(uint16_t operation, const viva_arg *arg);
evtest_rc viva_parse_bench_fold(uint16_t kind, const void *payload, uint32_t length, bool stored);
evtest_rc viva_parse_bench_deliver(uint16_t kind, const void *payload, uint32_t length);
evtest_rc viva_parse_bench_refusal(uint64_t origin_seq, uint16_t origin_system);
uint32_t viva_parse_bench_ticks_until_result(uint32_t most);
bench_parsed viva_parse_bench_finish(uint32_t steps);
bench_parsed bench_parse(uint16_t operation, const viva_arg *arg, uint16_t status, core_str_t body);
bench_parsed bench_parse_inline(uint16_t operation, const viva_arg *arg, uint16_t status, core_str_t body);

void bench_forget(void);
void bench_take_outputs(void);
void bench_no_outputs(void);
uint32_t viva_parse_bench_count(uint16_t kind);
uint32_t viva_parse_bench_total(void);
uint32_t bench_step_outputs(void);
uint16_t bench_kind_at(uint32_t index);
uint64_t bench_seq_at(uint32_t index);
uint32_t viva_parse_bench_find(uint16_t kind, uint32_t nth);
const unsigned char *viva_parse_bench_record(uint16_t kind, uint32_t nth, uint32_t *length, uint64_t *seq);
bool bench_take(uint16_t kind, uint32_t nth, void *into, uint32_t bytes);
bool bench_take_at(uint32_t index, uint16_t kind, void *into, uint32_t bytes);
bool viva_parse_bench_result(outcall_result *result);

void viva_parse_fx_reset(void);
void fx_put(const char *text);
core_str_t fx_doc(void);
core_str_t fx_json(const char *text);
void viva_parse_fx_id(const char *uuid, uint8_t ident[16]);
void fx_sales_open(void);
void fx_sales_close(void);
void fx_txn(const char *txn_id, const char *wallet, const char *texts);
core_str_t fx_txn_page(uint32_t rows);
core_str_t fx_sales_page(uint32_t rows);
core_str_t fx_payee_page(uint32_t rows);
const char *fx_numbered_uuid(const char *prefix, uint32_t number);

#endif
