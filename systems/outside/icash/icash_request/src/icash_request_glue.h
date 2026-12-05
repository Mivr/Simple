#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_SRC_ICASH_REQUEST_GLUE_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_SRC_ICASH_REQUEST_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/icash/icash_request/src/icash_request_part.h"

const icash_request_session *icash_request_read_session(const ev_view *view);
const outside_money_money *icash_request_read_money(const ev_view *view);

unsigned char *icash_request_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
bool icash_request_emit_result(ev_out *out, const outcall_result *event);
bool icash_request_emit_want(ev_out *out, const outcall_want *event);

void icash_request_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);

void icash_request_session_on_go(icash_request_session *state, const ev_head *head, const outcall_go *event);
void icash_request_session_on_want(icash_request_session *state, const ev_head *head, const outcall_want *event);
void icash_request_session_on_done(icash_request_session *state, const ev_head *head, const outcall_done *event);
void icash_request_session_on_started(icash_request_session *state, const ev_head *head, const ev_started *event);

#endif
