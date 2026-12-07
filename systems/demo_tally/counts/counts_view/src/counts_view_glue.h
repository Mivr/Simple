#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_VIEW_SRC_COUNTS_VIEW_GLUE_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_VIEW_SRC_COUNTS_VIEW_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counts_view/counts_view.h"

unsigned char *counts_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void counts_view_on_counts_answered(const ev_view *view, const ev_head *head, const counts_answered *event, ev_out *out);

void counts_view_fill_added(rows *builder, const void *subject);
void counts_view_fill_shown(rows *builder, const void *subject);
void counts_view_fill_full(rows *builder, const void *subject);
void counts_view_fill_bad_arguments(rows *builder, const void *subject);
void counts_view_fill_broken(rows *builder, const void *subject);

typedef struct counts_view_subject {
    const counts_answered *answered;
    core_str_t text;
} counts_view_subject;

#endif
