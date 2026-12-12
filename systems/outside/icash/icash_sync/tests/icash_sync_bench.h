#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_TESTS_ICASH_SYNC_BENCH_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_TESTS_ICASH_SYNC_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_sync/icash_sync.h"
#include "systems/outside/sync/catalog/sync_catalog.h"

enum {
    BENCH_NOON = 1830002400,
    BENCH_EVENING = BENCH_NOON + 6 * 3600,
    BENCH_CHANGE = 3,
    BENCH_REV = 2,
    BENCH_POS_ID = 4101,
    BENCH_KEY = 1,
    BENCH_GROUP = 12,
    BENCH_CATEGORY_CHANGE = 5,
    BENCH_SYSTEM = 3,
    BENCH_FOREIGN_COUNT = 74,
    BENCH_RUN_WANTED = OUTSIDE_FOREIGN_POS_ITEM_DROPPED + 1,
    BENCH_CAL_PUBLISHED = 1,
    BENCH_CAL_COMPLETED = 2,
    BENCH_CAL_CANCELLED = 3,
    BENCH_LONG = 100000,
    SCENE_CALLS_CAP = 4096
};

typedef struct scene_call {
    int64_t at_utc;
    uint16_t operation;
    uint16_t reserved;
    uint32_t call;
    icash_arg arg;
} scene_call;

typedef void (*scene_answer)(const scene_call *call, icash_ended *ended);

bool bench_reset(void);
evtest_kit *icash_sync_bench_kit(void);
const icash_sync_sync *bench_sync(void);
const outside_money_money *bench_money(void);
const outside_venue_venue *icash_sync_bench_venue(void);
bool bench_preset(const icash_sync_sync *image);
void icash_sync_bench_at(int64_t now_s);
int64_t icash_sync_bench_now(void);
void icash_sync_bench_refusing(bool enabled);

evtest_rc bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc icash_sync_bench_step(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc icash_sync_bench_kit_step(uint16_t kind, const void *bytes, uint32_t length);
evtest_rc icash_sync_bench_start(void);

uint32_t icash_sync_bench_outputs(void);
uint16_t icash_sync_bench_output_kind(uint32_t index);
bool bench_output(uint16_t kind, void *into, uint32_t length);
bool bench_kinds(const uint16_t *kinds, uint32_t count);

icash_arg bench_arg(int64_t now_s, uint32_t offset);
icash_done bench_done(uint8_t answer, uint8_t flags, uint32_t rows);
bool icash_sync_bench_started(uint32_t call, uint16_t operation, const icash_arg *arg);
bool bench_in_flight(uint16_t operation, const icash_arg *arg);
bool icash_sync_bench_ended(const icash_ended *ended);
icash_ended icash_sync_bench_ending(uint8_t note, uint8_t outcome, const icash_done *done);
bool bench_finish(const icash_done *done, uint8_t outcome);
bool icash_sync_bench_limited(uint16_t retry_after_s);
outcall_done icash_sync_bench_outcall_done(uint8_t outcome, const icash_done *done);
evtest_rc icash_sync_bench_answer(uint8_t outcome, const icash_done *done);
bool icash_sync_bench_tick(uint32_t missed);
evtest_rc bench_tick_deliver(uint32_t missed);
icash_listed bench_listed(uint8_t listing, const uint32_t *ids, uint8_t count, uint8_t flags);
bool bench_queued(uint8_t listing, const uint32_t *ids, uint8_t count, uint8_t overflow);
bool icash_sync_bench_run_wanted(uint8_t adapter);
bool icash_sync_bench_pull_again(uint16_t operation, const icash_arg *arg);
bool bench_refusal_text(uint32_t call, const char *reason);
bool icash_sync_bench_unsure(uint32_t change, uint16_t operation);
bool bench_quiet(void);
icash_started icash_sync_bench_chosen(void);

bool bench_pos_group(uint32_t group, const char *name, uint8_t flags);
bool bench_pos_item(uint32_t key, uint32_t pos_id);
bool bench_pos_change(uint32_t change, uint32_t rev, uint32_t key, uint8_t kind);
evtest_rc bench_pos_change_step(uint32_t change, uint32_t rev, uint32_t key, uint8_t kind);
bool bench_pos_add_into(uint32_t change, uint32_t key, uint32_t group);
bool bench_pos_change_done(uint32_t change, uint32_t key, uint32_t pos_id);
bool bench_pos_change_failed(uint32_t change);
bool bench_pos_category_add(uint32_t change, uint32_t rev, uint32_t key, const char *name);
bool bench_pos_category_update(uint32_t change, uint32_t rev, uint32_t group, const char *name);
bool bench_pos_category_failed(uint32_t change, uint32_t rev);
bool bench_pos_category_done(uint32_t change, uint32_t group, uint32_t pos_group);
bool bench_sales_receipt(uint32_t receipt, uint8_t status, int64_t complete_utc);
bool bench_sales_taken(int64_t up_to_utc);
calendar_event_set bench_cal_core(uint8_t tag, int64_t start_utc, int64_t end_utc, uint8_t status);
bool bench_cal_set(const calendar_event_set *core);
bool icash_sync_bench_cal_event(uint8_t tag, int64_t start_utc, int64_t end_utc, uint8_t status);

bool icash_sync_scene_open(void);
icash_sync_sync *icash_sync_scene_state(void);
void icash_sync_scene_fold(const ev_entry *entry, const void *payload, int64_t now_s);
void icash_sync_scene_tick(int64_t now_s, uint32_t missed, scene_answer answer);
void icash_sync_scene_run(int64_t from_s, int64_t to_s, scene_answer answer);
uint32_t icash_sync_scene_count(void);
const scene_call *icash_sync_scene_nth_from(int64_t from_s, uint32_t nth);
uint16_t scene_op_from(int64_t from_s, uint32_t nth);
uint32_t icash_sync_scene_between(uint16_t operation, int64_t from_s, int64_t to_s);
uint32_t scene_most_in_window(uint16_t operation, int64_t window_s);

#endif
