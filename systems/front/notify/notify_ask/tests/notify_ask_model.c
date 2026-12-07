#include <stdio.h>
#include <string.h>

#include "systems/front/notify/notify_ask/tests/notify_ask_model.h"

enum { MODEL_NO_UPPER_DAY = 2147483647 };

typedef struct model_writer {
    char *json;
    size_t capacity;
    size_t used;
    bool first;
} model_writer;

typedef struct model_reader {
    char text[MODEL_TEXT_CAP];
    bool failed;
    uint8_t reserved[7];
} model_reader;

static model_reader shared_reader;

static const char *const unknown_keys[] = {NULL, "x", "a\\u0001b"};
static const char *const unknown_shown[] = {NULL, "x", "a?b"};

static void put(model_writer *writer, const char *text) {
    size_t length = strlen(text);
    if (writer->used + length >= writer->capacity) return;
    memcpy(writer->json + writer->used, text, length);
    writer->used += length;
    writer->json[writer->used] = '\0';
}

static void member(model_writer *writer, const char *name, const model_pick *value) {
    if (value->shape == MODEL_ABSENT) return;
    if (!writer->first) put(writer, ",");
    writer->first = false;
    put(writer, "\"");
    put(writer, name);
    put(writer, "\":");
    put(writer, value->json);
}

static const model_pick unknown_value = {"1", NULL, 0, MODEL_GOOD, {0}};

static void members(model_writer *writer, const model_call *call) {
    if (call->reversed_order) {
        member(writer, "note", call->note);
        member(writer, "notification_id", call->notification);
        member(writer, "offset", call->offset);
        member(writer, "to_date", call->until);
        member(writer, "from_date", call->from);
        member(writer, "status", call->status);
        return;
    }
    member(writer, "status", call->status);
    member(writer, "from_date", call->from);
    member(writer, "to_date", call->until);
    member(writer, "offset", call->offset);
    member(writer, "notification_id", call->notification);
    member(writer, "note", call->note);
}

uint32_t notify_ask_model_json(const model_call *call, char *json, size_t capacity) {
    model_writer writer = {json, capacity, 0, true};
    put(&writer, "{");
    if (call->unknown != 0u && call->unknown_first) member(&writer, unknown_keys[call->unknown], &unknown_value);
    members(&writer, call);
    if (call->unknown != 0u && !call->unknown_first) member(&writer, unknown_keys[call->unknown], &unknown_value);
    put(&writer, "}");
    return (uint32_t)writer.used;
}

static void fail(model_reader *reader, const char *text) {
    if (reader->failed) return;
    reader->failed = true;
    snprintf(reader->text, sizeof reader->text, "%s", text);
}

static void list_dates(const model_call *call, model_reader *reader, notify_answered *answered) {
    answered->from_day = call->from->shape == MODEL_GOOD ? (int32_t)call->from->number : 0;
    answered->to_day = call->until->shape == MODEL_GOOD ? (int32_t)call->until->number : MODEL_NO_UPPER_DAY;
    if (call->from->shape == MODEL_WRONG) {
        fail(reader, "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    }
    if (call->until->shape == MODEL_WRONG) {
        fail(reader, "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    }
    if (answered->to_day < answered->from_day) fail(reader, "to_date: must not be before from_date.");
}

static void list_of(const model_call *call, model_reader *reader, notify_answered *answered) {
    answered->outcome = NOTIFY_OUTCOME_READ;
    answered->show = call->status->shape == MODEL_GOOD ? (uint8_t)call->status->number : NOTIFY_SHOW_OPEN;
    if (call->status->shape == MODEL_WRONG) fail(reader, "status: give open, done or all.");
    list_dates(call, reader, answered);
    if (call->offset->shape == MODEL_WRONG) fail(reader, "offset: give a whole number from 0 to 2048.");
    answered->offset = call->offset->shape == MODEL_GOOD ? (uint16_t)call->offset->number : 0u;
}

static void mark_of(const model_call *call, model_reader *reader, uint32_t listed) {
    int64_t number = call->notification->number;
    char unknown[64];
    if (call->notification->shape == MODEL_ABSENT) fail(reader, "notification_id: required.");
    if (call->notification->shape == MODEL_WRONG) fail(reader, "notification_id: give a whole number from 1 to 2048.");
    if (call->notification->shape == MODEL_GOOD && (number > (int64_t)listed || number > NOTIFY_CAP)) {
        snprintf(unknown, sizeof unknown, "notification_id: no notification %lld.", (long long)number);
        fail(reader, unknown);
    }
    if (call->note->shape == MODEL_WRONG) fail(reader, "note: give 1 to 160 bytes of text without line breaks.");
}

static void expect_answered(const notify_answered *answered, const char *text, model_expect *want) {
    notify_answered fixed = *answered;
    size_t length = strlen(text);
    fixed.text_bytes = (uint16_t)length;
    want->kind = NOTIFY_ANSWERED;
    want->bytes = (uint32_t)(sizeof fixed + length);
    memset(want->payload, 0, sizeof want->payload);
    memcpy(want->payload, &fixed, sizeof fixed);
    memcpy(want->payload + sizeof fixed, text, length);
}

static void expect_mark(const model_call *call, const call_request *prefix, model_expect *want) {
    const char *note = call->note->shape == MODEL_GOOD ? call->note->text : "";
    size_t length = strlen(note);
    notify_mark_done request = {.call = *prefix, .notification = (uint32_t)call->notification->number,
                                .note_bytes = (uint16_t)length};
    want->kind = NOTIFY_MARK_DONE;
    want->bytes = (uint32_t)(sizeof request + length);
    memset(want->payload, 0, sizeof want->payload);
    memcpy(want->payload, &request, sizeof request);
    memcpy(want->payload + sizeof request, note, length);
}

void notify_ask_model_expect_of(const model_call *call, const call_request *prefix, uint32_t listed, model_expect *want) {
    notify_answered answered = {.call = *prefix};
    char unknown[64];
    memset(&shared_reader, 0, sizeof shared_reader);
    if (call->unknown != 0u) {
        snprintf(unknown, sizeof unknown, "unknown argument: %s.", unknown_shown[call->unknown]);
        fail(&shared_reader, unknown);
    }
    if (call->tool == MODEL_LIST) list_of(call, &shared_reader, &answered);
    else mark_of(call, &shared_reader, listed);
    if (shared_reader.failed) {
        notify_answered refused = {.call = *prefix, .outcome = NOTIFY_OUTCOME_BAD_ARGUMENTS};
        expect_answered(&refused, shared_reader.text, want);
    } else if (call->tool == MODEL_LIST) {
        expect_answered(&answered, "", want);
    } else {
        expect_mark(call, prefix, want);
    }
}
