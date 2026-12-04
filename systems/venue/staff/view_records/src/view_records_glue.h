#ifndef SYSTEMS_VENUE_STAFF_VIEW_RECORDS_SRC_VIEW_RECORDS_GLUE_H
#define SYSTEMS_VENUE_STAFF_VIEW_RECORDS_SRC_VIEW_RECORDS_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/view_records/view_records.h"

typedef struct {
    const staff_answered_records *answered;
    const contracts_book *book;
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_people_people *people;
    view_records_scratch *scratch;
    shifts_reader reader;
    contracts_world world;
    core_str_t text;
    int64_t now_utc;
} view_records_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_records_plan;

typedef struct {
    int32_t from_day;
    int32_t to_day;
} view_records_days;

typedef struct {
    size_t offset;
    size_t index;
    size_t shown;
    size_t not_shown;
    rows mark;
} view_records_page;

typedef struct {
    const view_records_subject *subject;
    rows *builder;
    view_records_page page;
    view_records_days days;
} view_records_export;

unsigned char *view_records_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const contracts_book *view_records_read_book(const ev_view *view);
const shifts_roster *view_records_read_roster(const ev_view *view);
const venue_calendar_calendar *view_records_read_calendar(const ev_view *view);
const venue_people_people *view_records_read_people(const ev_view *view);

void view_records_on_answered(const ev_view *view, const ev_head *head, const staff_answered_records *event, ev_out *out);
view_records_plan view_records_plan_for(const view_records_subject *subject, uint32_t tail_bytes);
int64_t view_records_seconds_of(int64_t time_us);

void view_records_fill_bad_arguments(rows *builder, const void *subject);
void view_records_fill_broken(rows *builder, const void *subject);
void view_records_fill_list(rows *builder, const void *subject);
void view_records_fill_set_contract(rows *builder, const void *subject);
void view_records_fill_set_role(rows *builder, const void *subject);
void view_records_fill_approve(rows *builder, const void *subject);
void view_records_fill_refused(rows *builder, const void *subject);
void view_records_fill_approve_refused(rows *builder, const void *subject);
void view_records_fill_export(rows *builder, const void *subject);

void view_records_put_date(rows *builder, int32_t day);
void view_records_put_month(rows *builder, int32_t day);
void view_records_put_weekday(rows *builder, int32_t day);
void view_records_put_hm(rows *builder, int64_t minutes);
void view_records_put_clock(rows *builder, int64_t utc);
void view_records_put_span(rows *builder, int64_t start_utc, int64_t end_utc);
void view_records_put_count(rows *builder, uint64_t count, const char *one, const char *many);
void view_records_put_name(rows *builder, const view_records_subject *subject, uint32_t person);
void view_records_put_person(rows *builder, const view_records_subject *subject, uint32_t person);
void view_records_put_position(rows *builder, const view_records_subject *subject, uint8_t position);
void view_records_put_field(rows *builder, const char *field, size_t capacity);
const char *view_records_kind_word(uint8_t kind);
const char *view_records_rule_word(uint8_t rule);
int32_t view_records_clamped_day(int32_t day);

void view_records_put_contract_line(rows *builder, const view_records_subject *subject, const staff_contract *contract);
void view_records_put_positions_line(rows *builder, const view_records_subject *subject);
void view_records_put_refusal(rows *builder, const view_records_subject *subject, const char *done);
void view_records_put_not_recorded(rows *builder, const char *done);

size_t view_records_blocking(const view_records_subject *subject, int32_t month_day, uint32_t *rules_broken);
void view_records_put_finding_when(rows *builder, const view_records_subject *subject, const contracts_finding *finding);
size_t view_records_shown_findings(const view_records_subject *subject, const view_records_days *days);

bool view_records_page_begin(view_records_export *part);
void view_records_page_end(view_records_export *part);
void view_records_page_finish(view_records_export *part);
void view_records_put_csv(rows *builder, core_str_t field);
void view_records_put_csv_name(view_records_export *part, uint32_t person);
void view_records_put_csv_position(view_records_export *part, uint8_t position);
void view_records_put_contract_id(view_records_export *part, uint32_t person, int32_t night);
void view_records_put_minutes(rows *builder, const contracts_minutes *minutes);

uint32_t view_records_next_declared(const view_records_subject *subject, uint32_t after, const view_records_days *days);
size_t view_records_collect(const view_records_subject *subject, uint32_t person, const view_records_days *days);
const shifts_person_shift *view_records_collected(const view_records_subject *subject, size_t index);
int32_t view_records_night_of(const shifts_person_shift *item);

void view_records_export_schedule(view_records_export *part);
void view_records_export_hours(view_records_export *part);
void view_records_export_periods(view_records_export *part);

#endif
