#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_bench.h"

#include <string.h>

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 262144, SENT_BYTES = CALL_REQUEST_BYTES + ASK_BENCH_TAIL_MAX + 16 };

enum { EXPECTED_BYTES = CALENDAR_ANSWERED_BYTES + CALENDAR_ANSWERED_TEXT_MAX + 16 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(calendar_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static _Alignas(16) unsigned char direct_scratch_area[sizeof(calendar_ask_scratch)];
static venue_calendar_state calendar_state;
static venue_calendar_calendar empty_calendar;
static evtest_kit kit;

static const ev_instance shared[] = {
    {.module = &venue_calendar_module, .state = &calendar_state, .state_bytes = sizeof calendar_state},
};

static const ev_instance instances[] = {
    {.module = &calendar_ask_module},
};

static const ev_subsystem subsystem = {.name = "calendar", .catalog = &calendar_catalog, .instances = instances,
                                       .instance_count = 1};

static const char internal_failure[] = "the calendar is not available";

bool calendar_ask_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "calendar.ask", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool calendar_ask_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = calendar_ask_bench_open();
        return opened;
    }
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return evtest_kit_preset(&kit, "venue.calendar", &empty_calendar, sizeof empty_calendar) == EVTEST_OK;
}

evtest_kit *calendar_ask_bench_kit(void) {
    return &kit;
}

const venue_calendar_calendar *ask_bench_calendar(void) {
    return &calendar_state.calendar;
}

evtest_rc ask_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = 900, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

call_request calendar_ask_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 1}, .args_bytes = args_bytes};
    return call;
}

evtest_rc calendar_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = CALENDAR_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = 1000, .stored = stored};
    if (tail_bytes > ASK_BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc calendar_ask_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = calendar_ask_bench_call(tool, length);
    return calendar_ask_bench_send(&call, arguments, length, false);
}

uint32_t calendar_ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t calendar_ask_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

bool calendar_ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *bytes = head.len;
    return true;
}

bool calendar_ask_bench_answered_is(uint16_t tool, const char *arguments, const calendar_answered *answered, const char *text) {
    calendar_answered fixed = *answered;
    uint32_t length = (uint32_t)strlen(text);
    evtest_expect want = {.kind = CALENDAR_ANSWERED, .len = CALENDAR_ANSWERED_BYTES + length, .payload = expected};
    if (calendar_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    fixed.call = calendar_ask_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)length;
    memset(expected, 0, sizeof expected);
    memcpy(expected, &fixed, sizeof fixed);
    memcpy(expected + sizeof fixed, text, length);
    return evtest_only_output(&kit.bench, &want);
}

bool calendar_ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_BAD_ARGUMENTS};
    return calendar_ask_bench_answered_is(tool, arguments, &answered, text);
}

bool ask_bench_broken(uint16_t tool, const char *arguments) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_BROKEN};
    return calendar_ask_bench_answered_is(tool, arguments, &answered, internal_failure);
}

bool calendar_ask_bench_read_is(uint16_t tool, const char *arguments, const calendar_answered *answered) {
    return calendar_ask_bench_answered_is(tool, arguments, answered, "");
}

bool ask_bench_found_range(const char *arguments, int32_t first_night, int32_t last_night) {
    calendar_answered answered = {.outcome = CALENDAR_OUTCOME_FOUND_RANGE, .first_night = first_night,
                                  .last_night = last_night};
    return calendar_ask_bench_read_is(CALENDAR_ASK_FIND, arguments, &answered);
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

void calendar_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book) {
    const ev_view_read reads[1] = {
        {.state = scene->calendar == NULL ? &empty_calendar : scene->calendar, .bytes = sizeof empty_calendar}};
    ev_view view = {.reads = reads, .read_count = book->without_state ? 0u : 1u, .tail = scene->tail,
                    .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = CALENDAR_CALL_ASKED, .seq = 1, .time_us = 1};
    bool without_state = book->without_state;
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    book->without_state = without_state;
    book->scratch_bytes = scene->scratch_bytes;
    calendar_ask_module.handlers[0].handle(&view, &head, payload, &out);
}
