#ifndef SYSTEMS_VENUE_STAFF_VIEW_REPORT_TESTS_VIEW_REPORT_BENCH_H
#define SYSTEMS_VENUE_STAFF_VIEW_REPORT_TESTS_VIEW_REPORT_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/view_report/view_report.h"

enum {
    VR_ANA = 1,
    VR_BAR_A = 2,
    VR_CAI = 3,
    VR_BAR = 1,
    VR_DOOR = 2,
    VR_BOOTH = 3,
    VR_HOUR_2300 = 11,
    VR_HOUR_0000 = 12,
    VR_HOUR_0100 = 13,
    VR_TEXT_MAX = 4096,
    VR_BUSY_NIGHTS = 120,
    VR_DIRECT_BYTES = 70000,
    VR_DIRECT_NO_SCRATCH = 1,
    VR_DIRECT_NO_MONEY = 2,
    VR_DIRECT_NO_PEOPLE = 4,
    VR_DIRECT_RAW = 8
};

typedef struct vr_when {
    int hour;
    int minutes;
} vr_when;

typedef struct vr_who {
    uint8_t position;
    uint32_t person;
} vr_who;

typedef struct vr_cell {
    uint8_t lane;
    uint32_t hour;
} vr_cell;

typedef struct vr_shift_spec {
    unsigned event;
    const char *night;
    int hour;
    int minute;
    int minutes;
    uint8_t position;
    uint32_t person;
    bool fixed;
} vr_shift_spec;

typedef struct vr_direct_run {
    unsigned char bytes[VR_DIRECT_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} vr_direct_run;

bool vr_fresh(void);
bool vr_scene(int64_t now_utc);
evtest_kit *vr_kit(void);
const evtest *vr_get(void);
int64_t vr_local(const char *date, int hour, int minute);
int32_t vr_day(const char *date);
int32_t vr_month(const char *text);
void vr_set_now(int64_t now_utc);
int64_t vr_now(void);

bool vr_person(uint32_t number, const char *name);
bool vr_people_up_to(uint32_t last);
bool vr_position(uint8_t number, const char *name);
bool vr_role(uint8_t position, uint8_t role);
staff_contract vr_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes);
bool vr_put(const staff_contract *contract);
bool vr_shift(const vr_shift_spec *spec);
bool vr_figures(int32_t night, vr_cell cell, unsigned receipts, int32_t cents);
bool vr_device(uint8_t register_kind, int32_t from_day, const char *label);
bool vr_approve(int32_t month_day, uint32_t person, uint8_t late);
bool vr_approve_stale(int32_t month_day, uint32_t person);
bool vr_publish(void);
contracts_world vr_world(void);
contracts_book *vr_book(void);
shifts_roster *vr_roster(void);
venue_people_people *vr_people(void);
venue_calendar_calendar *vr_calendar(void);
venue_money_money *vr_money(void);
bool vr_fold(uint16_t kind, const void *payload, uint32_t bytes);

staff_answered_report vr_report(const char *month, const char *to_month, uint32_t person);
staff_answered_report vr_coverage_night(const char *date);
staff_answered_report vr_coverage_range(const char *from, const char *last);
staff_answered_report vr_coverage_default(void);
evtest_rc vr_deliver(const staff_answered_report *answered, const char *tail);
evtest_rc vr_deliver_bytes(const staff_answered_report *answered, const unsigned char *tail, uint32_t length);
bool vr_rendered(core_str_t *text, bool *is_error);
const char *vr_say(const staff_answered_report *answered, bool *is_error);
const char *vr_text(const staff_answered_report *answered);
const char *vr_row(const char *text, size_t row);
size_t vr_rows(const char *text);
bool vr_busy_world(void);
size_t vr_number_after(const char *text, const char *marker);
const vr_direct_run *vr_direct(const staff_answered_report *answered, const char *tail, uint32_t flags);
const vr_direct_run *vr_direct_bytes(const staff_answered_report *answered, const unsigned char *tail, uint32_t tail_bytes, uint32_t flags);
bool vr_direct_text(const vr_direct_run *run, core_str_t *text, bool *is_error);

#endif
