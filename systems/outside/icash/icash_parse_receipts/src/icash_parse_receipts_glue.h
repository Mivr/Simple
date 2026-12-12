#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_SRC_ICASH_PARSE_RECEIPTS_GLUE_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_SRC_ICASH_PARSE_RECEIPTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"

const icash_parse_receipts_receipts *icash_parse_receipts_read_receipts(const ev_view *view);
const icash_parse_receipts_tills *icash_parse_receipts_read_tills(const ev_view *view);

bool icash_parse_receipts_emit_put_receipt(ev_out *out, const money_sales_receipt *event);
bool icash_parse_receipts_emit_put_taken_up_to(ev_out *out, const money_sales_mark *event);
bool icash_parse_receipts_emit_listed(ev_out *out, const icash_listed *event);
bool icash_parse_receipts_emit_parse_next(ev_out *out, const icash_parse_next *event);
bool icash_parse_receipts_emit_parse_slice(ev_out *out, const icash_parse_slice *event);
bool icash_parse_receipts_emit_result(ev_out *out, const outcall_result *event);
bool icash_parse_receipts_emit_pull_again(ev_out *out, const icash_pull_again *event);

void icash_parse_receipts_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event,
                                              ev_out *out);
void icash_parse_receipts_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void icash_parse_receipts_on_parse_slice(const ev_view *view, const ev_head *head, const icash_parse_slice *event,
                                         ev_out *out);
void icash_parse_receipts_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event,
                                          ev_out *out);

void icash_parse_receipts_receipts_on_go(icash_parse_receipts_receipts *state, const ev_head *head,
                                         const outcall_go *event);
void icash_parse_receipts_receipts_on_parse_next(icash_parse_receipts_receipts *state, const ev_head *head,
                                                 const icash_parse_next *event);
void icash_parse_receipts_receipts_on_result(icash_parse_receipts_receipts *state, const ev_head *head,
                                             const outcall_result *event);
void icash_parse_receipts_receipts_on_pull_again(icash_parse_receipts_receipts *state, const ev_head *head,
                                                 const icash_pull_again *event);
void icash_parse_receipts_receipts_on_put_receipt(icash_parse_receipts_receipts *state, const ev_head *head,
                                                  const money_sales_receipt *event);
void icash_parse_receipts_receipts_on_put_taken_up_to(icash_parse_receipts_receipts *state, const ev_head *head,
                                                      const money_sales_mark *event);
void icash_parse_receipts_receipts_on_rt_started(icash_parse_receipts_receipts *state, const ev_head *head,
                                                 const ev_started *event);
void icash_parse_receipts_tills_on_tills_set(icash_parse_receipts_tills *state, const ev_head *head,
                                              const icash_tills_set *event);
void icash_parse_receipts_clock_on_tick(icash_parse_receipts_receipts *state, const ev_head *head, const clock_tick *event);
void icash_parse_receipts_clock_on_wake(icash_parse_receipts_receipts *state, const ev_head *head, const clock_wake *event);

#endif
