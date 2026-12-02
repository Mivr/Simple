#ifndef LIB_MOD_CALL_SRC_CALL_GLUE_H
#define LIB_MOD_CALL_SRC_CALL_GLUE_H

#include <stdint.h>

#include "lib/mod/call/call.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    CALL_SLOT_REQUEST = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    CALL_SLOT_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1
};

const call_starts *call_read_starts(const ev_view *view);
unsigned char *call_emit_asked(ev_out *out, const call_request *event, uint32_t tail_bytes);

void call_on_request(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void call_starts_on_started(call_starts *state, const ev_head *head, const ev_started *event);

#endif
