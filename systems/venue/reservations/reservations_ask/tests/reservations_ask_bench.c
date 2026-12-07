#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_bench.h"

#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 1310720, SENT_BYTES = CALL_REQUEST_BYTES + ASK_BENCH_TAIL_MAX + 16 };

enum { EXPECTED_BYTES = RESERVATIONS_ANSWERED_BYTES + RESERVATIONS_ANSWERED_TEXT_MAX + 16 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(reservations_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static _Alignas(16) unsigned char direct_scratch_area[sizeof(reservations_ask_scratch)];
static resv_state book_state;
static venue_calendar_state calendar_state;
static resv_book empty_book;
static venue_calendar_calendar empty_calendar;
static evtest_kit kit;

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_module calendar_stand_in = {.name = "venue.calendar", .selectors = calendar_selectors,
                                            .selector_count = 1, .state_bytes = sizeof(venue_calendar_state)};

static const ev_instance shared[] = {
    {.module = &calendar_stand_in, .state = &calendar_state, .state_bytes = sizeof calendar_state},
};

static const ev_instance instances[] = {
    {.module = &resv_module, .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &reservations_ask_module},
};

static const ev_subsystem subsystem = {.name = "reservations", .catalog = &reservations_catalog,
                                       .instances = instances, .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {RESERVATIONS_PUT, &reservations_put_entry},   {RESERVATIONS_PUT_CANCELLED, &reservations_put_cancelled_entry},
    {RESERVATIONS_DROP, &reservations_drop_entry}, {RESERVATIONS_APPLY, &reservations_apply_entry},
    {RESERVATIONS_FAIL, &reservations_fail_entry}, {RESERVATIONS_CLOCK_TICK, &clock_tick_entry},
};

static const char internal_failure[] = "the reservations are not available";

bool reserve_ask_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "reservations.ask", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool reserve_ask_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = reserve_ask_bench_open();
        return opened;
    }
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return true;
}

evtest_kit *ask_bench_kit(void) {
    return &kit;
}

call_request reserve_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 3}, .args_bytes = args_bytes};
    return call;
}

evtest_rc reserve_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = RESERVATIONS_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = 1000, .stored = stored};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = reserve_ask_bench_call(tool, length);
    return reserve_ask_bench_send(&call, arguments, length, false);
}

uint32_t ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t ask_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

bool ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes) {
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

bool ask_bench_answered_is(uint16_t tool, const char *arguments, const reservations_answered *answered,
                           const char *text) {
    reservations_answered fixed = *answered;
    uint32_t length = text_without_newline(text);
    evtest_expect want = {.kind = RESERVATIONS_ANSWERED, .len = RESERVATIONS_ANSWERED_BYTES + length,
                          .payload = expected};
    if (ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    fixed.call = reserve_ask_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)length;
    memset(expected, 0, sizeof expected);
    memcpy(expected, &fixed, sizeof fixed);
    memcpy(expected + sizeof fixed, text, length);
    return evtest_only_output(&kit.bench, &want);
}

bool reserve_ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_BAD_ARGUMENTS};
    return ask_bench_answered_is(tool, arguments, &answered, text);
}

bool reserve_ask_bench_broken(uint16_t tool, const char *arguments) {
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_REFUSED};
    return ask_bench_answered_is(tool, arguments, &answered, internal_failure);
}

bool ask_bench_late(uint16_t tool, const char *arguments, const reservations_answered *answered) {
    return ask_bench_answered_is(tool, arguments, answered, "");
}

bool reserve_ask_bench_request_is(uint16_t tool, const char *arguments, const ask_bench_request *request) {
    call_request call = reserve_ask_bench_call(tool, (uint32_t)strlen(arguments));
    uint32_t tail_bytes = request->tail == NULL ? 0u : (uint32_t)strlen(request->tail);
    evtest_expect want = {.kind = request->kind, .len = request->fixed_bytes + tail_bytes, .payload = expected};
    if (ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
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

void reserve_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book) {
    const ev_view_read reads[2] = {
        {.state = scene->book == NULL ? &empty_book : scene->book, .bytes = sizeof empty_book},
        {.state = scene->calendar == NULL ? &empty_calendar : scene->calendar, .bytes = sizeof empty_calendar}};
    ev_view view = {.reads = reads, .read_count = book->without_state ? 0u : 2u, .tail = scene->tail,
                    .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = RESERVATIONS_CALL_ASKED, .seq = 1, .time_us = 1};
    bool without_state = book->without_state;
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    book->without_state = without_state;
    book->scratch_bytes = scene->scratch_bytes;
    reservations_ask_module.handlers[0].handle(&view, &head, payload, &out);
}
