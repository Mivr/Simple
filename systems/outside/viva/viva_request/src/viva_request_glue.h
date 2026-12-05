#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_SRC_VIVA_REQUEST_GLUE_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_SRC_VIVA_REQUEST_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/viva/viva_request/src/viva_request_part.h"

const viva_parse_config *viva_request_read_config(const ev_view *view);

unsigned char *viva_request_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
bool viva_request_emit_result(ev_out *out, const outcall_result *event);

void viva_request_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);

#endif
