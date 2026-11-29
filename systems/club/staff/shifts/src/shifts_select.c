#include "systems/club/staff/shifts/shifts.h"

const shifts_position_t *shifts_position(const shifts_slice_t *s, uint8_t id) {
    (void)s;
    (void)id;
    return NULL;
}

uint8_t shifts_position_by_name(const shifts_slice_t *s, core_str_t name) {
    (void)s;
    (void)name;
    return 0;
}

const shifts_series_t *shifts_defaults(const shifts_slice_t *s, const uint8_t series[CLUB_ID_BYTES]) {
    (void)s;
    (void)series;
    return NULL;
}

size_t shifts_default_series(const shifts_slice_t *s, const shifts_series_t **out, size_t cap) {
    (void)s;
    (void)out;
    (void)cap;
    return 0;
}

bool shifts_store_full(const shifts_slice_t *s) {
    (void)s;
    return false;
}

core_str_t shifts_note(const shifts_slice_t *s, const uint8_t event[CLUB_ID_BYTES], uint8_t position, uint8_t slot) {
    core_str_t none = {NULL, 0};
    (void)s;
    (void)event;
    (void)position;
    (void)slot;
    return none;
}
