#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_request/src/viva_request_part.h"

enum {
    DAY_BYTES = 10,
    HOUR_AT = 11,
    MINUTE_AT = 14,
    SECOND_AT = 17,
    SIGN_AT = 19,
    OFFSET_HOUR_AT = 20,
    OFFSET_MINUTE_AT = 23,
    SECONDS_PER_DAY = 86400,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_MINUTE = 60,
    MINUTES_PER_HOUR = 60,
    DECIMAL = 10
};

static void put_two(char *out, int64_t value) {
    out[0] = (char)('0' + value / DECIMAL);
    out[1] = (char)('0' + value % DECIMAL);
}

size_t viva_request_local_text(int64_t utc, char out[VIVA_REQUEST_LOCAL_TEXT_BYTES]) {
    int32_t day;
    int64_t second;
    if (out == NULL || utc <= 0 || utc >= VIVA_REQUEST_UTC_MAX) return 0;
    day = eutime_local_day(utc, VIVA_REQUEST_UTC_OFFSET_S);
    second = utc + eutime_offset_s(utc, VIVA_REQUEST_UTC_OFFSET_S) - (int64_t)day * SECONDS_PER_DAY;
    if (second < 0 || second >= SECONDS_PER_DAY) return 0;
    if (eutime_day_to_text(day, out, VIVA_REQUEST_LOCAL_TEXT_BYTES) != DAY_BYTES) return 0;
    out[DAY_BYTES] = 'T';
    put_two(out + HOUR_AT, second / SECONDS_PER_HOUR);
    out[HOUR_AT + 2] = ':';
    put_two(out + MINUTE_AT, second / SECONDS_PER_MINUTE % MINUTES_PER_HOUR);
    out[MINUTE_AT + 2] = ':';
    put_two(out + SECOND_AT, second % SECONDS_PER_MINUTE);
    return VIVA_REQUEST_LOCAL_TEXT_BYTES;
}

size_t viva_request_offset_text(int64_t utc, char out[VIVA_REQUEST_OFFSET_TEXT_BYTES]) {
    int32_t offset;
    if (out == NULL || viva_request_local_text(utc, out) != VIVA_REQUEST_LOCAL_TEXT_BYTES) return 0;
    offset = eutime_offset_s(utc, VIVA_REQUEST_UTC_OFFSET_S);
    if (offset < 0 || offset >= SECONDS_PER_DAY) return 0;
    out[SIGN_AT] = '+';
    put_two(out + OFFSET_HOUR_AT, offset / SECONDS_PER_HOUR);
    out[OFFSET_HOUR_AT + 2] = ':';
    put_two(out + OFFSET_MINUTE_AT, offset / SECONDS_PER_MINUTE % MINUTES_PER_HOUR);
    return VIVA_REQUEST_OFFSET_TEXT_BYTES;
}
