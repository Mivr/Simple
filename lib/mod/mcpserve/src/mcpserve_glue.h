#ifndef LIB_MOD_MCPSERVE_SRC_MCPSERVE_GLUE_H
#define LIB_MOD_MCPSERVE_SRC_MCPSERVE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/src/mcpserve_directory.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    MCPSERVE_SLOT_RECEIVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    MCPSERVE_SLOT_CLOSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    MCPSERVE_SLOT_SEND = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    MCPSERVE_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    MCPSERVE_SLOT_ASK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    MCPSERVE_SLOT_KNOWN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    MCPSERVE_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    MCPSERVE_SLOT_PENDING = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    MCPSERVE_SLOT_RESUMED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    MCPSERVE_SLOT_REQUEST_1 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    MCPSERVE_SLOT_REQUEST_2 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    MCPSERVE_SLOT_REQUEST_3 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    MCPSERVE_SLOT_REQUEST_4 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    MCPSERVE_SLOT_REQUEST_5 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    MCPSERVE_SLOT_REQUEST_6 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    MCPSERVE_SLOT_REQUEST_7 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15,
    MCPSERVE_SLOT_REQUEST_8 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 16,
    MCPSERVE_SLOT_REQUEST_9 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 17,
    MCPSERVE_SLOT_REQUEST_10 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 18,
    MCPSERVE_SLOT_REQUEST_11 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 19,
    MCPSERVE_SLOT_REQUEST_12 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 20,
    MCPSERVE_SLOT_REQUEST_13 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 21,
    MCPSERVE_SLOT_ENVELOPE_1 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 22,
    MCPSERVE_SLOT_ENVELOPE_2 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 23,
    MCPSERVE_SLOT_ENVELOPE_3 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 24,
    MCPSERVE_SLOT_ENVELOPE_4 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 25,
    MCPSERVE_SLOT_ENVELOPE_5 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 26,
    MCPSERVE_SLOT_ENVELOPE_6 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 27,
    MCPSERVE_SLOT_ENVELOPE_7 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 28,
    MCPSERVE_SLOT_ENVELOPE_8 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 29,
    MCPSERVE_SLOT_ENVELOPE_9 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 30,
    MCPSERVE_SLOT_ENVELOPE_10 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 31,
    MCPSERVE_SLOT_ENVELOPE_11 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 32,
    MCPSERVE_SLOT_ENVELOPE_12 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 33,
    MCPSERVE_SLOT_ENVELOPE_13 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 34,
    MCPSERVE_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 35
};

const endpoints_state *mcpserve_read_table(const ev_view *view);
const mcpserve_directory *mcpserve_read_emails(const ev_view *view);
const mcpserve_calls *mcpserve_read_calls(const ev_view *view);
const declare_table *mcpserve_read_front(const ev_view *view);

unsigned char *mcpserve_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes);
unsigned char *mcpserve_emit_pending(ev_out *out, const mcpserve_pending *event, uint32_t tail_bytes);
bool mcpserve_emit_resumed(ev_out *out, const mcpserve_resumed *event);
unsigned char *mcpserve_emit_ask(ev_out *out, const caller_ask *event, uint32_t tail_bytes);
unsigned char *mcpserve_emit_send(ev_out *out, const http_send *event, uint32_t tail_bytes);

void mcpserve_on_received(const ev_view *view, const ev_head *head, const http_received *event, ev_out *out);
void mcpserve_on_known(const ev_view *view, const ev_head *head, const caller_known *event, ev_out *out);
void mcpserve_on_refused(const ev_view *view, const ev_head *head, const caller_refused *event, ev_out *out);
void mcpserve_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void mcpserve_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

void mcpserve_calls_on_received(mcpserve_calls *state, const ev_head *head, const http_received *event, ev_bytes tail);
void mcpserve_calls_on_closed(mcpserve_calls *state, const ev_head *head, const http_closed *event);
void mcpserve_calls_on_send(mcpserve_calls *state, const ev_head *head, const http_send *event, ev_bytes tail);
void mcpserve_calls_on_tick(mcpserve_calls *state, const ev_head *head, const clock_tick *event);
void mcpserve_calls_on_ask(mcpserve_calls *state, const ev_head *head, const caller_ask *event, ev_bytes tail);
void mcpserve_calls_on_pending(mcpserve_calls *state, const ev_head *head, const mcpserve_pending *event, ev_bytes tail);
void mcpserve_calls_on_resumed(mcpserve_calls *state, const ev_head *head, const mcpserve_resumed *event);
void mcpserve_calls_on_request(mcpserve_calls *state, const ev_head *head, const call_request *event, ev_bytes tail);
void mcpserve_calls_on_step_refused(mcpserve_calls *state, const ev_head *head, const ev_step_refused *event);
void mcpserve_calls_on_wake(mcpserve_calls *state, const ev_head *head, const clock_wake *event);
void mcpserve_calls_on_started(mcpserve_calls *state, const ev_head *head, const ev_started *event);

#endif
