#include "systems/outside/sync/sync_ask/tests/sync_ask_bench.h"

#include <string.h>

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 65536, SENT_BYTES = CALL_REQUEST_BYTES + ASK_BENCH_TAIL_MAX + 16 };

enum { EXPECTED_BYTES = SYNC_ANSWERED_BYTES + SYNC_ANSWERED_TEXT_MAX, OUTSIDE_NUMBER = 3, SYSTEM_BITS = 4 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(sync_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static evtest_kit kit;

static const ev_instance instances[] = {{.module = &sync_ask_module}};

static const ev_subsystem subsystem = {.name = "sync", .catalog = &sync_catalog, .instances = instances,
                                       .instance_count = 1};

static const uint8_t adapters_by_bit[SYSTEM_BITS] = {SYNC_ADAPTER_ICASH, 0, SYNC_ADAPTER_D1, SYNC_ADAPTER_VIVA};

const char ask_bench_internal_failure[] = "Failed: the sync status is not available.";

bool ask_bench_open(void) {
    evtest_config config = {.system_name = "outside", .subsystem = &subsystem, .module = "sync.ask",
                            .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = OUTSIDE_NUMBER};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest *ask_bench_get(void) {
    return &kit.bench;
}

call_request ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = 3, .slot = 4}, .args_bytes = args_bytes};
    return call;
}

evtest_rc ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = SYNC_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = 1000, .stored = stored};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc sync_ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = ask_bench_call(tool, length);
    return ask_bench_send(&call, arguments, length, false);
}

bool sync_ask_bench_answered_is(uint32_t index, const sync_answered *answered, const char *text) {
    sync_answered fixed = *answered;
    uint32_t length = (uint32_t)strlen(text);
    evtest_expect want = {.kind = SYNC_ANSWERED, .len = SYNC_ANSWERED_BYTES + length, .payload = expected};
    fixed.text_bytes = (uint16_t)length;
    memset(expected, 0, sizeof expected);
    memcpy(expected, &fixed, sizeof fixed);
    memcpy(expected + sizeof fixed, text, length);
    return evtest_output_is(&kit.bench, index, &want);
}

bool ask_bench_wanted_is(uint32_t index, uint8_t adapter) {
    sync_run_wanted wanted = {.adapter = adapter};
    evtest_expect want = {.kind = SYNC_RUN_WANTED, .len = sizeof wanted, .payload = &wanted};
    return evtest_output_is(&kit.bench, index, &want);
}

bool ask_bench_fetch_is(uint32_t index) {
    signin_fetch_now fetch = {.reason = SIGNIN_MANUAL};
    evtest_expect want = {.kind = SYNC_SIGNIN_FETCH_NOW, .len = sizeof fetch, .payload = &fetch};
    return evtest_output_is(&kit.bench, index, &want);
}

bool ask_bench_only_answered(const sync_answered *answered, const char *text) {
    return evtest_output_count(&kit.bench) == 1u && sync_ask_bench_answered_is(0, answered, text);
}

static bool ask_bench_answered(uint16_t tool, const char *arguments, uint8_t outcome, const char *text) {
    sync_answered answered = {.call = ask_bench_call(tool, (uint32_t)strlen(arguments)), .outcome = outcome};
    if (sync_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return ask_bench_only_answered(&answered, text);
}

bool sync_ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    return ask_bench_answered(tool, arguments, SYNC_OUTCOME_BAD_ARGUMENTS, text);
}

bool sync_ask_bench_broken(uint16_t tool, const char *arguments) {
    return ask_bench_answered(tool, arguments, SYNC_OUTCOME_BAD_ARGUMENTS, ask_bench_internal_failure);
}

bool ask_bench_status(const char *arguments) {
    return ask_bench_answered(SYNC_TOOL_STATUS, arguments, SYNC_OUTCOME_STATUS, "");
}

static bool ask_bench_request_is(uint32_t index, uint8_t bit) {
    if (adapters_by_bit[bit] == 0u) return ask_bench_fetch_is(index);
    return ask_bench_wanted_is(index, adapters_by_bit[bit]);
}

bool ask_bench_requests_of(const call_request *call, uint8_t systems) {
    sync_answered answered = {.call = *call, .outcome = SYNC_OUTCOME_REQUESTED, .systems = systems};
    uint32_t index = 0;
    for (uint8_t bit = 0; bit < SYSTEM_BITS; bit++) {
        if ((systems & (1u << bit)) == 0u) continue;
        if (!ask_bench_request_is(index, bit)) return false;
        index++;
    }
    return evtest_output_count(&kit.bench) == index + 1u && sync_ask_bench_answered_is(index, &answered, "");
}

bool ask_bench_requested(const char *arguments, uint8_t systems) {
    call_request call = ask_bench_call(SYNC_TOOL_NOW, (uint32_t)strlen(arguments));
    if (sync_ask_bench_ask(SYNC_TOOL_NOW, arguments) != EVTEST_OK) return false;
    return ask_bench_requests_of(&call, systems);
}
