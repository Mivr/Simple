#ifndef LIB_MOD_DECLARE_SRC_DECLARE_GLUE_H
#define LIB_MOD_DECLARE_SRC_DECLARE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    DECLARE_SLOT_ROW = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    DECLARE_SLOT_VERDICT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    DECLARE_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    DECLARE_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3
};

typedef enum { DECLARE_FOLD_NONE = 0, DECLARE_FOLD_TICK, DECLARE_FOLD_START } declare_fold_mode;

typedef struct declare_need_scan {
    const declare_table *table;
    const declare_progress *progress;
    unsigned char *wire;
    uint32_t missed;
    declare_fold_mode fold;
    bool hashes_checked;
} declare_need_scan;

const declare_table *declare_read_table(const ev_view *view);
const declare_progress *declare_read_progress(const ev_view *view);
unsigned char *declare_emit_row(ev_out *out, const declare_row *event, uint32_t tail_bytes);

uint32_t declare_place_of(uint8_t row_kind, uint16_t row);
uint32_t declare_cap_of(uint8_t row_kind);
bool declare_own_valid(call_address own);
bool declare_mine(const declare_progress *progress, call_address address);
uint32_t declare_after(uint32_t left_s, uint32_t missed);
uint32_t declare_rows_of(const declare_table *table, uint8_t row_kind);
void declare_wait_tick(declare_wait *wait, uint32_t missed);
void declare_wait_restart(declare_wait *wait);
bool declare_refusal_hits(const declare_wait *wait, uint64_t origin_seq);
uint32_t declare_wait_need(const declare_wait *wait);
uint32_t declare_need(const declare_need_scan *scan);

void declare_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void declare_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void declare_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

void declare_progress_on_row(declare_progress *state, const ev_head *head, const declare_row *event, ev_bytes tail);
void declare_progress_on_verdict(declare_progress *state, const ev_head *head, const endpoints_verdict *event);
void declare_progress_on_tick(declare_progress *state, const ev_head *head, const clock_tick *event);
void declare_progress_on_step_refused(declare_progress *state, const ev_head *head, const ev_step_refused *event);
void declare_progress_on_started(declare_progress *state, const ev_head *head, const ev_started *event);
void declare_progress_on_wake(declare_progress *state, const ev_head *head, const clock_wake *event);

#endif
