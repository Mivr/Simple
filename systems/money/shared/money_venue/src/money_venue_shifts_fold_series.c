#include <stdbool.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static void clear_series(money_venue_roster *state, const uint8_t series[MONEY_VENUE_ID_BYTES]) {
    uint32_t index = money_venue_shifts_series_at(state, series);
    if (index == MONEY_VENUE_NOT_FOUND) return;
    memset(&state->series[index], 0, sizeof state->series[index]);
    money_venue_shifts_count_down(&state->n_series);
}

static uint32_t series_slot(money_venue_roster *state, const staff_defaults *event, int64_t since_utc) {
    uint32_t index = money_venue_shifts_series_at(state, event->series);
    if (index != MONEY_VENUE_NOT_FOUND) return index;
    index = money_venue_shifts_free_series(state);
    if (index == MONEY_VENUE_NOT_FOUND) return index;
    memset(&state->series[index], 0, sizeof state->series[index]);
    state->series[index].since_utc = since_utc;
    money_venue_shifts_count_up(&state->n_series);
    return index;
}

static unsigned heads_of(const money_venue_line *lines, unsigned count) {
    unsigned heads = 0;
    for (unsigned index = 0; index < count; index++) heads += lines[index].count;
    return heads;
}

static void write_series(money_venue_defaults *held, const staff_defaults *event, const money_venue_line *lines, unsigned heads) {
    int64_t since = held->since_utc;
    memset(held, 0, sizeof *held);
    memcpy(held->series, event->series, MONEY_VENUE_ID_BYTES);
    held->since_utc = since;
    held->n_lines = (uint8_t)event->line_count;
    held->n_heads = (uint8_t)heads;
    memcpy(held->line, lines, sizeof lines[0] * event->line_count);
}

static bool tail_holds_lines(const staff_defaults *event, ev_bytes tail) {
    return event->line_count <= MONEY_VENUE_LINES_CAP && (uint64_t)event->line_count * sizeof(money_venue_line) <= tail.len;
}

static uint32_t slot_for(money_venue_roster *state, const ev_head *head, const staff_defaults *event, unsigned heads) {
    if (heads == 0 || heads > MONEY_VENUE_DEFAULT_SHIFTS_CAP) return MONEY_VENUE_NOT_FOUND;
    return series_slot(state, event, money_venue_shifts_seconds_of(head->time_us));
}

static bool apply_lines(money_venue_roster *state, const ev_head *head, const staff_defaults *event, ev_bytes tail) {
    money_venue_line lines[MONEY_VENUE_LINES_CAP];
    unsigned heads;
    uint32_t index;
    if (!tail_holds_lines(event, tail)) return false;
    memcpy(lines, tail.bytes, sizeof lines[0] * event->line_count);
    heads = heads_of(lines, event->line_count);
    index = slot_for(state, head, event, heads);
    if (index == MONEY_VENUE_NOT_FOUND) return false;
    write_series(&state->series[index], event, lines, heads);
    return true;
}

void money_venue_apply_defaults_set(money_venue_roster *state, const ev_head *head, const staff_defaults *event,
                                   ev_bytes tail) {
    if (event->line_count == 0) {
        clear_series(state, event->series);
        return;
    }
    if (!apply_lines(state, head, event, tail)) money_venue_shifts_count_up(&state->n_unapplied);
}
