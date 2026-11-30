#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/vivasync/src/vivasync_internal.h"

bool viva_status(const void *sync_slice, club_sync_status_t *out) {
    const viva_slice_t *sync = sync_slice;
    if (sync == NULL || out == NULL) return false;
    memset(out, 0, sizeof *out);
    out->last_ok_utc = sync->last_ok_utc;
    out->last_failure_utc = sync->last_failure_utc;
    out->last_outcome = sync->last_outcome;
    out->in_flight = sync->op != VIVA_OP_NONE ? 1 : 0;
    out->skipped_records = sync->skipped < UINT16_MAX ? (uint16_t)sync->skipped : (uint16_t)UINT16_MAX;
    return true;
}

static bool event_open(const cal_event_core_t *core, int64_t now) {
    if (core->brand == 0) return false;
    if (core->status != VIVA_CAL_PUBLISHED && core->status != VIVA_CAL_COMPLETED) return false;
    return now >= core->start_utc - VIVA_EVENT_LEAD_S && now < core->end_utc + VIVA_EVENT_TAIL_S;
}

static bool calendar_open(const cal_slice_t *cal, int64_t now) {
    const cal_entry_t *found[VIVA_EVENTS_SCAN];
    size_t count, index;
    if (now <= INT64_MIN + VIVA_EVENT_TAIL_S || now >= INT64_MAX - VIVA_EVENT_LEAD_S - 1) return false;
    count = cal_events_between(cal, now - VIVA_EVENT_TAIL_S, now + VIVA_EVENT_LEAD_S + 1, found, VIVA_EVENTS_SCAN);
    for (index = 0; index < count; index++) {
        if (event_open(&found[index]->core, now)) return true;
    }
    return false;
}

static bool selling_lately(const cardpay_slice_t *cardpay, int64_t now) {
    int64_t newest = cardpay_newest_utc(cardpay);
    return newest > 0 && newest <= INT64_MAX - VIVA_ACTIVE_S && now < newest + VIVA_ACTIVE_S;
}

bool viva_running(const viva_slice_t *sync, const cardpay_slice_t *cardpay, const cal_slice_t *cal, int64_t now_utc) {
    if (sync == NULL) return false;
    if (cardpay != NULL && selling_lately(cardpay, now_utc)) return true;
    return cal != NULL && calendar_open(cal, now_utc);
}

int64_t viva_pass_mark(int64_t pass_to_utc, int64_t pass_started_utc) {
    int64_t settled;
    if (pass_to_utc <= 0 || pass_started_utc <= 0) return 0;
    settled = pass_started_utc - VIVA_SETTLE_S;
    if (pass_to_utc < settled) settled = pass_to_utc;
    if (settled <= 0) return 0;
    return eutime_night_start_utc(eutime_night(settled, CLUB_UTC_OFFSET_S), CLUB_UTC_OFFSET_S);
}

bool viva_failing_due(const viva_slice_t *sync, int64_t now_utc) {
    int64_t since;
    if (sync == NULL) return false;
    since = sync->failing_since_utc;
    if (since <= 0 || since > INT64_MAX - VIVA_FAILING_S) return false;
    return now_utc >= since + VIVA_FAILING_S;
}

void viva_failing_subject(int64_t failing_since_utc, uint8_t subject[CLUB_ID_BYTES]) {
    uint32_t night_bits;
    size_t position;
    if (subject == NULL) return;
    club_id_from_u32(subject, CLUB_ADAPTER_VIVA);
    night_bits = (uint32_t)eutime_night(failing_since_utc, CLUB_UTC_OFFSET_S);
    for (position = 0; position < VIVA_SUBJECT_NIGHT_BYTES; position++) {
        subject[VIVA_SUBJECT_NIGHT_AT + position] = (uint8_t)(night_bits >> (8u * position));
    }
}
