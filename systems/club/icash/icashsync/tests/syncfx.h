#ifndef ICASHSYNC_TESTS_SYNCFX_H
#define ICASHSYNC_TESTS_SYNCFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/icash/icashsync/icashsync.h"

enum {
    SFX_NOON = 1767268800,
    SFX_EVENING = SFX_NOON + 6 * 3600,
    SFX_CALL = 7,
    SFX_CHANGE = 3,
    SFX_REV = 2,
    SFX_POS_ID = 4101,
    SFX_KEY = 1,
    SFX_GROUP = 12,
    SFX_CATEGORY_CHANGE = 5
};

enum { SFX_CAL_PUBLISHED = 1, SFX_CAL_COMPLETED = 2, SFX_CAL_CANCELLED = 3 };

typedef struct {
    icash_slice_t sync;
    pos_slice_t pos;
    sales_slice_t sales;
    cal_slice_t cal;
} sfx_world_t;

typedef struct {
    ev_t ev[ICASH_MAX_EMIT];
    uint8_t n;
} sfx_emitted_t;

extern sfx_world_t sfx_world;
extern sfx_emitted_t sfx_out;
extern icash_slice_t sfx_copy;

void sfx_reset(void);
uint8_t sfx_react(const ev_t *input);
uint8_t sfx_step(const ev_t *input);
bool sfx_twice_is_once(const ev_t *event);
void sfx_fold(const ev_t *event);
bool sfx_emitted_types(const uint16_t *types, size_t n);
const ev_t *sfx_find(uint16_t type);

ev_t sfx_tick(int64_t now_utc);
ev_t sfx_sync_now(uint8_t adapter);
ev_t sfx_net_done(uint32_t call, uint16_t op, uint8_t outcome, uint16_t http, const icash_done_t *done, int64_t now);
ev_t sfx_limited_done(uint32_t call, uint16_t op, uint16_t retry_after_s, int64_t now);
ev_t sfx_listed(uint8_t pass, const uint32_t *ids, uint8_t n, uint32_t prev_id, uint8_t flags);
ev_t sfx_started(uint32_t call, uint16_t op, const icash_arg_t *arg);
ev_t sfx_ended(uint32_t call, uint8_t note, uint8_t outcome, const icash_done_t *done, int64_t now);
ev_t sfx_ended_limited(uint32_t call, uint16_t retry_after_s, int64_t now);
ev_t sfx_queued(uint8_t pass, const uint32_t *ids, uint8_t n, uint8_t overflow);
ev_t sfx_counts(uint32_t waiting, uint32_t failed);
ev_t sfx_sync_requested(void);
ev_t sfx_rejected(void);

icash_done_t sfx_done(uint8_t answer, uint8_t flags, uint32_t rows);
icash_arg_t sfx_arg(int64_t now_utc, uint32_t offset);
void sfx_in_flight(uint16_t op, const icash_arg_t *arg);
void sfx_finish(icash_done_t done, uint8_t outcome, int64_t now);
void sfx_quiet(int64_t now_utc);

void sfx_pos_item(uint32_t key, uint32_t pos_id);
void sfx_pos_change(uint32_t change, uint32_t rev, uint32_t key, uint8_t kind);
void sfx_pos_add_into(uint32_t change, uint32_t key, uint32_t group);
void sfx_pos_change_done(uint32_t change, uint32_t key, uint32_t pos_id);
void sfx_pos_change_failed(uint32_t change);
void sfx_pos_category(uint32_t group, const char *name, uint8_t flags);
void sfx_pos_category_add(uint32_t change, uint32_t rev, uint32_t key, const char *name);
void sfx_pos_category_update(uint32_t change, uint32_t rev, uint32_t group, const char *name);
void sfx_pos_category_failed(uint32_t change, uint32_t rev);
void sfx_sales_receipt(uint32_t receipt, uint8_t status, int64_t complete_utc);
void sfx_sales_taken(int64_t up_to_utc);
void sfx_cal_event(uint8_t tag, int64_t start_utc, int64_t end_utc, uint8_t status, uint8_t brand);
#endif
