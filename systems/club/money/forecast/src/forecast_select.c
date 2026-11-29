#include "systems/club/money/forecast/src/forecast_internal.h"

uint32_t forecast_stored(const forecast_slice_t *s) {
    return s->n_nights < FORECAST_NIGHTS_CAP ? s->n_nights : FORECAST_NIGHTS_CAP;
}

uint32_t forecast_lower_bound(const forecast_slice_t *s, int32_t night) {
    uint32_t low = 0;
    uint32_t high = forecast_stored(s);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (s->nights[middle].night < night) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

const forecast_t *forecast_night(const forecast_slice_t *s, int32_t night) {
    uint32_t at;
    if (s == NULL) return NULL;
    at = forecast_lower_bound(s, night);
    if (at >= forecast_stored(s) || s->nights[at].night != night) return NULL;
    return &s->nights[at];
}

bool forecast_full(const forecast_slice_t *s) {
    return s != NULL && s->n_nights >= FORECAST_NIGHTS_CAP;
}
