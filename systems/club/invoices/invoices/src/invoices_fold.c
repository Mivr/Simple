#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

static void count_rejected(invoices_slice_t *slice) {
    if (slice->n_rejected < UINT32_MAX) slice->n_rejected++;
}

static invoices_record_t *record_at(invoices_slice_t *slice, uint32_t invoice) {
    if (invoice == 0 || invoice > invoices_used(slice)) return NULL;
    return &slice->records[invoice - 1u];
}

static void fold_file(invoices_slice_t *slice, const ev_t *event) {
    invoices_file_t file;
    invoices_record_t *record;
    if (!ev_get(event, invoices_row(INVOICES_FILE_ADDED), &file, sizeof file)) return;
    if (file.invoice <= slice->n_records) return;
    if (file.invoice != slice->n_records + 1u || slice->n_records >= INVOICES_CAP) {
        count_rejected(slice);
        return;
    }
    record = &slice->records[slice->n_records];
    memset(record, 0, sizeof *record);
    record->seen_utc = file.seen_utc;
    record->modified_utc = file.modified_utc;
    memcpy(record->checksum, file.checksum, sizeof record->checksum);
    record->size = file.size;
    record->mime = file.mime;
    record->reader_state = INVOICES_NEW;
    slice->n_records++;
}

static void copy_reading(invoices_record_t *record, const invoices_reading_t *reading) {
    record->reader_state = reading->outcome;
    record->issued_day = reading->issued_day;
    record->tax_day = reading->tax_day;
    record->due_day = reading->due_day;
    record->net_cents = reading->net_cents;
    record->vat_cents = reading->vat_cents;
    record->gross_cents = reading->gross_cents;
    record->currency = reading->currency;
    record->kind = reading->kind;
    record->method = reading->method;
    record->flags = reading->flags;
    record->review = reading->review;
    memcpy(record->confidence, reading->confidence, sizeof record->confidence);
}

static void fold_reading(invoices_slice_t *slice, const ev_t *event) {
    invoices_reading_t reading;
    invoices_record_t *record;
    if (!ev_get(event, invoices_row(INVOICES_READING_SET), &reading, sizeof reading)) return;
    record = record_at(slice, reading.invoice);
    if (record == NULL) {
        count_rejected(slice);
        return;
    }
    copy_reading(record, &reading);
    memset(record->eik, 0, sizeof record->eik);
    memset(record->bic, 0, sizeof record->bic);
    record->iban = 0;
    record->pending = reading.codes;
}

static void copy_number(invoices_record_t *record, const invoices_reading_t *correction, uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_ISSUED: record->issued_day = correction->issued_day; break;
    case INVOICES_FIELD_TAX_EVENT: record->tax_day = correction->tax_day; break;
    case INVOICES_FIELD_DUE: record->due_day = correction->due_day; break;
    case INVOICES_FIELD_NET: record->net_cents = correction->net_cents; break;
    case INVOICES_FIELD_VAT: record->vat_cents = correction->vat_cents; break;
    case INVOICES_FIELD_GROSS: record->gross_cents = correction->gross_cents; break;
    case INVOICES_FIELD_CURRENCY: record->currency = correction->currency; break;
    case INVOICES_FIELD_METHOD: record->method = correction->method; break;
    case INVOICES_FIELD_KIND: record->kind = correction->kind; break;
    default:
        record->flags = (uint8_t)((record->flags & ~INVOICES_FLAG_PRINTED_PAID) |
                                  (correction->flags & INVOICES_FLAG_PRINTED_PAID));
        break;
    }
}

static void clear_code(invoices_record_t *record, uint8_t field) {
    if (field == INVOICES_FIELD_EIK) memset(record->eik, 0, sizeof record->eik);
    if (field == INVOICES_FIELD_IBAN) record->iban = 0;
    if (field == INVOICES_FIELD_BIC) memset(record->bic, 0, sizeof record->bic);
}

static void correct_field(invoices_record_t *record, const invoices_reading_t *correction, uint8_t field) {
    uint16_t bit = invoices_bit(field);
    if ((correction->fields & bit) == 0) return;
    if ((bit & INVOICES_MASK_NUMBERS) != 0) copy_number(record, correction, field);
    if ((bit & INVOICES_MASK_CODES) == 0) return;
    clear_code(record, field);
    if ((correction->codes & bit) != 0) {
        record->pending = (uint16_t)(record->pending | bit);
    } else {
        record->pending = (uint16_t)(record->pending & ~bit);
    }
}

static void fold_corrected(invoices_slice_t *slice, const ev_t *event) {
    invoices_reading_t correction;
    invoices_record_t *record;
    uint8_t field;
    if (!ev_get(event, invoices_row(INVOICES_CORRECTED), &correction, sizeof correction)) return;
    record = record_at(slice, correction.invoice);
    if (record == NULL) {
        count_rejected(slice);
        return;
    }
    for (field = 1; field <= INVOICES_FIELDS; field++) correct_field(record, &correction, field);
    record->corrected = (uint16_t)(record->corrected | correction.fields);
    record->review = (uint16_t)(record->review & ~correction.fields);
    record->verdict = INVOICES_VERDICT_INVOICE;
    record->decided_by = correction.person;
    record->decided_utc = correction.decided_utc;
    if (record->kind == 0 && (correction.fields & invoices_bit(INVOICES_FIELD_KIND)) == 0) {
        record->kind = INVOICES_KIND_INVOICE;
    }
}

static bool store_iban(invoices_slice_t *slice, invoices_record_t *record, const textparts_part_t *part) {
    uint16_t entry = invoices_iban_find(slice, part->text, part->len);
    if (entry == 0) {
        invoices_iban_t *made;
        if (slice->n_ibans >= INVOICES_IBANS_CAP) return false;
        made = &slice->ibans[slice->n_ibans];
        memset(made, 0, sizeof *made);
        memcpy(made->iban, part->text, part->len);
        made->len = part->len;
        slice->n_ibans++;
        entry = (uint16_t)slice->n_ibans;
    }
    record->iban = entry;
    return true;
}

static bool store_code(invoices_slice_t *slice, invoices_record_t *record, const textparts_part_t *part) {
    if (part->field == INVOICES_FIELD_IBAN) return store_iban(slice, record, part);
    if (part->field == INVOICES_FIELD_EIK) {
        memset(record->eik, 0, sizeof record->eik);
        memcpy(record->eik, part->text, part->len);
    } else {
        memset(record->bic, 0, sizeof record->bic);
        memcpy(record->bic, part->text, part->len);
    }
    return true;
}

static bool code_part_ok(const textparts_part_t *part) {
    return textparts_part_ok(part) && part->n_parts == 1 && invoices_code_format_ok(part->field, part->text, part->len);
}

static void fold_text(invoices_slice_t *slice, const ev_t *event) {
    textparts_part_t part;
    invoices_record_t *record;
    uint32_t invoice = 0;
    uint16_t bit;
    if (!ev_get(event, invoices_row(INVOICES_TEXT_SET), &part, sizeof part)) return;
    bit = invoices_bit(part.field);
    if ((bit & INVOICES_MASK_CODES) == 0) return;
    record = club_id_to_u32(part.owner, &invoice) ? record_at(slice, invoice) : NULL;
    if (record == NULL || (record->pending & bit) == 0) {
        if (record == NULL) count_rejected(slice);
        return;
    }
    if (!code_part_ok(&part) || !store_code(slice, record, &part)) {
        count_rejected(slice);
        return;
    }
    record->pending = (uint16_t)(record->pending & ~bit);
}

static void fold_marked(invoices_slice_t *slice, const ev_t *event) {
    invoices_mark_t mark;
    invoices_record_t *record;
    if (!ev_get(event, invoices_row(INVOICES_MARKED), &mark, sizeof mark)) return;
    record = record_at(slice, mark.invoice);
    if (record == NULL) {
        count_rejected(slice);
        return;
    }
    record->verdict = INVOICES_VERDICT_NOT_INVOICE;
    record->decided_by = mark.person;
    record->decided_utc = mark.decided_utc;
}

static void fold_payment(invoices_slice_t *slice, const ev_t *event) {
    invoices_payment_t payment;
    invoices_record_t *record;
    if (!ev_get(event, invoices_row(INVOICES_PAYMENT_SET), &payment, sizeof payment)) return;
    record = record_at(slice, payment.invoice);
    if (record == NULL) {
        count_rejected(slice);
        return;
    }
    record->paid_by = payment.paid_by;
    record->paid_ref = payment.reference;
}

static void fold_rejected(invoices_slice_t *slice, const ev_t *event) {
    invoices_rejected_t rejected;
    if (ev_get(event, invoices_row(INVOICES_REJECTED), &rejected, sizeof rejected)) count_rejected(slice);
}

void invoices_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case INVOICES_FILE_ADDED: fold_file(slice, event); break;
    case INVOICES_READING_SET: fold_reading(slice, event); break;
    case INVOICES_CORRECTED: fold_corrected(slice, event); break;
    case INVOICES_TEXT_SET: fold_text(slice, event); break;
    case INVOICES_MARKED: fold_marked(slice, event); break;
    case INVOICES_PAYMENT_SET: fold_payment(slice, event); break;
    case INVOICES_REJECTED: fold_rejected(slice, event); break;
    default: break;
    }
}
