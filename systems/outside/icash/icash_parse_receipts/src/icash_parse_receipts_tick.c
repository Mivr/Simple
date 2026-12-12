#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

enum { HTTP_OK = 200 };

bool icash_parse_receipts_walk_in_ranges(const icash_parse_receipts_walk *walk) {
    return walk->offset <= ICASH_WALK_BYTES_MAX && walk->rows <= ICASH_WALK_BYTES_MAX &&
           walk->phase <= ICASH_WALK_PHASE_MAX;
}

bool icash_parse_receipts_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const icash_parse_receipts_receipts *receipts = icash_parse_receipts_read_receipts(view);
    icash_parse_slice slice;
    (void)head;
    (void)event;
    if (receipts == NULL || receipts->walk.open == 0 || !icash_parse_receipts_walk_in_ranges(&receipts->walk)) return false;
    memset(&slice, 0, sizeof slice);
    slice.go_seq = receipts->walk.go_seq;
    memcpy(slice.hash, receipts->walk.hash, sizeof slice.hash);
    slice.offset = receipts->walk.offset;
    slice.rows = receipts->walk.rows;
    slice.phase = receipts->walk.phase;
    return icash_parse_receipts_emit_parse_slice(out, &slice);
}

static bool slice_of_walk(const icash_parse_receipts_walk *walk, const icash_parse_slice *event) {
    if (walk->open == 0 || event->go_seq != walk->go_seq || event->phase != walk->phase) return false;
    if (event->offset != walk->offset || event->rows != walk->rows) return false;
    return memcmp(event->hash, walk->hash, sizeof walk->hash) == 0;
}

static receipts_run *run_for(const ev_view *view, ev_out *out, const icash_parse_receipts_walk *walk) {
    uint32_t room = 0;
    receipts_run *run = ev_scratch(out, &room);
    if (run == NULL || room < sizeof *run) return NULL;
    icash_parse_receipts_run_open(run, out, walk->operation, walk->arg);
    run->tills = icash_parse_receipts_tills_of(view);
    run->base.go_seq = walk->go_seq;
    run->base.http_status = HTTP_OK;
    run->base.exchanged = 1;
    run->resumed = true;
    run->total_ok = (walk->phase & ICASH_PARSE_RECEIPTS_PHASE_TOTAL) != 0;
    run->from_row = walk->rows;
    run->from_offset = walk->offset;
    memcpy(&run->done, walk->done, sizeof run->done);
    run->done.rows = walk->rows;
    return run;
}

void icash_parse_receipts_slice_decide(const ev_view *view, const ev_head *head, const icash_parse_slice *event,
                                       ev_out *out) {
    const icash_parse_receipts_receipts *receipts = icash_parse_receipts_read_receipts(view);
    bool ours = receipts != NULL && slice_of_walk(&receipts->walk, event);
    receipts_run *run = ours ? run_for(view, out, &receipts->walk) : NULL;
    uint32_t bytes = 0;
    const unsigned char *blob;
    (void)head;
    if (run == NULL) return;
    blob = ev_view_blob(view, event->hash, &bytes);
    run->ended = RECEIPTS_SLICE_MALFORMED;
    if (blob != NULL && bytes <= ICASH_WALK_BYTES_MAX) {
        core_str_t body = {(const char *)blob, bytes};
        run->ended = icash_parse_receipts_slice(run, body);
    }
    (void)icash_parse_receipts_conclude(out, &receipts->walk, &run->base, run);
}
