#include "systems/money/shared/money_invoices/money_invoices.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static const uint8_t text_fields[] = {INVOICES_FIELD_SUPPLIER, INVOICES_FIELD_VAT_NO,   INVOICES_FIELD_NUMBER,
                                      INVOICES_FIELD_PATH,     INVOICES_FIELD_DRIVE_ID, INVOICES_FIELD_READER_NOTE,
                                      INVOICES_FIELD_PERSON_NOTE};

static const char *const text_keys[] = {"supplier", "vat_no", "number", "path", "drive_id", "reader_note", "person_note"};

static uint64_t old_pending(const money_invoices_record *record) {
    if ((record->text_missing & MONEY_INVOICES_MISSING_IBAN) == 0) return 0;
    return (uint64_t)1 << (INVOICES_FIELD_IBAN - 1);
}

static void times_and_days(dump_new_writer *writer, const money_invoices_record *record) {
    dump_new_signed(writer, "seen", record->seen_utc);
    dump_new_signed(writer, "modified", record->modified_utc);
    dump_new_signed(writer, "decided", record->decided_utc);
    dump_new_signed(writer, "issued_day", record->issued_day);
    dump_new_signed(writer, "tax_day", record->tax_day);
    dump_new_signed(writer, "due_day", record->due_day);
}

static void money_and_links(dump_new_writer *writer, const money_invoices_record *record) {
    dump_new_unsigned(writer, "size", record->size);
    dump_new_signed(writer, "net", record->net_cents);
    dump_new_signed(writer, "vat", record->vat_cents);
    dump_new_signed(writer, "gross", record->gross_cents);
    dump_new_unsigned(writer, "paid_ref", record->paid_ref);
    dump_new_unsigned(writer, "decided_by", record->decided_by);
    dump_new_unsigned(writer, "corrected", record->corrected);
    dump_new_unsigned(writer, "currency", record->currency);
    dump_new_unsigned(writer, "pending", old_pending(record));
}

static void codes(dump_new_writer *writer, const money_invoices_record *record) {
    dump_new_unsigned(writer, "mime", record->mime);
    dump_new_unsigned(writer, "reader_state", record->reader_state);
    dump_new_unsigned(writer, "verdict", record->verdict);
    dump_new_unsigned(writer, "kind", record->kind);
    dump_new_unsigned(writer, "method", record->method);
    dump_new_unsigned(writer, "flags", record->flags);
    dump_new_unsigned(writer, "paid_by", record->paid_by);
    dump_new_unsigned(writer, "review", record->review);
}

static core_str_t stored_iban(const money_invoices_slice *slice, const money_invoices_record *record) {
    core_str_t iban = {NULL, 0};
    const money_invoices_iban *entry;
    if (record->iban == 0 || record->iban > slice->n_ibans || record->iban > MONEY_INVOICES_IBANS_CAP) return iban;
    entry = &slice->ibans[record->iban - 1u];
    iban.ptr = entry->iban;
    iban.len = entry->length <= sizeof entry->iban ? entry->length : sizeof entry->iban;
    return iban;
}

static void texts(dump_new_writer *writer, const money_invoices_slice *slice, uint32_t number) {
    const money_invoices_record *record = money_invoices_record_of(slice, number);
    dump_new_text(writer, "eik", record->eik, INVOICES_EIK_MAX);
    dump_new_text(writer, "bic", record->bic, INVOICES_BIC_MAX);
    dump_new_string(writer, "iban", stored_iban(slice, record));
    for (size_t index = 0; index < sizeof text_fields; index++) {
        dump_new_string(writer, text_keys[index], money_invoices_text_of(slice, number, text_fields[index]));
    }
}

static void print_record(dump_new_writer *writer, const money_invoices_slice *slice, uint32_t number) {
    const money_invoices_record *record = money_invoices_record_of(slice, number);
    if (record == NULL) return;
    dump_new_begin(writer, "invoices.record");
    dump_new_unsigned(writer, "id", number);
    times_and_days(writer, record);
    money_and_links(writer, record);
    codes(writer, record);
    dump_new_hex(writer, "checksum", record->checksum, INVOICES_CHECKSUM_BYTES);
    dump_new_hex(writer, "confidence", record->confidence, INVOICES_FIELDS);
    texts(writer, slice, number);
    dump_new_end(writer);
}

void dump_money_invoices(dump_new_writer *writer) {
    const money_invoices_slice *slice = dump_new_state_of(writer, "money.invoices", sizeof(money_invoices_slice));
    size_t count;
    if (slice == NULL) return;
    count = dump_money_clamp(slice->n_records, MONEY_INVOICES_CAP);
    for (uint32_t number = 1; number <= count && dump_new_status(writer) == DUMP_NEW_OK; number++) {
        print_record(writer, slice, number);
    }
    dump_new_begin(writer, "invoices.counts");
    dump_new_unsigned(writer, "records", slice->n_records);
    dump_new_unsigned(writer, "ibans", slice->n_ibans);
    dump_new_unsigned(writer, "rejected", slice->n_rejected);
    dump_new_unsigned(writer, "texts_refused", slice->n_refused);
    dump_new_end(writer);
}
