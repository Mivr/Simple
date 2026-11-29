#include "systems/club/calendar/cal/cal.h"

const cal_entry_t *cal_event(const cal_slice_t *s, const uint8_t id[16]) {
    (void)s;
    (void)id;
    return NULL;
}

size_t cal_events_between(const cal_slice_t *s, int64_t from_utc, int64_t to_utc, const cal_entry_t **out, size_t cap) {
    (void)s;
    (void)from_utc;
    (void)to_utc;
    (void)out;
    (void)cap;
    return 0;
}

size_t cal_events_on_night(const cal_slice_t *s, int32_t night, const cal_entry_t **out, size_t cap) {
    (void)s;
    (void)night;
    (void)out;
    (void)cap;
    return 0;
}

int32_t cal_event_night(const cal_entry_t *e) {
    (void)e;
    return INT32_MIN;
}

bool cal_event_series(const cal_slice_t *s, const uint8_t id[16], uint8_t series[16]) {
    (void)s;
    (void)id;
    (void)series;
    return false;
}

core_str_t cal_series_name(const cal_slice_t *s, const uint8_t series[16]) {
    core_str_t none = {NULL, 0};
    (void)s;
    (void)series;
    return none;
}

const cal_series_t *cal_series(const cal_slice_t *s, const uint8_t series[16]) {
    (void)s;
    (void)series;
    return NULL;
}

size_t cal_series_list(const cal_slice_t *s, const cal_series_t **out, size_t cap) {
    (void)s;
    (void)out;
    (void)cap;
    return 0;
}

size_t cal_series_upcoming(const cal_slice_t *s, const uint8_t series[16], int64_t now_utc) {
    (void)s;
    (void)series;
    (void)now_utc;
    return 0;
}
