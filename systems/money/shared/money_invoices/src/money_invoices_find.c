#include <stdbool.h>
#include <stdint.h>

#include "systems/money/shared/money_invoices/src/money_invoices_part.h"

enum { MICROSECONDS = 1000000 };

static const uint32_t slot_limits[MONEY_INVOICES_SLOTS] = {
    INVOICES_SUPPLIER_MAX, INVOICES_VAT_NO_MAX, INVOICES_NUMBER_MAX, INVOICES_PATH_MAX, INVOICES_DRIVE_ID_MAX,
    INVOICES_NOTE_MAX, INVOICES_NOTE_MAX,
};

uint32_t money_invoices_used(const money_invoices_slice *slice) {
    return slice->n_records < MONEY_INVOICES_CAP ? slice->n_records : MONEY_INVOICES_CAP;
}

money_invoices_record *money_invoices_record_at(money_invoices_slice *slice, uint32_t invoice) {
    if (invoice == 0 || invoice > money_invoices_used(slice)) return NULL;
    return &slice->records[invoice - 1u];
}

void money_invoices_count_rejected(money_invoices_slice *slice) {
    if (slice->n_rejected < UINT32_MAX) slice->n_rejected++;
}

uint16_t money_invoices_bit(uint8_t field) {
    if (field == 0 || field > INVOICES_FIELDS) return 0;
    return (uint16_t)(1u << (field - 1u));
}

uint8_t money_invoices_slot_of(uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_SUPPLIER: return MONEY_INVOICES_SLOT_SUPPLIER;
    case INVOICES_FIELD_VAT_NO: return MONEY_INVOICES_SLOT_VAT_NO;
    case INVOICES_FIELD_NUMBER: return MONEY_INVOICES_SLOT_NUMBER;
    case INVOICES_FIELD_PATH: return MONEY_INVOICES_SLOT_PATH;
    case INVOICES_FIELD_DRIVE_ID: return MONEY_INVOICES_SLOT_DRIVE_ID;
    case INVOICES_FIELD_READER_NOTE: return MONEY_INVOICES_SLOT_READER_NOTE;
    case INVOICES_FIELD_PERSON_NOTE: return MONEY_INVOICES_SLOT_PERSON_NOTE;
    default: return MONEY_INVOICES_NO_SLOT;
    }
}

uint32_t money_invoices_slot_limit(uint8_t slot) {
    return slot < MONEY_INVOICES_SLOTS ? slot_limits[slot] : 0;
}

uint32_t money_invoices_pool_free(const money_invoices_slice *slice) {
    return slice->text_used < MONEY_INVOICES_POOL_BYTES ? MONEY_INVOICES_POOL_BYTES - slice->text_used : 0;
}

int64_t money_invoices_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / MICROSECONDS;
}

ev_bytes money_invoices_take(money_invoices_cursor *cursor, uint32_t length) {
    ev_bytes taken = {.bytes = cursor->bytes, .len = length, .reserved = 0};
    if (length == 0 || length > cursor->left) {
        taken.len = 0;
        return taken;
    }
    cursor->bytes += length;
    cursor->left -= length;
    return taken;
}
