#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/front/notify/notify_view/src/notify_view_glue.h"

enum { NOTIFY_VIEW_MINUTE_S = 60, NOTIFY_VIEW_HOUR_S = 3600, NOTIFY_VIEW_DAY_S = 86400, NOTIFY_VIEW_DECIMAL = 10 };

static int32_t notify_view_shown_day(int64_t day) {
    if (day < 0) return 0;
    return day > NOTIFY_VIEW_LAST_SHOWN_DAY ? NOTIFY_VIEW_LAST_SHOWN_DAY : (int32_t)day;
}

void notify_view_put_date(rows *builder, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(notify_view_shown_day(day), shown, sizeof shown);
    rows_text(builder, NOTIFY_VIEW_KEY_DATE, (core_str_t){shown, written});
}

static void notify_view_two_digits(char *out, int64_t value) {
    out[0] = (char)('0' + value / NOTIFY_VIEW_DECIMAL % NOTIFY_VIEW_DECIMAL);
    out[1] = (char)('0' + value % NOTIFY_VIEW_DECIMAL);
}

static int64_t notify_view_clamped_utc(int64_t utc) {
    int64_t last = (int64_t)NOTIFY_VIEW_LAST_SHOWN_DAY * NOTIFY_VIEW_DAY_S;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

void notify_view_put_time(rows *builder, int64_t utc) {
    char shown[NOTIFY_VIEW_TIME_BYTES];
    int64_t moment = notify_view_clamped_utc(utc);
    int32_t day = eutime_local_day(moment, ALERTS_UTC_OFFSET_S);
    int64_t second = moment + eutime_offset_s(moment, ALERTS_UTC_OFFSET_S) - (int64_t)day * NOTIFY_VIEW_DAY_S;
    size_t length = eutime_day_to_text(notify_view_shown_day(day), shown, sizeof shown);
    shown[length++] = ' ';
    notify_view_two_digits(shown + length, second / NOTIFY_VIEW_HOUR_S);
    shown[length + 2] = ':';
    notify_view_two_digits(shown + length + 3, second % NOTIFY_VIEW_HOUR_S / NOTIFY_VIEW_MINUTE_S);
    rows_text(builder, NOTIFY_VIEW_KEY_TIME, (core_str_t){shown, length + 5});
}

void notify_view_put_cents(rows *builder, int64_t cents) {
    rows_cents(builder, NOTIFY_VIEW_KEY_AMOUNT, cents);
    rows_literal(builder, " EUR");
}

void notify_view_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, NOTIFY_VIEW_KEY_COUNT, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? one : many);
}

void notify_view_put_person(rows *builder, const front_people_people *people, uint32_t person) {
    core_str_t name = front_people_name(people, person);
    if (name.len > 0) {
        rows_text(builder, NOTIFY_VIEW_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, NOTIFY_VIEW_KEY_PERSON, person);
}
