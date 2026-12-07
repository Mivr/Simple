#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/outside/sync/sync_ask/tests/sync_ask_bench.h"
#include "systems/outside/sync/sync_ask/tests/sync_ask_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, CALL_AT = 16, RAW_CAP = 600, SYSTEM_BITS = 4 };

typedef struct fuzz_case {
    call_request call;
    unsigned char tail[MODEL_JSON_CAP];
    uint32_t tail_bytes;
    bool stored;
    bool structured;
    bool direct;
    model_call model;
} fuzz_case;

static ask_bench_book book;

static const uint8_t adapters_by_bit[SYSTEM_BITS] = {SYNC_ADAPTER_ICASH, 0, SYNC_ADAPTER_D1, SYNC_ADAPTER_VIVA};

static void require(bool holds) {
    if (!holds) abort();
}

static void start_model(fuzz_case *current, const uint8_t *data) {
    current->model.tool = (uint16_t)(data[1] % 4u);
    current->model.count = (uint8_t)(data[2] % (MODEL_MEMBERS + 1u));
    for (uint8_t index = 0; index < current->model.count; index++) {
        current->model.members[index].key = &model_keys[data[3 + 2 * index] % model_key_count];
        current->model.members[index].value = &model_values[data[4 + 2 * index] % model_value_count];
    }
    sync_ask_model_json(&current->model, (char *)current->tail, sizeof current->tail);
    current->tail_bytes = (uint32_t)strlen((const char *)current->tail);
}

static void shape_call(fuzz_case *current, const uint8_t *data, bool forced) {
    memcpy(&current->call, data, sizeof current->call);
    if (forced) {
        current->call.ticket.caller = (uint8_t)(1u + current->call.ticket.caller % 3u);
        current->call.ticket.reserved = 0;
        current->call.address.system = (uint16_t)(1u + current->call.address.system % CALL_SYSTEM_MAX);
        current->call.address.slot = (uint16_t)(1u + current->call.address.slot % CALL_SLOT_MAX);
        current->call.ticket.tool = (uint16_t)(current->call.ticket.tool % 4u);
    }
    if (current->structured) current->call.ticket.tool = current->model.tool;
    if ((data[0] & 0x80u) == 0u || forced) current->call.args_bytes = current->tail_bytes;
}

typedef struct skew {
    size_t offset;
    size_t bytes;
    uint32_t value;
} skew;

static const skew skews[] = {
    {offsetof(call_request, ticket.caller), 1, 0},
    {offsetof(call_request, ticket.caller), 1, CALL_CALLER_LOGGED + 1u},
    {offsetof(call_request, ticket.caller), 1, CALL_CALLER_LOGGED},
    {offsetof(call_request, ticket.reserved), 1, 1},
    {offsetof(call_request, address.system), 2, 0},
    {offsetof(call_request, address.system), 2, CALL_SYSTEM_MAX + 1u},
    {offsetof(call_request, address.system), 2, CALL_SYSTEM_MAX},
    {offsetof(call_request, address.slot), 2, 0},
    {offsetof(call_request, address.slot), 2, CALL_SLOT_MAX + 1u},
    {offsetof(call_request, address.slot), 2, CALL_SLOT_MAX},
    {offsetof(call_request, ticket.tool), 2, CALL_TOOL_MAX + 1u},
    {offsetof(call_request, ticket.tool), 2, CALL_TOOL_MAX},
    {offsetof(call_request, ticket.tool), 2, SYNC_TOOL_COUNT},
    {offsetof(call_request, args_bytes), 4, CALL_ARGS_MAX + 1u},
};

static void skew_call(call_request *call, uint8_t selector) {
    const skew *chosen = &skews[selector % (sizeof skews / sizeof skews[0])];
    unsigned char *bytes = (unsigned char *)call + chosen->offset;
    uint32_t value = chosen->value;
    for (size_t index = 0; index < chosen->bytes; index++) {
        bytes[index] = (unsigned char)(value & 0xFFu);
        value >>= 8;
    }
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    memset(current, 0, sizeof *current);
    current->stored = (data[0] & 1u) != 0u;
    current->structured = (data[0] & 2u) != 0u;
    current->direct = (data[0] & 0x10u) != 0u;
    if (current->structured) {
        start_model(current, data);
    } else {
        current->tail_bytes = (uint32_t)(rest < RAW_CAP ? rest : RAW_CAP);
        memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    }
    shape_call(current, data + CALL_AT, (data[0] & 4u) != 0u || current->structured);
    if ((data[0] & 8u) != 0u) skew_call(&current->call, data[CALL_AT - 1]);
    if ((data[0] & 0x20u) != 0u) current->call.args_bytes = data[CALL_AT - 2];
    current->model.tool = current->call.ticket.tool;
}

static bool values_hold(const call_request *call) {
    return call->ticket.tool <= CALL_TOOL_MAX && call->ticket.caller >= 1u && call->ticket.caller <= 3u &&
           call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX && call->args_bytes <= CALL_ARGS_MAX;
}

static bool layout_holds(const fuzz_case *current) {
    return current->call.args_bytes == current->tail_bytes && current->call.ticket.reserved == 0u;
}

static void check_request(uint32_t index, uint8_t bit) {
    ev_head head;
    const unsigned char *payload = NULL;
    sync_run_wanted wanted = {.adapter = adapters_by_bit[bit]};
    signin_fetch_now fetch = {.reason = SIGNIN_MANUAL};
    require(evtest_output(ask_bench_get(), index, &head, &payload));
    if (adapters_by_bit[bit] == 0u) {
        require(head.kind == SYNC_SIGNIN_FETCH_NOW && head.len == sizeof fetch);
        require(memcmp(payload, &fetch, sizeof fetch) == 0);
        return;
    }
    require(head.kind == SYNC_RUN_WANTED && head.len == sizeof wanted);
    require(memcmp(payload, &wanted, sizeof wanted) == 0);
}

static uint32_t check_requests(uint8_t systems) {
    uint32_t index = 0;
    for (uint8_t bit = 0; bit < SYSTEM_BITS; bit++) {
        if ((systems & (1u << bit)) == 0u) continue;
        check_request(index, bit);
        index++;
    }
    return index;
}

static void check_structured(const fuzz_case *current) {
    static model_answer want;
    static sync_answered answered;
    uint32_t requests = 0;
    model_answer_of(&current->model, &want);
    answered = (sync_answered){.call = current->call, .outcome = want.outcome, .systems = want.systems};
    if (want.outcome == 2u) requests = check_requests(want.systems);
    require(evtest_output_count(ask_bench_get()) == requests + 1u);
    require(sync_ask_bench_answered_is(requests, &answered, want.text));
}

static bool text_is_known(const unsigned char *text, uint32_t bytes) {
    static const char prefix[] = "Bad argument ";
    if (bytes == strlen(model_internal_failure) && memcmp(text, model_internal_failure, bytes) == 0) return true;
    return bytes > strlen(prefix) && memcmp(text, prefix, strlen(prefix)) == 0 && text[bytes - 1u] == '.';
}

static void check_raw_answer(const fuzz_case *current, const sync_answered *answered, const unsigned char *text,
                             uint32_t requests) {
    require(memcmp(&answered->call, &current->call, sizeof answered->call) == 0 && answered->reserved == 0u);
    if (answered->outcome == SYNC_OUTCOME_BAD_ARGUMENTS) {
        require(requests == 0u && answered->systems == 0u && text_is_known(text, answered->text_bytes));
        return;
    }
    require(answered->text_bytes == 0u);
    if (answered->outcome == SYNC_OUTCOME_STATUS) {
        require(current->call.ticket.tool == SYNC_TOOL_STATUS && answered->systems == 0u && requests == 0u);
        return;
    }
    require(answered->outcome == SYNC_OUTCOME_REQUESTED && current->call.ticket.tool == SYNC_TOOL_NOW);
    require(answered->systems >= 1u && answered->systems <= SYNC_SYSTEMS_ALL);
    require(check_requests(answered->systems) == requests);
}

static void check_raw(const fuzz_case *current) {
    static sync_answered answered;
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t count = evtest_output_count(ask_bench_get());
    require(count >= 1u && count <= 5u);
    require(evtest_output(ask_bench_get(), count - 1u, &head, &payload));
    require(head.kind == SYNC_ANSWERED && head.len >= sizeof answered);
    memcpy(&answered, payload, sizeof answered);
    require(head.len == sizeof answered + answered.text_bytes && answered.text_bytes <= SYNC_ANSWERED_TEXT_MAX);
    check_raw_answer(current, &answered, payload + sizeof answered, count - 1u);
}

static bool book_holds_requests(const call_request *call) {
    sync_answered answered;
    uint32_t last = book.commits - 1u;
    if (book.commits == 0u || book.commits > 5u || book.kinds[last] != SYNC_ANSWERED) return false;
    memcpy(&answered, book.bytes[last], sizeof answered);
    if (memcmp(&answered.call, call, sizeof *call) != 0) return false;
    return answered.outcome != SYNC_OUTCOME_REQUESTED || call->ticket.tool == SYNC_TOOL_NOW;
}

static void run_direct(const fuzz_case *current) {
    ask_bench_scene scene = {.tail = current->tail, .tail_bytes = current->tail_bytes,
                             .scratch_bytes = sizeof(sync_ask_scratch)};
    const call_request *call = &current->call;
    ask_bench_direct(&scene, call, &book);
    if (!values_hold(call) || call->ticket.reserved != 0u) {
        require(book.reserves == 0u);
        return;
    }
    if (call->args_bytes != current->tail_bytes || call->ticket.tool >= SYNC_TOOL_COUNT) {
        require(ask_bench_book_broken(&book, call));
        return;
    }
    require(book_holds_requests(call));
}

static void run_case(const fuzz_case *current) {
    evtest_rc result = ask_bench_send(&current->call, current->tail, current->tail_bytes, current->stored);
    bool values = values_hold(&current->call);
    bool valid = layout_holds(current) && (current->stored || values);
    require(result == (valid ? EVTEST_OK : EVTEST_INVALID));
    if (!valid) return;
    if (!values) {
        require(evtest_output_count(ask_bench_get()) == 0);
        return;
    }
    if (current->structured) check_structured(current);
    else check_raw(current);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    if (size < HEADER_BYTES) return 0;
    require(ask_bench_open());
    start_case(&current, data, size);
    if (current.direct) run_direct(&current);
    else run_case(&current);
    return 0;
}
