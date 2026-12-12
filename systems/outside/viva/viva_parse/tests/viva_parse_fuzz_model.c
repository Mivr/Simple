#include <stdlib.h>
#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz.h"

enum { SLOTS = 4, HOUR = 3600, ARG = 56, HASH = 32 };

static const uint8_t driver_map[10] = {0, 2, 2, 3, 5, 4, 8, 7, 5, 9};

void viva_parse_fuzz_require(bool holds) {
    if (!holds) abort();
}

uint8_t model_driver_outcome(uint8_t outcome) {
    return outcome < 10 ? driver_map[outcome] : 9;
}

static viva_parse_book *book_of(viva_parse_walk *walk, uint64_t go_seq) {
    for (uint32_t slot = 0; go_seq != 0 && slot < SLOTS; slot++) {
        if (walk->calls[slot].go_seq == go_seq) return &walk->calls[slot];
    }
    return NULL;
}

bool model_claims(const viva_parse_walk *walk, uint64_t go_seq, uint16_t *operation) {
    const viva_parse_book *book = book_of((viva_parse_walk *)(uintptr_t)walk, go_seq);
    if (book == NULL || book->answered != 0 || walk->walking != 0) return false;
    if (book->operation < VIVA_OP_SALES || book->operation > VIVA_OP_TOKEN) return false;
    *operation = book->operation;
    return true;
}

static void retire(viva_parse_walk *walk) {
    if (walk->current.held != 0) walk->ended = walk->current;
    memset(&walk->current, 0, sizeof walk->current);
}

static void stretch(viva_parse_walk *walk, uint64_t seq) {
    const viva_parse_book *book = book_of(walk, walk->active);
    if (book == NULL || walk->step_first == 0 || seq <= walk->step_first) return;
    if (walk->current.held == 0) {
        walk->current.held = 1;
        walk->current.first_seq = walk->step_first;
        walk->current.operation = book->operation;
        memcpy(walk->current.arg, book->arg, ARG);
    }
    walk->current.last_seq = seq - 1u;
}

static void finish(viva_parse_walk *walk, viva_parse_book *book) {
    book->answered = 1;
    if (book->go_seq != walk->active) return;
    walk->walking = 0;
    walk->slices = 0;
    walk->step_first = 0;
    memset(&walk->next, 0, sizeof walk->next);
    retire(walk);
}

static void fold_go(viva_parse_walk *walk, const outcall_go *sent, uint64_t seq) {
    uint32_t oldest = 0;
    if (sent->operation < VIVA_OP_SALES || sent->operation > VIVA_OP_TOKEN) return;
    for (uint32_t slot = 1; slot < SLOTS; slot++) {
        if (walk->calls[slot].go_seq < walk->calls[oldest].go_seq) oldest = slot;
    }
    memset(&walk->calls[oldest], 0, sizeof walk->calls[oldest]);
    walk->calls[oldest].go_seq = seq;
    walk->calls[oldest].call = sent->call;
    walk->calls[oldest].operation = sent->operation;
    memcpy(walk->calls[oldest].arg, sent->arg, ARG);
    walk->walking = 0;
    walk->slices = 0;
    memset(&walk->next, 0, sizeof walk->next);
    retire(walk);
}

static void fold_answered(viva_parse_walk *walk, const outcall_answered *answered, uint64_t seq) {
    viva_parse_book *book = book_of(walk, answered->go_seq);
    uint16_t operation = 0;
    if (book == NULL || !model_claims(walk, answered->go_seq, &operation)) return;
    retire(walk);
    walk->active = answered->go_seq;
    walk->step_first = seq + 1u;
    book->retry_after_s = answered->retry_after_s < HOUR ? answered->retry_after_s : HOUR;
}

static void fold_done(viva_parse_walk *walk, const outcall_done *done) {
    for (uint32_t slot = 0; slot < SLOTS; slot++) {
        if (walk->calls[slot].go_seq != 0 && walk->calls[slot].call == done->call) finish(walk, &walk->calls[slot]);
    }
}

static bool next_fits(const viva_parse_book *book, const viva_parse_next *next) {
    bool payees = book->operation == VIVA_OP_BENEFICIARIES;
    uint32_t rows_most = payees ? 128u : 832u;
    if (next->call != book->call || next->operation != book->operation || next->phase != (payees ? 1u : 0u)) return false;
    if (next->rows > rows_most || next->offset < 1u || next->offset > OUTCALL_ANSWER_MAX) return false;
    return memcmp(next->arg, book->arg, ARG) == 0;
}

static void fold_next(viva_parse_walk *walk, const viva_parse_next *next, uint64_t seq) {
    viva_parse_book *book = book_of(walk, next->go_seq);
    bool same = walk->walking != 0 && walk->next.go_seq == next->go_seq;
    if (book == NULL || book->answered != 0 || next->go_seq != walk->active) return;
    stretch(walk, seq);
    if (!next_fits(book, next)) {
        walk->walking = 0;
        walk->slices = 0;
        walk->step_first = 0;
        memset(&walk->next, 0, sizeof walk->next);
        return;
    }
    if (!same) walk->slices = 0;
    if (walk->slices < 255u) walk->slices++;
    walk->next = *next;
    walk->walking = 1;
}

static void restart(viva_parse_walk *walk) {
    viva_parse_range kept;
    retire(walk);
    kept = walk->ended;
    memset(walk, 0, sizeof *walk);
    walk->ended = kept;
}

static bool same_slice(const viva_parse_walk *walk, const viva_parse_slice *slice) {
    const viva_parse_next *next = &walk->next;
    if (walk->walking == 0 || slice->go_seq != next->go_seq || slice->offset != next->offset) return false;
    return slice->rows == next->rows && slice->phase == next->phase && memcmp(slice->hash, next->hash, HASH) == 0;
}

static void fold_result(viva_parse_walk *walk, const outcall_result *result, uint64_t seq) {
    viva_parse_book *book = book_of(walk, result->go_seq);
    if (book == NULL) return;
    if (book->go_seq == walk->active) stretch(walk, seq);
    finish(walk, book);
}

static void mark(viva_parse_range *range, const viva_pull_again *again) {
    if (range->held != 0 && range->operation == again->operation && memcmp(range->arg, again->arg, ARG) == 0) {
        range->answered = 1;
    }
}

static void fold_records(viva_parse_walk *walk, uint16_t kind, const void *payload, uint64_t seq) {
    if (kind == VIVA_PARSE_NEXT) fold_next(walk, payload, seq);
    if (kind == VIVA_OUTCALL_RESULT) fold_result(walk, payload, seq);
    if (kind == VIVA_PULL_AGAIN) mark(&walk->current, payload);
    if (kind == VIVA_PULL_AGAIN) mark(&walk->ended, payload);
    if (kind == VIVA_PARSE_SLICE && same_slice(walk, payload)) walk->step_first = seq + 1u;
}

static void fold_clock(viva_parse_walk *walk, uint16_t kind, const void *payload) {
    clock_tick tick;
    clock_wake wake;
    if (kind == VIVA_CLOCK_TICK) {
        memcpy(&tick, payload, sizeof tick);
        walk->wake_s = 0;
        walk->tick_at_s = tick.at_s;
    }
    if (kind == VIVA_CLOCK_WAKE) {
        memcpy(&wake, payload, sizeof wake);
        walk->wake_s = clockwake_fold(walk->wake_s, &wake);
    }
}

void viva_parse_model_fold(viva_parse_walk *walk, uint16_t kind, const void *payload, uint64_t seq) {
    fold_clock(walk, kind, payload);
    if (kind == VIVA_OUTCALL_GO) fold_go(walk, payload, seq);
    if (kind == VIVA_OUTCALL_ANSWERED) fold_answered(walk, payload, seq);
    if (kind == VIVA_OUTCALL_DONE) fold_done(walk, payload);
    if (kind == EV_KIND_STARTED) restart(walk);
    fold_records(walk, kind, payload, seq);
}

static bool open_range(const viva_parse_range *range, uint64_t seq) {
    return range->held != 0 && range->answered == 0 && seq >= range->first_seq && seq <= range->last_seq;
}

bool viva_parse_model_refusal(const viva_parse_walk *walk, uint64_t origin_seq, viva_pull_again *again) {
    const viva_parse_range *range = NULL;
    if (origin_seq == 0) return false;
    if (open_range(&walk->current, origin_seq)) range = &walk->current;
    else if (open_range(&walk->ended, origin_seq)) range = &walk->ended;
    if (range == NULL || range->operation < VIVA_OP_SALES || range->operation > VIVA_OP_ACCOUNT_TXNS) return false;
    memset(again, 0, sizeof *again);
    again->operation = range->operation;
    memcpy(again->arg, range->arg, ARG);
    return true;
}
