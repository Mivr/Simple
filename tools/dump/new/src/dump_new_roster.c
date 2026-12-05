#include <string.h>

#include "tools/dump/new/src/dump_new_staff.h"

enum { ROW_NONE = -1, ROW_SHIFT_BITS = 8 };

bool dump_new_id_follows(const uint8_t *candidate, const uint8_t *previous, const uint8_t *best) {
    if (previous != NULL && memcmp(candidate, previous, DUMP_NEW_STAFF_ID_BYTES) <= 0) return false;
    return best == NULL || memcmp(candidate, best, DUMP_NEW_STAFF_ID_BYTES) < 0;
}

static int note_order(const shifts_note *left, const shifts_note *right) {
    int event = memcmp(left->event, right->event, DUMP_NEW_STAFF_ID_BYTES);
    if (event != 0) return event;
    if (left->position != right->position) return left->position < right->position ? -1 : 1;
    if (left->slot != right->slot) return left->slot < right->slot ? -1 : 1;
    return 0;
}

static const shifts_note *next_note(const shifts_roster *roster, const shifts_note *previous) {
    const shifts_note *best = NULL;
    for (size_t index = 0; index < SHIFTS_NOTES_CAP; index++) {
        const shifts_note *note = &roster->note[index];
        if (note->position == 0 || (previous != NULL && note_order(note, previous) <= 0)) continue;
        if (best == NULL || note_order(note, best) < 0) best = note;
    }
    return best;
}

static void print_notes(dump_new_writer *writer, const shifts_roster *roster) {
    const shifts_note *note = next_note(roster, NULL);
    while (note != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        dump_new_begin(writer, "shifts.note");
        dump_new_hex(writer, "event", note->event, DUMP_NEW_STAFF_ID_BYTES);
        dump_new_unsigned(writer, "position", note->position);
        dump_new_unsigned(writer, "slot", note->slot);
        dump_new_text(writer, "text", note->text, sizeof note->text);
        dump_new_end(writer);
        note = next_note(roster, note);
    }
}

static int row_key(const shifts_row *row) {
    return ((int)row->position << ROW_SHIFT_BITS) | (int)row->slot;
}

static const shifts_row *next_row(const shifts_entry *entry, int previous) {
    const shifts_row *best = NULL;
    size_t count = entry->n_rows < SHIFTS_PER_EVENT ? entry->n_rows : SHIFTS_PER_EVENT;
    for (size_t index = 0; index < count; index++) {
        const shifts_row *row = &entry->row[index];
        if (row_key(row) > previous && (best == NULL || row_key(row) < row_key(best))) best = row;
    }
    return best;
}

static void print_row(dump_new_writer *writer, const shifts_entry *entry, const shifts_row *row) {
    dump_new_begin(writer, "shifts.row");
    dump_new_hex(writer, "event", entry->identity, DUMP_NEW_STAFF_ID_BYTES);
    dump_new_unsigned(writer, "position", row->position);
    dump_new_unsigned(writer, "slot", row->slot);
    dump_new_unsigned(writer, "flags", row->flags);
    dump_new_unsigned(writer, "person", row->person);
    dump_new_signed(writer, "start_offset", row->start_offset);
    dump_new_signed(writer, "end_offset", row->end_offset);
    dump_new_signed(writer, "pay_cents", row->pay_cents);
    dump_new_end(writer);
}

static void print_event(dump_new_writer *writer, const shifts_entry *entry) {
    const shifts_row *row = next_row(entry, ROW_NONE);
    dump_new_begin(writer, "shifts.event");
    dump_new_hex(writer, "id", entry->identity, DUMP_NEW_STAFF_ID_BYTES);
    dump_new_signed(writer, "start", entry->start_utc);
    dump_new_signed(writer, "end", entry->end_utc);
    dump_new_unsigned(writer, "state", entry->state);
    dump_new_unsigned(writer, "rows", entry->n_rows);
    dump_new_end(writer);
    while (row != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print_row(writer, entry, row);
        row = next_row(entry, row_key(row));
    }
}

static const shifts_entry *next_event(const shifts_roster *roster, const uint8_t *previous) {
    const shifts_entry *best = NULL;
    for (size_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &roster->event[index];
        if (entry->state == SHIFTS_ENTRY_FREE) continue;
        if (dump_new_id_follows(entry->identity, previous, best == NULL ? NULL : best->identity)) best = entry;
    }
    return best;
}

void dump_new_roster(dump_new_writer *writer, const shifts_roster *roster) {
    const shifts_entry *entry = next_event(roster, NULL);
    while (entry != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print_event(writer, entry);
        entry = next_event(roster, entry->identity);
    }
    print_notes(writer, roster);
}
