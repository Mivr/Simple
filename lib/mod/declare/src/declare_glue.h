#ifndef LIB_MOD_DECLARE_SRC_DECLARE_GLUE_H
#define LIB_MOD_DECLARE_SRC_DECLARE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    DECLARE_SLOT_ROW = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    DECLARE_SLOT_VERDICT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    DECLARE_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2
};

const declare_table *declare_read_table(const ev_view *view);
const declare_progress *declare_read_progress(const ev_view *view);
unsigned char *declare_emit_row(ev_out *out, const declare_row *event, uint32_t tail_bytes);

uint32_t declare_place_of(uint8_t row_kind, uint16_t row);
uint32_t declare_cap_of(uint8_t row_kind);
bool declare_own_valid(call_address own);
bool declare_mine(const declare_progress *progress, call_address address);
uint32_t declare_after(uint32_t left_s, uint32_t missed);

void declare_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void declare_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void declare_progress_on_row(declare_progress *state, const ev_head *head, const declare_row *event, ev_bytes tail);
void declare_progress_on_verdict(declare_progress *state, const ev_head *head, const endpoints_verdict *event);
void declare_progress_on_tick(declare_progress *state, const ev_head *head, const clock_tick *event);
void declare_progress_on_step_refused(declare_progress *state, const ev_head *head, const ev_step_refused *event);
void declare_progress_on_started(declare_progress *state, const ev_head *head, const ev_started *event);

#endif
