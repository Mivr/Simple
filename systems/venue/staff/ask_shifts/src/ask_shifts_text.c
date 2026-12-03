#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

enum { ASK_SHIFTS_UUID_TEXT = 36, ASK_SHIFTS_CANCELLED = 3 };

static const uint8_t ask_shifts_uuid_at[STAFF_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const char ask_shifts_hex[] = "0123456789abcdef";

core_buf_t *ask_shifts_failure(const ask_shifts_run *run) {
    if (args_failing(run->reader)) return NULL;
    args_fail(run->reader, "");
    return run->reader->text;
}

void ask_shifts_put(core_buf_t *text, const char *piece) {
    core_buf_put_str(text, core_str_from_cstr(piece));
}

void ask_shifts_put_who(const ask_shifts_run *run, core_buf_t *text, uint32_t person) {
    core_str_t name = venue_people_name(run->people, person);
    if (person == 0u) {
        ask_shifts_put(text, "OPEN");
        return;
    }
    if (name.len != 0u) {
        core_buf_put_str(text, name);
        ask_shifts_put(text, " (");
    }
    core_buf_put_char(text, '#');
    core_buf_put_u64(text, person);
    if (name.len != 0u) core_buf_put_char(text, ')');
}

static size_t ask_shifts_field_length(const char *field, size_t capacity) {
    const char *end = memchr(field, 0, capacity);
    return end == NULL ? capacity : (size_t)(end - field);
}

void ask_shifts_put_position(const ask_shifts_run *run, core_buf_t *text, uint8_t position) {
    const shifts_position *held = shifts_position_of(run->state.roster, position);
    if (held == NULL) {
        ask_shifts_put(text, "position ");
        core_buf_put_u64(text, position);
        return;
    }
    core_buf_put(text, held->name, ask_shifts_field_length(held->name, sizeof held->name));
}

void ask_shifts_put_day(core_buf_t *text, int32_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(day, shown, sizeof shown);
    core_buf_put(text, shown, written);
}

void ask_shifts_put_uuid(core_buf_t *text, const uint8_t identity[STAFF_ID_BYTES]) {
    char shown[ASK_SHIFTS_UUID_TEXT];
    memset(shown, '-', sizeof shown);
    for (size_t index = 0; index < STAFF_ID_BYTES; index++) {
        shown[ask_shifts_uuid_at[index]] = ask_shifts_hex[identity[index] >> 4];
        shown[ask_shifts_uuid_at[index] + 1u] = ask_shifts_hex[identity[index] & 0x0Fu];
    }
    core_buf_put(text, shown, sizeof shown);
}

void ask_shifts_put_event_name(core_buf_t *text, const shifts_event *event) {
    const venue_calendar_entry *entry = event->calendar;
    if (entry == NULL) {
        ask_shifts_put(text, "(removed from the calendar)");
        return;
    }
    if (entry->name[0] == 0) {
        ask_shifts_put(text, "(no name)");
    } else {
        core_buf_put(text, entry->name, ask_shifts_field_length(entry->name, sizeof entry->name));
    }
    if (entry->core.status == ASK_SHIFTS_CANCELLED) ask_shifts_put(text, " (cancelled)");
}

void ask_shifts_fail_shown(const ask_shifts_run *run, const char *before, core_str_t value, const char *after) {
    core_buf_t *text = ask_shifts_failure(run);
    if (text == NULL) return;
    ask_shifts_put(text, before);
    args_put_shown(text, value, ARGS_ECHO_QUESTION);
    ask_shifts_put(text, after);
}
