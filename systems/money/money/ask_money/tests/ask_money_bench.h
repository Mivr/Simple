#ifndef SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_BENCH_H
#define SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/money/ask_money/ask_money.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/forecast/forecast.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_SLOT = 1,
    BENCH_TAIL_MAX = 65472,
    BENCH_BOOK_BYTES = 8192,
    BENCH_UTC_OFFSET_S = 7200,
    BENCH_HOUR_S = 3600
};

typedef struct bench_book {
    unsigned char bytes[BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
    bool without_state;
} bench_book;

typedef struct bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    const money_venue_venue *venue;
} bench_scene;

bool ask_money_bench_open(void);
bool ask_money_bench_reset(void);
evtest_kit *ask_money_bench_kit(void);
const money_venue_venue *ask_money_bench_venue(void);
const forecast_nights *bench_forecasts(void);
evtest_rc ask_money_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);

int32_t ask_money_bench_night(const char *date);
int64_t ask_money_bench_local(const char *date, int32_t hour, int32_t minute);
bool ask_money_bench_event(const char *uuid, const char *date, int32_t start_hour, int32_t hours);
bool ask_money_bench_core(const calendar_event_set *core);
bool ask_money_bench_draft(const char *uuid, const char *name);
bool bench_identity(const char *uuid, uint8_t identity[16]);
bool bench_example(void);

call_request ask_money_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc ask_money_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc ask_money_bench_ask(uint16_t tool, const char *arguments);
evtest_rc ask_money_bench_step(uint16_t tool, const char *arguments, int64_t time_us);
bool bench_answered_is(uint16_t tool, const char *arguments, const money_answered_money *answered, const char *text);
bool ask_money_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool bench_broken(uint16_t tool, const char *arguments);
bool bench_read_is(uint16_t tool, const char *arguments, const money_answered_money *answered);
bool ask_money_bench_put_is(const char *arguments, const money_forecast_put *put);
bool bench_night_is(const char *arguments, int32_t night);
bool bench_range_is(const char *arguments, int32_t first_night, int32_t last_night, uint16_t offset);
uint32_t ask_money_bench_outputs(void);
uint16_t ask_money_bench_output_kind(uint32_t index);
bool bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes);
void ask_money_bench_direct(const bench_scene *scene, const call_request *call, bench_book *book);

#endif
