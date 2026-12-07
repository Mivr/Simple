#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/shared/money_venue/tests/money_venue_model.h"

enum { OFFSET = 7200, ID_BYTES = 16, TEXT = 56 };

static void reject(money_venue_calendar *model) {
    if (model->n_rejected != UINT32_MAX) model->n_rejected += 1;
}

static money_venue_event *find_event(money_venue_calendar *model, const uint8_t *identity) {
    for (unsigned slot = 0; slot < 512; slot++) {
        if (model->events[slot].used && memcmp(model->events[slot].core.event_id, identity, ID_BYTES) == 0) {
            return &model->events[slot];
        }
    }
    return NULL;
}

static money_venue_event *find_or_claim(money_venue_calendar *model, const uint8_t *identity) {
    money_venue_event *found = find_event(model, identity);
    if (found != NULL) return found;
    if (model->n_events >= 512) return NULL;
    for (unsigned slot = 0; slot < 512; slot++) {
        if (model->events[slot].used) continue;
        memset(&model->events[slot], 0, sizeof model->events[slot]);
        memcpy(model->events[slot].core.event_id, identity, ID_BYTES);
        model->events[slot].used = 1;
        model->n_events += 1;
        return &model->events[slot];
    }
    return NULL;
}

static void apply_name(money_venue_calendar *model, bool slug, const unsigned char *payload, uint32_t length) {
    calendar_put_name head;
    money_venue_event *entry;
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

static void apply_event_fact(money_venue_calendar *model, uint16_t kind, const unsigned char *payload) {
    money_venue_event *entry = find_or_claim(model, payload);
    if (entry == NULL) {
        reject(model);
        return;
    }
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_SET) memcpy(&entry->core, payload, sizeof entry->core);
    else memcpy(entry->series, payload + ID_BYTES, ID_BYTES);
}

static void apply_removal(money_venue_calendar *model, const unsigned char *payload) {
    money_venue_event *entry = find_event(model, payload);
    if (entry == NULL) return;
    memset(entry, 0, sizeof *entry);
    if (model->n_events > 0) model->n_events -= 1;
}

void money_venue_model_calendar_apply(money_venue_calendar *model, uint16_t kind, const unsigned char *payload, uint32_t length) {
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_SET || kind == MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET) {
        apply_event_fact(model, kind, payload);
    }
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_NAMED) apply_name(model, false, payload, length);
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED) apply_name(model, true, payload, length);
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_REMOVED) apply_removal(model, payload);
}

size_t money_venue_model_between(const money_venue_calendar *model, int64_t from_utc, int64_t to_utc) {
    size_t count = 0;
    for (unsigned slot = 0; slot < 512 && from_utc < to_utc; slot++) {
        const calendar_event_set *core = &model->events[slot].core;
        int32_t first = eutime_night(core->start_utc, OFFSET);
        int32_t last = core->end_utc > core->start_utc ? eutime_night(core->end_utc - 1, OFFSET) : first;
        if (!model->events[slot].used || core->brand == 0) continue;
        if (eutime_night_start_utc(first, OFFSET) < to_utc && eutime_night_start_utc(last + 1, OFFSET) > from_utc) count++;
    }
    return count;
}
