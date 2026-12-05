#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/books/view_match/tests/view_match_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 700, KIT_EVERY = 64, FIRST_BYTES = 24, LINES_SEEDED = 3 };

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t index;
    uint64_t state;
} cursor;

typedef struct {
    books_answered answered;
    uint32_t tail_bytes;
    bool without_book;
    bool without_matches;
    bool without_invoices;
    bool without_scratch;
    _Alignas(8) unsigned char tail[TAIL_CAP];
} fuzz_call;

typedef struct {
    bool silent;
    bool broken;
    bool is_error;
    const char *prefix;
    const char *prefix_other;
} model_reply;

static cursor start(const uint8_t *data, size_t size) {
    cursor source = {.data = data, .size = size, .state = 14695981039346656037u};
    for (size_t place = 0; place < size; place++) source.state = (source.state ^ data[place]) * 1099511628211u;
    return source;
}

static uint8_t next_byte(cursor *source) {
    if (source->index < source->size) return source->data[source->index++];
    source->state ^= source->state << 13;
    source->state ^= source->state >> 7;
    source->state ^= source->state << 17;
    return (uint8_t)(source->state >> 24);
}

static uint32_t pick(cursor *source, size_t count) {
    return (uint32_t)(next_byte(source) % count);
}

static uint32_t word(cursor *source) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)next_byte(source) << shift;
    return value;
}

static void seed_world(cursor *source) {
    vm_account_seed account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = VM_EUR, .opened = "2026-01-01"};
    vm_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .n_lines = LINES_SEEDED};
    vm_account(&account);
    vm_statement(&statement);
    for (uint32_t place = 0; place < LINES_SEEDED; place++) {
        vm_line_seed line = {.statement = 1, .booked = "2026-11-05", .seq = (uint16_t)(place + 1u), .kind = 1,
                             .amount_cents = (int64_t)(word(source) % 200001u) - 100000, .name = "Example Ltd"};
        vm_line(&line);
    }
    if (pick(source, 3) == 0u) vm_book()->lines[0].line.void_reason = (uint8_t)pick(source, 5);
    if (pick(source, 2) == 0u) vm_transfer(1 + pick(source, 3), (int64_t)word(source) % 100000, vm_day("2026-11-01"));
    if (pick(source, 4) == 0u) vm_matches()->matches[0].flags |= RECON_MATCH_DISSOLVED;
}

static uint8_t pick_outcome(cursor *source) {
    uint32_t choice = pick(source, 16);
    if (choice == 0u) return next_byte(source);
    return (uint8_t)(BOOKS_OUTCOME_READ + pick(source, 6));
}

static void fill_answered(cursor *source, books_answered *answered) {
    answered->account = (uint8_t)pick(source, 20);
    answered->subject = pick(source, 8);
    answered->reason = (uint8_t)pick(source, 6);
    answered->refusal = (uint8_t)pick(source, 36);
    answered->reopens = (uint8_t)pick(source, 16);
    answered->what = (uint8_t)pick(source, 4);
    answered->status = (uint8_t)pick(source, 3);
    answered->added = (uint8_t)pick(source, 2);
    answered->source = (uint8_t)pick(source, 4);
    answered->count = pick(source, 40);
    answered->item = pick(source, 40);
    answered->match = pick(source, 5);
    answered->offset = pick(source, 20000);
    answered->from_day = pick(source, 3) == 0u ? (int32_t)(word(source) % 90000) : vm_day("2026-11-01");
    answered->to_day = answered->from_day + (int32_t)pick(source, 70);
    answered->month_day = pick(source, 3) == 0u ? (int32_t)(word(source) % 90000) : vm_day("2026-11-01");
}

static void fill_tail(cursor *source, fuzz_call *call) {
    uint32_t mode = pick(source, 5);
    call->tail_bytes = mode == 0u ? 0u : pick(source, 4) == 0u ? pick(source, TAIL_CAP) : 9u * pick(source, 4);
    if (mode == 1u) call->tail_bytes = 18u * pick(source, 4);
    for (uint32_t place = 0; place < call->tail_bytes; place++) {
        call->tail[place] = mode == 1u ? (place % 18u == 8u ? ' ' : place % 18u == 17u ? '\n' : (unsigned char)"0123456789abcdef"[next_byte(source) % 16u])
                                       : place % 9u == 8u ? '\n' : (unsigned char)"0123456789abcdef"[next_byte(source) % 16u];
    }
}

static void make_call(cursor *source, fuzz_call *call) {
    uint16_t tool = pick(source, 4) == 0u ? (uint16_t)pick(source, BOOKS_TOOLS) : (uint16_t)(5u + pick(source, 5));
    memset(call, 0, sizeof *call);
    call->answered = vm_answered(tool, pick_outcome(source));
    fill_answered(source, &call->answered);
    fill_tail(source, call);
    call->answered.text_bytes = (uint16_t)(pick(source, 24) == 0u ? pick(source, 20) : call->tail_bytes);
    call->without_book = pick(source, 32) == 0u;
    call->without_matches = pick(source, 32) == 0u;
    call->without_invoices = pick(source, 32) == 0u;
    call->without_scratch = pick(source, 32) == 0u;
}

static void require(bool holds, const char *what) {
    if (holds) return;
    fprintf(stderr, "fuzz check failed: %s\n", what);
    abort();
}

static model_reply text_model(const fuzz_call *call) {
    model_reply reply = {.is_error = true};
    if (call->tail_bytes == 0u) reply.broken = true;
    return reply;
}

static bool void_holds(const books_answered *answered) {
    bool line = answered->what == BOOKS_VOID_LINE && answered->subject >= 1u && answered->subject <= LINES_SEEDED;
    bool statement = answered->what == BOOKS_VOID_STATEMENT && answered->subject == 1u;
    return (line || statement) && answered->reason >= 1u && answered->reason <= 3u;
}

static model_reply suggest_model(const fuzz_call *call) {
    model_reply broken = {.broken = true, .is_error = true};
    if (call->answered.outcome != BOOKS_OUTCOME_READ || call->tail_bytes != 0u) return broken;
    return (model_reply){.prefix = "Suggestions "};
}

static bool void_fits(const fuzz_call *call) {
    const books_answered *answered = &call->answered;
    if (call->tail_bytes != 0u) return false;
    return answered->outcome != BOOKS_OUTCOME_DONE || void_holds(answered);
}

static model_reply outcome_model(const fuzz_call *call) {
    const books_answered *answered = &call->answered;
    uint16_t tool = answered->call.ticket.tool;
    model_reply broken = {.broken = true, .is_error = true};
    if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) return broken;
    if (tool == VIEW_MATCH_TOOL_SUGGEST) return suggest_model(call);
    if (answered->outcome == BOOKS_OUTCOME_READ) return broken;
    if (tool == VIEW_MATCH_TOOL_VOID && !void_fits(call)) return broken;
    return (model_reply){.is_error = answered->outcome == BOOKS_OUTCOME_REFUSED};
}

static model_reply model_of(const fuzz_call *call) {
    const books_answered *answered = &call->answered;
    model_reply reply = {.silent = answered->call.ticket.tool < VIEW_MATCH_FIRST_TOOL || answered->call.ticket.tool > VIEW_MATCH_LAST_TOOL};
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    if (reply.silent) return reply;
    if (answered->text_bytes != call->tail_bytes) return (model_reply){.broken = true, .is_error = true};
    if (text) return text_model(call);
    if (call->without_book || call->without_matches || call->without_invoices || call->without_scratch) {
        return (model_reply){.broken = true, .is_error = true};
    }
    return outcome_model(call);
}

static bool is_not_available(core_str_t text) {
    return text.len == strlen(vm_not_available) && memcmp(text.ptr, vm_not_available, text.len) == 0;
}

static void report_broken(const fuzz_call *call, core_str_t text, bool is_error) {
    fprintf(stderr, "tool %u outcome %u tail %u text %u reads %d%d%d%d got(%d): %.*s\n", call->answered.call.ticket.tool,
            call->answered.outcome, call->tail_bytes, call->answered.text_bytes, call->without_book, call->without_matches,
            call->without_invoices, call->without_scratch, is_error, (int)text.len, text.ptr);
}

static void check_echo(const fuzz_call *call, core_str_t text, bool is_error) {
    bool echo = call->answered.outcome == BOOKS_OUTCOME_BAD_ARGUMENTS && call->tail_bytes > 0u;
    if (!echo) return;
    require(is_error && text.len == call->tail_bytes + 1u && memcmp(text.ptr, call->tail, call->tail_bytes) == 0,
            "a text outcome echoes its text");
}

static void check_prefix(const model_reply *expected, core_str_t text, bool broken) {
    if (expected->prefix == NULL || broken) return;
    require(memcmp(text.ptr, expected->prefix, strlen(expected->prefix)) == 0, "a reply starts as its tool says");
}

static void check_reply(const fuzz_call *call, core_str_t text, bool is_error) {
    model_reply expected = model_of(call);
    bool broken = is_not_available(text);
    require(text.len > 0u && text.ptr[text.len - 1u] == '\n', "a reply ends with a line break");
    require(text.len <= 24000u + 512u, "a reply stays within its budget");
    if (expected.broken && !(broken && is_error)) report_broken(call, text, is_error);
    if (expected.broken) require(broken && is_error, "a broken answer says the books are not available");
    if (!expected.silent && !expected.broken) check_echo(call, text, is_error);
    check_prefix(&expected, text, broken);
    if (broken) require(is_error, "a broken reply is an error");
}

static void check_direct(const fuzz_call *call) {
    static vm_capture capture;
    vm_direct given = {.tail = call->tail, .tail_bytes = call->tail_bytes, .without_scratch = call->without_scratch,
                       .without_book = call->without_book, .without_matches = call->without_matches,
                       .without_invoices = call->without_invoices};
    model_reply expected = model_of(call);
    core_str_t text;
    bool is_error = false;
    vm_direct_run(&call->answered, &given, &capture);
    if (expected.silent) {
        require(capture.reserves == 0u && capture.commits == 0u, "a silent call replied");
        return;
    }
    require(capture.commits == 1u && capture.reserved_kind == BOOKS_CALL_REPLY, "one reply expected");
    require(vm_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error), "the reply does not render");
    if (call->without_book || call->without_matches || call->without_invoices || call->without_scratch) {
        bool text_kind = call->answered.outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || call->answered.outcome == BOOKS_OUTCOME_BROKEN;
        if (!text_kind) require(is_error, "a call without its reads is an error");
    }
    check_reply(call, text, is_error);
}

static bool check_kit(const fuzz_call *call) {
    core_str_t text;
    bool is_error = false;
    model_reply expected;
    if (vm_deliver(&call->answered, call->tail, call->tail_bytes, true) != EVTEST_OK) return false;
    expected = model_of(call);
    if (expected.silent) {
        require(vm_outputs() == 0u, "a silent kit call replied");
        return true;
    }
    require(vm_rendered(&text, &is_error), "the kit reply does not render");
    check_reply(call, text, is_error);
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint32_t runs;
    static fuzz_call call;
    static fuzz_call kit_call;
    cursor source = start(data, size);
    runs++;
    if (!vm_open()) abort();
    seed_world(&source);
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
