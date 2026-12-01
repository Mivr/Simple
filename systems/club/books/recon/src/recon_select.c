#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/recon/src/recon_internal.h"

const recon_match_t *recon_match(const recon_slice_t *slice, uint32_t match) {
    if (slice == NULL || match == 0 || match > recon_matches_used(slice)) return NULL;
    return &slice->matches[match - 1u];
}

size_t recon_members(const recon_slice_t *slice, uint32_t match, const recon_member_rec_t **out, size_t cap) {
    const recon_match_t *record = recon_match(slice, match);
    uint32_t index;
    size_t written = 0;
    if (record == NULL || out == NULL) return 0;
    for (index = record->first; index != 0 && written < cap; index = recon_member_after(slice, index)) {
        if (index > recon_members_used(slice)) break;
        out[written++] = &slice->members[index - 1u];
    }
    return written;
}

int64_t recon_line_allocated(const recon_slice_t *slice, uint32_t line) {
    return recon_allocated_of(slice, RECON_LINE, line);
}

int64_t recon_cash_allocated(const recon_slice_t *slice, uint32_t entry) {
    return recon_allocated_of(slice, RECON_CASH, entry);
}

int64_t recon_invoice_allocated(const recon_slice_t *slice, uint32_t invoice) {
    return recon_allocated_of(slice, RECON_INVOICE, invoice);
}

int64_t recon_request_allocated(const recon_slice_t *slice, uint32_t request) {
    return recon_allocated_of(slice, RECON_REQUEST, request);
}

static size_t insert_sorted(uint32_t *out, size_t count, size_t cap, uint32_t match) {
    size_t position = count;
    if (count == cap && match >= out[count - 1u]) return count;
    if (count == cap) position = count - 1u;
    while (position > 0 && match < out[position - 1u]) {
        out[position] = out[position - 1u];
        position--;
    }
    out[position] = match;
    return count < cap ? count + 1u : count;
}

size_t recon_matches_of(const recon_slice_t *slice, uint8_t kind, uint32_t ref, uint32_t *out, size_t cap) {
    uint32_t used, position;
    size_t count = 0;
    if (slice == NULL || out == NULL || cap == 0 || !recon_is_subject(kind)) return 0;
    if (ref == 0 || ref > recon_subject_cap(kind)) return 0;
    used = recon_members_used(slice);
    for (position = 0; position < used; position++) {
        const recon_member_rec_t *member = &slice->members[position];
        if (member->kind != kind || member->ref != ref) continue;
        if (!recon_live(recon_match(slice, member->match))) continue;
        count = insert_sorted(out, count, cap, member->match);
    }
    return count;
}

uint32_t recon_month_unbalanced(const recon_slice_t *slice, int32_t month_day) {
    const recon_month_t *month;
    int32_t first = eutime_month_first(month_day);
    if (slice == NULL || first == 0) return 0;
    month = recon_month_row(slice, first);
    return month == NULL ? 0 : month->unbalanced;
}
