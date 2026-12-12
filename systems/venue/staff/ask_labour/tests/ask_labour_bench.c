#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"
#include "systems/venue/staff/shifts/tests/shifts_calendar.h"

#include <string.h>

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 1048576, SENT_BYTES = CALL_REQUEST_BYTES + BENCH_TAIL_MAX };

static shifts_calendar_foreign calendar_foreign;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(ask_labour_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char expected[BENCH_EXPECTED_MAX];
static _Alignas(16) unsigned char direct_scratch_area[sizeof(ask_labour_scratch)];
static shifts_state roster_state;
static contracts_state contracts_instance_state;
static venue_calendar_state calendar_state;
static venue_people_state people_state;
static contracts_book empty_book;
static shifts_roster empty_roster;
static venue_calendar_calendar empty_calendar;
static venue_people_people empty_people;
static evtest_kit kit;
static int64_t now_us;
static uint32_t caller = BENCH_ANA;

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
    {.module = &contracts_module, .state = &contracts_instance_state, .state_bytes = sizeof contracts_instance_state},
    {.module = &ask_labour_module},
};

static const ev_subsystem subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = instances,
                                       .instance_count = 3};

static const char internal_failure[] = "the labour tools are not available.";

bool labour_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "staff.ask_labour", .area = area, .area_bytes = sizeof area,
                            .scratch = scratch, .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    memset(labour_bench_calendar_image(), 0, sizeof(venue_calendar_calendar));
    memset(labour_bench_people_image(), 0, sizeof(venue_people_people));
    memset(&roster_state, 0, sizeof roster_state);
    memset(&contracts_instance_state, 0, sizeof contracts_instance_state);
    memset(&calendar_state, 0, sizeof calendar_state);
    memset(&people_state, 0, sizeof people_state);
    caller = BENCH_ANA;
    if (!shifts_calendar_foreign_open(&calendar_foreign, NULL)) return false;
    config.foreign = &calendar_foreign.catalog;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *labour_bench_kit(void) {
    return &kit;
}

void ask_labour_bench_set_now(const char *date, int32_t hour) {
    now_us = ask_labour_bench_at(date, hour, 0) * 1000000;
}

void bench_set_time_us(int64_t time_us) {
    now_us = time_us;
}

int64_t ask_labour_bench_now_us(void) {
    return now_us;
}

void bench_set_caller(uint32_t person) {
    caller = person;
}

const contracts_book *bench_book_state(void) {
    return &contracts_instance_state.book;
}

shifts_reader ask_labour_bench_reader(void) {
    shifts_reader reader = {.roster = &roster_state.roster, .calendar = &calendar_state.calendar};
    return reader;
}

call_request labour_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = 0x1122334455667788u, .person = caller, .tool = tool,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 4}, .args_bytes = args_bytes};
    return call;
}

evtest_rc labour_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event event = {.kind = STAFF_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent,
                          .time_us = now_us, .stored = stored};
    if (tail_bytes > BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc labour_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = labour_bench_call(tool, length);
    return labour_bench_send(&call, arguments, length, false);
}

uint32_t labour_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool labour_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *kind = head.kind;
    *bytes = head.len;
    return true;
}

typedef struct bench_piece {
    const void *bytes;
    uint32_t count;
} bench_piece;

static bool only(uint16_t kind, bench_piece fixed, bench_piece tail) {
    evtest_expect want = {.kind = kind, .len = fixed.count + tail.count, .payload = expected};
    if (fixed.count + tail.count > sizeof expected) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, fixed.bytes, fixed.count);
    if (tail.count > 0u) memcpy(expected + fixed.count, tail.bytes, tail.count);
    return evtest_only_output(&kit.bench, &want);
}

static bool answered(uint16_t tool, const char *arguments, uint8_t outcome, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    call_request call = labour_bench_call(tool, (uint32_t)strlen(arguments));
    if (labour_bench_ask(tool, arguments) != EVTEST_OK) return false;
    if (tool == STAFF_TOOL_GET_LABOUR_REPORT || tool == STAFF_TOOL_GET_STAFF_COVERAGE) {
        staff_answered_report report = {.call = call, .outcome = outcome, .text_bytes = (uint16_t)length};
        return only(STAFF_ANSWERED_REPORT, (bench_piece){&report, (uint32_t)sizeof report}, (bench_piece){text, length});
    }
    staff_answered_records records = {.call = call, .outcome = outcome, .text_bytes = (uint16_t)length};
    return only(STAFF_ANSWERED_RECORDS, (bench_piece){&records, (uint32_t)sizeof records}, (bench_piece){text, length});
}

bool labour_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    return answered(tool, arguments, STAFF_OUTCOME_BAD_ARGUMENTS, text);
}

bool labour_bench_broken(uint16_t tool, const char *arguments) {
    return answered(tool, arguments, STAFF_OUTCOME_REFUSED, internal_failure);
}

bool bench_overlap(const char *arguments, uint32_t person, uint16_t other, const char *first_shared) {
    staff_answered_records answer = {.outcome = STAFF_OUTCOME_REFUSED, .reason = STAFF_CONTRACT_REASON_OVERLAP,
                                     .person = person, .shifts = other, .month_day = ask_labour_bench_day(first_shared)};
    return ask_labour_bench_records(STAFF_TOOL_SET_CONTRACT, arguments, &answer);
}

bool ask_labour_bench_records(uint16_t tool, const char *arguments, const staff_answered_records *answer) {
    staff_answered_records fixed = *answer;
    fixed.call = labour_bench_call(tool, (uint32_t)strlen(arguments));
    if (labour_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return only(STAFF_ANSWERED_RECORDS, (bench_piece){&fixed, (uint32_t)sizeof fixed}, (bench_piece){NULL, 0});
}

bool bench_report(uint16_t tool, const char *arguments, const staff_answered_report *answer) {
    staff_answered_report fixed = *answer;
    fixed.call = labour_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.outcome = STAFF_OUTCOME_READ;
    if (labour_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return only(STAFF_ANSWERED_REPORT, (bench_piece){&fixed, (uint32_t)sizeof fixed}, (bench_piece){NULL, 0});
}

bool labour_bench_put_is(const char *arguments, const staff_contract *contract) {
    staff_put_contract put = {.call = labour_bench_call(STAFF_TOOL_SET_CONTRACT, (uint32_t)strlen(arguments)),
                              .contract = contract->contract, .kind = contract->kind,
                              .reference_months = contract->reference_months, .person = contract->person,
                              .start_day = contract->start_day, .end_day = contract->end_day,
                              .daily_minutes = contract->daily_minutes, .break_minutes = contract->break_minutes,
                              .flags = contract->flags, .register_day = contract->register_day,
                              .medical_day = contract->medical_day, .period_start_day = contract->period_start_day,
                              .position = contract->position};
    if (labour_bench_ask(STAFF_TOOL_SET_CONTRACT, arguments) != EVTEST_OK) return false;
    return only(STAFF_CONTRACTS_PUT, (bench_piece){&put, (uint32_t)sizeof put}, (bench_piece){NULL, 0});
}

bool bench_role_is(const char *arguments, uint8_t position, uint8_t role) {
    staff_put_role put = {.call = labour_bench_call(STAFF_TOOL_SET_ROLE, (uint32_t)strlen(arguments)), .position = position,
                          .role = role};
    if (labour_bench_ask(STAFF_TOOL_SET_ROLE, arguments) != EVTEST_OK) return false;
    return only(STAFF_CONTRACTS_PUT_ROLE, (bench_piece){&put, (uint32_t)sizeof put}, (bench_piece){NULL, 0});
}

bool bench_approve_is(const char *arguments, const staff_approve *request, const staff_schedule_row *rows) {
    staff_approve fixed = *request;
    fixed.call = labour_bench_call(STAFF_TOOL_APPROVE_SCHEDULE, (uint32_t)strlen(arguments));
    if (labour_bench_ask(STAFF_TOOL_APPROVE_SCHEDULE, arguments) != EVTEST_OK) return false;
    return only(STAFF_CONTRACTS_APPROVE, (bench_piece){&fixed, (uint32_t)sizeof fixed},
                (bench_piece){rows, request->row_count * (uint32_t)sizeof rows[0]});
}

bool labour_bench_silent(uint16_t tool, const char *arguments) {
    return labour_bench_ask(tool, arguments) == EVTEST_OK && labour_bench_outputs() == 0u;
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

static void direct_reads(const bench_scene_state *scene, ev_view_read reads[4]) {
    reads[0] = (ev_view_read){.state = scene->book == NULL ? &empty_book : scene->book, .bytes = sizeof empty_book};
    reads[1] = (ev_view_read){.state = scene->roster == NULL ? &empty_roster : scene->roster,
                              .bytes = sizeof empty_roster};
    reads[2] = (ev_view_read){.state = scene->calendar == NULL ? &empty_calendar : scene->calendar,
                              .bytes = sizeof empty_calendar};
    reads[3] = (ev_view_read){.state = scene->people == NULL ? &empty_people : scene->people,
                              .bytes = sizeof empty_people};
}

void labour_bench_direct(const bench_scene_state *scene, const call_request *call, bench_book *book) {
    ev_view_read reads[4];
    ev_view view = {.reads = reads, .read_count = book->without_state ? 0u : 4u, .tail = scene->tail,
                    .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = STAFF_CALL_ASKED, .seq = 1, .time_us = scene->time_us};
    bool without_state = book->without_state;
    direct_reads(scene, reads);
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    book->without_state = without_state;
    book->scratch_bytes = scene->scratch_bytes;
    ask_labour_module.handlers[0].handle(&view, &head, payload, &out);
}
