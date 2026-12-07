#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/front/notify/notify_view/tests/notify_view_model.h"

enum { MODEL_LAST_DAY = 84005, MODEL_DAY_S = 86400 };

void notify_view_model_put(model_text *out, const char *bytes, size_t length) {
    if (out->length + length >= MODEL_CAP) {
        out->overflow = true;
        return;
    }
    if (length > 0) memcpy(out->bytes + out->length, bytes, length);
    out->length += length;
}

void notify_view_model_put_text(model_text *out, const char *text) {
    notify_view_model_put(out, text, strlen(text));
}

void notify_view_model_put_number(model_text *out, uint64_t value) {
    char digits[24];
    size_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0u);
    while (count > 0u) notify_view_model_put(out, &digits[--count], 1);
}

void notify_view_model_put_counted(model_text *out, uint64_t count, const char *one, const char *many) {
    notify_view_model_put_number(out, count);
    notify_view_model_put_text(out, " ");
    notify_view_model_put_text(out, count == 1 ? one : many);
}

static void put_clamped_day(model_text *out, int64_t day) {
    char text[16];
    int64_t shown = day < 0 ? 0 : day;
    if (shown > MODEL_LAST_DAY) shown = MODEL_LAST_DAY;
    notify_view_model_put(out, text, eutime_day_to_text((int32_t)shown, text, sizeof text));
}

void notify_view_model_put_date(model_text *out, int64_t day) {
    put_clamped_day(out, day);
}

void notify_view_model_put_time(model_text *out, int64_t utc) {
    int64_t moment = utc < 0 ? 0 : utc;
    int32_t day;
    int64_t second;
    char clock[8];
    if (moment > (int64_t)MODEL_LAST_DAY * MODEL_DAY_S) moment = (int64_t)MODEL_LAST_DAY * MODEL_DAY_S;
    day = eutime_local_day(moment, MODEL_OFFSET);
    second = moment + eutime_offset_s(moment, MODEL_OFFSET) - (int64_t)day * MODEL_DAY_S;
    put_clamped_day(out, day);
    clock[0] = ' ';
    clock[1] = (char)('0' + second / 3600 / 10 % 10);
    clock[2] = (char)('0' + second / 3600 % 10);
    clock[3] = ':';
    clock[4] = (char)('0' + second % 3600 / 60 / 10 % 10);
    clock[5] = (char)('0' + second % 3600 / 60 % 10);
    notify_view_model_put(out, clock, 6);
}

void notify_view_model_put_cents(model_text *out, int64_t cents) {
    uint64_t size = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    if (cents < 0) notify_view_model_put_text(out, "-");
    notify_view_model_put_number(out, size / 100u);
    notify_view_model_put_text(out, ".");
    notify_view_model_put_number(out, size % 100u / 10u);
    notify_view_model_put_number(out, size % 10u);
    notify_view_model_put_text(out, " EUR");
}

void notify_view_model_put_person(const model_case *current, model_text *out, uint32_t person) {
    const front_people_people *people = current->people;
    size_t length = 0;
    if (people != NULL && person >= 1u && person <= people->n_people && person <= PEOPLE_CAP) {
        const char *name = people->person[person - 1u].name;
        while (length < PEOPLE_NAME_MAX && name[length] != 0) length++;
        if (length > 0) {
            notify_view_model_put(out, name, length);
            return;
        }
    }
    notify_view_model_put_text(out, "person ");
    notify_view_model_put_number(out, person);
}

bool notify_view_model_matches(const model_text *wanted, const unsigned char *bytes, size_t length, bool is_error) {
    if (wanted->overflow || wanted->is_error != is_error || wanted->length != length) return false;
    return length == 0 || memcmp(wanted->bytes, bytes, length) == 0;
}
