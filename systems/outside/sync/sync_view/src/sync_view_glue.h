#ifndef SYSTEMS_OUTSIDE_SYNC_SYNC_VIEW_SRC_SYNC_VIEW_GLUE_H
#define SYSTEMS_OUTSIDE_SYNC_SYNC_VIEW_SRC_SYNC_VIEW_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/outside/shared/outside_money/outside_money.h"
#include "systems/outside/shared/outside_status/outside_status.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "systems/outside/sync/sync_view/sync_view.h"

typedef struct sync_view_subject {
    const sync_answered *answered;
    const outside_status_status *status;
    const outside_venue_venue *venue;
    const outside_money_money *money;
    core_str_t text;
} sync_view_subject;

typedef struct sync_view_plan {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} sync_view_plan;

typedef struct sync_view_counts {
    uint32_t waiting;
    uint32_t failed;
} sync_view_counts;

const outside_status_status *sync_view_read_status(const ev_view *view);
const outside_venue_venue *sync_view_read_venue(const ev_view *view);
const outside_money_money *sync_view_read_money(const ev_view *view);
unsigned char *sync_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void sync_view_on_sync_answered(const ev_view *view, const ev_head *head, const sync_answered *event, ev_out *out);

sync_view_plan sync_view_plan_for(const sync_answered *event, uint32_t tail_bytes);

void sync_view_fill_status(rows *builder, const void *subject);
void sync_view_fill_requested(rows *builder, const void *subject);
void sync_view_fill_bad_arguments(rows *builder, const void *subject);
void sync_view_fill_broken(rows *builder, const void *subject);

const char *sync_view_name_of(unsigned adapter);
void sync_view_put_line(rows *builder, const sync_view_subject *subject, unsigned adapter);
void sync_view_put_outcome(rows *builder, uint8_t outcome);
sync_view_counts sync_view_counts_of(const sync_view_subject *subject, unsigned adapter);

#endif
