#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_ASK_TESTS_CALENDAR_ASK_BENCH_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_ASK_TESTS_CALENDAR_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/calendar/calendar_ask/calendar_ask.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    ASK_BENCH_TAIL_MAX = 65472,
    ASK_BENCH_BOOK_BYTES = 8192,
    ASK_BENCH_START = 1796414400,
    ASK_BENCH_END = 1796443200,
    ASK_BENCH_SERIES_MARK = 0x5e
};

typedef struct ask_bench_book {
    unsigned char bytes[ASK_BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
    bool without_state;
} ask_bench_book;

typedef struct ask_bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    const venue_calendar_calendar *calendar;
} ask_bench_scene;

bool calendar_ask_bench_open(void);
bool calendar_ask_bench_reset(void);
evtest_kit *calendar_ask_bench_kit(void);
const venue_calendar_calendar *ask_bench_calendar(void);
evtest_rc ask_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
void ask_bench_series_id(uint8_t identity[16], unsigned number);
bool ask_bench_brand(uint8_t brand, const char *name);
bool ask_bench_series(unsigned number, const char *name);
bool calendar_ask_bench_event(uint32_t number, uint32_t series);
bool calendar_ask_bench_standard(void);

call_request calendar_ask_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc calendar_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc calendar_ask_bench_ask(uint16_t tool, const char *arguments);
bool calendar_ask_bench_answered_is(uint16_t tool, const char *arguments, const calendar_answered *answered, const char *text);
bool calendar_ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool ask_bench_broken(uint16_t tool, const char *arguments);
bool calendar_ask_bench_read_is(uint16_t tool, const char *arguments, const calendar_answered *answered);
bool ask_bench_found_range(const char *arguments, int32_t first_night, int32_t last_night);
uint32_t calendar_ask_bench_outputs(void);
uint16_t calendar_ask_bench_output_kind(uint32_t index);
bool calendar_ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes);
void calendar_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book);

#endif
