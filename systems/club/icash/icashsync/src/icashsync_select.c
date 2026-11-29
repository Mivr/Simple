#include <string.h>

#include "systems/club/icash/icashsync/src/icashsync_internal.h"

bool icash_status(const void *sync_slice, club_sync_status_t *out) {
    const icash_slice_t *s = sync_slice;
    if (s == NULL || out == NULL) return false;
    memset(out, 0, sizeof *out);
    out->last_ok_utc = s->last_ok_utc;
    out->last_failure_utc = s->last_failure_utc;
    out->waiting_changes = s->waiting;
    out->failed_changes = s->failed;
    out->last_outcome = s->last_outcome;
    out->in_flight = s->op != ICASH_OP_NONE ? 1 : 0;
    out->skipped_records = s->skipped < UINT16_MAX ? (uint16_t)s->skipped : (uint16_t)UINT16_MAX;
    return true;
}

static bool event_open(const cal_event_core_t *core, int64_t now) {
    if (core->brand == 0) return false;
    if (core->status != ICASH_CAL_PUBLISHED && core->status != ICASH_CAL_COMPLETED) return false;
    return now >= core->start_utc - ICASH_EVENT_LEAD_S && now < core->end_utc + ICASH_EVENT_TAIL_S;
}

static bool calendar_open(const cal_slice_t *cal, int64_t now) {
    const cal_entry_t *found[ICASH_EVENTS_SCAN];
    size_t count, index;
    if (now == INT64_MAX) return false;
    count = cal_events_between(cal, now, now + 1, found, ICASH_EVENTS_SCAN);
    for (index = 0; index < count; index++) {
        if (event_open(&found[index]->core, now)) return true;
    }
    return false;
}

bool icash_running(const icash_slice_t *sync, const cal_slice_t *cal, int64_t now_utc) {
    if (sync == NULL) return false;
    if (sync->newest_utc > 0 && now_utc - sync->newest_utc < ICASH_ACTIVE_S) return true;
    return cal != NULL && calendar_open(cal, now_utc);
}

static bool fetched_as(const icash_slice_t *s, uint32_t receipt, bool (*settles)(uint8_t status)) {
    uint32_t index;
    for (index = 0; index < ICASH_FETCHED_CAP; index++) {
        if (s->fetched[index].receipt == receipt && settles(s->fetched[index].status)) return true;
    }
    return false;
}

static bool settles_a_completed_row(uint8_t status) {
    return status == SALES_STATUS_COMPLETE || status == ICASH_FETCHED_SKIPPED;
}

static bool settles_a_left_open_receipt(uint8_t status) {
    return status != SALES_STATUS_OPEN;
}

static bool complete_in_sales(const sales_slice_t *sales, uint32_t receipt) {
    const sales_kept_t *kept = sales_receipt(sales, receipt);
    return kept != NULL && kept->status == SALES_STATUS_COMPLETE;
}

bool icash_needs_fetch(const icash_slice_t *sync, const sales_slice_t *sales, uint32_t receipt, uint8_t status) {
    if (sync == NULL || sales == NULL || receipt == 0 || icash_is_queued(sync, receipt)) return false;
    if (status == SALES_STATUS_COMPLETE) {
        return !complete_in_sales(sales, receipt) && !fetched_as(sync, receipt, settles_a_completed_row);
    }
    if (status == SALES_STATUS_OPEN) return !fetched_as(sync, receipt, settles_a_left_open_receipt);
    return false;
}
