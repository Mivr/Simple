#ifndef SYSTEMS_VENUE_CALENDAR_CAL_TESTS_CAL_BENCH_H
#define SYSTEMS_VENUE_CALENDAR_CAL_TESTS_CAL_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/calendar/cal/cal.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { BENCH_NOW = 1795600000, BENCH_SYSTEM = 1, BENCH_NO_KIND = 0xFFFF, BENCH_FACT_BYTES = 160, BENCH_REPLY_CAP = 4096 };

typedef struct bench_fact {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[BENCH_FACT_BYTES];
} bench_fact;

bool cal_bench_open(void);
evtest_kit *cal_bench_kit(void);
const venue_calendar_calendar *bench_calendar(void);
void cal_bench_refusing(bool value);
void cal_bench_set_time(int64_t time_us);
int64_t cal_bench_step_time(void);
int64_t cal_bench_seconds(int64_t seconds);

void cal_bench_id(uint8_t identity[16], uint32_t number);
void bench_series_id(uint8_t identity[16], unsigned number);
calendar_put_event bench_core(unsigned number, int64_t start, int64_t end, uint8_t brand);
const venue_calendar_entry *bench_entry(unsigned number);
uint32_t cal_bench_number_of(const unsigned char *identity);

bool cal_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length);
bool bench_seed_brand(uint8_t brand);
bool bench_seed_event(const calendar_put_event *core);
bool bench_seed_text(uint16_t kind, unsigned number, const char *text);
bool bench_seed_series(unsigned number, const char *name);
bool bench_seed_event_series(unsigned event, unsigned series);
bool cal_bench_fill_events(uint32_t count);
bool bench_fill_series(unsigned count);
bool cal_bench_preset(const venue_calendar_calendar *calendar);

typedef struct bench_span {
    const void *bytes;
    uint32_t count;
} bench_span;

evtest_rc cal_bench_send(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_span *tail);
evtest_rc bench_send_fixed(uint16_t kind, const void *fixed, uint32_t fixed_bytes);
evtest_rc bench_put_event(const calendar_put_event *core);
evtest_rc bench_put_text(uint16_t kind, unsigned number, const char *text);
evtest_rc bench_put_text_bytes(uint16_t kind, unsigned number, const uint8_t *bytes, uint32_t count);
evtest_rc bench_put_brand(uint8_t brand, const char *name, const char *url);
evtest_rc bench_put_brand_of(const calendar_put_brand *head, const char *tail, uint32_t tail_bytes);
evtest_rc cal_bench_drop_event(uint32_t number);
evtest_rc bench_put_event_series(unsigned event, unsigned series);
evtest_rc bench_put_series(unsigned number, const char *name);
evtest_rc bench_put_series_bytes(unsigned number, const uint8_t *bytes, uint32_t count);
evtest_rc bench_drop_series(unsigned number);
evtest_rc bench_event_gap(unsigned after, unsigned before, uint8_t bounds);
evtest_rc bench_series_gap(unsigned after, unsigned before, uint8_t bounds);

uint32_t bench_outputs(void);
uint16_t cal_bench_kind(uint32_t index);
int64_t cal_bench_time(uint32_t index);
uint64_t bench_cause(uint32_t index);
const unsigned char *cal_bench_payload(uint32_t index);
uint32_t cal_bench_length(uint32_t index);
calendar_rejected cal_bench_rejected(uint32_t index);
bool bench_only_rejected(uint8_t reason, const uint8_t subject[16]);
bool cal_bench_only_kind(uint16_t kind);
unsigned bench_removed_number(uint32_t index);
bool bench_keep(uint32_t index, bench_fact *fact);

#endif
