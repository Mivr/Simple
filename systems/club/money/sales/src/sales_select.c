#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/sales/src/sales_internal.h"

const sales_night_t *sales_night(const sales_slice_t *s, int32_t night) {
    uint32_t at;
    if (s == NULL) return NULL;
    at = sales_night_index(s, night);
    return at == SALES_NIGHT_ABSENT ? NULL : &s->nights[at];
}

size_t sales_nights_between(const sales_slice_t *s, int32_t from_night, int32_t to_night, const sales_night_t **out,
                            size_t cap) {
    uint32_t at, used;
    size_t count = 0;
    if (s == NULL || out == NULL || cap == 0 || from_night > to_night) return 0;
    used = sales_nights_used(s);
    for (at = sales_night_lower_bound(s, from_night); at < used && count < cap; at++) {
        if (s->nights[at].night > to_night) break;
        out[count++] = &s->nights[at];
    }
    return count;
}

bool sales_night_final(const sales_slice_t *s, int32_t night) {
    const sales_night_t *record;
    if (s == NULL || !sales_night_in_range(night)) return false;
    record = sales_night(s, night);
    if (record != NULL && record->source == SALES_SOURCE_TOTALS) return true;
    return s->taken_up_to_utc >= eutime_night_start_utc(night + 1, CLUB_UTC_OFFSET_S);
}

bool sales_nights_full(const sales_slice_t *s) {
    return s != NULL && s->n_nights == SALES_NIGHTS_CAP;
}

int64_t sales_taken_up_to(const sales_slice_t *s) {
    return s == NULL ? 0 : s->taken_up_to_utc;
}

const sales_kept_t *sales_receipt(const sales_slice_t *s, uint32_t receipt) {
    uint32_t at;
    if (s == NULL) return NULL;
    at = sales_kept_index(s, receipt);
    return at == SALES_KEPT_ABSENT ? NULL : &s->kept[at];
}

static void insert_lowest(uint32_t *out, size_t *count, size_t cap, uint32_t receipt) {
    size_t at = *count < cap ? *count : cap;
    if (at == cap && receipt >= out[cap - 1u]) return;
    if (at == cap) at = cap - 1u;
    while (at > 0 && out[at - 1u] > receipt) {
        out[at] = out[at - 1u];
        at--;
    }
    out[at] = receipt;
    if (*count < cap) (*count)++;
}

size_t sales_open_receipts(const sales_slice_t *s, uint32_t *out, size_t cap) {
    uint32_t at;
    size_t count = 0;
    if (s == NULL || out == NULL || cap == 0) return 0;
    for (at = 0; at < SALES_KEPT_CAP; at++) {
        const sales_kept_t *kept = &s->kept[at];
        if (kept->receipt != 0 && kept->status == SALES_STATUS_OPEN) insert_lowest(out, &count, cap, kept->receipt);
    }
    return count;
}

int32_t sales_frozen_up_to(const sales_slice_t *s) {
    return s == NULL ? 0 : s->frozen_up_to_night;
}

static bool comes_before(const sales_kept_t *earlier, const sales_kept_t *later) {
    if (earlier->complete_utc != later->complete_utc) return earlier->complete_utc < later->complete_utc;
    return earlier->receipt < later->receipt;
}

static void insert_earliest(const sales_kept_t **out, size_t *count, size_t cap, const sales_kept_t *kept) {
    size_t at = *count < cap ? *count : cap;
    if (at == cap && !comes_before(kept, out[cap - 1u])) return;
    if (at == cap) at = cap - 1u;
    while (at > 0 && comes_before(kept, out[at - 1u])) {
        out[at] = out[at - 1u];
        at--;
    }
    out[at] = kept;
    if (*count < cap) (*count)++;
}

size_t sales_night_receipts(const sales_slice_t *s, int32_t night, const sales_kept_t **out, size_t cap) {
    uint32_t at;
    size_t count = 0;
    if (s == NULL || out == NULL || cap == 0 || !sales_night_in_range(night)) return 0;
    for (at = 0; at < SALES_KEPT_CAP; at++) {
        const sales_kept_t *kept = &s->kept[at];
        if (kept->receipt != 0 && kept->night == night && kept->status == SALES_STATUS_COMPLETE) {
            insert_earliest(out, &count, cap, kept);
        }
    }
    return count;
}
