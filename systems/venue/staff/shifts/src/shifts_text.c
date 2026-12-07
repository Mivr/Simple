#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

enum { TEXT_FIRST = 0x20, TEXT_DEL = 0x7F };

typedef struct utf8_shape {
    size_t length;
    uint8_t low;
    uint8_t high;
} utf8_shape;

static size_t lead_length(uint8_t lead) {
    if (lead < 0x80) return 1;
    if (lead < 0xC2) return 0;
    if (lead < 0xE0) return 2;
    if (lead < 0xF0) return 3;
    return lead < 0xF5 ? 4 : 0;
}

static uint8_t second_low(uint8_t lead) {
    if (lead == 0xE0) return 0xA0;
    return lead == 0xF0 ? 0x90 : 0x80;
}

static uint8_t second_high(uint8_t lead) {
    if (lead == 0xED) return 0x9F;
    return lead == 0xF4 ? 0x8F : 0xBF;
}

static utf8_shape utf8_shape_of(uint8_t lead) {
    utf8_shape shape = {.length = lead_length(lead), .low = second_low(lead), .high = second_high(lead)};
    return shape;
}

static size_t utf8_sequence_length(const uint8_t *bytes, size_t count) {
    utf8_shape shape = utf8_shape_of(bytes[0]);
    if (shape.length <= 1) return shape.length;
    if (shape.length > count || bytes[1] < shape.low || bytes[1] > shape.high) return 0;
    for (size_t index = 2; index < shape.length; index++) {
        if (bytes[index] < 0x80 || bytes[index] > 0xBF) return 0;
    }
    return shape.length;
}

static bool utf8_is_valid(const uint8_t *bytes, size_t count) {
    size_t cursor = 0;
    while (cursor < count) {
        size_t length = utf8_sequence_length(bytes + cursor, count - cursor);
        if (length == 0) return false;
        cursor += length;
    }
    return true;
}

static bool has_control(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] < TEXT_FIRST || bytes[index] == TEXT_DEL) return true;
    }
    return false;
}

bool shifts_bytes_zero(const void *bytes, size_t count) {
    const uint8_t *place = bytes;
    for (size_t index = 0; index < count; index++) {
        if (place[index] != 0) return false;
    }
    return true;
}

size_t shifts_text_length(const char *text, size_t cap) {
    const char *end = memchr(text, 0, cap);
    return end == NULL ? cap : (size_t)(end - text);
}

bool shifts_text_ok(core_str_t text) {
    const uint8_t *bytes = (const uint8_t *)text.ptr;
    if (text.len == 0) return true;
    return bytes != NULL && !has_control(bytes, text.len) && utf8_is_valid(bytes, text.len);
}

bool shifts_name_ok(const char *name, size_t cap) {
    size_t length = shifts_text_length(name, cap);
    if (length == 0 || !shifts_bytes_zero(name + length, cap - length)) return false;
    if (!shifts_text_ok((core_str_t){name, length}) || memchr(name, '|', length) != NULL) return false;
    return name[0] != ' ' && name[length - 1u] != ' ';
}

static char lower_ascii(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter - 'A' + 'a') : letter;
}

bool shifts_same_name(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    for (size_t index = 0; index < left.len; index++) {
        if (lower_ascii(left.ptr[index]) != lower_ascii(right.ptr[index])) return false;
    }
    return true;
}

bool shifts_offset_ok(int16_t offset) {
    return offset >= -SHIFTS_OFFSET_MAX_MIN && offset <= SHIFTS_OFFSET_MAX_MIN;
}

bool shifts_pay_ok(int32_t pay_cents) {
    return pay_cents == SHIFTS_NO_PAY || (pay_cents >= 0 && pay_cents <= SHIFTS_PAY_MAX_CENTS);
}

int64_t shifts_clamped_add(int64_t base, int64_t delta) {
    if (delta > 0 && base > INT64_MAX - delta) return INT64_MAX;
    if (delta < 0 && base < INT64_MIN - delta) return INT64_MIN;
    return base + delta;
}

int64_t shifts_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return INT64_MIN;
    return time_us / SHIFTS_MICROSECONDS;
}

bool shifts_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}
