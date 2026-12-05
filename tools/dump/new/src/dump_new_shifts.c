#include "tools/dump/new/src/dump_new_staff.h"

static void print_positions(dump_new_writer *writer, const shifts_roster *roster) {
    for (uint8_t number = 1; number <= SHIFTS_POSITIONS_CAP; number++) {
        const shifts_position *position = shifts_position_of(roster, number);
        if (position == NULL) continue;
        dump_new_begin(writer, "shifts.position");
        dump_new_unsigned(writer, "number", position->number);
        dump_new_signed(writer, "pay_cents", position->pay_cents);
        dump_new_text(writer, "name", position->name, sizeof position->name);
        dump_new_end(writer);
    }
}

static const shifts_series *next_series(const shifts_roster *roster, const uint8_t *previous) {
    const shifts_series *best = NULL;
    for (size_t index = 0; index < SHIFTS_SERIES_CAP; index++) {
        const shifts_series *entry = &roster->series[index];
        if (entry->n_lines != 0 && dump_new_id_follows(entry->series, previous, best == NULL ? NULL : best->series)) best = entry;
    }
    return best;
}

static void print_lines(dump_new_writer *writer, const shifts_series *series) {
    for (size_t index = 0; index < series->n_lines && index < SHIFTS_LINES_CAP; index++) {
        const shifts_line *line = &series->line[index];
        dump_new_begin(writer, "shifts.line");
        dump_new_hex(writer, "series", series->series, DUMP_NEW_STAFF_ID_BYTES);
        dump_new_unsigned(writer, "index", index);
        dump_new_unsigned(writer, "position", line->position);
        dump_new_unsigned(writer, "count", line->count);
        dump_new_signed(writer, "start_offset", line->start_offset);
        dump_new_signed(writer, "end_offset", line->end_offset);
        dump_new_end(writer);
    }
}

static void print_defaults(dump_new_writer *writer, const shifts_roster *roster) {
    const shifts_series *series = next_series(roster, NULL);
    while (series != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        dump_new_begin(writer, "shifts.defaults");
        dump_new_hex(writer, "series", series->series, DUMP_NEW_STAFF_ID_BYTES);
        dump_new_signed(writer, "since", series->since_utc);
        dump_new_unsigned(writer, "lines", series->n_lines);
        dump_new_unsigned(writer, "heads", series->n_heads);
        dump_new_end(writer);
        print_lines(writer, series);
        series = next_series(roster, series->series);
    }
}

void dump_new_shifts(dump_new_writer *writer) {
    const shifts_roster *roster = dump_new_state_of(writer, "staff.roster", sizeof(shifts_roster));
    if (roster == NULL) return;
    print_positions(writer, roster);
    print_defaults(writer, roster);
    dump_new_roster(writer, roster);
    dump_new_begin(writer, "shifts.counts");
    dump_new_unsigned(writer, "events", roster->n_events);
    dump_new_unsigned(writer, "series", roster->n_series);
    dump_new_unsigned(writer, "notes", roster->n_notes);
    dump_new_unsigned(writer, "rejected", roster->n_rejected);
    dump_new_unsigned(writer, "unapplied", roster->n_unapplied);
    dump_new_end(writer);
}
