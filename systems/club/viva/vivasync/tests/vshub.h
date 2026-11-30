#ifndef VIVASYNC_TESTS_VSHUB_H
#define VIVASYNC_TESTS_VSHUB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/hub/hub.h"
#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/viva/vivasync/vivasync.h"

enum {
    VSHUB_SALES_CAP = 1024,
    VSHUB_CALLS_CAP = 8192,
    VSHUB_FACTS_CAP = 16384,
    VSHUB_WALLET = 1001,
    VSHUB_FOREVER = 0x7FFFFFFF
};

typedef struct {
    uint32_t number;
    int32_t amount_cents;
    int64_t ins_utc;
    uint8_t status;
} vshub_sale_t;

typedef struct {
    uint16_t operation;
    uint8_t outcome;
    bool exchanged;
    int64_t at_utc;
    int64_t window_from_utc;
    int64_t window_to_utc;
    viva_arg_t arg;
} vshub_call_t;

typedef struct {
    vshub_sale_t sales[VSHUB_SALES_CAP];
    size_t n_sales;
    uint8_t fail_outcome;
    uint16_t fail_http;
    uint16_t fail_retry_after_s;
    uint32_t fail_times;
    int64_t too_large_over_s;
    vshub_call_t calls[VSHUB_CALLS_CAP];
    size_t n_calls;
} vshub_viva_t;

typedef struct {
    size_t viva_facts;
    size_t opened;
    size_t max_tick_events;
    size_t max_done_events;
    size_t failed_runs;
    size_t lost_signals;
} vshub_stats_t;

extern vshub_viva_t vshub_viva;
extern vshub_stats_t vshub_stats;

bool vshub_open(void);
void vshub_config(const char *key, const char *value);
core_str_t vshub_config_get(void *ctx, core_str_t key);
club_slices_t vshub_slices(void);
hub_rc_t vshub_run(const ev_t *input);
hub_rc_t vshub_command(uint16_t type, const void *payload, size_t bytes);
size_t vshub_signals(uint16_t type);
bool vshub_tick(int64_t now_utc);
size_t vshub_ticks(int64_t from_utc, int64_t to_utc, int64_t step_s);
void vshub_sync_now(void);

void vshub_session_reset(void);
void vshub_serve(const club_net_wanted_t *wanted, int64_t now_utc);
void vshub_sale(uint32_t number, int64_t ins_utc, int32_t amount_cents);
void vshub_fail(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, uint32_t times);
bool vshub_cal_night(int64_t start_utc, int64_t end_utc);
bool vshub_put_mark(int64_t up_to_utc);

const viva_slice_t *vshub_sync(void);
const cardpay_slice_t *vshub_cardpay(void);
const notify_slice_t *vshub_notify(void);
size_t vshub_first_fact(uint16_t type);
size_t vshub_calls(uint16_t operation);
size_t vshub_exchanges(uint16_t operation);
size_t vshub_calls_between(uint16_t operation, int64_t from_utc, int64_t to_utc);
const vshub_call_t *vshub_last_call(void);
bool vshub_replay_rebuilds(void);
#endif
