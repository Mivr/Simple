#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_SRC_CALENDAR_VIEW_GLUE_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_SRC_CALENDAR_VIEW_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

enum { CALENDAR_VIEW_ISO_BYTES = 20, CALENDAR_VIEW_UUID_BYTES = 36 };

typedef struct {
    const calendar_answered *answered;
    const venue_calendar_calendar *calendar;
    calendar_view_scratch *scratch;
    core_str_t text;
    int64_t now_utc;
    bool *invalid;
} calendar_view_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} calendar_view_plan;

unsigned char *calendar_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const venue_calendar_calendar *calendar_view_read_calendar(const ev_view *view);

void calendar_view_on_calendar_answered(const ev_view *view, const ev_head *head, const calendar_answered *event, ev_out *out);
calendar_view_plan calendar_view_plan_for(const calendar_view_subject *subject, uint32_t tail_bytes);

void calendar_view_fill_bad_arguments(rows *builder, const void *subject);
void calendar_view_fill_broken(rows *builder, const void *subject);
void calendar_view_fill_invalid(rows *builder, const void *subject);
void calendar_view_fill_upcoming(rows *builder, const void *subject);
void calendar_view_fill_find(rows *builder, const void *subject);
void calendar_view_fill_series(rows *builder, const void *subject);

int64_t calendar_view_seconds_of(int64_t time_us);
void calendar_view_iso(char out[CALENDAR_VIEW_ISO_BYTES], int64_t seconds);
void calendar_view_put_day(rows *builder, uint8_t key, int32_t day);
void calendar_view_put_span(rows *builder, int64_t start_utc, int64_t end_utc);
void calendar_view_put_uuid(rows *builder, uint8_t key, const uint8_t identity[16]);
void calendar_view_put_count(rows *builder, uint64_t count, const char *one, const char *many);
bool calendar_view_put_plain(rows *builder, uint8_t key, core_str_t text);
core_str_t calendar_view_padded(const char *bytes, size_t capacity);
bool calendar_view_valid_utf8(core_str_t text);
const venue_calendar_brand *calendar_view_brand_record(const venue_calendar_calendar *calendar, uint8_t brand);

size_t calendar_view_matches(const calendar_view_subject *subject);
size_t calendar_view_listed_series(const calendar_view_subject *subject);
void calendar_view_put_json_string(rows *builder, const calendar_view_subject *subject, core_str_t text);
void calendar_view_put_json_literal(rows *builder, const calendar_view_subject *subject, const char *literal);

#endif
