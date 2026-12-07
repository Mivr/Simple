#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

#include <string.h>

enum {
    AREA_BYTES = 1048576,
    STEP_BYTES = 262144,
    JOURNAL_BYTES = 4194304,
    SENT_BYTES = FEEDBACK_ANSWERED_BYTES + FEEDBACK_ANSWERED_TEXT_MAX + 16,
    FOLD_BYTES = 8192,
    SCRAP_BYTES = 16384,
    SCRAPS = 8,
    MICROSECONDS = 1000000
};

static const uint64_t view_conn = 0x1122334455667788u;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static _Alignas(8) unsigned char folded[FOLD_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static char scraps[SCRAPS][SCRAP_BYTES];
static size_t next_scrap;
static requests_state book_state;
static venue_people_state people_shared;
static venue_people_people people_staged;
static int64_t delivery_us;
static bool dirty;
static evtest_kit kit;

static const ev_selector people_selectors[] = {
    {.name = "venue.people", .offset = 0, .bytes = sizeof(venue_people_people)},
};

static const ev_module people_stand_in = {.name = "venue.people", .selectors = people_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(venue_people_state)};

static const ev_instance shared[] = {
    {.module = &people_stand_in, .state = &people_shared, .state_bytes = sizeof people_shared},
};

static const ev_instance instances[] = {
    {.module = &requests_module, .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &feedback_view_module},
};

static const ev_subsystem subsystem = {.name = "feedback", .catalog = &feedback_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {FEEDBACK_OPEN, &feedback_open_entry},
    {FEEDBACK_EDIT, &feedback_edit_entry},
    {FEEDBACK_SET_STATUS, &feedback_set_status_entry},
    {FEEDBACK_COMMENT, &feedback_comment_entry},
};

bool feedback_view_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "feedback.view", .area = area, .area_bytes = sizeof area, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    memset(&people_staged, 0, sizeof people_staged);
    delivery_us = (int64_t)VB_NOW * MICROSECONDS;
    dirty = true;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *view_bench_kit(void) {
    return &kit;
}

void view_bench_now(int64_t seconds) {
    delivery_us = seconds * MICROSECONDS;
}

void view_bench_time_unknown(void) {
    delivery_us = INT64_MIN;
}

const requests_book *feedback_view_bench_book(void) {
    return &book_state.book;
}

const venue_people_people *feedback_view_bench_people(void) {
    return &people_staged;
}

requests_book *view_bench_book_mut(void) {
    return &book_state.book;
}

bool feedback_view_bench_person(uint32_t number, const char *name) {
    venue_people_person *record;
    if (number < 1 || number > PEOPLE_CAP) return false;
    record = &people_staged.person[number - 1u];
    memset(record, 0, sizeof *record);
    record->number = number;
    record->active = 1;
    memcpy(record->name, name, strlen(name));
    if (people_staged.n_people < number) people_staged.n_people = number;
    dirty = true;
    return true;
}

void feedback_view_bench_stored_people_count(uint32_t count) {
    people_staged.n_people = count;
    dirty = true;
}

void view_bench_name_byte(uint32_t number, unsigned value) {
    people_staged.person[number - 1u].name[1] = (char)value;
}

bool view_bench_standard(void) {
    return feedback_view_bench_open() && feedback_view_bench_person(VB_MIRA, "Mira Dobreva") && feedback_view_bench_person(VB_TEO, "Teo Lazarov") &&
           feedback_view_bench_person(VB_DARA, "\xD0\x94\xD0\xB0\xD1\x80\xD0\xB0 \xD0\x9F\xD0\xB5\xD1\x82\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0");
}

static uint32_t span_bytes(const char *text) {
    return text == NULL ? 0u : (uint32_t)strlen(text);
}

typedef struct fold_text {
    const char *first;
    const char *second;
    int64_t when;
} fold_text;

static bool fold_record(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const fold_text *text) {
    uint32_t first = span_bytes(text->first);
    uint32_t second = span_bytes(text->second);
    evtest_event event = {.kind = kind, .len = fixed_bytes + first + second, .payload = folded,
                          .time_us = text->when * MICROSECONDS, .stored = true};
    memset(folded, 0, sizeof folded);
    memcpy(folded, fixed, fixed_bytes);
    if (first > 0) memcpy(folded + fixed_bytes, text->first, first);
    if (second > 0) memcpy(folded + fixed_bytes + first, text->second, second);
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

uint32_t feedback_view_bench_request(const view_bench_new *request) {
    uint32_t number = book_state.book.n_requests + 1u;
    feedback_opened opened = {.request = number, .author = request->author, .kind = request->kind,
                              .missing = request->missing, .title_bytes = (uint16_t)span_bytes(request->title),
                              .body_bytes = (uint16_t)span_bytes(request->body)};
    fold_text text = {request->title, request->body, request->when};
    return fold_record(FEEDBACK_OPENED, &opened, sizeof opened, &text) ? number : 0u;
}

uint32_t view_bench_feature(uint32_t author, int64_t when, const char *title) {
    view_bench_new request = {.author = author, .kind = FEEDBACK_KIND_FEATURE, .when = when, .title = title};
    return feedback_view_bench_request(&request);
}

uint32_t view_bench_bug(uint32_t author, int64_t when, const char *title) {
    view_bench_new request = {.author = author, .kind = FEEDBACK_KIND_BUG, .when = when, .title = title};
    return feedback_view_bench_request(&request);
}

static bool comment_record(uint32_t author, uint32_t request, uint8_t missing, const fold_text *text) {
    feedback_commented commented = {.comment = book_state.book.n_comments + 1u, .request = request, .author = author,
                                    .text_bytes = (uint16_t)span_bytes(text->first), .missing = missing};
    return fold_record(FEEDBACK_COMMENTED, &commented, sizeof commented, text);
}

bool view_bench_comment(uint32_t author, uint32_t request, int64_t when, const char *text) {
    fold_text folded_text = {text, NULL, when};
    return comment_record(author, request, 0, &folded_text);
}

bool view_bench_partial_comment(uint32_t author, uint32_t request, int64_t when, const char *text) {
    fold_text folded_text = {text, NULL, when};
    return comment_record(author, request, 1, &folded_text);
}

bool view_bench_move_to(const view_bench_move *change) {
    const requests_entry *entry = requests_get(&book_state.book, change->request);
    feedback_status_set record = {.request = change->request, .changer = change->person,
                                  .duplicate_of = change->duplicate_of, .note_bytes = (uint16_t)span_bytes(change->note),
                                  .status = change->status, .from_status = entry == NULL ? 1u : entry->status};
    fold_text text = {change->note, NULL, change->when};
    return fold_record(FEEDBACK_STATUS_SET, &record, sizeof record, &text);
}

bool view_bench_edit_to(const view_bench_edit *change) {
    feedback_edited record = {.request = change->request, .editor = change->person, .edits = change->edits, .missing = change->missing,
                              .title_bytes = (uint16_t)span_bytes(change->title),
                              .body_bytes = (uint16_t)span_bytes(change->body)};
    fold_text text = {change->title, change->body, change->when};
    return fold_record(FEEDBACK_EDITED, &record, sizeof record, &text);
}

bool view_bench_standard_pair(void) {
    return view_bench_standard() && view_bench_feature(VB_MIRA, VB_NOW - 2 * VB_DAY, "Export sales by weekday") == 1 &&
           view_bench_bug(VB_TEO, VB_NOW - 2 * VB_DAY, "Lights stay on") == 2;
}

feedback_answered feedback_view_bench_answered(uint16_t tool, uint8_t outcome, uint32_t request) {
    feedback_answered answered = {.call = {.ticket = {.conn = view_conn, .person = VB_MIRA, .tool = tool,
                                                      .caller = CALL_CALLER_PERSON},
                                           .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 5}},
                                  .request = request, .outcome = outcome};
    return answered;
}

feedback_answered feedback_view_bench_refused(uint16_t tool, uint8_t reason, uint32_t request) {
    feedback_answered answered = feedback_view_bench_answered(tool, FEEDBACK_OUTCOME_REFUSED, request);
    answered.reason = reason;
    return answered;
}

feedback_answered view_bench_list(uint8_t word, uint8_t kind, uint32_t position) {
    feedback_answered answered = feedback_view_bench_answered(FEEDBACK_TOOL_LIST_REQUESTS, FEEDBACK_OUTCOME_READ, 0);
    answered.word = word;
    answered.kind = kind;
    answered.position = position;
    return answered;
}

feedback_answered view_bench_get(uint32_t request, uint32_t position) {
    feedback_answered answered = feedback_view_bench_answered(FEEDBACK_TOOL_GET_REQUEST, FEEDBACK_OUTCOME_READ, request);
    answered.position = position;
    return answered;
}

static bool publish(void) {
    if (!dirty) return true;
    dirty = false;
    return evtest_kit_preset(&kit, "venue.people", &people_staged, sizeof people_staged) == EVTEST_OK;
}

evtest_rc feedback_view_bench_deliver(const feedback_answered *answered, const char *tail, bool stored) {
    uint32_t length = (uint32_t)strlen(tail);
    feedback_answered fixed = *answered;
    evtest_event event = {.kind = FEEDBACK_ANSWERED, .len = FEEDBACK_ANSWERED_BYTES + length, .payload = sent,
                          .time_us = delivery_us, .stored = stored};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    memcpy(sent + sizeof fixed, tail, length);
    if (!publish()) return EVTEST_MEMORY;
    return evtest_kit_deliver(&kit, &event);
}

static bool render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != view_conn || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool feedback_view_bench_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != FEEDBACK_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

static bool reply_matches(const view_bench_reply *reply) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(reply->text);
    if (!feedback_view_bench_rendered(&shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

bool feedback_view_bench_reply_is(const feedback_answered *answered, const char *tail, const view_bench_reply *reply) {
    return feedback_view_bench_deliver(answered, tail, false) == EVTEST_OK && reply_matches(reply);
}

bool view_bench_says(const feedback_answered *answered, const char *text) {
    view_bench_reply reply = {.is_error = false, .text = text};
    return feedback_view_bench_reply_is(answered, "", &reply);
}

bool view_bench_fails(const feedback_answered *answered, const char *text) {
    view_bench_reply reply = {.is_error = true, .text = text};
    return feedback_view_bench_reply_is(answered, "", &reply);
}

bool feedback_view_bench_shows(const feedback_answered *answered, bool *is_error) {
    core_str_t text;
    return feedback_view_bench_deliver(answered, "", false) == EVTEST_OK && feedback_view_bench_rendered(&text, is_error);
}

bool view_bench_show(const feedback_answered *answered) {
    bool is_error = false;
    return feedback_view_bench_shows(answered, &is_error);
}

const char *feedback_view_bench_text(void) {
    return rendered;
}

bool feedback_view_bench_has(const char *part) {
    return strstr(rendered, part) != NULL;
}

bool feedback_view_bench_starts(const char *part) {
    return strncmp(rendered, part, strlen(part)) == 0;
}

static char *take_scrap(void) {
    char *scrap = scraps[next_scrap];
    next_scrap = (next_scrap + 1) % SCRAPS;
    return scrap;
}

const char *view_bench_repeat(const char *unit, size_t times) {
    char *scrap = take_scrap();
    size_t length = strlen(unit);
    size_t used = 0;
    for (size_t place = 0; place < times && used + length < SCRAP_BYTES; place++) {
        memcpy(scrap + used, unit, length);
        used += length;
    }
    scrap[used] = '\0';
    return scrap;
}

const char *view_bench_join(const char *first, const char *second) {
    char *scrap = take_scrap();
    size_t one = strlen(first);
    size_t two = strlen(second);
    if (one + two >= SCRAP_BYTES) two = SCRAP_BYTES - 1 - one;
    memcpy(scrap, first, one);
    memcpy(scrap + one, second, two);
    scrap[one + two] = '\0';
    return scrap;
}

const char *view_bench_id(uint32_t request) {
    char *scrap = take_scrap();
    char digits[12];
    size_t count = 0;
    size_t length = 0;
    do {
        digits[count++] = (char)('0' + request % 10u);
        request /= 10u;
    } while (request > 0u);
    scrap[length++] = 'R';
    scrap[length++] = '-';
    while (count > 0) scrap[length++] = digits[--count];
    scrap[length] = '\0';
    return scrap;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    view_bench_direct_run *run = out->host;
    run->reserves++;
    if (len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void direct_commit(ev_out *out) {
    view_bench_direct_run *run = out->host;
    run->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

bool view_bench_direct_is(const feedback_answered *answered, const char *tail, uint32_t tail_bytes, view_bench_direct_run *run) {
    const ev_view_read reads[2] = {{.state = &book_state.book, .bytes = sizeof(requests_book)},
                                   {.state = &people_staged, .bytes = sizeof people_staged}};
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .reads = reads, .read_count = run->reads};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = run, .scratch = direct_scratch};
    unsigned char payload[FEEDBACK_ANSWERED_BYTES];
    ev_head head = {.len = FEEDBACK_ANSWERED_BYTES + tail_bytes, .kind = FEEDBACK_ANSWERED, .seq = 1,
                    .time_us = delivery_us};
    memcpy(payload, answered, sizeof payload);
    run->reserves = 0;
    run->commits = 0;
    feedback_view_module.handlers[0].handle(&view, &head, payload, &out);
    return run->reserves == 1u && run->commits == 1u;
}

bool view_bench_direct_text(const view_bench_direct_run *run, core_str_t *text, bool *is_error) {
    return render_payload(run->bytes, run->reserved_bytes, text, is_error);
}

bool feedback_view_bench_direct_reply(const view_bench_direct_run *run, const view_bench_reply *reply) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(reply->text);
    if (!render_payload(run->bytes, run->reserved_bytes, &shown, &is_error)) return false;
    if (is_error != reply->is_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

bool view_bench_direct_says(const feedback_answered *answered, const char *text, bool is_error) {
    static view_bench_direct_run run;
    view_bench_reply reply = {.is_error = is_error, .text = text};
    run.reads = 2;
    return view_bench_direct_is(answered, "", 0, &run) && feedback_view_bench_direct_reply(&run, &reply);
}
