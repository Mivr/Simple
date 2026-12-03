#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/argtext/argtext.h"
#include "systems/venue/feedback/feedback_ask/src/feedback_ask_glue.h"

const args_field feedback_ask_id_field = {.name = "id", .missing = "id is required",
                                          .wrong = "id must be a request id such as R-12", .bad = NULL, .low = 1,
                                          .high = UINT32_MAX};

static const char feedback_ask_unsigned[] = "Refused: you are not signed in as a person; nothing was changed.";

static const feedback_ask_word feedback_ask_words[] = {
    {"open", FEEDBACK_ASK_ANY_STATUS, FEEDBACK_WORD_OPEN},
    {"idea", FEEDBACK_STATUS_NEW, FEEDBACK_WORD_IDEA},
    {"reported", FEEDBACK_STATUS_NEW, FEEDBACK_WORD_REPORTED},
    {"accepted", FEEDBACK_STATUS_ACCEPTED, FEEDBACK_WORD_ACCEPTED},
    {"confirmed", FEEDBACK_STATUS_ACCEPTED, FEEDBACK_WORD_CONFIRMED},
    {"planned", FEEDBACK_STATUS_PLANNED, FEEDBACK_WORD_PLANNED},
    {"in_progress", FEEDBACK_STATUS_IN_PROGRESS, FEEDBACK_WORD_IN_PROGRESS},
    {"implemented", FEEDBACK_STATUS_DONE, FEEDBACK_WORD_IMPLEMENTED},
    {"fixed", FEEDBACK_STATUS_DONE, FEEDBACK_WORD_FIXED},
    {"declined", FEEDBACK_STATUS_DECLINED, FEEDBACK_WORD_DECLINED},
    {"duplicate", FEEDBACK_STATUS_DUPLICATE, FEEDBACK_WORD_DUPLICATE},
    {"withdrawn", FEEDBACK_STATUS_WITHDRAWN, FEEDBACK_WORD_WITHDRAWN},
};

void feedback_ask_put_texts(unsigned char *tail, const feedback_ask_texts *texts) {
    if (texts->first.len > 0u) memcpy(tail, texts->first.ptr, texts->first.len);
    if (texts->second.len > 0u) memcpy(tail + texts->first.len, texts->second.ptr, texts->second.len);
}

uint32_t feedback_ask_texts_bytes(const feedback_ask_texts *texts) {
    return (uint32_t)(texts->first.len + texts->second.len);
}

static void feedback_ask_unknown(args_reader *reader, const char *name, uint32_t request) {
    char storage[FEEDBACK_ASK_BUILT_BYTES];
    core_buf_t text;
    (void)core_buf_init(&text, storage, sizeof storage);
    core_buf_put_str(&text, core_str_from_cstr(name));
    core_buf_put_str(&text, core_str_from_cstr(": there is no request R-"));
    core_buf_put_u64(&text, request);
    args_fail(reader, core_buf_cstr(&text));
}

args_rc feedback_ask_request(const feedback_ask_run *run, const args_field *field, uint32_t *request) {
    uint64_t number = 0;
    args_rc read = argtext_request_id(run->reader, field, &number);
    if (read != ARGS_GIVEN) return read;
    *request = (uint32_t)number;
    if (requests_get(run->book, *request) != NULL) return ARGS_GIVEN;
    feedback_ask_unknown(run->reader, field->name, *request);
    return ARGS_FAILED;
}

void feedback_ask_range(const feedback_ask_run *run, const args_field *bounds, int64_t *value) {
    char storage[FEEDBACK_ASK_BUILT_BYTES];
    core_buf_t text;
    args_field field = *bounds;
    (void)core_buf_init(&text, storage, sizeof storage);
    core_buf_put_str(&text, core_str_from_cstr(bounds->name));
    core_buf_put_str(&text, core_str_from_cstr(" must be an integer from "));
    core_buf_put_u64(&text, (uint64_t)bounds->low);
    core_buf_put_str(&text, core_str_from_cstr(" to "));
    core_buf_put_u64(&text, (uint64_t)bounds->high);
    field.wrong = core_buf_cstr(&text);
    field.bad = NULL;
    (void)args_i64(run->reader, &field, value);
}

void feedback_ask_signed_in(const feedback_ask_run *run) {
    if (run->call->ticket.person == 0u) args_fail(run->reader, feedback_ask_unsigned);
}

static char feedback_ask_folded(char byte) {
    if (byte >= 'A' && byte <= 'Z') return (char)(byte - 'A' + 'a');
    if (byte == ' ' || byte == '-') return '_';
    return byte;
}

static bool feedback_ask_same_word(core_str_t given, const char *word) {
    size_t length = strlen(word);
    if (given.len != length) return false;
    for (size_t index = 0; index < length; index++) {
        if (feedback_ask_folded(given.ptr[index]) != word[index]) return false;
    }
    return true;
}

const feedback_ask_word *feedback_ask_word_of(core_str_t given, bool open_allowed) {
    for (size_t index = 0; index < sizeof feedback_ask_words / sizeof feedback_ask_words[0]; index++) {
        if (!feedback_ask_same_word(given, feedback_ask_words[index].word)) continue;
        if (feedback_ask_words[index].number == FEEDBACK_WORD_OPEN && !open_allowed) return NULL;
        return &feedback_ask_words[index];
    }
    return NULL;
}

bool feedback_ask_kind_of(core_str_t given, uint8_t *kind) {
    if (feedback_ask_same_word(given, "feature")) {
        *kind = FEEDBACK_KIND_FEATURE;
        return true;
    }
    if (!feedback_ask_same_word(given, "bug")) return false;
    *kind = FEEDBACK_KIND_BUG;
    return true;
}
