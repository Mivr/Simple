#ifndef LIB_MOD_MCPSERVE_REPLY_SRC_REPLY_GLUE_H
#define LIB_MOD_MCPSERVE_REPLY_SRC_REPLY_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    REPLY_SLOT_CALL_REPLY = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    REPLY_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    REPLY_SLOT_SEND = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2
};

const endpoints_state *reply_read_table(const ev_view *view);
const reply_calls *reply_read_calls(const ev_view *view);

unsigned char *reply_emit_send(ev_out *out, const http_send *event, uint32_t tail_bytes);

void reply_on_call_reply(const ev_view *view, const ev_head *head, const call_reply *event, ev_out *out);
void reply_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

#endif
