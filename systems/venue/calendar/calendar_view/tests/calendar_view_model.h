#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_TESTS_CALENDAR_VIEW_MODEL_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_TESTS_CALENDAR_VIEW_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/calendar/calendar_view/calendar_view.h"

enum { VM_CAP = 70000, VM_TEXT_LIMIT = 32768 };

typedef struct vm_result {
    char text[VM_CAP];
    size_t used;
    bool is_error;
    bool too_long;
} vm_result;

typedef struct vm_input {
    const calendar_answered *answered;
    const venue_calendar_calendar *calendar;
    int64_t time_us;
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool complete;
} vm_input;

void calendar_view_vm_put(vm_result *out, const char *bytes, size_t length);
void calendar_view_vm_text(vm_result *out, const char *text);
void calendar_view_vm_number(vm_result *out, uint64_t value);
size_t vm_length(const char *field, size_t capacity);
bool vm_valid_utf8(const char *bytes, size_t length);
void vm_iso(char out[20], int64_t seconds);
void vm_upcoming(vm_result *out, const vm_input *input);
void vm_find(vm_result *out, const vm_input *input);
void vm_series(vm_result *out, const vm_input *input);
void vm_plain(vm_result *out, const char *bytes, size_t length, bool *invalid);
void calendar_view_vm_uuid(vm_result *out, const uint8_t identity[16]);
void vm_fail(vm_result *out, const char *text);
void vm_compute(vm_result *out, const vm_input *input);

#endif
