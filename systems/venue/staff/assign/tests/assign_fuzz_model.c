#include <string.h>

#include "systems/venue/staff/assign/tests/assign_fuzz.h"
#include "systems/venue/staff/assign/tests/assign_fuzz_world.h"

static fuzz_world world;

fuzz_world *fuzz_world_load(const shifts_roster *roster, const uint8_t event[STAFF_ID_BYTES]) {
    shifts_reader reader = bench_reader();
    memset(&world, 0, sizeof world);
    reader.roster = roster;
    world.roster = roster;
    world.known = shifts_event_of(&reader, event, &world.event);
    if (!world.known) return &world;
    world.shown_count = shifts_view(roster, &world.event, world.shown, SHIFTS_PER_EVENT);
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &roster->event[index];
        if (entry->state != SHIFTS_ENTRY_FREE && memcmp(entry->identity, event, STAFF_ID_BYTES) == 0) world.entry = entry;
    }
    return &world;
}

const shifts_shift *fuzz_shown_at(const fuzz_world *held, uint8_t position, uint8_t slot) {
    for (size_t index = 0; index < held->shown_count; index++) {
        if (held->shown[index].position == position && held->shown[index].slot == slot) return &held->shown[index];
    }
    return NULL;
}

const shifts_row *fuzz_row_at(const fuzz_world *held, uint8_t position, uint8_t slot) {
    for (uint32_t index = 0; held->entry != NULL && index < held->entry->n_rows && index < SHIFTS_PER_EVENT; index++) {
        if (held->entry->row[index].position == position && held->entry->row[index].slot == slot) {
            return &held->entry->row[index];
        }
    }
    return NULL;
}

uint8_t fuzz_room_reason(const fuzz_world *held) {
    if (held->entry != NULL) return held->entry->n_rows >= SHIFTS_PER_EVENT ? STAFF_SHIFT_REASON_FULL_EVENT : 0;
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        if (held->roster->event[index].state == SHIFTS_ENTRY_FREE) return 0;
    }
    return STAFF_SHIFT_REASON_FULL_EVENTS;
}

shifts_row fuzz_base_row(const fuzz_world *held, const shifts_shift *shift) {
    const shifts_row *existing = fuzz_row_at(held, shift->position, shift->slot);
    shifts_row row = {.position = shift->position, .slot = shift->slot, .pay_cents = STAFF_PAY_NONE,
                      .start_offset = shift->start_offset, .end_offset = shift->end_offset};
    if (existing != NULL) row = *existing;
    return row;
}

static int64_t saturated(int64_t base, int64_t delta) {
    if (delta > 0 && base > INT64_MAX - delta) return INT64_MAX;
    if (delta < 0 && base < INT64_MIN - delta) return INT64_MIN;
    return base + delta;
}

static uint8_t times_reason(const fuzz_world *held, const staff_put_shift *put) {
    int64_t start;
    int64_t end;
    if (put->start_offset < -1440 || put->start_offset > 1440) return STAFF_SHIFT_REASON_BAD_TIME;
    if (put->end_offset < -1440 || put->end_offset > 1440) return STAFF_SHIFT_REASON_BAD_TIME;
    start = saturated(held->event.start_utc, 60 * (int64_t)put->start_offset);
    end = saturated(held->event.end_utc, 60 * (int64_t)put->end_offset);
    return end <= start ? STAFF_SHIFT_REASON_BAD_TIME : 0;
}

uint8_t fuzz_fixed_reason(const fuzz_world *held, const staff_put_shift *put) {
    uint8_t reason = 0;
    if ((put->fix & STAFF_FIX_TIMES) != 0) reason = times_reason(held, put);
    if (reason == 0 && (put->fix & STAFF_FIX_PAY) != 0 && !fuzz_pay_fits(put->pay_cents)) reason = STAFF_SHIFT_REASON_BAD_PAY;
    return reason;
}

void fuzz_apply_fixed(shifts_row *row, const staff_put_shift *put) {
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

static bool fix_bad(const staff_put_shift *put) {
    if ((put->fix & ~3u) != 0) return true;
    if ((put->fix & STAFF_FIX_TIMES) == 0 && (put->start_offset != 0 || put->end_offset != 0)) return true;
    return (put->fix & STAFF_FIX_PAY) == 0 && put->pay_cents != 0;
}

static bool note_bad(const staff_put_shift *put, size_t tail_bytes) {
    if (put->note_given > 1 || put->note_bytes > 52 || put->note_bytes != tail_bytes) return true;
    return put->note_given == 0 && put->note_bytes != 0;
}

static bool put_shape_bad(const staff_put_shift *put, size_t tail_bytes, bool adding) {
    static const uint8_t zero[6];
    if (memcmp(put->reserved, zero, sizeof zero) != 0 || put->position == 0) return true;
    if (fix_bad(put) || note_bad(put, tail_bytes)) return true;
    return adding ? put->slot != 0 : (put->slot == 0 || put->person == 0);
}

uint8_t fuzz_put_reason(const fuzz_world *held, const staff_put_shift *put, size_t tail_bytes, bool adding) {
    if (put_shape_bad(put, tail_bytes, adding)) return STAFF_SHIFT_REASON_MALFORMED;
    if (!held->known || held->event.state == SHIFTS_STATE_ORPHAN) return STAFF_SHIFT_REASON_NO_EVENT;
    if (put->position > 32 || held->roster->position[put->position - 1u].number != put->position) {
        return STAFF_SHIFT_REASON_NO_POSITION;
    }
    if (put->person != 0 && !venue_people_active(bench_people(), put->person)) return STAFF_SHIFT_REASON_NO_PERSON;
    return 0;
}

unsigned fuzz_holders(const fuzz_world *held, uint32_t person, shifts_place place, uint8_t found[2]) {
    unsigned count = 0;
    for (size_t index = 0; person != 0 && index < held->shown_count; index++) {
        const shifts_shift *shift = &held->shown[index];
        if (shift->person != person || (shift->position == place.position && shift->slot == place.slot)) continue;
        if (count == 0) {
            found[0] = shift->position;
            found[1] = shift->slot;
        }
        count++;
    }
    return count;
}

bool fuzz_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX || call->address.system < 1 || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1 && call->address.slot <= CALL_SLOT_MAX;
}

bool fuzz_pay_fits(int32_t pay_cents) {
    return pay_cents == -1 || (pay_cents >= 0 && pay_cents <= 1000000);
}

static bool offset_fits(int16_t offset) {
    return offset >= -1440 && offset <= 1440;
}

bool fuzz_row_fits(const shifts_row *row) {
    if (row->position < 1 || row->position > 32 || row->slot < 1 || row->flags > 15) return false;
    return offset_fits(row->start_offset) && offset_fits(row->end_offset) && fuzz_pay_fits(row->pay_cents);
}
