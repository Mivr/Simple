#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

enum { HTTP_OK = 200 };

bool icash_parse_menu_walk_in_ranges(const icash_parse_menu_walk *walk) {
    return walk->offset <= ICASH_WALK_BYTES_MAX && walk->rows <= ICASH_WALK_BYTES_MAX && walk->phase <= ICASH_WALK_PHASE_MAX;
}

bool icash_parse_menu_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const icash_parse_menu_menu *menu = icash_parse_menu_read_menu(view);
    icash_parse_slice slice;
    (void)head;
    (void)event;
    if (menu == NULL || menu->walk.open == 0 || !icash_parse_menu_walk_in_ranges(&menu->walk)) return false;
    memset(&slice, 0, sizeof slice);
    slice.go_seq = menu->walk.go_seq;
    memcpy(slice.hash, menu->walk.hash, sizeof slice.hash);
    slice.offset = menu->walk.offset;
    slice.rows = menu->walk.rows;
    slice.phase = menu->walk.phase;
    return icash_parse_menu_emit_parse_slice(out, &slice);
}

static bool slice_of_walk(const icash_parse_menu_walk *walk, const icash_parse_slice *event) {
    if (walk->open == 0 || event->go_seq != walk->go_seq || event->phase != walk->phase) return false;
    if (event->offset != walk->offset || event->rows != walk->rows) return false;
    return memcmp(event->hash, walk->hash, sizeof walk->hash) == 0;
}

static void read_slice(const icash_parse_menu_walk *walk, menu_run *run, core_str_t body) {
    run->from_row = walk->rows;
    run->from_offset = walk->offset;
    run->ended = icash_parse_menu_slice(run, body);
    if (run->ended == MENU_SLICE_REFUSED) run->ended = MENU_SLICE_MALFORMED;
}

static menu_run *run_for(ev_out *out, const icash_parse_menu_walk *walk) {
    uint32_t room = 0;
    menu_run *run = ev_scratch(out, &room);
    if (run == NULL || room < sizeof *run) return NULL;
    icash_parse_menu_run_open(run, out, walk->operation, walk->arg);
    run->base.go_seq = walk->go_seq;
    run->base.http_status = HTTP_OK;
    run->base.exchanged = 1;
    return run;
}

void icash_parse_menu_slice_decide(const ev_view *view, const ev_head *head, const icash_parse_slice *event,
                                   ev_out *out) {
    const icash_parse_menu_menu *menu = icash_parse_menu_read_menu(view);
    menu_run *run = menu != NULL && slice_of_walk(&menu->walk, event) ? run_for(out, &menu->walk) : NULL;
    uint32_t bytes = 0;
    const unsigned char *blob;
    (void)head;
    if (run == NULL) return;
    blob = ev_view_blob(view, event->hash, &bytes);
    if (blob != NULL && bytes <= ICASH_WALK_BYTES_MAX) {
        core_str_t body = {(const char *)blob, bytes};
        read_slice(&menu->walk, run, body);
        (void)icash_parse_menu_conclude(out, &menu->walk, &run->base, run);
        return;
    }
    icash_parse_menu_verdict_of(ICASH_ANSWER_MALFORMED, OUTCALL_OUTCOME_BAD_ANSWER, &run->verdict);
    (void)icash_parse_menu_emit_verdict(out, &run->base, &run->verdict, menu->walk.call);
}
