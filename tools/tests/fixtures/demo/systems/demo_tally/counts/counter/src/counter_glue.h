#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_SRC_COUNTER_GLUE_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_SRC_COUNTER_GLUE_H

#include <stdbool.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

const counter_totals *counter_read_totals(const ev_view *view);
bool counter_emit_added(ev_out *out, const counts_added *event);
bool counter_emit_refused(ev_out *out, const counts_refused *event);

void counter_on_add(const ev_view *view, const ev_head *head, const counts_add *event, ev_out *out);
void counter_totals_on_added(counter_totals *state, const ev_head *head, const counts_added *event);

#endif
