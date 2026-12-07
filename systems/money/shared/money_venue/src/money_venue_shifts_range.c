#include <stdbool.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

typedef struct range_state {
    const money_venue_venue *state;
    money_venue_span span;
    money_venue_shifts_event *out;
    size_t cap;
    size_t count;
    size_t considered;
} range_state;

static bool event_before(const money_venue_shifts_event *left, const money_venue_shifts_event *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    return memcmp(left->identity, right->identity, MONEY_VENUE_ID_BYTES) < 0;
}

static void insert_event(range_state *range, const money_venue_shifts_event *added) {
    size_t place = range->count < range->cap ? range->count : range->cap;
    if (added->start_utc < range->span.from_utc || added->start_utc >= range->span.to_utc) return;
    while (place > 0 && event_before(added, &range->out[place - 1u])) {
        if (place < range->cap) range->out[place] = range->out[place - 1u];
        place--;
    }
    if (place < range->cap) range->out[place] = *added;
    range->count++;
}

static bool take_calendar_event(void *context, const money_venue_event *entry) {
    range_state *range = context;
    money_venue_shifts_event event;
    if (range->considered >= MONEY_VENUE_RANGE_CAP) return false;
    range->considered++;
    if (money_venue_shifts_event_of(range->state, entry->core.event_id, &event)) insert_event(range, &event);
    return true;
}

static void take_started_left(range_state *range) {
    for (uint32_t index = 0; index < MONEY_VENUE_ROSTER_EVENTS_CAP; index++) {
        const money_venue_held *entry = &range->state->roster.event[index];
        money_venue_shifts_event event;
        if (entry->state != MONEY_VENUE_ENTRY_FROZEN) continue;
        if (money_venue_shifts_known_event(money_venue_event_of(range->state, entry->identity))) continue;
        if (money_venue_shifts_event_of(range->state, entry->identity, &event)) insert_event(range, &event);
    }
}

size_t money_venue_shifts_events_between(const money_venue_venue *state, const money_venue_span *span,
                                         money_venue_shifts_event *out, size_t cap) {
    range_state range;
    if (state == NULL || span == NULL) return 0;
    if ((out == NULL && cap != 0) || span->from_utc >= span->to_utc) return 0;
    memset(&range, 0, sizeof range);
    range.state = state;
    range.span = *span;
    range.out = out;
    range.cap = cap;
    money_venue_shifts_scan(&state->calendar, span, take_calendar_event, &range);
    take_started_left(&range);
    return range.count;
}
