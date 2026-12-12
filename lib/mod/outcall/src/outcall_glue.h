#ifndef LIB_MOD_OUTCALL_SRC_OUTCALL_GLUE_H
#define LIB_MOD_OUTCALL_SRC_OUTCALL_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    OUTCALL_SLOT_WANT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    OUTCALL_SLOT_GO = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    OUTCALL_SLOT_RESULT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    OUTCALL_SLOT_DONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    OUTCALL_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    OUTCALL_SLOT_STORED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    OUTCALL_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6
};

const outcall_calls *outcall_read_calls(const ev_view *view);
bool outcall_emit_go(ev_out *out, const outcall_go *event);
bool outcall_emit_done(ev_out *out, const outcall_done *event);
bool outcall_send_go(ev_out *out, const outcall_go *event);
bool outcall_send_done(ev_out *out, const outcall_done *event);

void outcall_on_want(const ev_view *view, const ev_head *head, const outcall_want *event, ev_out *out);
void outcall_on_result(const ev_view *view, const ev_head *head, const outcall_result *event, ev_out *out);
void outcall_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void outcall_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void outcall_want_decide(const ev_view *view, const ev_head *head, const outcall_want *event, ev_out *out);
void outcall_result_decide(const ev_view *view, const ev_head *head, const outcall_result *event, ev_out *out);
void outcall_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void outcall_started_decide(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

typedef struct outcall_after {
    outcall_calls calls;
    ev_head head;
    bool begun;
    uint8_t reserved[7];
} outcall_after;

_Static_assert(sizeof(outcall_after) <= OUTCALL_SCRATCH_BYTES, "the copy of the queue fits the scratch");

outcall_after *outcall_after_of(ev_out *out);

void outcall_calls_on_want(outcall_calls *state, const ev_head *head, const outcall_want *event);
void outcall_calls_on_go(outcall_calls *state, const ev_head *head, const outcall_go *event);
void outcall_calls_on_result(outcall_calls *state, const ev_head *head, const outcall_result *event);
void outcall_calls_on_done(outcall_calls *state, const ev_head *head, const outcall_done *event);
void outcall_calls_on_tick(outcall_calls *state, const ev_head *head, const clock_tick *event);
void outcall_calls_on_started(outcall_calls *state, const ev_head *head, const ev_started *event);
void outcall_calls_on_wake(outcall_calls *state, const ev_head *head, const clock_wake *event);
void outcall_blobs_on_stored(outcall_blobs *state, const ev_head *head, const io_blob_stored *event);

#endif
