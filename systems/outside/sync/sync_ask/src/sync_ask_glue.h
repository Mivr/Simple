#ifndef SYSTEMS_OUTSIDE_SYNC_SYNC_ASK_SRC_SYNC_ASK_GLUE_H
#define SYSTEMS_OUTSIDE_SYNC_SYNC_ASK_SRC_SYNC_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/sync/sync_ask/sync_ask.h"

bool sync_ask_emit_sync_run_wanted(ev_out *out, const sync_run_wanted *event);
bool sync_ask_emit_signin_fetch_now(ev_out *out, const signin_fetch_now *event);
unsigned char *sync_ask_emit_sync_answered(ev_out *out, const sync_answered *event, uint32_t tail_bytes);

void sync_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void sync_ask_status(const call_request *call, args_reader *reader, ev_out *out);
void sync_ask_now(const call_request *call, args_reader *reader, ev_out *out);
void sync_ask_answer(const sync_answered *answered, core_str_t text, ev_out *out);
void sync_ask_refuse(const call_request *call, const args_reader *reader, ev_out *out);
void sync_ask_broken(const call_request *call, ev_out *out);

#endif
