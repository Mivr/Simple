#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/call/tests/call_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

typedef struct place {
    uint16_t number;
    uint16_t system;
    uint16_t scope;
} place;

typedef struct envelope {
    call_request request;
    uint32_t tail_bytes;
    bool stored;
} envelope;

static const place places[] = {{1, 1, 1}, {2, 2, 5}, {3, 3, 2}, {9, 16, 3}, {16, 16, 5}, {5, 7, 4}, {4, 1, 5}, {12, 9, 1}};
static const uint64_t edges[] = {0, 1, 2, INT64_MAX, (uint64_t)INT64_MAX + 1u, UINT64_MAX - 1u, UINT64_MAX};

static unsigned char fuzz_tail[CALL_ARGS_MAX + 16];
static call_bench_book fuzz_book;
static int64_t fuzz_open_place = -1;
static uint64_t model_starts;

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take_byte(reader *input) {
    if (input->position >= input->size) return 0;
    return input->data[input->position++];
}

static uint64_t take_value(reader *input, unsigned bytes) {
    uint64_t value = 0;
    for (unsigned index = 0; index < bytes; index++) value |= (uint64_t)take_byte(input) << (8u * index);
    return value;
}

static uint64_t take_edge_or_value(reader *input) {
    uint8_t pick = take_byte(input);
    if (pick % 4u == 0u) return edges[(pick / 4u) % (sizeof edges / sizeof edges[0])];
    return take_value(input, 8);
}

static void ensure_open(reader *input) {
    size_t index = take_byte(input) % (sizeof places / sizeof places[0]);
    evtest_kit *kit = call_bench_kit();
    bool fresh = fuzz_open_place != (int64_t)index || kit->journal_used > CALL_BENCH_JOURNAL_BYTES / 4u;
    if (fresh) {
        require(call_bench_open_stepping(places[index].number, places[index].system, places[index].scope));
        fuzz_open_place = (int64_t)index;
    }
}

static const place *current_place(void) {
    return &places[fuzz_open_place];
}

static void fold_starts(reader *input) {
    unsigned count = 1u + take_byte(input) % 3u;
    for (unsigned index = 0; index < count; index++) {
        model_starts = take_edge_or_value(input);
        require(call_bench_fold_started(model_starts) == EVTEST_OK);
    }
    require(call_bench_starts() == model_starts);
}

static uint16_t pick_field(reader *input, uint16_t own, uint16_t limit) {
    uint8_t pick = take_byte(input);
    if (pick % 4u == 0u) return own;
    if (pick % 4u == 1u) return (uint16_t)(own % limit + 1u);
    if (pick % 4u == 2u) return (uint16_t)(pick % 3u == 0u ? 0u : limit + 1u);
    return (uint16_t)take_value(input, 2);
}

static uint32_t pick_tail_length(reader *input) {
    uint8_t pick = take_byte(input);
    if (pick % 32u == 0u) return CALL_ARGS_MAX;
    if (pick % 32u == 1u) return CALL_ARGS_MAX + 1u;
    return (uint32_t)(take_value(input, 2) % 300u);
}

static uint64_t pick_starts(reader *input) {
    uint8_t pick = take_byte(input);
    if (pick % 4u == 0u || pick % 4u == 1u) return model_starts;
    if (pick % 4u == 2u) return model_starts + (pick % 8u == 2u ? 1u : (uint64_t)0 - 1u);
    return take_edge_or_value(input);
}

static envelope build_envelope(reader *input) {
    envelope built = {.stored = (take_byte(input) & 1u) != 0u};
    uint8_t shape = take_byte(input);
    built.request.ticket.conn = take_value(input, 8);
    built.request.ticket.person = (uint32_t)take_value(input, 4);
    built.request.ticket.tool = (uint16_t)(shape % 5u == 0u ? take_value(input, 2) : take_byte(input) % 160u);
    built.request.ticket.caller = (uint8_t)(shape % 7u == 0u ? take_byte(input) : 1u + take_byte(input) % 3u);
    built.request.ticket.reserved = shape % 29u == 0u ? take_byte(input) : 0u;
    built.request.starts = pick_starts(input);
    built.request.address.system = pick_field(input, current_place()->system, CALL_SYSTEM_MAX);
    built.request.address.slot = pick_field(input, current_place()->scope, CALL_SLOT_MAX);
    built.tail_bytes = pick_tail_length(input);
    built.request.args_bytes = shape % 8u == 0u ? (uint32_t)take_value(input, 4) : built.tail_bytes;
    call_bench_fill(fuzz_tail, built.tail_bytes, take_byte(input));
    return built;
}

static bool layout_holds(const envelope *built) {
    return built->request.ticket.reserved == 0u && built->request.args_bytes == built->tail_bytes &&
           built->tail_bytes <= CALL_ARGS_MAX;
}

static bool values_hold(const envelope *built) {
    const call_request *request = &built->request;
    return request->ticket.tool <= CALL_TOOL_MAX && request->ticket.caller >= CALL_CALLER_PERSON &&
           request->ticket.caller <= CALL_CALLER_LOGGED && request->address.system >= 1u &&
           request->address.system <= CALL_SYSTEM_MAX && request->address.slot >= 1u &&
           request->address.slot <= CALL_SLOT_MAX && request->args_bytes <= CALL_ARGS_MAX;
}

static bool ticket_holds(const envelope *built) {
    const call_ticket *ticket = &built->request.ticket;
    return ticket->tool <= CALL_TOOL_MAX && ticket->reserved == 0u && ticket->caller >= CALL_CALLER_PERSON &&
           ticket->caller <= CALL_CALLER_LOGGED;
}

static bool model_for_this_instance(const envelope *built) {
    return ticket_holds(built) && built->request.address.system == current_place()->system &&
           built->request.address.slot == current_place()->scope && built->request.starts == model_starts;
}

static evtest_rc model_result(const envelope *built) {
    if (!layout_holds(built)) return EVTEST_INVALID;
    if (!built->stored && !values_hold(built)) return EVTEST_INVALID;
    return EVTEST_OK;
}

static void check_output(const evtest_event *event, bool expected) {
    ev_head head;
    const unsigned char *payload = NULL;
    evtest *bench = &call_bench_kit()->bench;
    if (!expected) {
        require(evtest_output_count(bench) == 0);
        return;
    }
    require(evtest_output_count(bench) == 1 && evtest_output(bench, 0, &head, &payload));
    require(head.kind == call_bench_asked_kind(current_place()->scope) && head.len == event->len);
    require(memcmp(payload, event->payload, event->len) == 0);
    require(head.time_us == event->time_us);
}

static void deliver_envelope(const envelope *built, bool stepping) {
    evtest_event event = call_bench_event(&built->request, fuzz_tail, built->tail_bytes);
    evtest_rc expected = model_result(built);
    evtest_rc result;
    event.stored = built->stored;
    event.time_us = (int64_t)(built->request.ticket.conn % 1000003u) - 500000;
    result = stepping ? evtest_kit_step(call_bench_kit(), &event) : evtest_kit_deliver(call_bench_kit(), &event);
    require(result == expected);
    require(!evtest_kit_spoiled(call_bench_kit()) && call_bench_starts() == model_starts);
    if (expected == EVTEST_OK) check_output(&event, model_for_this_instance(built));
}

static void run_direct(reader *input) {
    call_bench_scene scene = {.system = current_place()->system, .scope = current_place()->scope,
                              .own_starts = model_starts, .tail = fuzz_tail, .starts_part = true};
    envelope built = build_envelope(input);
    bool same_length = take_byte(input) % 4u != 0u;
    bool expected;
    memset(&fuzz_book, 0, sizeof fuzz_book);
    scene.tail_bytes = same_length ? built.request.args_bytes : built.tail_bytes;
    expected = model_for_this_instance(&built) && scene.tail_bytes == built.request.args_bytes &&
               built.request.args_bytes <= CALL_ARGS_MAX;
    call_bench_run_direct(&scene, current_place()->number, &built.request, &fuzz_book);
    require(fuzz_book.reserves == (expected ? 1u : 0u) && fuzz_book.commits == fuzz_book.reserves);
    if (!expected) return;
    require(fuzz_book.reserved_bytes == CALL_REQUEST_BYTES + built.request.args_bytes);
    require(memcmp(fuzz_book.bytes, &built.request, CALL_REQUEST_BYTES) == 0);
    require(memcmp(fuzz_book.bytes + CALL_REQUEST_BYTES, fuzz_tail, built.request.args_bytes) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size, .position = 0};
    unsigned count;
    if (size < 4) return 0;
    ensure_open(&input);
    fold_starts(&input);
    count = 1u + take_byte(&input) % 4u;
    for (unsigned index = 0; index < count; index++) {
        envelope built = build_envelope(&input);
        deliver_envelope(&built, (take_byte(&input) & 1u) != 0u);
    }
    run_direct(&input);
    return 0;
}
