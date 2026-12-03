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

static size_t pick(const venue_calendar_calendar *calendar, int64_t now, uint8_t brand, const venue_calendar_entry **chosen,
                   size_t limit) {
    size_t count = 0;
    while (count < limit) {
        const venue_calendar_entry *best = NULL;
        for (size_t index = 0; index < 512; index++) {
            const venue_calendar_entry *entry = &calendar->events[index];
            bool taken = false;
            for (size_t done = 0; done < count; done++) taken = taken || chosen[done] == entry;
            if (taken || !listed(entry, now, brand)) continue;
            if (best == NULL || before(entry, best)) best = entry;
        }
        if (best == NULL) break;
        chosen[count++] = best;
    }
    return count;
}

static void put_string(vm_result *out, const char *bytes, size_t length, bool *invalid) {
    if (*invalid) return;
    if (!vm_valid_utf8(bytes, length) && out->used < VM_TEXT_LIMIT) {
        *invalid = true;
        return;
    }
    vm_text(out, "\"");
    for (size_t index = 0; index < length; index++) {
        unsigned char byte = (unsigned char)bytes[index];
        char escape[8];
        if (byte == '"') vm_text(out, "\\\"");
        else if (byte == '\\') vm_text(out, "\\\\");
        else if (byte < 0x20) {
            escape[0] = '\\';
            escape[1] = 'u';
            escape[2] = '0';
            escape[3] = '0';
            escape[4] = "0123456789abcdef"[byte >> 4];
            escape[5] = "0123456789abcdef"[byte & 15];
            vm_put(out, escape, 6);
        } else {
            vm_put(out, bytes + index, 1);
        }
    }
    vm_text(out, "\"");
}

static void put_time(vm_result *out, const char *key, int64_t seconds) {
    char iso[20];
    vm_iso(iso, seconds);
    vm_text(out, key);
    vm_text(out, "\"");
    vm_put(out, iso, 20);
    vm_text(out, "\"");
}

static void put_url(vm_result *out, const venue_calendar_calendar *calendar, const venue_calendar_entry *entry, bool *invalid) {
    const venue_calendar_brand *brand = NULL;
    char url[96];
    size_t base = 0;
    size_t slug = vm_length(entry->slug, sizeof entry->slug);
    if (entry->core.brand >= 1 && entry->core.brand <= 8 && calendar->brands[entry->core.brand - 1].brand == entry->core.brand) {
        brand = &calendar->brands[entry->core.brand - 1];
        base = vm_length(brand->url_base, sizeof brand->url_base);
    }
    if (brand == NULL || base == 0 || slug == 0 || *invalid) return;
    memcpy(url, brand->url_base, base);
    memcpy(url + base, entry->slug, slug);
    vm_text(out, ",\"url\":");
    put_string(out, url, base + slug, invalid);
}

static void put_event(vm_result *out, const venue_calendar_calendar *calendar, const venue_calendar_entry *entry, bool first,
                      bool *invalid) {
    static const char *const kinds[] = {"none", "party", "social", "education"};
    const venue_calendar_brand *brand = NULL;
    size_t brand_bytes = 0;
    if (entry->core.brand >= 1 && entry->core.brand <= 8 && calendar->brands[entry->core.brand - 1].brand == entry->core.brand) {
        brand = &calendar->brands[entry->core.brand - 1];
        brand_bytes = vm_length(brand->name, sizeof brand->name);
    }
    vm_text(out, first ? "{\"name\":" : ",{\"name\":");
    put_string(out, entry->name, vm_length(entry->name, sizeof entry->name), invalid);
    if (*invalid) return;
    put_time(out, ",\"start_utc\":", entry->core.start_utc);
    put_time(out, ",\"end_utc\":", entry->core.end_utc);
    vm_text(out, ",\"brand\":");
    put_string(out, brand == NULL ? "" : brand->name, brand_bytes, invalid);
    if (*invalid) return;
    vm_text(out, ",\"kind\":\"");
    vm_text(out, kinds[entry->core.kind < 4 ? entry->core.kind : 0]);
    vm_text(out, (entry->core.flags & 1) != 0 ? "\",\"sold_out\":true" : "\",\"sold_out\":false");
    put_url(out, calendar, entry, invalid);
    if (!*invalid) vm_text(out, "}");
}

void vm_upcoming(vm_result *out, const vm_input *input) {
    static const venue_calendar_entry *chosen[512];
    const calendar_answered *answered = input->answered;
    int64_t now = input->time_us == INT64_MIN ? 0 : input->time_us / 1000000;
    size_t count = pick(input->calendar, now, answered->brand, chosen, answered->limit);
    char iso[20];
    bool invalid = false;
    vm_iso(iso, now);
    vm_text(out, "{\"now_utc\":\"");
    vm_put(out, iso, 20);
    vm_text(out, "\",\"count\":");
    vm_number(out, count);
    vm_text(out, ",\"events\":[");
    for (size_t index = 0; index < count && !invalid; index++) put_event(out, input->calendar, chosen[index], index == 0, &invalid);
    if (!invalid) vm_text(out, "]}");
    if (invalid) {
        out->used = 0;
        out->is_error = true;
        vm_text(out, "the calendar holds text that is not valid UTF-8");
    }
}
