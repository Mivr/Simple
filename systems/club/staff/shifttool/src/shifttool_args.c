#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/shifttool/src/shifttool_impl.h"

static const char k_unavailable[] = "the staff data is not available";

bool shifttool_done(const shifttool_call_t *c) {
    return c->text != NULL && c->is_error != NULL && !core_buf_overflow(c->text);
}

bool shifttool_fail(const shifttool_call_t *c, const char *message) {
    *c->is_error = true;
    shifttool_line(c, message);
    return false;
}

bool shifttool_fail_arg(const shifttool_call_t *c, const char *before, core_str_t value, const char *after) {
    *c->is_error = true;
    shifttool_put(c->text, before);
    shifttool_put_shown(c->text, value);
    shifttool_line(c, after);
    return false;
}

const json_value_t *shifttool_arg(const shifttool_call_t *c, const char *name) {
    return json_obj_get(c->args, core_str_from_cstr(name));
}

bool shifttool_given(const shifttool_call_t *c, const char *name) {
    return shifttool_arg(c, name) != NULL;
}

static bool listed(core_str_t key, const shifttool_names_t *names) {
    size_t i;
    for (i = 0; i < names->n; i++) {
        if (core_str_eq(key, core_str_from_cstr(names->names[i]))) return true;
    }
    return false;
}

static bool unknown_argument(const shifttool_call_t *c, core_str_t key, const shifttool_names_t *names) {
    size_t i;
    *c->is_error = true;
    shifttool_put(c->text, "unknown argument ");
    shifttool_put_shown(c->text, key);
    if (names->n == 0) {
        shifttool_line(c, "; the tool takes no arguments");
        return false;
    }
    shifttool_put(c->text, "; the arguments are ");
    for (i = 0; i < names->n; i++) {
        if (i > 0) shifttool_put(c->text, ", ");
        shifttool_put(c->text, names->names[i]);
    }
    core_buf_put_char(c->text, '\n');
    return false;
}

static bool args_known(const shifttool_call_t *c, const shifttool_names_t *names) {
    size_t i;
    if (c->args == NULL) return true;
    if (json_type(c->args) != JSON_OBJECT) return shifttool_fail(c, "arguments must be an object");
    for (i = 0; i < json_len(c->args); i++) {
        if (!listed(json_key_at(c->args, i), names)) return unknown_argument(c, json_key_at(c->args, i), names);
    }
    return true;
}

static bool bind_slices(shifttool_call_t *c) {
    const club_env_t *env = &c->ctx->env;
    if (env->call == NULL) return false;
    c->staff = club_slice(env, SHIFTS_SLICE);
    c->cal = club_slice(env, CLUB_SLICE_CALENDAR);
    c->people = club_slice(env, CLUB_SLICE_PEOPLE);
    c->now = env->call->now_utc;
    c->caller = env->call->person;
    return c->staff != NULL && c->cal != NULL && c->people != NULL;
}

bool shifttool_begin(void *ctx, const json_value_t *args, const shifttool_names_t *names, core_buf_t *text,
                     bool *is_error, shifttool_call_t *c) {
    memset(c, 0, sizeof *c);
    c->ctx = ctx;
    c->args = args;
    c->text = text;
    c->is_error = is_error;
    if (text == NULL || is_error == NULL) return false;
    *is_error = false;
    if (ctx == NULL || !bind_slices(c)) return shifttool_fail(c, k_unavailable);
    return args_known(c, names);
}

bool shifttool_read_date(const shifttool_call_t *c, const char *name, int32_t *night) {
    const json_value_t *value = shifttool_arg(c, name);
    core_str_t date;
    if (value == NULL) return true;
    if (json_get_str(value, &date) && eutime_day_from_text(date, night)) return true;
    *c->is_error = true;
    shifttool_put(c->text, name);
    shifttool_line(c, " must be a date YYYY-MM-DD");
    return false;
}

bool shifttool_read_offset(const shifttool_call_t *c, size_t *offset) {
    const json_value_t *value = shifttool_arg(c, "offset");
    uint64_t n = 0;
    *offset = 0;
    if (value == NULL) return true;
    if (!json_get_u64(value, &n)) return shifttool_fail(c, "offset must be an integer, 0 or more");
    *offset = n > UINT32_MAX ? UINT32_MAX : (size_t)n;
    return true;
}

bool shifttool_read_event_id(const shifttool_call_t *c, shifts_event_t *ev) {
    const json_value_t *value = shifttool_arg(c, "event_id");
    core_str_t uuid;
    uint8_t id[CLUB_ID_BYTES];
    if (!json_get_str(value, &uuid) || !club_id_from_uuid_text(id, uuid.ptr, uuid.len)) {
        return shifttool_fail(c, "event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33");
    }
    if (shifts_event(c->staff, c->cal, id, ev)) return true;
    return shifttool_fail(c, "event_id: no such event in the calendar or in the shifts");
}

static bool several_on_night(shifttool_call_t *c, size_t n, int32_t night) {
    size_t i;
    *c->is_error = true;
    core_buf_put_u64(c->text, n);
    shifttool_put(c->text, " events on ");
    shifttool_put_day(c->text, night);
    shifttool_put(c->text, "; give event_id: ");
    for (i = 0; i < n && i < SHIFTTOOL_EVENTS_CAP; i++) {
        if (i > 0) shifttool_put(c->text, "; ");
        shifttool_put_uuid(c->text, c->ctx->events[i].id);
        core_buf_put_char(c->text, ' ');
        shifttool_put_ename(c, &c->ctx->events[i]);
    }
    core_buf_put_char(c->text, '\n');
    return false;
}

bool shifttool_event_on_night(shifttool_call_t *c, int32_t night, shifts_event_t *ev) {
    int64_t from = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
    int64_t to = eutime_night_start_utc(night + 1, CLUB_UTC_OFFSET_S);
    size_t n = shifts_events_between(c->staff, c->cal, from, to, c->ctx->events, SHIFTTOOL_EVENTS_CAP);
    if (n == 1) {
        *ev = c->ctx->events[0];
        return true;
    }
    if (n > 1) return several_on_night(c, n, night);
    *c->is_error = true;
    shifttool_put(c->text, "no event on ");
    shifttool_put_day(c->text, night);
    core_buf_put_char(c->text, '\n');
    return false;
}

bool shifttool_read_event(shifttool_call_t *c, shifts_event_t *ev) {
    bool by_id = shifttool_given(c, "event_id"), by_date = shifttool_given(c, "date");
    int32_t night = 0;
    if (by_id && by_date) return shifttool_fail(c, "give event_id or date, not both");
    if (by_id) return shifttool_read_event_id(c, ev);
    if (!by_date) return shifttool_fail(c, "give event_id or date");
    return shifttool_read_date(c, "date", &night) && shifttool_event_on_night(c, night, ev);
}

bool shifttool_read_series(const shifttool_call_t *c, uint8_t series[CLUB_ID_BYTES]) {
    core_str_t uuid;
    if (json_get_str(shifttool_arg(c, "series_id"), &uuid) && club_id_from_uuid_text(series, uuid.ptr, uuid.len))
        return true;
    return shifttool_fail(c, "series_id must be a UUID");
}

bool shifttool_text_ok(core_str_t text) {
    size_t i;
    for (i = 0; i < text.len; i++) {
        unsigned char byte = (unsigned char)text.ptr[i];
        if (byte < 0x20u || byte == 0x7Fu) return false;
    }
    return true;
}
