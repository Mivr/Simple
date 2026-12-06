#include "systems/club/notify/alerts/alerts.h"
#include "tools/dump/old/dump_old.h"

static void print_record(dump_old_writer *writer, const notify_slice_t *list, const notify_notes_t *notes, uint32_t number) {
    const notify_record_t *record = notify_get(list, number);
    dump_old_begin(writer, "notify.record");
    dump_old_unsigned(writer, "id", number);
    dump_old_unsigned(writer, "kind", record->kind);
    dump_old_unsigned(writer, "state", record->state);
    dump_old_signed(writer, "raised", record->raised_utc);
    dump_old_signed(writer, "done", record->done_utc);
    dump_old_signed(writer, "amount", record->amount_cents);
    dump_old_signed(writer, "night", record->night);
    dump_old_unsigned(writer, "done_by", record->done_by);
    dump_old_hex(writer, "subject", record->subject, sizeof record->subject);
    dump_old_string(writer, "title", notify_title(record));
    dump_old_string(writer, "note", notify_note(notes, number));
    dump_old_end(writer);
}

static void print_counts(dump_old_writer *writer, const notify_slice_t *list, const notify_notes_t *notes) {
    dump_old_begin(writer, "notify.counts");
    dump_old_unsigned(writer, "records", list->n_records);
    dump_old_unsigned(writer, "open", list->n_open);
    dump_old_unsigned(writer, "rejected", list->n_rejected);
    dump_old_unsigned(writer, "ignored", (uint64_t)list->n_ignored + notes->n_ignored);
    dump_old_end(writer);
}

void dump_old_notify(dump_old_writer *writer) {
    const notify_slice_t *list = dump_old_slice(writer, NOTIFY_SLICE, sizeof(notify_slice_t));
    const notify_notes_t *notes = dump_old_slice(writer, NOTIFY_NOTES_SLICE, sizeof(notify_notes_t));
    if (list == NULL || notes == NULL) return;
    for (uint32_t number = 1; notify_get(list, number) != NULL && dump_old_status(writer) == DUMP_OLD_OK; number++) {
        print_record(writer, list, notes, number);
    }
    print_counts(writer, list, notes);
}
