#ifndef ICASHSYNC_TESTS_SYNCHUB_H
#define ICASHSYNC_TESTS_SYNCHUB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/hub/hub.h"
#include "systems/club/icash/icashsync/icashsync.h"

enum {
    SHUB_FACTS_CAP = 8192,
    SHUB_ITEMS_CAP = 320,
    SHUB_RECEIPTS_CAP = 400,
    SHUB_OPEN_CAP = 16,
    SHUB_CALLS_CAP = 8192,
    SHUB_GROUPS_CAP = 8,
    SHUB_GROUP = 7,
    SHUB_TAX_GROUP = 2,
    SHUB_UNIT = 1,
    SHUB_FIRST_POS_ID = 5001
};

typedef struct {
    uint32_t pos_id;
    uint32_t group;
    int32_t price_cents;
    char inv[POS_INV_BYTES];
    char name[POS_NAME_BYTES];
} shub_item_t;

typedef struct {
    uint32_t id;
    int64_t complete_utc;
} shub_receipt_t;

typedef struct {
    uint32_t id;
    int32_t order;
    char name[POS_NAME_BYTES];
} shub_group_t;

typedef struct {
    uint16_t op;
    bool login;
    int64_t at_utc;
    icash_arg_t arg;
} shub_call_t;

typedef struct {
    shub_item_t items[SHUB_ITEMS_CAP];
    size_t n_items;
    shub_receipt_t receipts[SHUB_RECEIPTS_CAP];
    size_t n_receipts;
    uint32_t open[SHUB_OPEN_CAP];
    size_t n_open;
    shub_group_t groups[SHUB_GROUPS_CAP];
    size_t n_groups;
    uint32_t next_group_id;
    uint32_t next_pos_id;
    bool logged_in;
    bool expire_session;
    bool not_configured;
    uint16_t fail_op;
    uint8_t fail_outcome;
    uint8_t fail_times;
    uint16_t fail_retry_after_s;
    bool fail_lands;
    shub_call_t calls[SHUB_CALLS_CAP];
    size_t n_calls;
    size_t n_refused_builds;
} shub_pos_t;

typedef struct {
    size_t icash_facts;
    size_t max_tick_events;
    size_t max_input_events;
    size_t failed_runs;
    size_t lost_signals;
} shub_stats_t;

extern shub_pos_t shub_pos;
extern shub_stats_t shub_stats;

bool shub_open(void);
hub_rc_t shub_command(uint16_t type, const void *payload, size_t bytes);
void shub_serve(const club_net_wanted_t *wanted, int64_t now_utc);
hub_rc_t shub_run(const ev_t *input);
bool shub_tick(int64_t now_utc);
size_t shub_ticks(int64_t from_utc, int64_t to_utc, int64_t step_s);
void shub_sync_now(void);
bool shub_wanted(club_net_wanted_t *wanted);
size_t shub_signal_count(uint16_t type);

const icash_slice_t *shub_sync(void);
const pos_slice_t *shub_catalog(void);
const sales_slice_t *shub_sales(void);
size_t shub_facts(void);

void shub_item(uint32_t pos_id, int32_t price_cents, const char *name);
void shub_receipt(uint32_t id, int64_t complete_utc);
bool shub_request_add(int32_t price_cents, const char *name);
bool shub_request_price(uint32_t key, int32_t price_cents);
bool shub_request_category(const char *name);
bool shub_request_add_into(int32_t price_cents, const char *name, uint32_t group);
bool shub_cal_night(int64_t start_utc, int64_t end_utc);

size_t shub_calls(uint16_t op);
size_t shub_logins(void);
size_t shub_calls_between(uint16_t op, int64_t from_utc, int64_t to_utc);
size_t shub_most_in_window(uint16_t op, int64_t window_s);
bool shub_one_call_per_second(void);
const shub_call_t *shub_last_call(void);

bool shub_replay_rebuilds(void);
#endif
