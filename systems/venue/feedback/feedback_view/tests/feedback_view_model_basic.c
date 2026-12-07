#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_model.h"

enum { MODEL_OFFSET = 7200, MODEL_DAY = 86400 };

static const char *const feature_names[] = {"unknown", "idea", "accepted", "planned", "in_progress",
                                            "implemented", "declined", "duplicate", "withdrawn"};
static const char *const bug_names[] = {"unknown", "reported", "confirmed", "planned", "in_progress",
                                        "fixed", "declined", "duplicate", "withdrawn"};

void feedback_view_model_put(model_text *out, const char *bytes, size_t length) {
    if (out->length + length >= MODEL_CAP) {
        out->overflow = true;
        return;
    }
    if (length > 0) memcpy(out->bytes + out->length, bytes, length);
    out->length += length;
}

void model_put_text(model_text *out, const char *text) {
    feedback_view_model_put(out, text, strlen(text));
}

void feedback_view_model_put_number(model_text *out, uint64_t value) {
    char digits[24];
    size_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0u);
    while (count > 0u) feedback_view_model_put(out, &digits[--count], 1);
}

void model_put_counted(model_text *out, uint64_t count, const char *one, const char *many) {
    feedback_view_model_put_number(out, count);
    model_put_text(out, " ");
    model_put_text(out, count == 1 ? one : many);
}

void model_put_id(model_text *out, uint32_t request) {
    model_put_text(out, "R-");
    feedback_view_model_put_number(out, request);
}

static int64_t clamp_time(int64_t utc) {
    if (utc < 0) return 0;
    return utc > 7258107599 ? 7258107599 : utc;
}

void feedback_view_model_put_date(model_text *out, int64_t utc) {
    char text[16];
    int64_t moment = clamp_time(utc);
    size_t length = eutime_day_to_text(eutime_local_day(moment, MODEL_OFFSET), text, sizeof text);
    feedback_view_model_put(out, text, length);
}

void feedback_view_model_put_time(model_text *out, int64_t utc) {
    int64_t moment = clamp_time(utc);
    int64_t second = (moment + eutime_offset_s(moment, MODEL_OFFSET)) % MODEL_DAY;
    char text[8] = {' ', (char)('0' + second / 3600 / 10), (char)('0' + second / 3600 % 10), ':',
                    (char)('0' + second % 3600 / 60 / 10), (char)('0' + second % 3600 / 60 % 10), 0, 0};
    feedback_view_model_put_date(out, utc);
    feedback_view_model_put(out, text, 6);
}

static const char *name_of(const model_case *current, uint32_t person, size_t *length) {
    uint32_t known = current->people->n_people < PEOPLE_CAP ? current->people->n_people : PEOPLE_CAP;
    const char *name = NULL;
    *length = 0;
    if (person < 1 || person > known) return NULL;
    name = current->people->person[person - 1u].name;
    while (*length < PEOPLE_NAME_MAX && name[*length] != '\0') (*length)++;
    return name;
}

void model_put_name(const model_case *current, model_text *out, uint32_t person) {
    size_t length;
    const char *name = name_of(current, person, &length);
    if (name != NULL && length > 0) {
        feedback_view_model_put(out, name, length);
        return;
    }
    model_put_text(out, "person ");
    feedback_view_model_put_number(out, person);
}

size_t model_name_bytes(const model_case *current, uint32_t person) {
    size_t length;
    size_t digits = 1;
    const char *name = name_of(current, person, &length);
    if (name != NULL && length > 0) return length;
    for (uint32_t rest = person; rest >= 10u; rest /= 10u) digits++;
    return strlen("person ") + digits;
}

const char *model_status_name(uint8_t kind, uint8_t status) {
    if (status > FEEDBACK_STATUS_WITHDRAWN) status = 0;
    return kind == FEEDBACK_KIND_BUG ? bug_names[status] : feature_names[status];
}

void model_put_status(model_text *out, const requests_entry *entry) {
    model_put_text(out, model_status_name(entry->kind, entry->status));
    if (entry->status != FEEDBACK_STATUS_DUPLICATE || entry->duplicate_of == 0) return;
    model_put_text(out, " of ");
    model_put_id(out, entry->duplicate_of);
}

const requests_entry *feedback_view_model_find(const model_case *current, uint32_t request) {
    uint32_t known = current->book->n_requests < FEEDBACK_CAP ? current->book->n_requests : FEEDBACK_CAP;
    if (request == 0 || request > known) return NULL;
    return &current->book->request[request - 1u];
}

bool model_title_whole(const requests_entry *entry) {
    return entry->title_len > 0 && entry->title_len <= FEEDBACK_TITLE_MAX && (entry->missing & FEEDBACK_MISSING_TITLE) == 0;
}

bool model_body_whole(const requests_book *book, const requests_entry *entry) {
    uint64_t end = (uint64_t)entry->body_at + entry->body_len;
    if ((entry->missing & FEEDBACK_MISSING_BODY) != 0) return false;
    return entry->body_len == 0 || (entry->body_len <= FEEDBACK_BODY_MAX && end <= book->body_used);
}

void model_put_indented(model_text *out, const char *bytes, size_t length) {
    for (size_t place = 0; place < length; place++) {
        feedback_view_model_put(out, bytes + place, 1);
        if (bytes[place] == '\n') model_put_text(out, "  ");
    }
}

size_t model_indented_bytes(const char *bytes, size_t length) {
    size_t total = length;
    for (size_t place = 0; place < length; place++) {
        if (bytes[place] == '\n') total += 2;
    }
    return total;
}
