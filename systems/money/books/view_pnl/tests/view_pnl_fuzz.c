#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"
#include "systems/money/books/view_pnl/tests/view_pnl_fuzz_seed.h"
#include "systems/money/books/view_pnl/tests/view_pnl_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 64, KIT_EVERY = 64 };

typedef struct fuzz_call {
    books_answered answered;
    uint32_t tail_bytes;
    bool without_scratch;
    bool without[VP_READS];
    _Alignas(8) unsigned char tail[TAIL_CAP];
} fuzz_call;

static const char *const odd_tails[] = {"", "x", "20400002", "20400002X", "204000028001", "2040000280001", "204000028", "ab cd"};

static uint16_t pick_tool(fuzz_cursor *source) {
    uint32_t choice = view_pnl_fuzz_pick(source, 16);
    if (choice == 0u) return (uint16_t)view_pnl_fuzz_pick(source, BOOKS_TOOLS);
    return choice < 9u ? VIEW_PNL_TOOL_PNL : VIEW_PNL_TOOL_CLASS;
}

static uint8_t pick_outcome(fuzz_cursor *source, uint16_t tool) {
    uint32_t choice = view_pnl_fuzz_pick(source, 24);
    if (choice == 0u) return view_pnl_fuzz_byte(source);
    if (choice < 3u) return (uint8_t)(BOOKS_OUTCOME_READ + view_pnl_fuzz_pick(source, 6));
    if (tool == VIEW_PNL_TOOL_PNL) return BOOKS_OUTCOME_READ;
    return choice < 12u ? BOOKS_OUTCOME_DONE : (choice < 18u ? BOOKS_OUTCOME_UNCHANGED : BOOKS_OUTCOME_REFUSED);
}

static void fill_month(fuzz_cursor *source, books_answered *answered) {
    answered->view = (uint8_t)(view_pnl_fuzz_pick(source, 12) == 0u ? view_pnl_fuzz_pick(source, 6) : 1u + view_pnl_fuzz_pick(source, 3));
    answered->month_day = vp_day(view_pnl_fuzz_month(source));
    if (view_pnl_fuzz_pick(source, 16) == 0u) answered->month_day += (int32_t)view_pnl_fuzz_pick(source, 3);
    if (view_pnl_fuzz_pick(source, 24) == 0u) answered->month_day = (int32_t)(view_pnl_fuzz_word(source) % 90000u);
}

static void fill_class(fuzz_cursor *source, fuzz_call *call) {
    const char *eik = view_pnl_fuzz_pick(source, 6) == 0u ? odd_tails[view_pnl_fuzz_pick(source, 8)] : fuzz_eik(source);
    call->answered.supplier_class = (uint8_t)(view_pnl_fuzz_pick(source, 12) == 0u ? view_pnl_fuzz_pick(source, 14) : view_pnl_fuzz_pick(source, 10));
    call->answered.reason = (uint8_t)view_pnl_fuzz_pick(source, 9);
    call->tail_bytes = (uint32_t)strlen(eik);
    memcpy(call->tail, eik, call->tail_bytes);
}

static void fill_junk(fuzz_cursor *source, fuzz_call *call) {
    call->tail_bytes = view_pnl_fuzz_pick(source, TAIL_CAP);
    for (uint32_t place = 0; place < call->tail_bytes; place++) call->tail[place] = (unsigned char)('a' + view_pnl_fuzz_byte(source) % 26u);
}

static void make_call(fuzz_cursor *source, fuzz_call *call) {
    uint16_t tool = pick_tool(source);
    memset(call, 0, sizeof *call);
    call->answered = view_pnl_vp_answered(tool, pick_outcome(source, tool));
    fill_month(source, &call->answered);
    fill_class(source, call);
    if (tool == VIEW_PNL_TOOL_PNL && view_pnl_fuzz_pick(source, 6) != 0u) call->tail_bytes = 0;
    if (view_pnl_fuzz_pick(source, 10) == 0u) fill_junk(source, call);
    call->answered.text_bytes = (uint16_t)(view_pnl_fuzz_pick(source, 24) == 0u ? view_pnl_fuzz_pick(source, 20) : call->tail_bytes);
    call->without_scratch = view_pnl_fuzz_pick(source, 48) == 0u;
    for (size_t place = 0; place < VP_READS; place++) call->without[place] = view_pnl_fuzz_pick(source, 96) == 0u;
}

static void require(bool holds, const char *what) {
    if (holds) return;
    fprintf(stderr, "fuzz check failed: %s\n", what);
    abort();
}

static bool whole(const fuzz_call *call) {
    bool all = !call->without_scratch;
    for (size_t place = 0; place < VP_READS; place++) all = all && !call->without[place];
    return all;
}

static model_state state_of(const fuzz_call *call) {
    model_state state = {.months = call->without[0] ? NULL : vp_months(), .book = call->without[1] ? NULL : vp_book(),
                         .matches = call->without[2] ? NULL : vp_matches(), .fiscal = call->without[3] ? NULL : vp_fiscal(),
                         .ledger = call->without[4] ? NULL : vp_ledger(), .invoices = call->without[5] ? NULL : vp_invoices(),
                         .sales = call->without[6] ? NULL : vp_sales(), .venue = call->without[7] ? NULL : vp_venue(),
                         .bank = call->without[8] ? NULL : vp_bank()};
    state.complete = whole(call);
    return state;
}

static void compare(const fuzz_call *call, core_str_t text, bool is_error, const model_reply *expected) {
    if (is_error == expected->is_error && text.len == expected->text.len && memcmp(text.ptr, expected->text.ptr, text.len) == 0) return;
    fprintf(stderr, "tool %u outcome %u tail %u text %u\nexpected(%d,%zu): %.*s\ngot(%d,%zu): %.*s\n",
            call->answered.call.ticket.tool, call->answered.outcome, call->tail_bytes, call->answered.text_bytes,
            expected->is_error, expected->text.len, (int)expected->text.len, expected->text.ptr, is_error, text.len,
            (int)text.len, text.ptr);
    abort();
}

static void check_direct(const fuzz_call *call) {
    static vp_capture capture;
    vp_direct given = {.tail = call->tail, .tail_bytes = call->tail_bytes, .without_scratch = call->without_scratch};
    model_state state = state_of(call);
    model_call asked = {.answered = &call->answered, .tail = call->tail, .tail_bytes = call->tail_bytes};
    model_reply expected = view_pnl_model_answered(&state, &asked);
    core_str_t text;
    bool is_error = false;
    memcpy(given.without, call->without, sizeof given.without);
    vp_direct_run(&call->answered, &given, &capture);
    if (expected.silent) {
        require(capture.reserves == 0u && capture.commits == 0u, "a silent call replied");
        return;
    }
    require(capture.commits == 1u && capture.reserved_kind == BOOKS_CALL_REPLY, "one reply expected");
    require(vp_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error), "the reply does not render");
    compare(call, text, is_error, &expected);
}

static void check_kit(const fuzz_call *call) {
    model_state state = state_of(call);
    model_call asked = {.answered = &call->answered, .tail = call->tail, .tail_bytes = call->tail_bytes};
    model_reply expected;
    core_str_t text;
    bool is_error = false;
    require(view_pnl_vp_deliver(&call->answered, call->tail, call->tail_bytes, true) == EVTEST_OK, "the kit delivers");
    expected = view_pnl_model_answered(&state, &asked);
    if (expected.silent) {
        require(vp_outputs() == 0u, "a silent kit call replied");
        return;
    }
    require(view_pnl_vp_rendered(&text, &is_error), "the kit reply does not render");
    compare(call, text, is_error, &expected);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint32_t runs;
    static fuzz_call call;
    fuzz_cursor source = view_pnl_fuzz_start(data, size);
    runs++;
    if (!vp_open()) abort();
    view_pnl_fuzz_seed_world(&source);
    make_call(&source, &call);
    if (runs % KIT_EVERY == 0u && whole(&call)) {
        call.answered.text_bytes = (uint16_t)call.tail_bytes;
        check_kit(&call);
        return 0;
    }
    check_direct(&call);
    return 0;
}
