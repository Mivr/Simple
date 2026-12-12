#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_SRC_VIVA_PARSE_GLUE_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_SRC_VIVA_PARSE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

const viva_parse_walk *viva_parse_read_walk(const ev_view *view);
const viva_parse_config *viva_parse_read_config(const ev_view *view);

bool viva_parse_emit_bank_cardpay_put_sale(ev_out *out, const bank_cardpay_sale *event);
bool viva_parse_emit_bank_cardpay_put_taken_up_to(ev_out *out, const bank_cardpay_mark *event);
bool viva_parse_emit_bank_wallet_put_balance(ev_out *out, const bank_wallet_balance *event);
bool viva_parse_emit_bank_wallet_put_beneficiary(ev_out *out, const bank_wallet_beneficiary *event);
bool viva_parse_emit_bank_wallet_put_beneficiary_name(ev_out *out, const bank_wallet_name *event);
bool viva_parse_emit_bank_wallet_put_txn(ev_out *out, const bank_wallet_txn *event);
bool viva_parse_emit_result(ev_out *out, const outcall_result *event);
bool viva_parse_emit_parse_next(ev_out *out, const viva_parse_next *event);
bool viva_parse_emit_pull_again(ev_out *out, const viva_pull_again *event);
bool viva_parse_emit_parse_slice(ev_out *out, const viva_parse_slice *event);

void viva_parse_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void viva_parse_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void viva_parse_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void viva_parse_on_parse_slice(const ev_view *view, const ev_head *head, const viva_parse_slice *event, ev_out *out);
void viva_parse_answered_decide(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void viva_parse_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void viva_parse_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void viva_parse_slice_decide(const ev_view *view, const ev_head *head, const viva_parse_slice *event, ev_out *out);
void viva_parse_after_slice(ev_out *out, const viva_parse_slice *event);
void viva_parse_after_pull_again(ev_out *out, const viva_pull_again *event);
void viva_parse_after_result(ev_out *out, const outcall_result *event);
void viva_parse_after_next(ev_out *out, const viva_parse_next *event);

void viva_parse_walk_on_go(viva_parse_walk *state, const ev_head *head, const outcall_go *event);
void viva_parse_walk_on_answered(viva_parse_walk *state, const ev_head *head, const outcall_answered *event);
void viva_parse_walk_on_done(viva_parse_walk *state, const ev_head *head, const outcall_done *event);
void viva_parse_walk_on_parse_next(viva_parse_walk *state, const ev_head *head, const viva_parse_next *event);
void viva_parse_walk_on_result(viva_parse_walk *state, const ev_head *head, const outcall_result *event);
void viva_parse_walk_on_pull_again(viva_parse_walk *state, const ev_head *head, const viva_pull_again *event);
void viva_parse_walk_on_started(viva_parse_walk *state, const ev_head *head, const ev_started *event);
void viva_parse_walk_on_parse_slice(viva_parse_walk *state, const ev_head *head, const viva_parse_slice *event);
void viva_parse_walk_on_clock_tick(viva_parse_walk *state, const ev_head *head, const clock_tick *event);
void viva_parse_walk_on_clock_wake(viva_parse_walk *state, const ev_head *head, const clock_wake *event);
void viva_parse_config_on_config_set(viva_parse_config *state, const ev_head *head, const viva_config_set *event);

void viva_parse_result_base(const viva_parse_job *job, outcall_result *result);
void viva_parse_walk_slice(const viva_parse_job *job, viva_parse_walker *walker, ev_out *out);

#endif
