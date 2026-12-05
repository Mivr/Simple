#include <string.h>

#include "tools/dump/old/src/dump_old_staff.h"

enum { ROW_NONE = -1, ROW_SHIFT_BITS = 8 };

bool dump_old_id_follows(const uint8_t *candidate, const uint8_t *previous, const uint8_t *best) {
    if (previous != NULL && memcmp(candidate, previous, DUMP_OLD_STAFF_ID_BYTES) <= 0) return false;
    return best == NULL || memcmp(candidate, best, DUMP_OLD_STAFF_ID_BYTES) < 0;
}

static int note_order(const shifts_note_t *left, const shifts_note_t *right) {
    int event = memcmp(left->event, right->event, DUMP_OLD_STAFF_ID_BYTES);
    if (event != 0) return event;
    if (left->position != right->position) return left->position < right->position ? -1 : 1;
    if (left->slot != right->slot) return left->slot < right->slot ? -1 : 1;
    return 0;
}

static const shifts_note_t *next_note(const shifts_slice_t *slice, const shifts_note_t *previous) {
    const shifts_note_t *best = NULL;
    for (size_t index = 0; index < SHIFTS_NOTES_CAP; index++) {
        const shifts_note_t *note = &slice->note[index];
        if (note->position == 0 || (previous != NULL && note_order(note, previous) <= 0)) continue;
        if (best == NULL || note_order(note, best) < 0) best = note;
    }
    return best;
}

static void print_notes(dump_old_writer *writer, const shifts_slice_t *slice) {
    const shifts_note_t *note = next_note(slice, NULL);
    while (note != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        dump_old_begin(writer, "shifts.note");
        dump_old_hex(writer, "event", note->event, DUMP_OLD_STAFF_ID_BYTES);
        dump_old_unsigned(writer, "position", note->position);
        dump_old_unsigned(writer, "slot", note->slot);
        dump_old_text(writer, "text", note->text, sizeof note->text);
        dump_old_end(writer);
        note = next_note(slice, note);
    }
}

static int row_key(const shifts_row_t *row) {
    return ((int)row->position << ROW_SHIFT_BITS) | (int)row->slot;
}

static const shifts_row_t *next_row(const shifts_entry_t *entry, int previous) {
    const shifts_row_t *best = NULL;
    size_t count = entry->n_rows < SHIFTS_PER_EVENT ? entry->n_rows : SHIFTS_PER_EVENT;
    for (size_t index = 0; index < count; index++) {
        const shifts_row_t *row = &entry->row[index];
        if (row_key(row) > previous && (best == NULL || row_key(row) < row_key(best))) best = row;
    }
    return best;
}

static void print_row(dump_old_writer *writer, const shifts_entry_t *entry, const shifts_row_t *row) {
    dump_old_begin(writer, "shifts.row");
    dump_old_hex(writer, "event", entry->id, DUMP_OLD_STAFF_ID_BYTES);
    dump_old_unsigned(writer, "position", row->position);
    dump_old_unsigned(writer, "slot", row->slot);
    dump_old_unsigned(writer, "flags", row->flags);
    dump_old_unsigned(writer, "person", row->person);
    dump_old_signed(writer, "start_offset", row->start_offset);
    dump_old_signed(writer, "end_offset", row->end_offset);
    dump_old_signed(writer, "pay_cents", row->pay_cents);
    dump_old_end(writer);
}

static void print_event(dump_old_writer *writer, const shifts_entry_t *entry) {
    const shifts_row_t *row = next_row(entry, ROW_NONE);
    dump_old_begin(writer, "shifts.event");
    dump_old_hex(writer, "id", entry->id, DUMP_OLD_STAFF_ID_BYTES);
    dump_old_signed(writer, "start", entry->start_utc);
    dump_old_signed(writer, "end", entry->end_utc);
    dump_old_unsigned(writer, "state", entry->state);
    dump_old_unsigned(writer, "rows", entry->n_rows);
    dump_old_end(writer);
    while (row != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_row(writer, entry, row);
        row = next_row(entry, row_key(row));
    }
}

static const shifts_entry_t *next_event(const shifts_slice_t *slice, const uint8_t *previous) {
    const shifts_entry_t *best = NULL;
    for (size_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry_t *entry = &slice->event[index];
        if (entry->state != SHIFTS_ENTRY_FREE && dump_old_id_follows(entry->id, previous, best == NULL ? NULL : best->id)) {
            best = entry;
        }
    }
    return best;
}

void dump_old_shifts_roster(dump_old_writer *writer, const shifts_slice_t *slice) {
    const shifts_entry_t *entry = next_event(slice, NULL);
    while (entry != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_event(writer, entry);
        entry = next_event(slice, entry->id);
    }
    print_notes(writer, slice);
}
