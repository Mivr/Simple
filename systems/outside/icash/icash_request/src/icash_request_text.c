#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_request/src/icash_request_part.h"

enum {
    DAY_BYTES = 10,
    HOUR_AT = 11,
    MINUTE_AT = 14,
    SECOND_AT = 17,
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

size_t icash_request_local_text(int64_t utc, char out[ICASH_REQUEST_LOCAL_TEXT_BYTES]) {
    int32_t day;
    int64_t second;
    if (out == NULL || utc <= 0 || utc >= ICASH_REQUEST_UTC_MAX) return 0;
    day = eutime_local_day(utc, ICASH_REQUEST_UTC_OFFSET_S);
    second = utc + eutime_offset_s(utc, ICASH_REQUEST_UTC_OFFSET_S) - (int64_t)day * SECONDS_PER_DAY;
    if (second < 0 || second >= SECONDS_PER_DAY) return 0;
    if (eutime_day_to_text(day, out, ICASH_REQUEST_LOCAL_TEXT_BYTES) != DAY_BYTES) return 0;
    out[DAY_BYTES] = ' ';
    put_two(out + HOUR_AT, second / SECONDS_PER_HOUR);
    out[HOUR_AT + 2] = ':';
    put_two(out + MINUTE_AT, second / SECONDS_PER_MINUTE % MINUTES_PER_HOUR);
    out[MINUTE_AT + 2] = ':';
    put_two(out + SECOND_AT, second % SECONDS_PER_MINUTE);
    return ICASH_REQUEST_LOCAL_TEXT_BYTES;
}
