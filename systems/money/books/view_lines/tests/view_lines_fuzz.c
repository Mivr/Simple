#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/books/view_lines/tests/view_lines_bench.h"
#include "systems/money/books/view_lines/tests/view_lines_fuzz_seed.h"
#include "systems/money/books/view_lines/tests/view_lines_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 160, KIT_EVERY = 64, RESULTS_MAX = 50 };

static const char *const days[] = {"2026-10-28", "2026-11-01", "2026-11-03", "2026-11-15", "2026-11-30", "2026-12-01"};

typedef struct fuzz_call {
    books_answered answered;
    books_answered_batch batch;
    bool is_batch;
    bool without_book;
    bool without_matches;
    bool without_ledger;
    bool without_scratch;
    uint8_t reserved[3];
    uint32_t tail_bytes;
    _Alignas(8) unsigned char tail[RESULTS_MAX * sizeof(books_line_result)];
    books_line_result results[RESULTS_MAX];
} fuzz_call;

static uint16_t pick_tool(fuzz_cursor *source) {
    uint8_t pick = view_lines_fuzz_byte(source) % 16u;
    if (pick < 10u) return (uint16_t)view_lines_fuzz_pick(source, 5);
    if (pick < 14u) return (uint16_t)(5u + view_lines_fuzz_pick(source, 18));
    return (uint16_t)(view_lines_fuzz_word(source) % 160u);
}

static uint8_t pick_outcome(fuzz_cursor *source, uint16_t tool) {
    uint8_t pick = view_lines_fuzz_byte(source) % 16u;
    if (pick == 0u) return view_lines_fuzz_byte(source);
    if (pick == 1u) return (uint8_t)(1u + view_lines_fuzz_pick(source, 6));
    if (tool == 0u || tool == 4u) return BOOKS_OUTCOME_READ;
    return (uint8_t)(BOOKS_OUTCOME_DONE + view_lines_fuzz_pick(source, 3));
}

static void answered_days(fuzz_cursor *source, books_answered *answered) {
    int32_t first = lines_day(days[view_lines_fuzz_pick(source, 6)]);
    answered->from_day = view_lines_fuzz_byte(source) % 8u == 0 ? (int32_t)view_lines_fuzz_word(source) % 90000 : first;
    answered->to_day = view_lines_fuzz_byte(source) % 8u == 0 ? (int32_t)view_lines_fuzz_word(source) % 90000
            : first + (int32_t)view_lines_fuzz_pick(source, 70);
    answered->month_day = view_lines_fuzz_byte(source) % 2u == 0 ? lines_day("2026-11-01") : 0;
    if (view_lines_fuzz_byte(source) % 8u == 0) answered->month_day = (int32_t)view_lines_fuzz_word(source) % 90000;
    answered->month_given = (uint8_t)view_lines_fuzz_pick(source, 2);
}

static void answered_fields(fuzz_cursor *source, books_answered *answered) {
    answered->account = view_lines_fuzz_byte(source) % 4u == 0 ? (uint8_t)view_lines_fuzz_pick(source, 20) : (uint8_t)view_lines_fuzz_pick(source, 3);
    answered->subject = view_lines_fuzz_byte(source) % 4u == 0 ? view_lines_fuzz_word(source) % 2000u : view_lines_fuzz_pick(source, 8);
    answered->reason = view_lines_fuzz_byte(source) % 4u == 0 ? (uint8_t)view_lines_fuzz_pick(source, 20) : (uint8_t)view_lines_fuzz_pick(source, 15);
    answered->refusal = view_lines_fuzz_byte(source) % 6u == 0 ? 1u : 0u;
    answered->added = (uint8_t)view_lines_fuzz_pick(source, 2);
    answered->offset = view_lines_fuzz_byte(source) % 4u == 0 ? view_lines_fuzz_word(source) % 1100u : view_lines_fuzz_pick(source, 3);
    answered->source = view_lines_fuzz_byte(source) % 12u == 0 ? view_lines_fuzz_byte(source) : (uint8_t)(1u + view_lines_fuzz_pick(source, 2));
    answered->status = view_lines_fuzz_byte(source) % 12u == 0 ? view_lines_fuzz_byte(source) : (uint8_t)(1u + view_lines_fuzz_pick(source, 3));
    answered_days(source, answered);
}

static void make_tail(fuzz_cursor *source, fuzz_call *call) {
    for (uint32_t place = 0; place < call->tail_bytes; place++) call->tail[place] = (unsigned char)('a' + (place + view_lines_fuzz_byte(source)) % 26u);
}

static uint8_t batch_outcome(fuzz_cursor *source) {
    if (view_lines_fuzz_byte(source) % 10u == 0) return (uint8_t)view_lines_fuzz_pick(source, 8);
    return (uint8_t)(BOOKS_OUTCOME_DONE + view_lines_fuzz_pick(source, 3));
}

static void batch_results(fuzz_cursor *source, fuzz_call *call) {
    for (uint32_t place = 0; place < call->tail_bytes / sizeof(books_line_result); place++) {
        books_line_result result = lines_result((uint8_t)(1u + view_lines_fuzz_pick(source, 3)), days[view_lines_fuzz_pick(source, 6)],
                                                view_lines_fuzz_wide(source), (uint8_t)view_lines_fuzz_pick(source, 16));
        result.stopped_field = view_lines_fuzz_byte(source) % 4u == 0 ? (uint8_t)view_lines_fuzz_pick(source, 6) : 0u;
        result.stopped_reason = (uint8_t)view_lines_fuzz_pick(source, 16);
        memcpy(call->tail + place * sizeof result, &result, sizeof result);
        call->results[place] = result;
    }
}

static void make_batch(fuzz_cursor *source, fuzz_call *call) {
    uint16_t count = view_lines_fuzz_byte(source) % 16u == 0 ? (uint16_t)view_lines_fuzz_pick(source, 60) : (uint16_t)(1u + view_lines_fuzz_pick(source, 4));
    uint16_t tool = view_lines_fuzz_byte(source) % 12u == 0 ? (uint16_t)view_lines_fuzz_pick(source, 24) : 3u;
    books_answered base = lines_answered(tool, BOOKS_OUTCOME_DONE);
    call->batch = lines_batch_answered((uint16_t)view_lines_fuzz_pick(source, 8), count, batch_outcome(source));
    call->batch.call = base.call;
    call->tail_bytes = count <= RESULTS_MAX && view_lines_fuzz_byte(source) % 16u != 0 ? count * (uint32_t)sizeof(books_line_result) : 0u;
    batch_results(source, call);
}

static void make_call(fuzz_cursor *source, fuzz_call *call) {
    uint16_t tool = pick_tool(source);
    memset(call, 0, sizeof *call);
    call->is_batch = view_lines_fuzz_byte(source) % 6u == 0;
    call->without_book = view_lines_fuzz_byte(source) % 32u == 0;
    call->without_matches = view_lines_fuzz_byte(source) % 32u == 0;
    call->without_ledger = view_lines_fuzz_byte(source) % 32u == 0;
    call->without_scratch = view_lines_fuzz_byte(source) % 32u == 0;
    if (call->is_batch) {
        make_batch(source, call);
        return;
    }
    call->answered = lines_answered(tool, pick_outcome(source, tool));
    answered_fields(source, &call->answered);
    call->tail_bytes = view_lines_fuzz_byte(source) % 4u == 0 ? 1u + view_lines_fuzz_byte(source) % TAIL_CAP : 0u;
    make_tail(source, call);
    call->answered.text_bytes = (uint16_t)(view_lines_fuzz_byte(source) % 24u == 0 ? view_lines_fuzz_pick(source, TAIL_CAP) : call->tail_bytes);
}

static void require(bool holds, const char *what) {
    if (holds) return;
    fprintf(stderr, "fuzz check failed: %s\n", what);
    abort();
}

static void report(const fuzz_call *call, const model_reply *expected, core_str_t got, bool is_error) {
    fprintf(stderr, "count %u tail %u without %d%d%d%d\n", call->batch.line_count, call->tail_bytes, call->without_book,
            call->without_matches, call->without_ledger, call->without_scratch);
    fprintf(stderr, "tool %u outcome %u batch %d silent %d\nexpected(%d,%zu): %.*s\ngot(%d,%zu): %.*s\n",
            call->is_batch ? call->batch.call.ticket.tool : call->answered.call.ticket.tool,
            call->is_batch ? call->batch.outcome : call->answered.outcome, call->is_batch, expected->silent, expected->is_error,
            expected->text.len, (int)expected->text.len, expected->text.ptr, is_error, got.len, (int)got.len, got.ptr);
}

static model_state state_of(const fuzz_call *call) {
    model_state state = {.book = call->without_book ? NULL : lines_book(), .matches = call->without_matches ? NULL : lines_matches(),
                         .ledger = call->without_ledger ? NULL : lines_ledger()};
    state.complete = state.book != NULL && state.matches != NULL && state.ledger != NULL && !call->without_scratch;
    return state;
}

static model_reply expected_of(const fuzz_call *call) {
    model_state state = state_of(call);
    model_call asked = {.answered = &call->answered, .tail = call->tail, .tail_bytes = call->tail_bytes};
    if (call->is_batch) return model_batch(&state, &call->batch, call->tail, call->tail_bytes);
    return view_lines_model_answered(&state, &asked);
}

static void check_direct(const fuzz_call *call) {
    static lines_capture capture;
    lines_direct given = {.tail = call->tail, .tail_bytes = call->tail_bytes, .without_scratch = call->without_scratch,
                          .without_book = call->without_book, .without_matches = call->without_matches,
                          .without_ledger = call->without_ledger};
    model_reply expected = expected_of(call);
    core_str_t text;
    bool is_error = false;
    if (call->is_batch) lines_direct_batch(&call->batch, &given, &capture);
    else lines_direct_run(&call->answered, &given, &capture);
    if (expected.silent) {
        require(capture.reserves == 0u && capture.commits == 0u, "a silent call replied");
        return;
    }
    require(capture.commits == 1u && capture.reserved_kind == BOOKS_CALL_REPLY, "one reply expected");
    require(lines_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error), "the reply does not render");
    if (is_error != expected.is_error || text.len != expected.text.len || memcmp(text.ptr, expected.text.ptr, text.len) != 0) {
        report(call, &expected, text, is_error);
        abort();
    }
}

static bool check_kit(const fuzz_call *call) {
    model_reply expected;
    core_str_t text;
    bool is_error = false;
    bool sized = !call->is_batch || call->tail_bytes == (uint32_t)call->batch.line_count * sizeof(books_line_result);
    evtest_rc result = !sized ? EVTEST_ARG : call->is_batch ? lines_deliver_batch(&call->batch, call->results, true)
                                      : lines_deliver(&call->answered, call->tail, call->tail_bytes, true);
    if (result != EVTEST_OK) return false;
    expected = expected_of(call);
    if (expected.silent) {
        require(lines_outputs() == 0u, "a silent kit call replied");
        return true;
    }
    require(lines_rendered(&text, &is_error), "the kit reply does not render");
    if (is_error != expected.is_error || text.len != expected.text.len || memcmp(text.ptr, expected.text.ptr, text.len) != 0) {
        report(call, &expected, text, is_error);
        abort();
    }
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint32_t runs;
    static fuzz_call call;
    static fuzz_call kit_call;
    fuzz_cursor source = view_lines_fuzz_start(data, size);
    runs++;
    if (!lines_open()) abort();
    fuzz_seed_book(&source, runs);
    fuzz_seed_cash(&source);
    fuzz_seed_matches(&source);
    view_lines_fuzz_poke(&source);
    make_call(&source, &call);
    kit_call = call;
    kit_call.answered.text_bytes = (uint16_t)call.tail_bytes;
    if (runs % KIT_EVERY == 0u && !call.without_book && !call.without_matches && !call.without_ledger && !call.without_scratch &&
        check_kit(&kit_call)) {
        return 0;
    }
    check_direct(&call);
    return 0;
}
