#ifndef LIB_MOD_ENDPOINTS_SRC_ENDPOINTS_GLUE_H
#define LIB_MOD_ENDPOINTS_SRC_ENDPOINTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    ENDPOINTS_SLOT_ROW = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    ENDPOINTS_SLOT_VERDICT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1
};

const endpoints_state *endpoints_read_table(const ev_view *view);
bool endpoints_emit_verdict(ev_out *out, const endpoints_verdict *event);

void endpoints_on_row(const ev_view *view, const ev_head *head, const declare_row *event, ev_out *out);
void endpoints_table_on_row(endpoints_state *state, const ev_head *head, const declare_row *event, ev_bytes tail);

#endif
