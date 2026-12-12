#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_SYNC_VIVA_SYNC_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_SYNC_VIVA_SYNC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/outside/shared/outside_money/outside_money.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

enum {
    VIVA_SYNC_SERVICE = 1,
    VIVA_SYNC_ATTEMPTS = 1,
    VIVA_SYNC_BUDGET_MS = 15000,
    VIVA_SYNC_SPACING_S = 2,
    VIVA_SYNC_RUNNING_S = 300,
    VIVA_SYNC_IDLE_S = 1800,
    VIVA_SYNC_SETTLE_S = 21600,
    VIVA_SYNC_PASS_NIGHTS_MAX = 3,
    VIVA_SYNC_WINDOW_MAX_S = 86400,
    VIVA_SYNC_WINDOW_MIN_S = 1800,
    VIVA_SYNC_WINDOW_GROW_ROWS = 100,
    VIVA_SYNC_WALLETS_S = 900,
    VIVA_SYNC_BENEFICIARIES_S = 21600,
    VIVA_SYNC_ACCOUNT_S = 1800,
    VIVA_SYNC_ACCOUNT_OFF_S = 21600,
    VIVA_SYNC_ACCOUNT_OVERLAP_S = 86400,
    VIVA_SYNC_ACCOUNT_PAGES_MAX = 20,
    VIVA_SYNC_ACTIVE_S = 1800,
    VIVA_SYNC_EVENT_LEAD_S = 3600,
    VIVA_SYNC_EVENT_TAIL_S = 3600,
    VIVA_SYNC_RETRY_BASE_S = 60,
    VIVA_SYNC_RETRY_CAP_S = 900,
    VIVA_SYNC_LIMITED_BASE_S = 10,
    VIVA_SYNC_RETRY_AFTER_MAX_S = 3600,
    VIVA_SYNC_GIVE_UP_S = 60,
    VIVA_SYNC_CONFIG_RETRY_S = 900,
    VIVA_SYNC_FAILING_S = 86400,
    VIVA_SYNC_TOKEN_MARGIN_S = 120,
    VIVA_SYNC_STREAK_MAX = 8,
    VIVA_SYNC_ASKED_CAP = 4,
    VIVA_SYNC_PENDING_CAP = 4,
    VIVA_SYNC_RAISED_CAP = 64,
    VIVA_SYNC_EVENTS_SCAN = 16,
    VIVA_SYNC_UTC_OFFSET_S = 7200,
    VIVA_SYNC_CURRENCY_EUR = 978,
    VIVA_SYNC_ADAPTER = 4,
    VIVA_SYNC_SUBJECT_NIGHT_AT = 4,
    VIVA_SYNC_SUBJECT_USED_BYTES = 8,
    VIVA_SYNC_DATA_WAIT_MAX_S = 3600,
    VIVA_SYNC_SCRATCH_BYTES = 1024,
    VIVA_SYNC_UNKNOWN_TIME_WAIT_S = 60,
    VIVA_SYNC_NEED_NONE = 0
};

enum {
    VIVA_SYNC_COUNT_CALL = 0,
    VIVA_SYNC_COUNT_SPACING = 1,
    VIVA_SYNC_COUNT_RETRY = 2,
    VIVA_SYNC_COUNT_CONFIG = 3,
    VIVA_SYNC_COUNT_WALLETS = 4,
    VIVA_SYNC_COUNT_BENEFICIARIES = 5,
    VIVA_SYNC_COUNT_ACCOUNT = 6,
    VIVA_SYNC_COUNT_ACCOUNT_OFF = 7,
    VIVA_SYNC_COUNT_PASS_RUNNING = 8,
    VIVA_SYNC_COUNT_PASS_IDLE = 9,
    VIVA_SYNC_COUNT_TOKEN = 10,
    VIVA_SYNC_COUNTS = 11,
    VIVA_SYNC_FRESH_AGE = 1u << VIVA_SYNC_COUNTS
};

enum { VIVA_SYNC_OPERATION_NONE = 0 };

typedef struct viva_sync_asked {
    uint32_t call;
    uint16_t operation;
    uint8_t used;
    uint8_t reserved;
} viva_sync_asked;

typedef struct viva_sync_pending {
    uint64_t seq;
    int32_t night;
    uint32_t used;
} viva_sync_pending;

typedef struct viva_sync_sync {
    viva_arg arg;
    int64_t pass_started_utc;
    int64_t pass_from_utc;
    int64_t pass_to_utc;
    int64_t pass_cursor_utc;
    int64_t account_from_utc;
    uint32_t left_s[VIVA_SYNC_COUNTS];
    uint32_t failing_age_s;
    uint32_t call;
    uint32_t window_s;
    uint32_t skipped;
    uint32_t account_page;
    uint32_t n_raised;
    uint32_t n_ignored;
    int32_t failing_night;
    uint16_t fresh;
    uint16_t operation;
    uint8_t last_outcome;
    uint8_t fail_streak;
    uint8_t limited_streak;
    uint8_t not_configured;
    uint8_t account_off;
    uint8_t pass_active;
    uint8_t pass_wanted;
    uint8_t wallets_wanted;
    uint8_t beneficiaries_wanted;
    uint8_t account_active;
    uint8_t account_wanted;
    uint8_t failing;
    uint8_t night_known;
    uint8_t account_keys;
    uint8_t reserved[2];
    viva_sync_asked asked[VIVA_SYNC_ASKED_CAP];
    viva_sync_pending pending[VIVA_SYNC_PENDING_CAP];
    int32_t raised[VIVA_SYNC_RAISED_CAP];
    uint32_t wake_s;
    uint32_t wake_reserved;
} viva_sync_sync;

typedef struct viva_sync_state {
    viva_sync_sync sync;
} viva_sync_state;

typedef struct viva_sync_clock {
    int64_t now_utc;
    uint32_t step_s;
    uint32_t reserved;
} viva_sync_clock;

typedef struct viva_sync_world {
    const outside_money_money *money;
    const outside_venue_venue *venue;
    int64_t now_utc;
} viva_sync_world;

_Static_assert(sizeof(viva_sync_asked) == 8, "an asked call is 8 bytes");
_Static_assert(sizeof(viva_sync_pending) == 16, "a pending raise is 16 bytes");
_Static_assert(offsetof(viva_sync_sync, pass_started_utc) == 56, "viva_sync_sync has no implicit padding");
_Static_assert(offsetof(viva_sync_sync, left_s) == 96, "viva_sync_sync has no implicit padding");
_Static_assert(offsetof(viva_sync_sync, failing_age_s) == 140, "viva_sync_sync has no implicit padding");
_Static_assert(offsetof(viva_sync_sync, fresh) == 172, "viva_sync_sync has no implicit padding");
_Static_assert(offsetof(viva_sync_sync, last_outcome) == 176, "viva_sync_sync has no implicit padding");
_Static_assert(offsetof(viva_sync_sync, asked) == 192, "viva_sync_sync has no implicit padding");
_Static_assert(offsetof(viva_sync_sync, pending) == 224, "viva_sync_sync has no implicit padding");
_Static_assert(offsetof(viva_sync_sync, raised) == 288, "viva_sync_sync has no implicit padding");
_Static_assert(offsetof(viva_sync_sync, wake_s) == 544, "viva_sync_sync has no implicit padding");
_Static_assert(sizeof(viva_sync_sync) == 552, "the sync selector is 552 bytes");
_Static_assert(sizeof(viva_sync_state) == 552, "the module state is the selector");
_Static_assert(VIVA_SYNC_COUNTS < 16, "every count and the age have a fresh bit");

extern const ev_module viva_sync_module;

uint32_t viva_sync_left_after(const viva_sync_sync *sync, uint32_t count, uint32_t step_s);
bool viva_sync_pick(const viva_sync_sync *sync, const viva_sync_world *world, const viva_sync_clock *clock,
                    viva_started *chosen);
bool viva_sync_running(const viva_sync_world *world, int64_t now_utc);
int64_t viva_sync_pass_mark(int64_t pass_to_utc, int64_t pass_started_utc);
bool viva_sync_failing_due(const viva_sync_sync *sync);
void viva_sync_failing_subject(int32_t night, uint8_t subject[NOTIFY_SUBJECT_BYTES]);
bool viva_sync_raised(const viva_sync_sync *sync, int32_t night);
uint32_t viva_sync_in_flight(const viva_sync_sync *sync);
uint32_t viva_sync_need_s(const viva_sync_sync *sync, const viva_sync_world *reads, bool time_known);
clockwake_need viva_sync_need(const viva_sync_sync *sync, const outside_money_money *money, const outside_venue_venue *venue,
                              int64_t time_us);
clockwake_need viva_sync_need_view(const ev_view *view, int64_t time_us);

extern const clockwake_probe viva_sync_clock_probe;

#endif
