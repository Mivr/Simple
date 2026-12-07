#ifndef SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_TESTS_VENUE_CALENDAR_BENCH_H
#define SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_TESTS_VENUE_CALENDAR_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

bool calendar_bench_open(void);
bool calendar_bench_refold(void);
const venue_calendar_calendar *calendar_bench_calendar(void);
venue_calendar_calendar *bench_calendar_to_change(void);
evtest_rc venue_calendar_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);

void calendar_bench_id(uint8_t identity[16], uint32_t number);
void venue_calendar_bench_series_id(uint8_t identity[16], uint32_t number);
calendar_event_set calendar_bench_core(uint32_t number, int64_t start, int64_t end, uint8_t brand);
bool bench_set_event(const calendar_event_set *core);
bool calendar_bench_add_event(uint32_t number, int64_t start, int64_t end);
bool calendar_bench_text(uint16_t kind, uint32_t number, const char *text);
bool bench_text_of(uint16_t kind, unsigned number, const char *text, uint32_t bytes);
bool bench_brand(uint8_t brand, const char *name, const char *url);
bool bench_remove_event(unsigned number);
bool calendar_bench_rejected(uint32_t number, uint8_t reason);
bool bench_event_series(unsigned event, unsigned series);
bool venue_calendar_bench_series(uint32_t number, const char *name);
bool bench_series_of(unsigned number, const char *name, uint32_t bytes);
bool bench_remove_series(unsigned number);
bool bench_fill_events(unsigned count);
const venue_calendar_entry *venue_calendar_bench_entry(uint32_t number);
unsigned bench_number_of(const venue_calendar_entry *entry);

#endif
