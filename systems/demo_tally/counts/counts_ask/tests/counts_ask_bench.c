#include "systems/demo_tally/counts/counts_ask/tests/counts_ask_bench.h"

#include <string.h>

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 65536, SENT_BYTES = CALL_REQUEST_BYTES + ASK_BENCH_TAIL_MAX + 16 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(counts_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[COUNTS_ANSWERED_BYTES + COUNTS_ANSWERED_TEXT_MAX];
static evtest_kit kit;

static const ev_instance instances[] = {{.module = &counts_ask_module}};

static const ev_subsystem subsystem = {.name = "counts", .catalog = &counts_catalog, .instances = instances,
                                       .instance_count = 1};

bool counts_ask_bench_open(void) {
    evtest_config config = {.system_name = "demo_tally", .subsystem = &subsystem, .module = "counts.ask",
                            .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = 2};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest *counts_ask_bench_get(void) {
    return &kit.bench;
}

call_request counts_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u, .tool = tool,
                                    .caller = CALL_CALLER_READER},
                         .starts = 0x0102030405060708u, .address = {.system = 2, .slot = 1}, .args_bytes = args_bytes};
    return call;
}

evtest_rc counts_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = COUNTS_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = 1000, .stored = stored};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc counts_ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = counts_ask_bench_call(tool, length);
    return counts_ask_bench_send(&call, arguments, length, false);
}

bool counts_ask_bench_only_answered(const call_request *call, const counts_answered *answered, const char *text) {
    counts_answered fixed = *answered;
    uint32_t length = (uint32_t)strlen(text);
    evtest_expect want = {.kind = COUNTS_ANSWERED, .len = COUNTS_ANSWERED_BYTES + length, .payload = expected};
    fixed.call = *call;
    fixed.text_bytes = (uint16_t)length;
    memset(expected, 0, sizeof expected);
    memcpy(expected, &fixed, sizeof fixed);
    memcpy(expected + sizeof fixed, text, length);
    return evtest_only_output(&kit.bench, &want);
}

bool counts_ask_bench_only_request(uint16_t kind, const void *request, uint32_t bytes) {
    evtest_expect want = {.kind = kind, .len = bytes, .payload = request};
    return evtest_only_output(&kit.bench, &want);
}
