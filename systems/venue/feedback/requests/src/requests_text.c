#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

enum { CONTROL_LAST = 0x1F, DELETE_BYTE = 0x7F, TAB_BYTE = 0x09, LINE_FEED_BYTE = 0x0A, ASCII_END = 0x80 };

enum { CONTINUE_LOW = 0x80, CONTINUE_HIGH = 0xBF };

static size_t requests_lead_length(uint8_t first) {
    if (first >= 0xC2u && first <= 0xDFu) return 2;
    if (first >= 0xE0u && first <= 0xEFu) return 3;
    if (first >= 0xF0u && first <= 0xF4u) return 4;
    return 0;
}

static uint8_t requests_lead_low(uint8_t first) {
    if (first == 0xE0u) return 0xA0;
    return first == 0xF0u ? 0x90 : CONTINUE_LOW;
}

static uint8_t requests_lead_high(uint8_t first) {
    if (first == 0xEDu) return 0x9F;
    return first == 0xF4u ? 0x8F : CONTINUE_HIGH;
}

static size_t requests_utf8_length(const uint8_t *bytes, size_t available) {
    size_t length;
    if (bytes[0] < ASCII_END) return 1;
    length = requests_lead_length(bytes[0]);
    if (length == 0 || length > available) return 0;
    if (bytes[1] < requests_lead_low(bytes[0]) || bytes[1] > requests_lead_high(bytes[0])) return 0;
    for (size_t place = 2; place < length; place++) {
        if (bytes[place] < CONTINUE_LOW || bytes[place] > CONTINUE_HIGH) return 0;
    }
    return length;
}

static bool requests_is_forbidden(uint8_t letter, bool breaks_allowed) {
    if (breaks_allowed && (letter == TAB_BYTE || letter == LINE_FEED_BYTE)) return false;
    return letter <= CONTROL_LAST || letter == DELETE_BYTE;
}

bool requests_text_ok(core_str_t text, bool breaks_allowed) {
    const uint8_t *bytes = (const uint8_t *)text.ptr;
    size_t place = 0;
    while (place < text.len) {
        size_t length;
        if (requests_is_forbidden(bytes[place], breaks_allowed)) return false;
        length = requests_utf8_length(bytes + place, text.len - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

requests_problem requests_text_problem(core_str_t text, uint8_t field) {
    bool breaks_allowed = field == FEEDBACK_FIELD_BODY || field == FEEDBACK_FIELD_COMMENT;
    if (requests_text_ok(text, breaks_allowed)) return requests_problem_of(REQUESTS_NO_PROBLEM, 0);
    return requests_problem_of(FEEDBACK_REJECT_BAD_TEXT, field);
}
