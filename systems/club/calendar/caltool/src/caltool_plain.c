#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/calendar/caltool/src/caltool_impl.h"

enum { SECONDS_PER_DAY = 86400, SECONDS_PER_MINUTE = 60, MINUTES_PER_HOUR = 60 };

static const int64_t last_local_second = (int64_t)(CALTOOL_LAST_DAY + 1) * SECONDS_PER_DAY - 1;
static const char no_name[] = "(no name)";
static const char message_unavailable[] = "the calendar is not available";
static const char message_invalid_text[] = "the calendar holds text that is not valid UTF-8";

typedef struct {
    int32_t day;
    int32_t minute;
} local_time_t;

bool caltool_tool_error(core_buf_t *text, bool *is_error, const char *message) {
    core_buf_put_str(text, core_str_from_cstr(message));
    *is_error = true;
    return !core_buf_overflow(text);
}

bool caltool_tool_finish(core_buf_t *text, bool *is_error, size_t start, caltool_write_t rc) {
    if (rc == CALTOOL_WRITE_OVERFLOW || core_buf_overflow(text)) return false;
    if (rc == CALTOOL_WRITE_INVALID_UTF8) {
        core_buf_truncate(text, start);
        return caltool_tool_error(text, is_error, message_invalid_text);
    }
    return true;
}

bool caltool_tool_unavailable(core_buf_t *text, bool *is_error) {
    return caltool_tool_error(text, is_error, message_unavailable);
}

static bool is_control(unsigned char c) {
    return c < 0x20u || c == 0x7Fu;
}

bool caltool_put_plain(core_buf_t *b, core_str_t text) {
    const unsigned char *p = (const unsigned char *)text.ptr;
    size_t at = 0;
    if (text.len == 0) {
        core_buf_put_str(b, (core_str_t){no_name, sizeof no_name - 1u});
        return true;
    }
    while (at < text.len) {
        size_t n = json_utf8_seq_len(p + at, text.len - at);
        if (n == 0) return false;
        if (n == 1 && is_control(p[at])) {
            core_buf_put_char(b, ' ');
        } else {
            core_buf_put(b, p + at, n);
        }
        at += n;
    }
    return true;
}

void caltool_put_day(core_buf_t *b, int32_t day) {
    char out[EUTIME_DAY_TEXT_BYTES];
    int32_t shown = day < 0 ? 0 : (day > CALTOOL_LAST_DAY ? CALTOOL_LAST_DAY : day);
    size_t n = eutime_day_to_text(shown, out, sizeof out);
    core_buf_put(b, out, n);
}

static local_time_t local_time(int64_t utc) {
    int64_t t = utc < 0 ? 0 : (utc > last_local_second ? last_local_second : utc);
    int64_t local = t + eutime_offset_s(t, CLUB_UTC_OFFSET_S);
    local_time_t r;
    if (local > last_local_second) local = last_local_second;
    r.day = (int32_t)(local / SECONDS_PER_DAY);
    r.minute = (int32_t)(local % SECONDS_PER_DAY / SECONDS_PER_MINUTE);
    return r;
}

static void put_two_digits(core_buf_t *b, int32_t n) {
    core_buf_put_char(b, (char)('0' + n / 10));
    core_buf_put_char(b, (char)('0' + n % 10));
}

static void put_clock(core_buf_t *b, int32_t minute) {
    put_two_digits(b, minute / MINUTES_PER_HOUR);
    core_buf_put_char(b, ':');
    put_two_digits(b, minute % MINUTES_PER_HOUR);
}

void caltool_put_span(core_buf_t *b, int64_t start_utc, int64_t end_utc) {
    local_time_t start = local_time(start_utc);
    local_time_t end = local_time(end_utc);
    put_clock(b, start.minute);
    core_buf_put_char(b, '-');
    if (end.day != start.day && end.day != start.day + 1) {
        caltool_put_day(b, end.day);
        core_buf_put_char(b, ' ');
    }
    put_clock(b, end.minute);
}

void caltool_put_id(core_buf_t *b, const uint8_t id[CLUB_ID_BYTES]) {
    char out[CALTOOL_UUID_TEXT + 1];
    size_t n = club_id_to_uuid_text(id, out, sizeof out);
    core_buf_put(b, out, n);
}

void caltool_put_count(core_buf_t *b, uint64_t n, const char *one, const char *many) {
    core_buf_put_u64(b, n);
    core_buf_put_char(b, ' ');
    core_buf_put_str(b, core_str_from_cstr(n == 1 ? one : many));
}

const caltool_bound_t *caltool_ready(const void *ctx) {
    const caltool_bound_t *b = ctx;
    if (b == NULL || b->cal == NULL || b->call == NULL) return NULL;
    return b;
}
