#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/notify_view/src/notify_view_glue.h"

enum { NOTIFY_VIEW_DAY_S = 86400 };

static int64_t notify_view_clamped_utc(int64_t utc) {
    int64_t last = (int64_t)NOTIFY_VIEW_LAST_SHOWN_DAY * NOTIFY_VIEW_DAY_S;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

void notify_view_put_time(rows *builder, int64_t utc) {
    words_put_time(builder, NOTIFY_VIEW_KEY_TIME, notify_view_clamped_utc(utc), ALERTS_UTC_OFFSET_S);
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
