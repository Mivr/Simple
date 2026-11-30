#include "lib/fmt/eutime/eutime.h"
#include "systems/club/notify/alerts/src/notify_internal.h"

static bool filter_ok(const notify_filter_t *filter) {
    if (filter->show < NOTIFY_SHOW_OPEN || filter->show > NOTIFY_SHOW_ALL) return false;
    if (!notify_all_zero(filter->reserved, sizeof filter->reserved)) return false;
    return filter->from_day <= filter->to_day;
}

static bool record_matches(const notify_record_t *record, const notify_filter_t *filter) {
    int32_t day;
    if ((filter->show & record->state) == 0) return false;
    day = eutime_local_day(record->raised_utc, CLUB_UTC_OFFSET_S);
    return day >= filter->from_day && day <= filter->to_day;
}

static size_t list_matches(const notify_slice_t *slice, const notify_filter_t *filter, size_t skip,
                           uint32_t *out, size_t cap, size_t *matched) {
    uint32_t notification = slice->n_records < NOTIFY_CAP ? slice->n_records : NOTIFY_CAP;
    size_t written = 0;
    size_t found = 0;
    for (; notification >= 1u; notification--) {
        if (!record_matches(&slice->records[notification - 1u], filter)) continue;
        if (found >= skip && written < cap) out[written++] = notification;
        found++;
    }
    *matched = found;
    return written;
}

size_t notify_list(const notify_slice_t *slice, const notify_filter_t *filter, size_t skip, uint32_t *out,
                   size_t cap, size_t *matched) {
    size_t found = 0;
    size_t written = 0;
    if (slice != NULL && filter != NULL && filter_ok(filter) && (out != NULL || cap == 0)) {
        written = list_matches(slice, filter, skip, out, cap, &found);
    }
    if (matched != NULL) *matched = found;
    return written;
}
