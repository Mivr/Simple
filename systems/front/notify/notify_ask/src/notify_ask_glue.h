#ifndef SYSTEMS_FRONT_NOTIFY_NOTIFY_ASK_SRC_NOTIFY_ASK_GLUE_H
#define SYSTEMS_FRONT_NOTIFY_NOTIFY_ASK_SRC_NOTIFY_ASK_GLUE_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/notify_ask/notify_ask.h"

typedef struct notify_ask_run {
    const call_request *call;
    args_reader *reader;
    const alerts_list *list;
    ev_out *out;
} notify_ask_run;

unsigned char *notify_ask_emit_notify_mark_done(ev_out *out, const notify_mark_done *event, uint32_t tail_bytes);
unsigned char *notify_ask_emit_notify_answered(ev_out *out, const notify_answered *event, uint32_t tail_bytes);
const alerts_list *notify_ask_read_list(const ev_view *view);

void notify_ask_on_call_request(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void notify_ask_list(const notify_ask_run *run);
void notify_ask_mark(const notify_ask_run *run);

void notify_ask_refuse(const notify_ask_run *run);
void notify_ask_broken(const call_request *call, ev_out *out);
void notify_ask_read(const notify_ask_run *run, notify_answered *answered);

#endif
