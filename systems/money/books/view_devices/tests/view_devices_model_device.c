#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_devices/tests/view_devices_model.h"

const char *model_vendor(uint8_t vendor) {
    static const char *const words[] = {"other", "datecs", "daisy", "other"};
    return vendor < 4u ? words[vendor] : "other";
}

const char *model_register(uint8_t register_kind) {
    static const char *const words[] = {"other", "door", "bar", "other"};
    return register_kind < 4u ? words[register_kind] : "other";
}

const char *model_title(uint8_t register_kind) {
    static const char *const words[] = {"Other", "Door", "Bar", "Other"};
    return register_kind < 4u ? words[register_kind] : "Other";
}

const char *model_kind(uint8_t kind) {
    return kind == 2u ? "vat" : "payments";
}

const char *model_source(uint8_t source) {
    return source == 2u ? "Z sum" : "printed";
}

const char *model_figure(uint8_t kind, uint8_t index) {
    static const char *const payments[] = {"cash", "card", "other", "total", "storno"};
    static const char *const vat[] = {"group_a", "group_b", "group_v", "group_g", "vat"};
    if (index >= 5u) return "figure";
    return kind == 2u ? vat[index] : payments[index];
}

void model_device_label(const model_state *state, uint8_t device) {
    const books_fiscal_device_set *record = fiscal_device(state->fiscal, device);
    if (record == NULL || record->label_len == 0u) {
        devices_model_put("device ");
        devices_model_u64(device);
        return;
    }
    devices_model_put_bytes(record->label, model_held(record->label_len, 16));
}

static void put_mirror(const books_fiscal_device_set *record) {
    if (record->mirror != BOOKS_MIRROR_POS) {
        devices_model_put("not mirrored");
        return;
    }
    devices_model_put("pos ");
    devices_model_u64(record->pos_register);
}

void model_device_line(const model_state *state, uint8_t device) {
    const books_fiscal_device_set *record = fiscal_device(state->fiscal, device);
    if (record == NULL) return;
    devices_model_put("Device ");
    devices_model_u64(device);
    devices_model_put(" ");
    model_device_label(state, device);
    devices_model_put(" | ");
    devices_model_put(model_vendor(record->vendor));
    devices_model_put(" | ");
    devices_model_put(model_register(record->register_kind));
    devices_model_put(" | ");
    put_mirror(record);
    devices_model_put(" | serial ");
    devices_model_put_bytes(record->serial, model_held(record->serial_len, 16));
    devices_model_put(" | memory ");
    if (record->memory_len == 0u) devices_model_put("none");
    if (record->memory_len != 0u) devices_model_put_bytes(record->memory, model_held(record->memory_len, 16));
    devices_model_put(" | in use ");
    devices_model_date(record->from_day);
    devices_model_put(" to ");
    if (record->to_day == 0) devices_model_put("now");
    if (record->to_day != 0) devices_model_date(record->to_day);
}

static unsigned ones_in(unsigned value) {
    unsigned count = 0;
    for (; value != 0u; value >>= 1) count += value & 1u;
    return count;
}

static void put_printed(const books_fiscal_report_set *report) {
    bool checked = (report->flags & 1u) != 0u;
    devices_model_put("printed (");
    if (report->file == 0u) {
        devices_model_put("journal");
    } else {
        devices_model_put("file ");
        devices_model_u64(report->file);
    }
    if (checked) devices_model_put(", checked");
    if (!checked && report->review != 0u) {
        devices_model_put(", ");
        devices_model_u64(ones_in(report->review));
        devices_model_put(ones_in(report->review) == 1u ? " figure to check" : " figures to check");
    }
    devices_model_put(")");
}

static void put_zsum(const books_fiscal_report_set *report) {
    if (report->z_count == 0u) {
        devices_model_put("Z sum, no Z reports");
        return;
    }
    devices_model_put("Z sum Z ");
    devices_model_u64(report->first_z);
    devices_model_put("-");
    devices_model_u64(report->last_z);
    devices_model_put(" (");
    devices_model_u64(report->z_count);
    devices_model_put(")");
}

static bool put_source(const model_state *state, fiscal_key key, bool joined) {
    static const uint16_t currencies[2] = {978, 975};
    for (int which = 0; which < 2; which++) {
        const books_fiscal_report_set *report;
        key.currency = currencies[which];
        report = fiscal_report(state->fiscal, &key);
        if (report == NULL) continue;
        if (joined) devices_model_put(" and ");
        joined = true;
        if (key.source == 1u) put_printed(report);
        if (key.source == 2u) put_zsum(report);
        if (report->currency == 975u) devices_model_put(" in BGN");
    }
    return joined;
}

static bool waiver(const model_state *state, int32_t month, uint8_t subject, uint8_t report) {
    books_monthend_marked key = {.month_day = month, .item = 2, .subject = subject, .report = report};
    const monthend_mark_row *mark = monthend_mark_of(state->months, &key);
    return mark != NULL && mark->action == 2u;
}

static void put_held(const model_state *state, uint8_t device, uint8_t kind, int32_t month) {
    fiscal_key key = {.month_day = month, .device = device, .kind = kind, .source = 1};
    bool held;
    devices_model_put(model_kind(kind));
    devices_model_put(" ");
    held = put_source(state, key, false);
    key.source = 2;
    held = put_source(state, key, held);
    if (held) return;
    devices_model_put(waiver(state, month, 0, 0) || waiver(state, month, device, 0) || waiver(state, month, device, kind) ? "waived"
                                                                                                                   : "missing");
}

void model_both_held(const model_state *state, uint8_t device, int32_t month) {
    put_held(state, device, 1, month);
    devices_model_put(", ");
    put_held(state, device, 2, month);
}

static void put_month_line(const model_state *state, uint8_t device, int32_t month) {
    devices_model_put("  ");
    devices_model_month(month);
    devices_model_put(": ");
    if (!fiscal_active(state->fiscal, device, month)) {
        devices_model_put("not in use\n");
        return;
    }
    model_both_held(state, device, month);
    devices_model_put("\n");
}

void devices_model_list(const model_state *state, const books_answered *answered) {
    int32_t first = eutime_month_first(answered->month_day);
    uint8_t device;
    if (answered->month_given == 0u) {
        first = eutime_month_first(eutime_month_first(first - 1) - 1);
    }
    devices_model_put("Devices: ");
    for (device = 1; fiscal_device(state->fiscal, device) != NULL; device++) {}
    devices_model_u64(device - 1u);
    devices_model_put(".\n");
    for (device = 1; fiscal_device(state->fiscal, device) != NULL; device++) {
        model_device_line(state, device);
        devices_model_put("\n");
        int32_t month = first;
        for (int shown = 0; shown < (answered->month_given == 0u ? 3 : 1); shown++) {
            put_month_line(state, device, month);
            month = eutime_month_next(month);
        }
    }
}
