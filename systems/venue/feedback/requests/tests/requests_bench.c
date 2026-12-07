#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/venue/feedback/requests/tests/requests_bench.h"

enum { AREA_BYTES = 65536, STEP_BYTES = 32768, JOURNAL_BYTES = 8388608, MICROSECONDS = 1000000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[BENCH_SENT_BYTES];
static requests_state instance_state;
static requests_state image;
static evtest_kit kit;
static int64_t step_time_us = (int64_t)BENCH_NOW * MICROSECONDS;

static const ev_instance instances[] = {
    {.module = &requests_module, .state = &instance_state, .state_bytes = sizeof instance_state},
};

static const ev_subsystem subsystem = {.name = "feedback", .catalog = &feedback_catalog, .instances = instances,
                                       .instance_count = 1};

static const ev_kind_ref inputs[] = {
    {FEEDBACK_OPEN, &feedback_open_entry},
    {FEEDBACK_EDIT, &feedback_edit_entry},
    {FEEDBACK_SET_STATUS, &feedback_set_status_entry},
    {FEEDBACK_COMMENT, &feedback_comment_entry},
};

bool requests_bench_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .module = "feedback.requests",
                            .area = area, .area_bytes = sizeof area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    step_time_us = (int64_t)BENCH_NOW * MICROSECONDS;
    memset(&image, 0, sizeof image);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *requests_bench_kit(void) {
    return &kit;
}

const requests_book *requests_bench_book(void) {
    return &instance_state.book;
}

requests_book *bench_image(void) {
    return &image.book;
}

bool bench_preset_image(void) {
    return evtest_kit_preset(&kit, "feedback.book", &image.book, sizeof image.book) == EVTEST_OK;
}

void bench_set_time(int64_t time_us) {
    step_time_us = time_us;
}

int64_t bench_step_time(void) {
    return step_time_us;
}

int64_t bench_seconds(int64_t seconds) {
    return seconds * MICROSECONDS;
}

call_request requests_bench_call(uint32_t person, uint16_t tool) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = person, .tool = tool, .caller = CALL_CALLER_PERSON};
    return call;
}

static uint32_t pack(const bench_message *message) {
    uint32_t total = message->fixed_bytes + message->first.count + message->second.count;
    if (total > sizeof sent) return 0;
    memset(sent, 0, sizeof sent);
    memcpy(sent, message->fixed, message->fixed_bytes);
    if (message->first.count > 0) memcpy(sent + message->fixed_bytes, message->first.bytes, message->first.count);
    if (message->second.count > 0) {
        memcpy(sent + message->fixed_bytes + message->first.count, message->second.bytes, message->second.count);
    }
    return total;
}

evtest_rc requests_bench_step(const bench_message *message) {
    evtest_event event = {.kind = message->kind, .len = pack(message), .payload = sent, .time_us = step_time_us,
                          .stored = true};
    return evtest_kit_step(&kit, &event);
}

evtest_rc requests_bench_deliver(const bench_message *message) {
    evtest_event event = {.kind = message->kind, .len = pack(message), .payload = sent, .time_us = step_time_us,
                          .stored = true};
    return evtest_kit_deliver(&kit, &event);
}

bool requests_bench_fold_stored(const bench_message *message) {
    evtest_event event = {.kind = message->kind, .len = pack(message), .payload = sent, .time_us = step_time_us,
                          .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

static bench_span span_of(const char *text) {
    return (bench_span){text, text == NULL ? 0u : (uint32_t)strlen(text)};
}

evtest_rc bench_open_request(uint32_t person, uint8_t kind, const char *title, const char *body) {
    feedback_open request = {.call = requests_bench_call(person, FEEDBACK_TOOL_REQUEST_FEATURE), .kind = kind,
                             .title_bytes = (uint16_t)span_of(title).count, .body_bytes = (uint16_t)span_of(body).count};
    bench_message message = {FEEDBACK_OPEN, &request, sizeof request, span_of(title), span_of(body)};
    return requests_bench_step(&message);
}

evtest_rc bench_edit_request(const bench_edit *change) {
    feedback_edit edit = {.call = requests_bench_call(change->person, FEEDBACK_TOOL_EDIT_REQUEST), .request = change->request,
                          .edits = change->edits, .title_bytes = (uint16_t)span_of(change->title).count,
                          .body_bytes = (uint16_t)span_of(change->body).count};
    bench_message message = {FEEDBACK_EDIT, &edit, sizeof edit, span_of(change->title), span_of(change->body)};
    return requests_bench_step(&message);
}

evtest_rc bench_status_request(const bench_status *change) {
    feedback_set_status set = {.call = requests_bench_call(change->person, FEEDBACK_TOOL_SET_REQUEST_STATUS),
                               .request = change->request, .duplicate_of = change->duplicate_of,
                               .note_bytes = (uint16_t)span_of(change->note).count, .status = change->status};
    bench_message message = {FEEDBACK_SET_STATUS, &set, sizeof set, span_of(change->note), {NULL, 0}};
    return requests_bench_step(&message);
}

evtest_rc bench_comment_request(uint32_t person, uint32_t request, const char *text) {
    feedback_comment comment = {.call = requests_bench_call(person, FEEDBACK_TOOL_COMMENT_ON_REQUEST), .request = request,
                                .text_bytes = (uint16_t)span_of(text).count};
    bench_message message = {FEEDBACK_COMMENT, &comment, sizeof comment, span_of(text), {NULL, 0}};
    return requests_bench_step(&message);
}

uint32_t bench_seed_request(uint32_t author, uint8_t kind, const char *title, const char *body) {
    uint32_t request = requests_bench_book()->n_requests + 1u;
    feedback_opened opened = {.request = request, .author = author, .kind = kind,
                              .title_bytes = (uint16_t)span_of(title).count, .body_bytes = (uint16_t)span_of(body).count};
    bench_message message = {FEEDBACK_OPENED, &opened, sizeof opened, span_of(title), span_of(body)};
    return requests_bench_fold_stored(&message) ? request : 0u;
}

uint32_t bench_seed_comment(uint32_t request, uint32_t author, const char *text) {
    uint32_t comment = requests_bench_book()->n_comments + 1u;
    feedback_commented commented = {.comment = comment, .request = request, .author = author,
                                    .text_bytes = (uint16_t)span_of(text).count};
    bench_message message = {FEEDBACK_COMMENTED, &commented, sizeof commented, span_of(text), {NULL, 0}};
    return requests_bench_fold_stored(&message) ? comment : 0u;
}

bool bench_seed_status(const bench_status *change) {
    const requests_entry *entry = requests_get(requests_bench_book(), change->request);
    feedback_status_set changed = {.request = change->request, .changer = change->person,
                                   .duplicate_of = change->duplicate_of, .note_bytes = (uint16_t)span_of(change->note).count,
                                   .status = change->status, .from_status = entry == NULL ? 1u : entry->status};
    bench_message message = {FEEDBACK_STATUS_SET, &changed, sizeof changed, span_of(change->note), {NULL, 0}};
    return requests_bench_fold_stored(&message);
}

bool bench_seed_edit(const bench_edit *change) {
    feedback_edited edited = {.request = change->request, .editor = change->person, .edits = change->edits,
                              .title_bytes = (uint16_t)span_of(change->title).count,
                              .body_bytes = (uint16_t)span_of(change->body).count};
    bench_message message = {FEEDBACK_EDITED, &edited, sizeof edited, span_of(change->title), span_of(change->body)};
    return requests_bench_fold_stored(&message);
}

uint32_t requests_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

static const unsigned char *output_of(uint32_t index, ev_head *head) {
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, head, &payload)) return NULL;
    return payload;
}

uint16_t requests_bench_kind(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? BENCH_NO_KIND : head.kind;
}

int64_t requests_bench_time(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? INT64_MIN : head.time_us;
}

const unsigned char *bench_payload(uint32_t index) {
    ev_head head;
    return output_of(index, &head);
}

uint32_t bench_length(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? UINT32_MAX : head.len;
}

bool bench_only_kind(uint16_t kind) {
    return requests_bench_outputs() == 2 && requests_bench_kind(0) == kind && requests_bench_kind(1) == FEEDBACK_ANSWERED;
}

bool bench_answered_as(uint32_t index, uint16_t tool, uint8_t outcome, uint32_t request) {
    feedback_answered answered;
    const unsigned char *payload = bench_payload(index);
    if (payload == NULL || requests_bench_kind(index) != FEEDBACK_ANSWERED || bench_length(index) != sizeof answered) return false;
    memcpy(&answered, payload, sizeof answered);
    return answered.call.ticket.tool == tool && answered.outcome == outcome && answered.request == request;
}

bool bench_changed_as(uint16_t tool, uint32_t request) {
    return bench_answered_as(requests_bench_outputs() - 1u, tool, FEEDBACK_OUTCOME_CHANGED, request);
}

static bool refusal_matches(const feedback_rejected *rejected, const bench_refusal *refusal) {
    if (rejected->reason != refusal->reason || rejected->subject != refusal->subject) return false;
    return rejected->command == refusal->command && rejected->field == refusal->field;
}

bool bench_refused_as(const bench_refusal *refusal) {
    feedback_rejected rejected;
    feedback_answered answered;
    if (requests_bench_outputs() != 2 || requests_bench_kind(0) != FEEDBACK_REJECTED || requests_bench_kind(1) != FEEDBACK_ANSWERED) return false;
    memcpy(&rejected, bench_payload(0), sizeof rejected);
    memcpy(&answered, bench_payload(1), sizeof answered);
    if (!refusal_matches(&rejected, refusal)) return false;
    return answered.outcome == FEEDBACK_OUTCOME_REFUSED && answered.reason == refusal->reason &&
           answered.request == refusal->subject && answered.call.ticket.tool == refusal->tool;
}

bool requests_bench_text_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || memcmp(text.ptr, expected, length) == 0);
}
