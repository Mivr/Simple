#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/assign/src/assign_glue.h"

bool assign_open_world(assign_world *world, const ev_view *view) {
    world->reader.roster = assign_read_roster(view);
    world->reader.calendar = assign_read_calendar(view);
    world->people = assign_read_people(view);
    return world->reader.roster != NULL && world->reader.calendar != NULL && world->people != NULL;
}

bool assign_put_open(assign_put_run *run, const ev_view *view, const staff_put_shift *put, uint8_t command) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    memset(run, 0, sizeof *run);
    if (!assign_open_world(&run->world, view) || !assign_call_holds(&put->call)) return false;
    run->put = put;
    run->request = (assign_request){.call = &put->call, .event = put->event, .command = command};
    run->note = (core_str_t){(const char *)tail, tail_bytes};
    return true;
}

static bool fix_malformed(const staff_put_shift *put) {
    if ((put->fix & ~STAFF_FIX_ALL) != 0) return true;
    if ((put->fix & STAFF_FIX_TIMES) == 0 && (put->start_offset != 0 || put->end_offset != 0)) return true;
    return (put->fix & STAFF_FIX_PAY) == 0 && put->pay_cents != 0;
}

static bool note_malformed(const assign_put_run *run) {
    if (run->put->note_given > 1u || run->put->note_bytes > STAFF_NOTE_MAX) return true;
    if (run->put->note_bytes != run->note.len) return true;
    return run->put->note_given == 0 && run->put->note_bytes != 0;
}

static bool put_malformed(const assign_put_run *run, bool adding) {
    const staff_put_shift *put = run->put;
    if (!assign_bytes_zero(put->reserved, sizeof put->reserved) || put->position == 0) return true;
    if (fix_malformed(put) || note_malformed(run)) return true;
    return adding ? put->slot != 0 : (put->slot == 0 || put->person == 0);
}

assign_problem assign_event_problem(assign_put_run *run, bool adding) {
    const staff_put_shift *put = run->put;
    assign_problem problem = {.position = put->position, .slot = put->slot, .person = put->person};
    if (put_malformed(run, adding)) {
        problem.reason = STAFF_SHIFT_REASON_MALFORMED;
    } else if (!shifts_scope_for(&run->world.reader, put->event, &run->scope) || !shifts_takes_work(&run->scope)) {
        problem.reason = STAFF_SHIFT_REASON_NO_EVENT;
    } else if (shifts_position_of(run->world.reader.roster, put->position) == NULL) {
        problem.reason = STAFF_SHIFT_REASON_NO_POSITION;
    } else if (put->person != 0 && !venue_people_active(run->world.people, put->person)) {
        problem.reason = STAFF_SHIFT_REASON_NO_PERSON;
    }
    return problem;
}

assign_problem assign_twice_problem(const assign_put_run *run) {
    const staff_put_shift *put = run->put;
    assign_problem problem = {.position = put->position, .slot = put->slot, .person = put->person};
    shifts_place place = {put->position, put->slot};
    shifts_item holder;
    if (put->person != 0 && shifts_other_holder(&run->scope, put->person, place, &holder)) {
        problem.reason = STAFF_SHIFT_REASON_TWICE;
        problem.position = holder.position;
        problem.slot = holder.slot;
    }
    return problem;
}

static uint8_t times_problem(const shifts_scope *scope, const staff_put_shift *put) {
    int64_t start;
    int64_t end;
    if (!assign_offset_ok(put->start_offset) || !assign_offset_ok(put->end_offset)) return STAFF_SHIFT_REASON_BAD_TIME;
    start = assign_clamped_add(scope->start_utc, ASSIGN_MINUTE_S * (int64_t)put->start_offset);
    end = assign_clamped_add(scope->end_utc, ASSIGN_MINUTE_S * (int64_t)put->end_offset);
    return end <= start ? STAFF_SHIFT_REASON_BAD_TIME : 0;
}

uint8_t assign_fixed_problem(const assign_put_run *run) {
    uint8_t reason = 0;
    if ((run->put->fix & STAFF_FIX_TIMES) != 0) reason = times_problem(&run->scope, run->put);
    if (reason == 0 && (run->put->fix & STAFF_FIX_PAY) != 0 && !assign_pay_ok(run->put->pay_cents)) {
        reason = STAFF_SHIFT_REASON_BAD_PAY;
    }
    return reason;
}

void assign_apply_fixed(shifts_row *row, const staff_put_shift *put) {
    if ((put->fix & STAFF_FIX_TIMES) != 0) {
        row->start_offset = put->start_offset;
        row->end_offset = put->end_offset;
        row->flags = (uint8_t)(row->flags | STAFF_ROW_TIMES_FIXED);
    }
    if ((put->fix & STAFF_FIX_PAY) != 0) {
        row->pay_cents = put->pay_cents;
        row->flags = (uint8_t)(row->flags | STAFF_ROW_PAY_FIXED);
    }
}

bool assign_key_open(assign_key_run *run, const ev_view *view, const staff_shift_key *key, uint8_t command) {
    memset(run, 0, sizeof *run);
    if (!assign_open_world(&run->world, view) || !assign_call_holds(&key->call)) return false;
    run->key = key;
    run->request = (assign_request){.call = &key->call, .event = key->event, .command = command};
    return true;
}

assign_problem assign_key_problem(assign_key_run *run, shifts_item *item) {
    const staff_shift_key *key = run->key;
    assign_problem problem = {.position = key->position, .slot = key->slot};
    if (key->position == 0 || key->slot == 0 || !assign_bytes_zero(key->reserved, sizeof key->reserved)) {
        problem.reason = STAFF_SHIFT_REASON_MALFORMED;
    } else if (!shifts_scope_for(&run->world.reader, key->event, &run->scope)) {
        problem.reason = STAFF_SHIFT_REASON_NO_EVENT;
    } else if (!shifts_find_shift(&run->scope, (shifts_place){key->position, key->slot}, item)) {
        problem.reason = STAFF_SHIFT_REASON_NO_SHIFT;
    }
    return problem;
}
