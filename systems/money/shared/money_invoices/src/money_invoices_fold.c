#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_invoices/src/money_invoices_glue.h"
#include "systems/money/shared/money_invoices/src/money_invoices_part.h"

static bool file_fits(const invoices_file_added *event, ev_bytes tail) {
    if (event->path_len > INVOICES_PATH_MAX || event->drive_id_len > INVOICES_DRIVE_ID_MAX) return false;
    return tail.len == (uint32_t)event->path_len + event->drive_id_len;
}

static void start_record(money_invoices_record *record, const ev_head *head, const invoices_file_added *event) {
    memset(record, 0, sizeof *record);
    record->seen_utc = money_invoices_seconds_of(head->time_us);
    record->modified_utc = event->modified_utc;
    memcpy(record->checksum, event->checksum, sizeof record->checksum);
    record->size = event->size;
    record->mime = event->mime;
    record->reader_state = INVOICES_NEW;
}

static uint16_t file_missing(uint8_t given) {
    uint16_t missing = 0;
    if ((given & INVOICES_MISSING_PATH) != 0) missing |= MONEY_INVOICES_MISSING_PATH;
    if ((given & INVOICES_MISSING_DRIVE_ID) != 0) missing |= MONEY_INVOICES_MISSING_DRIVE_ID;
    return missing;
}

static void file_texts(money_invoices_slice *slice, money_invoices_record *record, const invoices_file_added *event,
                       ev_bytes tail) {
    money_invoices_cursor cursor = {.bytes = tail.bytes, .left = tail.len};
    uint16_t missing = file_missing(event->text_missing);
    missing |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_PATH, money_invoices_take(&cursor, event->path_len));
    missing |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_DRIVE_ID,
                                       money_invoices_take(&cursor, event->drive_id_len));
    record->text_missing = missing;
}

void money_invoices_slice_on_file_added(money_invoices_slice *slice, const ev_head *head, const invoices_file_added *event,
                                        ev_bytes tail) {
    money_invoices_record *record;
    if (event->invoice != 0 && event->invoice <= money_invoices_used(slice)) return;
    if (slice->n_records >= MONEY_INVOICES_CAP || event->invoice != slice->n_records + 1u || !file_fits(event, tail)) {
        money_invoices_count_rejected(slice);
        return;
    }
    record = &slice->records[slice->n_records];
    start_record(record, head, event);
    file_texts(slice, record, event, tail);
    slice->n_records++;
}

void money_invoices_slice_on_marked(money_invoices_slice *slice, const ev_head *head, const invoices_marked *event,
                                    ev_bytes tail) {
    money_invoices_record *record = money_invoices_record_at(slice, event->invoice);
    uint16_t missing;
    if (record == NULL || event->note_len > INVOICES_NOTE_MAX || tail.len != event->note_len) {
        money_invoices_count_rejected(slice);
        return;
    }
    record->verdict = MONEY_INVOICES_VERDICT_NOT_INVOICE;
    record->decided_by = event->person;
    record->decided_utc = money_invoices_seconds_of(head->time_us);
    missing = (event->text_missing & 1u) != 0 ? MONEY_INVOICES_MISSING_PERSON_NOTE : 0;
    missing |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_PERSON_NOTE, tail);
    money_invoices_set_missing(record, MONEY_INVOICES_MISSING_PERSON_NOTE, missing);
}

void money_invoices_slice_on_payment_set(money_invoices_slice *slice, const ev_head *head,
                                         const invoices_payment_set *event, ev_bytes tail) {
    money_invoices_record *record = money_invoices_record_at(slice, event->invoice);
    uint16_t missing;
    (void)head;
    if (record == NULL || event->note_len > INVOICES_NOTE_MAX || tail.len != event->note_len) {
        money_invoices_count_rejected(slice);
        return;
    }
    record->paid_by = event->paid_by;
    record->paid_ref = event->reference;
    if (event->paid_by != INVOICES_PAID_ELSEWHERE) return;
    missing = (event->text_missing & 1u) != 0 ? MONEY_INVOICES_MISSING_PERSON_NOTE : 0;
    missing |= money_invoices_put_text(slice, record, MONEY_INVOICES_SLOT_PERSON_NOTE, tail);
    money_invoices_set_missing(record, MONEY_INVOICES_MISSING_PERSON_NOTE, missing);
}

void money_invoices_slice_on_text_set(money_invoices_slice *slice, const ev_head *head, const invoices_text_set *event,
                                      ev_bytes tail) {
    money_invoices_record *record = money_invoices_record_at(slice, event->invoice);
    uint8_t slot = money_invoices_slot_of(event->field);
    uint16_t refused;
    (void)head;
    if (record == NULL || slot == MONEY_INVOICES_NO_SLOT || event->text_bytes == 0 ||
        event->text_bytes > money_invoices_slot_limit(slot) || tail.len != event->text_bytes) {
        money_invoices_count_rejected(slice);
        return;
    }
    refused = money_invoices_put_text(slice, record, slot, tail);
    money_invoices_set_missing(record, (uint16_t)(1u << slot), refused);
}

void money_invoices_slice_on_rejected(money_invoices_slice *slice, const ev_head *head, const invoices_rejected *event) {
    (void)head;
    (void)event;
    money_invoices_count_rejected(slice);
}
