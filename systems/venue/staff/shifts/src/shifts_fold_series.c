#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

static void clear_series(shifts_roster *state, const uint8_t series[STAFF_ID_BYTES]) {
    uint32_t index = shifts_series_at(state, series);
    if (index == SHIFTS_NOT_FOUND) return;
    memset(&state->series[index], 0, sizeof state->series[index]);
    shifts_count_down(&state->n_series);
}

static uint32_t series_slot(shifts_roster *state, const staff_defaults *event, int64_t since_utc) {
    uint32_t index = shifts_series_at(state, event->series);
    if (index != SHIFTS_NOT_FOUND) return index;
    index = shifts_free_series(state);
    if (index == SHIFTS_NOT_FOUND) return index;
    memset(&state->series[index], 0, sizeof state->series[index]);
    state->series[index].since_utc = since_utc;
    shifts_count_up(&state->n_series);
    return index;
}

static unsigned heads_of(const shifts_line *lines, unsigned count) {
    unsigned heads = 0;
    for (unsigned index = 0; index < count; index++) heads += lines[index].count;
    return heads;
}

static void write_series(shifts_series *held, const staff_defaults *event, const shifts_line *lines, unsigned heads) {
    int64_t since = held->since_utc;
    memset(held, 0, sizeof *held);
    memcpy(held->series, event->series, STAFF_ID_BYTES);
    held->since_utc = since;
    held->n_lines = (uint8_t)event->line_count;
    held->n_heads = (uint8_t)heads;
    memcpy(held->line, lines, sizeof lines[0] * event->line_count);
}

static bool tail_holds_lines(const staff_defaults *event, ev_bytes tail) {
    return event->line_count <= SHIFTS_LINES_CAP && (uint64_t)event->line_count * sizeof(shifts_line) <= tail.len;
}

static uint32_t slot_for(shifts_roster *state, const ev_head *head, const staff_defaults *event, unsigned heads) {
    if (heads == 0 || heads > SHIFTS_DEFAULT_SHIFTS_CAP) return SHIFTS_NOT_FOUND;
    return series_slot(state, event, shifts_seconds_of(head->time_us));
}

static bool apply_lines(shifts_roster *state, const ev_head *head, const staff_defaults *event, ev_bytes tail) {
    shifts_line lines[SHIFTS_LINES_CAP];
    unsigned heads;
    uint32_t index;
    if (!tail_holds_lines(event, tail)) return false;
    memcpy(lines, tail.bytes, sizeof lines[0] * event->line_count);
    heads = heads_of(lines, event->line_count);
    index = slot_for(state, head, event, heads);
    if (index == SHIFTS_NOT_FOUND) return false;
    write_series(&state->series[index], event, lines, heads);
    return true;
}

void shifts_roster_on_defaults_set(shifts_roster *state, const ev_head *head, const staff_defaults *event,
                                   ev_bytes tail) {
    if (event->line_count == 0) {
        clear_series(state, event->series);
        return;
    }
    if (!apply_lines(state, head, event, tail)) shifts_count_up(&state->n_unapplied);
}
