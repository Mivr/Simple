#ifndef SYSTEMS_OUTSIDE_D1_D1_REQUEST_SRC_D1_REQUEST_GLUE_H
#define SYSTEMS_OUTSIDE_D1_D1_REQUEST_SRC_D1_REQUEST_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/d1/d1_request/src/d1_request_rules.h"

const outside_venue_venue *d1_request_read_venue(const ev_view *view);

unsigned char *d1_request_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
bool d1_request_emit_result(ev_out *out, const outcall_result *event);

void d1_request_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);

#endif
