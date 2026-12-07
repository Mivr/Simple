#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"

#include <string.h>

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 4194304, SENT_BYTES = CALL_REQUEST_BYTES + ASK_BENCH_TAIL_MAX + 16 };

enum { EXPECTED_BYTES = FEEDBACK_ANSWERED_BYTES + FEEDBACK_ANSWERED_TEXT_MAX + FEEDBACK_TITLE_BODY_MAX + 16 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(feedback_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static _Alignas(16) unsigned char direct_scratch_area[sizeof(feedback_ask_scratch)];
static requests_state book_state;
static requests_book empty_book;
static evtest_kit kit;
static uint32_t current_person = ASK_BENCH_MIRA;

static const ev_instance instances[] = {
    {.module = &requests_module, .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &feedback_ask_module},
};

static const ev_subsystem subsystem = {.name = "feedback", .catalog = &feedback_catalog, .instances = instances,
                                       .instance_count = 2};

static const char internal_failure[] = "the requests are not available";

bool feedback_ask_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .module = "feedback.ask", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool ask_bench_reset(void) {
    static bool opened;
    current_person = ASK_BENCH_MIRA;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = feedback_ask_bench_open();
        if (!opened) return false;
    }
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return evtest_kit_preset(&kit, "feedback.book", &empty_book, sizeof empty_book) == EVTEST_OK;
}

evtest_kit *feedback_ask_bench_kit(void) {
    return &kit;
}

const requests_book *ask_bench_book_state(void) {
    return &book_state.book;
}

void ask_bench_as(uint32_t person) {
    current_person = person;
}

call_request feedback_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = current_person, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 5}, .args_bytes = args_bytes};
    return call;
}

evtest_rc feedback_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = FEEDBACK_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = (int64_t)ASK_BENCH_NOW * 1000000, .stored = stored};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc feedback_ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = feedback_ask_bench_call(tool, length);
    return feedback_ask_bench_send(&call, arguments, length, false);
}

uint32_t feedback_ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t feedback_ask_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

bool feedback_ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *bytes = head.len;
    return true;
}

static uint32_t text_without_newline(const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    if (length > 0u && text[length - 1u] == '\n') length--;
    return length;
}

bool feedback_ask_bench_answered_is(uint16_t tool, const char *arguments, const feedback_answered *answered, const char *text) {
    feedback_answered fixed = *answered;
    uint32_t length = text_without_newline(text);
    evtest_expect want = {.kind = FEEDBACK_ANSWERED, .len = FEEDBACK_ANSWERED_BYTES + length, .payload = expected};
    if (length > FEEDBACK_ANSWERED_TEXT_MAX || feedback_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    fixed.call = feedback_ask_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)length;
    memset(expected, 0, sizeof expected);
    memcpy(expected, &fixed, sizeof fixed);
    memcpy(expected + sizeof fixed, text, length);
    return evtest_only_output(&kit.bench, &want);
}

bool ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    feedback_answered answered = {.outcome = FEEDBACK_OUTCOME_BAD_ARGUMENTS};
    return feedback_ask_bench_answered_is(tool, arguments, &answered, text);
}

bool ask_bench_nobody(uint16_t tool, const char *arguments, uint32_t request, uint32_t duplicate_of) {
    feedback_answered answered = {.request = request, .duplicate_of = duplicate_of, .outcome = FEEDBACK_OUTCOME_REFUSED,
                                  .reason = FEEDBACK_REJECT_NOBODY};
    return feedback_ask_bench_answered_is(tool, arguments, &answered, "");
}

bool feedback_ask_bench_broken(uint16_t tool, const char *arguments) {
    feedback_answered answered = {.outcome = FEEDBACK_OUTCOME_REFUSED};
    return feedback_ask_bench_answered_is(tool, arguments, &answered, internal_failure);
}

bool ask_bench_read_is(uint16_t tool, const char *arguments, const feedback_answered *answered) {
    feedback_answered fixed = *answered;
    fixed.outcome = FEEDBACK_OUTCOME_READ;
    return feedback_ask_bench_answered_is(tool, arguments, &fixed, "");
}

bool ask_bench_request_is(uint16_t tool, const char *arguments, const ask_bench_request *request) {
    call_request call = feedback_ask_bench_call(tool, (uint32_t)strlen(arguments));
    uint32_t tail_bytes = request->tail == NULL ? 0u : (uint32_t)strlen(request->tail);
    evtest_expect want = {.kind = request->kind, .len = request->fixed_bytes + tail_bytes, .payload = expected};
    if (request->fixed_bytes + tail_bytes > sizeof expected || feedback_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, request->fixed, request->fixed_bytes);
    memcpy(expected, &call, sizeof call);
    if (tail_bytes > 0u) memcpy(expected + request->fixed_bytes, request->tail, tail_bytes);
    return evtest_only_output(&kit.bench, &want);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    ask_bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    ask_bench_book *book = out->host;
    book->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    const ask_bench_book *book = out->host;
    *bytes = book->scratch_bytes;
    if (book->scratch_bytes == 0u) return NULL;
    return direct_scratch_area;
}

void feedback_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book) {
    const ev_view_read reads[1] = {{.state = scene->book == NULL ? &empty_book : scene->book, .bytes = sizeof empty_book}};
    ev_view view = {.reads = reads, .read_count = book->without_state ? 0u : 1u, .tail = scene->tail,
                    .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = FEEDBACK_CALL_ASKED, .seq = 1, .time_us = 1};
    bool without_state = book->without_state;
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    book->without_state = without_state;
    book->scratch_bytes = scene->scratch_bytes;
    feedback_ask_module.handlers[0].handle(&view, &head, payload, &out);
}
