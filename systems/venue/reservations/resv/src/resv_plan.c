#include <string.h>

#include "systems/venue/reservations/resv/src/resv_part.h"

void resv_plan_of(const resv_book *book, const uint8_t *owner, uint8_t kind, resv_plan *plan) {
    uint32_t offset = resv_blob_at(book, owner, kind);
    memset(plan, 0, sizeof *plan);
    plan->used = book->used;
    if (offset == RESV_NO_SLOT) return;
    plan->exists = true;
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        plan->lengths[field - 1u] = resv_blob_length(book, offset, field);
    }
}

bool resv_plan_fits(const resv_plan *plan, uint8_t field, uint32_t length) {
    if (resv_text_bit(field) == 0 || plan->used > RESV_POOL_BYTES) return false;
    if (plan->exists) {
        uint32_t kept = plan->used - plan->lengths[field - 1u];
        return plan->lengths[field - 1u] <= plan->used && length <= RESV_POOL_BYTES - kept;
    }
    if (length == 0) return true;
    return plan->used <= RESV_POOL_BYTES - RESV_BLOB_HEADER && length <= RESV_POOL_BYTES - RESV_BLOB_HEADER - plan->used;
}

static bool plan_empty(const resv_plan *plan) {
    return resv_bytes_zero(plan->lengths, sizeof plan->lengths);
}

void resv_plan_write(resv_plan *plan, uint8_t field, uint32_t length) {
    if (resv_text_bit(field) == 0) return;
    if (!plan->exists) {
        if (length == 0) return;
        plan->used += RESV_BLOB_HEADER;
        plan->exists = true;
    }
    plan->used = plan->used - plan->lengths[field - 1u] + length;
    plan->lengths[field - 1u] = (uint16_t)length;
    if (!plan_empty(plan)) return;
    plan->used -= RESV_BLOB_HEADER;
    plan->exists = false;
}

static void plan_forget(resv_plan *plan, const resv_book *book, uint32_t freed_change) {
    uint8_t owner[RESV_ID_BYTES];
    uint32_t offset;
    if (freed_change == 0) return;
    resv_change_owner(owner, freed_change);
    offset = resv_blob_at(book, owner, RESV_OWNER_CHANGE);
    if (offset != RESV_NO_SLOT) plan->used -= resv_blob_size(book, offset);
}

uint8_t resv_first_misfit(const resv_book *book, uint32_t freed_change, const uint16_t lengths[RESV_TEXT_FIELDS]) {
    resv_plan plan;
    if (book == NULL || lengths == NULL) return 0;
    memset(&plan, 0, sizeof plan);
    plan.used = book->used;
    plan_forget(&plan, book, freed_change);
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        uint32_t length = lengths[field - 1u];
        if (length == 0) continue;
        if (length > resv_text_max(field) || !resv_plan_fits(&plan, field, length)) return field;
        resv_plan_write(&plan, field, length);
    }
    return 0;
}
