#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_status/tests/view_status_bench.h"
#include "systems/money/books/view_status/tests/view_status_fuzz_seed.h"
#include "systems/money/books/view_status/tests/view_status_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 64, KIT_EVERY = 64, INJECT_EVERY = 5, MICROSECONDS = 1000000, OFFSET_SECONDS = 7200, TIMES = 6 };

typedef struct fuzz_call {
    books_answered answered;
    monthcheck_list list;
    int64_t time_us;
    bool without_book;
    bool without_months;
    bool without_venue;
    bool without_fiscal;
    bool without_scratch;
    uint32_t tail_bytes;
    unsigned char tail[TAIL_CAP + 1];
} fuzz_call;

static const uint16_t owned[] = {10, 11, 19, 20};
static const int64_t times[TIMES] = {0, 500000, INT64_MIN, 1796112000000000, 1796500000000000, 1797000000000000};

static uint16_t pick_tool(fuzz_cursor *source) {
    uint8_t pick = view_status_fuzz_byte(source) % 16u;
    if (pick < 12u) return owned[view_status_fuzz_pick(source, 4)];
    if (pick < 14u) return (uint16_t)view_status_fuzz_pick(source, 30);
    return (uint16_t)(view_status_fuzz_word(source) % 160u);
}

static uint8_t pick_outcome(fuzz_cursor *source, uint16_t tool) {
    uint8_t pick = view_status_fuzz_byte(source) % 16u;
    if (pick == 0u) return view_status_fuzz_byte(source);
    if (pick == 1u) return (uint8_t)(1u + view_status_fuzz_pick(source, 6));
    if (pick == 2u) return view_status_fuzz_byte(source) % 2u == 0 ? BOOKS_OUTCOME_BAD_ARGUMENTS : BOOKS_OUTCOME_BROKEN;
    if (tool == 10u) return BOOKS_OUTCOME_READ;
    if (tool == 11u) return (uint8_t)(BOOKS_OUTCOME_DONE + view_status_fuzz_pick(source, 3) * 1u);
    return view_status_fuzz_byte(source) % 2u == 0 ? BOOKS_OUTCOME_DONE : BOOKS_OUTCOME_REFUSED;
}

static int32_t pick_day(fuzz_cursor *source) {
    if (view_status_fuzz_byte(source) % 6u == 0) return (int32_t)view_status_fuzz_word(source) % 90000;
    return status_day(fuzz_day_text(source));
}

static void answered_fields(fuzz_cursor *source, books_answered *answered) {
    answered->month_day = view_status_fuzz_byte(source) % 4u == 0 ? pick_day(source) : status_day("2026-11-01");
    answered->ready_day = view_status_fuzz_byte(source) % 3u == 0 ? 0 : pick_day(source);
    answered->checklist_item = view_status_fuzz_byte(source) % 8u == 0 ? view_status_fuzz_byte(source) : (uint8_t)(1u + view_status_fuzz_pick(source, 9));
    answered->mark = (uint8_t)view_status_fuzz_pick(source, 4);
    answered->what = (uint8_t)view_status_fuzz_pick(source, 4);
    answered->mark_subject = view_status_fuzz_byte(source) % 6u == 0 ? view_status_fuzz_byte(source) : (uint8_t)view_status_fuzz_pick(source, 4);
    answered->report = (uint8_t)view_status_fuzz_pick(source, 4);
    answered->reason = view_status_fuzz_byte(source) % 6u == 0 ? view_status_fuzz_byte(source) : (uint8_t)view_status_fuzz_pick(source, 11);
    answered->not_ready = (uint16_t)(view_status_fuzz_byte(source) % 2u == 0 ? view_status_fuzz_word(source) : view_status_fuzz_pick(source, 512));
    answered->reopens = view_status_fuzz_byte(source) % 4u == 0 ? view_status_fuzz_word(source) : view_status_fuzz_pick(source, 4);
}

static void make_tail(fuzz_cursor *source, fuzz_call *call) {
    call->tail_bytes = view_status_fuzz_byte(source) % 3u == 0 ? 0u : view_status_fuzz_pick(source, TAIL_CAP + 1u);
    for (uint32_t place = 0; place < call->tail_bytes; place++) {
        uint8_t pick = (uint8_t)((place + view_status_fuzz_byte(source)) % 28u);
        call->tail[place] = pick < 26u ? (unsigned char)('a' + pick) : (unsigned char)(pick == 26u ? ' ' : '.');
    }
    call->answered.text_bytes = (uint16_t)(view_status_fuzz_byte(source) % 24u == 0 ? view_status_fuzz_pick(source, TAIL_CAP) : call->tail_bytes);
}

static void make_call(fuzz_cursor *source, fuzz_call *call) {
    uint16_t tool = pick_tool(source);
    memset(call, 0, sizeof *call);
    call->answered = status_answered(tool, pick_outcome(source, tool));
    answered_fields(source, &call->answered);
    make_tail(source, call);
    call->time_us = times[view_status_fuzz_pick(source, TIMES)];
    call->without_book = view_status_fuzz_byte(source) % 32u == 0;
    call->without_months = view_status_fuzz_byte(source) % 32u == 0;
    call->without_venue = view_status_fuzz_byte(source) % 32u == 0;
    call->without_fiscal = view_status_fuzz_byte(source) % 32u == 0;
    call->without_scratch = view_status_fuzz_byte(source) % 32u == 0;
    fuzz_list(source, &call->list);
}

static void require(bool holds, const char *what) {
    if (holds) return;
    fprintf(stderr, "fuzz check failed: %s\n", what);
    abort();
}

static void report(const fuzz_call *call, const model_reply *expected, core_str_t got, bool is_error) {
    fprintf(stderr, "tool %u outcome %u tail %u text_bytes %u silent %d\nexpected(%d,%zu): %.*s\ngot(%d,%zu): %.*s\n",
            call->answered.call.ticket.tool, call->answered.outcome, call->tail_bytes, call->answered.text_bytes, expected->silent,
            expected->is_error, expected->text.len, (int)expected->text.len, expected->text.ptr, is_error, got.len, (int)got.len, got.ptr);
}

static int32_t today_of(int64_t time_us) {
    int64_t seconds = time_us != INT64_MIN && time_us >= MICROSECONDS ? time_us / MICROSECONDS : 0;
    return eutime_local_day(seconds, OFFSET_SECONDS);
}

static model_state state_of(const fuzz_call *call) {
    model_state state = {.reads = status_inputs(), .today = today_of(call->time_us)};
    if (call->without_book) state.reads.bank = NULL;
    if (call->without_months) state.reads.months = NULL;
    if (call->without_venue) state.reads.venue = NULL;
    if (call->without_fiscal) state.reads.fiscal = NULL;
    state.complete = !call->without_scratch;
    return state;
}

static model_reply expected_of(const fuzz_call *call, const monthcheck_list *injected) {
    model_state state = state_of(call);
    model_call asked = {.answered = &call->answered, .tail = call->tail, .tail_bytes = call->tail_bytes};
    state.injected = injected;
    return model_answered(&state, &asked);
}

static void same(const fuzz_call *call, const model_reply *expected, model_reply got, bool compare_error) {
    if ((compare_error && got.is_error != expected->is_error) || got.text.len != expected->text.len ||
        memcmp(got.text.ptr, expected->text.ptr, got.text.len) != 0) {
        report(call, expected, got.text, got.is_error);
        abort();
    }
}

static void check_direct(const fuzz_call *call) {
    static status_capture capture;
    status_direct given = {.tail = call->tail, .tail_bytes = call->tail_bytes, .without_scratch = call->without_scratch,
                           .without_book = call->without_book, .without_months = call->without_months,
                           .without_venue = call->without_venue, .without_fiscal = call->without_fiscal, .time_us = call->time_us};
    model_reply expected = expected_of(call, NULL);
    core_str_t text;
    bool is_error = false;
    status_direct_run(&call->answered, &given, &capture);
    if (expected.silent) {
        require(capture.reserves == 0u && capture.commits == 0u, "a silent call replied");
        return;
    }
    require(capture.commits == 1u && capture.reserved_kind == BOOKS_CALL_REPLY, "one reply expected");
    require(status_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error), "the reply does not render");
    same(call, &expected, (model_reply){.is_error = is_error, .text = text}, true);
}

static bool check_kit(const fuzz_call *call) {
    model_reply expected;
    core_str_t text;
    bool is_error = false;
    if (status_deliver(&call->answered, call->tail, call->tail_bytes, true) != EVTEST_OK) return false;
    expected = expected_of(call, NULL);
    if (expected.silent) {
        require(status_outputs() == 0u, "a silent kit call replied");
        return true;
    }
    require(status_rendered(&text, &is_error), "the kit reply does not render");
    same(call, &expected, (model_reply){.is_error = is_error, .text = text}, true);
    return true;
}

static bool injectable(const fuzz_call *call) {
    const books_answered *answered = &call->answered;
    if (answered->text_bytes != call->tail_bytes) return false;
    if (answered->call.ticket.tool == 10u) return answered->outcome == BOOKS_OUTCOME_READ && call->tail_bytes == 0u;
    if (answered->call.ticket.tool != 11u || call->tail_bytes > BOOKS_MARK_NOTE_MAX) return false;
    return answered->outcome >= BOOKS_OUTCOME_DONE && answered->outcome <= BOOKS_OUTCOME_REFUSED;
}

static void check_inject(const fuzz_call *call) {
    static char tail[TAIL_CAP + 1];
    static fuzz_call whole;
    model_reply expected;
    whole = *call;
    whole.without_book = false;
    whole.without_months = false;
    whole.without_venue = false;
    whole.without_fiscal = false;
    whole.without_scratch = false;
    expected = expected_of(&whole, &call->list);
    core_str_t got;
    memcpy(tail, call->tail, call->tail_bytes);
    tail[call->tail_bytes] = 0;
    got.ptr = status_inject(&call->answered, &call->list, tail);
    got.len = strlen(got.ptr);
    for (size_t place = 0; place < expected.text.len; place++) {
        if (expected.text.ptr[place] != 0) continue;
        expected.text.len = place;
        break;
    }
    same(call, &expected, (model_reply){.is_error = expected.is_error, .text = got}, false);
}

static bool kit_possible(const fuzz_call *call) {
    bool whole = !call->without_book && !call->without_months && !call->without_venue && !call->without_fiscal;
    return whole && !call->without_scratch && call->time_us != INT64_MIN;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint32_t runs;
    static fuzz_call call;
    static fuzz_call kit_call;
    static fuzz_cursor source;
    source = view_status_fuzz_start(data, size);
    runs++;
    if (!status_open()) abort();
    fuzz_seed_world(&source);
    fuzz_seed_marks(&source);
    fuzz_seed_closed(&source);
    fuzz_poke(&source);
    make_call(&source, &call);
    status_set_time(call.time_us);
    kit_call = call;
    kit_call.answered.text_bytes = (uint16_t)call.tail_bytes;
    if (runs % INJECT_EVERY == 0u && injectable(&call) && call.time_us != INT64_MIN) {
        check_inject(&call);
        return 0;
    }
    if (runs % KIT_EVERY == 0u && kit_possible(&call) && check_kit(&kit_call)) return 0;
    check_direct(&call);
    return 0;
}
