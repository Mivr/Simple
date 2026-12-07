#include "systems/venue/people/people_ask/tests/people_ask_bench.h"

#include <string.h>

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 65536, SENT_BYTES = CALL_REQUEST_BYTES + ASK_BENCH_TAIL_MAX + 16 };

enum { EXPECTED_BYTES = PEOPLE_ANSWERED_BYTES + PEOPLE_ANSWERED_TEXT_MAX };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(people_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static evtest_kit kit;

static const ev_instance instances[] = {{.module = &people_ask_module}};

static const ev_subsystem subsystem = {.name = "people", .catalog = &people_catalog, .instances = instances,
                                       .instance_count = 1};

static const char internal_failure[] = "the list of people is not available";

bool people_ask_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .module = "people.ask",
                            .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest *people_ask_bench_get(void) {
    return &kit.bench;
}

call_request people_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 2}, .args_bytes = args_bytes};
    return call;
}

evtest_rc people_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = PEOPLE_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = 1000, .stored = stored};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc people_ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = people_ask_bench_call(tool, length);
    return people_ask_bench_send(&call, arguments, length, false);
}

bool people_ask_bench_only_answered(const call_request *call, const people_answered *answered, const char *text) {
    people_answered fixed = *answered;
    uint32_t length = (uint32_t)strlen(text);
    evtest_expect want = {.kind = PEOPLE_ANSWERED, .len = PEOPLE_ANSWERED_BYTES + length, .payload = expected};
    fixed.call = *call;
    fixed.text_bytes = (uint16_t)length;
    memset(expected, 0, sizeof expected);
    memcpy(expected, &fixed, sizeof fixed);
    memcpy(expected + sizeof fixed, text, length);
    return evtest_only_output(&kit.bench, &want);
}

bool ask_bench_only_request(uint16_t kind, const void *request, uint32_t bytes) {
    evtest_expect want = {.kind = kind, .len = bytes, .payload = request};
    return evtest_only_output(&kit.bench, &want);
}

static bool ask_bench_answered(uint16_t tool, const char *arguments, const people_answered *answered,
                               const char *text) {
    call_request call = people_ask_bench_call(tool, (uint32_t)strlen(arguments));
    if (people_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return people_ask_bench_only_answered(&call, answered, text);
}

bool people_ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    people_answered answered = {.outcome = PEOPLE_OUTCOME_BAD_ARGUMENTS};
    return ask_bench_answered(tool, arguments, &answered, text);
}

bool people_ask_bench_broken(uint16_t tool, const char *arguments) {
    people_answered answered = {.outcome = PEOPLE_OUTCOME_REFUSED};
    return ask_bench_answered(tool, arguments, &answered, internal_failure);
}

bool ask_bench_read(const char *arguments, uint8_t include_removed) {
    people_answered answered = {.outcome = PEOPLE_OUTCOME_READ, .include_removed = include_removed};
    return ask_bench_answered(PEOPLE_TOOL_LIST, arguments, &answered, "");
}

static bool ask_bench_with_texts(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *const texts[2]) {
    size_t name = strlen(texts[0]);
    size_t email = strlen(texts[1]);
    memset(expected, 0, sizeof expected);
    memcpy(expected, fixed, fixed_bytes);
    memcpy(expected + fixed_bytes, texts[0], name);
    memcpy(expected + fixed_bytes + name, texts[1], email);
    return ask_bench_only_request(kind, expected, (uint32_t)(fixed_bytes + name + email));
}

bool ask_bench_added(const char *arguments, const char *name, const char *email) {
    const char *const texts[2] = {name, email};
    people_add request = {.call = people_ask_bench_call(PEOPLE_TOOL_ADD, (uint32_t)strlen(arguments)),
                          .name_bytes = (uint16_t)strlen(name), .email_bytes = (uint16_t)strlen(email)};
    if (people_ask_bench_ask(PEOPLE_TOOL_ADD, arguments) != EVTEST_OK) return false;
    return ask_bench_with_texts(PEOPLE_ADD, &request, sizeof request, texts);
}

bool ask_bench_updated(const char *arguments, const people_update *fields, const char *name, const char *email) {
    const char *const texts[2] = {name, email};
    people_update request = *fields;
    request.call = people_ask_bench_call(PEOPLE_TOOL_UPDATE, (uint32_t)strlen(arguments));
    request.name_bytes = (uint16_t)strlen(name);
    request.email_bytes = (uint16_t)strlen(email);
    if (people_ask_bench_ask(PEOPLE_TOOL_UPDATE, arguments) != EVTEST_OK) return false;
    return ask_bench_with_texts(PEOPLE_UPDATE, &request, sizeof request, texts);
}

bool ask_bench_removed(const char *arguments, uint32_t person) {
    people_remove request = {.call = people_ask_bench_call(PEOPLE_TOOL_REMOVE, (uint32_t)strlen(arguments)), .person = person};
    if (people_ask_bench_ask(PEOPLE_TOOL_REMOVE, arguments) != EVTEST_OK) return false;
    return ask_bench_only_request(PEOPLE_REMOVE, &request, sizeof request);
}
