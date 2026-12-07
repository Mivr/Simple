#ifndef SYSTEMS_MONEY_MONEY_ASK_MONEY_SRC_ASK_MONEY_GLUE_H
#define SYSTEMS_MONEY_MONEY_ASK_MONEY_SRC_ASK_MONEY_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/money/money/ask_money/ask_money.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_venue/money_venue.h"

typedef struct ask_money_run {
    const call_request *call;
    args_reader *reader;
    const money_venue_venue *venue;
    ev_out *out;
} ask_money_run;

unsigned char *ask_money_emit_money_answered_money(ev_out *out, const money_answered_money *event, uint32_t tail_bytes);
bool ask_money_emit_money_forecast_put(ev_out *out, const money_forecast_put *event);
const money_venue_venue *ask_money_read_venue(const ev_view *view);

void ask_money_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void ask_money_get(const ask_money_run *run);
void ask_money_list(const ask_money_run *run);
void ask_money_set(const ask_money_run *run);

void ask_money_close(const ask_money_run *run, money_answered_money *answered);
bool ask_money_refused(const ask_money_run *run);
void ask_money_known(const ask_money_run *run, const char *const *names, uint8_t count);

#endif
