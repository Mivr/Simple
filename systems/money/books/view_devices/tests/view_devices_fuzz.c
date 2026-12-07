#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/books/view_devices/tests/view_devices_bench.h"
#include "systems/money/books/view_devices/tests/view_devices_fuzz_seed.h"
#include "systems/money/books/view_devices/tests/view_devices_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 300, KIT_EVERY = 64 };

typedef struct fuzz_call {
    books_answered answered;
    uint32_t tail_bytes;
    bool without_fiscal;
    bool without_months;
    bool without_sales;
    _Alignas(8) unsigned char tail[TAIL_CAP];
} fuzz_call;

static const char *const days[] = {"2026-09-01", "2026-10-15", "2026-11-01", "2026-11-15", "2026-12-01", "2024-01-01"};
static const char *const words[] = {"bar-1", "door;1", "XS000001", "a;b"};

static uint8_t pick_outcome(fuzz_cursor *source, uint16_t tool) {
    uint32_t choice = devices_fuzz_pick(source, 24);
    if (choice == 0u) return devices_fuzz_byte(source);
    if (choice == 1u) return (uint8_t)(BOOKS_OUTCOME_READ + devices_fuzz_pick(source, 6));
    if (choice == 2u) return devices_fuzz_pick(source, 2) == 0u ? BOOKS_OUTCOME_BAD_ARGUMENTS : BOOKS_OUTCOME_BROKEN;
    if (tool == VIEW_DEVICES_TOOL_LIST || tool == VIEW_DEVICES_TOOL_MONTH) return BOOKS_OUTCOME_READ;
    if (choice < 10u) return BOOKS_OUTCOME_DONE;
    return choice < 14u ? BOOKS_OUTCOME_UNCHANGED : BOOKS_OUTCOME_REFUSED;
}

static void fill_answered(fuzz_cursor *source, books_answered *answered) {
    answered->device = (uint8_t)(devices_fuzz_pick(source, 6) == 0u ? devices_fuzz_byte(source) : devices_fuzz_pick(source, 4));
    answered->added = (uint8_t)devices_fuzz_pick(source, 2);
    answered->reason = (uint8_t)(devices_fuzz_pick(source, 6) == 0u ? devices_fuzz_byte(source) : devices_fuzz_pick(source, 11));
    answered->refusal = (uint8_t)(devices_fuzz_pick(source, 4) == 0u ? devices_fuzz_pick(source, 5)
            : (devices_fuzz_pick(source, 3) == 0u ? devices_fuzz_pick(source, 4) : 0u));
    answered->subject = devices_fuzz_pick(source, 6);
    answered->report = (uint8_t)(devices_fuzz_pick(source, 8) == 0u ? devices_fuzz_byte(source) : 1u + devices_fuzz_pick(source, 2));
    answered->report_source = (uint8_t)(devices_fuzz_pick(source, 8) == 0u ? devices_fuzz_byte(source) : 1u + devices_fuzz_pick(source, 2));
    answered->month_given = (uint8_t)devices_fuzz_pick(source, 2);
    answered->month_day = devices_fuzz_pick(source, 10) == 0u ? (int32_t)(devices_fuzz_word(source) % 100000u) - 5000
            : devices_day(days[devices_fuzz_pick(source, 6)]);
}

static void fill_tail(fuzz_cursor *source, fuzz_call *call) {
    const books_answered *answered = &call->answered;
    bool named = answered->call.ticket.tool == VIEW_DEVICES_TOOL_SET && answered->outcome == BOOKS_OUTCOME_REFUSED &&
                 (answered->refusal == 1u || answered->refusal == 2u);
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    call->tail_bytes = 0;
    if (named || text) {
        const char *word = words[devices_fuzz_pick(source, 4)];
        call->tail_bytes = (uint32_t)strlen(word);
        memcpy(call->tail, word, call->tail_bytes);
    }
    if (devices_fuzz_pick(source, 10) == 0u) {
        call->tail_bytes = devices_fuzz_pick(source, TAIL_CAP);
        for (uint32_t place = 0; place < call->tail_bytes; place++) call->tail[place] = (unsigned char)('a' + devices_fuzz_byte(source) % 26u);
    }
}

static void make_call(fuzz_cursor *source, fuzz_call *call) {
    uint16_t tool = devices_fuzz_pick(source, 8) == 0u ? (uint16_t)devices_fuzz_pick(source, BOOKS_TOOLS) : (uint16_t)(12u + devices_fuzz_pick(source, 4));
    memset(call, 0, sizeof *call);
    call->answered = devices_answered(tool, pick_outcome(source, tool));
    fill_answered(source, &call->answered);
    fill_tail(source, call);
    call->answered.text_bytes = (uint16_t)(devices_fuzz_pick(source, 24) == 0u ? devices_fuzz_pick(source, 20) : call->tail_bytes);
    call->without_fiscal = devices_fuzz_pick(source, 48) == 0u;
    call->without_months = devices_fuzz_pick(source, 48) == 0u;
    call->without_sales = devices_fuzz_pick(source, 48) == 0u;
}

static void require(bool holds, const char *what) {
    if (holds) return;
    fprintf(stderr, "fuzz check failed: %s\n", what);
    abort();
}

static model_state state_of(const fuzz_call *call) {
    model_state state = {.fiscal = call->without_fiscal ? NULL : devices_book(), .months = call->without_months ? NULL : devices_months(),
                         .sales = call->without_sales ? NULL : devices_sales()};
    return state;
}

static void compare(const fuzz_call *call, core_str_t text, bool is_error, const model_reply *expected) {
    if (is_error == expected->is_error && text.len == expected->text.len && memcmp(text.ptr, expected->text.ptr, text.len) == 0) return;
    fprintf(stderr, "tool %u outcome %u tail %u text %u\nexpected(%d,%zu): %.*s\ngot(%d,%zu): %.*s\n", call->answered.call.ticket.tool,
            call->answered.outcome, call->tail_bytes, call->answered.text_bytes, expected->is_error, expected->text.len,
            (int)expected->text.len, expected->text.ptr, is_error, text.len, (int)text.len, text.ptr);
    abort();
}

static void check_direct(const fuzz_call *call) {
    static devices_capture capture;
    devices_direct given = {.tail = call->tail, .tail_bytes = call->tail_bytes, .without_fiscal = call->without_fiscal,
                            .without_months = call->without_months, .without_sales = call->without_sales};
    model_state state = state_of(call);
    model_call asked = {.answered = &call->answered, .tail = call->tail, .tail_bytes = call->tail_bytes};
    model_reply expected = devices_model_answered(&state, &asked);
    core_str_t text;
    bool is_error = false;
    devices_direct_run(&call->answered, &given, &capture);
    require(capture.commits == 1u && capture.reserved_kind == BOOKS_CALL_REPLY, "one reply expected");
    require(devices_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error), "the reply does not render");
    compare(call, text, is_error, &expected);
}

static bool check_kit(const fuzz_call *call) {
    model_state state = state_of(call);
    model_call asked = {.answered = &call->answered, .tail = call->tail, .tail_bytes = call->tail_bytes};
    model_reply expected;
    core_str_t text;
    bool is_error = false;
    if (devices_deliver(&call->answered, call->tail, call->tail_bytes, true) != EVTEST_OK) return false;
    expected = devices_model_answered(&state, &asked);
    require(devices_rendered(&text, &is_error), "the kit reply does not render");
    compare(call, text, is_error, &expected);
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint32_t runs;
    static fuzz_call call;
    static fuzz_call kit_call;
    fuzz_cursor source = devices_fuzz_start(data, size);
    runs++;
    if (!devices_open()) abort();
    devices_fuzz_seed_world(&source);
    make_call(&source, &call);
    kit_call = call;
    kit_call.answered.text_bytes = (uint16_t)call.tail_bytes;
    if (runs % KIT_EVERY == 0u && !call.without_fiscal && !call.without_months && !call.without_sales && check_kit(&kit_call)) return 0;
    check_direct(&call);
    return 0;
}
