#ifndef SYSTEMS_OUTSIDE_D1_D1_PARSE_TESTS_D1_PARSE_BENCH_H
#define SYSTEMS_OUTSIDE_D1_D1_PARSE_TESTS_D1_PARSE_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    BENCH_HTTP_OK = 200,
    BENCH_SYSTEM = 3,
    BENCH_CALL = 41,
    BENCH_SERVICE = 1,
    BENCH_TAKEN_MAX = 8192,
    BENCH_DOC_ROOM = 1048576
};

enum {
    FX_COL_ID,
    FX_COL_EVENT,
    FX_COL_TBL,
    FX_COL_PARTY,
    FX_COL_ARRIVAL,
    FX_COL_STATUS,
    FX_COL_CANCELLED,
    FX_COL_CREATED,
    FX_COL_UPDATED,
    FX_COL_LANG,
    FX_COL_NAME,
    FX_COL_PHONE,
    FX_COL_EMAIL,
    FX_COL_NOTES,
    FX_COL_REASON,
    FX_COL_KEY,
    FX_COL_STARTS,
    FX_COL_ENDS,
    FX_COL_BRAND,
    FX_COL_SERIES,
    FX_COL_EXTRA,
    FX_COL_SOLD_OUT,
    FX_COL_KIND,
    FX_COLS
};

typedef struct fx_row {
    const char *value[FX_COLS];
    const char *tail;
} fx_row;

extern const char fx_brand_one[];
extern const char fx_brand_two[];
extern const char fx_event_one[];
extern const char fx_event_two[];
extern const char fx_resv_one[];
extern const char fx_resv_two[];

bool d1_parse_bench_open(void);
evtest_kit *d1_parse_bench_kit(void);
void bench_set_brands(const d1_parse_brands *brands);
void bench_default_brands(d1_parse_brands *brands);
const d1_parse_walk *d1_parse_bench_walk(void);
uint64_t d1_parse_bench_go(uint16_t operation, const void *arg);
uint64_t bench_last_go(void);
outcall_answered d1_parse_bench_answered_of(uint16_t status);
evtest_rc d1_parse_bench_answered(const outcall_answered *fixed, core_str_t body);
evtest_rc d1_parse_bench_answer(uint16_t status, core_str_t body);
evtest_rc d1_parse_bench_answer_blob(uint16_t status, core_str_t body);
evtest_rc d1_parse_bench_tick(void);
evtest_rc d1_parse_bench_tick_at(uint32_t at_s);
uint32_t bench_ticks_until_result(uint32_t most);
evtest_rc d1_parse_bench_fold(uint16_t kind, const void *payload, uint32_t length, bool stored);
evtest_rc d1_parse_bench_deliver(uint16_t kind, const void *payload, uint32_t length);
evtest_rc d1_parse_bench_refusal(uint64_t origin_seq, uint16_t origin_system);
void d1_parse_bench_forget(void);
uint32_t bench_count(uint16_t kind);
uint32_t bench_total(void);
uint32_t d1_parse_bench_step_outputs(void);
const unsigned char *d1_parse_bench_record(uint16_t kind, uint32_t nth, uint32_t *length, uint64_t *seq);
bool bench_result(outcall_result *result);
typedef struct bench_expect {
    uint16_t kind;
    uint32_t fixed_bytes;
    const void *fixed;
    core_str_t tail;
} bench_expect;

bool d1_parse_bench_is(uint32_t index, const bench_expect *expected);
uint8_t d1_parse_bench_call(uint16_t operation, const void *arg, uint16_t status, core_str_t body);
uint8_t bench_call_done(uint16_t operation, const void *arg, core_str_t body, void *done);
uint8_t bench_walk_call(uint16_t operation, const void *arg, core_str_t body, void *done);

void fx_id(const char *uuid, uint8_t ident[16]);
void fx_doc_start(void);
void d1_parse_fx_put(const char *text);
void fx_put_row(const fx_row *row);
void fx_open_rows(void);
void fx_close_rows(const char *result_tail, const char *top_tail);
core_str_t d1_parse_fx_doc(void);
core_str_t fx_answer(const fx_row *rows, size_t count);
core_str_t fx_text(const char *text);
fx_row fx_resv_row(const char *id_json);
fx_row fx_changed_row(const char *id_json, const char *key_json);
fx_row fx_event_row(const char *id_json);
fx_row fx_series_row(const char *id_json, const char *name_json);
const char *fx_quoted(const char *text);
const char *fx_repeat(const char *unit, size_t times);
const char *fx_numbered_id(const char *prefix, size_t number);
bool d1_parse_fx_contains(const void *bytes, size_t count, const char *needle);
void d1_parse_fx_reset(void);

#endif
