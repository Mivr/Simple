#include "tools/dump/old/src/dump_old_staff.h"

static void print_positions(dump_old_writer *writer, const shifts_slice_t *slice) {
    for (uint8_t number = 1; number <= SHIFTS_POSITIONS_CAP; number++) {
        const shifts_position_t *position = shifts_position(slice, number);
        if (position == NULL) continue;
        dump_old_begin(writer, "shifts.position");
        dump_old_unsigned(writer, "number", position->id);
        dump_old_signed(writer, "pay_cents", position->pay_cents);
        dump_old_text(writer, "name", position->name, sizeof position->name);
        dump_old_end(writer);
    }
}

static const shifts_series_t *next_series(const shifts_slice_t *slice, const uint8_t *previous) {
    const shifts_series_t *best = NULL;
    for (size_t index = 0; index < SHIFTS_SERIES_CAP; index++) {
        const shifts_series_t *entry = &slice->series[index];
        if (entry->n_lines != 0 && dump_old_id_follows(entry->series, previous, best == NULL ? NULL : best->series)) {
            best = entry;
        }
    }
    return best;
}

static void print_lines(dump_old_writer *writer, const shifts_series_t *series) {
    for (size_t index = 0; index < series->n_lines && index < SHIFTS_LINES_CAP; index++) {
        const shifts_line_t *line = &series->line[index];
        dump_old_begin(writer, "shifts.line");
        dump_old_hex(writer, "series", series->series, DUMP_OLD_STAFF_ID_BYTES);
        dump_old_unsigned(writer, "index", index);
        dump_old_unsigned(writer, "position", line->position);
        dump_old_unsigned(writer, "count", line->count);
        dump_old_signed(writer, "start_offset", line->start_offset);
        dump_old_signed(writer, "end_offset", line->end_offset);
        dump_old_end(writer);
    }
}

static void print_defaults(dump_old_writer *writer, const shifts_slice_t *slice) {
    const shifts_series_t *series = next_series(slice, NULL);
    while (series != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        dump_old_begin(writer, "shifts.defaults");
        dump_old_hex(writer, "series", series->series, DUMP_OLD_STAFF_ID_BYTES);
        dump_old_signed(writer, "since", series->since_utc);
        dump_old_unsigned(writer, "lines", series->n_lines);
        dump_old_unsigned(writer, "heads", series->n_heads);
        dump_old_end(writer);
        print_lines(writer, series);
        series = next_series(slice, series->series);
    }
}

void dump_old_shifts(dump_old_writer *writer) {
    const shifts_slice_t *slice = dump_old_slice(writer, SHIFTS_SLICE, sizeof(shifts_slice_t));
    if (slice == NULL) return;
    print_positions(writer, slice);
    print_defaults(writer, slice);
    dump_old_shifts_roster(writer, slice);
    dump_old_begin(writer, "shifts.counts");
    dump_old_unsigned(writer, "events", slice->n_events);
    dump_old_unsigned(writer, "series", slice->n_series);
    dump_old_unsigned(writer, "notes", slice->n_notes);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_unsigned(writer, "unapplied", slice->n_unapplied);
    dump_old_end(writer);
}
