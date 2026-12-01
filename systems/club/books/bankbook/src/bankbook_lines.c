#include <string.h>

#include "systems/club/books/bankbook/src/bankbook_internal.h"
#include "systems/club/invoices/invoices/invoices.h"

const bankbook_line_t *bankbook_line(const bankbook_slice_t *slice, uint32_t line) {
    const bankbook_line_rec_t *record = bankbook_line_rec(slice, line);
    return record != NULL ? &record->line : NULL;
}

bool bankbook_line_euro(const bankbook_slice_t *slice, uint32_t line, int64_t *euro) {
    const bankbook_line_t *held = bankbook_line(slice, line);
    const bankbook_account_t *account;
    if (held == NULL || euro == NULL) return false;
    account = bankbook_account(slice, held->account);
    if (account == NULL) return false;
    return invoices_to_euro(held->amount_cents, account->currency, euro);
}

uint32_t bankbook_line_by_ref(const bankbook_slice_t *slice, uint8_t account, const uint8_t bank_ref[BANKBOOK_REF_BYTES],
                              bool aggregate) {
    uint32_t used, position;
    if (slice == NULL || bank_ref == NULL) return 0;
    used = bankbook_lines_used(slice);
    for (position = 0; position < used; position++) {
        const bankbook_line_t *line = &slice->lines[position].line;
        bool line_aggregate = (line->flags & BANKBOOK_LINE_AGGREGATE) != 0;
        if (line->account != account || line_aggregate != aggregate) continue;
        if (memcmp(line->bank_ref, bank_ref, BANKBOOK_REF_BYTES) == 0) return position + 1u;
    }
    return 0;
}

static int compare_lines(const bankbook_line_t *left, const bankbook_line_t *right) {
    if (left->booked_day != right->booked_day) return left->booked_day < right->booked_day ? -1 : 1;
    if (left->account != right->account) return left->account < right->account ? -1 : 1;
    if (left->statement != right->statement) return left->statement < right->statement ? -1 : 1;
    if (left->seq != right->seq) return left->seq < right->seq ? -1 : 1;
    if (left->line != right->line) return left->line < right->line ? -1 : 1;
    return 0;
}

static bool in_window(const bankbook_line_t *line, uint8_t account, int32_t from_day, int32_t to_day) {
    if (account != 0 && line->account != account) return false;
    return line->booked_day >= from_day && line->booked_day <= to_day;
}

static const bankbook_line_t *next_after(const bankbook_slice_t *slice, const bankbook_line_t *previous,
                                         uint8_t account, int32_t from_day, int32_t to_day) {
    const bankbook_line_t *best = NULL;
    uint32_t used = bankbook_lines_used(slice), position;
    for (position = 0; position < used; position++) {
        const bankbook_line_t *line = &slice->lines[position].line;
        if (!in_window(line, account, from_day, to_day)) continue;
        if (previous != NULL && compare_lines(line, previous) <= 0) continue;
        if (best == NULL || compare_lines(line, best) < 0) best = line;
    }
    return best;
}

static size_t count_window(const bankbook_slice_t *slice, uint8_t account, int32_t from_day, int32_t to_day) {
    uint32_t used = bankbook_lines_used(slice), position;
    size_t count = 0;
    for (position = 0; position < used; position++) {
        if (in_window(&slice->lines[position].line, account, from_day, to_day)) count++;
    }
    return count;
}

size_t bankbook_lines_between(const bankbook_slice_t *slice, uint8_t account, int32_t from_day, int32_t to_day,
                              size_t skip, uint32_t *out, size_t cap, size_t *matched) {
    const bankbook_line_t *line = NULL;
    size_t rank, written = 0;
    if (matched != NULL) *matched = 0;
    if (slice == NULL || matched == NULL || (out == NULL && cap > 0) || from_day > to_day) return 0;
    *matched = count_window(slice, account, from_day, to_day);
    for (rank = 0; rank < *matched && written < cap; rank++) {
        line = next_after(slice, line, account, from_day, to_day);
        if (line == NULL) break;
        if (rank >= skip) out[written++] = line->line;
    }
    return written;
}

core_str_t bankbook_text(const bankbook_slice_t *slice, uint32_t line, uint8_t field) {
    const bankbook_line_rec_t *record = bankbook_line_rec(slice, line);
    core_str_t empty = {NULL, 0};
    core_str_t text;
    const bankbook_text_ref_t *ref;
    if (record == NULL || field < BANKBOOK_TEXT_NAME || field > BANKBOOK_TEXT_PARTY_ACCOUNT) return empty;
    ref = &record->refs[field - 1u];
    if (!bankbook_ref_complete(ref) || ref->at > (uint32_t)BANKBOOK_POOL_BYTES - ref->declared) return empty;
    text.ptr = (const char *)(slice->pool + ref->at);
    text.len = ref->received;
    return text;
}
