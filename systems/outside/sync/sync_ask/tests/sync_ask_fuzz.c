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

typedef struct {
    call_request call;
    unsigned char tail[MODEL_JSON_CAP];
    uint32_t tail_bytes;
    bool stored;
    bool structured;
    model_call model;
} fuzz_case;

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
    model_json(&current->model, (char *)current->tail, sizeof current->tail);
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

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    memset(current, 0, sizeof *current);
    current->stored = (data[0] & 1u) != 0u;
    current->structured = (data[0] & 2u) != 0u;
    if (current->structured) {
        start_model(current, data);
    } else {
        current->tail_bytes = (uint32_t)(rest < RAW_CAP ? rest : RAW_CAP);
        memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    }
    shape_call(current, data + CALL_AT, (data[0] & 4u) != 0u || current->structured);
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
    require(ask_bench_answered_is(requests, &answered, want.text));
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
    run_case(&current);
    return 0;
}
