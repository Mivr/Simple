#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_model.h"

enum { UTC_OFFSET = 7200, LAST_DAY = 84005, BUDGET = 24000 - 96 };

static const char *const words[] = {"draft", "published", "completed", "cancelled", "hidden"};

static bool takes_part(const venue_calendar_entry *entry, uint8_t brand) {
    if (brand == 0 || entry->core.brand == brand) return true;
    return brand <= 8 && ((entry->core.extra_brands >> (brand - 1)) & 1) != 0;
}

static bool matches(const venue_calendar_entry *entry, const calendar_answered *answered) {
    int32_t first;
    int32_t last;
    if (entry->used == 0 || entry->core.brand == 0 || !takes_part(entry, answered->brand)) return false;
    if (answered->series_given != 0 && memcmp(entry->series, answered->series_id, 16) != 0) return false;
    first = eutime_night(entry->core.start_utc, UTC_OFFSET);
    last = entry->core.end_utc <= entry->core.start_utc ? first : eutime_night(entry->core.end_utc - 1, UTC_OFFSET);
    return first <= answered->last_night && last >= answered->first_night;
}

static bool before(const venue_calendar_entry *left, const venue_calendar_entry *right) {
    if (left->core.start_utc != right->core.start_utc) return left->core.start_utc < right->core.start_utc;
    return memcmp(left->core.event_id, right->core.event_id, 16) < 0;
}

static size_t sorted(const vm_input *input, const venue_calendar_entry **chosen) {
    size_t count = 0;
    for (;;) {
        const venue_calendar_entry *best = NULL;
        for (size_t index = 0; index < 512; index++) {
            const venue_calendar_entry *entry = &input->calendar->events[index];
            bool taken = false;
            for (size_t done = 0; done < count; done++) taken = taken || chosen[done] == entry;
            if (taken || !matches(entry, input->answered)) continue;
            if (best == NULL || before(entry, best)) best = entry;
        }
        if (best == NULL) return count;
        chosen[count++] = best;
    }
}

static void put_day(vm_result *out, int64_t day) {
    char text[16];
    size_t clamped = (size_t)(day < 0 ? 0 : (day > LAST_DAY ? LAST_DAY : day));
    size_t length = eutime_day_to_text((int32_t)clamped, text, sizeof text);
    calendar_view_vm_put(out, text, length);
}

static void clock_of(int64_t utc, int64_t *day, int64_t *minute) {
    const int64_t last = (int64_t)(LAST_DAY + 1) * 86400 - 1;
    int64_t seconds = utc < 0 ? 0 : (utc > last ? last : utc);
    int64_t local = seconds + eutime_offset_s(seconds, UTC_OFFSET);
    if (local > last) local = last;
    *day = local / 86400;
    *minute = local % 86400 / 60;
}

static void put_span(vm_result *out, int64_t start, int64_t end) {
    int64_t start_day;
    int64_t start_minute;
    int64_t end_day;
    int64_t end_minute;
    char text[16];
    clock_of(start, &start_day, &start_minute);
    clock_of(end, &end_day, &end_minute);
    (void)snprintf(text, sizeof text, "%02d:%02d-", (int)(start_minute / 60), (int)(start_minute % 60));
    calendar_view_vm_text(out, text);
    if (end_day != start_day && end_day != start_day + 1) {
        put_day(out, end_day);
        calendar_view_vm_text(out, " ");
    }
    (void)snprintf(text, sizeof text, "%02d:%02d", (int)(end_minute / 60), (int)(end_minute % 60));
    calendar_view_vm_text(out, text);
}

static void put_series(vm_result *out, const vm_input *input, const uint8_t series[16], bool *invalid) {
    static const uint8_t zero[16];
    const venue_calendar_series_entry *found = NULL;
    for (size_t index = 0; index < 64 && memcmp(series, zero, 16) != 0; index++) {
        if (found == NULL && memcmp(input->calendar->series[index].series_id, series, 16) == 0) found = &input->calendar->series[index];
    }
    if (memcmp(series, zero, 16) == 0) {
        calendar_view_vm_text(out, "none");
    } else if (found == NULL || vm_length(found->name, sizeof found->name) == 0) {
        calendar_view_vm_uuid(out, series);
    } else {
        vm_plain(out, found->name, vm_length(found->name, sizeof found->name), invalid);
        calendar_view_vm_text(out, " (");
        calendar_view_vm_uuid(out, series);
        calendar_view_vm_text(out, ")");
    }
}

static bool put_line(vm_result *out, const vm_input *input, const venue_calendar_entry *entry) {
    bool invalid = false;
    put_day(out, eutime_night(entry->core.start_utc, UTC_OFFSET));
    calendar_view_vm_text(out, " ");
    put_span(out, entry->core.start_utc, entry->core.end_utc);
    calendar_view_vm_text(out, " ");
    vm_plain(out, entry->name, vm_length(entry->name, sizeof entry->name), &invalid);
    calendar_view_vm_text(out, " | series: ");
    if (!invalid) put_series(out, input, entry->series, &invalid);
    calendar_view_vm_text(out, " | status: ");
    calendar_view_vm_text(out, entry->core.status < 5 ? words[entry->core.status] : "unknown");
    calendar_view_vm_text(out, " | id: ");
    calendar_view_vm_uuid(out, entry->core.event_id);
    calendar_view_vm_text(out, "\n");
    return !invalid;
}

static void put_head(vm_result *out, const calendar_answered *answered, size_t total) {
    bool range = answered->outcome == CALENDAR_OUTCOME_FOUND_RANGE;
    calendar_view_vm_number(out, total);
    calendar_view_vm_text(out, total == 1 ? " event" : " events");
    calendar_view_vm_text(out, range ? " on the nights " : " on the night of ");
    put_day(out, answered->first_night);
    if (range) {
        calendar_view_vm_text(out, " to ");
        put_day(out, answered->last_night);
    }
    calendar_view_vm_text(out, " (local time)");
    if (answered->offset > 0) {
        calendar_view_vm_text(out, "; showing from offset ");
        calendar_view_vm_number(out, (uint64_t)answered->offset);
    }
    calendar_view_vm_text(out, ".\n");
}

typedef struct listing {
    const venue_calendar_entry **items;
    size_t total;
    size_t shown;
} listing;

static bool put_events(vm_result *out, const vm_input *input, listing *list) {
    size_t first = (size_t)input->answered->offset;
    list->shown = 0;
    while (first + list->shown < list->total && list->shown < 100) {
        size_t before_line = out->used;
        if (!put_line(out, input, list->items[first + list->shown])) return false;
        if (out->used > BUDGET) {
            out->used = before_line;
            break;
        }
        list->shown++;
    }
    return true;
}

void vm_find(vm_result *out, const vm_input *input) {
    static const venue_calendar_entry *chosen[512];
    listing list = {.items = chosen, .total = sorted(input, chosen)};
    uint64_t offset = (uint64_t)input->answered->offset;
    put_head(out, input->answered, list.total);
    if (offset >= list.total) return;
    if (!put_events(out, input, &list)) {
        vm_fail(out, "the calendar holds text that is not valid UTF-8");
        return;
    }
    if (offset + list.shown < list.total) {
        calendar_view_vm_number(out, list.total - offset - list.shown);
        calendar_view_vm_text(out, list.total - offset - list.shown == 1 ? " more event" : " more events");
        calendar_view_vm_text(out, " not shown; call find_events again with offset ");
        calendar_view_vm_number(out, offset + list.shown);
        calendar_view_vm_text(out, ".\n");
    }
}

static bool is_first_of_id(const venue_calendar_calendar *calendar, size_t index) {
    static const uint8_t zero[16];
    if (memcmp(calendar->series[index].series_id, zero, 16) == 0) return false;
    for (size_t before_index = 0; before_index < index; before_index++) {
        if (memcmp(calendar->series[before_index].series_id, calendar->series[index].series_id, 16) == 0) return false;
    }
    return true;
}

static size_t upcoming_of(const venue_calendar_calendar *calendar, const uint8_t series_id[16], int64_t now) {
    size_t count = 0;
    for (size_t index = 0; index < 512; index++) {
        const venue_calendar_entry *entry = &calendar->events[index];
        if (entry->used != 0 && entry->core.brand != 0 && entry->core.status == 1 && entry->core.end_utc >= now &&
            memcmp(entry->series, series_id, 16) == 0) {
            count++;
        }
    }
    return count;
}

static bool series_before(const venue_calendar_series_entry *left, const venue_calendar_series_entry *right) {
    int by_name = memcmp(left->name, right->name, sizeof left->name);
    if (by_name != 0) return by_name < 0;
    return memcmp(left->series_id, right->series_id, 16) < 0;
}

static bool put_series_line(vm_result *out, const vm_input *input, const venue_calendar_series_entry *series, int64_t now) {
    bool invalid = false;
    vm_plain(out, series->name, vm_length(series->name, sizeof series->name), &invalid);
    calendar_view_vm_text(out, " | upcoming: ");
    calendar_view_vm_number(out, upcoming_of(input->calendar, series->series_id, now));
    calendar_view_vm_text(out, " | id: ");
    calendar_view_vm_uuid(out, series->series_id);
    calendar_view_vm_text(out, "\n");
    return !invalid;
}

static size_t series_count(const venue_calendar_calendar *calendar) {
    size_t total = 0;
    for (size_t index = 0; index < 64; index++) total += is_first_of_id(calendar, index) ? 1u : 0u;
    return total;
}

static const venue_calendar_series_entry *next_series(const venue_calendar_calendar *calendar,
                                                      const venue_calendar_series_entry *const *done, size_t count) {
    const venue_calendar_series_entry *best = NULL;
    for (size_t index = 0; index < 64; index++) {
        bool taken = false;
        for (size_t before_index = 0; before_index < count; before_index++) taken = taken || done[before_index] == &calendar->series[index];
        if (!is_first_of_id(calendar, index) || taken) continue;
        if (best == NULL || series_before(&calendar->series[index], best)) best = &calendar->series[index];
    }
    return best;
}

void vm_series(vm_result *out, const vm_input *input) {
    static const venue_calendar_series_entry *done[64];
    int64_t now = input->time_us == INT64_MIN ? 0 : input->time_us / 1000000;
    size_t total = series_count(input->calendar);
    calendar_view_vm_number(out, total);
    calendar_view_vm_text(out, " series.\n");
    for (size_t count = 0; count < total; count++) {
        done[count] = next_series(input->calendar, done, count);
        if (!put_series_line(out, input, done[count], now)) {
            vm_fail(out, "the calendar holds text that is not valid UTF-8");
            return;
        }
    }
}
