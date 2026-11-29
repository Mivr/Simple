#ifndef KEYSYNC_TESTS_KSFX_H
#define KEYSYNC_TESTS_KSFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "systems/club/access/keysync/keysync.h"
#include "systems/club/base/hub/hub.h"

enum { KSFX_T0 = 1764964800, KSFX_SIGNALS_CAP = 64 };

hub_rc_t ksfx_open(void);
const keysync_slice_t *ksfx_slice(void);
hub_rc_t ksfx_run(const ev_t *input);
size_t ksfx_n_signals(void);
const ev_t *ksfx_signal(size_t at);
size_t ksfx_count(uint16_t type);
size_t ksfx_facts_seen(void);
size_t ksfx_signals_lost(void);
hub_rc_t ksfx_replay_log(void);

ev_t ksfx_event(uint16_t type, const void *payload, size_t n);
ev_t ksfx_tick(int64_t now_utc);
ev_t ksfx_sync_now(uint8_t adapter);
ev_t ksfx_wanted(int64_t now_utc, uint8_t reason);
ev_t ksfx_done(uint32_t call, uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, int64_t now_utc);

hub_rc_t ksfx_tick_at(int64_t now_utc);
hub_rc_t ksfx_want_at(int64_t now_utc, uint8_t reason);
hub_rc_t ksfx_answer(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, int64_t now_utc);
bool ksfx_started(keysync_started_t *out);
bool ksfx_ended(keysync_ended_t *out);
bool ksfx_net_wanted(club_net_wanted_t *out);

typedef struct {
    int64_t from_utc;
    int64_t to_utc;
    uint8_t outcome;
    uint16_t retry_after_s;
    size_t wanted_per_s;
} ksfx_plan_t;

size_t ksfx_simulate(const ksfx_plan_t *plan, int64_t *starts, size_t cap);

size_t ksfx_react(const keysync_slice_t *s, const ev_t *input, ev_t *out, uint8_t cap);
#endif
