#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_ASK_SRC_CALENDAR_ASK_GLUE_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_ASK_SRC_CALENDAR_ASK_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/venue/calendar/calendar_ask/calendar_ask.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

typedef struct calendar_ask_run {
    const call_request *call;
    args_reader *reader;
    const venue_calendar_calendar *calendar;
    ev_out *out;
} calendar_ask_run;

unsigned char *calendar_ask_emit_calendar_answered(ev_out *out, const calendar_answered *event, uint32_t tail_bytes);
const venue_calendar_calendar *calendar_ask_read_calendar(const ev_view *view);

void calendar_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void calendar_ask_upcoming(const calendar_ask_run *run);
void calendar_ask_find(const calendar_ask_run *run);
void calendar_ask_series(const calendar_ask_run *run);

void calendar_ask_refuse(const calendar_ask_run *run);
void calendar_ask_read(const calendar_ask_run *run, calendar_answered *answered);
void calendar_ask_brand(const calendar_ask_run *run, uint8_t *brand);

bool calendar_ask_same_letters(core_str_t left, core_str_t right);
core_str_t calendar_ask_padded(const char *bytes, size_t capacity);
uint8_t calendar_ask_brand_named(const venue_calendar_calendar *calendar, core_str_t name);
size_t calendar_ask_series_named(const venue_calendar_calendar *calendar, core_str_t name, uint8_t series[16]);

#endif
