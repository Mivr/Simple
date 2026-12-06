#include "systems/front/notify/alerts/alerts.h"
#include "tools/dump/new/dump_new.h"

static void print_record(dump_new_writer *writer, const alerts_list *list, uint32_t number) {
    const alerts_record *record = alerts_get(list, number);
    dump_new_begin(writer, "notify.record");
    dump_new_unsigned(writer, "id", number);
    dump_new_unsigned(writer, "kind", record->kind);
    dump_new_unsigned(writer, "state", record->state);
    dump_new_signed(writer, "raised", record->raised_utc);
    dump_new_signed(writer, "done", record->done_utc);
    dump_new_signed(writer, "amount", record->amount_cents);
    dump_new_signed(writer, "night", record->night);
    dump_new_unsigned(writer, "done_by", record->done_by);
    dump_new_hex(writer, "subject", record->subject, sizeof record->subject);
    dump_new_string(writer, "title", alerts_title(record));
    dump_new_string(writer, "note", alerts_note(list, number));
    dump_new_end(writer);
}

void dump_new_notify(dump_new_writer *writer) {
    const alerts_list *list = dump_new_state_of(writer, "notify.list", sizeof(alerts_list));
    if (list == NULL) return;
    for (uint32_t number = 1; alerts_get(list, number) != NULL && dump_new_status(writer) == DUMP_NEW_OK; number++) {
        print_record(writer, list, number);
    }
    dump_new_begin(writer, "notify.counts");
    dump_new_unsigned(writer, "records", list->n_records);
    dump_new_unsigned(writer, "open", list->n_open);
    dump_new_unsigned(writer, "rejected", list->n_refused);
    dump_new_unsigned(writer, "ignored", list->n_ignored);
    dump_new_end(writer);
}
