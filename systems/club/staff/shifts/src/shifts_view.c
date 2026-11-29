#include "systems/club/staff/shifts/shifts.h"

bool shifts_event(const shifts_slice_t *s, const cal_slice_t *cal, const uint8_t id[CLUB_ID_BYTES], shifts_event_t *out) {
    (void)s;
    (void)cal;
    (void)id;
    (void)out;
    return false;
}

size_t shifts_events_between(const shifts_slice_t *s, const cal_slice_t *cal, int64_t from_utc, int64_t to_utc,
                             shifts_event_t *out, size_t cap) {
    (void)s;
    (void)cal;
    (void)from_utc;
    (void)to_utc;
    (void)out;
    (void)cap;
    return 0;
}

size_t shifts_orphans(const shifts_slice_t *s, const cal_slice_t *cal, shifts_event_t *out, size_t cap) {
    (void)s;
    (void)cal;
    (void)out;
    (void)cap;
    return 0;
}

size_t shifts_view(const shifts_slice_t *s, const shifts_event_t *ev, shifts_shift_t *out, size_t cap) {
    (void)s;
    (void)ev;
    (void)out;
    (void)cap;
    return 0;
}

size_t shifts_of_person(const shifts_slice_t *s, const cal_slice_t *cal, uint32_t person, int64_t from_utc,
                        int64_t to_utc, shifts_person_shift_t *out, size_t cap) {
    (void)s;
    (void)cal;
    (void)person;
    (void)from_utc;
    (void)to_utc;
    (void)out;
    (void)cap;
    return 0;
}
