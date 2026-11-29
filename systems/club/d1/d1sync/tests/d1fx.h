#ifndef D1FX_H
#define D1FX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/base/hub/hub.h"
#include "systems/club/d1/d1sync/d1sync.h"

enum {
    DFX_NOW = 1796817600,
    DFX_EVENT_START = DFX_NOW + 86400,
    DFX_EVENT_END = DFX_EVENT_START + 21600,
    DFX_ROWS_CAP = 96,
    DFX_EVENTS_CAP = 8,
    DFX_SERIES_CAP = 4,
    DFX_CALLS_CAP = 4096,
    DFX_EMIT_CAP = 3,
    DFX_ARRIVAL = 1290,
    DFX_PARTY = 2
};

typedef struct {
    resv_core_t core;
    int64_t updated_ms;
    bool gone;
} dfx_row_t;

typedef struct {
    uint16_t operation;
    uint8_t outcome;
    uint8_t verdict;
    int64_t at_utc;
    uint8_t arg[CLUB_NET_ARG_BYTES];
} dfx_call_t;

typedef struct {
    dfx_row_t rows[DFX_ROWS_CAP];
    size_t n_rows;
    cal_event_core_t events[DFX_EVENTS_CAP];
    size_t n_events;
    cal_series_t series[DFX_SERIES_CAP];
    size_t n_series;
    uint16_t fail_op;
    uint8_t fail_outcome;
    uint16_t fail_status;
    uint16_t fail_retry_after_s;
    uint32_t fail_times;
    bool fail_lands;
    uint32_t unsure_times;
    bool not_configured;
    dfx_call_t calls[DFX_CALLS_CAP];
    size_t n_calls;
} dfx_site_t;

typedef struct {
    size_t d1_facts;
    size_t max_tick_events;
    size_t max_done_events;
    size_t failed_runs;
    size_t lost_signals;
    size_t rejections;
} dfx_stats_t;

typedef struct {
    ev_t ev[DFX_EMIT_CAP];
    uint8_t total;
} dfx_emitted_t;

extern dfx_site_t dfx_site;
extern dfx_stats_t dfx_stats;
extern d1sync_slice_t dfx_state;
extern dfx_emitted_t dfx_out;

bool dfx_open(void);
bool dfx_restart(void);
hub_rc_t dfx_command(uint16_t type, const void *payload, size_t bytes);
bool dfx_tick(int64_t now_utc);
size_t dfx_ticks(int64_t from_utc, int64_t to_utc, int64_t step_s);
void dfx_sync_now(void);
size_t dfx_signals(uint16_t type);

const d1sync_slice_t *dfx_sync(void);
const resv_slice_t *dfx_resv(void);
const resv_texts_t *dfx_texts(void);
const cal_slice_t *dfx_cal(void);
size_t dfx_facts(void);

void dfx_id(uint8_t tag, uint8_t id_bytes[16]);
dfx_row_t *dfx_row(uint8_t tag, int64_t updated_utc);
dfx_row_t *dfx_find(uint8_t tag);
void dfx_event(uint8_t tag);
void dfx_series(uint8_t tag);
bool dfx_request_party(uint8_t tag, uint8_t party, int64_t at_utc);
bool dfx_mirror(uint8_t tag, int64_t updated_utc);
bool dfx_calendar_event(uint8_t tag);
void dfx_put_row(const dfx_row_t *row);
club_net_done_t dfx_serve(const club_net_wanted_t *wanted, int64_t now_utc);

size_t dfx_calls(uint16_t operation);
size_t dfx_calls_between(uint16_t operation, int64_t from_utc, int64_t to_utc);
size_t dfx_most_in_window(int64_t window_s);
const dfx_call_t *dfx_call_at(size_t index);
const dfx_call_t *dfx_last_call(void);
bool dfx_quiet(void);

uint8_t dfx_react(const ev_t *input);
void dfx_fold_out(void);
uint8_t dfx_step(const ev_t *input);
const ev_t *dfx_find_out(uint16_t type);
bool dfx_out_types(const uint16_t *types, size_t total);

ev_t dfx_ev_tick(int64_t now_utc);
ev_t dfx_ev_sync_now(uint8_t adapter);
ev_t dfx_ev_done(uint32_t call, uint16_t operation, uint8_t outcome, uint16_t http_status, const void *arg48);
ev_t dfx_ev_signal(uint16_t type, const void *payload, size_t bytes);
void dfx_set_done_time(ev_t *done, int64_t now_utc, uint16_t retry_after_s);

void dfx_start(uint16_t operation, const void *arg56, int64_t now_utc);
uint8_t dfx_finish(uint8_t outcome, uint16_t http_status, const void *arg48, int64_t now_utc);

d1_arg_page_t dfx_page_arg(uint16_t page, uint8_t flags);
d1_arg_changed_t dfx_changed_arg(int64_t from_ms, uint16_t page);
d1_done_page_t dfx_page_done(uint8_t verdict, uint16_t rows, uint8_t tag);
d1_done_changed_t dfx_changed_done(uint16_t rows, int64_t last_ms, uint8_t tag);
d1_done_change_t dfx_change_done(uint8_t verdict, uint32_t change);
d1_arg_change_t dfx_change_arg(uint32_t change, uint8_t rounds);

#endif
