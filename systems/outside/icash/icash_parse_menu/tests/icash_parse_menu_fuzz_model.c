#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_fuzz.h"

static const uint8_t driver_map[10] = {0, 2, 2, 3, 5, 4, 8, 7, 5, 9};

static bool owned(uint16_t operation) {
    return operation == 0 || operation == 1 || (operation >= 6 && operation <= 10);
}

static bool listing(uint16_t operation) {
    return operation == 1 || operation == 8;
}

static icash_parse_menu_go *any_go(icash_parse_menu_menu *state, uint64_t go_seq) {
    for (uint32_t slot = 0; slot < 4; slot++) {
        if (go_seq != 0 && state->gos[slot].used != 0 && state->gos[slot].go_seq == go_seq) return &state->gos[slot];
    }
    return NULL;
}

static const icash_parse_menu_go *claim(const icash_parse_menu_menu *state, uint64_t go_seq) {
    for (uint32_t slot = 0; slot < 4; slot++) {
        const icash_parse_menu_go *sent = &state->gos[slot];
        if (go_seq != 0 && sent->used != 0 && sent->taken == 0 && sent->go_seq == go_seq) return sent;
    }
    return NULL;
}

bool model_claimed(const icash_parse_menu_menu *state, uint64_t go_seq, uint16_t *operation) {
    const icash_parse_menu_go *sent = claim(state, go_seq);
    if (sent != NULL) *operation = sent->operation;
    return sent != NULL;
}

static void label(icash_parse_menu_range *range, uint16_t operation, const uint8_t *arg) {
    if (range->used == 0 || range->operation != 0) return;
    range->operation = operation;
    memcpy(range->arg, arg, 56);
}

static void retire(icash_parse_menu_menu *state) {
    if (state->current.used == 0) return;
    state->last = state->current;
    memset(&state->current, 0, sizeof state->current);
}

static void fold_go(icash_parse_menu_menu *state, const outcall_go *sent, uint64_t seq) {
    uint32_t slot = state->go_next % 4;
    if (!owned(sent->operation) || seq == 0) return;
    memset(&state->gos[slot], 0, sizeof state->gos[slot]);
    state->gos[slot].go_seq = seq;
    state->gos[slot].call = sent->call;
    state->gos[slot].operation = sent->operation;
    state->gos[slot].used = 1;
    memcpy(state->gos[slot].arg, sent->arg, 56);
    state->go_next = (slot + 1u) % 4;
}

static void fold_next(icash_parse_menu_menu *state, const icash_parse_next *next) {
    icash_parse_menu_walk *walk = &state->walk;
    uint64_t count = walk->open != 0 && walk->go_seq == next->go_seq ? (uint64_t)walk->slices + 1u : 1u;
    icash_parse_menu_go *sent;
    if (!listing(next->operation)) return;
    memset(walk, 0, sizeof *walk);
    *walk = (icash_parse_menu_walk){.go_seq = next->go_seq, .call = next->call, .offset = next->offset,
                                    .rows = next->rows, .operation = next->operation, .open = 1, .phase = next->phase};
    walk->slices = count > UINT32_MAX ? UINT32_MAX : (uint32_t)count;
    memcpy(walk->hash, next->hash, 32);
    memcpy(walk->arg, next->arg, 56);
    memcpy(walk->done, next->done, 48);
    sent = any_go(state, next->go_seq);
    if (sent != NULL) sent->taken = 1;
    label(&state->current, next->operation, next->arg);
}

static void fold_result(icash_parse_menu_menu *state, const outcall_result *result) {
    icash_parse_menu_go *sent = any_go(state, result->go_seq);
    bool ends = state->walk.open != 0 && state->walk.go_seq == result->go_seq;
    if (sent == NULL && !ends) return;
    if (ends) label(&state->current, state->walk.operation, state->walk.arg);
    if (sent != NULL) sent->taken = 1;
    if (sent != NULL) label(&state->current, sent->operation, sent->arg);
    retire(state);
    if (ends) memset(&state->walk, 0, sizeof state->walk);
}

static void fold_again(icash_parse_menu_menu *state, const icash_pull_again *again) {
    icash_parse_menu_range *ranges[2] = {&state->current, &state->last};
    for (uint32_t index = 0; index < 2; index++) {
        icash_parse_menu_range *range = ranges[index];
        if (range->used != 0 && range->operation == again->operation && memcmp(range->arg, again->arg, 56) == 0) {
            range->again = 1;
        }
    }
}

static void fold_put(icash_parse_menu_menu *state, uint64_t seq) {
    icash_parse_menu_range *range = &state->current;
    if (seq == 0) return;
    if (range->used == 0) *range = (icash_parse_menu_range){.low_seq = seq, .high_seq = seq, .used = 1};
    range->low_seq = seq < range->low_seq ? seq : range->low_seq;
    range->high_seq = seq > range->high_seq ? seq : range->high_seq;
    if (state->walk.open != 0) label(range, state->walk.operation, state->walk.arg);
}

static void fold_started(icash_parse_menu_menu *state) {
    if (state->walk.open != 0) label(&state->current, state->walk.operation, state->walk.arg);
    retire(state);
    memset(&state->walk, 0, sizeof state->walk);
    memset(state->gos, 0, sizeof state->gos);
    state->go_next = 0;
}

static void fold_clock(icash_parse_menu_menu *state, uint16_t kind, const unsigned char *payload) {
    clock_tick tick;
    clock_wake wake;
    uint32_t after;
    if (kind == ICASH_CLOCK_TICK) {
        memcpy(&tick, payload, sizeof tick);
        state->wake_s = 0;
        state->tick_at_s = tick.at_s;
        return;
    }
    memcpy(&wake, payload, sizeof wake);
    after = wake.after_s == 0 ? 1u : wake.after_s;
    if (state->wake_s == 0 || after < state->wake_s) state->wake_s = after;
}

void menu_model_fold(icash_parse_menu_menu *state, uint16_t kind, const unsigned char *payload, uint64_t seq) {
    outcall_go sent;
    icash_parse_next next;
    outcall_result result;
    icash_pull_again again;
    if (kind == ICASH_CLOCK_TICK || kind == ICASH_CLOCK_WAKE) {
        fold_clock(state, kind, payload);
        return;
    }
    if (kind == ICASH_OUTCALL_GO) memcpy(&sent, payload, sizeof sent);
    if (kind == ICASH_OUTCALL_GO) fold_go(state, &sent, seq);
    else if (kind == ICASH_PARSE_NEXT) fold_next(state, memcpy(&next, payload, sizeof next));
    else if (kind == ICASH_OUTCALL_RESULT) fold_result(state, memcpy(&result, payload, sizeof result));
    else if (kind == ICASH_PULL_AGAIN) fold_again(state, memcpy(&again, payload, sizeof again));
    else if (kind == EV_KIND_STARTED) fold_started(state);
    else fold_put(state, seq);
}

static bool is_put(uint16_t kind) {
    return kind == OUTSIDE_FOREIGN_POS_PUT_GROUP || kind == OUTSIDE_FOREIGN_POS_PUT_ITEM ||
           kind == OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME || kind == OUTSIDE_FOREIGN_POS_PULL_COMPLETE ||
           kind == OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME || kind == OUTSIDE_FOREIGN_POS_PUT_CATEGORY ||
           kind == OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE;
}

static uint8_t outcome_of(uint8_t answer, uint16_t status) {
    static const uint8_t outcomes[12] = {0, 0, 0, 1, 0, 1, 1, 6, 6, 1, 4, 4};
    if (answer == ICASH_ANSWER_HTTP_ERROR && status == 429) return OUTCALL_OUTCOME_LIMITED;
    if (answer == ICASH_ANSWER_HTTP_ERROR && (status == 401 || status == 403)) return OUTCALL_OUTCOME_UNAUTHORIZED;
    return answer < 12 ? outcomes[answer] : 0xFF;
}

static bool result_holds(const fuzz_output *last, uint64_t go_seq, uint16_t status) {
    outcall_result result;
    icash_done done;
    icash_done zero;
    if (last->head.kind != ICASH_OUTCALL_RESULT) return false;
    memcpy(&result, last->payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    memset(&zero, 0, sizeof zero);
    zero.answer = ICASH_ANSWER_MALFORMED;
    if (done.answer == ICASH_ANSWER_MALFORMED && memcmp(&done, &zero, sizeof zero) != 0) return false;
    if (done.answer == ICASH_ANSWER_NONE) return result.go_seq == go_seq;
    return result.go_seq == go_seq && result.outcome == outcome_of(done.answer, status);
}

static uint32_t count_of(uint16_t kind, uint32_t count) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) seen += menu_fuzz_output_at(index)->head.kind == kind ? 1u : 0u;
    return seen;
}

static bool puts_before(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const fuzz_output *made = menu_fuzz_output_at(index);
        if (!is_put(made->head.kind) || count_of(made->head.kind, count) > ICASH_PARSE_MENU_EMITS_MAX) return false;
    }
    return true;
}

static bool puts_end_well(uint32_t count, uint32_t slices) {
    const fuzz_output *last = menu_fuzz_output_at(count - 1u);
    outcall_result result;
    icash_done done;
    if (count < 2 || last->head.kind != ICASH_OUTCALL_RESULT || slices >= ICASH_PARSE_MENU_SLICES_MAX - 1u) return true;
    memcpy(&result, last->payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    return done.answer != ICASH_ANSWER_MALFORMED;
}

static bool answer_kind_holds(const fuzz_output *last, uint16_t operation) {
    outcall_result result;
    icash_done done;
    memcpy(&result, last->payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    if (operation == ICASH_OP_LOGIN) return done.answer != ICASH_ANSWER_DATA && done.answer != ICASH_ANSWER_CHANGE_DONE;
    if (listing(operation)) return done.answer != ICASH_ANSWER_LOGGED_IN && done.answer != ICASH_ANSWER_CHANGE_DONE;
    return done.answer != ICASH_ANSWER_DATA && done.answer != ICASH_ANSWER_LOGGED_IN;
}

static bool refusal_first(const icash_parse_menu_go *sent, uint32_t count) {
    const fuzz_output *last = menu_fuzz_output_at(count - 1u);
    const fuzz_output *first = menu_fuzz_output_at(0);
    outcall_result result;
    icash_done done;
    icash_refusal_text text;
    memcpy(&result, last->payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    if (count == 1) return done.answer != ICASH_ANSWER_CHANGE_REFUSED;
    memcpy(&text, first->payload, sizeof text);
    return count == 2 && first->head.kind == ICASH_REFUSAL_TEXT && text.call == sent->call &&
           done.answer == ICASH_ANSWER_CHANGE_REFUSED;
}

static bool next_holds(const icash_parse_menu_go *sent, const outcall_answered *answered, const fuzz_output *last) {
    icash_parse_next next;
    memcpy(&next, last->payload, sizeof next);
    if (answered->in_blob == 0 || next.go_seq != answered->go_seq || next.operation != sent->operation) return false;
    return memcmp(next.hash, answered->blob_hash, 32) == 0 && next.rows > 0 && next.call == sent->call;
}

static bool body_answer_holds(const icash_parse_menu_go *sent, const outcall_answered *answered, uint32_t count) {
    const fuzz_output *last = menu_fuzz_output_at(count - 1u);
    if (!listing(sent->operation)) return refusal_first(sent, count) && result_holds(last, answered->go_seq, 200);
    if (!puts_before(count - 1u) || (answered->in_blob != 0 && !puts_end_well(count, 0))) return false;
    if (last->head.kind != ICASH_PARSE_NEXT) return result_holds(last, answered->go_seq, 200);
    return next_holds(sent, answered, last);
}

static bool plain_answer_holds(const icash_parse_menu_go *sent, const outcall_answered *answered, uint32_t count) {
    const fuzz_output *last = menu_fuzz_output_at(count - 1u);
    outcall_result result;
    memcpy(&result, last->payload, sizeof result);
    if (answered->outcome != 0) {
        uint8_t mapped = driver_map[answered->outcome > 9 ? 9 : answered->outcome];
        return count == 1 && result_holds(last, answered->go_seq, 0) && result.outcome == mapped;
    }
    if (answered->status != 200) return count == 1 && result_holds(last, answered->go_seq, answered->status);
    if (sent->operation == ICASH_OP_LOGIN) return count == 1 && result_holds(last, answered->go_seq, 200);
    return body_answer_holds(sent, answered, count);
}

bool menu_model_answer_holds(const icash_parse_menu_menu *state, const outcall_answered *answered) {
    const icash_parse_menu_go *sent = claim(state, answered->go_seq);
    uint32_t count = menu_fuzz_outputs();
    const fuzz_output *last;
    if (sent == NULL) return count == 0;
    if (count == 0) return false;
    last = menu_fuzz_output_at(count - 1u);
    if (last->head.kind == ICASH_OUTCALL_RESULT && !answer_kind_holds(last, sent->operation)) return false;
    return plain_answer_holds(sent, answered, count);
}

static bool walk_fits(const icash_parse_menu_walk *walk) {
    return walk->open != 0 && walk->offset <= 1048576u && walk->rows <= 1048576u && walk->phase <= 7u;
}

uint32_t menu_model_need(const icash_parse_menu_menu *state) {
    return walk_fits(&state->walk) ? 1u : 0u;
}

bool menu_model_tick_holds(const icash_parse_menu_menu *state) {
    const fuzz_output *made = menu_fuzz_output_at(0);
    icash_parse_slice slice;
    if (!walk_fits(&state->walk)) return menu_fuzz_outputs() == 0;
    if (menu_fuzz_outputs() != 1 || made->head.kind != ICASH_PARSE_SLICE) return false;
    memcpy(&slice, made->payload, sizeof slice);
    return slice.go_seq == state->walk.go_seq && slice.offset == state->walk.offset &&
           slice.rows == state->walk.rows && slice.phase == state->walk.phase &&
           memcmp(slice.hash, state->walk.hash, 32) == 0;
}

static bool slice_of(const icash_parse_menu_walk *walk, const icash_parse_slice *slice) {
    if (walk->open == 0 || slice->go_seq != walk->go_seq || slice->offset != walk->offset) return false;
    return slice->rows == walk->rows && slice->phase == walk->phase && memcmp(slice->hash, walk->hash, 32) == 0;
}

bool menu_model_slice_holds(const icash_parse_menu_menu *state, const icash_parse_slice *slice) {
    const icash_parse_menu_walk *walk = &state->walk;
    uint32_t count = menu_fuzz_outputs();
    const fuzz_output *last = menu_fuzz_output_at(count == 0 ? 0 : count - 1u);
    if (!slice_of(walk, slice)) return count == 0;
    if (count == 0 || !puts_before(count - 1u) || !puts_end_well(count, walk->slices)) return false;
    return last->head.kind == ICASH_PARSE_NEXT || result_holds(last, walk->go_seq, 200);
}

static const icash_parse_menu_range *range_at(const icash_parse_menu_menu *state, uint64_t seq) {
    const icash_parse_menu_range *ranges[2] = {&state->current, &state->last};
    for (uint32_t index = 0; index < 2; index++) {
        if (ranges[index]->used != 0 && ranges[index]->low_seq <= seq && seq <= ranges[index]->high_seq) {
            return ranges[index];
        }
    }
    return NULL;
}

bool menu_model_refusal_holds(const icash_parse_menu_menu *state, const ev_step_refused *refused, uint16_t system) {
    const icash_parse_menu_range *range = range_at(state, refused->origin_seq);
    const fuzz_output *made = menu_fuzz_output_at(0);
    icash_pull_again again;
    bool answers = refused->origin_seq != 0 && refused->origin_system == system && range != NULL &&
                   range->again == 0 && listing(range->operation);
    if (!answers) return menu_fuzz_outputs() == 0;
    if (menu_fuzz_outputs() != 1 || made->head.kind != ICASH_PULL_AGAIN) return false;
    memcpy(&again, made->payload, sizeof again);
    return again.operation == range->operation && memcmp(again.arg, range->arg, 56) == 0;
}
