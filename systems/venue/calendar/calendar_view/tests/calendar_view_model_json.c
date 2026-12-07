#include <stdlib.h>
#include <string.h>

#include "systems/venue/calendar/calendar_view/tests/calendar_view_model.h"

static bool brand_listed(const venue_calendar_entry *entry, uint8_t brand) {
    if (brand == 0 || entry->core.brand == brand) return true;
    return brand <= 8 && ((entry->core.extra_brands >> (brand - 1)) & 1) != 0;
}

static bool listed(const venue_calendar_entry *entry, int64_t now, uint8_t brand) {
    return entry->used != 0 && entry->core.status == 1 && entry->core.end_utc >= now && brand_listed(entry, brand);
}

static bool before(const venue_calendar_entry *left, const venue_calendar_entry *right) {
    if (left->core.start_utc != right->core.start_utc) return left->core.start_utc < right->core.start_utc;
    return memcmp(left->core.event_id, right->core.event_id, 16) < 0;
}

typedef struct selection {
    const venue_calendar_calendar *calendar;
    int64_t now;
    uint8_t brand;
} selection;

static size_t pick(const selection *select, const venue_calendar_entry **chosen, size_t limit) {
    size_t count = 0;
    while (count < limit) {
        const venue_calendar_entry *best = NULL;
        for (size_t index = 0; index < 512; index++) {
            const venue_calendar_entry *entry = &select->calendar->events[index];
            bool taken = false;
            for (size_t done = 0; done < count; done++) taken = taken || chosen[done] == entry;
            if (taken || !listed(entry, select->now, select->brand)) continue;
            if (best == NULL || before(entry, best)) best = entry;
        }
        if (best == NULL) break;
        chosen[count++] = best;
    }
    return count;
}

typedef struct writer {
    vm_result *out;
    const venue_calendar_calendar *calendar;
    bool invalid;
} writer;

static void put_escape(vm_result *out, unsigned char byte) {
    char escape[8] = {'\\', 'u', '0', '0', "0123456789abcdef"[byte >> 4], "0123456789abcdef"[byte & 15]};
    if (byte == '"') calendar_view_vm_text(out, "\\\"");
    else if (byte == '\\') calendar_view_vm_text(out, "\\\\");
    else calendar_view_vm_put(out, escape, 6);
}

static void put_string(writer *write, const char *bytes, size_t length) {
    if (write->invalid) return;
    if (!vm_valid_utf8(bytes, length) && write->out->used < VM_TEXT_LIMIT) {
        write->invalid = true;
        return;
    }
    calendar_view_vm_text(write->out, "\"");
    for (size_t index = 0; index < length; index++) {
        unsigned char byte = (unsigned char)bytes[index];
        if (byte == '"' || byte == '\\' || byte < 0x20) put_escape(write->out, byte);
        else calendar_view_vm_put(write->out, bytes + index, 1);
    }
    calendar_view_vm_text(write->out, "\"");
}

static void put_time(vm_result *out, const char *key, int64_t seconds) {
    char iso[20];
    vm_iso(iso, seconds);
    calendar_view_vm_text(out, key);
    calendar_view_vm_text(out, "\"");
    calendar_view_vm_put(out, iso, 20);
    calendar_view_vm_text(out, "\"");
}

static const venue_calendar_brand *brand_of(const venue_calendar_calendar *calendar, const venue_calendar_entry *entry) {
    uint8_t brand = entry->core.brand;
    if (brand >= 1 && brand <= 8 && calendar->brands[brand - 1].brand == brand) return &calendar->brands[brand - 1];
    return NULL;
}

static void put_url(writer *write, const venue_calendar_entry *entry) {
    const venue_calendar_brand *brand = brand_of(write->calendar, entry);
    char url[96];
    size_t base = brand == NULL ? 0 : vm_length(brand->url_base, sizeof brand->url_base);
    size_t slug = vm_length(entry->slug, sizeof entry->slug);
    if (brand == NULL || base == 0 || slug == 0 || write->invalid) return;
    memcpy(url, brand->url_base, base);
    memcpy(url + base, entry->slug, slug);
    calendar_view_vm_text(write->out, ",\"url\":");
    put_string(write, url, base + slug);
}

static void put_tail(writer *write, const venue_calendar_entry *entry) {
    static const char *const kinds[] = {"none", "party", "social", "education"};
    calendar_view_vm_text(write->out, ",\"kind\":\"");
    calendar_view_vm_text(write->out, kinds[entry->core.kind < 4 ? entry->core.kind : 0]);
    calendar_view_vm_text(write->out, (entry->core.flags & 1) != 0 ? "\",\"sold_out\":true" : "\",\"sold_out\":false");
    put_url(write, entry);
    if (!write->invalid) calendar_view_vm_text(write->out, "}");
}

static void put_event(writer *write, const venue_calendar_entry *entry, bool first) {
    const venue_calendar_brand *brand = brand_of(write->calendar, entry);
    calendar_view_vm_text(write->out, first ? "{\"name\":" : ",{\"name\":");
    put_string(write, entry->name, vm_length(entry->name, sizeof entry->name));
    if (write->invalid) return;
    put_time(write->out, ",\"start_utc\":", entry->core.start_utc);
    put_time(write->out, ",\"end_utc\":", entry->core.end_utc);
    calendar_view_vm_text(write->out, ",\"brand\":");
    put_string(write, brand == NULL ? "" : brand->name, brand == NULL ? 0 : vm_length(brand->name, sizeof brand->name));
    if (!write->invalid) put_tail(write, entry);
}

void vm_upcoming(vm_result *out, const vm_input *input) {
    static const venue_calendar_entry *chosen[512];
    selection select = {.calendar = input->calendar, .now = input->time_us == INT64_MIN ? 0 : input->time_us / 1000000,
                        .brand = input->answered->brand};
    size_t count = pick(&select, chosen, input->answered->limit);
    writer write = {.out = out, .calendar = input->calendar};
    char iso[20];
    vm_iso(iso, select.now);
    calendar_view_vm_text(out, "{\"now_utc\":\"");
    calendar_view_vm_put(out, iso, 20);
    calendar_view_vm_text(out, "\",\"count\":");
    calendar_view_vm_number(out, count);
    calendar_view_vm_text(out, ",\"events\":[");
    for (size_t index = 0; index < count && !write.invalid; index++) put_event(&write, chosen[index], index == 0);
    if (!write.invalid) calendar_view_vm_text(out, "]}");
    if (write.invalid) vm_fail(out, "the calendar holds text that is not valid UTF-8");
}
