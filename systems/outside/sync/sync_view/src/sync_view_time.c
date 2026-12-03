#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/sync/sync_view/src/sync_view_glue.h"

enum {
    SYNC_VIEW_LAST_DAY = 84005,
    SYNC_VIEW_DAY_SECONDS = 86400,
    SYNC_VIEW_HOUR_SECONDS = 3600,
    SYNC_VIEW_MINUTE_SECONDS = 60,
    SYNC_VIEW_TIME_BYTES = EUTIME_DAY_TEXT_BYTES + 6
};

static const int64_t sync_view_last_shown =
    (int64_t)SYNC_VIEW_LAST_DAY * SYNC_VIEW_DAY_SECONDS + SYNC_VIEW_DAY_SECONDS - 1 - SYNC_VIEW_UTC_OFFSET_S;

static int64_t sync_view_shown(int64_t utc) {
    if (utc < 0) return 0;
    return utc > sync_view_last_shown ? sync_view_last_shown : utc;
}

static void sync_view_two_digits(char *place, int64_t value) {
    place[0] = (char)('0' + value / 10);
    place[1] = (char)('0' + value % 10);
}

void sync_view_put_time(rows *builder, int64_t utc) {
    char shown[SYNC_VIEW_TIME_BYTES];
    int64_t seconds = sync_view_shown(utc);
    int32_t day = eutime_local_day(seconds, SYNC_VIEW_UTC_OFFSET_S);
    int64_t second = seconds + eutime_offset_s(seconds, SYNC_VIEW_UTC_OFFSET_S) - (int64_t)day * SYNC_VIEW_DAY_SECONDS;
    size_t length = eutime_day_to_text(day, shown, EUTIME_DAY_TEXT_BYTES);
    shown[length] = ' ';
    sync_view_two_digits(shown + length + 1, second / SYNC_VIEW_HOUR_SECONDS);
    shown[length + 3] = ':';
    sync_view_two_digits(shown + length + 4, second / SYNC_VIEW_MINUTE_SECONDS % SYNC_VIEW_MINUTE_SECONDS);
    rows_text(builder, SYNC_VIEW_KEY_TIME, (core_str_t){shown, length + 6});
}
