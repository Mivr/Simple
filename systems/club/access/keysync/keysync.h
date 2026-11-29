#ifndef KEYSYNC_H
#define KEYSYNC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    KEYSYNC_PERIOD_S = 3600,
    KEYSYNC_TRIGGER_GAP_S = 60,
    KEYSYNC_BACKOFF_FIRST_S = 60,
    KEYSYNC_BACKOFF_MAX_S = 900,
    KEYSYNC_DEADLINE_MS = 10000,
    KEYSYNC_MAX_EMIT = 2,
    KEYSYNC_TYPE_VERSION = 1
};

enum {
    KEYSYNC_WANTED = CLUB_BASE_ACCESS + CLUB_COMMANDS_AT,
    KEYSYNC_ASKED = CLUB_BASE_ACCESS + CLUB_SIGNALS_AT,
    KEYSYNC_STARTED,
    KEYSYNC_ENDED
};

typedef enum {
    KEYSYNC_REASON_SCHEDULE = 1,
    KEYSYNC_REASON_START = 2,
    KEYSYNC_REASON_UNKNOWN_KEY = 3,
    KEYSYNC_REASON_NO_KEYS = 4,
    KEYSYNC_REASON_MANUAL = 5
} keysync_reason_t;

typedef struct {
    int64_t now_utc;
    uint8_t reason;
    uint8_t reserved[7];
} keysync_wanted_t;

typedef struct {
    uint8_t reason;
    uint8_t reserved[7];
} keysync_asked_t;

typedef struct {
    uint32_t call;
    uint8_t reason;
    uint8_t reserved[3];
    int64_t started_utc;
} keysync_started_t;

typedef struct {
    uint32_t call;
    uint8_t outcome;
    uint8_t n_keys;
    uint8_t n_skipped;
    uint8_t n_dropped;
    uint16_t http_status;
    uint8_t doc_rc;
    uint8_t reserved;
    uint16_t retry_after_s;
    uint8_t reserved2[2];
    int64_t ended_utc;
} keysync_ended_t;

typedef struct {
    uint32_t last_call;
    uint32_t in_flight;
    int64_t started_utc;
    int64_t last_ok_utc;
    int64_t last_failure_utc;
    uint32_t fetches;
    uint32_t failed_fetches;
    uint16_t last_http_status;
    uint8_t last_outcome;
    uint8_t failures;
    uint8_t asked;
    uint8_t reason;
    uint8_t n_keys;
    uint8_t n_skipped;
    uint16_t retry_after_s;
    uint8_t reserved[6];
} keysync_slice_t;

_Static_assert(sizeof(keysync_wanted_t) == 16, "access.keys_wanted payload is 16 bytes");
_Static_assert(offsetof(keysync_wanted_t, reason) == 8, "keysync_wanted_t has no implicit padding");
_Static_assert(sizeof(keysync_asked_t) == 8, "access.fetch_asked payload is 8 bytes");
_Static_assert(sizeof(keysync_started_t) == 16, "access.fetch_started payload is 16 bytes");
_Static_assert(offsetof(keysync_started_t, started_utc) == 8, "keysync_started_t has no implicit padding");
_Static_assert(sizeof(keysync_ended_t) == 24, "access.fetch_ended payload is 24 bytes");
_Static_assert(offsetof(keysync_ended_t, http_status) == 8, "keysync_ended_t has no implicit padding");
_Static_assert(offsetof(keysync_ended_t, doc_rc) == 10, "keysync_ended_t has no implicit padding");
_Static_assert(offsetof(keysync_ended_t, retry_after_s) == 12, "keysync_ended_t has no implicit padding");
_Static_assert(offsetof(keysync_ended_t, ended_utc) == 16, "keysync_ended_t has no implicit padding");
_Static_assert(sizeof(keysync_slice_t) == 56, "the access sync slice is 56 bytes");
_Static_assert(offsetof(keysync_slice_t, started_utc) == 8, "keysync_slice_t has no implicit padding");
_Static_assert(offsetof(keysync_slice_t, fetches) == 32, "keysync_slice_t has no implicit padding");
_Static_assert(offsetof(keysync_slice_t, last_http_status) == 40, "keysync_slice_t has no implicit padding");
_Static_assert(offsetof(keysync_slice_t, n_skipped) == 47, "keysync_slice_t has no implicit padding");
_Static_assert(offsetof(keysync_slice_t, retry_after_s) == 48, "keysync_slice_t has no implicit padding");
_Static_assert(KEYSYNC_MAX_EMIT <= 3, "a sync reactor emits at most 3 events (wave2.md ruling 15)");

extern const club_module_t keysync_module;
extern const club_adapter_t access_adapter;

const ev_type_t *keysync_type(uint16_t id);

void keysync_fold(void *slice, const ev_t *e);
void keysync_react(const void *const *slices, const ev_t *e, rx_emit_t *out);

int64_t keysync_backoff_s(uint8_t failures);
int64_t keysync_wait_s(const keysync_slice_t *s);
bool keysync_due(const keysync_slice_t *s, int64_t now_utc);
bool keysync_may_trigger(const keysync_slice_t *s, int64_t now_utc);
bool keysync_status(const void *sync_slice, club_sync_status_t *out);

bool keysync_make_wanted(ev_t *command, int64_t now_utc, keysync_reason_t reason);
#endif
