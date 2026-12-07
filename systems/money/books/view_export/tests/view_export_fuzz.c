#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/books/view_export/tests/view_export_bench.h"
#include "systems/money/books/view_export/tests/view_export_fuzz_seed.h"
#include "systems/money/books/view_export/tests/view_export_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 96, KIT_EVERY = 64, READS = 8 };

typedef struct fuzz_call {
    books_answered answered;
    uint32_t tail_bytes;
    bool without_scratch;
    bool without[READS];
    _Alignas(8) unsigned char tail[TAIL_CAP];
} fuzz_call;

static uint8_t pick_outcome(fuzz_cursor *source) {
    uint32_t choice = fuzz_pick(source, 24);
    if (choice == 0u) return view_export_fuzz_byte(source);
    if (choice < 3u) return BOOKS_OUTCOME_BAD_ARGUMENTS;
    if (choice < 4u) return BOOKS_OUTCOME_BROKEN;
    if (choice < 7u) return BOOKS_OUTCOME_REFUSED;
    return choice < 8u ? BOOKS_OUTCOME_DONE : BOOKS_OUTCOME_READ;
}

static uint32_t pick_offset(fuzz_cursor *source) {
    uint32_t choice = fuzz_pick(source, 8);
    if (choice < 5u) return 0;
    if (choice < 7u) return fuzz_pick(source, 6);
    return fuzz_pick(source, 2) == 0u ? 150u + fuzz_pick(source, 200) : UINT32_MAX - fuzz_pick(source, 2);
}

static void fill_tail(fuzz_cursor *source, fuzz_call *call) {
    static const char *const tails[] = {"", "give a month as YYYY-MM.", "part: give manifest, files, bank_lines, fiscal, purchases or cash.",
                                        "a;b\nc"};
    const char *tail = tails[fuzz_pick(source, 4)];
    bool text = call->answered.outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || call->answered.outcome == BOOKS_OUTCOME_BROKEN;
    if (!text && fuzz_pick(source, 12) != 0u) tail = "";
    call->tail_bytes = (uint32_t)strlen(tail);
    memcpy(call->tail, tail, call->tail_bytes);
}

static void make_call(fuzz_cursor *source, fuzz_call *call) {
    uint16_t tool = fuzz_pick(source, 16) == 0u ? (uint16_t)fuzz_pick(source, 24) : VIEW_EXPORT_TOOL;
    memset(call, 0, sizeof *call);
    call->answered = export_answered(tool, pick_outcome(source));
    call->answered.month_day = export_day(fuzz_month(source));
    if (fuzz_pick(source, 16) == 0u) call->answered.month_day += (int32_t)fuzz_pick(source, 3);
    if (fuzz_pick(source, 32) == 0u) call->answered.month_day = (int32_t)fuzz_pick(source, 200) * 400;
    call->answered.reason = fuzz_pick(source, 4) == 0u ? (uint8_t)fuzz_pick(source, 12) : BOOKS_MONTHEND_REJECT_NOT_CLOSED;
    call->answered.part = (uint8_t)(fuzz_pick(source, 16) == 0u ? fuzz_pick(source, 9) : 1u + fuzz_pick(source, 6));
    call->answered.offset = pick_offset(source);
    fill_tail(source, call);
    call->answered.text_bytes = (uint16_t)(fuzz_pick(source, 24) == 0u ? fuzz_pick(source, 20) : call->tail_bytes);
    call->without_scratch = fuzz_pick(source, 48) == 0u;
    for (size_t place = 0; place < READS; place++) call->without[place] = fuzz_pick(source, 96) == 0u;
}

static void require(bool holds, const char *what) {
    if (holds) return;
    fprintf(stderr, "fuzz check failed: %s\n", what);
    abort();
}

static bool whole(const fuzz_call *call) {
    bool all = !call->without_scratch;
    for (size_t place = 0; place < READS; place++) all = all && !call->without[place];
    return all;
}

static model_state state_of(const fuzz_call *call) {
    model_state state = {.months = export_months(), .book = export_book(), .matches = export_matches(), .fiscal = export_fiscal(),
                         .ledger = export_ledger(), .invoices = export_invoices(), .sales = export_sales(), .venue = export_venue()};
    state.complete = whole(call);
    return state;
}

static void compare(const fuzz_call *call, core_str_t text, bool is_error, const model_reply *expected) {
    if (is_error == expected->is_error && text.len == expected->text.len && memcmp(text.ptr, expected->text.ptr, text.len) == 0) return;
    fprintf(stderr, "tool %u outcome %u part %u offset %u\nexpected(%d,%zu): %.*s\ngot(%d,%zu): %.*s\n", call->answered.call.ticket.tool,
            call->answered.outcome, call->answered.part, call->answered.offset, expected->is_error, expected->text.len,
            (int)expected->text.len, expected->text.ptr, is_error, text.len, (int)text.len, text.ptr);
    abort();
}

static uint8_t first_missing(const fuzz_call *call) {
    for (uint8_t place = 0; place < READS; place++) {
        if (call->without[place]) return (uint8_t)(place + 1u);
    }
    return 0;
}

static void check_direct(const fuzz_call *call) {
    static export_capture capture;
    export_direct given = {.tail = call->tail, .tail_bytes = call->tail_bytes, .without = first_missing(call),
                           .without_scratch = call->without_scratch};
    model_state state = state_of(call);
    model_call asked = {.answered = &call->answered, .tail = call->tail, .tail_bytes = call->tail_bytes};
    model_reply expected = view_export_model_answered(&state, &asked);
    core_str_t text;
    bool is_error = false;
    export_direct_run(&call->answered, &given, &capture);
    if (expected.silent) {
        require(capture.reserves == 0u && capture.commits == 0u, "a silent call replied");
        return;
    }
    require(capture.commits == 1u && capture.reserved_kind == BOOKS_CALL_REPLY, "one reply expected");
    require(export_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error), "the reply does not render");
    compare(call, text, is_error, &expected);
}

static void check_kit(fuzz_call *call) {
    model_state state;
    model_call asked = {.answered = &call->answered, .tail = call->tail, .tail_bytes = call->tail_bytes};
    model_reply expected;
    core_str_t text;
    bool is_error = false;
    call->answered.text_bytes = (uint16_t)call->tail_bytes;
    state = state_of(call);
    expected = view_export_model_answered(&state, &asked);
    if (export_deliver(&call->answered, call->tail, call->tail_bytes) != EVTEST_OK) return;
    if (expected.silent) {
        require(export_outputs() == 0u, "a silent kit call replied");
        return;
    }
    require(export_rendered(&text, &is_error), "the kit reply does not render");
    compare(call, text, is_error, &expected);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint32_t runs;
    static fuzz_call call;
    fuzz_cursor source = view_export_fuzz_start(data, size);
    runs++;
    if (!export_open()) abort();
    view_export_fuzz_seed_world(&source);
    make_call(&source, &call);
    if (runs % KIT_EVERY == 0u && whole(&call)) {
        check_kit(&call);
        return 0;
    }
    check_direct(&call);
    return 0;
}
