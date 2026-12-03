#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_ASK_SRC_PEOPLE_ASK_GLUE_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_ASK_SRC_PEOPLE_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/people/people_ask/people_ask.h"

unsigned char *people_ask_emit_people_add(ev_out *out, const people_add *event, uint32_t tail_bytes);
unsigned char *people_ask_emit_people_update(ev_out *out, const people_update *event, uint32_t tail_bytes);
bool people_ask_emit_people_remove(ev_out *out, const people_remove *event);
unsigned char *people_ask_emit_people_answered(ev_out *out, const people_answered *event, uint32_t tail_bytes);

void people_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void people_ask_list(const call_request *call, args_reader *reader, ev_out *out);
void people_ask_add(const call_request *call, args_reader *reader, ev_out *out);
void people_ask_update(const call_request *call, args_reader *reader, ev_out *out);
void people_ask_remove(const call_request *call, args_reader *reader, ev_out *out);
void people_ask_refuse(const call_request *call, const args_reader *reader, ev_out *out);
void people_ask_broken(const call_request *call, ev_out *out);

#endif
