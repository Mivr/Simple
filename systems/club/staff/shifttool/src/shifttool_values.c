#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/shifttool/src/shifttool_impl.h"

enum { HM_BYTES = 5, HOURS = 24, MINUTES = 60, NOON_MIN = 720, MINUTE_S = 60 };

static const char k_bad_position[] = "position must be a position name; list_positions shows them";

bool shifttool_read_position(const shifttool_call_t *c, bool required, uint8_t *position) {
    const json_value_t *value = shifttool_arg(c, "position");
    core_str_t name;
    *position = 0;
    if (value == NULL && !required) return true;
    if (!json_get_str(value, &name) || name.len == 0) return shifttool_fail(c, k_bad_position);
    *position = shifts_position_by_name(c->staff, name);
    if (*position != 0) return true;
    return shifttool_fail_arg(c, "unknown position ", name, "; list_positions shows them");
}

bool shifttool_read_slot(const shifttool_call_t *c, uint8_t *slot) {
    const json_value_t *value = shifttool_arg(c, "slot");
    uint64_t n = 0;
    *slot = 0;
    if (value == NULL) return true;
    if (!json_get_u64(value, &n) || n == 0 || n > SHIFTTOOL_SLOT_MAX) {
        return shifttool_fail(c, "slot must be an integer from 1 to 255");
    }
    *slot = (uint8_t)n;
    return true;
}

static bool has_at(core_str_t text) {
    return text.len != 0 && memchr(text.ptr, '@', text.len) != NULL;
}

bool shifttool_read_person(const shifttool_call_t *c, bool required, uint32_t *person) {
    const json_value_t *value = shifttool_arg(c, "person");
    core_str_t email;
    uint64_t n = 0;
    *person = 0;
    if (value == NULL && !required) return true;
    if (json_get_u64(value, &n) && n >= 1 && n <= UINT32_MAX) {
        *person = (uint32_t)n;
        return true;
    }
    if (!json_get_str(value, &email) || !has_at(email)) {
        return shifttool_fail(c, "person must be a person id or an email");
    }
    *person = people_by_email(c->people, email);
    if (*person != 0) return true;
    return shifttool_fail_arg(c, "person: no person with the email ", email, "");
}

bool shifttool_read_pay(const shifttool_call_t *c, const char *name, bool *given, int32_t *cents) {
    const json_value_t *value = shifttool_arg(c, name);
    int64_t n = 0;
    *given = value != NULL;
    *cents = SHIFTS_NO_PAY;
    if (value == NULL || json_type(value) == JSON_NULL) return true;
    if (json_get_i64(value, &n) && n >= 0 && n <= SHIFTS_PAY_MAX_CENTS) {
        *cents = (int32_t)n;
        return true;
    }
    return shifttool_fail(c, "pay_cents must be an integer from 0 to 1000000, or null");
}

static bool digit_pair(const char *at, int32_t *value) {
    if (at[0] < '0' || at[0] > '9' || at[1] < '0' || at[1] > '9') return false;
    *value = (at[0] - '0') * 10 + (at[1] - '0');
    return true;
}

static bool hm_of(core_str_t text, int32_t *minute) {
    int32_t hour = 0, min = 0;
    if (text.len != HM_BYTES || text.ptr[2] != ':') return false;
    if (!digit_pair(text.ptr, &hour) || !digit_pair(text.ptr + 3, &min)) return false;
    if (hour >= HOURS || min >= MINUTES) return false;
    *minute = hour * MINUTES + min;
    return true;
}

static bool read_time(const shifttool_call_t *c, const char *name, bool *given, int32_t *minute) {
    const json_value_t *value = shifttool_arg(c, name);
    core_str_t text;
    *given = value != NULL;
    if (value == NULL) return true;
    if (json_get_str(value, &text) && hm_of(text, minute)) return true;
    *c->is_error = true;
    shifttool_put(c->text, name);
    shifttool_line(c, " must be a local time HH:MM");
    return false;
}

static bool read_note(const shifttool_call_t *c, shifttool_extras_t *x) {
    const json_value_t *value = shifttool_arg(c, "note");
    x->note_given = value != NULL;
    if (value == NULL) return true;
    if (json_get_str(value, &x->note) && x->note.len <= SHIFTS_NOTE_BYTES && shifttool_text_ok(x->note)) return true;
    return shifttool_fail(c, "note must be text of at most 52 bytes without control characters");
}

bool shifttool_read_extras(const shifttool_call_t *c, shifttool_extras_t *x) {
    memset(x, 0, sizeof *x);
    if (!read_time(c, "start_time", &x->start_given, &x->start_min)) return false;
    if (!read_time(c, "end_time", &x->end_given, &x->end_min)) return false;
    if (!shifttool_read_pay(c, "pay_cents", &x->pay_given, &x->pay_cents)) return false;
    return read_note(c, x);
}

static int64_t local_on_night(const shifts_event_t *ev, int32_t minute) {
    int32_t night = eutime_night(ev->start_utc, CLUB_UTC_OFFSET_S);
    int32_t day = minute >= NOON_MIN ? night : night + 1;
    return eutime_local_to_utc(day, minute * MINUTE_S, CLUB_UTC_OFFSET_S);
}

static bool offset_of(const shifttool_call_t *c, const char *name, int64_t utc, int64_t base, int16_t *out) {
    int64_t minutes = (utc - base) / MINUTE_S;
    if (minutes >= -SHIFTS_OFFSET_MAX_MIN && minutes <= SHIFTS_OFFSET_MAX_MIN) {
        *out = (int16_t)minutes;
        return true;
    }
    *c->is_error = true;
    shifttool_put(c->text, name);
    shifttool_line(c, " must lie within a day of the event");
    return false;
}

bool shifttool_offsets(const shifttool_call_t *c, const shifts_event_t *ev, const shifttool_extras_t *x,
                       const shifts_shift_t *current, shifts_put_t *put) {
    if (x->pay_given) {
        put->fix |= SHIFTS_FIX_PAY;
        put->pay_cents = x->pay_cents;
    }
    if (!x->start_given && !x->end_given) return true;
    put->fix |= SHIFTS_FIX_TIMES;
    put->start_offset = current->start_offset;
    put->end_offset = current->end_offset;
    if (ev->state == SHIFTS_STATE_ORPHAN) return true;
    if (x->start_given &&
        !offset_of(c, "start_time", local_on_night(ev, x->start_min), ev->start_utc, &put->start_offset))
        return false;
    return !x->end_given || offset_of(c, "end_time", local_on_night(ev, x->end_min), ev->end_utc, &put->end_offset);
}
