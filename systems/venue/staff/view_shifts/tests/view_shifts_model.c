#include "systems/venue/staff/view_shifts/tests/view_shifts_model.h"

#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"

static const char *const weekdays[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

void vm_put(vm_model *model, const char *bytes, size_t length) {
    if (model->used + length >= VM_TEXT_CAP) abort();
    if (length > 0) memcpy(model->text + model->used, bytes, length);
    model->used += length;
}

void vm_text(vm_model *model, const char *text) {
    vm_put(model, text, strlen(text));
}

void vm_number(vm_model *model, uint64_t value) {
    char digits[24];
    size_t length = 0;
    do {
        digits[length++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0u);
    while (length > 0u) vm_put(model, &digits[--length], 1);
}

void vm_signed(vm_model *model, int64_t value) {
    if (value < 0) vm_text(model, "-");
    vm_number(model, value < 0 ? 0u - (uint64_t)value : (uint64_t)value);
}

static size_t bounded(const char *field, size_t capacity) {
    const char *end = memchr(field, 0, capacity);
    return end == NULL ? capacity : (size_t)(end - field);
}

void vm_money(vm_model *model, int32_t cents) {
    char two[3] = {(char)('0' + cents % 100 / 10), (char)('0' + cents % 10), 0};
    if (cents < 0) {
        vm_text(model, "no pay");
        return;
    }
    vm_text(model, "EUR ");
    vm_number(model, (uint64_t)cents / 100u);
    vm_text(model, ".");
    vm_text(model, two);
}

void vm_day(vm_model *model, int32_t day) {
    char shown[16];
    int32_t clamped = day < 0 ? 0 : (day > VIEW_SHIFTS_NIGHT_MAX ? VIEW_SHIFTS_NIGHT_MAX : day);
    vm_put(model, shown, eutime_day_to_text(clamped, shown, sizeof shown));
}

static void vm_weekday(vm_model *model, int32_t day) {
    int32_t clamped = day < 0 ? 0 : (day > VIEW_SHIFTS_NIGHT_MAX ? VIEW_SHIFTS_NIGHT_MAX : day);
    vm_text(model, weekdays[(clamped + 3) % 7]);
}

void vm_hm(vm_model *model, int64_t utc) {
    int64_t last = (int64_t)(VIEW_SHIFTS_NIGHT_MAX + 1) * 86400 - 1;
    int64_t clamped = utc < 0 ? 0 : (utc > last ? last : utc);
    int64_t local = clamped + eutime_offset_s(clamped, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t second = local % 86400;
    char shown[6] = {(char)('0' + second / 3600 / 10), (char)('0' + second / 3600 % 10), ':',
                     (char)('0' + second % 3600 / 60 / 10), (char)('0' + second % 3600 / 60 % 10), 0};
    vm_text(model, shown);
}

void vm_uuid(vm_model *model, const uint8_t identity[16]) {
    static const char digits[] = "0123456789abcdef";
    char shown[40];
    size_t length = 0;
    for (size_t index = 0; index < 16; index++) {
        if (index == 4 || index == 6 || index == 8 || index == 10) shown[length++] = '-';
        shown[length++] = digits[identity[index] >> 4];
        shown[length++] = digits[identity[index] & 15u];
    }
    vm_put(model, shown, length);
}

void vm_count(vm_model *model, uint64_t count, const char *one, const char *many) {
    vm_number(model, count);
    vm_text(model, " ");
    vm_text(model, count == 1u ? one : many);
}

void vm_who(vm_model *model, uint32_t person) {
    const venue_people_people *people = model->input.people;
    bool known = person >= 1u && person <= PEOPLE_CAP && person <= people->n_people;
    size_t length = known ? bounded(people->person[person - 1u].name, PEOPLE_NAME_MAX) : 0u;
    if (person == 0u) {
        vm_text(model, "OPEN");
        return;
    }
    if (length > 0u) {
        vm_put(model, people->person[person - 1u].name, length);
        vm_text(model, " (");
    }
    vm_text(model, "#");
    vm_number(model, person);
    if (length > 0u) vm_text(model, ")");
}

void vm_pos(vm_model *model, uint8_t position) {
    const shifts_roster *roster = model->input.roster;
    if (position == 0u || position > 32u || roster->position[position - 1u].number != position) {
        vm_text(model, "position ");
        vm_number(model, position);
        return;
    }
    vm_put(model, roster->position[position - 1u].name, bounded(roster->position[position - 1u].name, 24));
}

void vm_key(vm_model *model, uint8_t position, uint8_t slot) {
    vm_pos(model, position);
    vm_text(model, " ");
    vm_number(model, slot);
}

void vm_ename(vm_model *model, const shifts_event *event) {
    const venue_calendar_entry *entry = event->calendar;
    if (entry == NULL) {
        vm_text(model, "(removed from the calendar)");
        return;
    }
    if (entry->name[0] == 0) {
        vm_text(model, "(no name)");
    } else {
        vm_put(model, entry->name, bounded(entry->name, sizeof entry->name));
    }
    if (entry->core.status == 3u) vm_text(model, " (cancelled)");
}

bool vm_fits(const vm_model *model) {
    return model->used <= VM_BUDGET;
}

shifts_event vm_event(const vm_model *model, const uint8_t identity[16]) {
    shifts_reader reader = {.roster = model->input.roster, .calendar = model->input.calendar};
    shifts_event event;
    if (shifts_event_of(&reader, identity, &event)) return event;
    memset(&event, 0, sizeof event);
    memcpy(event.identity, identity, 16);
    event.state = SHIFTS_STATE_ORPHAN;
    return event;
}

size_t vm_view(vm_model *model, const shifts_event *event) {
    return shifts_view(model->input.roster, event, model->view, SHIFTS_PER_EVENT);
}

static void series_part(vm_model *model, const uint8_t series[16]) {
    static const uint8_t zero[16] = {0};
    core_str_t name = venue_calendar_series_name(model->input.calendar, series);
    vm_text(model, "series ");
    if (memcmp(series, zero, 16) == 0) {
        vm_text(model, "none");
        return;
    }
    if (name.len == 0) {
        vm_text(model, "(no name)");
    } else {
        vm_put(model, name.ptr, name.len);
    }
    vm_text(model, " (");
    vm_uuid(model, series);
    vm_text(model, ")");
}

static void header(vm_model *model, const shifts_event *event) {
    if (event->state == SHIFTS_STATE_ORPHAN) {
        vm_text(model, "(no date) | (removed from the calendar) | event ");
    } else {
        int32_t night = eutime_night(event->start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
        vm_day(model, night);
        vm_text(model, " ");
        vm_weekday(model, night);
        vm_text(model, " ");
        vm_hm(model, event->start_utc);
        vm_text(model, "-");
        vm_hm(model, event->end_utc);
        vm_text(model, " | ");
        vm_ename(model, event);
        vm_text(model, " | ");
        series_part(model, event->series);
        vm_text(model, " | event ");
    }
    vm_uuid(model, event->identity);
    vm_text(model, "\n");
}

static void note_part(vm_model *model, const shifts_event *event, const shifts_shift *shift) {
    core_str_t note = shifts_note_of(model->input.roster, event->identity, shift->position, shift->slot);
    if (note.len == 0) return;
    vm_text(model, " | note: ");
    vm_put(model, note.ptr, note.len);
}

static void shift_line(vm_model *model, const shifts_event *event, const shifts_shift *shift) {
    vm_text(model, "  ");
    vm_key(model, shift->position, shift->slot);
    vm_text(model, " | ");
    if (event->state == SHIFTS_STATE_ORPHAN) {
        vm_text(model, "no times");
    } else {
        vm_hm(model, shift->start_utc);
        vm_text(model, "-");
        vm_hm(model, shift->end_utc);
    }
    vm_text(model, " | ");
    vm_who(model, shift->person);
    vm_text(model, " | ");
    vm_money(model, shift->pay_cents);
    note_part(model, event, shift);
    if (shift->source == SHIFTS_ADDED) vm_text(model, " | added");
    if (shift->source == SHIFTS_KEPT) vm_text(model, " | kept");
    vm_text(model, "\n");
}

void vm_block(vm_model *model, const shifts_event *event) {
    size_t count = vm_view(model, event);
    shifts_shift copy[SHIFTS_PER_EVENT];
    memcpy(copy, model->view, sizeof copy);
    header(model, event);
    if (count == 0) vm_text(model, "  no shifts\n");
    for (size_t index = 0; index < count; index++) shift_line(model, event, &copy[index]);
}

void vm_person_line(vm_model *model, const shifts_person_shift *item) {
    shifts_reader reader = {.roster = model->input.roster, .calendar = model->input.calendar};
    shifts_query query = {.person = item->shift.person, .from_utc = item->shift.start_utc, .to_utc = item->shift.end_utc};
    bool orphan = item->event.state == SHIFTS_STATE_ORPHAN;
    int32_t night = eutime_night(item->event.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (orphan) {
        vm_text(model, "(no date)");
    } else {
        vm_day(model, night);
        vm_text(model, " ");
        vm_weekday(model, night);
        vm_text(model, " ");
        vm_hm(model, item->shift.start_utc);
        vm_text(model, "-");
        vm_hm(model, item->shift.end_utc);
    }
    vm_text(model, " | ");
    vm_key(model, item->shift.position, item->shift.slot);
    vm_text(model, " | ");
    vm_ename(model, &item->event);
    vm_text(model, " | event ");
    vm_uuid(model, item->event.identity);
    vm_text(model, " | ");
    vm_money(model, item->shift.pay_cents);
    note_part(model, &item->event, &item->shift);
    if (!orphan && shifts_of_person(&reader, &query, NULL, 0) > 1u) vm_text(model, " | overlaps");
    vm_text(model, "\n");
}

void vm_minutes(vm_model *model, int32_t minutes) {
    if (minutes >= 0) vm_text(model, "+");
    vm_signed(model, minutes);
}

static void default_line(vm_model *model, const shifts_line *line) {
    const shifts_position *held = shifts_position_of(model->input.roster, line->position);
    vm_text(model, "  ");
    vm_pos(model, line->position);
    vm_text(model, " x");
    vm_number(model, line->count);
    vm_text(model, " | start ");
    vm_minutes(model, line->start_offset);
    vm_text(model, " | end ");
    vm_minutes(model, line->end_offset);
    vm_text(model, " | ");
    vm_money(model, held == NULL ? -1 : held->pay_cents);
    vm_text(model, "\n");
}

void vm_defaults(vm_model *model, const shifts_series *defaults) {
    core_str_t name = venue_calendar_series_name(model->input.calendar, defaults->series);
    if (name.len == 0) {
        vm_text(model, "(no name)");
    } else {
        vm_put(model, name.ptr, name.len);
    }
    vm_text(model, " | series ");
    vm_uuid(model, defaults->series);
    vm_text(model, " | ");
    vm_count(model, defaults->n_lines, "line", "lines");
    vm_text(model, ", ");
    vm_count(model, defaults->n_heads, "shift", "shifts");
    vm_text(model, " | since ");
    vm_day(model, eutime_local_day(defaults->since_utc, VENUE_CALENDAR_UTC_OFFSET_S));
    vm_text(model, "\n");
    for (size_t index = 0; index < defaults->n_lines && index < 12u; index++) default_line(model, &defaults->line[index]);
}

void vm_position_line(vm_model *model, const shifts_position *position) {
    vm_text(model, "  ");
    vm_number(model, position->number);
    vm_text(model, " | ");
    vm_put(model, position->name, bounded(position->name, 24));
    vm_text(model, " | ");
    vm_money(model, position->pay_cents);
    vm_text(model, "\n");
}

void vm_warning(vm_model *model) {
    if (model->input.roster->n_events < 704u) return;
    vm_text(model, "Warning: the shift store is full (704 events); events that start now keep following their series defaults.\n");
}

void vm_more(vm_model *model, size_t left, const char *what, size_t next) {
    if (left == 0) return;
    vm_text(model, "More not shown: ");
    vm_number(model, left);
    vm_text(model, " ");
    vm_text(model, what);
    vm_text(model, "; call again with offset ");
    vm_number(model, next);
    vm_text(model, ".\n");
}
