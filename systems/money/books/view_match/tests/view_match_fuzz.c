#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/books/view_match/tests/view_match_bench.h"
#include "systems/money/books/view_match/tests/view_match_fuzz_seed.h"
#include "systems/money/books/view_match/tests/view_match_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 700, KIT_EVERY = 64 };

typedef struct fuzz_call {
    books_answered answered;
    uint32_t tail_bytes;
    bool without_book;
    bool without_matches;
    bool without_invoices;
    bool without_scratch;
    _Alignas(8) unsigned char tail[TAIL_CAP];
} fuzz_call;

static const char *const days[] = {"2026-10-28", "2026-11-01", "2026-11-03", "2026-11-15", "2026-11-30", "2026-12-01"};

static uint8_t pick_outcome(fuzz_cursor *source, uint16_t tool) {
    uint32_t choice = match_fuzz_pick(source, 24);
    if (choice == 0u) return match_fuzz_byte(source);
    if (choice == 1u) return (uint8_t)(BOOKS_OUTCOME_READ + match_fuzz_pick(source, 6));
    if (tool == VIEW_MATCH_TOOL_SUGGEST) return BOOKS_OUTCOME_READ;
    return choice < 14u ? BOOKS_OUTCOME_DONE : BOOKS_OUTCOME_REFUSED;
}

static void fill_days(fuzz_cursor *source, books_answered *answered) {
    int32_t first = vm_day(days[match_fuzz_pick(source, 6)]);
    answered->from_day = match_fuzz_pick(source, 6) == 0u ? (int32_t)(match_fuzz_word(source) % 90000) : first;
    answered->to_day = match_fuzz_pick(source, 8) == 0u ? (int32_t)(match_fuzz_word(source) % 90000) : first + (int32_t)match_fuzz_pick(source, 70);
    answered->month_day = match_fuzz_pick(source, 4) == 0u ? (int32_t)(match_fuzz_word(source) % 90000) : vm_day(days[match_fuzz_pick(source, 6)]);
}

static void fill_answered(fuzz_cursor *source, books_answered *answered) {
    answered->account = (uint8_t)(match_fuzz_pick(source, 4) == 0u ? match_fuzz_pick(source, 20) : match_fuzz_pick(source, 3));
    answered->subject = match_fuzz_pick(source, 8);
    answered->reason = (uint8_t)(match_fuzz_pick(source, 4) == 0u ? match_fuzz_pick(source, 20) : match_fuzz_pick(source, 16));
    answered->refusal = (uint8_t)match_fuzz_pick(source, 36);
    answered->reopens = (uint8_t)match_fuzz_pick(source, 24);
    answered->item_kind = (uint8_t)match_fuzz_pick(source, 8);
    answered->what = (uint8_t)match_fuzz_pick(source, 4);
    answered->status = (uint8_t)match_fuzz_pick(source, 3);
    answered->added = (uint8_t)match_fuzz_pick(source, 2);
    answered->source = (uint8_t)(match_fuzz_pick(source, 12) == 0u ? match_fuzz_byte(source) : 1u + match_fuzz_pick(source, 2));
    answered->count = match_fuzz_pick(source, 40);
    answered->item = match_fuzz_pick(source, 40);
    answered->match = match_fuzz_pick(source, 6);
    answered->offset = match_fuzz_pick(source, 4) == 0u ? match_fuzz_word(source) % 20000u : match_fuzz_pick(source, 4);
    answered->money_cents = fuzz_wide(source);
    answered->explained_cents = fuzz_wide(source);
    answered->amount_cents = fuzz_wide(source);
    fill_days(source, answered);
}

static void hex_word(char *text, uint32_t word) {
    (void)snprintf(text, 9, "%08x", word);
}

static uint32_t outcome_word(fuzz_cursor *source) {
    if (match_fuzz_pick(source, 3) == 0u) {
        return 0x80000000u | (match_fuzz_pick(source, 32) << 21) | (match_fuzz_pick(source, 32) << 16) | (match_fuzz_word(source) & 0xFFFFu);
    }
    return match_fuzz_pick(source, 6) | (match_fuzz_pick(source, 6) << 15) | (match_fuzz_pick(source, 8) << 18) | (match_fuzz_pick(source, 40) << 23);
}

static void apply_tail(fuzz_cursor *source, fuzz_call *call) {
    uint32_t lines = call->answered.item;
    call->tail_bytes = lines * 18u;
    for (uint32_t index = 0; index < lines; index++) {
        char *line = (char *)call->tail + index * 18u;
        hex_word(line, match_fuzz_word(source));
        line[8] = ' ';
        hex_word(line + 9, outcome_word(source));
        line[17] = '\n';
    }
}

static void note_tail(fuzz_cursor *source, fuzz_call *call, uint32_t members) {
    call->tail_bytes = members * 9u;
    for (uint32_t index = 0; index < members; index++) {
        char *line = (char *)call->tail + index * 9u;
        hex_word(line, match_fuzz_pick(source, 6) | (match_fuzz_pick(source, 40) << 8));
        line[8] = '\n';
    }
}

static void fill_tail(fuzz_cursor *source, fuzz_call *call) {
    uint16_t tool = call->answered.call.ticket.tool;
    const recon_match *held = recon_match_of(vm_matches(), call->answered.match);
    uint32_t members = held == NULL ? match_fuzz_pick(source, 4) : held->n_members;
    call->tail_bytes = 0;
    if (match_fuzz_pick(source, 8) == 0u) {
        call->tail_bytes = match_fuzz_pick(source, TAIL_CAP);
        for (uint32_t place = 0; place < call->tail_bytes; place++) call->tail[place] = (unsigned char)('a' + match_fuzz_byte(source) % 26u);
        return;
    }
    if (call->answered.outcome != BOOKS_OUTCOME_DONE) return;
    if (tool == VIEW_MATCH_TOOL_APPLY) apply_tail(source, call);
    if ((tool == VIEW_MATCH_TOOL_MATCH && call->answered.status == 0u) || tool == VIEW_MATCH_TOOL_UNMATCH) {
        if (match_fuzz_pick(source, 6) != 0u) call->answered.count = members;
        note_tail(source, call, members);
    }
}

static void make_call(fuzz_cursor *source, fuzz_call *call) {
    uint16_t tool = match_fuzz_pick(source, 8) == 0u ? (uint16_t)match_fuzz_pick(source, BOOKS_TOOLS) : (uint16_t)(5u + match_fuzz_pick(source, 5));
    memset(call, 0, sizeof *call);
    call->answered = vm_answered(tool, pick_outcome(source, tool));
    fill_answered(source, &call->answered);
    fill_tail(source, call);
    call->answered.text_bytes = (uint16_t)(match_fuzz_pick(source, 24) == 0u ? match_fuzz_pick(source, 20) : call->tail_bytes);
    call->without_book = match_fuzz_pick(source, 48) == 0u;
    call->without_matches = match_fuzz_pick(source, 48) == 0u;
    call->without_invoices = match_fuzz_pick(source, 48) == 0u;
    call->without_scratch = match_fuzz_pick(source, 48) == 0u;
}

static void require(bool holds, const char *what) {
    if (holds) return;
    fprintf(stderr, "fuzz check failed: %s\n", what);
    abort();
}

static model_state state_of(const fuzz_call *call) {
    model_state state = {.book = call->without_book ? NULL : vm_book(), .matches = call->without_matches ? NULL : vm_matches(),
                         .ledger = vm_ledger(), .invoices = call->without_invoices ? NULL : vm_invoices(), .bank = vm_bank(),
                         .venue = vm_venue()};
    state.complete = state.book != NULL && state.matches != NULL && state.invoices != NULL && !call->without_scratch;
    return state;
}

static void report(const fuzz_call *call, const model_reply *expected, core_str_t got, bool is_error) {
    fprintf(stderr, "tool %u outcome %u tail %u text %u\nexpected(%d,%zu): %.*s\ngot(%d,%zu): %.*s\n",
            call->answered.call.ticket.tool, call->answered.outcome, call->tail_bytes, call->answered.text_bytes,
            expected->is_error, expected->text.len, (int)expected->text.len, expected->text.ptr, is_error, got.len,
            (int)got.len, got.ptr);
    abort();
}

static void compare(const fuzz_call *call, core_str_t text, bool is_error, const model_reply *expected) {
    if (is_error != expected->is_error || text.len != expected->text.len || memcmp(text.ptr, expected->text.ptr, text.len) != 0) {
        report(call, expected, text, is_error);
    }
}

static void check_direct(const fuzz_call *call) {
    static vm_capture capture;
    vm_direct given = {.tail = call->tail, .tail_bytes = call->tail_bytes, .without_scratch = call->without_scratch,
                       .without_book = call->without_book, .without_matches = call->without_matches,
                       .without_invoices = call->without_invoices};
    model_state state = state_of(call);
    model_call asked = {.answered = &call->answered, .tail = call->tail, .tail_bytes = call->tail_bytes};
    model_reply expected = match_model_answered(&state, &asked);
    core_str_t text;
    bool is_error = false;
    vm_direct_run(&call->answered, &given, &capture);
    if (expected.silent) {
        require(capture.reserves == 0u && capture.commits == 0u, "a silent call replied");
        return;
    }
    require(capture.commits == 1u && capture.reserved_kind == BOOKS_CALL_REPLY, "one reply expected");
    require(vm_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error), "the reply does not render");
    compare(call, text, is_error, &expected);
}

static bool check_kit(const fuzz_call *call) {
    model_state state = state_of(call);
    model_call asked = {.answered = &call->answered, .tail = call->tail, .tail_bytes = call->tail_bytes};
    model_reply expected;
    core_str_t text;
    bool is_error = false;
    if (vm_deliver(&call->answered, call->tail, call->tail_bytes, true) != EVTEST_OK) return false;
    expected = match_model_answered(&state, &asked);
    if (expected.silent) {
        require(vm_outputs() == 0u, "a silent kit call replied");
        return true;
    }
    require(vm_rendered(&text, &is_error), "the kit reply does not render");
    compare(call, text, is_error, &expected);
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint32_t runs;
    static fuzz_call call;
    static fuzz_call kit_call;
    fuzz_cursor source = match_fuzz_start(data, size);
    runs++;
    if (!vm_open()) abort();
    match_fuzz_seed_world(&source);
    make_call(&source, &call);
    kit_call = call;
    kit_call.answered.text_bytes = (uint16_t)call.tail_bytes;
    if (runs % KIT_EVERY == 0u && !call.without_book && !call.without_matches && !call.without_invoices && !call.without_scratch &&
        check_kit(&kit_call)) {
        return 0;
    }
    check_direct(&call);
    return 0;
}
