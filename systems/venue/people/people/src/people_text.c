#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/people/people/src/people_glue.h"

enum { EMAIL_MIN_BYTES = 3, ASCII_SPACE = 0x20, ASCII_LAST_PRINTABLE = 0x7E, ASCII_DELETE = 0x7F };

enum { CONTINUE_LOW = 0x80, CONTINUE_HIGH = 0xBF };

static size_t people_lead_length(uint8_t first) {
    if (first >= 0xC2u && first <= 0xDFu) return 2;
    if (first >= 0xE0u && first <= 0xEFu) return 3;
    if (first >= 0xF0u && first <= 0xF4u) return 4;
    return 0;
}

static uint8_t people_lead_low(uint8_t first) {
    if (first == 0xE0u) return 0xA0;
    return first == 0xF0u ? 0x90 : CONTINUE_LOW;
}

static uint8_t people_lead_high(uint8_t first) {
    if (first == 0xEDu) return 0x9F;
    return first == 0xF4u ? 0x8F : CONTINUE_HIGH;
}

static size_t people_utf8_length(const uint8_t *bytes, size_t available) {
    size_t length;
    if (bytes[0] < CONTINUE_LOW) return 1;
    length = people_lead_length(bytes[0]);
    if (length == 0 || length > available) return 0;
    if (bytes[1] < people_lead_low(bytes[0]) || bytes[1] > people_lead_high(bytes[0])) return 0;
    for (size_t place = 2; place < length; place++) {
        if (bytes[place] < CONTINUE_LOW || bytes[place] > CONTINUE_HIGH) return 0;
    }
    return length;
}

static bool people_is_control(uint8_t letter) {
    return letter < ASCII_SPACE || letter == ASCII_DELETE;
}

static bool people_utf8_without_control(const uint8_t *bytes, size_t count) {
    size_t place = 0;
    while (place < count) {
        size_t length;
        if (people_is_control(bytes[place])) return false;
        length = people_utf8_length(bytes + place, count - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

bool people_name_ok(core_str_t name) {
    const uint8_t *bytes = (const uint8_t *)name.ptr;
    if (bytes == NULL || name.len == 0 || name.len > PEOPLE_NAME_MAX) return false;
    if (bytes[0] == ASCII_SPACE || bytes[name.len - 1u] == ASCII_SPACE) return false;
    return people_utf8_without_control(bytes, name.len);
}

static bool people_is_email_byte(uint8_t letter) {
    return letter > ASCII_SPACE && letter <= ASCII_LAST_PRINTABLE;
}

bool people_email_ok(core_str_t email) {
    size_t signs = 0;
    if (email.ptr == NULL || email.len < EMAIL_MIN_BYTES || email.len > PEOPLE_EMAIL_MAX) return false;
    for (size_t place = 0; place < email.len; place++) {
        if (!people_is_email_byte((uint8_t)email.ptr[place])) return false;
        if (email.ptr[place] == '@') signs++;
    }
    return signs == 1u && email.ptr[0] != '@' && email.ptr[email.len - 1u] != '@';
}

core_str_t people_local_part(core_str_t email) {
    const char *sign = email.len == 0 ? NULL : memchr(email.ptr, '@', email.len);
    return (core_str_t){email.ptr, sign == NULL ? email.len : (size_t)(sign - email.ptr)};
}

bool people_same_text(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    return left.len == 0 || memcmp(left.ptr, right.ptr, left.len) == 0;
}
