#ifndef LIB_MOD_HTTP_SRC_HTTP_GLUE_H
#define LIB_MOD_HTTP_SRC_HTTP_GLUE_H

#include <stdint.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/view/declare/declare.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/http/http.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    HTTP_SLOT_RECEIVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    HTTP_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    HTTP_SLOT_SEND = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2
};

const endpoints_state *http_read_table(const ev_view *view);
const declare_table *http_read_front(const ev_view *view);
unsigned char *http_emit_send(ev_out *out, const http_send *event, uint32_t tail_bytes);

void http_on_received(const ev_view *view, const ev_head *head, const http_received *event, ev_out *out);
void http_on_refused(const ev_view *view, const ev_head *head, const http_refused *event, ev_out *out);

#endif
