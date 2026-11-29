#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/shifttool/src/shifttool_impl.h"

enum { CENTS_PER_EURO = 100, MINUTE_S = 60, HOUR_S = 3600, THURSDAY = 3, WEEK_DAYS = 7, DAY_TEXT_CAP = 11 };

static const char *const k_dow[WEEK_DAYS] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

void shifttool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void shifttool_put_u64(core_buf_t *text, uint64_t value) {
    core_buf_put_u64(text, value);
}

void shifttool_put_i64(core_buf_t *text, int64_t value) {
    if (value < 0) {
        core_buf_put_char(text, '-');
        core_buf_put_u64(text, 0u - (uint64_t)value);
        return;
    }
    core_buf_put_u64(text, (uint64_t)value);
}

void shifttool_put_count(core_buf_t *text, size_t n, const char *one, const char *many) {
    core_buf_put_u64(text, n);
    core_buf_put_char(text, ' ');
    shifttool_put(text, n == 1 ? one : many);
}

static void put_two_digits(core_buf_t *text, uint64_t value) {
    core_buf_put_char(text, (char)('0' + value / 10u % 10u));
    core_buf_put_char(text, (char)('0' + value % 10u));
}

void shifttool_put_money(core_buf_t *text, int32_t cents) {
    if (cents < 0) {
        shifttool_put(text, "no pay");
        return;
    }
    shifttool_put(text, "EUR ");
    core_buf_put_u64(text, (uint64_t)cents / CENTS_PER_EURO);
    core_buf_put_char(text, '.');
    put_two_digits(text, (uint64_t)cents % CENTS_PER_EURO);
}

void shifttool_put_day(core_buf_t *text, int32_t day) {
    char out[DAY_TEXT_CAP];
    size_t n = eutime_day_to_text(day, out, sizeof out);
    core_buf_put(text, out, n);
}

void shifttool_put_dow(core_buf_t *text, int32_t day) {
    int32_t at = (day % WEEK_DAYS + WEEK_DAYS + THURSDAY) % WEEK_DAYS;
    shifttool_put(text, k_dow[at]);
}

void shifttool_put_hm(core_buf_t *text, int64_t utc) {
    int64_t local = utc + eutime_offset_s(utc, CLUB_UTC_OFFSET_S);
    int64_t second = (local % SHIFTTOOL_DAY_S + SHIFTTOOL_DAY_S) % SHIFTTOOL_DAY_S;
    put_two_digits(text, (uint64_t)(second / HOUR_S));
    core_buf_put_char(text, ':');
    put_two_digits(text, (uint64_t)(second % HOUR_S / MINUTE_S));
}

void shifttool_put_minutes(core_buf_t *text, int32_t minutes) {
    if (minutes >= 0) core_buf_put_char(text, '+');
    shifttool_put_i64(text, minutes);
}

void shifttool_put_uuid(core_buf_t *text, const uint8_t id[CLUB_ID_BYTES]) {
    char out[SHIFTTOOL_UUID_CAP];
    size_t n = club_id_to_uuid_text(id, out, sizeof out);
    core_buf_put(text, out, n);
}

static bool continuation(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

void shifttool_put_shown(core_buf_t *text, core_str_t value) {
    size_t n = value.len, i;
    if (n > SHIFTTOOL_ARG_SHOWN) {
        n = SHIFTTOOL_ARG_SHOWN;
        while (n > 0 && continuation(value.ptr[n])) n--;
    }
    for (i = 0; i < n; i++) {
        unsigned char byte = (unsigned char)value.ptr[i];
        core_buf_put_char(text, byte < 0x20u || byte == 0x7Fu ? '?' : (char)byte);
    }
}

void shifttool_put_field(core_buf_t *text, const char *field, size_t cap) {
    size_t n = 0;
    while (n < cap && field[n] != 0) n++;
    core_buf_put(text, field, n);
}

void shifttool_line(const shifttool_call_t *c, const char *line) {
    shifttool_put(c->text, line);
    core_buf_put_char(c->text, '\n');
}

void shifttool_put_who(const shifttool_call_t *c, uint32_t person) {
    core_str_t name = people_name(c->people, person);
    if (person == 0) {
        shifttool_put(c->text, "OPEN");
        return;
    }
    if (name.len != 0) {
        core_buf_put_str(c->text, name);
        core_buf_put_char(c->text, ' ');
        core_buf_put_char(c->text, '(');
    }
    core_buf_put_char(c->text, '#');
    core_buf_put_u64(c->text, person);
    if (name.len != 0) core_buf_put_char(c->text, ')');
}

void shifttool_put_pos(const shifttool_call_t *c, uint8_t position) {
    const shifts_position_t *p = shifts_position(c->staff, position);
    if (p == NULL) {
        shifttool_put(c->text, "position ");
        core_buf_put_u64(c->text, position);
        return;
    }
    shifttool_put_field(c->text, p->name, sizeof p->name);
}

void shifttool_put_key(const shifttool_call_t *c, uint8_t position, uint8_t slot) {
    shifttool_put_pos(c, position);
    core_buf_put_char(c->text, ' ');
    core_buf_put_u64(c->text, slot);
}

void shifttool_put_ename(const shifttool_call_t *c, const shifts_event_t *ev) {
    if (ev->cal == NULL) {
        shifttool_put(c->text, "(removed from the calendar)");
        return;
    }
    if (ev->cal->name[0] == 0) {
        shifttool_put(c->text, "(no name)");
    } else {
        shifttool_put_field(c->text, ev->cal->name, sizeof ev->cal->name);
    }
    if (ev->cal->core.status == SHIFTTOOL_CANCELLED) shifttool_put(c->text, " (cancelled)");
}

void shifttool_put_sname(const shifttool_call_t *c, const uint8_t series[CLUB_ID_BYTES]) {
    core_str_t name = cal_series_name(c->cal, series);
    if (name.len == 0) {
        shifttool_put(c->text, "(no name)");
        return;
    }
    core_buf_put_str(c->text, name);
}

static bool zero_id(const uint8_t id[CLUB_ID_BYTES]) {
    static const uint8_t zero[CLUB_ID_BYTES] = {0};
    return memcmp(id, zero, CLUB_ID_BYTES) == 0;
}

void shifttool_put_series(const shifttool_call_t *c, const uint8_t series[CLUB_ID_BYTES]) {
    if (zero_id(series)) {
        shifttool_put(c->text, "none");
        return;
    }
    shifttool_put_sname(c, series);
    shifttool_put(c->text, " (series ");
    shifttool_put_uuid(c->text, series);
    core_buf_put_char(c->text, ')');
}

void shifttool_put_night(const shifttool_call_t *c, const shifts_event_t *ev) {
    int32_t night = eutime_night(ev->start_utc, CLUB_UTC_OFFSET_S);
    shifttool_put_day(c->text, night);
    core_buf_put_char(c->text, ' ');
    shifttool_put_dow(c->text, night);
}
