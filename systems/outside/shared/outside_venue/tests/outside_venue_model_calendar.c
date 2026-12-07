#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_model.h"

enum { OFFSET = 7200, ID_BYTES = 16, TEXT = 56, EVENTS = 512, SERIES = 64 };

static const uint8_t zero_id[ID_BYTES];

static void reject(outside_venue_calendar *model) {
    if (model->n_rejected != UINT32_MAX) model->n_rejected += 1;
}

static outside_venue_event *find_event(outside_venue_calendar *model, const uint8_t *identity) {
    for (unsigned slot = 0; slot < EVENTS; slot++) {
        if (model->events[slot].used && memcmp(model->events[slot].core.event_id, identity, ID_BYTES) == 0) {
            return &model->events[slot];
        }
    }
    return NULL;
}

static outside_venue_event *find_or_claim(outside_venue_calendar *model, const uint8_t *identity) {
    outside_venue_event *found = find_event(model, identity);
    if (found != NULL) return found;
    if (model->n_events >= EVENTS) return NULL;
    for (unsigned slot = 0; slot < EVENTS; slot++) {
        if (model->events[slot].used) continue;
        memset(&model->events[slot], 0, sizeof model->events[slot]);
        memcpy(model->events[slot].core.event_id, identity, ID_BYTES);
        model->events[slot].used = 1;
        model->n_events += 1;
        return &model->events[slot];
    }
    return NULL;
}

static void apply_name(outside_venue_calendar *model, bool slug, const unsigned char *payload, uint32_t length) {
    calendar_put_name head;
    outside_venue_event *entry;
    memcpy(&head, payload, sizeof head);
    if (head.text_bytes > TEXT || head.text_bytes > length - sizeof head) {
        reject(model);
        return;
    }
    entry = find_or_claim(model, head.event_id);
    if (entry == NULL) {
        reject(model);
        return;
    }
    memset(slug ? entry->slug : entry->name, 0, TEXT);
    memcpy(slug ? entry->slug : entry->name, payload + sizeof head, head.text_bytes);
}

static void apply_event_fact(outside_venue_calendar *model, uint16_t kind, const unsigned char *payload) {
    outside_venue_event *entry = find_or_claim(model, payload);
    if (entry == NULL) {
        reject(model);
        return;
    }
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_SET) memcpy(&entry->core, payload, sizeof entry->core);
    else memcpy(entry->series, payload + ID_BYTES, ID_BYTES);
}

static void apply_removal(outside_venue_calendar *model, const unsigned char *payload) {
    outside_venue_event *entry = find_event(model, payload);
    if (entry == NULL) return;
    memset(entry, 0, sizeof *entry);
    if (model->n_events > 0) model->n_events -= 1;
}

static outside_venue_series *find_series(outside_venue_calendar *model, const uint8_t *identity, bool claim) {
    if (memcmp(identity, zero_id, ID_BYTES) == 0) return NULL;
    for (unsigned slot = 0; slot < SERIES; slot++) {
        if (memcmp(model->series[slot].series_id, identity, ID_BYTES) == 0) return &model->series[slot];
    }
    for (unsigned slot = 0; claim && slot < SERIES; slot++) {
        if (memcmp(model->series[slot].series_id, zero_id, ID_BYTES) != 0) continue;
        if (model->n_series != UINT32_MAX) model->n_series += 1;
        return &model->series[slot];
    }
    return NULL;
}

static void apply_series(outside_venue_calendar *model, const unsigned char *payload, uint32_t length) {
    calendar_put_series head;
    outside_venue_series *entry = NULL;
    memcpy(&head, payload, sizeof head);
    if (head.name_bytes <= TEXT && head.name_bytes <= length - sizeof head) entry = find_series(model, head.series_id, true);
    if (entry == NULL) {
        reject(model);
        return;
    }
    memset(entry, 0, sizeof *entry);
    memcpy(entry->series_id, head.series_id, ID_BYTES);
    memcpy(entry->name, payload + sizeof head, head.name_bytes);
}

static void apply_series_removal(outside_venue_calendar *model, const unsigned char *payload) {
    outside_venue_series *entry = find_series(model, payload, false);
    if (entry == NULL) return;
    memset(entry, 0, sizeof *entry);
    if (model->n_series > 0) model->n_series -= 1;
}

void model_calendar_apply(outside_venue_calendar *model, uint16_t kind, const unsigned char *payload, uint32_t length) {
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_SET || kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_SERIES_SET) {
        apply_event_fact(model, kind, payload);
    }
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED) apply_name(model, false, payload, length);
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_SLUGGED) apply_name(model, true, payload, length);
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED) apply_removal(model, payload);
    if (kind == OUTSIDE_FOREIGN_CALENDAR_SERIES_SET) apply_series(model, payload, length);
    if (kind == OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED) apply_series_removal(model, payload);
}

size_t outside_venue_model_between(const outside_venue_calendar *model, int64_t from_utc, int64_t to_utc) {
    size_t count = 0;
    for (unsigned slot = 0; slot < EVENTS && from_utc < to_utc; slot++) {
        const calendar_event_set *core = &model->events[slot].core;
        int32_t first = eutime_night(core->start_utc, OFFSET);
        int32_t last = core->end_utc > core->start_utc ? eutime_night(core->end_utc - 1, OFFSET) : first;
        if (!model->events[slot].used || core->brand == 0) continue;
        if (eutime_night_start_utc(first, OFFSET) < to_utc && eutime_night_start_utc(last + 1, OFFSET) > from_utc) count++;
    }
    return count;
}

size_t outside_venue_model_series_count(const outside_venue_calendar *model) {
    size_t count = 0;
    for (unsigned slot = 0; slot < SERIES; slot++) count += memcmp(model->series[slot].series_id, zero_id, ID_BYTES) != 0;
    return count;
}
