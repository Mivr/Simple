#include <string.h>

#include "systems/venue/shared/venue_calendar/src/venue_calendar_glue.h"
#include "systems/venue/shared/venue_calendar/src/venue_calendar_part.h"

static bool brand_fits(const calendar_brand_set *event, ev_bytes tail) {
    uint32_t bytes = (uint32_t)event->name_bytes + event->url_bytes;
    if (event->brand < 1 || event->brand > VENUE_CALENDAR_BRANDS_CAP) return false;
    if (event->name_bytes > VENUE_CALENDAR_BRAND_NAME || event->url_bytes > VENUE_CALENDAR_BRAND_URL) return false;
    return bytes <= tail.len;
}

void venue_calendar_calendar_on_brand_set(venue_calendar_calendar *state, const ev_head *head,
                                          const calendar_brand_set *event, ev_bytes tail) {
    venue_calendar_brand *brand;
    (void)head;
    if (!brand_fits(event, tail)) {
        venue_calendar_count_unapplied(state);
        return;
    }
    brand = &state->brands[event->brand - 1u];
    memset(brand, 0, sizeof *brand);
    brand->brand = event->brand;
    venue_calendar_copy_text(brand->name, sizeof brand->name, tail.bytes, event->name_bytes);
    venue_calendar_copy_text(brand->url_base, sizeof brand->url_base, tail.bytes + event->name_bytes, event->url_bytes);
}

static venue_calendar_series_entry *series_or_free(venue_calendar_calendar *state, const uint8_t *identity) {
    uint32_t index = venue_calendar_find_series(state, identity);
    if (index != VENUE_CALENDAR_SERIES_NOT_FOUND) return &state->series[index];
    for (index = 0; index < VENUE_CALENDAR_SERIES_CAP; index++) {
        if (!venue_calendar_id_is_zero(state->series[index].series_id)) continue;
        if (state->series_count < UINT32_MAX) state->series_count++;
        return &state->series[index];
    }
    return NULL;
}

void venue_calendar_calendar_on_series_set(venue_calendar_calendar *state, const ev_head *head,
                                           const calendar_put_series *event, ev_bytes tail) {
    venue_calendar_series_entry *entry = NULL;
    bool holds = !venue_calendar_id_is_zero(event->series_id);
    (void)head;
    if (holds && venue_calendar_text_fits(event->name_bytes, VENUE_CALENDAR_TEXT, tail)) {
        entry = series_or_free(state, event->series_id);
    }
    if (entry == NULL) {
        venue_calendar_count_unapplied(state);
        return;
    }
    memset(entry, 0, sizeof *entry);
    memcpy(entry->series_id, event->series_id, sizeof entry->series_id);
    venue_calendar_copy_text(entry->name, sizeof entry->name, tail.bytes, event->name_bytes);
}

void venue_calendar_calendar_on_series_removed(venue_calendar_calendar *state, const ev_head *head,
                                               const calendar_drop_series *event) {
    uint32_t index = venue_calendar_find_series(state, event->series_id);
    (void)head;
    if (index == VENUE_CALENDAR_SERIES_NOT_FOUND) return;
    memset(&state->series[index], 0, sizeof state->series[index]);
    if (state->series_count > 0) state->series_count--;
}
