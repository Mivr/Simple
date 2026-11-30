#ifndef ICASHSYNC_H
#define ICASHSYNC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/icash/icashwire/icashwire.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/pos/catalog/catalog.h"

enum {
    ICASH_QUEUE_CAP = 512,
    ICASH_FETCHED_CAP = 256,
    ICASH_OPEN_SCAN = 256,
    ICASH_MAX_EMIT = 3,
    ICASH_CATALOG_S = 600,
    ICASH_RECEIPTS_RUNNING_S = 120,
    ICASH_RECEIPTS_IDLE_S = 900,
    ICASH_SIDE_PASS_S = 600,
    ICASH_OVERLAP_S = 1800,
    ICASH_COMPLETE_LAG_S = 120,
    ICASH_ACTIVE_S = 1800,
    ICASH_EVENT_LEAD_S = 3600,
    ICASH_EVENT_TAIL_S = 3600,
    ICASH_RETRY_BASE_S = 60,
    ICASH_RETRY_CAP_S = 900,
    ICASH_LIMITED_BASE_S = 10,
    ICASH_DETAIL_BUDGET = 900,
    ICASH_DETAIL_WINDOW_S = 3600,
    ICASH_DETAIL_PAUSE_S = 600,
    ICASH_GIVE_UP_S = 60,
    ICASH_CONFIG_RETRY_S = 900,
    ICASH_CLOCK_BACK_S = 5,
    ICASH_PULL_PAGES_MAX = 8,
    ICASH_GROUP_PAGES_MAX = 2,
    ICASH_PASS_PAGES_MAX = 20,
    ICASH_SIDE_PAGES_MAX = 10,
    ICASH_RELOGINS_MAX = 3,
    ICASH_HEAD_ATTEMPTS_MAX = 3,
    ICASH_RETRY_AFTER_MAX_S = 3600,
    ICASH_SLICE = CLUB_SLICE_ICASH + 0
};

enum { ICASH_PHASE_GROUPS = 0, ICASH_PHASE_ITEMS = 1 };

typedef struct {
    uint32_t receipt;
    uint8_t status;
    uint8_t reserved[3];
} icash_fetched_t;

typedef struct {
    icash_arg_t arg;
    uint32_t call;
    uint16_t op;
    uint8_t last_outcome;
    uint8_t fail_streak;
    int64_t started_utc;
    int64_t retry_at_utc;
    int64_t config_retry_utc;
    int64_t last_ok_utc;
    int64_t last_failure_utc;
    int64_t pull_started_utc;
    int64_t pull_done_utc;
    int64_t pass_started_utc;
    int64_t pass_from_utc;
    int64_t mark_utc;
    int64_t newest_utc;
    int64_t deleted_started_utc;
    int64_t deleted_from_utc;
    int64_t open_started_utc;
    int64_t detail_window_utc;
    int64_t detail_pause_utc;
    uint32_t pull_offset;
    uint32_t pull_prev;
    uint32_t pull_count;
    uint32_t pass_offset;
    uint32_t deleted_offset;
    uint32_t open_offset;
    uint32_t open_prev;
    uint32_t detail_calls;
    uint32_t waiting;
    uint32_t failed;
    uint32_t skipped;
    uint32_t n_rejected;
    uint16_t queue_head;
    uint16_t queue_len;
    uint16_t fetched_next;
    uint8_t limited_streak;
    uint8_t not_configured;
    uint8_t pull_active;
    uint8_t pull_wanted;
    uint8_t pull_before_push;
    uint8_t sort_off;
    uint8_t pull_unsorted;
    uint8_t pass_active;
    uint8_t pass_wanted;
    uint8_t pass_overflow;
    uint8_t deleted_active;
    uint8_t deleted_wanted;
    uint8_t open_active;
    uint8_t open_wanted;
    uint8_t open_unsorted;
    uint8_t relogins;
    uint8_t head_attempts;
    uint8_t pull_phase;
    uint8_t groups_listed;
    uint8_t groups_before_push;
    uint8_t reserved[6];
    uint32_t queue[ICASH_QUEUE_CAP];
    icash_fetched_t fetched[ICASH_FETCHED_CAP];
} icash_slice_t;

_Static_assert(sizeof(icash_fetched_t) == 8, "icash_fetched_t is 8 bytes");
_Static_assert(offsetof(icash_slice_t, call) == 56, "icash_slice_t has no implicit padding");
_Static_assert(offsetof(icash_slice_t, started_utc) == 64, "icash_slice_t has no implicit padding");
_Static_assert(offsetof(icash_slice_t, pull_offset) == 192, "icash_slice_t has no implicit padding");
_Static_assert(offsetof(icash_slice_t, queue_head) == 240, "icash_slice_t has no implicit padding");
_Static_assert(offsetof(icash_slice_t, pull_phase) == 263, "icash_slice_t has no implicit padding");
_Static_assert(offsetof(icash_slice_t, reserved) == 266, "icash_slice_t has no implicit padding");
_Static_assert(offsetof(icash_slice_t, queue) == 272, "icash_slice_t has no implicit padding");
_Static_assert(offsetof(icash_slice_t, fetched) == 2320, "icash_slice_t has no implicit padding");
_Static_assert(sizeof(icash_slice_t) == 4368, "the icash sync slice is 4368 bytes");

void icash_fold(void *slice, const ev_t *event);
void icash_react(const void *const *slices, const ev_t *event, rx_emit_t *out);

extern const club_module_t icashsync_module;
extern const club_adapter_t icash_adapter;

bool icash_status(const void *sync_slice, club_sync_status_t *out);
bool icash_running(const icash_slice_t *sync, const cal_slice_t *cal, int64_t now_utc);
bool icash_pick(const icash_slice_t *sync, const pos_slice_t *catalog, const sales_slice_t *sales,
                const cal_slice_t *cal, int64_t now_utc, icash_started_t *out);
bool icash_needs_fetch(const icash_slice_t *sync, const sales_slice_t *sales, uint32_t receipt, uint8_t status);
uint32_t icash_queue_head(const icash_slice_t *sync);
uint32_t icash_queue_len(const icash_slice_t *sync);
uint32_t icash_skipped(const icash_slice_t *sync);
#endif
