#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_SYNC_TESTS_VIVA_SYNC_BENCH_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_SYNC_TESTS_VIVA_SYNC_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"

enum {
    BENCH_NOON = 1796032800,
    BENCH_SUMMER_NOON = 1784106000,
    BENCH_HOUR = 3600,
    BENCH_DAY = 86400,
    BENCH_MINUTE = 60,
    BENCH_EVENING = BENCH_NOON + 8 * BENCH_HOUR,
    BENCH_WALLET = 1001,
    BENCH_SYSTEM = 3,
    BENCH_FOREIGN_COUNT = 74,
    BENCH_RUN_WANTED = OUTSIDE_FOREIGN_POS_ITEM_DROPPED + 1,
    BENCH_CAL_DRAFT = 0,
    BENCH_CAL_PUBLISHED = 1,
    BENCH_CAL_COMPLETED = 2,
    BENCH_LIFE_S = 3600,
    SCENE_CALLS_CAP = 4096
};

typedef struct scene_call {
    int64_t at_utc;
    uint16_t operation;
    uint8_t outcome;
    uint8_t reserved;
    uint32_t call;
    viva_arg arg;
} scene_call;

typedef void (*scene_answer)(scene_call *call, viva_ended *ended);

bool viva_sync_bench_reset(void);
evtest_kit *viva_sync_bench_kit(void);
const viva_sync_sync *viva_sync_bench_sync(void);
const outside_money_money *viva_sync_bench_money(void);
const outside_venue_venue *viva_sync_bench_venue(void);
bool viva_sync_bench_preset(const viva_sync_sync *image);
bool bench_edit(void (*change)(viva_sync_sync *image));
void viva_sync_bench_at(int64_t now_s);
int64_t bench_now(void);
void viva_sync_bench_refusing(bool enabled);

evtest_rc viva_sync_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
bool viva_sync_bench_account_keys(uint8_t keys);
evtest_rc viva_sync_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc viva_sync_bench_step(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc bench_kit_step(uint16_t kind, const void *bytes, uint32_t length);
evtest_rc viva_sync_bench_start(void);

uint32_t viva_sync_bench_outputs(void);
uint16_t bench_output_kind(uint32_t index);
uint64_t viva_sync_bench_output_seq(uint16_t kind);
bool viva_sync_bench_output(uint16_t kind, void *into, uint32_t length);
bool viva_sync_bench_kinds(const uint16_t *kinds, uint32_t count);

viva_arg viva_sync_bench_arg(int64_t now_s);
viva_done viva_sync_bench_done(uint8_t answer, uint8_t flags, uint32_t rows);
viva_done_token bench_token(uint32_t expires_in_s);
bool bench_started(uint32_t call, uint16_t operation, const viva_arg *arg);
bool viva_sync_bench_in_flight(uint16_t operation, const viva_arg *arg);
bool bench_call(uint16_t operation);
bool bench_ended(const viva_ended *ended);
viva_ended bench_ending(uint8_t note, uint8_t outcome, const void *done);
bool viva_sync_bench_finish(const viva_done *done, uint8_t outcome);
bool bench_finish_rows(uint32_t rows);
bool bench_limited(uint16_t retry_after_s);
outcall_done bench_outcall_done(uint8_t outcome, const void *done);
evtest_rc bench_answer(uint8_t outcome, const void *done);
bool bench_tick(uint32_t missed);
evtest_rc viva_sync_bench_tick_deliver(uint32_t missed);
bool viva_sync_bench_ticks(uint32_t count);
bool bench_run_wanted(uint8_t adapter);
bool bench_pull_again(uint16_t operation, const viva_arg *arg);
bool viva_sync_bench_quiet(void);
viva_started bench_chosen(void);
bool bench_pick_in(uint32_t seconds, viva_started *started);
uint16_t bench_picked_in(uint32_t seconds);
evtest_rc viva_sync_bench_refusal(uint64_t origin_seq, uint16_t origin_system);
evtest_rc viva_sync_bench_opened(int32_t night);
evtest_rc viva_sync_bench_rejected(int32_t night);

bool bench_mark(int64_t up_to_utc);
bool viva_sync_bench_sale(uint32_t number, int64_t ins_utc);
bool viva_sync_bench_wallet(uint64_t wallet, uint8_t primary);
bool viva_sync_bench_txn(uint32_t number, int64_t created_utc);
bool bench_cal_event(uint8_t tag, int64_t start_utc, int64_t end_utc, uint8_t status);
int32_t bench_night(int64_t utc);

bool viva_sync_scene_open(void);
viva_sync_sync *viva_sync_scene_state(void);
void viva_sync_scene_fold(const ev_entry *entry, const void *payload, int64_t now_s);
void scene_tick(int64_t now_s, uint32_t missed, scene_answer answer);
void viva_sync_scene_run(int64_t from_s, int64_t to_s, int64_t step_s, scene_answer answer);
uint32_t viva_sync_scene_count(void);
const scene_call *scene_nth(uint32_t nth);
uint32_t viva_sync_scene_between(uint16_t operation, int64_t from_s, int64_t to_s);
uint32_t scene_passes_between(int64_t from_s, int64_t to_s);

#endif
