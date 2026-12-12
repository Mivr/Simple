#ifndef SYSTEMS_VENUE_STAFF_SHIFTS_TESTS_SHIFTS_BENCH_H
#define SYSTEMS_VENUE_STAFF_SHIFTS_TESTS_SHIFTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    BENCH_SYSTEM = 1,
    BENCH_SLOT = 4,
    BENCH_PERSON = 7,
    BENCH_HOUR = 3600,
    BENCH_DAY = 86400,
    BENCH_BARMAN = 1,
    BENCH_HOST = 2,
    BENCH_DOOR = 3,
    BENCH_DJ = 4,
    BENCH_ALEX = 1,
    BENCH_SAM = 2,
    BENCH_KIM = 3,
    BENCH_CALENDAR_EVENT_SET = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    BENCH_CALENDAR_EVENT_SERIES_SET = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1
};

static const int64_t BENCH_NOW = 1830000000;

typedef struct bench_payload {
    const void *fixed;
    uint32_t fixed_bytes;
    const void *tail;
    uint32_t tail_bytes;
} bench_payload;

typedef struct bench_answer {
    uint16_t tool;
    uint8_t outcome;
    uint8_t reason;
    uint8_t position;
    uint8_t line_position;
    uint32_t holder;
    unsigned series;
} bench_answer;

bool shifts_bench_open(void);
bool shifts_bench_reset(void);
evtest_kit *shifts_bench_kit(void);
const shifts_roster *bench_roster(void);
shifts_roster *bench_roster_to_change(void);
const venue_calendar_calendar *shifts_bench_calendar(void);
shifts_reader shifts_bench_reader(void);
void bench_refusing(bool refusing);
int64_t shifts_bench_seconds(int64_t seconds);
void shifts_bench_id(uint8_t identity[STAFF_ID_BYTES], uint32_t number);
void shifts_bench_series_id(uint8_t identity[STAFF_ID_BYTES], uint32_t number);
int64_t shifts_bench_start(uint32_t night);

bool shifts_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
void shifts_bench_fold_into(shifts_roster *roster, uint16_t kind, const void *payload, uint32_t bytes);
bool shifts_bench_fold_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
bool bench_position(uint8_t number, const char *name, int32_t pay_cents);
bool bench_positions(void);
bool bench_defaults(unsigned series, const shifts_line *lines, unsigned count, int64_t since_s);
staff_shift_row bench_row_fact(unsigned event, shifts_place place, uint8_t flags, uint32_t person);
bool bench_fold_row(const staff_shift_row *row);
bool bench_row(unsigned event, shifts_place place, uint8_t flags, uint32_t person);
bool bench_drop_row(unsigned event, uint8_t position, uint8_t slot);
bool bench_note(unsigned event, uint8_t position, uint8_t slot, const char *text);
bool bench_frozen(unsigned event, unsigned series, int64_t start, int64_t end);

bool bench_event(unsigned number, int64_t start, int64_t end);
bool shifts_bench_draft(uint32_t number);
bool bench_series(unsigned number);
bool bench_link(unsigned event, unsigned series);
bool bench_drop_event(unsigned number);
bool bench_commit_calendar(void);
bool shifts_bench_scene(void);

evtest_rc bench_put_position(uint8_t number, const char *name, int32_t pay_cents, bool step);
evtest_rc bench_put_defaults(unsigned series, const shifts_line *lines, unsigned count, bool step);
evtest_rc shifts_bench_tick(int64_t seconds);
evtest_rc bench_tick_us(int64_t time_us);
evtest_rc shifts_bench_step(const evtest_event *event);
evtest_rc shifts_bench_calendar_moved(uint32_t event, int64_t start);
evtest_rc shifts_bench_calendar_linked(uint32_t event, uint32_t series);
evtest_rc shifts_bench_start_at(int64_t time_us);
evtest_rc shifts_bench_send(uint16_t kind, const bench_payload *payload);
call_request shifts_bench_call(uint16_t tool);

uint32_t shifts_bench_count(void);
uint16_t shifts_bench_kind(uint32_t index);
bool bench_is_position_set(uint32_t index, uint8_t number, const char *name, int32_t pay_cents);
bool bench_is_defaults_set(uint32_t index, unsigned series, const shifts_line *lines, unsigned count);
bool bench_is_rejected(uint32_t index, uint8_t command, uint8_t reason);
bool bench_is_answered(uint32_t index, const bench_answer *answer);
bool bench_is_frozen(uint32_t index, unsigned event, unsigned series, int64_t start);
const shifts_entry *shifts_bench_entry(uint32_t event);
bool bench_event_of(unsigned event, shifts_event *found);
size_t shifts_bench_view(uint32_t event, shifts_shift *shifts, size_t cap);
uint32_t shifts_bench_code(const shifts_shift *shift);

#endif
