#include "systems/venue/people/people_view/tests/people_view_bench.h"

#include <stdio.h>
#include <string.h>

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 65536, SENT_BYTES = PEOPLE_ANSWERED_BYTES + VIEW_BENCH_TEXT_MAX + 16 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static venue_people_state shared_state;
static venue_people_people staged;
static evtest_kit kit;

static const ev_instance shared[] = {
    {.module = &venue_people_module, .state = &shared_state, .state_bytes = sizeof shared_state},
};

static const ev_instance instances[] = {{.module = &people_view_module}};

static const ev_subsystem subsystem = {.name = "people", .catalog = &people_catalog, .instances = instances,
                                       .instance_count = 1};

uint64_t view_bench_conn(void) {
    return 0x1122334455667788u;
}

bool people_view_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "people.view", .area = area, .area_bytes = sizeof area, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    memset(&staged, 0, sizeof staged);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest *people_view_bench_get(void) {
    return &kit.bench;
}

void view_bench_person(uint32_t number, const char *name, const char *email, bool active) {
    venue_people_person *record = &staged.person[number - 1u];
    memset(record, 0, sizeof *record);
    record->number = number;
    record->active = active ? 1u : 0u;
    memcpy(record->name, name, strlen(name));
    memcpy(record->email, email, strlen(email));
    if (staged.n_people < number) staged.n_people = number;
}

void view_bench_people(uint32_t count) {
    char name[16];
    for (uint32_t number = 1; number <= count; number++) {
        (void)snprintf(name, sizeof name, "P%u", (unsigned)number);
        view_bench_person(number, name, "", true);
    }
}

void view_bench_stored_count(uint32_t count) {
    staged.n_people = count;
}

const venue_people_people *view_bench_staged(void) {
    return &staged;
}

evtest_rc view_bench_publish(void) {
    return evtest_kit_preset(&kit, "venue.people", &staged, sizeof staged);
}

bool view_bench_seed_pair(void) {
    if (!people_view_bench_open()) return false;
    view_bench_person(1, "Ana Example", "ana@example.com", true);
    view_bench_person(2, "Old Example", "old@example.com", false);
    return view_bench_publish() == EVTEST_OK;
}

bool view_bench_seed_three(void) {
    if (!people_view_bench_open()) return false;
    view_bench_person(1, "Ana Example", "ana@example.com", true);
    view_bench_person(2, "Old Example", "old@example.com", false);
    view_bench_person(3, "\xD0\x98\xD0\xB2\xD0\xB0\xD0\xBD \xD0\x9F\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x80", "", true);
    return view_bench_publish() == EVTEST_OK;
}

bool view_bench_seed_full(void) {
    if (!people_view_bench_open()) return false;
    view_bench_people(PEOPLE_CAP);
    return view_bench_publish() == EVTEST_OK;
}

people_answered people_view_bench_answered(uint16_t tool, uint8_t outcome, uint32_t person) {
    people_answered answered = {.call = {.ticket = {.conn = view_bench_conn(), .person = 0x01020304u, .tool = tool,
                                                    .caller = CALL_CALLER_PERSON},
                                         .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 2}},
                                .person = person, .outcome = outcome};
    return answered;
}

evtest_rc view_bench_deliver_bytes(const people_answered *answered, const unsigned char *text, uint32_t length) {
    people_answered fixed = *answered;
    evtest_event event = {.kind = PEOPLE_ANSWERED, .len = PEOPLE_ANSWERED_BYTES + length, .payload = sent,
                          .time_us = 1000, .stored = true};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (length > 0) memcpy(sent + sizeof fixed, text, length);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc people_view_bench_deliver(const people_answered *answered, const char *text, bool stored) {
    uint32_t length = (uint32_t)strlen(text);
    people_answered fixed = *answered;
    evtest_event event = {.kind = PEOPLE_ANSWERED, .len = PEOPLE_ANSWERED_BYTES + length, .payload = sent,
                          .time_us = 1000, .stored = stored};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    memcpy(sent + sizeof fixed, text, length);
    return evtest_kit_deliver(&kit, &event);
}

static bool render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != view_bench_conn() || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool view_bench_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != PEOPLE_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

bool view_bench_payload_sized(const unsigned char *payload, uint32_t bytes, const view_bench_reply *reply, core_str_t text) {
    core_str_t shown;
    bool is_error = false;
    if (!render_payload(payload, bytes, &shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != text.len) return false;
    return text.len == 0u || memcmp(shown.ptr, text.ptr, text.len) == 0;
}

bool view_bench_only_reply(const view_bench_reply *reply) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(reply->text);
    if (!view_bench_rendered(&shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

bool view_bench_reply_is(const people_answered *answered, const char *tail, const view_bench_reply *reply) {
    if (people_view_bench_deliver(answered, tail, false) != EVTEST_OK) return false;
    return view_bench_only_reply(reply);
}

bool view_bench_stored_reply_is(const people_answered *answered, const char *tail, const view_bench_reply *reply) {
    if (people_view_bench_deliver(answered, tail, true) != EVTEST_OK) return false;
    return view_bench_only_reply(reply);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    view_bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    view_bench_book *book = out->host;
    book->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

void view_bench_direct(const people_answered *answered, const char *tail, uint32_t tail_bytes, view_bench_book *book) {
    ev_view_read read = {.state = &staged, .bytes = sizeof staged};
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = &read, .read_count = 1};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[PEOPLE_ANSWERED_BYTES];
    ev_head head = {.len = PEOPLE_ANSWERED_BYTES + tail_bytes, .kind = PEOPLE_ANSWERED, .seq = 1, .time_us = 1};
    memcpy(payload, answered, sizeof payload);
    memset(book, 0, sizeof *book);
    people_view_module.handlers[0].handle(&view, &head, payload, &out);
}
