#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_ASK_SRC_COUNTS_ASK_GLUE_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_ASK_SRC_COUNTS_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counts_ask/counts_ask.h"

bool counts_ask_emit_counts_ask_add(ev_out *out, const counts_ask_add *event);
bool counts_ask_emit_counts_ask_show(ev_out *out, const counts_ask_show *event);
unsigned char *counts_ask_emit_counts_answered(ev_out *out, const counts_answered *event, uint32_t tail_bytes);

void counts_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void counts_ask_tool_add(const call_request *call, args_reader *reader, ev_out *out);
void counts_ask_tool_show(const call_request *call, args_reader *reader, ev_out *out);
void counts_ask_refuse(const call_request *call, const args_reader *reader, ev_out *out);
void counts_ask_broken(const call_request *call, ev_out *out);

#endif
