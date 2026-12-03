#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_invoices/src/money_invoices_part.h"

static bool reusable(const money_invoices_text *ref, uint32_t length) {
    if (ref->capacity < length || ref->offset > MONEY_INVOICES_POOL_BYTES) return false;
    return ref->capacity <= MONEY_INVOICES_POOL_BYTES - ref->offset;
}

static bool append(money_invoices_slice *slice, money_invoices_text *ref, uint32_t length) {
    if (money_invoices_pool_free(slice) < length) return false;
    ref->offset = slice->text_used;
    ref->capacity = (uint16_t)length;
    slice->text_used += length;
    return true;
}

static uint16_t refuse(money_invoices_slice *slice, money_invoices_text *ref, uint8_t slot) {
    ref->length = 0;
    if (slice->n_refused < UINT32_MAX) slice->n_refused++;
    return (uint16_t)(1u << slot);
}

uint16_t money_invoices_put_text(money_invoices_slice *slice, money_invoices_record *record, uint8_t slot, ev_bytes text) {
    money_invoices_text *ref;
    if (slot >= MONEY_INVOICES_SLOTS) return 0;
    ref = &record->text[slot];
    if (text.len == 0) {
        ref->length = 0;
        return 0;
    }
    if (text.len > money_invoices_slot_limit(slot)) return refuse(slice, ref, slot);
    if (!reusable(ref, text.len) && !append(slice, ref, text.len)) return refuse(slice, ref, slot);
    memcpy(slice->pool + ref->offset, text.bytes, text.len);
    ref->length = (uint16_t)text.len;
    return 0;
}

void money_invoices_set_missing(money_invoices_record *record, uint16_t scope, uint16_t bits) {
    record->text_missing = (uint16_t)((record->text_missing & ~scope) | (bits & scope));
}
