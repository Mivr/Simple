#ifndef SYSTEMS_VENUE_STAFF_ASK_SHIFTS_SRC_ASK_SHIFTS_GLUE_H
#define SYSTEMS_VENUE_STAFF_ASK_SHIFTS_SRC_ASK_SHIFTS_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/ask_shifts/ask_shifts.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/shifts/shifts.h"

typedef struct ask_shifts_run {
    const call_request *call;
    args_reader *reader;
    shifts_reader state;
    const venue_people_people *people;
    ask_shifts_scratch *scratch;
    ev_out *out;
} ask_shifts_run;

typedef struct ask_shifts_extras {
    bool start_given;
    bool end_given;
    bool pay_given;
    bool note_given;
    uint16_t start_minute;
    uint16_t end_minute;
    int32_t pay_cents;
    core_str_t note;
} ask_shifts_extras;

typedef struct ask_shifts_shift_args {
    shifts_event event;
    ask_shifts_extras extras;
    uint32_t person;
    uint8_t position;
    uint8_t slot;
    int16_t current_start;
    int16_t current_end;
} ask_shifts_shift_args;

typedef struct ask_shifts_selection {
    bool chosen;
    uint8_t series[STAFF_ID_BYTES];
    uint8_t event[STAFF_ID_BYTES];
} ask_shifts_selection;

bool ask_shifts_emit_staff_shifts_put_position(ev_out *out, const staff_put_position *event);
unsigned char *ask_shifts_emit_staff_shifts_put_defaults(ev_out *out, const staff_put_defaults *event,
                                                         uint32_t tail_bytes);
unsigned char *ask_shifts_emit_staff_shifts_assign(ev_out *out, const staff_put_shift *event, uint32_t tail_bytes);
bool ask_shifts_emit_staff_shifts_unassign(ev_out *out, const staff_shift_key *event);
unsigned char *ask_shifts_emit_staff_shifts_add(ev_out *out, const staff_put_shift *event, uint32_t tail_bytes);
bool ask_shifts_emit_staff_shifts_remove(ev_out *out, const staff_shift_key *event);
unsigned char *ask_shifts_emit_staff_answered_shifts(ev_out *out, const staff_answered_shifts *event,
                                                     uint32_t tail_bytes);
const shifts_roster *ask_shifts_read_roster(const ev_view *view);
const venue_calendar_calendar *ask_shifts_read_calendar(const ev_view *view);
const venue_people_people *ask_shifts_read_people(const ev_view *view);

void ask_shifts_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void ask_shifts_list_shifts(const ask_shifts_run *run);
void ask_shifts_my_shifts(const ask_shifts_run *run);
void ask_shifts_assign_shift(const ask_shifts_run *run);
void ask_shifts_unassign_shift(const ask_shifts_run *run);
void ask_shifts_add_shift(const ask_shifts_run *run);
void ask_shifts_remove_shift(const ask_shifts_run *run);
void ask_shifts_list_default_shifts(const ask_shifts_run *run);
void ask_shifts_set_default_shifts(const ask_shifts_run *run);
void ask_shifts_list_positions(const ask_shifts_run *run);
void ask_shifts_set_position(const ask_shifts_run *run);

void ask_shifts_answer(const staff_answered_shifts *answered, core_str_t text, ev_out *out);
void ask_shifts_refuse(const ask_shifts_run *run);
void ask_shifts_read(const ask_shifts_run *run, staff_answered_shifts *answered);
bool ask_shifts_begin(const ask_shifts_run *run, const args_keys *keys);
bool ask_shifts_refused(const ask_shifts_run *run);

core_buf_t *ask_shifts_failure(const ask_shifts_run *run);
void ask_shifts_put(core_buf_t *text, const char *piece);
void ask_shifts_put_who(const ask_shifts_run *run, core_buf_t *text, uint32_t person);
void ask_shifts_put_position(const ask_shifts_run *run, core_buf_t *text, uint8_t position);
void ask_shifts_put_day(core_buf_t *text, int32_t day);
void ask_shifts_put_uuid(core_buf_t *text, const uint8_t identity[STAFF_ID_BYTES]);
void ask_shifts_put_event_name(core_buf_t *text, const shifts_event *event);
void ask_shifts_fail_shown(const ask_shifts_run *run, const char *before, core_str_t value, const char *after);

bool ask_shifts_given(const ask_shifts_run *run, const char *name);
void ask_shifts_offset(const ask_shifts_run *run, uint32_t *offset);
void ask_shifts_person(const ask_shifts_run *run, bool required, uint32_t *person);
void ask_shifts_position(const ask_shifts_run *run, bool required, uint8_t *position);
void ask_shifts_slot(const ask_shifts_run *run, uint8_t *slot);
void ask_shifts_pay(const ask_shifts_run *run, bool *given, int32_t *cents);
void ask_shifts_series(const ask_shifts_run *run, uint8_t series[STAFF_ID_BYTES]);

void ask_shifts_event_id(const ask_shifts_run *run, shifts_event *event);
void ask_shifts_event(const ask_shifts_run *run, shifts_event *event);
void ask_shifts_selector(const ask_shifts_run *run, ask_shifts_selection *selection);

size_t ask_shifts_view(const ask_shifts_run *run, const shifts_event *event);
const shifts_shift *ask_shifts_find(const ask_shifts_run *run, size_t count, uint8_t position, uint8_t slot);
const shifts_shift *ask_shifts_held(const ask_shifts_run *run, size_t count, uint32_t person);
uint8_t ask_shifts_open_slot(const ask_shifts_run *run, size_t count, uint8_t position, bool highest);
void ask_shifts_no_open(const ask_shifts_run *run, uint8_t position);
void ask_shifts_twice(const ask_shifts_run *run, const shifts_shift *held, uint32_t person);

void ask_shifts_extras_of(const ask_shifts_run *run, ask_shifts_extras *extras);
void ask_shifts_note_room(const ask_shifts_run *run, const ask_shifts_shift_args *args);
void ask_shifts_send_shift(const ask_shifts_run *run, uint16_t kind, const ask_shifts_shift_args *args);
void ask_shifts_send_key(const ask_shifts_run *run, uint16_t kind, const ask_shifts_shift_args *args);
bool ask_shifts_minutes_between(int64_t later, int64_t earlier, int16_t *minutes);

void ask_shifts_lines(const ask_shifts_run *run, staff_request_line *lines, uint16_t *count);

#endif
