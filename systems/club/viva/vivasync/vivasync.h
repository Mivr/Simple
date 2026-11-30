#ifndef VIVASYNC_H
#define VIVASYNC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/wallet/wallet.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/viva/vivawire/vivawire.h"

enum {
    VIVA_TICK_MAX_EMIT = 2,
    VIVA_DONE_MAX_EMIT = 2,
    VIVA_SPACING_S = 2,
    VIVA_CLOCK_BACK_S = 5,
    VIVA_RUNNING_S = 300,
    VIVA_IDLE_S = 1800,
    VIVA_SETTLE_S = 21600,
    VIVA_PASS_NIGHTS_MAX = 3,
    VIVA_WINDOW_MAX_S = 86400,
    VIVA_WINDOW_MIN_S = 1800,
    VIVA_WINDOW_GROW_ROWS = 100,
    VIVA_WALLETS_S = 900,
    VIVA_BENEFICIARIES_S = 21600,
    VIVA_ACCOUNT_S = 1800,
    VIVA_ACCOUNT_OFF_S = 21600,
    VIVA_ACCOUNT_OVERLAP_S = 86400,
    VIVA_ACCOUNT_PAGES_MAX = 20,
    VIVA_ACTIVE_S = 1800,
    VIVA_EVENT_LEAD_S = 3600,
    VIVA_EVENT_TAIL_S = 3600,
    VIVA_RETRY_BASE_S = 60,
    VIVA_RETRY_CAP_S = 900,
    VIVA_LIMITED_BASE_S = 10,
    VIVA_RETRY_AFTER_MAX_S = 3600,
    VIVA_GIVE_UP_S = 60,
    VIVA_CONFIG_RETRY_S = 900,
    VIVA_FAILING_S = 86400,
    VIVA_STREAK_MAX = 8,
    VIVA_SLICE = CLUB_SLICE_VIVA + 0
};

typedef struct {
    viva_arg_t arg;
    uint32_t call;
    uint16_t op;
    uint8_t last_outcome;
    uint8_t fail_streak;
    int64_t started_utc;
    int64_t retry_at_utc;
    int64_t config_retry_utc;
    int64_t last_ok_utc;
    int64_t last_failure_utc;
    int64_t failing_since_utc;
    int64_t pass_started_utc;
    int64_t pass_from_utc;
    int64_t pass_to_utc;
    int64_t pass_cursor_utc;
    int64_t wallets_done_utc;
    int64_t beneficiaries_done_utc;
    int64_t account_done_utc;
    int64_t account_off_until_utc;
    int64_t account_from_utc;
    uint32_t window_s;
    uint32_t skipped;
    uint32_t account_page;
    uint32_t reserved;
    uint8_t not_configured;
    uint8_t account_off;
    uint8_t pass_active;
    uint8_t pass_wanted;
    uint8_t wallets_wanted;
    uint8_t beneficiaries_wanted;
    uint8_t account_active;
    uint8_t account_wanted;
    uint8_t limited_streak;
    uint8_t reserved2[7];
} viva_slice_t;

_Static_assert(offsetof(viva_slice_t, call) == 56, "viva_slice_t has no implicit padding");
_Static_assert(offsetof(viva_slice_t, started_utc) == 64, "viva_slice_t has no implicit padding");
_Static_assert(offsetof(viva_slice_t, window_s) == 184, "viva_slice_t has no implicit padding");
_Static_assert(offsetof(viva_slice_t, not_configured) == 200, "viva_slice_t has no implicit padding");
_Static_assert(offsetof(viva_slice_t, reserved2) == 209, "viva_slice_t has no implicit padding");
_Static_assert(sizeof(viva_slice_t) == 216, "the viva sync slice is 216 bytes");

void viva_fold(void *slice, const ev_t *event);
void viva_react_tick(const void *const *slices, const ev_t *event, rx_emit_t *out);
void viva_react_done(const void *const *slices, const ev_t *event, rx_emit_t *out);

extern const club_module_t vivasync_module;
extern const club_adapter_t viva_adapter;

bool viva_status(const void *sync_slice, club_sync_status_t *out);
bool viva_running(const viva_slice_t *sync, const cardpay_slice_t *cardpay, const cal_slice_t *cal, int64_t now_utc);
bool viva_pick(const viva_slice_t *sync, const cardpay_slice_t *cardpay, const wallet_slice_t *wallet,
               const cal_slice_t *cal, int64_t now_utc, viva_started_t *out);
int64_t viva_pass_mark(int64_t pass_to_utc, int64_t pass_started_utc);
bool viva_failing_due(const viva_slice_t *sync, int64_t now_utc);
void viva_failing_subject(int64_t failing_since_utc, uint8_t subject[CLUB_ID_BYTES]);
#endif
