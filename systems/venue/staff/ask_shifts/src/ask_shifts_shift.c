#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argtext/argtext.h"
#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

enum { ASK_SHIFTS_NOON_MINUTE = 720, ASK_SHIFTS_MINUTE_S = 60 };

typedef struct ask_shifts_time {
    const char *name;
    int64_t utc;
    int64_t base;
} ask_shifts_time;

static const args_field ask_shifts_start_field = {.name = "start_time", .missing = NULL,
                                                  .wrong = "start_time must be a local time HH:MM", .bad = NULL,
                                                  .low = 0, .high = 0};

static const args_field ask_shifts_end_field = {.name = "end_time", .missing = NULL,
                                                .wrong = "end_time must be a local time HH:MM", .bad = NULL, .low = 0,
                                                .high = 0};

static const args_field ask_shifts_note_field = {
    .name = "note", .missing = NULL, .wrong = "note must be text of at most 52 bytes without control characters",
    .bad = NULL, .low = 0, .high = SHIFTS_NOTE_BYTES};

void ask_shifts_extras_of(const ask_shifts_run *run, ask_shifts_extras *extras) {
    extras->start_given = argday_clock_hm(run->reader, &ask_shifts_start_field, &extras->start_minute) == ARGS_GIVEN;
    extras->end_given = argday_clock_hm(run->reader, &ask_shifts_end_field, &extras->end_minute) == ARGS_GIVEN;
    extras->pay_cents = SHIFTS_NO_PAY;
    ask_shifts_pay(run, &extras->pay_given, &extras->pay_cents);
    extras->note_given = argtext_printable(run->reader, &ask_shifts_note_field, &extras->note) == ARGS_GIVEN;
}

bool ask_shifts_minutes_between(int64_t later, int64_t earlier, int16_t *minutes) {
    int64_t difference;
    if (earlier < 0 && later > INT64_MAX + earlier) return false;
    if (earlier > 0 && later < INT64_MIN + earlier) return false;
    difference = (later - earlier) / ASK_SHIFTS_MINUTE_S;
    if (difference < -SHIFTS_OFFSET_MAX_MIN || difference > SHIFTS_OFFSET_MAX_MIN) return false;
    *minutes = (int16_t)difference;
    return true;
}

static int64_t ask_shifts_on_night(const shifts_event *event, uint16_t minute) {
    int32_t night = eutime_night(event->start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int32_t day = minute >= ASK_SHIFTS_NOON_MINUTE ? night : night + 1;
    return eutime_local_to_utc(day, minute * ASK_SHIFTS_MINUTE_S, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void ask_shifts_time_offset(const ask_shifts_run *run, const ask_shifts_time *time, int16_t *offset) {
    if (ask_shifts_minutes_between(time->utc, time->base, offset)) return;
    args_fail_named(run->reader, time->name, " must lie within a day of the event");
}

static void ask_shifts_times(const ask_shifts_run *run, const ask_shifts_shift_args *args, staff_put_shift *put) {
    const ask_shifts_extras *extras = &args->extras;
    const shifts_event *event = &args->event;
    if (!extras->start_given && !extras->end_given) return;
    put->fix |= STAFF_FIX_TIMES;
    put->start_offset = args->current_start;
    put->end_offset = args->current_end;
    if (event->state == SHIFTS_STATE_ORPHAN) return;
    if (extras->start_given) {
        ask_shifts_time start = {"start_time", ask_shifts_on_night(event, extras->start_minute), event->start_utc};
        ask_shifts_time_offset(run, &start, &put->start_offset);
    }
    if (extras->end_given) {
        ask_shifts_time end = {"end_time", ask_shifts_on_night(event, extras->end_minute), event->end_utc};
        ask_shifts_time_offset(run, &end, &put->end_offset);
    }
}

static void ask_shifts_fill(const ask_shifts_run *run, const ask_shifts_shift_args *args, staff_put_shift *put) {
    memset(put, 0, sizeof *put);
    put->call = *run->call;
    memcpy(put->event, args->event.identity, STAFF_ID_BYTES);
    put->person = args->person;
    put->position = args->position;
    put->slot = args->slot;
    if (args->extras.pay_given) {
        put->fix |= STAFF_FIX_PAY;
        put->pay_cents = args->extras.pay_cents;
    }
    ask_shifts_times(run, args, put);
    put->note_given = args->extras.note_given ? 1u : 0u;
    put->note_bytes = args->extras.note_given ? (uint16_t)args->extras.note.len : 0u;
}

void ask_shifts_note_room(const ask_shifts_run *run, const ask_shifts_shift_args *args) {
    const ask_shifts_extras *extras = &args->extras;
    const shifts_roster *roster = run->state.roster;
    if (args_failing(run->reader) || !extras->note_given || extras->note.len == 0u) return;
    if (roster->n_notes < ASK_SHIFTS_NOTES_CAP) return;
    if (args->slot != 0u && shifts_note_of(roster, args->event.identity, args->position, args->slot).len != 0u) return;
    args_fail(run->reader, "Refused: the note store is full (512 notes); clear notes with an empty note.");
}

void ask_shifts_send_shift(const ask_shifts_run *run, uint16_t kind, const ask_shifts_shift_args *args) {
    staff_put_shift put;
    unsigned char *tail = NULL;
    ask_shifts_fill(run, args, &put);
    ask_shifts_note_room(run, args);
    if (args_failing(run->reader)) {
        ask_shifts_refuse(run);
        return;
    }
    if (kind == STAFF_SHIFTS_ASSIGN) tail = ask_shifts_emit_staff_shifts_assign(run->out, &put, put.note_bytes);
    if (kind == STAFF_SHIFTS_ADD) tail = ask_shifts_emit_staff_shifts_add(run->out, &put, put.note_bytes);
    if (tail == NULL) return;
    if (put.note_bytes > 0u) memcpy(tail, args->extras.note.ptr, put.note_bytes);
    ev_commit(run->out);
}

void ask_shifts_send_key(const ask_shifts_run *run, uint16_t kind, const ask_shifts_shift_args *args) {
    staff_shift_key key;
    memset(&key, 0, sizeof key);
    key.call = *run->call;
    memcpy(key.event, args->event.identity, STAFF_ID_BYTES);
    key.position = args->position;
    key.slot = args->slot;
    if (kind == STAFF_SHIFTS_UNASSIGN) {
        (void)ask_shifts_emit_staff_shifts_unassign(run->out, &key);
    } else {
        (void)ask_shifts_emit_staff_shifts_remove(run->out, &key);
    }
}
