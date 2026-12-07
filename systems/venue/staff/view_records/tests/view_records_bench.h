#ifndef SYSTEMS_VENUE_STAFF_VIEW_RECORDS_TESTS_VIEW_RECORDS_BENCH_H
#define SYSTEMS_VENUE_STAFF_VIEW_RECORDS_TESTS_VIEW_RECORDS_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/view_records/view_records.h"

enum { RB_ALEX = 1, RB_SAM = 2, RB_KIM = 3, RB_JO = 4, RB_ROBIN = 5 };

enum { RB_BARMAN = 1, RB_HOST = 2, RB_SECURITY = 3, RB_DOOR = 4, RB_DJ = 5 };

enum { RB_TEXT_MAX = 4096, RB_DIRECT_BYTES = 70000 };

static const char RB_VELVET[] = "9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d";
static const char RB_QUIET[] = "1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f";
static const char RB_FRI[] = "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33";
static const char RB_LOUNGE[] = "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99";
static const char RB_SUN[] = "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00";
static const char RB_FRI2[] = "7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10";

typedef struct rb_event_spec {
    const char *event;
    const char *date;
    int32_t hour;
    int32_t minute;
    int32_t minutes_long;
    const char *name;
    const char *series;
    uint8_t status;
} rb_event_spec;

typedef struct rb_row_spec {
    const char *event;
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint32_t person;
} rb_row_spec;

typedef struct rb_direct_run {
    unsigned char bytes[RB_DIRECT_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    bool with_scratch;
} rb_direct_run;

bool rb_open(void);
bool rb_fresh(void);
void rb_fold(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
void rb_direct_time(int64_t now_utc);
venue_calendar_calendar *rb_calendar(void);
venue_people_people *rb_people(void);
bool rb_scene(void);
bool rb_publish(void);
const evtest *rb_get(void);
evtest_kit *rb_kit(void);
unsigned char *rb_scratch(size_t *bytes);
int64_t rb_local(const char *date, int32_t hour, int32_t minute);
int32_t rb_day(const char *date);
void rb_id(uint8_t identity[16], const char *text);

void rb_person(uint32_t number, const char *name, const char *email, bool active);
bool rb_position(uint8_t number, const char *name, int32_t pay_cents);
bool rb_defaults(const char *series, const shifts_line *lines, unsigned count, int64_t since_utc);
bool rb_series(const char *series, const char *name);
bool rb_event(const rb_event_spec *event);
bool rb_drop_event(const char *event);
bool rb_row(const rb_row_spec *row);
bool rb_row_timed(const rb_row_spec *row, int16_t start_offset, int16_t end_offset, int32_t pay_cents);
bool rb_drop_row(const char *event, uint8_t position, uint8_t slot);
bool rb_note(const char *event, uint8_t position, uint8_t slot, const char *text);
bool rb_frozen(const char *event, const char *series, int64_t start_utc, int64_t end_utc);
bool rb_fill_entries(unsigned count);
bool rb_add_doors(const char *event, unsigned count);
bool rb_series_with_defaults(unsigned count);
shifts_roster *rb_roster(void);
contracts_book *rb_book(void);
bool rb_contract(const staff_contract *contract);
bool rb_role(uint8_t position, uint8_t role);
bool rb_approval(int32_t month_day, const staff_schedule_row *rows, uint16_t count);
staff_schedule_row rb_schedule_row(const char *date, int32_t hour, int32_t minutes_long, uint32_t person);
staff_answered_records rb_export_answer(uint8_t part, const char *month, uint32_t offset);
staff_contract rb_contract_of(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes);

staff_answered_records rb_answered(uint16_t tool, uint8_t outcome);
evtest_rc rb_deliver(const staff_answered_records *answered, const char *tail, int64_t now_utc, bool stored);
bool rb_rendered(core_str_t *text, bool *is_error);
const char *rb_text(bool *is_error);
evtest_rc rb_deliver_unknown_time(const staff_answered_records *answered);
evtest_rc rb_deliver_bytes(const staff_answered_records *answered, const unsigned char *tail, uint32_t length, int64_t now_utc);
bool rb_says(const staff_answered_records *answered, const char *tail, const char *expected);
bool rb_says_error(const staff_answered_records *answered, const char *tail, const char *expected);
bool rb_says_at(const staff_answered_records *answered, int64_t now_utc, const char *expected);
bool rb_says_stored(const staff_answered_records *answered, const char *expected);
bool rb_starts_with(const staff_answered_records *answered, const char *expected);
bool rb_stored_contains(const staff_answered_records *answered, const char *part);
bool rb_last_ends_with(const char *tail);
bool rb_contains(const staff_answered_records *answered, const char *part);
const rb_direct_run *rb_direct(const staff_answered_records *answered, const char *tail, uint32_t tail_bytes, bool with_scratch);
bool rb_direct_text(const rb_direct_run *run, core_str_t *text, bool *is_error);

#endif
