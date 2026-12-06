#include "systems/club/invoices/invoices/invoices.h"
#include "tools/dump/old/src/dump_old_walk.h"

static const uint8_t text_fields[] = {INVOICES_FIELD_SUPPLIER, INVOICES_FIELD_VAT_NO,   INVOICES_FIELD_NUMBER,
                                      INVOICES_FIELD_PATH,     INVOICES_FIELD_DRIVE_ID, INVOICES_FIELD_READER_NOTE,
                                      INVOICES_FIELD_PERSON_NOTE};

static const char *const text_keys[] = {"supplier", "vat_no", "number", "path", "drive_id", "reader_note", "person_note"};

static void times_and_days(dump_old_writer *writer, const invoices_record_t *record) {
    dump_old_signed(writer, "seen", record->seen_utc);
    dump_old_signed(writer, "modified", record->modified_utc);
    dump_old_signed(writer, "decided", record->decided_utc);
    dump_old_signed(writer, "issued_day", record->issued_day);
    dump_old_signed(writer, "tax_day", record->tax_day);
    dump_old_signed(writer, "due_day", record->due_day);
}

static void money_and_links(dump_old_writer *writer, const invoices_record_t *record) {
    dump_old_unsigned(writer, "size", record->size);
    dump_old_signed(writer, "net", record->net_cents);
    dump_old_signed(writer, "vat", record->vat_cents);
    dump_old_signed(writer, "gross", record->gross_cents);
    dump_old_unsigned(writer, "paid_ref", record->paid_ref);
    dump_old_unsigned(writer, "decided_by", record->decided_by);
    dump_old_unsigned(writer, "corrected", record->corrected);
    dump_old_unsigned(writer, "currency", record->currency);
    dump_old_unsigned(writer, "pending", record->pending);
}

static void codes(dump_old_writer *writer, const invoices_record_t *record) {
    dump_old_unsigned(writer, "mime", record->mime);
    dump_old_unsigned(writer, "reader_state", record->reader_state);
    dump_old_unsigned(writer, "verdict", record->verdict);
    dump_old_unsigned(writer, "kind", record->kind);
    dump_old_unsigned(writer, "method", record->method);
    dump_old_unsigned(writer, "flags", record->flags);
    dump_old_unsigned(writer, "paid_by", record->paid_by);
    dump_old_unsigned(writer, "review", record->review);
}

static core_str_t stored_iban(const invoices_slice_t *slice, const invoices_record_t *record) {
    core_str_t none = {NULL, 0};
    const invoices_iban_t *held;
    if (record->iban == 0 || record->iban > INVOICES_IBANS_CAP || record->iban > slice->n_ibans) return none;
    held = &slice->ibans[record->iban - 1u];
    return (core_str_t){held->iban, held->len < INVOICES_IBAN_MAX ? held->len : INVOICES_IBAN_MAX};
}

static void texts(dump_old_writer *writer, const invoices_slice_t *slice, const invoices_texts_t *pool, uint32_t number) {
    const invoices_record_t *record = invoices_record(slice, number);
    dump_old_text(writer, "eik", record->eik, INVOICES_EIK_MAX);
    dump_old_text(writer, "bic", record->bic, INVOICES_BIC_MAX);
    dump_old_string(writer, "iban", stored_iban(slice, record));
    for (size_t index = 0; index < sizeof text_fields; index++) {
        dump_old_string(writer, text_keys[index], invoices_text(pool, number, text_fields[index]));
    }
}

static void print_record(dump_old_writer *writer, const invoices_slice_t *slice, const invoices_texts_t *pool, uint32_t number) {
    const invoices_record_t *record = invoices_record(slice, number);
    dump_old_begin(writer, "invoices.record");
    dump_old_unsigned(writer, "id", number);
    times_and_days(writer, record);
    money_and_links(writer, record);
    codes(writer, record);
    dump_old_hex(writer, "checksum", record->checksum, INVOICES_CHECKSUM_BYTES);
    dump_old_hex(writer, "confidence", record->confidence, INVOICES_FIELDS);
    texts(writer, slice, pool, number);
    dump_old_end(writer);
}

void dump_old_invoices(dump_old_writer *writer) {
    const invoices_slice_t *slice = dump_old_slice(writer, INVOICES_SLICE, sizeof(invoices_slice_t));
    const invoices_texts_t *pool = dump_old_slice(writer, INVOICES_TEXTS_SLICE, sizeof(invoices_texts_t));
    size_t count;
    if (slice == NULL || pool == NULL) return;
    count = dump_old_clamp(slice->n_records, INVOICES_CAP);
    for (uint32_t number = 1; number <= count && dump_old_status(writer) == DUMP_OLD_OK; number++) {
        print_record(writer, slice, pool, number);
    }
    dump_old_begin(writer, "invoices.counts");
    dump_old_unsigned(writer, "records", slice->n_records);
    dump_old_unsigned(writer, "ibans", slice->n_ibans);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_unsigned(writer, "texts_refused", pool->n_refused);
    dump_old_end(writer);
}
