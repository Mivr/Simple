#include "systems/venue/calendar/calendar_view/tests/calendar_view_model.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

static const char unavailable[] = "the calendar is not available";

void calendar_view_vm_put(vm_result *out, const char *bytes, size_t length) {
    if (out->used + length >= VM_CAP) {
        out->used = VM_CAP - 1;
        return;
    }
    memcpy(out->text + out->used, bytes, length);
    out->used += length;
}

void calendar_view_vm_text(vm_result *out, const char *text) {
    calendar_view_vm_put(out, text, strlen(text));
}

void calendar_view_vm_number(vm_result *out, uint64_t value) {
    char digits[24];
    size_t length = 0;
    do {
        digits[length++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0u);
    while (length > 0u) calendar_view_vm_put(out, &digits[--length], 1);
}

size_t vm_length(const char *field, size_t capacity) {
    const char *end = memchr(field, 0, capacity);
    return end == NULL ? capacity : (size_t)(end - field);
}

static size_t sequence_size(unsigned char lead) {
    if (lead < 0x80) return 1;
    if (lead >= 0xc2 && lead <= 0xdf) return 2;
    if (lead >= 0xe0 && lead <= 0xef) return 3;
    if (lead >= 0xf0 && lead <= 0xf4) return 4;
    return 0;
}

static bool second_byte_holds(unsigned char lead, unsigned char second) {
    if (lead == 0xe0) return second >= 0xa0;
    if (lead == 0xed) return second <= 0x9f;
    if (lead == 0xf0) return second >= 0x90;
    if (lead == 0xf4) return second <= 0x8f;
    return true;
}

static bool sequence_holds(const unsigned char *data, size_t size) {
    for (size_t follow = 1; follow < size; follow++) {
        if ((data[follow] & 0xc0) != 0x80) return false;
    }
    return size < 2 || second_byte_holds(data[0], data[1]);
}

bool vm_valid_utf8(const char *bytes, size_t length) {
    const unsigned char *data = (const unsigned char *)bytes;
    size_t position = 0;
    while (position < length) {
        size_t size = sequence_size(data[position]);
        if (size == 0 || position + size > length || !sequence_holds(data + position, size)) return false;
        position += size;
    }
    return true;
}

void vm_plain(vm_result *out, const char *bytes, size_t length, bool *invalid) {
    if (length == 0) {
        calendar_view_vm_text(out, "(no name)");
        return;
    }
    if (!vm_valid_utf8(bytes, length)) {
        *invalid = true;
        return;
    }
    for (size_t index = 0; index < length; index++) {
        unsigned char byte = (unsigned char)bytes[index];
        char shown = (byte < 0x20 || byte == 0x7f) ? ' ' : (char)byte;
        calendar_view_vm_put(out, &shown, 1);
    }
}

void calendar_view_vm_uuid(vm_result *out, const uint8_t identity[16]) {
    char text[40];
    (void)snprintf(text, sizeof text, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", identity[0],
                   identity[1], identity[2], identity[3], identity[4], identity[5], identity[6], identity[7], identity[8],
                   identity[9], identity[10], identity[11], identity[12], identity[13], identity[14], identity[15]);
    calendar_view_vm_text(out, text);
}

static bool leap(int64_t year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

void vm_iso(char out[20], int64_t seconds) {
    static const int lengths[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int64_t clamped = seconds < 0 ? 0 : (seconds > 253402300799 ? 253402300799 : seconds);
    int64_t days = clamped / 86400;
    int64_t year = 1970;
    int month = 0;
    while (days >= (leap(year) ? 366 : 365)) {
        days -= leap(year) ? 366 : 365;
        year++;
    }
    for (;;) {
        int length = lengths[month] + (month == 1 && leap(year) ? 1 : 0);
        if (days < length) break;
        days -= length;
        month++;
    }
    char text[32];
    (void)snprintf(text, sizeof text, "%04d-%02d-%02dT%02d:%02d:%02dZ", (int)year, month + 1, (int)days + 1,
                   (int)(clamped % 86400 / 3600), (int)(clamped % 3600 / 60), (int)(clamped % 60));
    memcpy(out, text, 20);
}

void vm_fail(vm_result *out, const char *text) {
    out->used = 0;
    out->is_error = true;
    calendar_view_vm_text(out, text);
}

static bool holds(const calendar_answered *answered) {
    int64_t nights = (int64_t)answered->last_night - (int64_t)answered->first_night + 1;
    if (answered->outcome == CALENDAR_OUTCOME_UPCOMING) return answered->call.ticket.tool == 0 && answered->limit >= 1 && answered->limit <= 50;
    if (answered->outcome == CALENDAR_OUTCOME_SERIES) return answered->call.ticket.tool == 2;
    if (answered->outcome == CALENDAR_OUTCOME_FOUND) return answered->call.ticket.tool == 1 && nights == 1;
    if (answered->outcome == CALENDAR_OUTCOME_FOUND_RANGE) return answered->call.ticket.tool == 1 && nights >= 1 && nights <= 62;
    return false;
}

void vm_compute(vm_result *out, const vm_input *input) {
    const calendar_answered *answered = input->answered;
    memset(out, 0, sizeof *out);
    if (!input->complete || answered->call.ticket.tool >= 3 || answered->text_bytes != input->tail_bytes) {
        vm_fail(out, unavailable);
    } else if (answered->outcome == CALENDAR_OUTCOME_BAD_ARGUMENTS) {
        out->is_error = true;
        calendar_view_vm_put(out, (const char *)input->tail, input->tail_bytes);
    } else if (!holds(answered)) {
        vm_fail(out, unavailable);
    } else if (answered->outcome == CALENDAR_OUTCOME_UPCOMING) {
        vm_upcoming(out, input);
    } else if (answered->outcome == CALENDAR_OUTCOME_SERIES) {
        vm_series(out, input);
    } else {
        vm_find(out, input);
    }
    out->too_long = out->used >= VM_TEXT_LIMIT;
}
