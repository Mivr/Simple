#ifndef SYSTEMS_VENUE_STAFF_VIEW_REPORT_SRC_VIEW_REPORT_GLUE_H
#define SYSTEMS_VENUE_STAFF_VIEW_REPORT_SRC_VIEW_REPORT_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/shifts/shifts.h"
#include "systems/venue/staff/view_report/view_report.h"

enum {
    VIEW_REPORT_NO_STATE = 0,
    VIEW_REPORT_STATE_FAILS = 1,
    VIEW_REPORT_STATE_INCOMPLETE = 2,
    VIEW_REPORT_STATE_OK = 3,
    VIEW_REPORT_LOOK_AFTER_DAYS = 2,
    VIEW_REPORT_WEEK_DAYS = 7,
    VIEW_REPORT_SECONDS_MINUTE = 60,
    VIEW_REPORT_SECONDS_HOUR = 3600,
    VIEW_REPORT_SECONDS_DAY = 86400
};

typedef struct view_report_subject {
    const staff_answered_report *answered;
    const contracts_book *book;
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_people_people *people;
    const venue_money_money *money;
    view_report_scratch *scratch;
    shifts_reader reader;
    contracts_world world;
    core_str_t text;
    int64_t now_utc;
    int32_t today;
    int32_t tonight;
} view_report_subject;

typedef struct view_report_plan {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_report_plan;

typedef struct view_report_range {
    int32_t first_month;
    int32_t last_month;
    int32_t from_day;
    int32_t to_day;
} view_report_range;

typedef struct view_report_page {
    rows mark;
    size_t offset;
    size_t index;
    size_t shown;
    size_t not_shown;
} view_report_page;

typedef struct view_report_run {
    const view_report_subject *subject;
    rows *builder;
    view_report_page page;
    view_report_range range;
    uint32_t person;
    size_t n_findings;
} view_report_run;

typedef struct view_report_item {
    int64_t start_utc;
    int64_t end_utc;
    uint32_t person;
    int32_t night;
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    uint8_t event[STAFF_ID_BYTES];
} view_report_item;

typedef struct view_report_window {
    int64_t from_utc;
    int64_t to_utc;
} view_report_window;

typedef struct view_report_week {
    int32_t worked;
    int32_t converted;
    int64_t longest_rest_s;
} view_report_week;

typedef struct view_report_undeclared {
    uint32_t shifts;
    int32_t worked;
    int32_t first_night;
} view_report_undeclared;

typedef struct view_report_takings {
    uint32_t receipts;
    int64_t cents;
} view_report_takings;

typedef void (*view_report_visit_fn)(void *context, const view_report_item *item);

typedef struct view_report_scan {
    const view_report_subject *subject;
    uint32_t person;
    view_report_window window;
    view_report_visit_fn visit;
    void *context;
    uint8_t buffer;
} view_report_scan;

unsigned char *view_report_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const contracts_book *view_report_read_book(const ev_view *view);
const shifts_roster *view_report_read_roster(const ev_view *view);
const venue_calendar_calendar *view_report_read_calendar(const ev_view *view);
const venue_people_people *view_report_read_people(const ev_view *view);
const venue_money_money *view_report_read_money(const ev_view *view);

void view_report_on_answered(const ev_view *view, const ev_head *head, const staff_answered_report *event, ev_out *out);
view_report_plan view_report_plan_for(const view_report_subject *subject, uint32_t tail_bytes);
void view_report_open(view_report_subject *subject, const ev_view *view, const ev_head *head, ev_out *out);
bool view_report_range_of(const view_report_subject *subject, view_report_range *range);
bool view_report_nights_of(const view_report_subject *subject, view_report_range *range);

void view_report_fill_bad_arguments(rows *builder, const void *subject);
void view_report_fill_broken(rows *builder, const void *subject);
void view_report_fill_report(rows *builder, const void *subject);
void view_report_fill_coverage(rows *builder, const void *subject);

void view_report_put_literal_line(rows *builder, const char *line);
void view_report_put_wkd(rows *builder, int32_t day);
void view_report_put_weekday(rows *builder, int32_t day);
void view_report_put_hour_label(rows *builder, uint32_t hour);
void view_report_put_name(rows *builder, const view_report_subject *subject, uint32_t person);
void view_report_put_person(rows *builder, const view_report_subject *subject, uint32_t person);
void view_report_put_position(rows *builder, const view_report_subject *subject, uint8_t position);
void view_report_put_range(rows *builder, const view_report_range *range);
int64_t view_report_gap_s(int64_t later, int64_t earlier);
int64_t view_report_clamp_utc(int64_t utc);

const char *view_report_rule_word(uint8_t rule);
const char *view_report_kind_word(uint8_t kind);
void view_report_put_terms(rows *builder, const staff_contract *contract);

void view_report_page_start(view_report_run *run, size_t offset);
void view_report_page_begin(view_report_run *run);
void view_report_page_end(view_report_run *run);
void view_report_page_finish(view_report_run *run);
bool view_report_fits(const rows *builder);

uint32_t view_report_next_person(const view_report_subject *subject, uint32_t after);
uint32_t view_report_next_declared(const view_report_subject *subject, uint32_t after, const view_report_range *range);
const staff_contract *view_report_contract_in(const view_report_subject *subject, uint32_t person,
                                              const view_report_range *range);
int64_t view_report_night_start(int32_t night);
void view_report_each_shift(const view_report_scan *scan);
size_t view_report_shift_load(const view_report_scan *scan);
bool view_report_shift_take(const view_report_scan *scan, size_t index, view_report_item *item);
bool view_report_shift_minutes(const view_report_subject *subject, const view_report_item *item,
                               contracts_minutes *minutes);

void view_report_week_totals(const view_report_subject *subject, uint32_t person, int32_t monday, view_report_week *week);
int32_t view_report_period_converted(const view_report_subject *subject, const staff_contract *contract,
                                     const contracts_range *period);

void view_report_report_person(view_report_run *run, uint32_t person);
void view_report_report_undeclared(view_report_run *run);
void view_report_report_findings(view_report_run *run, uint32_t person, bool with_months);
size_t view_report_collect_findings(const view_report_subject *subject, const view_report_range *range);

bool view_report_cover_night(const view_report_subject *subject, int32_t night);
view_report_takings view_report_takings_of(const contracts_cover *cover);
bool view_report_has_receipts(const contracts_night_cover *cover);
bool view_report_any_fails(const contracts_night_cover *cover);
bool view_report_any_incomplete(const contracts_night_cover *cover);
void view_report_put_failures(rows *builder, const contracts_night_cover *cover);
void view_report_put_incomplete_registers(rows *builder, const contracts_night_cover *cover);
void view_report_put_register_detail(rows *builder, const view_report_subject *subject, uint8_t reg);

#endif
