#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/forecast/src/forecast_glue.h"

uint32_t forecast_stored(const forecast_nights *nights) {
    return nights->n_nights < FORECAST_CAP ? nights->n_nights : FORECAST_CAP;
}

uint32_t forecast_lower_bound(const forecast_nights *nights, int32_t night) {
    uint32_t low = 0;
    uint32_t high = forecast_stored(nights);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (nights->record[middle].night < night) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

const forecast_record *forecast_find(const forecast_nights *nights, int32_t night) {
    uint32_t place = forecast_lower_bound(nights, night);
    if (place >= forecast_stored(nights) || nights->record[place].night != night) return NULL;
    return &nights->record[place];
}

bool forecast_full(const forecast_nights *nights) {
    return nights->n_nights >= FORECAST_CAP;
}

static void count_rejected(forecast_nights *nights) {
    if (nights->n_rejected < UINT32_MAX) nights->n_rejected++;
}

static void insert_at(forecast_nights *nights, uint32_t place, const forecast_record *record) {
    uint32_t stored = forecast_stored(nights);
    memmove(&nights->record[place + 1u], &nights->record[place], (size_t)(stored - place) * sizeof nights->record[0]);
    nights->record[place] = *record;
    nights->n_nights = stored + 1u;
}

static void remove_at(forecast_nights *nights, uint32_t place) {
    uint32_t stored = forecast_stored(nights);
    memmove(&nights->record[place], &nights->record[place + 1u], (size_t)(stored - place - 1u) * sizeof nights->record[0]);
    memset(&nights->record[stored - 1u], 0, sizeof nights->record[0]);
    nights->n_nights = stored - 1u;
}

static bool stored_at(const forecast_nights *nights, uint32_t place, int32_t night) {
    return place < forecast_stored(nights) && nights->record[place].night == night;
}

void forecast_nights_on_set(forecast_nights *nights, const ev_head *head, const money_forecast_set *event) {
    forecast_record record;
    uint32_t place = forecast_lower_bound(nights, event->night);
    memset(&record, 0, sizeof record);
    memcpy(&record, event, sizeof *event);
    record.made_utc = forecast_seconds(head);
    if (stored_at(nights, place, event->night)) {
        nights->record[place] = record;
    } else if (forecast_full(nights)) {
        count_rejected(nights);
    } else {
        insert_at(nights, place, &record);
    }
}

void forecast_nights_on_cleared(forecast_nights *nights, const ev_head *head, const money_forecast_cleared *event) {
    uint32_t place = forecast_lower_bound(nights, event->night);
    (void)head;
    if (stored_at(nights, place, event->night)) remove_at(nights, place);
}

void forecast_nights_on_rejected(forecast_nights *nights, const ev_head *head, const money_forecast_rejected *event) {
    (void)head;
    (void)event;
    count_rejected(nights);
}
