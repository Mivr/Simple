#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

void icash_parse_menu_run_open(menu_run *run, ev_out *out, uint16_t operation, const uint8_t arg[ICASH_ARG_BYTES]) {
    memset(run, 0, sizeof *run);
    run->out = out;
    run->operation = operation;
    memcpy(&run->arg, arg, sizeof run->arg);
}

static bool list_shape(const menu_survey *survey) {
    return survey->data == MENU_SHAPE_OBJECT && survey->list == MENU_SHAPE_ARRAY;
}

uint8_t icash_parse_menu_slice(menu_run *run, core_str_t body) {
    if (!icash_parse_menu_survey(&run->reader, body, &run->survey)) return MENU_SLICE_MALFORMED;
    if (run->survey.status == MENU_STATUS_ZERO) return MENU_SLICE_REFUSED;
    if (run->survey.status != MENU_STATUS_ONE || !list_shape(&run->survey)) return MENU_SLICE_MALFORMED;
    if (!icash_parse_menu_reader_open(&run->reader, body)) return MENU_SLICE_MALFORMED;
    memset(&run->done, 0, sizeof run->done);
    run->done.last_id = run->arg.prev_id;
    run->done.total = run->survey.total_ok ? run->survey.total : 0;
    if (run->operation == ICASH_OP_ITEMS) return icash_parse_menu_items(run);
    if (run->operation == ICASH_OP_GROUPS) return icash_parse_menu_groups(run);
    return MENU_SLICE_MALFORMED;
}

bool icash_parse_menu_emit_verdict(ev_out *out, const outcall_result *base, const menu_verdict *verdict, uint32_t call) {
    outcall_result result = *base;
    if (verdict->refusal != 0) {
        icash_refusal_text text;
        memset(&text, 0, sizeof text);
        text.call = call;
        memcpy(text.reason, verdict->reason, sizeof text.reason);
        if (!icash_parse_menu_emit_refusal_text(out, &text)) return false;
    }
    result.outcome = verdict->outcome;
    memcpy(result.done_arg, &verdict->done, sizeof result.done_arg);
    return icash_parse_menu_emit_result(out, &result);
}

static bool emit_next(ev_out *out, const icash_parse_menu_walk *walk, const menu_run *run) {
    icash_parse_next next;
    memset(&next, 0, sizeof next);
    next.go_seq = walk->go_seq;
    next.call = walk->call;
    next.operation = walk->operation;
    next.offset = run->next_offset;
    next.rows = run->done.rows;
    memcpy(next.hash, walk->hash, sizeof next.hash);
    memcpy(next.arg, walk->arg, sizeof next.arg);
    memcpy(next.done, &run->done, sizeof next.done);
    return icash_parse_menu_emit_parse_next(out, &next);
}

static bool emit_data(ev_out *out, const outcall_result *base, const menu_run *run) {
    outcall_result result = *base;
    icash_done done = run->done;
    done.answer = ICASH_ANSWER_DATA;
    result.commands = run->commands;
    result.outcome = OUTCALL_OUTCOME_OK;
    memcpy(result.done_arg, &done, sizeof result.done_arg);
    return icash_parse_menu_emit_result(out, &result);
}

bool icash_parse_menu_conclude(ev_out *out, const icash_parse_menu_walk *walk, const outcall_result *base,
                               const menu_run *run) {
    menu_verdict verdict;
    uint8_t ended = run->ended;
    bool last_slice = walk->slices >= ICASH_PARSE_MENU_SLICES_MAX - 1u;
    if (ended == MENU_SLICE_MORE && (walk->open == 0 || last_slice)) ended = MENU_SLICE_MALFORMED;
    if (ended == MENU_SLICE_MORE) return emit_next(out, walk, run);
    if (ended == MENU_SLICE_DONE) return emit_data(out, base, run);
    icash_parse_menu_verdict_of(ICASH_ANSWER_MALFORMED, OUTCALL_OUTCOME_BAD_ANSWER, &verdict);
    return icash_parse_menu_emit_verdict(out, base, &verdict, walk->call);
}
