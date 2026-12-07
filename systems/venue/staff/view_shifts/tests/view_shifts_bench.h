#ifndef SYSTEMS_VENUE_STAFF_VIEW_SHIFTS_TESTS_VIEW_SHIFTS_BENCH_H
#define SYSTEMS_VENUE_STAFF_VIEW_SHIFTS_TESTS_VIEW_SHIFTS_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { VB_ALEX = 1, VB_SAM = 2, VB_KIM = 3, VB_JO = 4, VB_ROBIN = 5 };

enum { VB_BARMAN = 1, VB_HOST = 2, VB_SECURITY = 3, VB_DOOR = 4, VB_DJ = 5 };

enum { VB_TEXT_MAX = 4096, VB_DIRECT_BYTES = 70000 };

static const char VB_VELVET[] = "9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d";
static const char VB_QUIET[] = "1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f";
static const char VB_FRI[] = "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33";
static const char VB_LOUNGE[] = "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99";
static const char VB_SUN[] = "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00";
static const char VB_FRI2[] = "7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10";

typedef struct vb_event_spec {
    const char *event;
    const char *date;
    int32_t hour;
    int32_t minute;
    int32_t minutes_long;
    const char *name;
    const char *series;
    uint8_t status;
} vb_event_spec;

typedef struct vb_row_spec {
    const char *event;
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint32_t person;
} vb_row_spec;

typedef struct vb_direct_run {
    unsigned char bytes[VB_DIRECT_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    bool with_scratch;
} vb_direct_run;

bool view_shifts_vb_open(void);
bool vb_fresh(void);
void vb_fold(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
void vb_direct_time(int64_t now_utc);
venue_calendar_calendar *vb_calendar(void);
venue_people_people *vb_people(void);
bool vb_scene(void);
bool vb_publish(void);
const evtest *vb_get(void);
evtest_kit *vb_kit(void);
unsigned char *vb_scratch(size_t *bytes);
int64_t vb_local(const char *date, int32_t hour, int32_t minute);
int32_t vb_day(const char *date);
void vb_id(uint8_t identity[16], const char *text);

void vb_person(uint32_t number, const char *name, const char *email, bool active);
bool vb_position(uint8_t number, const char *name, int32_t pay_cents);
bool vb_defaults(const char *series, const shifts_line *lines, unsigned count, int64_t since_utc);
bool view_shifts_vb_series(const char *series, const char *name);
bool view_shifts_vb_event(const vb_event_spec *event);
bool vb_drop_event(const char *event);
bool vb_row(const vb_row_spec *row);
bool vb_row_timed(const vb_row_spec *row, int16_t start_offset, int16_t end_offset, int32_t pay_cents);
bool vb_drop_row(const char *event, uint8_t position, uint8_t slot);
bool vb_note(const char *event, uint8_t position, uint8_t slot, const char *text);
bool vb_frozen(const char *event, const char *series, int64_t start_utc, int64_t end_utc);
bool vb_fill_entries(unsigned count);
bool vb_add_doors(const char *event, unsigned count);
bool vb_series_with_defaults(unsigned count);
shifts_roster *vb_roster(void);

staff_answered_shifts vb_answered(uint16_t tool, uint8_t outcome);
void vb_on_event(staff_answered_shifts *answered, const char *event);
void vb_on_series(staff_answered_shifts *answered, const char *series);
void vb_on_shift(staff_answered_shifts *answered, uint8_t position, uint8_t slot, uint32_t person);
evtest_rc vb_deliver(const staff_answered_shifts *answered, const char *tail, int64_t now_utc, bool stored);
bool vb_rendered(core_str_t *text, bool *is_error);
const char *vb_text(bool *is_error);
evtest_rc vb_deliver_bytes(const staff_answered_shifts *answered, const unsigned char *tail, uint32_t length, int64_t now_utc);
bool vb_says(const staff_answered_shifts *answered, const char *tail, const char *expected);
bool vb_says_error(const staff_answered_shifts *answered, const char *tail, const char *expected);
bool vb_says_at(const staff_answered_shifts *answered, int64_t now_utc, const char *expected);
bool vb_says_stored(const staff_answered_shifts *answered, const char *expected);
bool vb_starts_with(const staff_answered_shifts *answered, const char *expected);
bool vb_stored_contains(const staff_answered_shifts *answered, const char *part);
bool vb_contains(const staff_answered_shifts *answered, const char *part);
const vb_direct_run *vb_direct(const staff_answered_shifts *answered, const char *tail, uint32_t tail_bytes, bool with_scratch);
bool vb_direct_text(const vb_direct_run *run, core_str_t *text, bool *is_error);

#endif
