#ifndef SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_TESTS_VENUE_CALENDAR_BENCH_H
#define SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_TESTS_VENUE_CALENDAR_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

bool bench_open(void);
bool bench_refold(void);
const venue_calendar_calendar *bench_calendar(void);
venue_calendar_calendar *bench_calendar_to_change(void);
evtest_rc bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);

void bench_id(uint8_t identity[16], unsigned number);
void bench_series_id(uint8_t identity[16], unsigned number);
calendar_event_set bench_core(unsigned number, int64_t start, int64_t end, uint8_t brand);
bool bench_set_event(const calendar_event_set *core);
bool bench_add_event(unsigned number, int64_t start, int64_t end);
bool bench_text(uint16_t kind, unsigned number, const char *text);
bool bench_text_of(uint16_t kind, unsigned number, const char *text, uint32_t bytes);
bool bench_brand(uint8_t brand, const char *name, const char *url);
bool bench_remove_event(unsigned number);
bool bench_rejected(unsigned number, uint8_t reason);
bool bench_event_series(unsigned event, unsigned series);
bool bench_series(unsigned number, const char *name);
bool bench_series_of(unsigned number, const char *name, uint32_t bytes);
bool bench_remove_series(unsigned number);
bool bench_fill_events(unsigned count);
const venue_calendar_entry *bench_entry(unsigned number);
unsigned bench_number_of(const venue_calendar_entry *entry);

#endif
