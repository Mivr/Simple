#ifndef SYSTEMS_VENUE_STAFF_ASK_LABOUR_TESTS_ASK_LABOUR_BENCH_H
#define SYSTEMS_VENUE_STAFF_ASK_LABOUR_TESTS_ASK_LABOUR_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/ask_labour/ask_labour.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/shifts/shifts.h"

enum { BENCH_ANA = 1, BENCH_BAR_A = 2, BENCH_CAI = 3, BENCH_DEE = 4 };

enum { BENCH_BAR = 1, BENCH_DOOR = 2, BENCH_BOOTH = 3 };

enum { BENCH_TAIL_MAX = 8192, BENCH_EXPECTED_MAX = 8448, BENCH_HOUR = 3600, BENCH_PART_DAILY = 240, BENCH_BREAK = 30 };

typedef struct bench_shift_spec {
    unsigned event;
    const char *night;
    int hour;
    int minutes;
    uint8_t position;
    uint32_t person;
} bench_shift_spec;

typedef struct bench_book {
    unsigned char bytes[BENCH_EXPECTED_MAX];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
    bool without_state;
} bench_book;

typedef struct bench_scene_state {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    int64_t time_us;
    const contracts_book *book;
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_people_people *people;
} bench_scene_state;

bool labour_bench_open(void);
bool bench_world(const char *date, int hour);
evtest_kit *labour_bench_kit(void);
void ask_labour_bench_set_now(const char *date, int32_t hour);
void bench_set_time_us(int64_t time_us);
int64_t ask_labour_bench_now_us(void);
void bench_set_caller(uint32_t person);
int32_t ask_labour_bench_day(const char *text);
int32_t ask_labour_bench_month(const char *text);
int64_t ask_labour_bench_at(const char *date, int32_t hour, int32_t minute);

bool labour_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
bool bench_person(uint32_t number, const char *name, const char *email);
bool labour_bench_position(uint8_t number, const char *name);
staff_contract bench_contract_of(uint32_t person, uint8_t kind, const char *start, uint16_t daily_minutes);
staff_contract bench_employed(uint32_t person, const char *start, const char *period_month);
bool ask_labour_bench_contract(const staff_contract *contract);
staff_schedule_row labour_bench_row(uint32_t event, const char *night, int32_t hour, int32_t minutes);
uint64_t ask_labour_bench_hash(const staff_schedule_row *rows, uint16_t count);
bool ask_labour_bench_shift(const bench_shift_spec *spec);
bool bench_shifts(const bench_shift_spec *specs, unsigned count);
venue_calendar_calendar *labour_bench_calendar_image(void);
venue_people_people *labour_bench_people_image(void);
const contracts_book *bench_book_state(void);
shifts_reader ask_labour_bench_reader(void);

call_request labour_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc labour_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc labour_bench_ask(uint16_t tool, const char *arguments);
bool labour_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool labour_bench_broken(uint16_t tool, const char *arguments);
bool ask_labour_bench_records(uint16_t tool, const char *arguments, const staff_answered_records *answered);
bool bench_overlap(const char *arguments, uint32_t person, uint16_t other, const char *first_shared);
bool bench_report(uint16_t tool, const char *arguments, const staff_answered_report *answered);
bool labour_bench_put_is(const char *arguments, const staff_contract *contract);
bool bench_role_is(const char *arguments, uint8_t position, uint8_t role);
bool bench_approve_is(const char *arguments, const staff_approve *request, const staff_schedule_row *rows);
bool labour_bench_silent(uint16_t tool, const char *arguments);
uint32_t labour_bench_outputs(void);
bool labour_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes);
void labour_bench_direct(const bench_scene_state *scene, const call_request *call, bench_book *book);

#endif
