#include "systems/venue/staff/ask_shifts/tests/ask_shifts_bench.h"
#include "systems/venue/staff/shifts/tests/shifts_calendar.h"

#include <string.h>

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 1048576, SENT_BYTES = CALL_REQUEST_BYTES + BENCH_TAIL_MAX };

enum { EXPECTED_BYTES = STAFF_ANSWERED_SHIFTS_BYTES + STAFF_ANSWERED_TEXT_MAX + 16 };

static shifts_calendar_foreign calendar_foreign;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(ask_shifts_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[EXPECTED_BYTES];
static _Alignas(16) unsigned char direct_scratch_area[sizeof(ask_shifts_scratch)];
static shifts_state roster_state;
static venue_calendar_state calendar_state;
static venue_people_state people_state;
static shifts_roster empty_roster;
static venue_calendar_calendar empty_calendar;
static venue_people_people empty_people;
static evtest_kit kit;

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_module calendar_stand_in = {.name = "venue.calendar", .selectors = calendar_selectors,
                                            .selector_count = 1, .state_bytes = sizeof(venue_calendar_state)};

static const ev_selector people_selectors[] = {
    {.name = "venue.people", .offset = 0, .bytes = sizeof(venue_people_people)},
};

static const ev_module people_stand_in = {.name = "venue.people", .selectors = people_selectors,
                                          .selector_count = 1, .state_bytes = sizeof(venue_people_state)};

static const ev_instance shared[] = {
    {.module = &calendar_stand_in, .state = &calendar_state, .state_bytes = sizeof calendar_state},
    {.module = &people_stand_in, .state = &people_state, .state_bytes = sizeof people_state},
};

static const ev_instance instances[] = {
    {.module = &shifts_module, .state = &roster_state, .state_bytes = sizeof roster_state},
    {.module = &ask_shifts_module},
};

static const ev_subsystem subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = instances,
                                       .instance_count = 2};

static const char internal_failure[] = "the staff data is not available";

bool ask_shifts_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "staff.ask_shifts", .area = area, .area_bytes = sizeof area,
                            .scratch = scratch, .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    memset(bench_calendar_image(), 0, sizeof(venue_calendar_calendar));
    memset(bench_people_image(), 0, sizeof(venue_people_people));
    if (!shifts_calendar_foreign_open(&calendar_foreign, NULL)) return false;
    config.foreign = &calendar_foreign.catalog;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *ask_shifts_bench_kit(void) {
    return &kit;
}

call_request ask_shifts_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = BENCH_PERSON, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 4}, .args_bytes = args_bytes};
    return call;
}

evtest_rc ask_shifts_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = STAFF_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = 1000, .stored = stored};
    if (tail_bytes > BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc ask_shifts_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = ask_shifts_bench_call(tool, length);
    return ask_shifts_bench_send(&call, arguments, length, false);
}

uint32_t ask_shifts_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool ask_shifts_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *kind = head.kind;
    *bytes = head.len;
    return true;
}

static uint32_t text_without_newline(const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    if (length > 0u && text[length - 1u] == '\n') length--;
    return length;
}

bool ask_shifts_bench_answered(uint16_t tool, const char *arguments, const staff_answered_shifts *answered, const char *text) {
    staff_answered_shifts fixed = *answered;
    uint32_t length = text_without_newline(text);
    evtest_expect want = {.kind = STAFF_ANSWERED_SHIFTS, .len = STAFF_ANSWERED_SHIFTS_BYTES + length,
                          .payload = expected};
    if (length > STAFF_ANSWERED_TEXT_MAX || ask_shifts_bench_ask(tool, arguments) != EVTEST_OK) return false;
    fixed.call = ask_shifts_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.text_bytes = (uint16_t)length;
    memset(expected, 0, sizeof expected);
    memcpy(expected, &fixed, sizeof fixed);
    memcpy(expected + sizeof fixed, text, length);
    return evtest_only_output(&kit.bench, &want);
}

bool bench_refused(uint16_t tool, const char *arguments, const char *text) {
    staff_answered_shifts answered = {.outcome = STAFF_OUTCOME_BAD_ARGUMENTS};
    return ask_shifts_bench_answered(tool, arguments, &answered, text);
}

bool ask_shifts_bench_broken(uint16_t tool, const char *arguments) {
    staff_answered_shifts answered = {.outcome = STAFF_OUTCOME_REFUSED};
    return ask_shifts_bench_answered(tool, arguments, &answered, internal_failure);
}

bool ask_shifts_bench_read(uint16_t tool, const char *arguments, const staff_answered_shifts *answered) {
    staff_answered_shifts fixed = *answered;
    fixed.outcome = STAFF_OUTCOME_READ;
    return ask_shifts_bench_answered(tool, arguments, &fixed, "");
}

bool ask_shifts_bench_requested(uint16_t tool, const char *arguments, const bench_request *request) {
    call_request call = ask_shifts_bench_call(tool, (uint32_t)strlen(arguments));
    evtest_expect want = {.kind = request->kind, .len = request->fixed_bytes + request->tail_bytes,
                          .payload = expected};
    if (request->fixed_bytes + request->tail_bytes > sizeof expected) return false;
    if (ask_shifts_bench_ask(tool, arguments) != EVTEST_OK) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, request->fixed, request->fixed_bytes);
    memcpy(expected, &call, sizeof call);
    if (request->tail_bytes > 0u) memcpy(expected + request->fixed_bytes, request->tail, request->tail_bytes);
    return evtest_only_output(&kit.bench, &want);
}

bool ask_shifts_bench_silent(uint16_t tool, const char *arguments) {
    return ask_shifts_bench_ask(tool, arguments) == EVTEST_OK && ask_shifts_bench_outputs() == 0u;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    bench_book *book = out->host;
    book->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    const bench_book *book = out->host;
    *bytes = book->scratch_bytes;
    if (book->scratch_bytes == 0u) return NULL;
    return direct_scratch_area;
}

static void direct_reads(const bench_scene_state *scene, ev_view_read reads[3]) {
    reads[0] = (ev_view_read){.state = scene->roster == NULL ? &empty_roster : scene->roster,
                              .bytes = sizeof empty_roster};
    reads[1] = (ev_view_read){.state = scene->calendar == NULL ? &empty_calendar : scene->calendar,
                              .bytes = sizeof empty_calendar};
    reads[2] = (ev_view_read){.state = scene->people == NULL ? &empty_people : scene->people,
                              .bytes = sizeof empty_people};
}

void bench_direct(const bench_scene_state *scene, const call_request *call, bench_book *book) {
    ev_view_read reads[3];
    ev_view view = {.reads = reads, .read_count = book->without_state ? 0u : 3u, .tail = scene->tail,
                    .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = STAFF_CALL_ASKED, .seq = 1, .time_us = 1};
    bool without_state = book->without_state;
    direct_reads(scene, reads);
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    book->without_state = without_state;
    book->scratch_bytes = scene->scratch_bytes;
    ask_shifts_module.handlers[0].handle(&view, &head, payload, &out);
}

staff_put_shift ask_shifts_bench_put(uint16_t tool, const char *event, uint8_t position, uint8_t slot) {
    staff_put_shift put;
    memset(&put, 0, sizeof put);
    put.call = ask_shifts_bench_call(tool, 0);
    (void)bench_uuid(event, put.event);
    put.position = position;
    put.slot = slot;
    return put;
}

staff_shift_key ask_shifts_bench_key(uint16_t tool, const char *event, uint8_t position, uint8_t slot) {
    staff_shift_key key;
    memset(&key, 0, sizeof key);
    key.call = ask_shifts_bench_call(tool, 0);
    (void)bench_uuid(event, key.event);
    key.position = position;
    key.slot = slot;
    return key;
}

bool bench_put_is(uint16_t tool, const char *arguments, const staff_put_shift *put, const char *note) {
    staff_put_shift fixed = *put;
    uint16_t kind = tool == STAFF_TOOL_ADD_SHIFT ? STAFF_SHIFTS_ADD : STAFF_SHIFTS_ASSIGN;
    uint32_t note_bytes = note == NULL ? 0u : (uint32_t)strlen(note);
    bench_request request = {kind, &fixed, sizeof fixed, note, note_bytes};
    fixed.note_given = note == NULL ? 0u : 1u;
    fixed.note_bytes = (uint16_t)note_bytes;
    return ask_shifts_bench_requested(tool, arguments, &request);
}

bool bench_key_is(uint16_t tool, const char *arguments, const staff_shift_key *key) {
    uint16_t kind = tool == STAFF_TOOL_REMOVE_SHIFT ? STAFF_SHIFTS_REMOVE : STAFF_SHIFTS_UNASSIGN;
    bench_request request = {kind, key, sizeof *key, NULL, 0};
    return ask_shifts_bench_requested(tool, arguments, &request);
}
