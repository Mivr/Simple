#include <string.h>

#include "systems/outside/shared/outside_venue/src/outside_venue_part.h"

const outside_venue_series *outside_venue_series_of(const outside_venue_venue *state, const uint8_t series[16]) {
    uint32_t index;
    if (state == NULL || series == NULL) return NULL;
    index = outside_venue_find_series(&state->calendar, series);
    return index == OUTSIDE_VENUE_NOT_FOUND ? NULL : &state->calendar.series[index];
}

const outside_venue_series *outside_venue_series_at(const outside_venue_venue *state, size_t index) {
    if (state == NULL || index >= OUTSIDE_VENUE_SERIES_CAP) return NULL;
    return outside_venue_id_is_zero(state->calendar.series[index].series_id) ? NULL : &state->calendar.series[index];
}

static bool comes_before(const outside_venue_series *left, const outside_venue_series *right) {
    int by_name = memcmp(left->name, right->name, sizeof left->name);
    if (by_name != 0) return by_name < 0;
    return memcmp(left->series_id, right->series_id, sizeof left->series_id) < 0;
}

static size_t insert_by_name(const outside_venue_series *entry, const outside_venue_series **out, size_t count,
                             size_t cap) {
    size_t place;
    if (count == cap && !comes_before(entry, out[count - 1u])) return count;
    place = count < cap ? count++ : count - 1u;
    while (place > 0 && comes_before(entry, out[place - 1u])) {
        out[place] = out[place - 1u];
        place--;
    }
    out[place] = entry;
    return count;
}

size_t outside_venue_series_list(const outside_venue_venue *state, const outside_venue_series **out, size_t cap) {
    size_t count = 0;
    if (state == NULL || out == NULL || cap == 0) return 0;
    for (size_t index = 0; index < OUTSIDE_VENUE_SERIES_CAP; index++) {
        const outside_venue_series *entry = &state->calendar.series[index];
        if (!outside_venue_id_is_zero(entry->series_id)) count = insert_by_name(entry, out, count, cap);
    }
    return count;
}
